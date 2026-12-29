#pragma once
#include "Optics.h"
#include <cstdint>

namespace live
{
    inline bool EqualBox(Box a,Box b) noexcept
    {
        return a.width==b.width && a.height==b.height && a.radius==b.radius;
    }

    // Retarget from the displayed contour. Even extents keep the screen center exact,
    // including on monitors whose desktop coordinates are negative.
    class Morph
    {
        Box m_start{},m_goal{};
        std::uint64_t m_time{};
    public:
        static constexpr int duration=288;
        void Start(Box from,Box to,std::uint64_t now) noexcept
        {
            m_start=from;
            m_goal=to;
            m_time=now;
        }

        float Pulse(std::uint64_t now) const noexcept
        {
            if (now<=m_time || now-m_time>=duration) return 0.f;
            const float t=float(now-m_time)/duration;
            return 4.f*t*(1.f-t);
        }

        Box Sample(std::uint64_t now) const noexcept
        {
            if (now<=m_time) return m_start;
            if (now-m_time>=duration) return m_goal;
            const double t=double(now-m_time)/duration;
            const double k=t*t*t*(10.0+t*(-15.0+6.0*t));
            auto mix=[k](int a,int b){return int(std::lround(a+(b-a)*k));};
            const int w=2*mix(m_start.width/2,m_goal.width/2);
            const int h=2*mix(m_start.height/2,m_goal.height/2);
            const int r=std::min(std::min(w,h)/2,mix(m_start.radius,m_goal.radius));
            return {w,h,r};
        }
    };
}
