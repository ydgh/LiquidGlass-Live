#pragma once
#include <windows.h>

namespace live
{
    [[noreturn]] inline void Fail()
    {
        auto e=GetLastError();
        throw e?e:DWORD(ERROR_GEN_FAILURE);
    }
    inline void Require(bool ok) { if (!ok) Fail(); }
}
