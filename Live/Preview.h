#pragma once
#include "Coverage.h"
#include "Desktop.h"
#include "Focus.h"
#include "Motion.h"
#include <windows.h>
#include <dwmapi.h>
#include <cwchar>

namespace live
{
    class Preview
    {
        struct Window
        {
            HWND handle{};
            DWORD thread{};
            RECT frame{};
            int first{},last{},slot{};
            bool stable{},desktop{};

            bool operator==(Window const& o) const noexcept
            {
                return handle==o.handle && thread==o.thread && EqualRect(&frame,&o.frame) &&
                    first==o.first && last==o.last && stable==o.stable && desktop==o.desktop;
            }
        };

        struct Scene
        {
            std::array<Window,coverage::maxWindows> windows{};
            int count{};
            coverage::Areas visible;
            bool limited{};
            bool operator==(Scene const& o) const noexcept
            {
                if (count!=o.count || limited!=o.limited || !(visible==o.visible)) return false;
                for (int i=0;i<count;++i) if (!(windows[i]==o.windows[i])) return false;
                return true;
            }
        };

        // Each HWND owns its registrations. A disappearing, paused or unavailable
        // source must not tear down any other window's preview.
        struct Source
        {
            HWND handle{};
            DWORD thread{};
            SourceMotion motion;
            std::array<HTHUMBNAIL,coverage::maxViews> views{};
            int count{},allocated{};
            ULONGLONG retry{};
            HRESULT error{S_OK};

            void Trim(int want) noexcept
            {
                while (allocated>want) DwmUnregisterThumbnail(views[--allocated]);
                count=std::min(count,allocated);
            }

            // During a drag, temporarily hide spare views on this same source.
            // A return to full quality can then show them without another batch
            // of registrations. Hide, failure and source changes release all.
            void Park(int want) noexcept
            {
                DWM_THUMBNAIL_PROPERTIES p{};
                p.dwFlags=DWM_TNP_VISIBLE;
                while (count>want)
                {
                    if (FAILED(DwmUpdateThumbnailProperties(views[count-1],&p)))
                    {
                        Trim(want);
                        return;
                    }
                    --count;
                }
            }
            void Clear() noexcept
            {
                Trim(0);
                motion.Stop();
                handle=nullptr;
                thread=0;
                retry=0;
                error=S_OK;
            }
            HRESULT Fail(HRESULT hr) noexcept
            {
                Trim(0);
                error=FAILED(hr)?hr:E_FAIL;
                retry=GetTickCount64()+500;
                return error;
            }
        };
        struct Part { Facet piece; BYTE opacity; };

        std::array<Source,coverage::maxWindows> m_sources{};
        Scene m_last{};
        Profile m_profile;
        coverage::Areas m_active;
        int m_count{},m_windows{},m_power{-1};
        unsigned m_submits{};
        Box m_box{};
        RECT m_bounds{};
        Focus m_focus{Focus::Sharp};
        const wchar_t* m_note{L"Idle"};
        HRESULT m_error{S_OK};
        bool m_limited{},m_desktop{},m_moving{};

        static bool CanPreview(HWND w,HWND allowed,HWND shell,bool allowDesktop,bool& icons) noexcept
        {
            if (allowed && allowed!=w) return false;
            wchar_t type[96]{};
            if (!GetClassNameW(w,type,96)) return false;
            if (desktop::ShellClass(type))
            {
                icons=allowDesktop && desktop::HostsIcons(w,shell);
                return icons;
            }
            if (w==shell) return false;
            for (auto excluded:{L"LiquidGlass.Live",L"LiquidGlass.Live.Frame",L"LiquidGlass.Live.Single",
                L"LiquidGlass.Live.Check",L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd"})
                if (!_wcsicmp(type,excluded)) return false;
            DWORD affinity{};
            return !GetWindowDisplayAffinity(w,&affinity) || affinity==WDA_NONE;
        }

        static Scene Scan(HWND lens,RECT bounds,Box box,HWND allowed,bool allowDesktop) noexcept
        {
            Scene next;
            coverage::Partition cut(box);
            HWND w=lens;
            // Explorer can sit behind hundreds of invisible helper windows.
            // Keep a finite loop guard without spending the scene budget on them.
            const auto shell=GetShellWindow();
            int scanned=0,intersecting=0;
            while (cut.open.count)
            {
                if (++scanned>8192) { next.limited=true; break; }
                w=GetWindow(w,GW_HWNDNEXT);
                if (!w || w==lens) break;
                if (!IsWindowVisible(w) || IsIconic(w)) continue;
                RECT frame{},visual{},clipped{};
                if (!GetWindowRect(w,&frame)) break;
                if (!IntersectRect(&clipped,&frame,&bounds)) continue;
                DWORD cloaked{};
                if (SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked) continue;
                BYTE alpha{};
                DWORD flags{};
                if ((GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_LAYERED) &&
                    GetLayeredWindowAttributes(w,nullptr,&alpha,&flags) && (flags&LWA_ALPHA) && !alpha) continue;
                if (FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&visual,sizeof(visual))))
                    visual=frame;
                RECT r{};
                if (!IntersectRect(&r,&clipped,&visual)) continue;
                if (++intersecting>160) { next.limited=true; break; }
                const Rect area{int(r.left-bounds.left),int(r.top-bounds.top),
                                int(r.right-bounds.left),int(r.bottom-bounds.top)};
                const auto tid=GetWindowThreadProcessId(w,nullptr);
                const int first=cut.visible.count;
                bool icons=false;
                if (cut.Take(area,tid && CanPreview(w,allowed,shell,allowDesktop,icons)))
                {
                    next.windows[next.count++]={w,tid,frame,first,cut.visible.count,0,false,icons};
                    if (next.count==coverage::maxWindows)
                    {
                        next.limited=cut.open.count!=0;
                        break;
                    }
                }
                if (w==allowed || w==shell || icons) break;
            }
            next.visible=cut.visible;
            next.limited=next.limited || cut.limited;
            return next;
        }

        void Bind(HWND lens,Scene& next,bool check) noexcept
        {
            for (auto& s:m_sources)
            {
                if (!s.handle) continue;
                bool present=false;
                for (int i=0;i<next.count;++i)
                    present|=s.handle==next.windows[i].handle && s.thread==next.windows[i].thread;
                if (!present) s.Clear();
            }
            for (int i=0;i<next.count;++i)
            {
                auto& w=next.windows[i];
                int slot=-1;
                for (int j=0;j<coverage::maxWindows;++j)
                {
                    if (m_sources[j].handle==w.handle) { slot=j; break; }
                    if (!m_sources[j].handle && slot<0) slot=j;
                }
                if (slot<0) { next.limited=true; continue; }
                auto& s=m_sources[slot];
                s.handle=w.handle;
                s.thread=w.thread;
                w.slot=slot;
                w.stable=check || w.desktop || s.motion.Stable(lens,w.handle,w.frame);
            }
        }

        HRESULT Submit(HWND lens,const Window& w,const Scene& scene,RECT bounds,Focus mode,Source& s) noexcept
        {
            if (!w.stable) { s.Trim(0); return S_FALSE; }
            if (GetTickCount64()<s.retry) return s.error;
            std::array<Part,coverage::maxViews> plan;
            int wanted=0;
            for (int i=0;i<m_profile.count;++i)
            {
                const auto& band=m_profile.facets[i];
                const auto opacity=SharpWeight(mode,m_profile,band);
                for (int j=w.first;j<w.last;++j)
                {
                    Facet piece{};
                    if (!coverage::Clip(band,scene.visible.rects[j],piece)) continue;
                    if (m_count+wanted==coverage::maxViews)
                    {
                        m_limited=true;
                        s.Trim(0);
                        return S_FALSE;
                    }
                    plan[wanted++]={piece,opacity};
                }
            }
            if (m_moving && wanted) s.Park(wanted);
            else s.Trim(wanted);
            if (!wanted) return S_FALSE;
            if (s.allocated<wanted)
            {
                int total=wanted-s.allocated;
                for (const auto& source:m_sources) total+=source.allocated;
                if (total>coverage::maxViews)
                    for (auto& source:m_sources) source.Trim(source.count);
            }
            while (s.allocated<wanted)
            {
                HTHUMBNAIL h{};
                const auto hr=DwmRegisterThumbnail(lens,w.handle,&h);
                if (FAILED(hr) || !h) return s.Fail(hr);
                s.views[s.allocated++]=h;
            }
            SIZE size{};
            auto hr=DwmQueryThumbnailSourceSize(s.views[0],&size);
            if (FAILED(hr)) return s.Fail(hr);
            auto fits=[&](RECT r){return r.right-r.left==size.cx && r.bottom-r.top==size.cy;};
            if (!fits(w.frame))
            {
                RECT visual{};
                if (FAILED(DwmGetWindowAttribute(w.handle,DWMWA_EXTENDED_FRAME_BOUNDS,&visual,sizeof(visual))) ||
                    !fits(visual)) return s.Fail(E_INVALIDARG);
            }

            // Extended frame bounds describe visible ownership. Thumbnail source
            // coordinates use the physical window origin, including resize borders.
            const LONG x=bounds.left-w.frame.left,y=bounds.top-w.frame.top;
            DWM_THUMBNAIL_PROPERTIES p{};
            p.dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_RECTSOURCE|DWM_TNP_VISIBLE|
                      DWM_TNP_OPACITY|DWM_TNP_SOURCECLIENTAREAONLY;
            p.fVisible=TRUE;
            p.fSourceClientAreaOnly=FALSE;
            for (int i=0;i<wanted;++i)
            {
                const auto& part=plan[i];
                const auto& d=part.piece.dst;
                const auto& a=part.piece.src;
                p.opacity=part.opacity;
                p.rcDestination={d.x0,d.y0,d.x1,d.y1};
                p.rcSource={x+a.x0,y+a.y0,x+a.x1,y+a.y1};
                hr=DwmUpdateThumbnailProperties(s.views[i],&p);
                if (FAILED(hr)) return s.Fail(hr);
            }
            s.count=wanted;
            s.retry=0;
            s.error=S_OK;
            return S_OK;
        }

    public:
        Preview()=default;
        Preview(Preview const&)=delete;
        Preview& operator=(Preview const&)=delete;
        ~Preview() { Hide(); }

        bool Active() const noexcept { return m_count>0; }
        int Count() const noexcept { return m_count; }
        bool Desktop() const noexcept { return m_desktop; }
        bool Moving() const noexcept { return m_moving; }
        int Sources() const noexcept { return m_windows; }
        bool Full() const noexcept { return Active() && m_active.Pixels()==m_box.width*m_box.height; }
        const coverage::Areas& Regions() const noexcept { return m_active; }
        unsigned Submits() const noexcept { return m_submits; }
        int Inset() const noexcept { return Active()?m_profile.inset:0; }
        const wchar_t* Note() const noexcept { return m_note; }
        HRESULT Error() const noexcept { return m_error; }

        void Hide(const wchar_t* reason=L"Off") noexcept
        {
            for (auto& s:m_sources) if (s.handle) s.Clear();
            m_desktop=false;
            m_count=m_windows=m_active.count=0;
            m_moving=false;
            m_power=-1;
            m_note=reason;
            m_error=S_OK;
        }

        void Update(HWND lens,Box box,int power,HWND allowed=nullptr,Focus focus=Focus::Sharp,
                    bool movingLens=false,bool allowDesktop=true) noexcept
        {
            if (!power || IsIconic(lens) || !IsWindowVisible(lens))
                return Hide(!power?L"Strength 0":L"Hidden");
            RECT bounds{};
            if (!GetWindowRect(lens,&bounds) || bounds.right-bounds.left!=box.width ||
                bounds.bottom-bounds.top!=box.height) return Hide(L"Changing size");

            auto next=Scan(lens,bounds,box,allowed,allowDesktop);
            Bind(lens,next,allowed!=nullptr);
            const bool rebuild=m_moving!=movingLens || m_power!=power || box.width!=m_box.width ||
                box.height!=m_box.height || box.radius!=m_box.radius;
            if (!rebuild && SUCCEEDED(m_error) && focus==m_focus &&
                EqualRect(&bounds,&m_bounds) && m_last==next) return;
            if (rebuild) m_profile.Build(box,power,movingLens);
            m_moving=movingLens;

            m_desktop=false;
            m_count=m_windows=m_active.count=0;
            m_limited=next.limited;
            m_error=S_OK;
            bool moving=false;
            for (int i=0;i<next.count;++i)
            {
                const auto& w=next.windows[i];
                moving|=!w.stable;
                auto& s=m_sources[w.slot];
                const HRESULT hr=Submit(lens,w,next,bounds,focus,s);
                if (FAILED(hr)) { m_error=hr; continue; }
                if (hr==S_FALSE) continue;
                for (int j=w.first;j<w.last;++j) m_active.Add(next.visible.rects[j]);
                m_desktop|=w.desktop;
                ++m_windows;
                m_count+=s.count;
            }
            if (Active()) ++m_submits;
            m_box=box;
            m_power=power;
            m_last=next;
            m_focus=focus;
            m_bounds=bounds;
            if (FAILED(m_error)) m_note=Active()?L"Partial source failure":L"DWM source unavailable";
            else if (m_limited) m_note=L"Visible region limit";
            else if (moving) m_note=Active()?L"Moving source skipped":L"Source moving";
            else if (!Active()) m_note=L"No eligible pixels";
            else if (m_desktop) m_note=m_windows>1?L"Explorer desktop and windows":L"Explorer desktop icons";
            else if (!Full()) m_note=L"Partial window coverage";
            else if (m_windows>1) m_note=L"Multiple visible windows";
            else m_note=L"DwmUpdateThumbnailProperties";
        }
    };
}
