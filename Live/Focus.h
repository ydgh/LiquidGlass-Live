#pragma once
#include "Coverage.h"
#include <windows.h>

namespace live
{
    enum class Focus { Sharp, Soft, Diffuse };

    // The live thumbnail stays in front of the filtered host backdrop. Retain
    // more of the actual distortion at the rim so highlights follow the bend.
    inline BYTE SharpWeight(Focus mode,const Profile& profile,const Facet& f) noexcept
    {
        if (mode==Focus::Sharp || !profile.inset) return 255;
        const int shift=std::max({f.src.x0-f.dst.x0,f.src.y0-f.dst.y0,
                                  f.dst.x1-f.src.x1,f.dst.y1-f.src.y1});
        const float rim=std::clamp(float(shift)/profile.inset,0.f,1.f);
        return BYTE(std::lround(mode==Focus::Soft ? 175.f+30.f*rim : 91.f+67.f*rim));
    }

    class Backdrop
    {
        struct Impl;
        Impl* m_ptr{};
        HWND m_owner{};
        HRESULT m_error{S_OK};
        const wchar_t* m_status{L"Off"};
        bool m_allowed{},m_active{},m_compat{};

    public:
        Backdrop()=default;
        Backdrop(const Backdrop&)=delete;
        Backdrop& operator=(const Backdrop&)=delete;
        ~Backdrop() noexcept { Close(); }

        void Setup(HWND window,bool compatibility) noexcept;
        void CheckSettings() noexcept;
        void Sync(Box b,bool show,float opacity=1.f,const coverage::Areas* areas=nullptr) noexcept;
        void Close() noexcept;
        bool Available() const noexcept { return m_allowed; }
        bool Active() const noexcept { return m_active; }
        HRESULT Error() const noexcept { return m_error; }
        const wchar_t* Status() const noexcept { return m_status; }
    };
}
