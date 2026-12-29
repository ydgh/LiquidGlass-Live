#include "Preview.h"
#include "Instance.h"
#include <cstdio>
#include <cstdlib>

namespace
{
    void Check(bool value,const char* what)
    {
        if (!value)
        {
            std::fprintf(stderr,"FAIL %s. Win32 %lu\n",what,GetLastError());
            std::exit(1);
        }
    }

    void Pump(DWORD duration)
    {
        auto end=GetTickCount64()+duration;
        do
        {
            MSG msg{};
            while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))
                DispatchMessageW(&msg);
            if (GetTickCount64()>=end) break;
            MsgWaitForMultipleObjectsEx(0,nullptr,5,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        } while (GetTickCount64()<end);
    }

    struct Window
    {
        HWND handle{};
        Window(int x,int y,int w,int h,DWORD ex=0)
        {
            handle=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|ex,L"Live.Test.Panel",
                L"Live test",WS_POPUP,x,y,w,h,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
            Check(handle!=nullptr,"create test windows");
        }
        ~Window(){ DestroyWindow(handle); }
        void Show()
        {
            SetWindowPos(handle,HWND_TOPMOST,0,0,0,0,SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            UpdateWindow(handle);
        }
        void Move(int x,int y)
        {
            Check(SetWindowPos(handle,nullptr,x,y,0,0,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOSIZE)!=0,"move");
        }
    };
}

int main()
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FindWindowW(live::WindowClass,nullptr)) return 2;
    WNDCLASSW wc{};
    wc.lpfnWndProc=DefWindowProcW;
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.hbrBackground=GetSysColorBrush(COLOR_HIGHLIGHT);
    wc.lpszClassName=L"Live.Test.Panel";
    Check(RegisterClassW(&wc)!=0,"register");
    auto box=live::SizeFor(live::Form::Panel,96);
    const int x=(GetSystemMetrics(SM_CXSCREEN)-box.width)/2;
    const int y=(GetSystemMetrics(SM_CYSCREEN)-box.height)/2;
    Window source(x-96,y-96,box.width+192,box.height+192);
    Window blocker(x-22,y+12,60,55);
    Window lens(x,y,box.width,box.height,WS_EX_NOREDIRECTIONBITMAP);
    source.Show();
    lens.Show();
    live::Preview preview;
    auto update=[&](){preview.Update(lens.handle,box,75);};
    update();
    Check(preview.Active() && preview.Count()>1,"DWM accepted the profile");
    auto count=preview.Count();
    auto before=preview.Submits();
    for (int i=0;i<100;++i) update();
    Check(preview.Submits()==before,"no resubmission at rest");
    for (auto mode:{live::Focus::Soft,live::Focus::Diffuse,live::Focus::Sharp})
    {
        preview.Update(lens.handle,box,75,nullptr,mode);
        preview.Update(lens.handle,box,75,nullptr,mode);
        Check(preview.Active() && preview.Count()==count,"focus retains thumbnail count");
        Check(preview.Submits()==++before,"focus changes once");
    }
    for (int i=1;i<=50;++i)
    {
        lens.Move(x+i,y-i);
        update();
        Check(preview.Active() && preview.Count()==count,"moving lens keeps same profile");
    }
    Check(preview.Submits()==before+50,"each move submitted once");
    source.Move(x-79,y-86);
    update();
    Check(!preview.Active() && preview.Count()==0,"moving source removes every preview");
    Pump(155);
    update();
    Check(preview.Active(),"resumes after source rests");
    lens.Move(x,y);
    blocker.Show();
    lens.Show();
    update();
    Check(preview.Active() && preview.Sources()==2 && preview.Full(),"foreground and background both sampled");
    auto seam=preview.Submits();
    for (int i=0;i<50;++i) update();
    Check(preview.Submits()==seam,"multisource idle reuses cached views");
    preview.Update(lens.handle,box,75,source.handle);
    Check(preview.Active() && preview.Sources()==1 && !preview.Full(),"unsupported overlap leaves remaining preview");
    update();
    Check(preview.Sources()==2,"eligible overlap restored");
    blocker.Move(x+22,y+14);
    update();
    Check(preview.Sources()==1 && !preview.Full(),"moving foreground pauses only its own pixels");
    Pump(145);
    update();
    Check(preview.Sources()==2 && preview.Full(),"moved foreground rejoins");
    source.Move(x-81,y-79);
    update();
    Check(preview.Sources()==1 && !preview.Full(),"moving back window preserves foreground");
    Pump(145);
    update();
    Check(preview.Sources()==2 && preview.Full(),"background rejoins");
    ShowWindow(blocker.handle,SW_HIDE);
    update();
    Check(preview.Active() && preview.Sources()==1 && preview.Full(),"resumes after blocker closes");

    // The foreground is stationary. Slide the actual DWM destination one pixel
    // at a time over every side and corner of the source.
    source.Move(x-96,y-96);
    update();
    Pump(145);
    update();
    const int w=box.width,h=box.height;
    for (int d=0;d<=80;++d)
        for (const auto& pos:std::array<POINT,8>{{{x-96-d,y},{x+96+d,y},{x,y-96-d},{x,y+96+d},
                {x-96-d,y-96-d},{x+96+d,y-96-d},{x+96+d,y+96+d},{x-96-d,y+96+d}}})
        {
            lens.Move(pos.x,pos.y);
            preview.Update(lens.handle,box,75,source.handle);
            Check(preview.Sources()==1 && preview.Active() && preview.Full()==(d==0),
                  "one source remains available at all eight edges");
        }
    lens.Move(x,y);
    update();
    Check(preview.Active() && preview.Full(),"return after crossing all corners");
    {
        Window front(x-w,y-40,w+w/2,h+80);
        front.Show();
        lens.Show();
        for (int k=0;k<97;++k)
        {
            lens.Move(x+k-48,y);
            update();
            Check(preview.Sources()==2 && preview.Full() && preview.Count()<=live::coverage::maxViews,
                  "two side-by-side sources stay active");
        }
        lens.Move(x,y);
        Window upper(x+12,y-20,w+100,h/2);
        upper.Show();
        lens.Show();
        update();
        Check(preview.Sources()==3 && preview.Full(),"three visible sources at a T junction");
        ShowWindow(upper.handle,SW_HIDE);
        update();
        Check(preview.Sources()==2 && preview.Full(),"remove overlapping window");
    }
    update();
    Check(preview.Sources()==1 && preview.Full(),"remove second window");
    for (int i=0;i<3;++i)
    {
        preview.Update(lens.handle,box,0);
        Check(!preview.Active() && preview.Count()==0,"zero releases handles");
        update();
        Check(preview.Active(),"restoring power rebinds");
    }
    ShowWindow(lens.handle,SW_HIDE);
    update();
    Check(!preview.Count(),"hidden lens releases all handles");
    std::puts("DWM passed: 648 edge/corner positions, 97 two-source moves, 3 sources, occlusion, moving layers, recovery and idle cache.");
}
