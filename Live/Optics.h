#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace live
{
    enum class Form { Panel, Pill, Circle };
    struct Box { int width{},height{},radius{}; };

    inline Box SizeFor(Form form,int dpi)
    {
        auto units=[dpi](int n){ return 2*((n*std::clamp(dpi,72,480)+96)/192); };
        if (form==Form::Circle) return {units(244),units(244),units(244)/2};
        if (form==Form::Pill) return {units(392),units(136),units(136)/2};
        return {units(384),units(224),units(56)};
    }

    struct Rect { int x0,y0,x1,y1; };
    struct Facet { Rect dst,src; };
    struct Profile
    {
        static constexpr int limit=32;
        std::array<Facet,limit*4+1> facets{};
        int count{},depth{},inset{};

        static int Corner(int r,int d) noexcept
        {
            if (d>=r) return 0;
            double y=r-d-0.5;
            return int(std::ceil(r-std::sqrt(r*r-y*y)-0.5));
        }

        void Pair(int across,int along,int radius,int a,int b,int s,int t,int cut,int sampleCut,
                  double fitEdge,double fitSource,bool vertical) noexcept
        {
            const int edge=std::max(cut,Corner(radius,a));
            // Fit the tangential scale near the middle of each merged group.
            // Keep the shared boundaries along the normal exactly as before.
            const double offset=(edge-fitEdge)*(across-2*fitSource)/(across-2*fitEdge);
            const int mapped=std::max(sampleCut,int(std::lround(fitSource+offset)));
            if (2*edge>=across || 2*mapped>=across) return;
            auto add=[&](int y0,int y1,int v0,int v1)
            {
                if (vertical)
                    facets[count++]={{y0,edge,y1,across-edge},{v0,mapped,v1,across-mapped}};
                else
                    facets[count++]={{edge,y0,across-edge,y1},{mapped,v0,across-mapped,v1}};
            };
            add(a,b,s,t);
            add(along-b,along-a,along-t,along-s);
        }

        void Build(Box box,int power,bool moving=false) noexcept
        {
            count=depth=inset=0;
            if (power<=0) return;
            const int r=box.radius;
            // Use the same contour during an entire morph, including the last circular frame.
            // Spend strips on changes of magnification. At rest and inset <= limit, each band
            // lets go of at most one pixel of radial displacement on either axis.
            // Cap the optical rim separately from the outline radius. Otherwise a
            // circle would magnify most of its face, swallowing fine central details.
            const double rim=std::min(double(r),0.128*(box.width+box.height));
            const double strength=0.01*std::min(power,100);
            depth=std::min(std::min(box.width,box.height)/2-1,
                int(std::lround(rim*(0.64+0.16*strength*strength))));
            inset=std::clamp(int(std::lround(rim*0.38*strength)),1,depth/2);
            const int n=std::min({limit,depth-inset,std::max(inset,std::min(18,(depth+2)/3))});
            // Always compute the same optical knots. During motion, combine
            // adjacent strips without changing the rim shift or center size.
            struct Knot { int d,s; };
            std::array<Knot,limit+1> knots{};
            int a=0,s=inset,used=0;
            knots[0]={a,s};
            for (int i=1;i<=n;++i)
            {
                const int remaining=(inset*(n-i)+n/2)/n;
                const double fraction=1.-std::pow(1.-double(i)/n,0.76);
                const int b=std::clamp(int(std::lround(depth*fraction)),
                    std::max(a+1,s+1-remaining),depth-(n-i)-remaining);
                const int t=b+remaining;
                if (s==a && t==b && a>=Corner(r,a)) break;
                knots[++used]={b,t};
                a=b;
                s=t;
            }
            // A capsule and especially a disk have more curved perimeter.
            // Keep extra strips there to avoid cutting into the rounded sides.
            const bool roundEnds=2*r>=std::min(box.width,box.height);
            const int budget=roundEnds?(box.width==box.height?11:10):8;
            const int groups=moving?std::min(used,budget):used;
            int from=0;
            for (int i=1;i<=groups;++i)
            {
                const int to=(i*used+groups/2)/groups;
                const auto u=knots[from],v=knots[to];
                const double midD=0.5*(u.d+knots[to-1].d);
                const double midS=0.5*(u.s+knots[to-1].s);
                Pair(box.width,box.height,r,u.d,v.d,u.s,v.s,u.d,u.s,midD,midS,false);
                Pair(box.height,box.width,r,u.d,v.d,u.s,v.s,v.d,v.s,midD,midS,true);
                from=to;
            }
            Rect center{a,a,box.width-a,box.height-a};
            facets[count++]={center,center};
        }
    };
}
