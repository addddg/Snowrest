#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace snow {
// Distance to the segment, not just the final pointer location. Fast strokes
// and infrequent mouse samples must leave an unbroken trail.
inline float strokeDistance2(float x,float y,float ax,float ay,float bx,float by) {
    float vx=bx-ax,vy=by-ay;
    float t=std::clamp(((x-ax)*vx+(y-ay)*vy)/std::max(.001f,vx*vx+vy*vy),0.f,1.f);
    float dx=x-ax-t*vx,dy=y-ay-t*vy;
    return dx*dx+dy*dy;
}

// Only allocate after the first sweep in deep snow. A value of 255 makes a
// cell transparent. The painter interpolates between cells, including at the
// four monitor edges. No screen contents are read or cached.
struct Tracks {
    std::vector<std::uint8_t> erased;
    int step=5, cols=0,rows=0;
    unsigned revision=0;
    float recharge=0;
    void reset() {
        if(!erased.empty()) {
            std::vector<std::uint8_t>().swap(erased);
            ++revision;
        }
        recharge=0;
    }
    void size(int w,int h,float scale) {
        reset();
        step=std::max(3,int(std::round(5*scale)));
        cols=(w+step-1)/step+1;
        rows=(h+step-1)/step+1;
    }
    void brush(float ax,float ay,float bx,float by,float radius) {
        if(radius<=0 || !rows || !cols) return;
        int left=std::max(0,int((std::min(ax,bx)-radius)/step));
        int right=std::min(cols-1,int((std::max(ax,bx)+radius)/step)+1);
        int top=std::max(0,int((std::min(ay,by)-radius)/step));
        int bottom=std::min(rows-1,int((std::max(ay,by)+radius)/step)+1);
        if(left>right || top>bottom) return;
        if(erased.empty()) erased.resize(size_t(rows)*cols);
        bool changed=false;
        for(int j=top;j<=bottom;++j) for(int i=left;i<=right;++i) {
            float d=strokeDistance2(float(i*step),float(j*step),ax,ay,bx,by);
            if(d>=radius*radius) continue;
            float feather=std::min(1.f,(radius-std::sqrt(d))/(radius*.21f));
            auto& cell=erased[j*cols+i];
            auto strength=std::uint8_t(255*feather+.5f);
            if(strength>cell) {cell=strength;changed=true;}
        }
        if(changed) ++revision;
    }
    void snow(float amount) {
        if(erased.empty()) return;
        recharge+=amount;
        if(recharge<2.f) return;
        int change=std::min(255,int(recharge));
        recharge-=change;
        int alive=0;
        for(auto& c:erased) {
            if(c) {
                c=std::uint8_t(std::max(0,c-change));
                alive|=c;
            }
        }
        ++revision;
        if(!alive) reset();
    }
};
} // namespace snow
