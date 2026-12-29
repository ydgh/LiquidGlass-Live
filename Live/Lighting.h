#pragma once
#include "Surface.h"
#include <vector>

namespace live
{
    class Lighting
    {
        struct Point
        {
            std::uint32_t home;
            std::uint16_t x,y;
            std::uint8_t line,glow,wave,scatter;
        };
        std::vector<Point> m_rim;
        std::vector<float> m_x,m_y;
        SurfaceBounds m_size{};
        Box m_box{};

        static void Lobe(std::vector<float>& a,float center,float width) noexcept
        {
            const float inv=1.f/width;
            for (int i=0;i<int(a.size());++i)
                a[i]=optics::Square(std::max(0.f,1.f-optics::Square((i+0.5f-center)*inv)));
        }
    public:
        void Prepare(std::uint32_t* pixels,Box box,SurfaceBounds size,int power)
        {
            using namespace optics;
            PaintSurface(pixels,box,size,0,0,power);
            m_size=size;
            m_box=box;
            m_rim.clear();
            m_x.resize(size.width);
            m_y.resize(size.height);
            const float hx=0.5f*box.width,hy=0.5f*box.height,r=float(box.radius);
            const float band=24.f*size.density;
            // Only discard points inside the inscribed square of the inner arc.
            // Testing x and y against the full radius clips the corner glows.
            const float safe=(r-band)*0.70710678f;
            m_rim.reserve(size_t(std::min(float(box.width*box.height),2.f*band*(box.width+box.height))));
            for (int j=0;j<box.height;++j)
            {
                const float qy=std::abs(j+0.5f-hy)-(hy-r);
                for (int i=0;i<box.width;++i)
                {
                    const float qx=std::abs(i+0.5f-hx)-(hx-r);
                    if (qx<safe && qy<safe) continue;
                    const float d=-Distance(qx,qy,r)/size.density;
                    if (d<0.32f || d>=24.f) continue;
                    const float spec=Square(Unit(1.f-std::abs(d-1.51f)/1.97f));
                    const float gleam=Square(Unit(1.f-std::abs(d-3.65f)/5.8f));
                    const float wash=Square(Unit(1.f-std::abs(d-7.7f)/9.3f));
                    const auto line=std::uint8_t(std::min(245.f,210.f*spec+117.f*gleam+44.f*wash));
                    const auto glow=std::uint8_t(68.f*spec+69.f*wash+12.f*gleam);
                    const float spill=Square(Unit(1.f-std::abs(d-8.f)/16.f));
                    const auto wave=std::uint8_t(67.f*spec+16.f*gleam+19.f*spill);
                    const auto scatter=std::uint8_t(49.f*gleam+68.f*spill);
                    if (!line && !glow && !wave && !scatter) continue;
                    const auto x=std::uint16_t(i+size.pad),y=std::uint16_t(j+size.pad);
                    m_rim.push_back({pixels[y*size.width+x],x,y,line,glow,wave,scatter});
                }
            }
        }

        void Render(std::uint32_t* pixels,float u,float v,float pressure=0.f) noexcept
        {
            using namespace optics;
            const int w=m_size.width,h=m_size.height;
            const float len=std::max(std::abs(u),std::abs(v));
            if (len<0.001f && pressure<=0.f)
            {
                for (auto p:m_rim) pixels[w*p.y+p.x]=p.home;
                return;
            }
            const float hx=0.5f*m_box.width,hy=0.5f*m_box.height;
            const float r=float(m_box.radius),inv=1.f/std::max(0.001f,len);
            const float dx=u*hx*inv,dy=v*hy*inv;
            const float contact=Unit(pressure);
            float inside=0.f,outside=1.f;
            for (int i=0;i<13;++i)
            {
                const float m=0.5f*(inside+outside);
                if (Distance(std::abs(dx*m)-hx+r,std::abs(dy*m)-hy+r,r)>0.f) outside=m;
                else inside=m;
            }
            const float width=std::min(115.f*m_size.density,hy*0.79f+18.f*m_size.density)*(1.f+0.39f*contact);
            Lobe(m_x,0.5f*w+inside*dx,width);
            Lobe(m_y,0.5f*h+inside*dy,width);
            const float strength=Unit(1.35f*std::sqrt(u*u+v*v));
            for (auto p:m_rim)
            {
                const float a=m_x[p.x]*m_y[p.y],b=m_x[w-1-p.x]*m_y[h-1-p.y];
                auto& pixel=pixels[w*p.y+p.x];
                // Pressure lights the whole lip even when the pointer is dead center.
                // A broad, directional wash follows the short, bright glint.
                const float specular=(p.line*a+p.glow*b)*strength;
                const float soft=contact*(p.wave*(0.70f+0.30f*(1.f-strength))+
                                           p.scatter*(a+0.48f*b)*strength);
                const unsigned alpha=unsigned(std::min(249.f,specular+soft)+0.5f);
                if (!alpha) { pixel=p.home; continue; }
                const unsigned blend=256-alpha;
                const float cool=b*strength;
                const unsigned red=255u-unsigned(44.f*cool),green=253u-unsigned(14.f*cool);
                const auto home=p.home;
                const unsigned rb=((home&0x00ff00ff)*blend+((red<<16)|255u)*alpha+0x00800080u);
                const unsigned ag=(((home>>8)&0x00ff00ff)*blend+((255u<<16)|green)*alpha+0x00800080u);
                pixel=((rb>>8)&0x00ff00ff)|(ag&0xff00ff00);
            }
        }
        size_t Bytes() const noexcept
        {
            return m_rim.capacity()*sizeof(Point)+(m_x.capacity()+m_y.capacity())*sizeof(float);
        }
    };
}
