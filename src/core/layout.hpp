#pragma once
#include "snow.hpp"

namespace snow {
// All displays use the same unbounded, signed desktop coordinates. A site is
// assigned by its icon center, never by grid index, enumeration order or name.
struct WorkArea {
    int left, top, width, height;
    bool owns(const Site& p) const {
        float cy=p.top+p.size*.5f;
        return p.x>=left && p.x<left+width && cy>=top && cy<top+height;
    }
    std::vector<Site> local(const std::vector<Site>& all) const {
        std::vector<Site> result;
        for(auto p:all) {
            if(!owns(p)) continue;
            p.x-=left;p.top-=top;
            result.push_back(p);
        }
        // Stacks and virtual items can occupy exactly the same place.
        // Keep a single cap at such positions, without snapping to a grid.
        std::sort(result.begin(),result.end(),[](const Site& a,const Site& b){
            if(a.x!=b.x) return a.x<b.x;
            if(a.top!=b.top) return a.top<b.top;
            return a.id<b.id;
        });
        result.erase(std::unique(result.begin(),result.end(),[](const Site& a,const Site& b){
            return a.x==b.x && a.top==b.top;
        }),result.end());
        return result;
    }
};
inline Id positionKey(int x,int y) {
    auto v=(Id(std::uint32_t(x))<<32)|std::uint32_t(y);
    v=(v^(v>>30))*0xbf58476d1ce4e5b9ULL;
    v=(v^(v>>27))*0x94d049bb133111ebULL;
    return (v^(v>>31))|1;
}
} // namespace snow
