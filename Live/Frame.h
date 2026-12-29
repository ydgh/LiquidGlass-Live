#pragma once
#include "Lighting.h"
#include <windows.h>
#include <cstdint>

namespace live
{
    inline constexpr wchar_t FrameClass[]=L"LiquidGlass.Live.Frame";

    class Frame
    {
        HWND m_window{};
        HDC m_dc{};
        HBITMAP m_bitmap{};
        HGDIOBJ m_initial{};
        std::uint32_t* m_data{};
        Box m_box{};
        int m_dpi{},m_power{-1};
        SurfaceBounds m_size{};
        POINT m_origin{};
        float m_x{},m_y{};
        Lighting m_light;
        float m_toX{},m_toY{},m_pressure{},m_target{},m_flex{};
        ULONGLONG m_tick{};
        DWORD m_error{};
        const wchar_t* m_stage{L"Idle"};
        bool m_shown{},m_dirty{true},m_upload{};

        static LRESULT CALLBACK Procedure(HWND w,UINT message,WPARAM key,LPARAM data)
        {
            switch (message)
            {
            case WM_NCHITTEST: return HTTRANSPARENT;
            case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
            case WM_ERASEBKGND: return 1;
            case WM_CLOSE: return 0;
            }
            return DefWindowProcW(w,message,key,data);
        }

        void FreeImage() noexcept
        {
            if (m_initial && m_dc) SelectObject(m_dc,m_initial);
            if (m_bitmap) DeleteObject(m_bitmap);
            if (m_dc) DeleteDC(m_dc);
            m_data=nullptr;
            m_bitmap=nullptr;
            m_initial=nullptr;
            m_dc=nullptr;
        }

        bool Fail(const wchar_t* stage) noexcept
        {
            m_error=GetLastError();
            if (!m_error) m_error=ERROR_GEN_FAILURE;
            m_stage=stage;
            Close();
            return false;
        }

        bool Create(HWND owner) noexcept
        {
            WNDCLASSW wc{};
            wc.hInstance=GetModuleHandleW(nullptr);
            wc.lpfnWndProc=Procedure;
            wc.lpszClassName=FrameClass;
            if (!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
                return Fail(L"RegisterClass(Frame)");
            const DWORD style=WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
            m_window=CreateWindowExW(style,FrameClass,L"",WS_POPUP,0,0,0,0,owner,nullptr,wc.hInstance,nullptr);
            return m_window || Fail(L"CreateWindowEx(Frame)");
        }

        bool Resize(Box box,int dpi) noexcept
        {
            FreeImage();
            m_box=box;
            m_dpi=dpi;
            m_size=SurfaceSize(box,dpi);
            m_dc=CreateCompatibleDC(nullptr);
            if (!m_dc) return Fail(L"CreateCompatibleDC(Frame)");
            BITMAPINFO info{};
            info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth=m_size.width;
            info.bmiHeader.biHeight=-m_size.height;
            info.bmiHeader.biPlanes=1;
            info.bmiHeader.biBitCount=32;
            info.bmiHeader.biCompression=BI_RGB;
            void* bits{};
            m_bitmap=CreateDIBSection(m_dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
            if (!m_bitmap || !bits) return Fail(L"CreateDIBSection(Frame)");
            HGDIOBJ previous=SelectObject(m_dc,m_bitmap);
            if (!previous || previous==HGDI_ERROR) return Fail(L"SelectObject(Frame)");
            m_initial=previous;
            m_data=static_cast<std::uint32_t*>(bits);
            m_dirty=true;
            return true;
        }

        bool Paint(POINT origin) noexcept
        {
            m_light.Render(m_data,m_x,m_y,std::max(m_pressure,m_flex));
            SIZE size{m_size.width,m_size.height};
            BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
            POINT start{};
            if (!UpdateLayeredWindow(m_window,nullptr,&origin,&size,m_dc,&start,0,&blend,ULW_ALPHA))
                return Fail(L"UpdateLayeredWindow(Frame)");
            m_origin=origin;
            m_stage=L"UpdateLayeredWindow";
            m_upload=false;
            return true;
        }

    public:
        Frame()=default;
        Frame(Frame const&)=delete;
        Frame& operator=(Frame const&)=delete;
        ~Frame() { Close(); }

        bool Shown() const noexcept { return m_shown; }
        DWORD Error() const noexcept { return m_error; }
        const wchar_t* Stage() const noexcept { return m_stage; }

        void Hide() noexcept
        {
            if (m_window && IsWindow(m_window) && IsWindowVisible(m_window)) ShowWindow(m_window,SW_HIDE);
            m_shown=false;
            m_tick=0;
            m_upload=true;
            m_x=m_y=m_toX=m_toY=m_target=m_pressure=0.f;
        }

        void Close() noexcept
        {
            if (m_window && IsWindow(m_window)) DestroyWindow(m_window);
            m_window=nullptr;
            m_shown=false;
            FreeImage();
        }

        // Compute the next finish while the compositor still displays the old,
        // aligned pair of windows. Only publish it after the lens has resized.
        bool Prepare(Box box,int dpi,int power) noexcept
        {
            if (m_error) return false;
            if (!m_data || box.width!=m_box.width || box.height!=m_box.height ||
                box.radius!=m_box.radius || dpi!=m_dpi)
                if (!Resize(box,dpi)) return false;
            if (power!=m_power) { m_power=power; m_dirty=true; }
            if (m_dirty)
            {
                try { m_light.Prepare(m_data,m_box,m_size,m_power); }
                catch (...)
                {
                    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                    return Fail(L"Lighting.Prepare");
                }
                m_dirty=false;
                m_upload=true;
            }
            return true;
        }

        bool Sync(HWND owner,Box box,int dpi,bool enabled,int power) noexcept
        {
            if (m_error) return false;
            if (!enabled || !IsWindowVisible(owner) || IsIconic(owner))
            {
                Hide();
                return false;
            }
            RECT bounds{};
            if (!GetWindowRect(owner,&bounds)) return Fail(L"GetWindowRect(Frame)");
            if (bounds.right-bounds.left!=box.width || bounds.bottom-bounds.top!=box.height)
            {
                Hide();
                return false;
            }
            if (!m_window && !Create(owner)) return false;
            if (!Prepare(box,dpi,power)) return false;
            POINT anchor{bounds.left-m_size.pad,bounds.top-m_size.pad};
            if (m_upload && !Paint(anchor)) return false;
            if (!m_shown || anchor.x!=m_origin.x || anchor.y!=m_origin.y || !IsWindowVisible(m_window))
            {
                constexpr UINT flags=SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_NOZORDER|SWP_NOSIZE|SWP_SHOWWINDOW;
                if (!SetWindowPos(m_window,nullptr,anchor.x,anchor.y,0,0,flags)) return Fail(L"SetWindowPos(Frame)");
                m_origin=anchor;
            }
            m_shown=true;
            return true;
        }

        bool Verify(HWND owner) noexcept
        {
            if (m_error) return false;
            RECT glass{},layer{};
            if (!GetWindowRect(owner,&glass) || !GetWindowRect(m_window,&layer))
                return Fail(L"GetWindowRect(Frame check)");
            if (m_shown && IsWindowVisible(m_window) && GetWindow(m_window,GW_OWNER)==owner &&
                glass.left-layer.left==m_size.pad && glass.top-layer.top==m_size.pad &&
                layer.right-glass.right==m_size.pad && layer.bottom-glass.bottom==m_size.pad) return true;
            SetLastError(ERROR_INVALID_DATA);
            return Fail(L"Frame alignment");
        }

        bool Aim(float x,float y) noexcept
        {
            m_toX=std::clamp(2.f*x-1.f,-1.f,1.f);
            m_toY=std::clamp(2.f*y-1.f,-1.f,1.f);
            return m_shown && (m_x!=m_toX || m_y!=m_toY);
        }

        void Flex(float value) noexcept
        {
            if (m_flex!=value) m_upload=true;
            m_flex=value;
        }

        bool Contact(bool held) noexcept
        {
            const bool start=held && m_shown && m_target==0.f;
            m_target=held && m_shown?1.f:0.f;
            // Short taps can finish before WM_TIMER. Show an initial reflection
            // synchronously and let the timer handle the rise or release.
            if (start && m_pressure<0.29f)
            {
                m_pressure=0.29f;
                if (!Paint(m_origin)) return false;
            }
            return m_shown && m_target!=m_pressure;
        }

        bool Animate(bool instant=false) noexcept
        {
            if (!m_shown) return false;
            const auto now=GetTickCount64();
            const float dt=m_tick?float(std::min<ULONGLONG>(now-m_tick,60)):17.f;
            m_tick=now;
            const float rate=1.f-std::exp(-dt*0.028f);
            m_x+=(m_toX-m_x)*rate;
            m_y+=(m_toY-m_y)*rate;
            const float weight=1.f-std::exp(-dt*(m_target>m_pressure?0.030f:0.018f));
            m_pressure+=(m_target-m_pressure)*weight;
            const bool settled=instant || (std::abs(m_x-m_toX)+std::abs(m_y-m_toY)<0.009f &&
                                             std::abs(m_target-m_pressure)<0.005f);
            if (settled)
            {
                m_tick=0;
                m_x=m_toX;
                m_y=m_toY;
                m_pressure=m_target;
            }
            return Paint(m_origin) && !settled;
        }
    };
}
