#include "../src/core/paint.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace snow;
int main() {
    Settings s;
    Scene scene;
    scene.resize(1920,1032,1);
    scene.sync({{1,40,5,48},{2,320,380,72},{3,500,750,54}});
    assert(scene.caps.size()==3);
    int prev=0;
    for(int i=0;i<4;i++){
        s.level=i;scene.tick(.05f,s);
        assert(int(scene.flakes.size())==scene.population(s));
        assert(int(scene.flakes.size())>prev && fps(s)>0);
        prev=scene.population(s); s.eco=false;
        assert(fps(s)>profile(i).ecoFps && scene.population(s)>prev);
        s.eco=true;
    }
    s.level=1;
    for (int t=0;t<1100;t++) scene.tick(.1f,s);
    for (const auto& c:scene.caps) assert(c.mass==1 && !c.frozen(s));
    for (auto f:scene.bank) assert(f>0 && f<=scene.maxDepth);
    assert(!scene.press(320,395,0,s));
    // Every hover gesture is best effort, never capturing a desktop click.
    scene.motion(320,395,0,s,true);
    assert(!scene.motion(354,395,.2,s,true));
    assert(!scene.motion(285,395,.4,s,true));
    assert(scene.motion(351,395,.6,s,true));
    assert(scene.byId(2)->mass==0 && scene.byId(1)->mass>0);
    assert(scene.puffs.size()>5);
    for (int i=0;i<60;i++) scene.tick(.1f,s);
    assert(scene.byId(2)->mass==0 && scene.puffs.empty());
    scene.sync({{2,80,200,48},{3,407,300,64},{4,42,108,48}});
    assert(!scene.byId(1) && scene.byId(2)->mass==0 && scene.byId(3)->mass==1);
    s.freeze=true;
    assert(scene.byId(3)->frozen(s));assert(!scene.byId(4)->frozen(s));
    assert(!scene.motion(407,320,1,s,true) && scene.gesture.id==0);
    assert(scene.press(410,333,2,s));
    assert(!scene.motion(410,358,2.1,s,false));
    assert(!scene.motion(410,293,2.2,s,false));
    assert(scene.motion(410,354,2.3,s,false));
    assert(!scene.byId(3)->frozen(s) && scene.byId(3)->mass==0);
    auto prevTime=scene.time;
    s.paused=true;scene.apply(s);scene.tick(.1f,s);
    assert(scene.time==prevTime && !fps(s));
    scene.clear();
    for(auto& c:scene.caps) assert(c.mass==0);
    for(auto f:scene.bank) assert(f==0);
    s.ground=false;s.icons=false;s.paused=false;
    scene.apply(s);
    for(int i=0;i<100;i++) scene.tick(.1f,s);
    assert(scene.caps.empty() && scene.depth(50)==0);
    Shake sh;sh.begin(3,true,20,20,0,1);
    for(int i=0;i<28;i++) assert(!sh.move(20+(i%2)*3.f,20,i*.05,1));
    sh.begin(3,false,0,0,0,1);
    assert(!sh.move(20,0,.1,1));
    assert(!sh.move(-20,0,1.1,1) && !sh.id);
    puts("OK   levels, deposition, IDs, gestures, cooldown, toggles and pause");
    s=Settings{}; s.freeze=true;
    for(auto [w,h]:{std::pair<int,int>{1,1},{39,20},{520,196},{736,523}}) {
        scene.resize(w,h,1.2f);
        scene.sync({{10,0,0,64},{11,float(w-1),float(h-1),160}});
        const int stride=w+4;
        std::vector<Pixel> buffer(stride*(h+2),0xfeedbeef);
        Canvas canvas{buffer.data()+stride+2,w,h,stride};
        for(int i=0;i<50;i++) {
            for(auto& c:scene.caps)c.mass=i/49.f;
            scene.tick(.1f,s);canvas.clear();
            paint(canvas,scene,s);
            for(int y=0;y<h+2;y++)for(int x=0;x<stride;x++) {
                Pixel argb=buffer[y*stride+x];
                if (y>0 && y<=h && x>=2 && x<w+2) {
                    unsigned a=argb>>24;
                    assert((argb&255)<=a && (argb>>8&255)<=a && (argb>>16&255)<=a);
                } else assert(argb==0xfeedbeef);
            }
        }
    }
    puts("OK   clipped rasterization and premultiplied alpha");
    {
        Scene fixed(413);fixed.resize(755,474,1);
        fixed.sync({{13,72,300,80},{71,56,150,65}});
        Settings visible{};visible.freeze=true;visible.level=2;
        for(auto& c:fixed.caps)c.mass=1;
        for(auto& d:fixed.bank)d=fixed.maxDepth;
        std::vector<Pixel> rgba(755*474), reference(rgba.size());
        Canvas f{rgba.data(),755,474,755},ref{reference.data(),755,474,755};
        FramePainter cache;
        for(int j=0;j<160;j++) {
            fixed.tick(.055f,visible);
            if(j==75)visible.freeze=false;
            if(j==90) {visible.icons=false;fixed.apply(visible);}
            if(j==120){visible.ground=false;fixed.apply(visible);}
            cache.render(f,fixed,visible);
            ref.clear();paint(ref,fixed,visible);
            assert(rgba==reference);
        }
        puts("OK   cached frames identical to complete redraw for static cover");
    }
    std::vector<Pixel> buf(1920*1080);
    Canvas canvas{buf.data(),1920,1080,1920};
    for (int i=0;i<4;i++){
        scene.resize(1920,1080,1);s.level=i;
        std::vector<Site> sites;
        for(int a=0;a<90;a++) sites.push_back({Id(a+1),38.f+(a/10)*76,6.f+(a%10)*100,48});
        scene.sync(sites);
        for(int t=0;t<1800;t++) scene.tick(.1f,s);
        FramePainter cache;
        auto start=std::chrono::steady_clock::now();
        for(int n=0;n<100;n++){
            scene.tick(1.f/fps(s),s);cache.render(canvas,scene,s);
        }
        float ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-start).count()/100;
        printf("1080p, eco %d, %d particles, full snow, 90 icons: %.2f ms/frame (simulation + drawing)\n",i,scene.population(s),ms);
    }
}
