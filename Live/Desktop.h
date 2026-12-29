#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <cwchar>

namespace live::desktop
{
    // Only accept the visible top-level Explorer window that hosts the icon
    // view. Do not read the list items, send Explorer messages or alter icons.
    inline bool ShellClass(const wchar_t* name) noexcept
    {
        return !_wcsicmp(name,L"Progman") || !_wcsicmp(name,L"WorkerW");
    }
    inline bool HostsIcons(HWND w,HWND shell) noexcept
    {
        if (!shell || !w || !IsWindowVisible(w) || IsIconic(w)) return false;
        DWORD pid{},owner{};
        if (!GetWindowThreadProcessId(shell,&owner) || !GetWindowThreadProcessId(w,&pid) || pid!=owner)
            return false;
        HWND view=FindWindowExW(w,nullptr,L"SHELLDLL_DefView",nullptr);
        if (!view || !IsWindowVisible(view)) return false;
        HWND list=FindWindowExW(view,nullptr,L"SysListView32",nullptr);
        if (!list || !IsWindowVisible(list) || !GetWindowThreadProcessId(list,&pid) || pid!=owner)
            return false;
        DWORD affinity{};
        if (GetWindowDisplayAffinity(w,&affinity) && affinity!=WDA_NONE) return false;
        DWORD cloak{};
        return FAILED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloak,sizeof(cloak))) || !cloak;
    }

    // Used only by diagnostics. The ordinary preview still clips ownership
    // front to back, so this lookup can never show desktop through another app.
    inline HWND Find() noexcept
    {
        HWND shell=GetShellWindow();
        if (!shell) return nullptr;
        wchar_t name[64]{};
        if (GetClassNameW(shell,name,64) && ShellClass(name) && HostsIcons(shell,shell)) return shell;
        HWND w{};
        for (int i=0;i<512;++i)
        {
            w=FindWindowExW(nullptr,w,L"WorkerW",nullptr);
            if (!w) break;
            if (HostsIcons(w,shell)) return w;
        }
        return nullptr;
    }
    inline HRESULT Probe(HWND lens,SIZE& size) noexcept
    {
        size={};
        HWND source=Find();
        if (!source) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        HTHUMBNAIL handle{};
        auto hr=DwmRegisterThumbnail(lens,source,&handle);
        if (FAILED(hr) || !handle) return FAILED(hr)?hr:E_FAIL;
        hr=DwmQueryThumbnailSourceSize(handle,&size);
        DwmUnregisterThumbnail(handle);
        if (SUCCEEDED(hr) && (size.cx<=0 || size.cy<=0)) return E_INVALIDARG;
        return hr;
    }
}
