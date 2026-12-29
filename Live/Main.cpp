#include "Diagnostics.h"
#include "Instance.h"
#include "Frame.h"
#include "Dynamics.h"
#include <windowsx.h>
#include <cstdio>

namespace live
{
    HWND LegacyGlass() noexcept
    {
        struct Match { const wchar_t* klass; const wchar_t* title; };
        constexpr Match entries[]{
            {L"LiquidGlass.Live",L"液态玻璃    ·    右键菜单    G 动态网格"},
            {L"LiquidGlass.Live",L"Liquid Glass Live    ·    Right-click for controls"},
            {L"LiquidGlass.Live.Single",L"液态玻璃 1.2    ·    右键菜单"},
            {L"LiquidGlass.Live.Single",L"Liquid Glass Live 1.2    ·    Right-click for controls"},
            {L"LiquidGlass.Live.Single",L"液态玻璃 1.3    ·    右键菜单"},
            {L"LiquidGlass.Live.Single",L"Liquid Glass Live 1.3    ·    Right-click for controls"},
            {L"LiquidGlass.Live.Single",L"液态玻璃 1.4    ·    右键菜单"},
            {L"LiquidGlass.Live.Single",L"Liquid Glass Live 1.4    ·    Right-click for controls"},
            {L"LiquidGlass.Live.Single",L"液态玻璃 1.5    ·    右键菜单"},
            {L"LiquidGlass.Live.Single",L"Liquid Glass Live 1.5    ·    Right-click for controls"},
            {L"LiquidGlass.Live.Single",L"液态玻璃 1.6    ·    右键菜单"},
            {L"LiquidGlass.Live.Single",L"Liquid Glass Live 1.6    ·    Right-click for controls"}
        };
        for (auto const& entry:entries)
        {
            HWND window=FindWindowW(entry.klass,entry.title);
            if (window && (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_NOREDIRECTIONBITMAP) &&
                (GetWindowLongPtrW(window,GWL_STYLE)&WS_POPUP)) return window;
        }
        return nullptr;
    }

    bool SwitchFromLegacy() noexcept
    {
        if (!LegacyGlass()) return true;
        const auto answer=MessageBoxW(nullptr,Text(
            L"检测到旧版玻璃仍在运行。要先关闭旧版玻璃，再打开 1.7 吗？\n选“否”会保留旧版并取消本次启动。",
            L"Close the previous Live glass windows and open 1.7?\nChoose No to keep them and cancel this launch."),
            Title,MB_YESNO|MB_ICONQUESTION|MB_SETFOREGROUND|MB_TOPMOST);
        if (answer!=IDYES) return false;
        const auto deadline=GetTickCount64()+3500;
        HWND last{};
        while (HWND old=LegacyGlass())
        {
            if (GetTickCount64()>=deadline || (old!=last && !PostMessageW(old,WM_CLOSE,0,0)))
            {
                MessageBoxW(nullptr,Text(
                    L"旧版玻璃仍在运行。点一下旧玻璃，按 Esc 退出后再启动 1.7。",
                    L"An older glass is still open. Click it, press Esc, then start 1.7 again."),
                    Title,MB_OK|MB_ICONINFORMATION);
                return false;
            }
            last=old;
            Sleep(25);
        }
        return true;
    }

    enum Command : UINT
    {
        GridToggle=11, Plain, NativeSize, Top, Decrease, Increase, Reset, Status, Help, Exit,
        CycleFocus=30, AnimateGlass=32, Demo=33, DesktopIcons=34, Panel=40, Pill, Circle
    };

    class App
    {
        HWND m_window{};
        Grid m_grid;
        bool m_enabled{true};
        Preview m_preview;
        Frame m_frame;
        Backdrop m_backdrop;
        Focus m_focus{Focus::Soft};
        Diagnostics& m_log;

        UINT_PTR m_timer{},m_glow{},m_shape{};
        Morph m_morph;
        float m_pulse{};
        bool m_animate{true},m_manualMotion{},m_restoreShape{};
        Form m_form{Form::Panel};
        int m_power{75},m_previous{75},m_wheel{};
        bool m_tracking{},m_drag{},m_desktop{true};
        ULONGLONG m_dragUntil{};
        RECT m_lastDrag{};
        POINT m_press{};
        bool m_pin{true}, m_ready{}, m_busy{}, m_check{};
        UINT m_dpi{96};
        Box m_box{};
        int m_checkedEdges{},m_checkedMotion{},m_checkedStill{};

        void Refresh()
        {
            const bool surface=m_frame.Sync(m_window,m_box,int(m_dpi),m_enabled,m_power) &&
                (!m_check || !m_enabled || m_frame.Verify(m_window));
            if (m_frame.Error() && !m_check)
            {
                m_log.Mark(Phase::Frame,m_frame.Stage());
                throw m_frame.Error();
            }
            const bool enabled=surface && m_power>0;
            if (enabled && !m_check && !m_timer)
            {
                m_log.Mark(Phase::Window,L"SetTimer(preview)");
                m_timer=SetTimer(m_window,2,125,nullptr);
                Require(m_timer!=0);
            }
            if (!enabled && m_timer)
            {
                KillTimer(m_window,m_timer);
                m_timer=0;
            }
            const auto allowed=m_check ? m_grid.Handle() : nullptr;
            if (!enabled || (m_check && !allowed))
            {
                m_backdrop.Sync({},false);
                m_preview.Hide(!enabled?(m_frame.Error()?L"Frame unavailable":m_power==0?L"Strength 0":L"Off"):
                               L"No test window");
                return;
            }
            const auto focus=m_backdrop.Available()?m_focus:Focus::Sharp;
            // Resizing 100 independent DWM destinations is not atomic. Keep the
            // system material live through a morph, then publish the final profile.
            const bool quick=m_drag && GetTickCount64()<m_dragUntil;
            if (m_shape) m_preview.Hide(L"Changing shape");
            else m_preview.Update(m_window,m_box,m_power,allowed,focus,quick,m_desktop);
            const float blur=focus==Focus::Soft?80.f/255.f:164.f/255.f;
            // The composition clip and the Win32 window can commit on adjacent
            // frames. Reduce the soft layer only while the contour moves fastest.
            const float still=1.f-m_pulse;
            const bool full=m_preview.Full();
            const float haze=full?1.f:blur*still*still;
            m_backdrop.Sync(m_box,focus!=Focus::Sharp,haze,
                m_preview.Active() && !full?&m_preview.Regions():nullptr);
            if (!m_shape && focus!=Focus::Sharp && !m_backdrop.Available())
                m_preview.Update(m_window,m_box,m_power,allowed,Focus::Sharp,quick,m_desktop);
        }

        void Arrange(int cx, int cy, UINT dpi, Form form, int power, Box current={})
        {
            if (m_busy) return;
            m_busy = true;
            struct Unlock { bool& b; ~Unlock() { b=false; } } unlock{m_busy};
            auto b = current.width?current:SizeFor(form,int(dpi));
            auto next = std::clamp(power,0,100);
            const bool changed=b.width!=m_box.width || b.height!=m_box.height || b.radius!=m_box.radius;
            if (next==0) m_preview.Hide();
            if (changed && m_ready && m_enabled && !IsIconic(m_window))
                m_frame.Prepare(b,int(dpi),next);

            m_log.Mark(Phase::Window,L"SetWindowPos");
            if (changed)
            {
                Require(SetWindowPos(m_window,nullptr,cx-b.width/2,cy-b.height/2,b.width,b.height,
                                                SWP_NOZORDER|SWP_NOACTIVATE));
                m_log.Mark(Phase::Window,L"SetWindowRgn");
                auto region=CreateRoundRectRgn(0,0,b.width+1,b.height+1,2*b.radius,2*b.radius);
                Require(region!=nullptr);
                if (!SetWindowRgn(m_window,region,TRUE))
                {
                    DeleteObject(region);
                    Fail();
                }
            }
            m_box = b;
            m_dpi = dpi;
            m_form = form;
            m_power = next;
            if (next>0) m_previous=next;
            if (m_ready) Refresh();
        }

        static bool SystemAnimation() noexcept
        {
            BOOL enabled=TRUE;
            return !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0) || enabled;
        }

        void StopMorph() noexcept
        {
            if (m_shape) KillTimer(m_window,m_shape);
            m_shape=0;
            m_pulse=0.f;
            m_frame.Flex(0.f);
        }

        void Advance(bool finish=false)
        {
            if (IsIconic(m_window))
            {
                m_restoreShape=true;
                StopMorph();
                return;
            }
            const auto goal=SizeFor(m_form,int(m_dpi));
            const auto now=GetTickCount64();
            auto b=finish?goal:m_morph.Sample(now);
            if (EqualBox(b,goal)) StopMorph();
            else
            {
                m_pulse=m_morph.Pulse(now);
                m_frame.Flex(0.68f*m_pulse);
            }
            if (EqualBox(b,m_box))
            {
                Refresh();
                return;
            }
            RECT r{};
            Require(GetWindowRect(m_window,&r));
            Arrange(r.left+(r.right-r.left)/2,r.top+(r.bottom-r.top)/2,m_dpi,m_form,m_power,b);
        }

        void Set(Form form, int power)
        {
            const auto goal=SizeFor(form,int(m_dpi));
            const bool show=!m_enabled;
            const bool wasChanging=m_shape!=0;
            m_enabled=true;
            if (form!=m_form)
            {
                m_form=form;
                if (m_ready && m_animate && !m_check && !EqualBox(m_box,goal) && !IsIconic(m_window))
                {
                    m_morph.Start(m_box,goal,GetTickCount64());
                    if (!m_shape) m_shape=SetTimer(m_window,4,12,nullptr);
                }
                else StopMorph();
            }
            const auto b=m_shape?m_box:goal;
            if (!EqualBox(m_box,b) || m_power!=std::clamp(power,0,100))
            {
                RECT r{};
                Require(GetWindowRect(m_window,&r));
                Arrange(r.left+(r.right-r.left)/2,r.top+(r.bottom-r.top)/2,m_dpi,form,power,b);
            }
            else if (show || wasChanging!=(m_shape!=0)) Refresh();
        }

        int ResultCode() const noexcept
        {
            if (m_frame.Error() || (m_check && m_enabled && !m_frame.Shown())) return int(Phase::Frame);
            return m_preview.Active()?21:22;
        }

        void Light(bool changed)
        {
            if (!changed || m_glow) return;
            if (m_animate) m_glow=SetTimer(m_window,3,12,nullptr);
            if (!m_glow) m_frame.Animate(true);
        }

        void Aim(float x,float y)
        {
            if (m_enabled) Light(m_frame.Aim(x,y));
        }

        void Motion(bool enabled)
        {
            m_animate=enabled;
            if (enabled) return;
            if (m_shape) Advance(true);
            if (m_glow)
            {
                KillTimer(m_window,m_glow);
                m_glow=0;
                m_frame.Animate(true);
            }
        }

        const wchar_t* FocusText() const noexcept
        {
            if (!m_backdrop.Available()) return Text(L"柔焦不可用",L"Soft focus unavailable");
            if (m_focus==Focus::Sharp) return Text(L"清晰",L"Sharp");
            if (m_focus==Focus::Soft) return Text(L"轻柔",L"Soft");
            return Text(L"柔焦",L"Diffuse");
        }

        void Describe(bool inspectDesktop=false)
        {
            m_log.Detail(m_preview,m_enabled,m_box,m_dpi,m_power);
            m_log.FrameInfo(m_frame.Shown(),m_frame.Stage(),m_frame.Error());
            m_log.FocusInfo(FocusText(),m_backdrop.Active(),m_backdrop.Status(),m_backdrop.Error(),m_animate);
            if (m_check)
            {
                m_log.EdgeInfo(m_checkedEdges);
                m_log.DragInfo(m_checkedMotion,m_checkedStill);
            }
            if (m_check || inspectDesktop) m_log.DesktopInfo(m_window,m_desktop);
        }

        void Info()
        {
            Refresh();
            Describe(true);
            wchar_t details[2800]{},message[3300]{};
            m_log.Format(details,ResultCode(),S_OK);
            auto note=Text(L"把玻璃外沿拖过桌面图标，中心保持原比例。按 I 开关桌面折射，按 0 仅保留高光。",
                           L"Drag the rim across an icon. The center stays at native scale. I toggles desktop refraction and 0 keeps only the finish.");
            swprintf_s(message,L"%ls\r\n%ls",details,note);
            MessageBoxW(m_window,message,Title,MB_OK|MB_ICONINFORMATION);
        }

        void Do(UINT id)
        {
            switch (id)
            {
            case Panel: case Pill: case Circle: Set(static_cast<Form>(id-Panel),m_power); break;
            case CycleFocus:
                if (m_backdrop.Available())
                {
                    m_focus=m_focus==Focus::Soft?Focus::Diffuse:m_focus==Focus::Diffuse?Focus::Sharp:Focus::Soft;
                    m_enabled=true;
                    Refresh();
                }
                break;
            case DesktopIcons:
                m_desktop=!m_desktop;
                Refresh();
                break;
            case AnimateGlass:
                m_manualMotion=true;
                Motion(!m_animate);
                break;
            case Plain:
                m_enabled=!m_enabled;
                Refresh();
                if (m_enabled) Aim(0.5f,0.5f);
                break;
            case NativeSize: Set(m_form,m_power?0:m_previous); m_wheel=0; break;
            case Reset: m_desktop=true; m_focus=Focus::Soft; Set(Form::Panel,75); Refresh(); m_wheel=0; break;
            case Increase: Set(m_form,m_power+5); break;
            case Decrease: Set(m_form,m_power-5); break;
            case Demo:
            case GridToggle:
                m_enabled=true;
                m_log.Mark(Phase::TestWindow,L"Grid.Toggle");
                m_grid.Toggle(m_window,m_check,id==Demo);
                if (m_ready) Refresh();
                break;
            case Top:
                Require(SetWindowPos(m_window,m_pin?HWND_NOTOPMOST:HWND_TOPMOST,0,0,0,0,
                                  SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE));
                m_pin=!m_pin;
                Refresh();
                break;
            case Help:
                MessageBoxW(m_window,Text(
                    L"把玻璃拖到其他窗口或桌面上。滚轮调强度，右键打开菜单。\n\nD     显示或关闭流光背景\nG     显示或关闭动态网格\nI     桌面图标折射开关\n空格     对比窗后原画面\n0     切换原比例玻璃\n1 / 2 / 3     面板、胶囊、圆形\nB     切换轻柔、柔焦、清晰\nM     切换过渡动画\nT     置顶开关\nR     恢复默认玻璃\nF2     当前配置\nEsc     退出\n\n把外沿拖过桌面图标或两个窗口的交界。移动时自动减少分区，停下后恢复细节。按 F2 查看桌面图标源。",
                    L"Drag over another window or the desktop. Scroll to adjust strength. Right-click for the menu.\n\nD     Toggle prism background\nG     Toggle moving grid\nI     Toggle desktop refraction\nSpace     Compare with actual backdrop\n0     Toggle native scale\n1 / 2 / 3     Panel, pill, circle\nB     Cycle soft, diffuse, sharp\nM     Toggle transitions\nT     Always on top\nR     Reset glass\nF2     Current settings\nEsc     Exit\n\nDrag the rim across a desktop icon or between windows. Full detail returns when motion stops. F2 shows the status of the desktop source."),
                    Title,MB_OK|MB_ICONINFORMATION);
                break;
            case Status: Info(); break;
            case Exit: PostMessageW(m_window,WM_CLOSE,0,0); break;
            }
        }

        void Menu(POINT p)
        {
            if (p.x==-1 && p.y==-1) GetCursorPos(&p);
            Refresh();
            auto menu = CreatePopupMenu();
            if (!menu) return;
            auto item = [menu](UINT cmd, wchar_t const* zh, wchar_t const* en, bool checked=false) {
                AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0),cmd,Text(zh,en));
            };
            auto divider = [menu]{ AppendMenuW(menu,MF_SEPARATOR,0,nullptr); };
            auto status=ModeText(m_enabled,m_power,m_preview);
            AppendMenuW(menu,MF_STRING|MF_GRAYED,0,status);
            divider();
            item(Demo,L"流光背景\tD",L"Prism background\tD",m_grid.Art());
            item(GridToggle,L"动态网格\tG",L"Moving grid\tG",m_grid.Open() && !m_grid.Art());
            item(DesktopIcons,L"桌面图标折射\tI",L"Desktop refraction\tI",m_desktop);
            item(NativeSize,L"原比例玻璃\t0",L"Native scale\t0",m_power==0);
            item(Plain,L"原画面对比\t空格",L"Compare original\tSpace",!m_enabled);
            wchar_t focusItem[96]{};
            swprintf_s(focusItem,Text(L"质感 · %ls\tB",L"Focus · %ls\tB"),FocusText());
            AppendMenuW(menu,MF_STRING|(m_backdrop.Available()?0:MF_GRAYED),CycleFocus,focusItem);
            item(AnimateGlass,L"过渡动画\tM",L"Animate transitions\tM",m_animate);
            item(Top,L"窗口置顶\tT",L"Always on top\tT",m_pin);
            divider();
            item(Panel,L"面板\t1",L"Panel\t1");
            item(Pill,L"胶囊\t2",L"Pill\t2");
            item(Circle,L"圆形\t3",L"Circle\t3");
            CheckMenuRadioItem(menu,Panel,Circle,Panel+UINT(m_form),MF_BYCOMMAND);
            divider();
            item(Increase,L"增强\t+",L"Stronger\t+");
            item(Decrease,L"减弱\t−",L"Weaker\t-");
            item(Reset,L"重置\tR",L"Reset\tR");
            divider();
            item(Help,L"操作说明\tF1",L"Controls\tF1");
            item(Status,L"当前配置\tF2",L"Settings\tF2");
            item(Exit,L"退出\tEsc",L"Exit\tEsc");
            auto cmd = TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,m_window,nullptr);
            DestroyMenu(menu);
            if (cmd>0) Do(UINT(cmd));
        }

        void Key(WPARAM key, bool held)
        {
            if (key==VK_ADD || key==VK_OEM_PLUS) { Do(Increase); return; }
            if (key==VK_SUBTRACT || key==VK_OEM_MINUS) { Do(Decrease); return; }
            if (held) return;
            switch (key)
            {
            case '0': case VK_NUMPAD0: Do(NativeSize); break;
            case '1': case '2': case '3': Do(Panel+UINT(key-'1')); break;
            case 'B': Do(CycleFocus); break;
            case 'I': Do(DesktopIcons); break;
            case 'M': Do(AnimateGlass); break;
            case 'T': Do(Top); break;
            case 'D': Do(Demo); break;
            case 'G': Do(GridToggle); break;
            case 'R': Do(Reset); break;
            case VK_SPACE: Do(Plain); break;
            case VK_ESCAPE: Do(Exit); break;
            case VK_F1: Do(Help); break;
            case VK_F2: Do(Status); break;
            }
        }

        LRESULT Handle(UINT message, WPARAM key, LPARAM data)
        {
            if (message==WM_ERASEBKGND) return 1;
            if (message==WM_SHOWWINDOW)
            {
                if (!key) { m_backdrop.Sync({},false); m_preview.Hide(); m_frame.Hide(); }
                else if (m_ready) PostMessageW(m_window,SourceChanged,0,0);
            }
            if (message==WM_CLOSE)
            {
                PostQuitMessage(0);
                return 0;
            }
            if (m_ready && !m_busy && !m_check)
            {
                switch (message)
                {
                case Reveal:
                    if (!m_enabled) Do(Plain);
                    return 0;
                case OpenDemo:
                    if (!m_grid.Art()) Do(Demo);
                    return 0;
                case OpenGrid:
                    if (!m_grid.Open() || m_grid.Art()) Do(GridToggle);
                    return 0;
                case WM_MOUSEMOVE:
                {
                    if (!m_tracking)
                    {
                        TRACKMOUSEEVENT track{sizeof(TRACKMOUSEEVENT),TME_LEAVE,m_window,0};
                        m_tracking=TrackMouseEvent(&track)!=FALSE;
                    }
                    Aim(float(GET_X_LPARAM(data))/m_box.width,float(GET_Y_LPARAM(data))/m_box.height);
                    return 0;
                }
                case WM_MOUSELEAVE:
                    m_tracking=false;
                    Aim(0.5f,0.5f);
                    return 0;
                case SourceChanged:
                    Refresh();
                    return 0;
                case WM_THEMECHANGED:
                case WM_DWMCOMPOSITIONCHANGED:
                case WM_SETTINGCHANGE:
                    m_backdrop.CheckSettings();
                    if (!m_manualMotion) Motion(SystemAnimation());
                    Refresh();
                    break;
                case WM_TIMER:
                    if (m_shape && key==m_shape) { Advance(); return 0; }
                    if (m_glow && key==m_glow)
                    {
                        if (!m_frame.Animate())
                        {
                            KillTimer(m_window,m_glow);
                            m_glow=0;
                            if (m_frame.Error()) Refresh();
                        }
                        return 0;
                    }
                    if (m_timer && key==m_timer) { Refresh(); return 0; }
                    break;
                case WM_ACTIVATE:
                    if (LOWORD(key)==WA_INACTIVE && !m_enabled) m_enabled=true;
                    Refresh();
                    break;
                case WM_SIZE:
                    if (key==SIZE_MINIMIZED && m_shape)
                    {
                        m_restoreShape=true;
                        StopMorph();
                    }
                    else if (key!=SIZE_MINIMIZED && m_restoreShape)
                    {
                        m_restoreShape=false;
                        Advance(true);
                    }
                    [[fallthrough]];
                case WM_MOVE:
                    if (m_drag && message==WM_MOVE) m_dragUntil=GetTickCount64()+100;
                    Refresh();
                    break;
                case WM_ENTERSIZEMOVE:
                    m_dragUntil=0;
                    m_drag=GetWindowRect(m_window,&m_lastDrag)!=FALSE;
                    GetCursorPos(&m_press);
                    ScreenToClient(m_window,&m_press);
                    if (m_enabled)
                    {
                        Aim(float(m_press.x)/m_box.width,float(m_press.y)/m_box.height);
                        Light(m_frame.Contact(true));
                    }
                    break;
                case WM_MOVING:
                    if (m_drag)
                    {
                        auto r=reinterpret_cast<RECT const*>(data);
                        const float x=float(m_press.x)/m_box.width;
                        const float y=float(m_press.y)/m_box.height;
                        Aim(std::clamp(x+float(r->left-m_lastDrag.left)*1.3f/m_dpi,0.f,1.f),
                            std::clamp(y+float(r->top-m_lastDrag.top)*1.3f/m_dpi,0.f,1.f));
                        m_lastDrag=*r;
                    }
                    break;
                case WM_CANCELMODE:
                case WM_EXITSIZEMOVE:
                    m_drag=false;
                    m_dragUntil=0;
                    Light(m_frame.Contact(false));
                    Aim(0.5f,0.5f);
                    Refresh();
                    break;
                case WM_LBUTTONDOWN:
                {
                    POINT p{GET_X_LPARAM(data),GET_Y_LPARAM(data)};
                    Aim(float(p.x)/m_box.width,float(p.y)/m_box.height);
                    Light(m_frame.Contact(true));
                    ClientToScreen(m_window,&p);
                    if (m_shape) Advance(true);
                    SendMessageW(m_window,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(p.x,p.y));
                    Light(m_frame.Contact(false));
                    return 0;
                }
                case WM_CONTEXTMENU:
                    Menu({GET_X_LPARAM(data),GET_Y_LPARAM(data)});
                    return 0;
                case WM_KEYDOWN:
                    Key(key,(data & (LPARAM(1)<<30)) != 0);
                    return 0;
                case WM_MOUSEWHEEL:
                    m_wheel += GET_WHEEL_DELTA_WPARAM(key);
                    if (std::abs(m_wheel)>=WHEEL_DELTA)
                    {
                        Set(m_form,m_power+5*(m_wheel/WHEEL_DELTA));
                        m_wheel %= WHEEL_DELTA;
                    }
                    return 0;
                case WM_DPICHANGED:
                {
                    auto r = reinterpret_cast<RECT const*>(data);
                    StopMorph();
                    Arrange(r->left+(r->right-r->left)/2,r->top+(r->bottom-r->top)/2,LOWORD(key),m_form,m_power);
                    return 0;
                }
                }
            }
            return DefWindowProcW(m_window,message,key,data);
        }

        static LRESULT CALLBACK Procedure(HWND w, UINT m, WPARAM key, LPARAM data)
        {
            auto app = reinterpret_cast<App*>(GetWindowLongPtrW(w,GWLP_USERDATA));
            if (!app) return DefWindowProcW(w,m,key,data);
            try { return app->Handle(m,key,data); }
            catch (...)
            {
                auto hr=DWORD(ERROR_GEN_FAILURE);
                try { throw; } catch (DWORD value) { hr=value; } catch (...) {}
                auto step=app->m_log.phase;
                if (step!=Phase::TestWindow) app->m_ready=false;
                if (!app->m_check) app->m_log.Report(w,hr);
                if (step!=Phase::TestWindow) PostQuitMessage(int(step));
                return 0;
            }
        }

        void Create(HINSTANCE instance)
        {
            m_log.Mark(Phase::Window,L"RegisterClass");
            WNDCLASSW wc{};
            wc.hInstance=instance;
            wc.lpszClassName=m_check?CheckClass:WindowClass;
            wc.hCursor=LoadCursorW(nullptr,IDC_SIZEALL);
            wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
            wc.lpfnWndProc=Procedure;
            Require(RegisterClassW(&wc)!=0);
            m_log.Mark(Phase::Window,L"GetMonitorInfo");
            POINT cursor{};
            GetCursorPos(&cursor);
            MONITORINFO monitor{};
            monitor.cbSize=sizeof(monitor);
            Require(GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTOPRIMARY),&monitor));
            RECT area=monitor.rcWork;
            int x=(area.left+area.right)/2, y=(area.top+area.bottom)/2;
            auto initial=SizeFor(m_form,int(GetDpiForSystem()));
            m_log.Mark(Phase::Window,L"CreateWindowEx");
            m_window=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP|WS_EX_TOPMOST|WS_EX_APPWINDOW,
                wc.lpszClassName,Text(L"液态玻璃 1.7    ·    右键菜单",L"Liquid Glass Live 1.7    ·    Right-click for controls"),
                WS_POPUP,x-initial.width/2,y-initial.height/2,initial.width,initial.height,
                nullptr,nullptr,instance,nullptr);
            Require(m_window!=nullptr);
            m_log.Mark(Phase::Window,L"SetWindowLongPtr");
            SetLastError(ERROR_SUCCESS);
            if (!SetWindowLongPtrW(m_window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this)) && GetLastError()!=ERROR_SUCCESS)
                Fail();

            Arrange(x,y,GetDpiForWindow(m_window),m_form,m_power);
        }

    public:
        explicit App(Diagnostics& log) : m_log(log) {}
        App(App const&) = delete;
        App& operator=(App const&) = delete;
        ~App()
        {
            m_ready=false;
            StopMorph();
            if (m_timer) KillTimer(m_window,m_timer);
            if (m_glow) KillTimer(m_window,m_glow);
            m_preview.Hide();
            m_frame.Close();
            m_grid.Close();
            m_backdrop.Close();

            if (m_window && IsWindow(m_window))
            {
                SetWindowLongPtrW(m_window,GWLP_USERDATA,0);
                DestroyWindow(m_window);
            }
        }

        int Run(HINSTANCE instance,bool check,bool grid,bool demo,bool compat)
        {
            m_check=check;
            m_animate=SystemAnimation();
            Create(instance);
            m_backdrop.Setup(m_window,compat);
            if (check) Do(GridToggle);
            ShowWindow(m_window,check ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
            if (check) Require(SetWindowPos(m_window,HWND_TOPMOST,0,0,0,0,
                SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW));
            if (!check && (grid || demo)) Do(demo?Demo:GridToggle);
            UpdateWindow(m_window);
            Refresh();
            if (check)
            {
                auto missing=[&]()
                {
                    return !m_frame.Shown() || !m_preview.Active();
                };
                if (missing()) { Describe(); return ResultCode(); }
                const int before=m_preview.Count();
                m_drag=true;
                m_dragUntil=GetTickCount64()+100;
                Refresh();
                m_checkedMotion=m_preview.Count();
                m_drag=false;
                m_dragUntil=0;
                Refresh();
                m_checkedStill=m_preview.Count();
                if (!m_checkedMotion || m_checkedMotion>33 || m_checkedMotion>before ||
                    m_checkedStill!=before || !m_preview.Full())
                {
                    Describe();
                    return int(Phase::Layout);
                }
                auto uploads=m_preview.Submits();
                for (int i=0;i<5;++i) Refresh();
                if (m_preview.Submits()!=uploads) return int(Phase::Layout);
                RECT initial{};
                m_log.Mark(Phase::Window,L"GetWindowRect(move check)");
                Require(GetWindowRect(m_window,&initial));
                for (int delta : {11,-11,0})
                {
                    m_log.Mark(Phase::Window,L"SetWindowPos(move check)");
                    Require(SetWindowPos(m_window,nullptr,initial.left+delta,initial.top-delta,0,0,
                                                  SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE));
                    Refresh();
                    if (missing()) { Describe(); return ResultCode(); }
                }
                // The grid is the sole allowed source in self-test. Check that
                // a 1px crossing, four half overlaps and a corner remain live.
                RECT visible{};
                auto gridHwnd=m_grid.Handle();
                if (FAILED(DwmGetWindowAttribute(gridHwnd,DWMWA_EXTENDED_FRAME_BOUNDS,&visible,sizeof(visible))))
                    Require(GetWindowRect(gridHwnd,&visible));
                const LONG dx=m_box.width/2,dy=m_box.height/2;
                const std::array<POINT,6> edges{{
                    {visible.right-m_box.width+1,initial.top},
                    {visible.right-dx,initial.top},{visible.left-dx,initial.top},
                    {initial.left,visible.top-dy},{initial.left,visible.bottom-dy},
                    {visible.right-dx,visible.bottom-dy}}};
                for (const auto p:edges)
                {
                    m_log.Mark(Phase::Window,L"SetWindowPos(edge check)");
                    Require(SetWindowPos(m_window,nullptr,p.x,p.y,0,0,
                                          SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE));
                    Refresh();
                    if (missing()) { Describe(); return ResultCode(); }
                    if (m_preview.Full() || m_preview.Sources()!=1)
                    {
                        Describe();
                        return int(Phase::Layout);
                    }
                    ++m_checkedEdges;
                }
                Require(SetWindowPos(m_window,nullptr,initial.left,initial.top,0,0,
                                     SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE));
                Refresh();
                if (missing()) { Describe(); return ResultCode(); }
                for (auto f : {Form::Pill,Form::Circle,Form::Panel})
                {
                    Set(f,80);
                    Refresh();
                    if (missing()) { Describe(); return ResultCode(); }
                }
                Set(Form::Panel,0);
                Refresh();
                if (m_preview.Active() || m_preview.Count()!=0) return int(Phase::Layout);
                Set(Form::Panel,75);
                Refresh();
                if (missing()) { Describe(); return ResultCode(); }
                m_enabled=!m_enabled;
                Refresh();
                if (m_preview.Active() || m_frame.Shown()) return int(Phase::Layout);
                m_enabled=!m_enabled;
                Refresh();
                Describe();
                return ResultCode();
            }
            m_ready=true;
            Describe();
            MSG ev{};
            for (;;)
            {
                m_log.Mark(Phase::Messages,L"GetMessage");
                auto status=GetMessageW(&ev,nullptr,0,0);
                if (status<=0) return status<0 ? int(Phase::Messages) : int(ev.wParam);
                TranslateMessage(&ev);
                DispatchMessageW(&ev);
            }
        }
    };
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR arguments,int)
{
    live::Diagnostics log;
    const bool compatCheck=!_wcsicmp(arguments,L"--check-compat");
    const bool check=compatCheck || !_wcsicmp(arguments,L"--check");
    const bool demo=!_wcsicmp(arguments,L"--demo");
    const bool grid=!_wcsicmp(arguments,L"--grid");
    if (check && live::LegacyGlass()) return 23;
    if (!check && !live::SwitchFromLegacy()) return 0;
    live::Instance single;
    auto status=single.Begin(check,grid,demo);
    if (status==live::Ownership::Other) return check?23:0;
    if (status==live::Ownership::Error)
    {
        log.Mark(live::Phase::Window,L"CreateMutexW / WaitForSingleObject");
        if (check) log.Save(12,single.Error());
        else log.Report(nullptr,single.Error());
        return 12;
    }
    int result{};
    DWORD error{};
    try
    {
        live::App app(log);
        result=app.Run(instance,check,grid,demo,compatCheck || !_wcsicmp(arguments,L"--compat"));
    }
    catch (DWORD code) { error=code; }
    catch (...) { error=ERROR_GEN_FAILURE; }
    if (error)
    {
        result=int(log.phase);
        if (!check) log.Report(nullptr,error);
    }
    if (check) log.Save(result,error);
    return result;
}
