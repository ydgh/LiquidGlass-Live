#include "Lighting.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace live;
    using clock=std::chrono::steady_clock;
    for (const int dpi:{96,144,192,240})
    {
        const auto b=SizeFor(Form::Panel,dpi);
        const auto g=SurfaceSize(b,dpi);
        std::vector<std::uint32_t> image(g.width*g.height);
        Lighting lamp;
        lamp.Prepare(image.data(),b,g,75);
        std::array<double,101> elapsed{};
        unsigned sum{};
        for (unsigned i=0;i<elapsed.size();++i)
        {
            const auto t=clock::now();
            lamp.Render(image.data(),std::cos(i*0.12f),std::sin(i*0.12f));
            elapsed[i]=std::chrono::duration<double,std::milli>(clock::now()-t).count();
            sum+=image[(g.pad+3)*g.width+g.pad+b.width/2];
        }
        std::sort(elapsed.begin(),elapsed.end());
        std::printf("%d DPI, %u KiB cache, CPU light only p50 %.3f ms p95 %.3f ms [%08x]\n",
            dpi,unsigned(lamp.Bytes()/1024),elapsed[50],elapsed[95],sum);
    }
}
