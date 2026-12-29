#pragma once
#include "Runtime.h"
#include "Artwork.h"
#include <algorithm>
#include <array>
#include <cwchar>

namespace live
{
    inline wchar_t const* Text(wchar_t const* zh, wchar_t const* en)
    {
        static bool const chinese = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
        return chinese ? zh : en;
    }

    class Grid
    {
        HWND m_window{};
        bool m_art{};
        Artwork m_scene;
        static constexpr wchar_t Name[] = L"LiquidGlass.Live.Grid";

        static void Block(HDC dc, LONG x, LONG y, LONG w, LONG h, COLORREF c)
        {
            RECT r{x,y,x+w,y+h};
            SetDCBrushColor(dc,c);
            FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }

        static int Position(HWND w, RECT r)
        {
            int step = MulDiv(76,GetDpiForWindow(w),96);
            int limit = std::max(1,int(r.right)+2*step);
            return int((GetTickCount64() * UINT(step) / 480) % UINT(limit))-step;
        }

        static void Paint(HWND w)
        {
            PAINTSTRUCT ps{};
            auto dc = BeginPaint(w,&ps);
            RECT r{};
            GetClientRect(w,&r);
            auto grid=reinterpret_cast<Grid*>(GetWindowLongPtrW(w,0));
            if (grid && grid->m_art)
            {
                try { grid->m_scene.Draw(dc,int(r.right),int(r.bottom)); }
                catch (...) { Block(dc,0,0,r.right,r.bottom,RGB(48,40,132)); }
                EndPaint(w,&ps);
                return;
            }
            int unit = std::max(24,MulDiv(64,GetDpiForWindow(w),96));
            int weight = std::max(1,unit/42);
            constexpr auto ink = RGB(13,30,54);
            constexpr auto light = RGB(245,252,255);
            constexpr std::array<COLORREF,6> palette{
                RGB(7,32,58),RGB(14,74,124),RGB(33,138,172),RGB(87,203,189),RGB(248,222,151),RGB(250,123,86)
            };
            const int start = int(r.right)/2 - unit*3;
            const int center = int(r.bottom)/2;
            Block(dc,0,0,r.right,r.bottom,ink);
            for (int x=start-unit*2, i=0; x < r.right; x+=unit,++i)
                Block(dc,x,0,unit,r.bottom,palette[std::clamp(i-2,0,5)]);
            const auto left = start - ((start+unit-1)/unit)*unit;
            for (int x=left; x < r.right; x+=unit)
            {
                Block(dc,x,0,2*weight,r.bottom,ink);
                Block(dc,x+2*weight,0,weight,r.bottom,light);
            }
            for (int y=center%unit; y<r.bottom; y+=unit)
            {
                Block(dc,0,y,r.right,weight*2,ink);
                Block(dc,0,y+2*weight,r.right,weight,light);
            }
            int x = Position(w,r);
            Block(dc,x-unit/5,0,2*unit/5,r.bottom,ink);
            Block(dc,x-unit/6,0,2*unit/6,r.bottom,light);
            Block(dc,x-weight,0,weight*2,r.bottom,RGB(225,77,60));
            SetWindowLongPtrW(w,GWLP_USERDATA,x);
            EndPaint(w,&ps);
        }

        static LRESULT CALLBACK Procedure(HWND w, UINT message, WPARAM key, LPARAM data)
        {
            switch (message)
            {
            case WM_ERASEBKGND: return 1;
            case WM_PAINT: Paint(w); return 0;
            case WM_TIMER:
            {
                if (key != 1 || IsIconic(w)) return 0;
                RECT r{};
                GetClientRect(w,&r);
                int last = int(GetWindowLongPtrW(w,GWLP_USERDATA));
                int next = Position(w,r);
                int delta = MulDiv(22,GetDpiForWindow(w),96);
                RECT dirty{std::min(last,next)-delta,0,std::max(last,next)+delta,r.bottom};
                InvalidateRect(w,&dirty,FALSE);
                return 0;
            }
            case WM_SIZE: InvalidateRect(w,nullptr,FALSE); return 0;
            case WM_DESTROY: KillTimer(w,1); return 0;
            case WM_DPICHANGED:
            {
                auto r = reinterpret_cast<RECT const*>(data);
                SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
                return 0;
            }
            }
            return DefWindowProcW(w,message,key,data);
        }

    public:
        bool Open() const
        {
            return m_window && IsWindow(m_window) && GetWindowThreadProcessId(m_window,nullptr)==GetCurrentThreadId();
        }

        HWND Handle() const { return Open()?m_window:nullptr; }

        bool Art() const { return Open() && m_art; }

        void Close()
        {
            if (Open()) DestroyWindow(m_window);
            m_window = nullptr;
            m_scene=Artwork{};
        }

        void Toggle(HWND lens,bool testing=false,bool art=false)
        {
            if (Open())
            {
                bool hide=m_art==art;
                Close();
                if (hide) return;
            }
            m_art=art;
            HINSTANCE instance = GetModuleHandleW(nullptr);
            WNDCLASSW wc{};
            wc.lpszClassName = Name;
            wc.cbWndExtra = sizeof(LONG_PTR);
            wc.lpfnWndProc = Procedure;
            wc.hInstance = instance;
            wc.hCursor = LoadCursorW(nullptr,IDC_ARROW);
            if (!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
                Fail();
            RECT r{};
            Require(GetWindowRect(lens,&r));
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            Require(GetMonitorInfoW(MonitorFromWindow(lens,MONITOR_DEFAULTTONEAREST),&info));
            auto area = info.rcWork;
            int dpi = int(GetDpiForWindow(lens));
            int width = std::min(int(area.right-area.left),MulDiv(896,dpi,96));
            int height = std::min(int(area.bottom-area.top),MulDiv(530,dpi,96));
            int x = std::clamp((int(r.left+r.right)-width)/2,int(area.left),int(area.right)-width);
            int y = std::clamp((int(r.top+r.bottom)-height)/2,int(area.top),int(area.bottom)-height);
            m_window = CreateWindowExW(WS_EX_TOOLWINDOW|(testing?WS_EX_TOPMOST:0),Name,
                art?Text(L"流光    ·    拖动玻璃，按空格对比，按 D 关闭背景",L"Prism    ·    Drag glass, Space to compare, D to close background"):
                Text(L"动态网格    ·    观察白线穿过玻璃边缘",L"Live grid    ·    Watch the white line cross the rim"),
                WS_OVERLAPPEDWINDOW,x,y,width,height,nullptr,nullptr,instance,nullptr);
            Require(m_window != nullptr);
            SetWindowLongPtrW(m_window,0,reinterpret_cast<LONG_PTR>(this));
            if (!art && !SetTimer(m_window,1,45,nullptr))
            {
                Close();
                Fail();
            }
            ShowWindow(m_window,SW_SHOWNOACTIVATE);
            if (testing) SetWindowPos(m_window,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
            UpdateWindow(m_window);
            if (!testing)
            {
                SetWindowPos(m_window,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
                SetForegroundWindow(lens);
            }
            SetWindowPos(lens,testing?HWND_TOPMOST:HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        }
    };
}
