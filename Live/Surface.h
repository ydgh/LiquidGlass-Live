#pragma once
#include "Optics.h"
#include <cmath>
#include <cstdint>

namespace live
{
    struct SurfaceBounds
    {
        int width,height,pad;
        float density;
    };

    inline SurfaceBounds SurfaceSize(Box b,int dpi) noexcept
    {
        const float density=float(std::clamp(dpi,72,480))/96.f;
        const int pad=int(std::ceil(32.f*density))+2;
        return {b.width+2*pad,b.height+2*pad,pad,density};
    }

    namespace optics
    {
        inline float Unit(float x) noexcept { return std::clamp(x,0.f,1.f); }
        inline float Square(float x) noexcept { return x*x; }

        struct Ink
        {
            float red{},green{},blue{},alpha{};
            void Over(float r,float g,float b,float a) noexcept
            {
                const float rest=1.f-a;
                red=red*rest+r*a;
                green=green*rest+g*a;
                blue=blue*rest+b*a;
                alpha=alpha*rest+a;
            }
            std::uint32_t Pixel() const noexcept
            {
                auto byte=[](float v){return std::uint32_t(std::clamp(v+0.5f,0.f,255.f));};
                const auto a=byte(alpha*255.f);
                return (a<<24)|(std::min(a,byte(red))<<16)|(std::min(a,byte(green))<<8)|std::min(a,byte(blue));
            }
        };

        inline float Distance(float x,float y,float r) noexcept
        {
            float a=std::max(x,0.f),b=std::max(y,0.f);
            return (a*b>0.f ? std::sqrt(a*a+b*b) : std::max(x,y))-r;
        }
    }

    inline void PaintSurface(std::uint32_t* dst,Box b,SurfaceBounds g,float lightX,float lightY,int power=75) noexcept
    {
        using namespace optics;
        const float inv=1.f/g.density;
        const float hx=b.width*0.5f*inv,hy=b.height*0.5f*inv;
        const float r=b.radius*inv,ix=hx-r,iy=hy-r;
        const float lx=std::clamp(lightX,-1.f,1.f),ly=std::clamp(lightY,-1.f,1.f);
        const float strength=0.55f+0.0045f*std::clamp(power,0,100);
        const float light=-0.64f+0.49f*lx,up=-0.77f+0.42f*ly;
        const float length=1.f/std::sqrt(light*light+up*up);
        for (int j=0;j<g.height;++j)
        {
            const float y=(j-g.pad+0.5f)*inv-hy;
            const float v=y/hy;
            const float qy=std::abs(y)-iy;
            for (int i=0;i<g.width;++i)
            {
                const float x=(i-g.pad+0.5f)*inv-hx;
                const float u=x/hx;
                const float qx=std::abs(x)-ix;
                const float d=-Distance(qx,qy,r);
                if (d<-31.f) { *dst++=0; continue; }
                Ink ink;
                const float fill=Unit(0.5f+d*g.density);
                if (fill<1.f)
                {
                    const float offset=Distance(qx,std::abs(y-7.7f)-iy,r);
                    const float ambient=Square(Unit(1.f-offset/22.0f));
                    const float contact=Square(Unit(1.f+d/6.5f));
                    ink.Over(14,24,45,(1.f-fill)*(0.216f*ambient+0.215f*contact));
                    if (fill==0.f) { *dst++=ink.Pixel(); continue; }
                }
                const float slope=(0.60f-0.11f*ly)*v+(0.40f-0.14f*lx)*u;
                const float sky=Unit(0.25f-slope);
                const float pool=Unit(slope+0.06f);
                ink.Over(236,244,255,fill*0.021f);
                ink.Over(255,255,255,fill*(0.011f+0.105f*sky*sky));
                ink.Over(37,41,48,fill*0.059f*pool*pool);
                const float flare=Unit(1.f-std::abs(u+v*0.42f+0.62f-0.44f*lx-0.17f*ly)*1.7f);
                ink.Over(255,255,255,fill*0.045f*Square(flare)*Square(Unit(0.35f-0.65f*v)));
                if (d<23.f)
                {
                    float nx=std::copysign(std::max(0.f,qx),x);
                    float ny=std::copysign(std::max(0.f,qy),y);
                    const float norm=1.f/std::max(0.001f,r-d);
                    nx*=norm; ny*=norm;
                    const float l=std::clamp((nx*light+ny*up)*length,-1.f,1.f);
                    const float side=nx*v-ny*u;
                    // Reflect the key and its much softer return on opposite arcs.
                    // At a grazing angle only the edge shadow remains. Do not paint a
                    // constant white outline: its contrast reverses on light backgrounds.
                    const float axis=Square(l);
                    const float hot=Square(Unit(1.f-std::abs(side+0.52f-0.50f*(lx-ly))*1.64f));
                    const float glint=Unit(axis*(0.90f+0.38f*hot)+0.16f*hot);
                    const float fringe=Unit(0.5f-0.5f*l);
                    const float fade=Square(Unit(1.f-d/21.f));
                    const float lip=Square(Unit(1.f-d/6.4f));
                    ink.Over(10,13,22,fill*strength*(0.16f*fade+0.31f*lip+0.08f*axis*fade));
                    const float focus=3.6f+fringe*3.2f+2.3f*glint;
                    const float beam=Square(Unit(1.f-std::abs(d-focus)/(focus+2.2f)));
                    const float sheen=Square(Unit(1.f-std::abs(d-1.15f)/4.15f));
                    ink.Over(193,231,255,fill*strength*beam*(0.036f+0.15f*fringe)*axis);
                    ink.Over(255,252,248,fill*strength*beam*(0.034f+0.20f*fringe*glint));
                    ink.Over(251,253,255,fill*sheen*(0.048f+0.43f*glint));
                    const float sweep=Square(Unit(1.f-std::abs(side-0.40f-0.39f*ly+0.37f*lx)*2.9f));
                    const float streak=Square(Unit(1.f-std::abs(d-2.f-0.8f*sweep)/4.8f));
                    ink.Over(255,248,227,fill*streak*sweep*axis*0.35f);
                    ink.Over(231,249,255,fill*glint*glint*0.19f*fade);
                    if (d<5.f)
                    {
                        auto line=[&](float a,float z){return Unit((d-a)*g.density+0.5f)*Unit((z-d)*g.density+0.5f);};
                        ink.Over(14,17,24,line(-0.16f,0.56f)*(0.59f-0.32f*glint));
                        const float ridge=line(0.29f,1.20f+1.05f*glint);
                        ink.Over(255,254,250,ridge*Unit(0.067f+1.08f*glint+0.13f*std::abs(l)));
                        ink.Over(255,231,204,line(1.38f,2.70f)*glint*0.17f*(1.f-fringe));
                        ink.Over(184,230,255,line(1.56f,3.25f)*glint*fringe*0.23f);
                    }
                }
                *dst++=ink.Pixel();
            }
        }
    }
}
