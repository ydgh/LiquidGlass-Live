#pragma once
#include <windows.h>
#include <cwchar>

namespace live
{
    inline constexpr wchar_t WindowClass[]=L"LiquidGlass.Live.Single";
    inline constexpr wchar_t CheckClass[]=L"LiquidGlass.Live.Check";
    inline constexpr wchar_t LockName[]=L"Local\\LiquidGlass.Live.Surface.30C16592";
    inline constexpr UINT OpenGrid=WM_APP+142;
    inline constexpr UINT OpenDemo=WM_APP+143;
    inline constexpr UINT Reveal=WM_APP+145;
    enum class Ownership { Owner, Other, Error };

    class Instance
    {
        HANDLE m_lock{};
        bool m_owner{};
        DWORD m_error{};
    public:
        Instance()=default;
        Instance(Instance const&)=delete;
        Instance& operator=(Instance const&)=delete;

        ~Instance()
        {
            if (m_owner) ReleaseMutex(m_lock);
            if (m_lock) CloseHandle(m_lock);
        }

        Ownership Wait(DWORD timeout) noexcept
        {
            if (!m_lock) return Ownership::Error;
            if (m_owner) return Ownership::Owner;
            auto result=WaitForSingleObject(m_lock,timeout);
            if (result==WAIT_TIMEOUT) return Ownership::Other;
            if (result==WAIT_OBJECT_0 || result==WAIT_ABANDONED)
            {
                m_owner=true;
                return Ownership::Owner;
            }
            m_error=GetLastError();
            return Ownership::Error;
        }

        Ownership Acquire(const wchar_t* name,DWORD timeout) noexcept
        {
            if (m_lock) return Wait(timeout);
            SetLastError(ERROR_SUCCESS);
            m_lock=CreateMutexW(nullptr,TRUE,name);
            const DWORD cause=GetLastError();
            if (!m_lock)
            {
                m_error=cause;
                return Ownership::Error;
            }
            if (cause==ERROR_ALREADY_EXISTS) return Wait(timeout);
            m_owner=true;
            return Ownership::Owner;
        }

        Ownership Begin(bool check,bool grid,bool demo) noexcept
        {
            auto status=Acquire(LockName,0);
            for (unsigned i=0;status==Ownership::Other && !check && i<60;++i)
            {
                HWND existing=FindWindowW(WindowClass,nullptr);
                if (existing && IsWindowVisible(existing))
                {
                    if (IsIconic(existing)) ShowWindowAsync(existing,SW_RESTORE);
                    PostMessageW(existing,Reveal,0,0);
                    if (grid || demo) PostMessageW(existing,demo?OpenDemo:OpenGrid,0,0);
                    if (!SetForegroundWindow(existing)) FlashWindow(existing,TRUE);
                    return Ownership::Other;
                }
                status=Wait(40);
            }
            return status;
        }

        DWORD Error() const noexcept { return m_error; }
    };
}
