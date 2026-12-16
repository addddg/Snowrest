#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "drifts.hpp"

// Coordinates are local to a display, in Windows pixels or AppKit points, y downward.
namespace snow {
using Id = std::uint64_t;
struct Settings {
    int level = 1; // Presets for the original four-level controls.
    bool ground = true, icons = true, freeze = false, eco = true, paused = false;
    int amount=0; // 0 retains the four-level UI, 1..100 is continuous.
    bool bury=false, blanket=false, front=false, broom=false;
    unsigned pets=0;
    int petSize=1;
    bool petTop=false;
};
inline constexpr int stormAt=60;
inline constexpr int milestones[]={1,7,20,stormAt,100};
inline constexpr int defaultAmount=35;
inline Settings windowsDefaults() {
    Settings s; s.amount=defaultAmount; s.pets=1;
    return s;
}
struct Profile {
    int density, fps, ecoFps;
    float speed, wind, groundRate, capSeconds;
};
inline constexpr Profile weather[] = {
    { 150, 20, 15, .76f,   5.f, .125f, 145.f },
    { 355, 24, 18, 1.0f,  16.f, .235f,  80.f },
    { 815, 28, 20, 1.24f, 39.f, .48f,   43.f },
    {2280, 34, 24, 1.73f, 142.f, .93f,  24.f },
    {3876, 34, 24, 1.73f, 160.f,1.58f,  15.f }
};
inline const Profile& profile(int level) { return weather[std::clamp(level,0,3)]; }
inline int band(int percent) {
    return percent>=stormAt?3:percent>=20?2:percent>=7?1:0;
}
inline float blendAmount(int amount,int i) {
    return float(std::clamp(amount,1,100)-milestones[i])/(milestones[i+1]-milestones[i]);
}
inline Profile profile(const Settings& s) {
    if(!s.amount)return profile(s.level);
    int i=band(s.amount);
    float t=blendAmount(s.amount,i);
    auto a=weather[i], b=weather[i+1];
    auto lerp=[&](float x,float y) {return x+t*(y-x);};
    return {int(lerp(a.density,b.density)+.5f),int(lerp(a.fps,b.fps)+.5f),
       int(lerp(a.ecoFps,b.ecoFps)+.5f),lerp(a.speed,b.speed),lerp(a.wind,b.wind),
       lerp(a.groundRate,b.groundRate),lerp(a.capSeconds,b.capSeconds)};
}
inline int fps(const Settings& s) {
    const auto p=profile(s);
    return s.paused ? 0 : s.eco ? p.ecoFps : p.fps;
}
inline float unit(float x) { return std::clamp(x, 0.f, 1.f); }
struct Rand {
    unsigned state;
    unsigned next() {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return state;
    }
    float get() { return (next() & 0xffffff) / 16777216.f; }
    float range(float lo, float hi) { return lo + (hi - lo) * get(); }
};
struct Site {
    Id id;
    float x, top, size; // icon center x, visual top edge, width
};
struct Cap : Site {
    float mass = 0, rest = 0, rate = 1, pulse = 0;
    bool frozen(const Settings& s) const {
        return s.icons && s.freeze && !s.paused && mass >= .82f;
    }
    bool contains(float px, float py) const {
        return std::abs(px-x) <= size*.5f + 1 && py >= top - size*.2f && py < top + size;
    }
};
struct Flake {
    float x, y, depth, phase, sway, fall, radius, opacity;
    unsigned shape;
};
struct Puff {
    float x, y, vx, vy, radius, life, duration;
};

// Require three deliberate strokes on the same axis. Time and amplitude tests
// keep ordinary pointing, small hand tremors, and a single drag from clearing snow.
class Shake {
    float originX=0, originY=0, extreme=0, threshold=0;
    double last=0, start=0;
    int direction=0, turns=0;
    bool vertical=false;
public:
    Id id=0;
    bool held=false;
    float dx=0, dy=0;
    void stop() { *this = Shake{}; }
    void begin(Id key, bool pressed, float x, float y, double now, float scale) {
        stop();
        id=key; held=pressed; originX=x; originY=y; start=last=now;
        threshold = (pressed? 11.f:13.f)*scale;
    }
    bool move(float x, float y, double now, float scale) {
        if (!id) return false;
        const float mx=x-originX, my=y-originY;
        if (held) {
            dx = std::clamp(mx*.7f, -30.f*scale, 30.f*scale);
            dy = std::clamp(my*.55f, -18.f*scale, 14.f*scale)-5*scale;
        }
        if (now<last || now-last>.52 || now-start>1.45 ||
            (!held && (std::abs(mx)>91*scale || std::abs(my)>76*scale))) {
            if (held) begin(id, true, x, y, now, scale); else stop();
            return false;
        }
        if (!direction) {
            if (std::max(std::abs(mx),std::abs(my))<threshold) return false;
            vertical=std::abs(my)>std::abs(mx);
            extreme=vertical?my:mx;
            direction=extreme>0 ? 1 : -1;
            last=now;
        } else {
            float v=vertical?my:mx;
            if ((v-extreme)*direction>=0) extreme=v;
            else if ((extreme-v)*direction>=threshold*1.24f) {
                direction=-direction; extreme=v; last=now;
                if (++turns>=2) return true;
            }
        }
        return false;
    }
};

class Scene {
    Rand rng;
    std::vector<std::vector<int>> cols;
    float binWidth=1, windPhase=0, diffTime=0;
    static constexpr float pi=3.14159265f;
    void resetFlake(Flake& f, bool anywhere) {
        f.x=rng.range(-5.f,width+5.f);
        f.depth=rng.get();
        f.phase=rng.range(-pi,pi);
        f.sway=rng.range(.72f,1.64f);
        f.fall=rng.range(.75f,1.25f)*(32+f.depth*66);
        f.radius=scale*(.65f+f.depth*f.depth*1.65f)*rng.range(.7f,1.3f);
        f.opacity=rng.range(.58f,1.f)*(.46f+f.depth*.54f);
        f.shape=rng.next()%100;
        if (f.shape<9) { f.radius=scale*rng.range(3.1f,6.5f); f.opacity*=1.14f; }
        if (f.shape>=95) { f.radius*=2.25f; f.opacity*=.52f; }
        f.y=anywhere ? rng.range(0.f,height) : -rng.range(3,21)*scale;
    }
    int col(float x) const { return std::clamp(int(x/binWidth),0,int(cols.size())-1); }
    void deposit(int k, float amount) {
        for (int d=-2;d<=2;++d) {
            int j=k+d;
            if (j>=0 && j<int(bank.size()))
                bank[j]=std::min(bank[j]+amount*(1.f-std::abs(d)*.31f),maxDepth);
        }
    }
    bool landOnIcon(const Flake& f, float oldY, const Settings& s) {
        if (cols.empty() || !s.icons || f.depth<.28f) return false;
        for (auto j : cols[col(f.x)]) {
            auto& c=caps[j];
            const float edge=c.top-c.mass*c.size*.12f;
            if (oldY<=edge && f.y>=edge && std::abs(f.x-c.x)<c.size*.52f && c.rest<=0) {
                c.mass=unit(c.mass+.008f);
                return true;
            }
        }
        return false;
    }
public:
    int width=1,height=1;
    float scale=1, time=0, maxDepth=0;
    bool demo=false;
    std::vector<Cap> caps;
    std::vector<Flake> flakes;
    std::vector<Puff> puffs;
    std::vector<float> bank;
    Tracks tracks;
    float cover=0; // fraction of desktop height
    unsigned sweepVersion=0;
    Shake gesture;
    explicit Scene(unsigned seed=12345) : rng{seed?seed:1} {}
    void resize(int w,int h,float factor,bool preview=false) {
        width=std::max(1,w); height=std::max(1,h); scale=std::clamp(factor,.5f,5.f);
        demo=preview; maxDepth=std::min(height*.12f,(demo?15.f:38.f)*scale);
        flakes.clear(); puffs.clear(); caps.clear(); gesture.stop();
        tracks.size(width,height,scale);
        diffTime=cover=0;
        bank.assign(std::max(3,int(std::ceil(width/(12*scale)))+1),0.f);
        binWidth=72*scale;
        cols.clear(); cols.resize(1+int(width/binWidth));
    }
    void sync(const std::vector<Site>& icons) {
        std::vector<Cap> next;
        next.reserve(icons.size());
        std::sort(caps.begin(),caps.end(),[](const Cap& a,const Cap& b){return a.id<b.id;});
        for (auto& list:cols) list.clear();
        for (const auto& p:icons) {
            if (!p.id || !std::isfinite(p.x) || !std::isfinite(p.top) ||
                p.x<0 || p.x>=width || p.top >= height || p.top< -p.size ||
                !(p.size>=8 && p.size<1024)) continue;
            Cap c{};
            auto it=std::lower_bound(caps.begin(),caps.end(),p.id,
                [](const Cap& a,Id key){return a.id<key;});
            if (it!=caps.end() && it->id==p.id) c=*it;
            else c.rate=.86f+float((p.id*2654435761ULL)>>8 & 255)/910.f;
            static_cast<Site&>(c)=p;
            for (int i=col(p.x-p.size*.54f);i<=col(p.x+p.size*.54f);++i)
                cols[i].push_back(int(next.size()));
            next.push_back(c);
        }
        caps.swap(next);
        if (gesture.id && !byId(gesture.id)) gesture.stop();
    }
    Cap* byId(Id key) {
        for (auto& c:caps) if(c.id==key) return &c;
        return nullptr;
    }
    float depth(float x) const {
        if (bank.size()<2) return 0;
        float p=unit(x/width)*(bank.size()-1);
        int i=std::min(int(p),int(bank.size())-2);
        return bank[i]+(p-i)*(bank[i+1]-bank[i]);
    }
    void clear() {
        gesture.stop();
        cover=0; diffTime=0; tracks.reset(); ++sweepVersion;
        for (auto& c:caps) {c.mass=0; c.rest=0; c.pulse=0;}
        std::fill(bank.begin(),bank.end(),0.f); puffs.clear();
    }
    void fill(const Settings& s) {
        clear();
        if(s.ground) {
            std::fill(bank.begin(),bank.end(),maxDepth);
            if(s.blanket)cover=1;
        }
        if(s.icons)for(auto& c:caps)c.mass=1;
    }
    void apply(const Settings& s) {
        if (!s.icons) { sync({}); puffs.clear(); }
        if (!s.ground) std::fill(bank.begin(),bank.end(),0.f);
        if (!s.ground || !s.blanket) {cover=0; tracks.reset();}
        if (s.paused || s.broom || (!s.freeze && gesture.held && !demo)) gesture.stop();
    }
    void shed(Cap& c) {
        const int count=int(10+c.mass*26);
        if (puffs.size()+count<300) {
            for(int i=0;i<count;i++) {
                const float t=rng.range(.33f,.9f);
                puffs.push_back({c.x+gesture.dx+rng.range(-.5f,.5f)*c.size,
                   c.top+gesture.dy, rng.range(-94,94)*scale,rng.range(-92,5)*scale,
                   rng.range(.8f,2.9f)*scale,t,t});
            }
        }
        if(cover>0 && c.top+c.size*1.4f>height*(1-cover)-maxDepth)
            tracks.brush(c.x,c.top+c.size*.28f,c.x,c.top+c.size*.76f,c.size*.84f);
        c.mass=0; c.rest=demo?1.4f:8.f; c.pulse=0;
        gesture.stop();
    }
    void spray(float x,float y,float side,int count) {
        for(int i=0;i<count && puffs.size()<300;i++) {
            float t=rng.range(.26f,.7f);
            puffs.push_back({x+rng.range(-10,10)*scale,y+rng.range(-4,3)*scale,
                (rng.range(-73,73)+side*90)*scale,rng.range(-128,-30)*scale,
                rng.range(1.1f,3.4f)*scale,t,t});
        }
    }
    // Sweeping is a local operation. It never moves a real Explorer item.
    bool sweep(float ax,float ay,float bx,float by,const Settings& s) {
        if(!s.broom || s.paused) return false;
        float radius=36*scale;
        if(std::max(ax,bx)<-radius || std::min(ax,bx)>width+radius ||
           std::max(ay,by)<-radius || std::min(ay,by)>height+radius) return false;
        gesture.stop();
        if(s.icons) for(auto& c:caps) {
            float reach=radius+.42f*c.size;
            float cy=c.top+c.size*(s.bury?.42f:.12f);
            if(c.mass>0 && (strokeDistance2(c.x,cy,ax,ay,bx,by)<=reach*reach ||
                 strokeDistance2(c.x,c.top+c.size*.72f,ax,ay,bx,by)<=reach*reach))
                shed(c);
        }
        if(s.ground) {
            if(s.blanket && cover>0 && std::max(ay,by)+radius>=height*(1-cover)-maxDepth)
                tracks.brush(ax,ay,bx,by,radius);
            if(std::max(ay,by)+radius>=height-maxDepth) {
                for(size_t i=0;i<bank.size();i++) {
                    float x=float(i)*width/(bank.size()-1);
                    float d2=strokeDistance2(x,height-bank[i]*.44f,ax,ay,bx,by);
                    if(d2<radius*radius) bank[i]*=unit((std::sqrt(d2)/radius-.53f)*2.15f);
                }
            }
        }
        float vx=std::clamp((bx-ax)/(9*scale),-1.f,1.f);
        for(auto& f:flakes) {
            float d2=strokeDistance2(f.x,f.y,ax,ay,bx,by);
            if(d2<radius*radius) {
                f.x+=((std::abs(vx)>.1f)?vx:(f.x<bx?-1:1))*(radius-std::sqrt(d2));
                f.y-=scale*rng.range(8,20);
            }
        }
        spray(bx,by,vx,5);
        ++sweepVersion;
        return true;
    }
    bool press(float x,float y,double now,const Settings& s) {
        if (s.paused || !s.icons) return false;
        for (auto& c:caps) {
            if (c.contains(x,y) && (c.frozen(s)||demo)) {
                gesture.begin(c.id,true,x,y,now,scale); c.pulse=.6f; return true;
            }
        }
        return false;
    }
    // Hover gestures never consume mouse events. Frozen caps require a press.
    bool motion(float x,float y,double now,const Settings& s,bool hoverAllowed) {
        if(s.paused || !s.icons) { gesture.stop(); return false; }
        if(!gesture.held && !hoverAllowed) { gesture.stop(); return false; }
        if(gesture.id) {
            auto c=byId(gesture.id);
            if (!c || (!gesture.held && c->frozen(s))) gesture.stop();
            else if(gesture.move(x,y,now,scale)) { shed(*c); return true; }
        }
        if(!gesture.id && hoverAllowed) {
            for(auto& c:caps) if (!c.frozen(s) && c.mass>.055f &&
                c.contains(x,y)) {
                gesture.begin(c.id,false,x,y,now,scale); break;
            }
        }
        return false;
    }
    int population(const Settings& s) const {
        float area=float(width)*height/(1920.f*1080.f*scale*scale);
        // Interpolate after the original per-monitor caps and energy saving.
        // Even at 4K, 100% is 1.70 times the actual old blizzard population.
        auto count=[&](int i) {
            float n=profile(i).density*(s.eco?.76f:1.f);
            if(demo) return std::clamp(int(n*.13f),20,230);
            return std::clamp(int(n*std::clamp(area,.25f,2.5f)),20,4900);
        };
        if(!s.amount) return count(s.level);
        int i=band(s.amount);
        float low=float(count(i)), high=i==3?low*1.7f:float(count(i+1));
        return int(low+(high-low)*blendAmount(s.amount,i)+.5f);
    }
    void tick(float dt, const Settings& s) {
        if (s.paused) return;
        dt=std::clamp(dt,0.f,.15f);
        const auto p=profile(s);
        int n=population(s);
        if (int(flakes.size())>n) flakes.resize(n);
        while (int(flakes.size())<n) {
            Flake f; resetFlake(f,true); flakes.push_back(f);
        }
        time+=dt;
        windPhase=std::fmod(windPhase+dt*.49f,pi*20);
        float wind=p.wind*(.65f*std::sin(windPhase)+.4f*std::cos(windPhase*.4f)+.52f);
        const float motionScale=scale*(demo?.71f:1.f);
        for(auto& f:flakes) {
            const float old=f.y;
            f.phase+=dt*f.sway;
            if(f.phase>pi) f.phase-=2*pi;
            float breeze=(wind+std::sin(f.phase)*18*f.sway)*(.48f+f.depth*.73f);
            f.x+=breeze*dt*motionScale;
            if(f.x>width+9*scale) f.x-=width+18*scale;
            if(f.x< -9*scale) f.x+=width+18*scale;
            f.y+=f.fall*p.speed*dt*motionScale;
            if (landOnIcon(f,old,s) && !s.front) resetFlake(f,false);
            else if(f.y>=height-maxDepth) {
                float edge=height-(s.ground?depth(f.x):0);
                if(s.ground && f.y>=edge && (!s.front || old<edge))
                    deposit(int(unit(f.x/width)*(bank.size()-1)+.5f),scale*.15f);
                // In front of applications a flake continues to the physical
                // screen edge even after contributing to the desktop drift.
                if(f.y>=(s.front?float(height):edge))resetFlake(f,false);
            }
        }
        if(s.icons) for(auto& c:caps) {
            c.pulse=std::max(c.pulse-dt,0.f);
            if (c.rest>0) c.rest-=dt;
            else c.mass=unit(c.mass+dt*c.rate/(demo?5.2f:p.capSeconds));
        }
        if(s.ground) {
            diffTime+=dt;
            if (diffTime>=.23f) {
                if(s.blanket && !demo) {
                    cover=unit(cover+diffTime/(p.capSeconds*2.25f+9.f));
                    tracks.snow((5.5f+p.groundRate*4.5f)*diffTime);
                }
                // Background snowfall keeps the leeward edges growing too.
                const float amount=scale*diffTime*(demo?.45f:p.groundRate);
                float prev=bank.front();
                for(size_t i=0;i<bank.size();++i) {
                    float here=bank[i], after=i+1<bank.size()?bank[i+1]:here;
                    float change=(prev+after-2*here)*.14f;
                    bank[i]=std::clamp(here+change+amount*rng.range(.72f,1.28f),0.f,maxDepth);
                    prev=here;
                }
                diffTime=0;
            }
        }
        for(auto& v:puffs) {
            v.x+=v.vx*dt; v.y+=v.vy*dt;
            v.vy+=dt*265*scale; v.life-=dt;
        }
        puffs.erase(std::remove_if(puffs.begin(),puffs.end(),[](const Puff& a){return a.life<=0;}),puffs.end());
    }
};
} // namespace snow
