#pragma once
#include "../core/paint.hpp"
#include <array>

namespace snow {
enum class Pose : int { Idle, Step, Cheer, Sleep, Float, Count };
inline constexpr int petCount=4;
inline constexpr int poseCount=int(Pose::Count);
inline constexpr const char* petNames[]={"GPT","DeepSeek","Claude","Gemini"};
inline constexpr Pixel petTints[]={0xdef6ef,0xe5efff,0xffebdb,0xefe8ff};
inline constexpr Pixel petColors[]={0x168971,0x346cd1,0xc35d28,0x7856c9};
inline constexpr int petHeights[]={66,98,143};
inline float petHeight(const Settings& s,float scale) {
    return scale*petHeights[std::clamp(s.petSize,0,2)];
}

// The source file for each pose is a square transparent 2 by 2 sheet.
// Slice on alpha once. A few isolated transparent specks can't enlarge a toy.
struct Sprite {
    std::vector<Pixel> pixels;
    int w=0,h=0;
    void extract(const std::vector<Pixel>& sheet,int side,int id) {
        int half=side/2,x0=id%2*half,y0=id/2*half;
        int x1=half,y1=half,x2=0,y2=0;
        std::vector<int> cols(half),rows(half);
        for(int y=0;y<half;y++) for(int x=0;x<half;x++) {
            unsigned a=sheet[(y+y0)*side+x+x0]>>24;
            if(a>=48) {++cols[x];++rows[y];}
        }
        for(int i=0;i<half;i++) {
            if(cols[i]>2){x1=std::min(x1,i);x2=i;}
            if(rows[i]>2){y1=std::min(y1,i);y2=i;}
        }
        if(x2<=x1 || y2<=y1) return;
        x1=std::max(0,x1-2);x2=std::min(half-1,x2+2);
        y1=std::max(0,y1-2);y2=std::min(half-1,y2+2);
        w=x2-x1+1;h=y2-y1+1;
        pixels.resize(size_t(w)*h);
        for(int y=0;y<h;y++) std::copy_n(sheet.data()+(y+y0+y1)*side+x0+x1,w,pixels.data()+y*w);
    }
    // Average premultiplied samples so no matte is introduced at the rim.
    void scaled(const Sprite& src,int height) {
        if(src.pixels.empty() || height<1)return;
        h=height; w=std::max(1,int(src.w*float(h)/src.h+.5f));
        pixels.resize(size_t(w)*h);
        float fx=float(src.w)/w, fy=float(src.h)/h;
        int n=std::clamp(int(std::ceil(fy)),2,5),area=n*n;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            unsigned red=0,blue=0,green=0,alpha=0;
            for(int j=0;j<n;j++) {
                int row=std::min(src.h-1,int((y+(j+.5f)/n)*fy))*src.w;
                for(int i=0;i<n;i++) {
                    int col=std::min(src.w-1,int((x+(i+.5f)/n)*fx));
                    Pixel p=src.pixels[row+col];
                    alpha+=p>>24;red+=p>>16&255;green+=p>>8&255;blue+=p&255;
                }
            }
            pixels[y*w+x]=((alpha/area)<<24)|((red/area)<<16)|((green/area)<<8)|(blue/area);
        }
    }
    void blit(Canvas b,float x,float foot,bool mirror=false) const {
        int x0=int(std::floor(x-w*.5f+.5f)),y0=int(std::floor(foot-h+.5f));
        int start=std::max(0,-x0),end=std::min(w,b.w-x0);
        for(int j=std::max(0,-y0);j<std::min(h,b.h-y0);++j) {
            auto src=pixels.data()+j*w;
            for(int i=start;i<end;++i) {
                auto color=src[mirror?w-i-1:i];
                if(!(color>>24))continue;
                Pixel& p=b.at(x0+i,y0+j);p=over(p,color);
            }
        }
    }
};
struct Atlas {
    std::array<std::array<Sprite,petCount>,poseCount> poses;
    bool ready(Pose p=Pose::Idle) const {return !poses[int(p)][0].pixels.empty();}
    bool load(const std::vector<Pixel>& sheet,int side,Pose p) {
        if(side<4 || side%2 || sheet.size()!=size_t(side)*side)return false;
        for(int id=0;id<petCount;++id) {
            auto& sprite=poses[int(p)][id];
            sprite.extract(sheet,side,id);
            if(sprite.w<side/10 || sprite.h<side/10)return false;
        }
        return true;
    }
    void drop(bool keepIdle=false) {
        for(int i=keepIdle?1:0;i<poseCount;i++)for(auto& s:poses[i]) s=Sprite{};
    }
    const Sprite& get(int id,Pose p) const {
        auto& frame=poses[int(p)][id];return frame.h?frame:poses[0][id];
    }
};

// All distances are in local display pixels. Gravity, strides and throw
// velocity scale with the monitor DPI. A fixed maximum substep avoids tunneling.
struct Actor {
    int id=0, direction=1;
    float x=0,foot=0,vx=0,vy=0,size=98;
    float home=0,walkTime=0,rest=0,nap=0,react=0,age=0,phase=0;
    float dx=0,dy=0,startX=0,startY=0;
    float trailX=0,trailY=0,landing=0;
    double sampled=0;
    bool held=false,air=false,moved=false;
    Rand rng{25207};
    void spawn(int index,float at,float floor,float height) {
        *this=Actor{};
        id=index;x=home=at;size=height;foot=floor;
        rng.state^=unsigned(19737*(id+1)+int(at)*107);
        direction=(index%2)?1:-1;
        rest=.8f+index*.75f;
        phase=1.7f*id;
    }
    void down(float px,float py,double now) {
        held=true;moved=false;air=false;startX=trailX=px;startY=trailY=py;
        dx=x-px;dy=foot-py;sampled=now;vx=vy=nap=walkTime=react=0;
    }
    void drag(float px,float py,double now,float k) {
        if(!held) return;
        if(std::abs(px-startX)+std::abs(py-startY)>4*k)moved=true;
        if(!moved)return;
        double dt=now-sampled;
        if(dt>=.012) {
            float weight=std::min(1.f,float(dt/.032));
            auto motion=[&](float ds,float v) {
                return v+(std::clamp(ds/float(dt),-1600*k,1600*k)-v)*weight;
            };
            vx=motion(px-trailX,vx);vy=motion(py-trailY,vy);
            trailX=px;trailY=py;sampled=now;
        }
        x=px+dx;foot=py+dy;
    }
    void cheer(float k) {
        nap=walkTime=rest=0;air=true;react=1.4f;vy=-k*(300+id*21);vx=0;
    }
    void release(double now,float k,bool cancel=false) {
        if(!held)return;
        held=false;
        if(cancel) {vx=vy=0;air=true;return;}
        if(!moved) {cheer(k);return;}
        float momentum=.68f*unit(1-float(now-sampled)/.13f);
        vx*=momentum;vy*=momentum;
        if(std::abs(vx)>9*k) direction=vx>0?1:-1;
        home=x;air=true;rest=1.3f;
    }
    Pose pose() const {
        if(held) return Pose::Float;
        if(react>.44f) return Pose::Cheer;
        if(air && (std::abs(vy)>26 || std::abs(vx)>80))return Pose::Float;
        if(nap>0) return Pose::Sleep;
        if(walkTime>0 && std::sin(phase)>.06f)return Pose::Step;
        return Pose::Idle;
    }
    float lift() const {
        if(held || air)return 0;
        float bob=walkTime>0 ? std::max(0.f,std::sin(phase))*.075f :
            (.5f+.5f*std::sin(age*2.7f+id))*(nap>0?.014f:.019f);
        return size*bob;
    }
    float half() const {return size*.58f;}
    void clampInside(float width,float floor,float k) {
        float limit=std::min(width*.5f,half());
        if(x<limit || x>width-limit) {
            direction=x<limit?1:-1;
            x=std::clamp(x,limit,width-limit);
            vx=std::abs(vx)*direction*.53f;
        }
        home=std::clamp(home,limit,width-limit);
        if(foot<size+2*k) {foot=std::min(floor,size+2*k);vy=std::abs(vy)*.3f;}
        if(held || !air)foot=std::min(foot,floor);
    }
    // Return impact strength for the snow spray.
    float tick(float dt,float width,float floor,float k) {
        dt=std::clamp(dt,0.f,.15f);
        age+=dt;
        landing=std::max(0.f,landing-dt);react=std::max(0.f,react-dt);
        clampInside(width,floor,k);
        if(held)return 0;
        if(!air && foot<floor-5*k)air=true;
        if(!air)foot=floor;
        float impact=0;
        if(air) {
            while(dt>.00001f) {
                float t=std::min(dt,1.f/90.f);dt-=t;
                vy+=1250*k*t;x+=vx*t;foot+=vy*t;
                clampInside(width,floor,k);
                if(foot>=floor && vy>=0) {
                    foot=floor;landing=.23f;
                    impact=std::max(impact,vy/k);
                    if(vy>420*k) {vy*=-.31f;vx*=.72f;}
                    else {
                        vy=vx=0;air=false;home=x;
                        rest=rng.range(1.4f,4.5f);break;
                    }
                }
            }
        } else if(nap>0) {
            nap=std::max(0.f,nap-dt);
            if(!nap)rest=rng.range(1,3);
        } else if(walkTime>0) {
            walkTime=std::max(0.f,walkTime-dt);
            phase+=dt*11.f;
            x+=direction*(16+3*id)*k*dt;
            if(std::abs(x-home)>147*k) direction=x>home?-1:1;
            clampInside(width,floor,k);
            if(!walkTime)rest=rng.range(2.5f,6.5f);
        } else if((rest-=dt)<=0) {
            float pick=rng.get();
            if(pick<.17f)nap=rng.range(6,13);
            else if(pick<.33f)cheer(k);
            else {
                walkTime=rng.range(2.2f,5.f);
                if(rng.get()<.45f)direction=-direction;
            }
        }
        return impact;
    }
};

inline void heart(Canvas b,float x,float y,float r,Pixel c,float opacity) {
    b.dot(x-r*.4f,y-r*.21f,r*.55f,c,opacity);
    b.dot(x+r*.4f,y-r*.21f,r*.55f,c,opacity);
    for(int j=0;j<int(r);j++) {
        float w=r*.89f*(1-j/r);
        b.line(x-w,y+j,x+w,y+j,1.4f,c,opacity);
    }
}
struct PetArt {
    std::array<Sprite,poseCount> frames;
    void draw(Canvas b,const Atlas& atlas,const Actor& p,float x,float feet) {
        auto pose=p.pose();
        float size=p.size;
        float height=pose==Pose::Sleep?size*.78f:size;
        const auto& src=atlas.get(p.id,pose);
        if(!src.h)return;
        int h=std::max(1,int(height+.5f));
        auto& frame=frames[int(pose)];
        if(frame.h!=h)frame.scaled(src,h);
        if(!p.air && !p.held) {
            float s=1-.38f*p.lift()/size;
            b.line(x-size*.21f*s,feet-1,x+size*.21f*s,feet-1,size*.077f,0x244771,.27f);
        }
        frame.blit(b,x,feet-p.lift(),p.direction<0 && pose==Pose::Step);
        if(p.nap>0 && !p.held) {
            for(int j=0;j<2;++j) {
                float t=std::fmod(p.age*.52f+.5f*j,1.f);
                float u=x+size*(.19f+.1f*std::sin(5*t)), v=feet-height-size*.22f*t;
                float r=size*(.018f+.04f*t);
                b.dot(u,v,r,0x93dbf9,.68f*(1-t));b.dot(u-r*.2f,v-r*.32f,r*.44f,white,1-t);
            }
        } else if(p.react>0) {
            for(int j=0;j<3;j++) {
                float t=1-p.react/1.4f;
                float xx=x+size*(j-1)*(.34f+.22f*t);
                float yy=feet+size*(j==1?-1.02f:-.83f)-t*size*.29f;
                float a=unit(p.react*3),r=size*(.081f-.035f*t);
                if(j==1)heart(b,xx,yy,r,0xf14e79,a);
                else if(p.id==1) {
                    b.dot(xx,yy,r,0x9edfff,a);b.dot(xx-r*.28f,yy-r*.3f,r*.45f,white,a);
                } else b.crystal(xx,yy,r*1.32f,r*.27f,p.id==2?0xffae36:0xffdb69,a,t*3.5f);
            }
        }
    }
};

// A local monochrome mask and this 32-bit drawing form a real Win32 cursor.
// The reference point is the center of the bristles, not the handle.
inline void broomArt(Canvas b,float x,float y,float k) {
    auto line=[&](float x0,float y0,float x1,float y1,float w,Pixel c) {
        b.line(x+x0*k,y+y0*k,x+x1*k,y+y1*k,w*k,c);
    };
    auto dot=[&](float dx,float dy,float r,Pixel c){b.dot(x+dx*k,y+dy*k,r*k,c);};
    constexpr Pixel ink=0x3a3553;
    line(5,-10,28,-37,7.5f,white);line(5,-10,28,-37,5.5f,ink);
    line(5,-10,28,-37,3.1f,0xe99245);line(9,-15,26,-36,1.1f,0xffdd9c);
    dot(28,-37,3.7f,ink);dot(28,-37,2.25f,0xf8b85f);
    for(int pass=0;pass<3;++pass)for(int j=-5;j<=5;++j) {
        float ax=8+j*.55f,ay=-13+j*.45f,bx=-2+j*2.38f,by=.5f+j*1.8f-j*j*.10f;
        line(ax,ay,bx,by,pass==0?8.f:pass==1?6.f:3.45f,
             pass==0?white:pass==1?ink:j%3==0?0xe48b35:j%2?0xffcf65:0xffb943);
    }
    line(2,-18,14,-9,7,ink);line(2,-18,14,-9,4,0x28b1b3);
    line(2,-18,12,-11,1.3f,0x8ff3dc);
    dot(13,-17,4,ink);dot(13,-17,2.7f,0xf45d53);dot(12.5f,-17.5f,1,white);
}
} // namespace snow
