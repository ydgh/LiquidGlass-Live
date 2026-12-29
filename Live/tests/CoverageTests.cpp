#include "Coverage.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using namespace live;
using namespace live::coverage;
namespace
{
    void Check(bool ok,const char* reason)
    {
        if (!ok) { std::fprintf(stderr,"FAIL %s\n",reason); std::exit(1); }
    }

    bool Inside(Rect a,int x,int y) { return x>=a.x0 && x<a.x1 && y>=a.y0 && y<a.y1; }

    int Split(Box b,int power,bool moving)
    {
        Profile lens;
        lens.Build(b,power,moving);
        int cases=0;
        for (bool vertical:{true,false})
        {
            for (int split=-1;split<=(vertical?b.width:b.height)+1;++split)
            {
                Rect a{0,0,vertical?split:b.width,vertical?b.height:split};
                Rect c{vertical?split:0,vertical?0:split,b.width,b.height};
                int pieces=0;
                for (int i=0;i<lens.count;++i)
                {
                    auto f=lens.facets[i];
                    Facet l{},r{};
                    const bool left=Clip(f,a,l),right=Clip(f,c,r);
                    Check(left || right,"no missing facet");
                    pieces+=int(left)+int(right);
                    if (left && right)
                    {
                        Check(Area(l.src)+Area(r.src)==Area(f.src),"source conservation");
                        Check(Area(l.dst)+Area(r.dst)==Area(f.dst),"destination conservation");
                        Check(!Valid(Intersect(l.src,r.src)) && !Valid(Intersect(l.dst,r.dst)),"disjoint");
                        Check(vertical?l.dst.x1==r.dst.x0:l.dst.y1==r.dst.y0,"shared endpoint");
                        Check(vertical?l.src.x1==split && r.src.x0==split:l.src.y1==split && r.src.y0==split,
                              "exact visible ownership");
                    }
                    else
                    {
                        const auto& one=left?l:r;
                        Check(Equal(one.src,f.src) && Equal(one.dst,f.dst),"uncut regions identical");
                    }
                }
                Check(pieces>=lens.count && pieces<=maxViews,"two window capacity");
                ++cases;
            }
        }
        return cases;
    }

    void Stacks()
    {
        const Box b{72,54,16};
        std::mt19937 rng(0x16b3a);
        auto roll=[&](int n){ return int(rng()%n); };
        for (int round=0;round<2048;++round)
        {
            Partition parts(b);
            std::array<Rect,maxWindows> input{};
            std::array<bool,maxWindows> enabled{};
            std::array<int,maxAreas> ownership{};
            for(int i=0;i<maxWindows;++i)
            {
                int x=roll(95)-26,y=roll(75)-23;
                input[i]=i==maxWindows-1?Rect{0,0,b.width,b.height}:Rect{x,y,x+1+roll(75),y+1+roll(58)};
                enabled[i]=roll(3)>0;
                int first=parts.visible.count;
                parts.Take(input[i],enabled[i]);
                for(int j=first;j<parts.visible.count;++j) ownership[j]=i;
            }
            Check(!parts.limited && !parts.open.count,"stack partition");
            std::vector<int> labels(b.width*b.height,-1);
            for(int j=0;j<parts.visible.count;++j)
            {
                auto r=parts.visible.rects[j];
                Check(Valid(r) && r.x0>=0 && r.y0>=0 && r.x1<=b.width && r.y1<=b.height,"inside");
                for (int y=r.y0;y<r.y1;++y)
                    for (int x=r.x0;x<r.x1;++x)
                    {
                        auto& id=labels[y*b.width+x];
                        Check(id==-1,"no duplicate ownership");
                        id=ownership[j];
                    }
            }
            for (int y=0;y<b.height;++y)
                for (int x=0;x<b.width;++x)
                {
                    int top=0;
                    while (!Inside(input[top],x,y)) ++top;
                    Check(labels[y*b.width+x]==(enabled[top]?top:-1),"occlusion matches front-to-back oracle");
                }
        }
        Partition many({600,200,12});
        for (int x=1;x<500 && !many.limited;x+=2) many.Take({x,0,x+1,200},false);
        Check(many.limited && !many.open.count && !many.Take({0,0,600,200},true),
              "fragment limit does not expose a hidden source");
    }
}

int main()
{
    int cases=0;
    for(auto f:{Form::Panel,Form::Pill,Form::Circle})
        for(int dpi:{72,96,120,144,192,288,480})
            for(int power:{5,25,75,100})
                for (bool moving:{false,true}) cases+=Split(SizeFor(f,dpi),power,moving);
    Stacks();
    std::printf("%d cross-window splits and 2048 occlusion stacks passed. No geometric cracks, overlaps or hidden samples.\n",cases);
}
