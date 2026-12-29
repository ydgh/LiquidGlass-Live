#pragma once
#include "Optics.h"
#include <algorithm>
#include <array>

namespace live::coverage
{
    // Half-open rectangles in physical lens pixels. Assign front-to-back in
    // source space, *before* mapping through the lens. A hidden window can
    // never lend pixels from underneath a nearer window.
    constexpr int maxWindows=8;
    constexpr int maxAreas=96;
    constexpr int maxViews=512;

    inline bool Valid(Rect r) noexcept { return r.x0<r.x1 && r.y0<r.y1; }
    inline int Area(Rect r) noexcept { return Valid(r)?(r.x1-r.x0)*(r.y1-r.y0):0; }
    inline bool Equal(Rect a,Rect b) noexcept
    {
        return a.x0==b.x0 && a.y0==b.y0 && a.x1==b.x1 && a.y1==b.y1;
    }
    inline Rect Intersect(Rect a,Rect b) noexcept
    {
        return {std::max(a.x0,b.x0),std::max(a.y0,b.y0),
                std::min(a.x1,b.x1),std::min(a.y1,b.y1)};
    }

    struct Areas
    {
        std::array<Rect,maxAreas> rects{};
        int count{};

        bool Add(Rect r) noexcept
        {
            if (!Valid(r)) return true;
            if (count>=maxAreas) return false;
            rects[count++]=r;
            return true;
        }
        bool operator==(const Areas& other) const noexcept
        {
            if (count!=other.count) return false;
            for (int i=0;i<count;++i) if (!Equal(rects[i],other.rects[i])) return false;
            return true;
        }
        int Pixels() const noexcept
        {
            int sum=0;
            for (int i=0;i<count;++i) sum+=Area(rects[i]);
            return sum;
        }
    };

    struct Partition
    {
        Areas open,visible;
        bool limited{};
        explicit Partition(Box b) noexcept { open.Add({0,0,b.width,b.height}); }

        // Subtract the exposed part even for a moving, blocked or unsupported
        // window. A limit drops unclassified space, never an occluder.
        bool Take(Rect front,bool eligible) noexcept
        {
            Areas next;
            bool overlap=false;
            const int before=visible.count;
            for (int i=0;i<open.count;++i)
            {
                const auto a=open.rects[i];
                const auto cut=Intersect(a,front);
                if (!Valid(cut))
                {
                    if (!next.Add(a)) limited=true;
                    continue;
                }
                overlap=true;
                if (eligible && !visible.Add(cut)) limited=true;
                if (!next.Add({a.x0,a.y0,a.x1,cut.y0}) ||
                    !next.Add({a.x0,cut.y1,a.x1,a.y1}) ||
                    !next.Add({a.x0,cut.y0,cut.x0,cut.y1}) ||
                    !next.Add({cut.x1,cut.y0,a.x1,cut.y1})) limited=true;
            }
            if (overlap || limited) open=next;
            if (limited) open.count=0;
            return visible.count>before;
        }
    };

    // Map shared endpoints with exactly the same rounding on both sides.
    // Clipping independent widths causes a 1px crack at fractional boundaries.
    inline int Project(int value,int a,int b,int u,int v) noexcept
    {
        return u+((value-a)*(v-u)+(b-a)/2)/(b-a);
    }
    inline bool Clip(const Facet& band,Rect area,Facet& piece) noexcept
    {
        const Rect s=band.src,d=band.dst;
        Rect t=Intersect(s,area);
        if (!Valid(t)) return false;
        if (Equal(s,t)) { piece=band; return true; }
        Rect q{Project(t.x0,s.x0,s.x1,d.x0,d.x1),Project(t.y0,s.y0,s.y1,d.y0,d.y1),
               Project(t.x1,s.x0,s.x1,d.x0,d.x1),Project(t.y1,s.y0,s.y1,d.y0,d.y1)};
        if (!Valid(q)) return false;
        piece={q,t};
        return true;
    }
}
