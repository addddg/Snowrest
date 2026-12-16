#include "../src/core/layout.hpp"
#include "../src/core/paint.hpp"
#include <cassert>
#include <cstdio>
using namespace snow;
int main() {
    const WorkArea main{0,0,1920,1032}, left{-1920,-151,1920,1032}, upper{0,-2160,3840,2160};
    const std::vector<Site> raw={
        {1,-1900,-135,40},{2,-5,30,48},{3,0,0,48},{4,86,777,40},
        {5,450,-1800,96},{6,1920,-450,128},{7,3500,1300,64},
        {8,140,999,48},{9,140,999,48},{10,1685,1200,96}
    };
    assert(main.local({}).empty() && main.local(raw).size()==3);
    assert(upper.local(raw).size()==2 && left.local(raw).size()==2);
    assert(left.local(raw)[0].x==20 && left.local(raw)[0].top==16);
    Rand rng{168431}; Settings s;s.level=3;s.freeze=true;
    Scene test(998);
    for(float scale:{.75f,1.f,1.25f,1.5f,2.f,3.f}) {
        test.resize(1920,1032,scale);
        for(unsigned n:{0,1,6,35,93,211,575,1000,5000}) {
            std::vector<Site> icons;
            for(unsigned i=0;i<n;i++)
                icons.push_back({i+1,rng.range(0,1920),rng.range(0,700),rng.range(16,122)*scale});
            auto local=main.local(icons);test.sync(local);
            assert(test.caps.size()==n);
            for(auto& c:test.caps){
                const auto& orig=icons[c.id-1];
                assert(c.x==orig.x && c.top==orig.top && c.size==orig.size);
                c.mass=(c.id%100)*.01f;
            }
            std::reverse(local.begin(),local.end());
            for(auto& v:local) v.x=1919.f-v.x*.98f;
            test.sync(local);
            for(auto& c:test.caps) assert(c.mass==(c.id%100)*.01f);
            for(int i=0;i<12;i++) test.tick(.06f,s);
            test.sync({});
            assert(test.caps.empty() && !test.gesture.id);
        }
    }
    // Dragging an icon or refreshing the layout during an active gesture.
    test.resize(1000,740,1);
    test.sync({{999,82,14,64}});test.caps[0].mass=1;
    assert(test.press(75,44,0,s));
    test.sync({{1001,82,14,64}});
    assert(!test.gesture.id && test.caps[0].mass==0);
    puts("OK   0-5000 sites, 6 scales, negative origins, stacked and offscreen icons, reorder, removal");
}
