#include "Instance.h"
#include <cstdio>
#include <cstdlib>

namespace
{
    void Check(bool ok,const char* condition)
    {
        if (!ok)
        {
            std::fprintf(stderr,"Failed: %s\n",condition);
            std::exit(1);
        }
    }
}

int main()
{
    wchar_t id[128]{};
    swprintf_s(id,L"Local\\LiquidGlass.Unit.%lu",GetCurrentProcessId());
    {
        live::Instance first;
        Check(first.Acquire(id,0)==live::Ownership::Owner,"first acquires");
        HANDLE process=OpenMutexW(SYNCHRONIZE,FALSE,id);
        Check(process!=nullptr,"mutex lives while the lens is open");
        CloseHandle(process);
        DWORD code{};
        auto thread=CreateThread(nullptr,0,[](void* name) -> DWORD
        {
            live::Instance second;
            return second.Acquire(static_cast<const wchar_t*>(name),0)==live::Ownership::Other ? 1u : 0u;
        },id,0,nullptr);
        Check(thread!=nullptr,"launch race thread");
        Check(WaitForSingleObject(thread,5000)==WAIT_OBJECT_0,"bounded wait");
        Check(GetExitCodeThread(thread,&code)!=FALSE && code==1,"second launch blocked");
        CloseHandle(thread);
    }
    live::Instance later;
    Check(later.Acquire(id,0)==live::Ownership::Owner,"reopens after exit");
    std::puts("Single instance ownership and restart passed.");
}
