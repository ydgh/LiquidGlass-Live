#include <windows.h>
#include <dwmapi.h>
#include <cstdio>
#include <cstdlib>

// Count calls in this test binary only, leaving the shipping build untouched.
namespace
{
    int allocated{},released{},shown{},hidden{};
    HRESULT RegisterView(HWND dst,HWND src,HTHUMBNAIL* h)
    {
        auto hr=DwmRegisterThumbnail(dst,src,h);
        if (SUCCEEDED(hr) && *h) ++allocated;
        return hr;
    }
    HRESULT ReleaseView(HTHUMBNAIL h)
    {
        auto hr=DwmUnregisterThumbnail(h);
        if (SUCCEEDED(hr)) ++released;
        return hr;
    }
    HRESULT UpdateView(HTHUMBNAIL h,const DWM_THUMBNAIL_PROPERTIES* props)
    {
        auto hr=DwmUpdateThumbnailProperties(h,props);
        if (SUCCEEDED(hr))
        {
            if ((props->dwFlags&DWM_TNP_VISIBLE) && !props->fVisible) ++hidden;
            else ++shown;
        }
        return hr;
    }
}
#define DwmRegisterThumbnail RegisterView
#define DwmUnregisterThumbnail ReleaseView
#define DwmUpdateThumbnailProperties UpdateView
#include "Preview.h"
#undef DwmRegisterThumbnail
#undef DwmUnregisterThumbnail
#undef DwmUpdateThumbnailProperties

namespace
{
    void Check(bool ok,const char* why)
    {
        if (!ok)
        {
            std::fprintf(stderr,"FAIL %s. Allocated %d, released %d, shown %d, parked %d\n",
                         why,allocated,released,shown,hidden);
            std::exit(1);
        }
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
    wc.lpszClassName=L"Live.Tests.Drag";
    Check(RegisterClassW(&wc)!=0,"class registration");
    const auto b=SizeFor(Form::Panel,144);
    auto create=[&](int x,int width,bool lens)
    {
        auto w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|(lens?WS_EX_NOREDIRECTIONBITMAP:0),
            wc.lpszClassName,L"",WS_POPUP,x,100,width,b.height,nullptr,nullptr,wc.hInstance,nullptr);
        Check(w && SetWindowPos(w,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW),
              "show layer");
        UpdateWindow(w);
        return w;
    };
    HWND back=create(8,b.width+172,false);
    HWND front=create(8,80+b.width/2,false);
    HWND glass=create(88,b.width,true);
    Preview p;
    for (int n:{2,1})
    {
        if (n==1) ShowWindow(front,SW_HIDE);
        p.Update(glass,b,75,nullptr,Focus::Soft);
        int full=p.Count(),initial=allocated;
        Check(p.Full() && p.Sources()==n && full==(n==2?146:97),"full detail at rest");
        for (int session=0;session<3;++session)
        {
            for (int i=0;i<36;++i)
            {
                auto was=shown;
                Check(SetWindowPos(glass,nullptr,88+((i+1)%36),100,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE),
                      "move lens");
                p.Update(glass,b,75,nullptr,Focus::Soft,true);
                Check(p.Moving() && p.Full() && p.Sources()==n,"keep all visible sources");
                Check(p.Count()==(n==2?50:33) && shown-was==p.Count(),"bounded updates while moving");
                Check(allocated-released<=coverage::maxViews,"bounded handle count");
            }
            p.Update(glass,b,75,nullptr,Focus::Soft);
            Check(!p.Moving() && p.Full() && p.Count()==full,"release restores full detail");
            Check(allocated==initial && allocated-released==full,"release reuses the original registrations");
            auto was=shown;
            for (int i=0;i<40;++i) p.Update(glass,b,75,nullptr,Focus::Soft);
            Check(shown==was,"no updates while idle");
        }
    }
    p.Update(glass,b,75,nullptr,Focus::Soft,true);
    p.Update(glass,b,0);
    Check(!p.Active() && released==allocated && hidden>0,"power off also releases hidden registrations");
    DestroyWindow(glass);
    DestroyWindow(front);
    DestroyWindow(back);
    std::printf("Drag passed: 216 moves, two sources 146 -> 50, one source 97 -> 33, six releases with no new handles. %d allocated, %d released.\n",
                allocated,released);
}
