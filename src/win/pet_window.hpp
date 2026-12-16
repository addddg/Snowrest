#pragma once
#include "overlay.hpp"

namespace win {
using Layers=std::vector<std::unique_ptr<Layer>>;
inline Layer* primary(const Layers& layers) {
    for(auto& l:layers)if(l->screen.primary)return l.get();
    return layers.empty()?nullptr:layers.front().get();
}

struct PetWindow {
    HWND window{};
    Layer* layer=nullptr;
    DIB surface;
    snow::Actor actor;
    snow::PetArt art;
    bool ready=false,pass=false;
    int left=0,top=0;
    PetWindow(const PetWindow&)=delete;
    PetWindow()=default;
    ~PetWindow(){close();}
    void cancel() {
        if(actor.held) actor.release(seconds(),layer?layer->screen.scale:1,true);
        if(window && GetCapture()==window)ReleaseCapture();
    }
    void hide(){
        cancel();
        if(window && IsWindowVisible(window)) ShowWindow(window,SW_HIDE);
        ready=false;
    }
    void close() {
        hide();
        if(window)DestroyWindow(window);
        window=nullptr;layer=nullptr;
        surface.reset();art={};pass=false;
    }
    float floor(const snow::Settings& s) const {
        auto& sc=layer->scene;
        float d=s.ground?.64f*sc.depth(actor.x):0;
        if(s.blanket)d=std::max(d,std::min(sc.height*.22f,sc.height-snow::snowEdge(sc,actor.x)));
        return sc.height-std::max(3*sc.scale,d);
    }
    void spawn(int index,Layer* desktop,const snow::Settings& s) {
        cancel();
        layer=desktop;
        if(!layer)return;
        auto& area=layer->screen.work;
        float size=snow::petHeight(s,layer->screen.scale);
        float pos=area.width-std::min(area.width*.205f,1.52f*size)*(index+.82f);
        actor.spawn(index,pos,float(area.height),size);
        actor.foot=floor(s);
        if(!window)window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_NOACTIVATE,
            petClass,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),this);
    }
    void mouse(const Layers& layers,POINT pos,double now,const snow::Settings& s) {
        if(!actor.held || !layer)return;
        auto monitor=MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST);
        if(monitor!=layer->screen.monitor)for(auto& l:layers) {
            if(l->screen.monitor!=monitor)continue;
            float ratio=l->screen.scale/layer->screen.scale;
            actor.dx*=ratio;actor.dy*=ratio;actor.vx*=ratio;actor.vy*=ratio;
            actor.trailX=pos.x-l->screen.work.left;actor.trailY=pos.y-l->screen.work.top;
            actor.sampled=now;actor.moved=true;
            layer=l.get();break;
        }
        const auto& d=layer->screen;
        actor.size=snow::petHeight(s,d.scale);
        actor.drag(float(pos.x-d.work.left),float(pos.y-d.work.top),now,d.scale);
        actor.clampInside(float(d.work.width),floor(s),d.scale);
    }
    bool draw(const snow::Settings& s,snow::Atlas& atlas) {
        if(!layer || !window)return false;
        auto& screen=layer->screen;
        if(s.broom!=pass) {
            auto style=GetWindowLongW(window,GWL_EXSTYLE);
            SetWindowLongW(window,GWL_EXSTYLE,s.broom?style|WS_EX_TRANSPARENT:style&~WS_EX_TRANSPARENT);
            pass=s.broom;
            if(pass)cancel();
        }
        if(!s.petTop && (GetWindowLongW(window,GWL_EXSTYLE)&WS_EX_TOPMOST))
            SetWindowPos(window,HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE);
        int side=int(std::ceil(actor.size*1.48f));
        if(!surface.create(side,side)) {hide();return false;}
        auto pose=actor.pose();
        if(!loadPose(atlas,pose) && !loadPose(atlas,snow::Pose::Idle)) {hide();return false;}
        float x=side*.5f,y=side-actor.size*.05f;
        left=screen.work.left+int(std::round(actor.x-x));
        top=screen.work.top+int(std::round(actor.foot-y));
        surface.canvas.clear();
        art.draw(surface.canvas,atlas,actor,x,y);
        if(!present(window,surface,left,top)) {hide();return false;}
        ready=true;
        if(s.petTop)raise(window);
        return true;
    }
    void tick(const snow::Settings& s,snow::Atlas& atlas,float dt) {
        if(!window || !layer)return;
        if((layer->obscured || layer->sleeping) && !s.petTop && !actor.held) {hide();return;}
        auto& d=layer->screen;
        actor.size=snow::petHeight(s,d.scale);
        float collision=actor.tick(dt,float(d.work.width),floor(s),d.scale);
        if(collision>100 && !layer->obscured)
            layer->scene.spray(actor.x,actor.foot,0,int(std::clamp(collision*.041f,6.f,29.f)));
        draw(s,atlas);
    }
};

struct Companions {
    std::array<PetWindow,snow::petCount> items;
    void hide(){for(auto& p:items)p.hide();}
    void close(){for(auto& p:items)p.close();}
    void sync(const Layers& layers,const snow::Settings& s,bool recall=false) {
        auto home=primary(layers);
        for(int i=0;i<snow::petCount;i++) {
            auto& p=items[i];
            if(!(s.pets&(1u<<i)) || !home) {
                if(p.window)p.close();
            } else if(!p.window || recall)p.spawn(i,home,s);
        }
    }
    bool tick(const Layers& layers,const snow::Settings& s,snow::Atlas& atlas,float dt,double now) {
        bool place=false;
        for(auto& p:items) {
            bool shown=p.ready;
            if(!p.window)continue;
            // NOACTIVATE windows may not own capture outside their current
            // monitor. While held, keep following the mouse across displays.
            if(p.actor.held) {
                POINT cursor{};
                if(GetAsyncKeyState(VK_LBUTTON)&0x8000) {
                    if(GetCursorPos(&cursor))p.mouse(layers,cursor,now,s);
                } else {
                    p.actor.release(now,p.layer->screen.scale);
                    if(GetCapture()==p.window)ReleaseCapture();
                }
            }
            p.tick(s,atlas,dt);
            if(!shown && p.ready)place=true;
        }
        for(size_t i=0;i<items.size();i++)for(size_t j=0;j<i;j++) {
            auto& a=items[i];auto& b=items[j];
            if(!a.ready || !b.ready || a.layer!=b.layer ||
               a.actor.held || b.actor.held || a.actor.air || b.actor.air)continue;
            auto& u=a.actor;auto& v=b.actor;
            float margin=.44f*(u.size+v.size);
            if(std::abs(u.x-v.x)>=margin)continue;
            int side=u.x<v.x?-1:1;
            float step=std::min(.5f*(margin-std::abs(u.x-v.x)),dt*margin);
            u.x+=step*side;v.x-=step*side;u.direction=side;v.direction=-side;
        }
        return place;
    }
};
} // namespace win
