#include "Preview.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
    using namespace live;
    void Check(bool ok,const char* why)
    {
        if (ok) return;
        std::fprintf(stderr,"FAIL %s\n",why);
        std::exit(1);
    }
    struct Layer
    {
        HWND handle{};
        Layer(int width,int height,DWORD flags=0)
        {
            handle=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|flags,L"Live.Tests.Desktop",L"",
                WS_POPUP,8,8,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
            Check(handle!=nullptr,"test window created");
        }
        ~Layer() { DestroyWindow(handle); }
        void Place(HWND after,int x,int y)
        {
            Check(SetWindowPos(handle,after,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW)!=0,
                  "test layer placed");
        }
    };
    HWND Desktop()
    {
        DWORD owner{};
        GetWindowThreadProcessId(GetShellWindow(),&owner);
        int n=0;
        for (auto w=GetTopWindow(nullptr);w && n++<8192;w=GetWindow(w,GW_HWNDNEXT))
        {
            if (!IsWindowVisible(w)) continue;
            auto view=FindWindowExW(w,nullptr,L"SHELLDLL_DefView",nullptr);
            if (!view) continue;
            auto list=FindWindowExW(view,nullptr,L"SysListView32",nullptr);
            DWORD pid{};
            if (list && IsWindowVisible(list) && GetWindowThreadProcessId(w,&pid) && pid==owner) return w;
        }
        return nullptr;
    }
}

int main()
{
    using namespace live;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW wc{};
    wc.lpfnWndProc=DefWindowProcW;
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.hbrBackground=GetSysColorBrush(COLOR_HIGHLIGHT);
    wc.lpszClassName=L"Live.Tests.Desktop";
    Check(RegisterClassW(&wc)!=0,"register");
    const auto shell=Desktop();
    if (!shell) { std::puts("Desktop test skipped: visible Explorer icon host unavailable."); return 0; }
    const auto b=SizeFor(Form::Panel,144);
    Layer lens(b.width,b.height,WS_EX_NOREDIRECTIONBITMAP);
    lens.Place(HWND_BOTTOM,8,8);
    auto below=GetWindow(lens.handle,GW_HWNDNEXT);
    if (below!=shell)
    {
        std::puts("Desktop integration needs a lens immediately above the icon host. Test skipped.");
        return 0;
    }
    Preview p;
    p.Update(lens.handle,b,75,shell,Focus::Soft);
    std::printf("Desktop %d sources, %d views, %ls, HRESULT 0x%08lX\n",p.Sources(),p.Count(),p.Note(),p.Error());
    Check(p.Active() && p.Full() && p.Sources()==1,"visible desktop icon layer must refract");
    Check(p.Desktop() && desktop::Find()==shell,"recognized icon host");
    SIZE size{};
    Check(SUCCEEDED(desktop::Probe(lens.handle,size)) && size.cx>0 && size.cy>0,"desktop diagnostics");
    p.Update(lens.handle,b,75,shell,Focus::Soft,false,false);
    Check(!p.Active() && !p.Desktop(),"desktop off releases this source");
    p.Update(lens.handle,b,75,shell,Focus::Soft);
    const auto count=p.Count();
    const auto initial=p.Submits();
    for (int i=0;i<25;++i) p.Update(lens.handle,b,75,shell,Focus::Soft);
    Check(p.Submits()==initial,"desktop reuses its layout at rest");
    for (int i=1;i<=32;++i)
    {
        lens.Place(HWND_BOTTOM,i+8,i+8);
        p.Update(lens.handle,b,75,shell,Focus::Soft);
        Check(p.Full() && p.Sources()==1 && p.Count()==count,"desktop survives lens movement");
    }
    std::vector<HWND> hidden;
    for (int i=0;i<184;++i)
    {
        auto w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,
                                0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
        Check(w && SetWindowPos(w,lens.handle,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE),
              "insert hidden window");
        hidden.push_back(w);
    }
    p.Update(lens.handle,b,75,shell,Focus::Soft);
    Check(p.Full() && p.Count()==count,"more than 160 hidden windows do not mask the desktop");
    for (auto w:hidden) DestroyWindow(w);
    Layer foreground(b.width/2,b.height);
    foreground.Place(lens.handle,40,40);
    p.Update(lens.handle,b,75);
    Check(p.Full() && p.Sources()==2,"foreground plus desktop share the lens");
    p.Update(lens.handle,b,75,nullptr,Focus::Soft,true);
    Check(p.Full() && p.Desktop() && p.Sources()==2 && p.Count()==50,"lean two-source desktop drag");
    p.Update(lens.handle,b,75,nullptr,Focus::Soft,false,false);
    Check(p.Active() && !p.Desktop() && !p.Full() && p.Sources()==1,"ordinary app survives desktop off");
    p.Update(lens.handle,b,75,foreground.handle);
    Check(p.Active() && !p.Full() && p.Sources()==1,"restricted test sources exclude desktop");
    ShowWindow(foreground.handle,SW_HIDE);
    p.Update(lens.handle,b,75);
    Check(p.Full() && p.Sources()==1,"desktop resumes after occlusion");
    p.Hide();
    Check(!p.Desktop() && !p.Active(),"desktop detached");
    std::puts("Desktop passed: Explorer host, motion, long Z order, idle, app crossing and recovery.");
}
