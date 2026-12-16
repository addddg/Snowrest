#include "../src/win/panel.hpp"
#include <cassert>
#include <cstdio>
#include <chrono>
using namespace snow;

static void slider() {
    for(bool eco:{false,true})for(float k:{.75f,1.f,1.25f,1.5f,2.f,3.f,5.f}) {
        for(auto wh:{std::pair<int,int>{320,240},{1366,720},{1920,1080},{3840,2160},{7680,4320}}) {
            Scene a;
            a.resize(wh.first,wh.second,k);
            Settings old,now=windowsDefaults();old.eco=now.eco=eco;
            for(int i=0;i<4;++i) {
                old.level=i;now.amount=milestones[i];
                assert(a.population(old)==a.population(now));
                assert(fps(old)==fps(now));
            }
            now.amount=100;
            assert(a.population(now)==int(a.population(old)*1.70f+.5f));
            int prev=0;
            for(int i=1;i<=100;++i) {
                now.amount=i;
                assert(percentAt(thumbX(i))==i);
                assert(a.population(now)>prev);
                prev=a.population(now);
            }
        }
    }
    Scene desktop;desktop.resize(1920,1080,1);
    auto s=windowsDefaults();s.eco=false;
    for(int n:{1,7,20,35,59,60,80,100}) {
        s.amount=n;desktop.tick(.1f,s);
        std::printf("1080p %d%%, full rate: %d flakes at %d fps\n",n,desktop.population(s),fps(s));
    }
    assert(desktop.population(s)==3876);
    puts("OK   100 slider stops, presets, DPI scaling, both power modes, 1.7x including caps");
}
static void field() {
    Settings s=windowsDefaults();s.amount=100;s.bury=s.blanket=true;
    Scene scene;scene.resize(800,440,1);
    scene.sync({{1,62,20,48},{2,243,196,48},{3,440,188,64},{4,703,72,32}});
    std::vector<Pixel> v(800*440);
    Canvas b{v.data(),800,440,800};
    for(auto& c:scene.caps) {
        c.mass=1;
        drawCap(b,c,scene,s);
        for(int i=int(c.x-c.size/2);i<int(c.x+c.size/2);i++)
            for(int j=int(c.top);j<int(c.top+c.size);j++)
                assert((b.at(i,j)>>24)>=248);
        assert(!b.at(int(c.x),int(c.top+c.size+5)));
    }
    assert(!scene.press(243,210,2,s));
    s.freeze=true;
    assert(scene.press(243,210,2,s));
    scene.gesture.stop();s.broom=true;
    for(int i=0;i<160;i++)scene.tick(.1f,s);
    assert(scene.cover>.2f && scene.cover<.5f);
    float before=scene.cover;s.paused=true;
    assert(!scene.sweep(10,210,700,210,s));
    scene.tick(.1f,s);assert(before==scene.cover);
    s.paused=false;
    for(int i=0;i<320;i++)scene.tick(.1f,s);
    assert(scene.cover==1);
    b.clear();drawField(b,scene);
    for(auto p:v)assert((p>>24)==255);
    assert(scene.tracks.erased.empty());
    assert(scene.sweep(196,216,608,216,s));
    assert(scene.byId(2)->mass==0 && scene.byId(3)->mass==0);
    assert(scene.byId(1)->mass==1 && scene.byId(4)->mass==1);
    assert(!scene.byId(2)->frozen(s));assert(!scene.puffs.empty());
    b.clear();drawField(b,scene);
    for(int i=196;i<=608;i++)assert(b.at(i,216)==0);
    for(int i=0;i<800;i++)assert(b.at(i,317)>>24);
    assert(b.at(400,54) && b.at(75,216) && b.at(704,216));
    scene.sweep(-60,-20,860,480,s);
    b.clear();drawField(b,scene);
    for(int i=0;i<800;i++) {
        int y=int((i+60)*500/920.f-20);
        if(y>=0 && y<440)assert(b.at(i,y)==0);
    }
    for(int i=0;i<290;i++)scene.tick(.1f,s);
    assert(scene.tracks.erased.empty());
    s.blanket=false;scene.apply(s);
    assert(scene.cover==0 && scene.depth(430)>0);
    assert(scene.sweep(370,430,480,430,s));
    assert(scene.depth(430)==0 && scene.depth(90)>0);
    scene.clear();
    assert(!scene.cover && scene.tracks.erased.empty());
    for(auto& f:scene.bank)assert(f==0);
    for(auto& c:scene.caps)assert(!c.mass);
    puts("OK   graphic coverage, desktop-only fill, temporary holes, sweep segments, pause and clear");
}
static void raster() {
    Scene sc;
    Settings s=windowsDefaults();s.bury=s.blanket=s.broom=true;
    s.amount=33;
    for(auto [w,h]:{std::pair<int,int>{1,1},{11,35},{57,43},{307,209},{638,375}}) {
        sc.resize(w,h,1.3f);
        sc.sync({{10,0,0,56},{11,float(w-1),float(h-1),160}});
        int stride=w+8;
        std::vector<Pixel> pixels(stride*(h+2),0xdeadbeef);
        Canvas b{pixels.data()+stride+4,w,h,stride};
        for(int i=0;i<16;i++) {
            sc.cover=float(i)/15;
            sc.tick(.1f,s);
            sc.sweep(-4.f,0,float(w),float(h-i),s);
            for(auto& c:sc.caps)c.mass=1;
            b.clear();paint(b,sc,s);
            broomArt(b,float(w/2),float(h/2),1.3f);
            for(int j=0;j<h+2;j++) for(int x=0;x<stride;x++) {
                auto p=pixels[j*stride+x];
                if(j==0 || j>h || x<4 || x>=w+4)assert(p==0xdeadbeef);
                else {
                    unsigned alpha=p>>24;
                    assert((p&255)<=alpha && ((p>>8)&255)<=alpha && ((p>>16)&255)<=alpha);
                }
            }
        }
    }
    puts("OK   irregular display edges, guard regions and alpha for deep snow and broom");
}
static void pets() {
    for(int id=0;id<4;id++)for(float k:{1.f,1.5f,3.f}) {
        Actor a;a.spawn(id,380*k,680*k,98*k);
        a.down(380*k,630*k,0);
        assert(a.pose()==Pose::Float);
        a.release(.1,k);assert(a.pose()==Pose::Cheer);
        a.tick(.15f,1300*k,680*k,k);assert(a.foot<680*k);
        for(int i=0;i<50;i++)a.tick(.02f,1300*k,680*k,k);
        assert(!a.air);
        a.down(a.x,a.foot-50*k,2.);
        a.drag(1100*k,200*k,2.1,k);
        a.release(2.11,k);
        assert(a.air && a.vx>0 && a.vy<0);
        int landings=0;
        for(int i=0;i<150;i++) {
            if(a.tick(.02f,1300*k,680*k,k)>0)landings++;
            assert(a.x>=a.half() && a.x<=1300*k-a.half());
            assert(a.foot>=a.size && a.foot<=680*k);
        }
        assert(landings>0);
        a.down(a.x,a.foot-40*k,6.);
        a.drag(199*k,450*k,6.1,k);
        a.release(6.5,k);
        assert(a.vx==0 && a.vy==0);
        a.tick(.15f,46,42,k);assert(a.x==23);
    }
    puts("OK   four pet actors, throw velocity, click, bounce, no stale launch and DPI limits");
}
static void cache() {
    auto s=windowsDefaults();s.bury=s.blanket=s.broom=true;
    Scene scene;scene.resize(732,419,1.25f);
    scene.sync({{1,82,37,64},{2,426,301,72}});
    for(auto& c:scene.caps)c.mass=1;
    scene.cover=1;
    for(auto& v:scene.bank)v=scene.maxDepth;
    std::vector<Pixel> a(732*419),b(a.size());
    Canvas f{a.data(),732,419,732},ref{b.data(),732,419,732};
    FramePainter cache;
    for(int i=0;i<42;i++) {
        s.front=i>=10 && i<=29;
        if(i==7)scene.sweep(88,70,321,91,s);
        if(i==22)s.bury=false;
        if(i==32)scene.sweep(457,350,400,385,s);
        if(i==40)scene.clear();
        scene.tick(.02f,s);
        cache.render(f,scene,s,!s.front);ref.clear();deposits(ref,scene,s);particles(ref,scene,!s.front);
        assert(a==b);
    }
    puts("OK   moving snow across layers, tracks and cached image match full reference");
}
static void clips() {
    for(float k:{.75f,1.f,1.5f,2.f}) {
        int w=635,h=377;
        Scene sc(81233);sc.resize(w,h,k);
        auto s=windowsDefaults();s.bury=s.freeze=s.broom=true;
        sc.sync({{1,35,6,48},{2,210,234,100},{3,417,145,74},{4,590,294,56}});
        sc.fill(s);s.blanket=true;
        std::vector<Pixel> a(w*h),b(w*h);
        Canvas f{a.data(),w,h,w},ref{b.data(),w,h,w};FramePainter cache;
        for(int i=0;i<144;++i) {
            sc.cover=unit(i/87.f);
            if(i==91)sc.fill(s);
            if(i>=12 && i<121 && i%3==0) {
                float px=i*4.f,py=6+i*2.8f;
                sc.sweep(px,py,px+19,py+16,s);
            }
            if(i==118){sc.gesture.begin(4,true,585,300,0,k);sc.gesture.move(603,320,.2,k);}
            if(i==119)sc.gesture.stop();
            if(i==121){sc.clear();s.blanket=false;}
            if(i==122)sc.fill(s);
            if(i>122)sc.sweep((i-122)*21,h-10,(i-121)*21,h-5,s);
            sc.time+=.32f;
            cache.render(f,sc,s);
            ref.clear();paint(ref,sc,s);
            if(a!=b) {
                auto idx=std::mismatch(a.begin(),a.end(),b.begin()).first-a.begin();
                std::fprintf(stderr,"Clip mismatch at scale %.2f frame %d x=%d y=%d pixels %08x / %08x\n",
                             k,i,int(idx%w),int(idx/w),unsigned(a[idx]),unsigned(b[idx]));
                assert(a==b);
            }
        }
    }
    puts("OK   576 comparisons of partial redraw and full repaint through drifts, tracks and shakes");
}
int main() {slider();field();raster();pets();cache();clips();}
