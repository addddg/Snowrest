#pragma once
#include "snow.hpp"
#include <cstring>

namespace snow {
using Pixel=std::uint32_t;
constexpr Pixel white=0xffffff;
inline unsigned mul255(unsigned c,unsigned a) { return (c*a+127)/255; }
inline Pixel rgb(Pixel a,Pixel b,float t) {
    unsigned k=unsigned(unit(t)*256), r=256-k;
    return ((((a&0xff00ff)*r+(b&0xff00ff)*k)>>8)&0xff00ff)
         | ((((a&0xff00)*r+(b&0xff00)*k)>>8)&0xff00);
}
inline Pixel premul(Pixel c,unsigned a) {
    return (a<<24)|(mul255(c>>16&255,a)<<16)|(mul255(c>>8&255,a)<<8)|mul255(c&255,a);
}
inline Pixel over(Pixel old,Pixel src) {
    unsigned alpha=src>>24;
    if (alpha==255 || !old) return src;
    unsigned r=256-alpha;
    return src+((((old&0xff00ff)*r)>>8)&0xff00ff)+((((old>>8&0xff00ff)*r))&0xff00ff00);
}
// Premultiplied BGRA. Supports an arbitrary row stride for AppKit and a
// subrectangle of the control window for the small live scene.
struct Change { int index; Pixel previous; };
struct Canvas {
    Pixel* pixels;
    int w,h,stride;
    std::vector<Change>* undo=nullptr;
    int xMin=0,yMin=0,xMax=0x7fffffff,yMax=0x7fffffff;
    int right() const {return std::min(w,xMax);}
    int bottom() const {return std::min(h,yMax);}
    void clear() {
        if (stride==w) std::memset(pixels,0,size_t(w)*h*4);
        else for(int y=0;y<h;y++) std::memset(pixels+y*stride,0,w*4);
    }
    Pixel& at(int x,int y) { return pixels[y*stride+x]; }
    void put(int x,int y,Pixel color,float opacity=1) {
        if (x<xMin || y<yMin || x>=right() || y>=bottom() || opacity<=0) return;
        Pixel& dst=at(x,y);
        if(undo) undo->push_back({y*stride+x,dst});
        if (opacity>=.999f) dst=0xff000000|color;
        else dst=over(dst,premul(color,unsigned(opacity*255+.5f)));
    }
    void fill(int x0,int y0,int x1,int y1,Pixel color,float alpha=1) {
        x0=std::max(x0,0); x1=std::min(x1,w); y0=std::max(y0,0); y1=std::min(y1,h);
        if (x0>=x1 || y0>=y1) return;
        Pixel src=premul(color,unsigned(unit(alpha)*255));
        for(int y=y0;y<y1;y++) {
            if (alpha>=1) std::fill_n(pixels+y*stride+x0,x1-x0,src);
            else for (int x=x0;x<x1;x++) at(x,y)=over(at(x,y),src);
        }
    }
    void dot(float x,float y,float radius,Pixel color,float opacity=1,bool blur=false) {
        if (radius<=0 || opacity<=0) return;
        int x0=std::max(0,int(x-radius-1)),x1=std::min(w,int(x+radius+2));
        int y0=std::max(0,int(y-radius-1)),y1=std::min(h,int(y+radius+2));
        const float r=radius+.5f, rr=r*r;
        for(int j=y0;j<y1;j++) for(int i=x0;i<x1;i++) {
            float dx=i+.5f-x,dy=j+.5f-y, dist=dx*dx+dy*dy;
            if(dist<rr) {
                float a=blur ? 1.f-dist/rr : unit(r-std::sqrt(dist));
                put(i,j,color,opacity*(blur?a*a:a));
            }
        }
    }
    void line(float x,float y,float ex,float ey,float thickness,Pixel color,float opacity=1) {
        const float dx=ex-x,dy=ey-y;
        const float inv=1.f/std::max(.0001f,dx*dx+dy*dy),r=.5f*(thickness+1);
        int x0=std::max(0,int(std::min(x,ex)-r)),x1=std::min(w,int(std::max(x,ex)+r+1));
        int y0=std::max(0,int(std::min(y,ey)-r)),y1=std::min(h,int(std::max(y,ey)+r+1));
        for(int j=y0;j<y1;j++) for(int i=x0;i<x1;i++) {
            float a=i+.5f-x,b=j+.5f-y,t=unit((a*dx+b*dy)*inv);
            a-=dx*t; b-=dy*t;
            float d2=a*a+b*b;
            if(d2<r*r) put(i,j,color,opacity*unit(r-std::sqrt(d2)));
        }
    }
    void roundRect(float x,float y,float width,float height,float radius,Pixel color,float opacity=1) {
        radius=std::max(0.f,std::min(radius,.5f*std::min(width,height)));
        const int x0=std::max(0,int(x-1)),y0=std::max(0,int(y-1));
        const int x1=std::min(w,int(x+width+1.5f)),y1=std::min(h,int(y+height+1.5f));
        for(int j=y0;j<y1;j++) {
            float dy=std::max(0.f,std::abs(j+.5f-y-height*.5f)-height*.5f+radius);
            float inset=dy>0 ? radius-std::sqrt(std::max(0.f,radius*radius-dy*dy)):0;
            float edgeAlpha=unit(std::min(j+1-y,y+height-j))*opacity;
            for(int i=x0;i<x1;i++) {
                float a=unit(std::min(i+1-x-inset,x+width-i-inset));
                put(i,j,color,a*edgeAlpha);
            }
        }
    }
    void crystal(float x,float y,float r,float stroke,Pixel color,float a=1,float angle=0) {
        float u=std::sin(angle),v=std::cos(angle);
        for(int j=0;j<6;j++) {
            line(x,y,x+r*u,y+r*v,stroke,color,a);
            if(r>3.9f) for(int k=-1;k<=1;k+=2) {
                line(x+r*.48f*u,y+r*.48f*v,x+r*(.72f*u+.25f*k*v),
                     y+r*(.72f*v-.25f*k*u),stroke*.88f,color,a);
            }
            const float nu=.5f*u-.8660254f*v; v=.8660254f*u+.5f*v; u=nu;
        }
    }
};

// A scalloped skirt of snow gradually descends over the graphic. At maximum
// mass even the square corners are opaque. Leave the name and hit box alone.
inline void drawMantle(Canvas& b,const Cap& c,float x,float top) {
    float progress=unit((c.mass-.16f)/.84f);
    if(progress<=0) return;
    float size=c.size, drop=progress*size, t=unit(progress*6);
    float seed=float(c.id&255)*.11f;
    int x0=std::max(0,int(x-size*.565f)),x1=std::min(b.w,int(x+size*.565f+1));
    for(int i=x0;i<x1;i++) {
        float u=(i+.5f-x)/size;
        float edge=unit((.563f-std::abs(u))*size);
        float wave=.04f*std::sin(16*u+seed)+.035f*std::cos(29*u-seed);
        float bottom=top+drop+size*(.036f+wave*unit(4*(1-progress))-
                                  .065f*unit((std::abs(u)-.51f)*19));
        float side=unit((std::abs(u)-.34f)*4.7f);
        int end=std::min(b.h,int(bottom+1));
        for(int j=std::max(0,int(top-size*.02f));j<end;j++) {
            float v=(j+.5f-top)/size;
            float shade=unit(.10f+.42f*v+.35f*side*side+
                .41f*unit(1-(bottom-j)/(size*.12f))+.55f*wave);
            b.put(i,j,rgb(0xffffff,0xaed7f3,shade),edge*t*unit(bottom-j));
        }
    }
    if(progress>.58f) {
        float a=unit((progress-.58f)*3.f);
        b.crystal(x-.025f*size,top+.47f*size,size*.18f,size*.032f,white,a,.3f);
        b.dot(x-.32f*size,top+.25f*size,size*.037f,white,a);
        b.dot(x+.26f*size,top+.60f*size,size*.029f,white,a);
    }
}
inline void drawCap(Canvas& b, const Cap& c, const Scene& scene,const Settings& s) {
    if(c.mass<=.018f) return;
    const bool grabbed=scene.gesture.id==c.id && scene.gesture.held;
    float size=c.size, x=c.x, top=c.top;
    const float amount=unit(c.mass*1.25f), fade=unit(c.mass*8);
    if(grabbed && s.bury) {x+=scene.gesture.dx;top+=scene.gesture.dy;}
    if(s.bury)drawMantle(b,c,x,top);
    if(c.frozen(s)) {
        b.roundRect(x-size*.5f,top,size,size,size*.18f,0xabe6ff,.18f);
        const float r=std::clamp(size*.165f,6.f*scene.scale,13.f*scene.scale);
        const float bx=x+size*.40f,by=top+size*.82f;
        b.dot(bx,by,r+1,0xdffaff,.94f);
        b.dot(bx,by,r,0x2875b9,.98f);
        b.crystal(bx,by,r*.72f,r*.165f,white);
    }
    if (grabbed && !s.bury) {x+=scene.gesture.dx;top+=scene.gesture.dy;}
    const float left=x-size*(.35f+.187f*amount), span=2*(x-left);
    // Let the cap spill down into the icon if the desktop's first row
    // starts at the very edge of a monitor.
    top=std::max(top, size*.10f*amount);
    const float seed=float(c.id&255)*.032f;
    const float thick=size*(.04f+.193f*amount);
    const float base=top+size*.096f;
    const int from=std::max(0,int(left)), to=std::min(b.w,int(left+span+1));
    for(int i=from;i<to;i++) {
        float t=unit((i+.5f-left)/span), u=std::abs(t*2-1);
        float taper=std::sqrt(std::max(0.f,1-u*u*u*u));
        float mound=.83f+.10f*std::sin(12*t+seed)+.07f*std::cos(25*t+seed)+.03f*std::sin(47*t);
        float upper=base-thick*(taper*mound-.08f);
        float icicle=std::max(0.f,1.f-std::abs(23*(t-.24f)))+
                     std::max(0.f,1.f-std::abs(32*(t-.81f)));
        float lower=base+thick*(.08f+.11f*std::sin(17*t+seed)+
                      .48f*icicle*unit((c.mass-.6f)*2.5f))*taper;
        float af=fade*unit(18*t)*unit(18*(1-t));
        b.put(i,int(lower)+1,0x24496d,.22f*af);
        for(int j=std::max(0,int(upper)); j<=std::min(b.h-1,int(lower)); j++) {
            float a=unit(std::min(j+1-upper,lower-j))*af;
            float deep=unit((j+.5f-upper)/std::max(1.f,lower-upper));
            b.put(i,j,rgb(white,0x9fceed,deep*deep*deep*.91f),a*.98f);
        }
    }
    if (c.pulse>0) {
        float y=std::max(top+size*.48f,10.f*scene.scale), k=scene.scale;
        for(float dx:{-1.f,1.f}) {
            float t=x+dx*size*.61f;
            b.line(t,y,t-dx*5*k,y-4*k,2*k,white);
            b.line(t,y,t-dx*5*k,y+4*k,2*k,white);
        }
    }
}

inline void drawBank(Canvas& b,const Scene& scene) {
    const int h=b.h;
    const float k=scene.scale;
    if(b.bottom()<h-scene.maxDepth-3)return;
    for(int i=b.xMin;i<b.right();i++) {
        float d=scene.depth(float(i));
        if (d<=.025f) continue;
        float x=i/k;
        float wave=.79f+.088f*std::sin(x*.029f)+.059f*std::sin(x*.074f)+
                   .051f*std::cos(x*.013f)+.013f*std::sin(x*.27f);
        float y=h-wave*d;
        float rim=h-(.52f+.15f*std::sin(x*.022f+.9f))*d;
        for(int j=std::max(0,int(y)); j<h; ++j) {
            float t=unit((j-y)/std::max(d,.05f));
            Pixel color = (j<rim) ? rgb(0xfaffff,0xb3d9f2,unit(t*2.2f))
                              : rgb(0xfafdff,0xcfe5f8,unit((j-rim)/d*1.5f));
            b.put(i,j,color,.95f*unit(j+1-y));
        }
    }
}
// Apply a bilinear, feathered eraser. Skip every untouched cell in one step.
inline void cutTracks(Canvas b,const Tracks& tracks) {
    if(tracks.erased.empty())return;
    int d=tracks.step;
    const auto& a=tracks.erased;
    for(int j=b.yMin/d;j<tracks.rows-1 && j*d<b.bottom();++j)
    for(int i=b.xMin/d;i<tracks.cols-1 && i*d<b.right();++i) {
        int pos=j*tracks.cols+i;
        int tl=a[pos],tr=a[pos+1],bl=a[pos+tracks.cols],br=a[pos+tracks.cols+1];
        if(!(tl|tr|bl|br))continue;
        int left=i*d,top=j*d, right=std::min(left+d,b.right()),bottom=std::min(top+d,b.bottom());
        int first=std::max(b.xMin,left);
        bool empty=(tl&tr&bl&br)==255;
        for(int y=std::max(b.yMin,top);y<bottom;y++) {
            if(empty) {std::fill_n(b.pixels+y*b.stride+first,right-first,0);continue;}
            int l=tl*(d-(y-top))+bl*(y-top),r=tr*(d-(y-top))+br*(y-top);
            for(int x=first;x<right;++x) {
                int opacity=255-((d-(x-left))*l+(x-left)*r+d*d/2)/(d*d);
                Pixel& p=b.at(x,y);
                if(opacity==255 || !p)continue;
                unsigned k=unsigned(opacity+1);
                p=((((p&0xff00ff)*k)>>8)&0xff00ff)|((((p>>8&0xff00ff)*k))&0xff00ff00);
            }
        }
    }
}
inline float snowEdge(const Scene& s,float px) {
    const float x=px/s.scale;
    float d=s.cover*s.height, t=std::min({s.maxDepth,d,float(s.height)-d});
    float crest=.26f*std::sin(x*.016f)+.11f*std::sin(x*.029f)+.09f*std::cos(x*.044f)
                  +.36f*std::sin(x*.0065f)+.035f*std::cos(x*.12f);
    return std::max(0.f,s.height-d-t*crest);
}
inline void drawField(Canvas b,const Scene& scene) {
    if(scene.cover<=0)return;
    float k=scene.scale;
    const float y=scene.height*(1-scene.cover);
    int start=std::max(0,int(y-scene.maxDepth));
    int flat=std::min(b.h,int(y+scene.maxDepth)+1);
    // All snow below the rolling ridge is laid down as contiguous spans.
    // Color bands stay in desktop coordinates as the bank rises.
    auto colorAt=[&](int row) {
        float t=float(row)/b.h;
        return rgb(0xf0f9ff,0xbad9f3,t*.84f+.08f*std::sin(t*16));
    };
    for(int row=std::max(flat,b.yMin);row<b.bottom();++row) {
        std::fill_n(b.pixels+row*b.stride+b.xMin,b.right()-b.xMin,0xff000000|colorAt(row));
    }
    std::vector<Pixel> ridge;
    if(b.yMin<flat && b.bottom()>start) {
        ridge.resize(flat-start);
        for(int j=start;j<flat;++j)ridge[j-start]=colorAt(j);
    }
    if(b.yMin<flat+int(22*k)+1 && b.bottom()>start)
    for(int i=b.xMin;i<b.right();i++) {
        const float edge=snowEdge(scene,float(i));
        for(int j=std::max({start,int(edge),b.yMin});j<std::min(flat,b.bottom());++j) {
            b.put(i,j,ridge[j-start],unit(j+1-edge));
        }
        for(int j=std::max(b.yMin,int(edge)); j<std::min(b.bottom(),int(edge+22*k)); ++j) {
            float f=unit((j-edge)/(22*k));
            b.put(i,j,white,.94f*(1-f)*(1-f)*unit(j+1-edge));
        }
    }
    // Irregular pastel wind ridges. One horizon line shared between screens
    // would be conspicuous when users put monitors at different heights.
    float spacing=std::max(82.f*k,b.h*.135f);
    for(int band=0;band<9;band++) {
        float cy=(band+.8f)*spacing;
        if(cy+spacing<std::max(start,b.yMin) || cy-spacing>b.bottom())continue;
        for(int i=b.xMin&~1;i<b.right();i+=2) {
            float x=float(i)/k;
            float yy=cy+spacing*(.16f*std::sin(x*.006f+band*2.3f)+
                       .09f*std::cos(x*.011f-band*.6f));
            if(yy<start || yy>=b.h || yy<snowEdge(scene,float(i))+12*k)continue;
            float strength=.11f+.11f*std::cos(x*.009f+band*3.64f);
            for(int j=std::max(b.yMin,int(yy));j<std::min(b.bottom(),int(yy+spacing*.32f));j+=1) {
                float a=strength*unit(1-(j-yy)/(.32f*spacing));
                if(i>=b.xMin)b.at(i,j)=0xff000000|rgb(b.at(i,j),white,a);
                if(i+1<b.right() && b.at(i+1,j))b.at(i+1,j)=0xff000000|rgb(b.at(i+1,j),white,a);
            }
        }
    }
    Rand noise{819123u},alpha{99413u};
    int count=int(b.w*float(b.h)/(1800*k*k));
    for(int i=0;i<count;i++) {
        float x=noise.get()*b.w,yy=noise.get()*b.h,r=noise.range(.7f,2.6f)*k;
        float strength=alpha.range(.35f,.82f);
        if(x+10*k<b.xMin || x-10*k>b.right() || yy+10*k<b.yMin || yy-10*k>b.bottom())continue;
        if(yy<snowEdge(scene,x)+6*k)continue;
        if(i%23==0) b.crystal(x,yy,3*r,.95f*k,white,.7f,i*.73f);
        else b.dot(x,yy,r,i%4?white:0xb9d9ef,strength);
    }
    cutTracks(b,scene.tracks);
}
inline void falling(Canvas& b, const Scene& scene) {
    const float sx=float(b.w)/scene.width,sy=float(b.h)/scene.height;
    for(auto& f:scene.flakes) {
        const float x=f.x*sx,y=f.y*sy;
        if (f.shape<9) {
            b.crystal(x,y,f.radius,.55f*scene.scale+f.radius*.080f,0xf6fdff,f.opacity,f.phase*.36f);
        } else {
            if (f.shape>=95) b.dot(x,y,f.radius,white,f.opacity,true);
            else {
                if(f.radius>1.55f*scene.scale) b.dot(x,y,f.radius*1.75f,0xcbe7ff,.18f*f.opacity,true);
                b.dot(x,y,f.radius,0xf9fdff,f.opacity);
            }
        }
    }
}
inline void particles(Canvas& b, const Scene& scene,bool includeAir=true) {
    if(includeAir) falling(b,scene);
    for (auto& v:scene.puffs)
        b.dot(v.x,v.y,v.radius,white,unit(v.life/v.duration*1.7f));
}
inline void deposits(Canvas& b,const Scene& scene,const Settings& s) {
    if(s.ground) {
        if(!s.blanket || scene.cover*b.h<scene.maxDepth*2)drawBank(b,scene);
        if(s.blanket)drawField(b,scene);
    }
    if(s.icons) for(auto& c:scene.caps) {
        float margin=32*scene.scale;
        if(c.x+c.size+margin<b.xMin || c.x-c.size-margin>b.right() ||
           c.top+1.5f*c.size+margin<b.yMin || c.top-c.size-margin>b.bottom())continue;
        drawCap(b,c,scene,s);
    }
}
inline void paint(Canvas& b, const Scene& scene, const Settings& s) {
    deposits(b,scene,s);
    particles(b,scene);
}

// A full-size extra background image would be expensive on a large display.
// Keep just the pixels overwritten by moving snow. Replaying in reverse also
// handles overlapping, translucent flakes without leaving trails.
class FramePainter {
    std::vector<Change> undo;
    std::vector<Cap> applied;
    std::vector<float> depths;
    std::vector<std::uint8_t> lastCuts;
    Id grabbed=0;
    float lastStatic=-1;
    bool valid=false, frozen=false, ground=false, held=false, blanket=false, bury=false, air=true;
    float cover=0;
    unsigned tracks=0,sweep=0;
    Pixel* previous=nullptr;
    void restore(Canvas& b) const {
        for(auto it=undo.rbegin();it!=undo.rend();++it)b.pixels[it->index]=it->previous;
    }
    // Retain the desktop pixels already in the DIB. Repaint just the union
    // of changed mask cells, moving cap silhouettes and the advancing crest.
    // No second full-size background buffer is required, even at 4K.
    bool region(Canvas& c,const Scene& sc,const Settings& s) const {
        if(!valid || s.freeze!=frozen || s.ground!=ground || s.bury!=bury || s.blanket!=blanket ||
           sc.bank.size()!=depths.size() || sc.caps.size()!=applied.size() || sc.time<lastStatic)
            return false;
        c.xMin=c.w;c.yMin=c.h;c.xMax=c.yMax=0;
        auto add=[&](float x0,float y0,float x1,float y1) {
            c.xMin=std::max(0,std::min(c.xMin,int(x0)-2));
            c.yMin=std::max(0,std::min(c.yMin,int(y0)-2));
            c.xMax=std::min(c.w,std::max(c.xMax,int(x1)+3));
            c.yMax=std::min(c.h,std::max(c.yMax,int(y1)+3));
        };
        if(cover!=sc.cover) {
            float ripple=std::max(82.f*sc.scale,c.h*.135f)*.33f;
            add(0,c.h*(1-std::max(cover,sc.cover))-sc.maxDepth-13*sc.scale,float(c.w),
                c.h*(1-std::min(cover,sc.cover))+sc.maxDepth+35*sc.scale+ripple);
            if(!sc.cover || !cover)return false;
        }
        if(ground && (!blanket || sc.cover*c.h<2*sc.maxDepth)) {
            float stride=float(c.w)/(depths.size()-1);
            for(size_t i=0;i<depths.size();i++)if(depths[i]!=sc.bank[i])
                add((float(i)-1)*stride,c.h-sc.maxDepth-4,(float(i)+1)*stride,float(c.h));
        }
        if(tracks!=sc.tracks.revision) {
            auto& mask=sc.tracks.erased;
            if(!lastCuts.empty() && !mask.empty() && lastCuts.size()!=mask.size())return false;
            int step=sc.tracks.step,cols=sc.tracks.cols;
            size_t n=std::max(lastCuts.size(),mask.size());
            for(size_t i=0;i<n;i++) {
                if((lastCuts.empty()?0:lastCuts[i])==(mask.empty()?0:mask[i]))continue;
                int x=int(i%cols)*step,y=int(i/cols)*step;
                add(float(x-step),float(y-step),float(x+step),float(y+step));
            }
        }
        for(size_t i=0;i<applied.size();i++) {
            const auto& a=applied[i];const auto& b=sc.caps[i];
            if(a.id!=b.id || a.x!=b.x || a.top!=b.top || a.size!=b.size)return false;
            bool moved=grabbed==b.id || (sc.gesture.held && sc.gesture.id==b.id);
            if(!moved && a.mass==b.mass && (a.pulse>0)==(b.pulse>0))continue;
            float m=(moved?40.f:13.f)*sc.scale;
            add(b.x-b.size*.72f-m,b.top-b.size*.34f-m,b.x+b.size*.72f+m,b.top+1.3f*b.size+m);
        }
        return true;
    }
    bool changed(const Scene& sc,const Settings& s) const {
        if(!valid || s.freeze!=frozen || s.ground!=ground || held || sc.gesture.held ||
           s.bury!=bury || s.blanket!=blanket || cover!=sc.cover ||
           tracks!=sc.tracks.revision || sweep!=sc.sweepVersion ||
           sc.caps.size()!=applied.size() || sc.time<lastStatic) return true;
        bool update=sc.time-lastStatic>=.30f;
        if(update && sc.bank!=depths) return true;
        for(size_t i=0;i<sc.caps.size();++i) {
            const auto& a=applied[i];const auto& b=sc.caps[i];
            if(a.id!=b.id || a.x!=b.x || a.top!=b.top || a.size!=b.size ||
                a.frozen(s)!=b.frozen(s) || (a.pulse>0)!=(b.pulse>0) ||
                a.mass>b.mass || (update && b.mass-a.mass>.006f))return true;
        }
        return false;
    }
public:
    void invalidate(){valid=false;undo.clear();}
    void purge(){*this=FramePainter{};}
    bool render(Canvas b,const Scene& scene,const Settings& s,bool includeAir=true) {
        if(previous!=b.pixels || air!=includeAir || changed(scene,s)) {
            auto clipped=b;
            if(previous==b.pixels && air==includeAir && region(clipped,scene,s)) {
                restore(b);
                if(clipped.right()>clipped.xMin && clipped.bottom()>clipped.yMin) {
                    for(int j=clipped.yMin;j<clipped.bottom();j++)
                        std::fill_n(b.pixels+j*b.stride+clipped.xMin,clipped.right()-clipped.xMin,0);
                    deposits(clipped,scene,s);
                }
            } else {
                b.clear();deposits(b,scene,s);
            }
            previous=b.pixels;applied=scene.caps;depths=scene.bank;
            lastStatic=scene.time;frozen=s.freeze;ground=s.ground;held=scene.gesture.held;valid=true;
            tracks=scene.tracks.revision;sweep=scene.sweepVersion;cover=scene.cover;
            blanket=s.blanket;bury=s.bury;air=includeAir;
            lastCuts=scene.tracks.erased;grabbed=held?scene.gesture.id:0;
        } else {
            if(!includeAir && undo.empty() && scene.puffs.empty())return false;
            restore(b);
        }
        undo.clear();
        // The journal grows with the flakes, not with the screen area.
        // Release excess memory when switching away from a large storm.
        size_t expected=includeAir?size_t(42*scene.flakes.size()*scene.scale*scene.scale):0;
        if(undo.capacity()>std::max<size_t>(65536,expected*5))std::vector<Change>().swap(undo);
        b.undo=&undo;
        particles(b,scene,includeAir);
        return true;
    }
};
} // namespace snow
