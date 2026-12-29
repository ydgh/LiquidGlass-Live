#include "Instance.h"
#include "Frame.h"
#include <cstdio>
#include <string>

namespace
{
    constexpr wchar_t GridClass[]=L"LiquidGlass.Live.Grid";

    struct Run
    {
        PROCESS_INFORMATION process{};
        Run()=default;
        Run(Run const&)=delete;
        Run& operator=(Run const&)=delete;
        ~Run()
        {
            if (!process.hProcess) return;
            if (auto own=Window()) PostMessageW(own,WM_CLOSE,0,0);
            CloseHandle(process.hProcess);
        }

        bool Start(const wchar_t* exe,const wchar_t* option=L"")
        {
            std::wstring args=std::wstring(L"\"")+exe+L"\"";
            if (*option) args+=std::wstring(L" ")+option;
            STARTUPINFOW start{};
            start.cb=sizeof(start);
            if (!CreateProcessW(exe,args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&start,&process))
                return false;
            CloseHandle(process.hThread);
            return true;
        }

        HWND Window(const wchar_t* name=live::WindowClass) const
        {
            if (!process.hProcess || WaitForSingleObject(process.hProcess,0)!=WAIT_TIMEOUT) return nullptr;
            HWND w=FindWindowW(name,nullptr);
            DWORD pid{};
            if (w) GetWindowThreadProcessId(w,&pid);
            return pid==process.dwProcessId ? w : nullptr;
        }

        bool WaitVisible(const wchar_t* name,bool expected) const
        {
            auto end=GetTickCount64()+6000;
            do
            {
                auto window=Window(name);
                if (bool(window && IsWindowVisible(window))==expected) return true;
                if (WaitForSingleObject(process.hProcess,20)!=WAIT_TIMEOUT) break;
            } while (GetTickCount64()<end);
            return false;
        }

        bool Key(WPARAM value) const
        {
            auto w=Window();
            return w && SendMessageTimeoutW(w,WM_KEYDOWN,value,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,8000,nullptr)!=0;
        }

        bool Aligned() const
        {
            auto glass=Window(),frame=Window(live::FrameClass);
            if (!glass || !frame || !IsWindowVisible(frame) || GetWindow(frame,GW_OWNER)!=glass) return false;
            constexpr LONG_PTR required=WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
            if ((GetWindowLongPtrW(frame,GWL_EXSTYLE)&required)!=required) return false;
            RECT a{},b{};
            if (!GetWindowRect(glass,&a) || !GetWindowRect(frame,&b)) return false;
            int pad=live::SurfaceSize({int(a.right-a.left),int(a.bottom-a.top),0},int(GetDpiForWindow(glass))).pad;
            if (a.left-b.left!=pad || a.top-b.top!=pad || b.right-a.right!=pad || b.bottom-a.bottom!=pad) return false;
            DWORD_PTR hit{};
            auto xy=MAKELPARAM((a.left+a.right)/2,(a.top+a.bottom)/2);
            if (!SendMessageTimeoutW(frame,WM_NCHITTEST,0,xy,SMTO_ABORTIFHUNG|SMTO_BLOCK,1000,&hit) ||
                static_cast<LRESULT>(hit)!=HTTRANSPARENT) return false;
            if (!SendMessageTimeoutW(glass,WM_NCHITTEST,0,xy,SMTO_ABORTIFHUNG|SMTO_BLOCK,1000,&hit) ||
                static_cast<LRESULT>(hit)!=HTCLIENT) return false;
            return true;
        }

        bool WaitAligned() const
        {
            auto end=GetTickCount64()+4000;
            do
            {
                if (Aligned()) return true;
                if (WaitForSingleObject(process.hProcess,20)!=WAIT_TIMEOUT) return false;
            } while (GetTickCount64()<end);
            return false;
        }

        bool Switch(int key,live::Form form,bool motion) const
        {
            HWND lens=Window();
            const live::Box goal=live::SizeFor(form,int(GetDpiForWindow(lens)));
            RECT base{};
            if (!GetWindowRect(lens,&base)) return false;
            const auto start=GetTickCount64();
            if (!Key(key)) return false;
            int n=0;
            RECT prev=base;
            do
            {
                RECT current{};
                if (!GetWindowRect(lens,&current) || base.left+base.right!=current.left+current.right ||
                    base.top+base.bottom!=current.top+current.bottom || !IsWindowVisible(Window(live::FrameClass))) return false;
                if (current.right-current.left==goal.width && current.bottom-current.top==goal.height)
                {
                    std::printf("Switch %c: %d intermediate sizes in %llu ms.\n",key,n,GetTickCount64()-start);
                    return (motion?n>=2:n==0) && WaitAligned();
                }
                if (!motion) return false;
                if (!EqualRect(&prev,&current)) ++n;
                prev=current;
                Sleep(5);
            } while (GetTickCount64()-start<1800);
            return false;
        }

        bool Move() const
        {
            RECT before{},after{};
            auto glass=Window();
            if (!glass || !GetWindowRect(glass,&before)) return false;
            if (!SetWindowPos(glass,nullptr,before.left+23,before.top-17,0,0,
                              SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE)) return false;
            return WaitAligned() && GetWindowRect(glass,&after) &&
                after.left==before.left+23 && after.top==before.top-17;
        }

        bool Drag() const
        {
            auto glass=Window();
            RECT r{};
            if (!GetWindowRect(glass,&r) || !SendMessageTimeoutW(glass,WM_ENTERSIZEMOVE,0,0,
                        SMTO_BLOCK|SMTO_ABORTIFHUNG,3000,nullptr)) return false;
            for (int k=0;k<=32;++k)
            {
                auto offset=k<=16?k:32-k;
                if (!SetWindowPos(glass,nullptr,r.left+offset*4,r.top-offset,0,0,
                        SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE) || !WaitAligned()) return false;
                if (k==16) Sleep(280);
            }
            return SendMessageTimeoutW(glass,WM_EXITSIZEMOVE,0,0,SMTO_BLOCK|SMTO_ABORTIFHUNG,
                                       3000,nullptr) && WaitAligned();
        }

        bool Exited(DWORD code) const
        {
            DWORD actual{};
            return WaitForSingleObject(process.hProcess,8000)==WAIT_OBJECT_0 &&
                GetExitCodeProcess(process.hProcess,&actual) && actual==code;
        }
    };

    bool Exercise(const wchar_t* exe,const wchar_t* option)
    {
        Run primary,duplicate,selfTest;
        if (!primary.Start(exe,option) || !primary.WaitVisible(live::WindowClass,true)) return false;
        auto glass=primary.Window();
        if (!glass || primary.Window(GridClass) || !primary.WaitAligned() || !primary.Move()) return false;
        auto frame=primary.Window(live::FrameClass);
        if (!frame || FindWindowExW(nullptr,frame,live::FrameClass,nullptr)) return false;
        if (!ShowWindowAsync(glass,SW_MINIMIZE) || !primary.WaitVisible(live::FrameClass,false)) return false;
        if (!ShowWindowAsync(glass,SW_RESTORE) || !primary.WaitAligned()) return false;
        if (!duplicate.Start(exe) || !duplicate.Exited(0)) return false;
        if (primary.Window()!=glass || FindWindowExW(nullptr,glass,live::WindowClass,nullptr)) return false;
        if (!selfTest.Start(exe,L"--check") || !selfTest.Exited(23)) return false;
        if (primary.Window()!=glass || primary.Window(GridClass)) return false;
        if (!primary.Key('I') || !primary.Key('I') || !primary.Drag()) return false;
        if (!primary.Key('D') || !primary.WaitVisible(GridClass,true)) return false;
        if (!primary.Key('G') || !primary.WaitVisible(GridClass,true)) return false;
        if (!primary.Key(VK_SPACE) || !primary.WaitVisible(live::FrameClass,false)) return false;
        Run reveal;
        if (!reveal.Start(exe,L"--demo") || !reveal.Exited(0) || !primary.WaitAligned()) return false;
        if (!primary.Key('G') || !primary.WaitVisible(GridClass,true)) return false;
        BOOL transitions=TRUE;
        if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&transitions,0) && !transitions)
            if (!primary.Key('M')) return false;
        if (!primary.Switch('2',live::Form::Pill,true) || !primary.Switch('3',live::Form::Circle,true) ||
            !primary.Switch('1',live::Form::Panel,true)) return false;
        if (!primary.Key('2')) return false;
        Sleep(96);
        if (!primary.Switch('3',live::Form::Circle,true)) return false;
        if (!primary.Key('M') || !primary.Switch('1',live::Form::Panel,false) || !primary.Key('M')) return false;
        if (!primary.Key('3')) return false;
        Sleep(105);
        if (!ShowWindowAsync(glass,SW_MINIMIZE) || !primary.WaitVisible(live::FrameClass,false)) return false;
        if (!ShowWindowAsync(glass,SW_RESTORE) || !primary.WaitAligned()) return false;
        auto circle=live::SizeFor(live::Form::Circle,int(GetDpiForWindow(glass)));
        RECT now{};
        if (!GetWindowRect(glass,&now) || now.right-now.left!=circle.width || now.bottom-now.top!=circle.height) return false;
        if (!primary.Switch('1',live::Form::Panel,true)) return false;
        for (int k : {int('0'),int('0'),int('B'),int('B'),int('B'),int('T'),int('T')})
            if (!primary.Key(WPARAM(k)) || primary.Window()!=glass || !primary.WaitAligned()) return false;
        if (!primary.Key(VK_SPACE) || !primary.WaitVisible(live::FrameClass,false)) return false;
        if (!primary.Key(VK_SPACE) || !primary.WaitAligned() || primary.Window(live::FrameClass)!=frame) return false;
        if (!primary.Key('G') || !primary.WaitVisible(GridClass,false)) return false;
        return primary.Key(VK_ESCAPE) && primary.Exited(0);
    }
}

int wmain(int argc,wchar_t** argv)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc!=2 || FindWindowW(live::FrameClass,nullptr) || FindWindowW(live::WindowClass,nullptr) || FindWindowW(L"LiquidGlass.Live",nullptr))
    {
        std::fputs("Exit any open Live glass and pass the freshly built application path.\n",stderr);
        return 2;
    }
    for (const auto option:{L"",L"--compat"})
    {
        if (!Exercise(argv[1],option))
        {
            std::fwprintf(stderr,L"Window test failed for [%ls]. Win32 %lu\n",option,GetLastError());
            return 1;
        }
    }
    std::puts("Single glass, layer ownership, hit testing, alignment, movement, restore, relaunch, prism, grid, shapes, compare and exit passed.");
    return 0;
}
