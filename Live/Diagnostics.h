#pragma once
#include "Grid.h"
#include "Preview.h"
#include <cstdio>
#include <cwchar>
namespace live
{
    constexpr wchar_t Title[]=L"Liquid Glass Live 1.7";
    enum class Phase : int { Window=12, Layout=16, TestWindow=19, Messages=20, Frame=24 };
    inline const wchar_t* ModeText(bool enabled,int power,Preview const& preview)
    {
        if (!enabled) return Text(L"原画面对比",L"Compare original");
        if (!power) return Text(L"原比例玻璃",L"Native scale");
        if (preview.Desktop() && preview.Sources()>1)
            return Text(L"桌面图标与窗口折射",L"Desktop and windows");
        if (preview.Desktop()) return Text(L"桌面图标折射",L"Desktop refraction");
        if (preview.Sources()>1) return Text(L"跨窗口折射",L"Multi-window refraction");
        if (preview.Active() && !preview.Full()) return Text(L"窗口边缘 · 局部折射",L"Partial window refraction");
        return preview.Active() ? Text(L"边缘折射 · 中心原比例",L"Refracting rim, 1:1 center") :
                        Text(L"原比例 · 暂无折射",L"Native scale, no refraction");
    }

    struct Diagnostics
    {
        Phase phase{Phase::Window};
        const wchar_t* call{L"startup"};
        wchar_t info[1300]{};

        void Mark(Phase step,const wchar_t* op) noexcept { phase=step; call=op; }

        void Detail(Preview const& preview,bool enabled,Box b,UINT dpi,int power)
        {
            swprintf_s(info,Text(
                L"模式    %ls\r\n强度    %d / 100    边缘内移    %d px\r\n窗口    %d × %d px    %u DPI\r\n折射窗口    %d    DWM 区域    %d    更新    %u\r\n",
                L"Mode    %ls\r\nStrength    %d / 100    Rim shift    %d px\r\nWindow    %d x %d px    %u DPI\r\nSources    %d    DWM regions    %d    Updates    %u\r\n"),
                ModeText(enabled,power,preview),power,preview.Inset(),b.width,b.height,dpi,
                preview.Sources(),preview.Count(),preview.Submits());
            const auto n=std::wcslen(info);
            swprintf_s(info+n,std::size(info)-n,L"DWM    %ls    0x%08X\r\n",preview.Note(),unsigned(preview.Error()));
        }

        void DesktopInfo(HWND lens,bool enabled) noexcept
        {
            const auto n=std::wcslen(info);
            SIZE size{};
            const auto hr=enabled?desktop::Probe(lens,size):S_FALSE;
            const auto note=!enabled?Text(L"已关闭",L"Off"):FAILED(hr)?
                Text(L"不可用",L"Unavailable"):Text(L"可用",L"Available");
            swprintf_s(info+n,std::size(info)-n,Text(L"桌面图标源    %ls    %ld × %ld px    0x%08X\r\n",
                L"Desktop source    %ls    %ld x %ld px    0x%08X\r\n"),note,size.cx,size.cy,unsigned(hr));
        }

        void DragInfo(int moving,int full) noexcept
        {
            const auto n=std::wcslen(info);
            swprintf_s(info+n,std::size(info)-n,Text(L"拖动自检    移动 %d 个区域    停下 %d 个区域\r\n",
                L"Drag check    moving %d regions    at rest %d regions\r\n"),moving,full);
        }

        void FrameInfo(bool shown,const wchar_t* stage,DWORD error)
        {
            const auto n=std::wcslen(info);
            swprintf_s(info+n,std::size(info)-n,L"%ls    %ls    Win32 %lu\r\n",
                       shown?Text(L"高光层",L"Highlights"):Text(L"隐藏",L"Hidden"),stage,error);
        }
        void FocusInfo(const wchar_t* mode,bool active,const wchar_t* stage,HRESULT error,bool transitions)
        {
            const auto n=std::wcslen(info);
            swprintf_s(info+n,std::size(info)-n,
                Text(L"质感    %ls    柔焦层    %ls    动画    %ls\r\n%ls    0x%08X\r\n",
                     L"Finish    %ls    Backdrop    %ls    Motion    %ls\r\n%ls    0x%08X\r\n"),
                mode,active?L"ON":L"OFF",transitions?L"ON":L"OFF",stage,unsigned(error));
        }
        void EdgeInfo(int passed)
        {
            const auto n=std::wcslen(info);
            swprintf_s(info+n,std::size(info)-n,Text(L"窗口边缘自检    %d / 6\r\n",L"Window edge checks    %d / 6\r\n"),passed);
        }
        void Format(wchar_t (&out)[2800],int result,DWORD error) const noexcept
        {
            swprintf_s(out,L"%ls    %ls %d\r\n%ls",Title,Text(L"结果",L"Result"),result,info);
            if (error)
            {
                const auto n=std::wcslen(out);
                swprintf_s(out+n,std::size(out)-n,L"\r\n%ls    Win32 %lu (0x%08lX)\r\n",call,error,error);
            }
        }
        void Report(HWND owner,DWORD error) const noexcept
        {
            wchar_t details[2800]{};
            Format(details,int(phase),error);
            MessageBoxW(owner,details,Title,MB_OK|MB_ICONWARNING);
        }
        void Save(int result,DWORD error) const noexcept
        {
            wchar_t report[2800]{},filename[160]{};
            Format(report,result,error);
            SYSTEMTIME time{};
            GetLocalTime(&time);
            swprintf_s(filename,L"LiquidGlass-Check-%04u%02u%02u-%02u%02u%02u-%lu.txt",
                unsigned(time.wYear),unsigned(time.wMonth),unsigned(time.wDay),
                unsigned(time.wHour),unsigned(time.wMinute),unsigned(time.wSecond),GetCurrentProcessId());
            auto file=CreateFileW(filename,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if (file!=INVALID_HANDLE_VALUE)
            {
                const wchar_t bom=0xFEFF;
                DWORD n{};
                DWORD size=DWORD(sizeof(wchar_t)*std::wcslen(report));
                bool written=WriteFile(file,&bom,sizeof(bom),&n,nullptr) && n==sizeof(bom) &&
                             WriteFile(file,report,size,&n,nullptr) && n==size;
                CloseHandle(file);
                if (written) return;
            }
            MessageBoxW(nullptr,report,Text(L"未能写入自检文件，按 Ctrl+C 复制",L"Could not save the report. Press Ctrl+C to copy"),
                        MB_OK|MB_ICONINFORMATION);
        }
    };
}
