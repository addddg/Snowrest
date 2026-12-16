#include "../src/core/paint.hpp"
#include <chrono>
#include <cstdio>

using namespace snow;
static void sample(int w,int h,float k,int amount,bool eco,bool bury,bool blanket,bool sweep) {
    auto s=windowsDefaults();
    s.amount=amount;s.eco=eco;s.bury=bury;s.blanket=blanket;s.broom=sweep;
    Scene sc(429952);
    sc.resize(w,h,k);
    std::vector<Site> icons;
    for(int x=0;x<10;x++)for(int y=0;y<9;y++)
        icons.push_back({Id(1+x*9+y),(x*90+45)*k,(y*109+16)*k,48*k});
    sc.sync(icons);
    sc.fill(s);
    std::vector<Pixel> buffer(size_t(w)*h);
    Canvas b{buffer.data(),w,h,w};FramePainter painter;
    int count=w>=3000?30:70;
    auto run=[&](int i){
        sc.tick(1.f/fps(s),s);
        if(sweep)sc.sweep((i+4)*k*13,(214+60*std::sin(i*.15f))*k,
                          (i+5)*k*13,(214+60*std::sin((i+1)*.15f))*k,s);
        painter.render(b,sc,s);
    };
    for(int i=0;i<4;i++)run(i);
    auto t=std::chrono::steady_clock::now();
    for(int i=0;i<count;i++)run(i);
    float ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-t).count()/count;
    std::printf("%d by %d, dpi %g, level %3d eco %d covered %d blanket %d broom %d, %d flakes, %.2f ms/frame\n",
          w,h,k,amount,eco,bury,blanket,sweep,sc.population(s),ms);
}
int main() {
    for(int k:{1,2}){
        for(int n:{1,35,60,100})sample(1920*k,1080*k,float(k),n,true,false,false,false);
        sample(1920*k,1080*k,float(k),100,false,false,false,false);
        sample(1920*k,1080*k,float(k),35,true,true,true,false);
        sample(1920*k,1080*k,float(k),100,false,true,true,false);
        sample(1920*k,1080*k,float(k),35,true,true,true,true);
    }
}
