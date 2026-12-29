#include "Lighting.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
    void Require(bool ok,const char* check)
    {
        if (!ok)
        {
            std::fprintf(stderr,"FAIL %s\n",check);
            std::exit(1);
        }
    }

    int Green(std::uint32_t pixel,int background)
    {
        return int((pixel>>8)&255u)+(background*(255-int(pixel>>24))+127)/255;
    }

    void Check(live::Form form,int dpi)
    {
        auto b=live::SizeFor(form,dpi);
        auto g=live::SurfaceSize(b,dpi);
        Require(g.width==b.width+2*g.pad && g.height==b.height+2*g.pad,"symmetric bounds");
        std::vector<std::uint32_t> out(g.width*g.height);
        live::Lighting light;
        light.Prepare(out.data(),b,g,75);
        auto at=[&](int x,int y){return out.at((y+g.pad)*g.width+x+g.pad);};
        for (std::uint32_t pixel:out)
        {
            auto alpha=pixel>>24;
            Require(((pixel>>16)&255u)<=alpha && ((pixel>>8)&255u)<=alpha && (pixel&255u)<=alpha,
                "premultiplied BGRA");
        }
        for(int x=0;x<g.width;++x)
            Require(out[x]==0 && out[(g.height-1)*g.width+x]==0,"shadow fits vertically");
        for(int y=0;y<g.height;++y)
            Require(out[y*g.width]==0 && out[(y+1)*g.width-1]==0,"shadow fits horizontally");
        int alpha=int(at(b.width/2,b.height/2)>>24);
        Require(alpha>=7 && alpha<=48,"transparent center");
        Require((at(0,0)>>24)<12u,"rounded corners");
        int depth=std::max(6,dpi/8);
        for(int i=0;i<4;++i)
        {
            int white=255,dark=15;
            for(int j=-depth;j<=depth;++j)
            {
                int x=i<2?b.width/2:(i==2?j:b.width-1-j);
                int y=i<2?(i==0?j:b.height-1-j):b.height/2;
                auto pixel=at(x,y);
                white=std::min(white,Green(pixel,255));
                dark=std::max(dark,Green(pixel,15));
            }
            Require(white<=198,"visible on white");
            Require(dark>=117,"visible on dark");
        }
        auto prior=out;
        for (auto x:{-1.f,0.f,0.63f,1.f})
        {
            light.Render(out.data(),x,-0.66f);
            Require(out!=prior,"specular response");
            for (size_t i=0;i<out.size();++i)
            {
                auto pixel=out[i],a=pixel>>24;
                Require(((pixel>>16)&255u)<=a && ((pixel>>8)&255u)<=a && (pixel&255u)<=a,
                        "active highlight premultiplied BGRA");
            }
            Require(at(b.width/2,b.height/2)==prior[(b.height/2+g.pad)*g.width+g.pad+b.width/2],
                    "stationary center");
        }
        light.Render(out.data(),0.f,0.f,1.f);
        Require(out!=prior,"center press lights the edge");
        const int middle=(b.height/2+g.pad)*g.width+g.pad+b.width/2;
        Require(out[middle]==prior[middle],"press leaves center unaltered");
        // Follow the 45-degree contour in all four corners. A rectangular early
        // reject used to cut the glow off diagonally at about 12 logical pixels.
        for (int side=0; side<4; ++side)
            for (float inset:{6.f,9.f,12.f})
            {
                const int i=int(std::floor(b.radius-(b.radius-inset*g.density)*0.70710678f));
                const int x=side&1?b.width-1-i:i;
                const int y=side&2?b.height-1-i:i;
                const auto original=prior[(g.pad+y)*g.width+g.pad+x];
                Require(Green(at(x,y),32)>Green(original,32),"press reaches every corner");
            }
        light.Render(out.data(),-1.f,0.5f,1.f);
        for (auto v:out)
            Require(((v>>16)&255u)<=(v>>24) && ((v>>8)&255u)<=(v>>24) && (v&255u)<=(v>>24),
                "pressure premultiplied");
        light.Render(out.data(),0.f,0.f);
        Require(prior==out,"exact return to resting finish");
    }
}

int main()
{
    for(auto form:{live::Form::Panel,live::Form::Pill,live::Form::Circle})
        for(int dpi:{72,96,112,120,144,168,192,240,288,384,480})
            Check(form,dpi);
    std::puts("33 glass surfaces passed. Light/dark contrast, corner, alpha, shadow, pointer and press checks OK.");
}
