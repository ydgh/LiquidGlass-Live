#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace live
{
    class Artwork
    {
        struct Color { float r,g,b; };
        std::vector<std::uint32_t> pixels;
        int width{},height{};

        static Color Mix(Color a,Color b,float t)
        {
            t=std::clamp(t,0.f,1.f);
            return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};
        }

    public:
        static std::uint32_t Pixel(float x,float y,float aa)
        {
            x-=0.049f;
            y-=0.065f;
            auto sat=[](float t){return std::clamp(t,0.f,1.f);};
            auto sq=[](float t){return t*t;};
            auto mask=[&](float d){return sat(0.5f+d/aa);};
            Color c=Mix({26,8,78},{103,74,248},0.22f+0.9f*x-0.6f*y);
            float d=0.35f+0.65f*x-0.74f*y;
            c=Mix(c,{202,171,255},sq(sat(1.f-std::abs(d-0.38f)*2.0f)));
            float arc=std::sqrt(sq(1.30f*(x-0.914f))+sq(y+0.1f))-0.878f;
            Color warm=Mix({255,84,71},{255,187,91},0.15f-arc*2.f-0.45f*y);
            warm=Mix(warm,{255,231,170},sq(sat((x-0.69f)*3.2f-y)));
            warm=Mix(warm,{236,19,94},sat(0.94f-std::abs(arc+0.09f)*6.5f));
            warm=Mix(warm,{255,192,205},sq(sat(1.f+arc*18.f)));
            c=Mix(c,{42,9,108},sq(sat(1.f-arc*8.f)));
            c=Mix(c,warm,mask(-arc));
            float fold=y-0.61f+0.38f*x+0.20f*std::sin(5.3f*x-0.75f);
            Color mauve=Mix({255,219,218},{246,104,173},fold*8.f);
            mauve=Mix(mauve,{101,15,151},sat(0.07f+4.3f*fold+0.52f*x));
            mauve=Mix(mauve,{50,12,126},sat(fold*3.8f-0.51f));
            c=Mix(c,mauve,mask(fold));
            float ribbon=y-0.79f+0.34f*x+0.20f*std::sin(6.1f*x-0.66f)+0.19f*sq(1.f-x);
            Color blue=Mix({207,209,255},{83,124,255},0.11f+4.7f*ribbon-0.4f*x);
            blue=Mix(blue,{24,28,204},sat(4.4f*ribbon-0.05f));
            blue=Mix(blue,{20,6,95},sq(sat(2.9f*ribbon)));
            blue=Mix(blue,{255,246,254},0.54f*sq(sat(1.f-150.f*ribbon)));
            c=Mix(c,{52,4,116},0.50f*sq(sat(1.f+9.f*ribbon)));
            c=Mix(c,blue,mask(ribbon));
            const float aqua=std::sqrt(sq(1.40f*(x-1.08f))+sq(y-1.25f))-1.052f;
            Color teal=Mix({165,251,255},{0,188,248},-4.f*aqua);
            teal=Mix(teal,{24,74,234},sat(-aqua*3.7f-0.24f));
            teal=Mix(teal,{130,56,245},sat(y*1.8f-0.93f+0.50f*aqua));
            c=Mix(c,{1,24,114},0.50f*sq(sat(1.f-aqua*14.f)));
            c=Mix(c,teal,mask(-aqua));
            auto toByte=[](float v){return std::uint32_t(v+0.5f);};
            return (toByte(c.r)<<16)|(toByte(c.g)<<8)|toByte(c.b);
        }

    public:
        void Draw(HDC dc,int w,int h)
        {
            if (w<=0 || h<=0) return;
            const int nx=std::min(2048,w),ny=std::min(1440,h);
            if (width!=nx || height!=ny)
            {
                pixels.resize(size_t(nx)*ny);
                width=nx; height=ny;
                for (int j=0;j<ny;++j)
                    for (int i=0;i<nx;++i)
                        pixels[size_t(j)*nx+i]=Pixel((i+0.5f)/nx,(j+0.5f)/ny,1.5f/ny);
            }
            BITMAPINFO bi{};
            bi.bmiHeader={sizeof(BITMAPINFOHEADER),nx,-ny,1,32,BI_RGB};
            StretchDIBits(dc,0,0,w,h,0,0,nx,ny,pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        }
    };
}
