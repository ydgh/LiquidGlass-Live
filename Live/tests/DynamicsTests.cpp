#include "Dynamics.h"
#include <cstdio>
#include <cstdlib>

namespace
{
    using namespace live;
    void Check(bool ok,const char* note)
    {
        if (!ok) { std::fprintf(stderr,"FAIL %s\n",note); std::exit(1); }
    }
    bool Between(int x,int a,int b)
    {
        return x>=std::min(a,b) && x<=std::max(a,b);
    }
    void Verify(Box b,int strength)
    {
        Check(!(b.width%2) && !(b.height%2),"exact center");
        Check(b.radius>0 && b.radius*2<=std::min(b.width,b.height),"corner radius");
        Profile p;
        p.Build(b,strength);
        Check(p.count>0 && p.count<=int(p.facets.size()),"bounded thumbnails");
        auto c=p.facets[p.count-1];
        Check(c.src.x0==c.dst.x0 && c.src.y0==c.dst.y0 && c.src.x1==c.dst.x1 &&
              c.src.y1==c.dst.y1 && c.src.x1>c.src.x0 && c.src.y1>c.src.y0,"undistorted center");
        int axis=0;
        for (int i=0;i<p.count;++i)
        {
            auto [d,s]=p.facets[i];
            Check(s.x0<s.x1 && s.y0<s.y1 && d.x0<d.x1 && d.y0<d.y1,"no collapsed rectangles");
            if (d.x0<=b.width/2 && b.width/2<d.x1)
            {
                axis+=d.y1-d.y0;
                const int step=(s.y0-d.y0)-(s.y1-d.y1);
                const int bound=(p.inset+Profile::limit-1)/Profile::limit;
                Check(step>=0 && step<=bound,"bounded radial displacement change");
            }
        }
        Check(axis==b.height,"full height");
    }
}
int main()
{
    int cases=0,frames=0;
    for (int dpi=72;dpi<=480;++dpi)
        for (auto a:{Form::Panel,Form::Pill,Form::Circle})
            for (auto b:{Form::Panel,Form::Pill,Form::Circle})
            {
                if (a==b) continue;
                const auto from=SizeFor(a,dpi),to=SizeFor(b,dpi);
                Morph m;
                constexpr std::uint64_t t0=0xffffffffull-33;
                m.Start(from,to,t0);
                Check(EqualBox(m.Sample(t0),from) && EqualBox(m.Sample(t0+Morph::duration),to) &&
                    EqualBox(m.Sample(t0+9999),to),"endpoints across tick wrap");
                Check(m.Pulse(t0)==0.f && m.Pulse(t0+Morph::duration/2)==1.f &&
                    m.Pulse(t0+Morph::duration)==0.f,"press envelope");
                auto prev=from;
                for (int i=0;i<=Morph::duration;i+=9)
                {
                    const auto now=m.Sample(t0+i);
                    Check(Between(now.width,prev.width,to.width) && Between(now.height,prev.height,to.height) &&
                          Between(now.radius,from.radius,to.radius),"no extent overshoot");
                    Verify(now,75);
                    prev=now;
                    ++frames;
                }
                const auto middle=m.Sample(t0+137);
                Check(!EqualBox(middle,from) && !EqualBox(middle,to),"intermediate contour");
                m.Start(middle,from,t0+137);
                Check(EqualBox(m.Sample(t0+137),middle) && EqualBox(m.Sample(t0+137+Morph::duration),from),
                    "retarget from the visible shape");
                ++cases;
            }
    std::printf("%d morphs, %d frames passed. Centers, retargeting and radial sampling checked.\n",cases,frames);
}
