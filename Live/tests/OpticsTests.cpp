#include "Focus.h"
#include <cstdio>
#include <cstdlib>
namespace
{
    using namespace live;
    void Check(bool ok,const char* text)
    {
        if (!ok)
        {
            std::fprintf(stderr,"FAIL %s\n",text);
            std::exit(1);
        }
    }
    bool Overlaps(Rect a,Rect b)
    {
        return a.x0<b.x1 && a.x1>b.x0 && a.y0<b.y1 && a.y1>b.y0;
    }
    bool Fits(Rect p,Box b)
    {
        return p.x0>=0 && p.y0>=0 && p.x0<p.x1 && p.y0<p.y1 && p.x1<=b.width && p.y1<=b.height;
    }
    void Transition(Form form)
    {
        const auto box=SizeFor(form,144);
        Profile a,b;
        a.Build(box,75);
        b.Build(box,75,true);
        auto sample=[](const Facet& f,double x,double y)
        {
            const auto& r=f.dst;
            const auto& s=f.src;
            return std::array<double,2>{s.x0+(x-r.x0)*(s.x1-s.x0)/(r.x1-r.x0),
                                        s.y0+(y-r.y0)*(s.y1-s.y0)/(r.y1-r.y0)};
        };
        int total=0,mapped=0;
        double squared=0;
        // Compare only the curved rim. Do not let the unchanged flat center
        // dominate the quality measurement. Track uncovered corners separately.
        for (int i=0;i<a.count-1;++i)
        {
            const auto& f=a.facets[i];
            for (int y=f.dst.y0;y<f.dst.y1;++y)
                for (int x=f.dst.x0;x<f.dst.x1;++x)
                {
                    ++total;
                    for (int j=0;j<b.count;++j)
                    {
                        const auto& g=b.facets[j];
                        if (x<g.dst.x0 || x>=g.dst.x1 || y<g.dst.y0 || y>=g.dst.y1) continue;
                        const auto p=sample(f,x+.5,y+.5),q=sample(g,x+.5,y+.5);
                        const double dx=p[0]-q[0],dy=p[1]-q[1];
                        squared+=dx*dx+dy*dy;
                        ++mapped;
                        break;
                    }
                }
        }
        Check(total>0 && mapped>0,"positive rim area");
        const double rms=std::sqrt(squared/mapped);
        std::printf("Form %d: drag rim RMS %.3f px, retained %.2f%% of detailed rim pixels.\n",
            int(form),rms,100.*mapped/total);
        Check(rms<0.75 && mapped*100>=96*total,"drag to rest error and corner coverage");
    }
    int Exercise(Form form,int dpi,int power,bool moving)
    {
        auto box=SizeFor(form,dpi);
        Profile p;
        p.Build(box,power,moving);
        if (moving && power>0)
        {
            Profile still;
            still.Build(box,power);
            const int cap=form==Form::Panel?33:form==Form::Pill?41:45;
            Check(p.count<=cap && p.count<=still.count,"bounded drag path for this contour");
            Check(p.inset==still.inset && p.depth==still.depth,"drag keeps optical power");
            auto a=p.facets[p.count-1].dst,b=still.facets[still.count-1].dst;
            Check(a.x0==b.x0 && a.x1==b.x1 && a.y0==b.y0 && a.y1==b.y1,"drag keeps native center");
        }
        if (power<=0)
        {
            Check(!p.count && !p.inset,"zero clears every DWM region");
            return 0;
        }
        Check(p.count>1 && p.count<=int(p.facets.size()),"bounded region count");
        auto c=p.facets[p.count-1];
        Check(c.src.x0==c.dst.x0 && c.src.x1==c.dst.x1 && c.src.y0==c.dst.y0 &&
              c.src.y1==c.dst.y1 && c.src.x0*2<box.width && c.src.y0*2<box.height,"unscaled center");
        Check(SharpWeight(Focus::Sharp,p,c)==255 && SharpWeight(Focus::Soft,p,c)==175 &&
              SharpWeight(Focus::Diffuse,p,c)==91,"focus weights in the center");
        int minX=box.width,minY=box.height;
        for (int i=0;i<p.count;++i)
        {
            auto [d,s]=p.facets[i];
            Check(Fits(d,box) && Fits(s,box),"positive and bounded");
            if (i<p.count-1)
            {
                auto soft=SharpWeight(Focus::Soft,p,p.facets[i]);
                auto diffuse=SharpWeight(Focus::Diffuse,p,p.facets[i]);
                Check(soft==SharpWeight(Focus::Soft,p,p.facets[i^1]) &&
                    diffuse==SharpWeight(Focus::Diffuse,p,p.facets[i^1]),"balanced opposite facets");
                Check(diffuse<=soft && soft<255 && diffuse>=91,"ordered focus");
            }
            const auto dx=std::min(d.x0,box.width-d.x1),dy=std::min(d.y0,box.height-d.y1);
            Check(dx>=Profile::Corner(box.radius,dy),"rounded boundary");
            minX=std::min(minX,s.x0);
            minY=std::min(minY,s.y0);
            for (int j=0;j<i;++j)
            {
                Check(!Overlaps(s,p.facets[j].src),"a source pixel belongs to only one region");
                Check(!Overlaps(d,p.facets[j].dst),"no overlapping destinations");
            }
        }
        Check(p.inset==minX && p.inset==minY,"equal bend at opposite sides");
        for (bool y:{false,true})
        {
            int source=0,dest=0;
            for (int i=0;i<p.count;++i)
            {
                auto [d,s]=p.facets[i];
                if (y ? d.x0<=box.width/2 && box.width/2<d.x1 : d.y0<=box.height/2 && box.height/2<d.y1)
                {
                    source+=y?s.y1-s.y0:s.x1-s.x0;
                    dest+=y?d.y1-d.y0:d.x1-d.x0;
                }
            }
            Check(dest==(y?box.height:box.width) && source+2*p.inset==dest,"continuous through both axes");
        }
        return p.count;
    }
}
int main()
{
    for (auto f:{Form::Panel,Form::Pill,Form::Circle}) Transition(f);
    int n=0,peak=0;
    for (auto shape:{Form::Panel,Form::Pill,Form::Circle})
        for (int dpi=72;dpi<=480;++dpi)
            for (int power=-5;power<=105;power+=5)
            {
                for(bool moving:{false,true})
                {
                    peak=std::max(peak,Exercise(shape,dpi,power,moving));
                    ++n;
                }
            }
    std::printf("%d geometries passed. Max regions %d. Disjoint source and destination, 1:1 center, rounded clip and full axes.\n",n,peak);
}
