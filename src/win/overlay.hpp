#pragma once
#include "ui.hpp"

namespace win {
inline constexpr wchar_t weatherClass[]=L"Snowrest.Weather.11";
inline constexpr wchar_t gripClass[]=L"Snowrest.Frost.11";
inline constexpr wchar_t panelClass[]=L"Snowrest.Control.11";
inline double seconds() {return GetTickCount64()*.001;}
struct Display {
    HMONITOR monitor{};
    snow::WorkArea work;
    float scale=1;
    RECT full{};
    bool primary=false;
};
inline BOOL CALLBACK enumerate(HMONITOR h,HDC,LPRECT,LPARAM data) {
    MONITORINFO info{};info.cbSize=sizeof(info);
    if(GetMonitorInfoW(h,&info)) {
        RECT r=info.rcWork;
        if(r.right>r.left && r.bottom>r.top)
            reinterpret_cast<std::vector<Display>*>(data)->push_back(
                {h,{int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top)},scaleFor(h),info.rcMonitor,(info.dwFlags&MONITORINFOF_PRIMARY)!=0});
    }
    return TRUE;
}
inline std::vector<Display> displays() {
    std::vector<Display> result;
    EnumDisplayMonitors(nullptr,nullptr,enumerate,reinterpret_cast<LPARAM>(&result));
    return result;
}
inline constexpr wchar_t petClass[]=L"Snowrest.Companion.11";
inline bool present(HWND window,DIB& surface,int left,int top) {
    SIZE sz{surface.canvas.w,surface.canvas.h};
    POINT src{},dest{left,top};
    BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return UpdateLayeredWindow(window,nullptr,&dest,&sz,surface.dc,&src,0,&blend,ULW_ALPHA)!=0;
}
inline void raise(HWND h) {
    if(!IsWindowVisible(h) || !(GetWindowLongW(h,GWL_EXSTYLE)&WS_EX_TOPMOST) || IsIconic(h)) {
        if(IsIconic(h))ShowWindow(h,SW_SHOWNOACTIVATE);
        SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
}
inline HCURSOR broomCursor(float scale) {
    int side=std::clamp(int(std::round(56*scale)),36,160);
    float k=side/56.f;
    DIB color;
    if(!color.create(side,side))return nullptr;
    color.canvas.clear();
    int x=int(19*k),y=int(42*k);
    snow::broomArt(color.canvas,float(x),float(y),k);
    std::vector<unsigned char> transparentMask(((side+15)/16)*2*side,0);
    HBITMAP mask=CreateBitmap(side,side,1,1,transparentMask.data());
    if(!mask)return nullptr;
    ICONINFO info{FALSE,DWORD(x),DWORD(y),mask,color.bmp};
    SelectObject(color.dc,color.previous);color.previous=nullptr;
    HCURSOR cursor=CreateIconIndirect(&info);
    DeleteObject(mask);
    return cursor;
}
struct Layer {
    Display screen;
    snow::Scene scene;
    snow::FramePainter renderer;
    DIB surface,air;
    HWND window{},grip{},sky{};
    HCURSOR brush{};
    bool sleeping=false,obscured=false,ready=false,input=false;
    bool brushing=false,broomMode=false;
    float brushX=0,brushY=0;
    std::vector<RECT> shapes;
    POINT lastCursor{LONG_MIN,LONG_MIN};
    explicit Layer(Display d) : screen(d),scene(unsigned(GetTickCount64())^unsigned(d.work.left*7+d.work.top)) {
        auto& a=d.work;
        scene.resize(a.width,a.height,d.scale);
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
            weatherClass,L"",WS_POPUP,a.left,a.top,a.width,a.height,
            nullptr,nullptr,GetModuleHandleW(nullptr),this);
    }
    Layer(const Layer&)=delete;
    ~Layer() {
        disableGrip();disableSky();
        if(window)DestroyWindow(window);
        if(brush)DestroyCursor(brush);
    }
    void disableSky() {
        if(sky) {DestroyWindow(sky);sky=nullptr;}
        if(air.bmp)air.reset();
    }
    void hideDesktop(bool release) {
        if(grip)disableGrip();
        if(window && IsWindowVisible(window))ShowWindow(window,SW_HIDE);
        if(release && surface.bmp)surface.reset();
        if(release)renderer.purge();
        else if(ready)renderer.invalidate();
        scene.gesture.stop();ready=false;
    }
    void conceal() {hideDesktop(true);disableSky();}
    void endBrush() {
        brushing=false;
        if(grip && GetCapture()==grip)ReleaseCapture();
    }
    void stroke(float x,float y,const snow::Settings& s,bool start=false) {
        if(start) {scene.gesture.stop();brushing=true;brushX=x;brushY=y;}
        if(!brushing || !s.broom)return;
        if(start || std::abs(x-brushX)+std::abs(y-brushY)>1.1f*screen.scale) {
            scene.sweep(brushX,brushY,x,y,s);brushX=x;brushY=y;
        }
    }
    void disableGrip() {
        if(grip) {
            if(GetCapture()==grip) ReleaseCapture();
            ShowWindow(grip,SW_HIDE);
            DestroyWindow(grip);grip=nullptr;
        }
        brushing=false;input=false;shapes.clear();
        if(scene.gesture.held)scene.gesture.stop();
    }
    void updateGrip(const snow::Settings& s) {
        if((!s.broom && (!s.freeze || !s.icons)) || s.paused || sleeping || obscured || !ready) {if(grip)disableGrip();return;}
        if(broomMode!=s.broom) {disableGrip();broomMode=s.broom;}
        std::vector<RECT> current;
        if(s.broom) {
            current.push_back({0,0,screen.work.width,screen.work.height});
            if(!brush)brush=broomCursor(screen.scale);
        } else for(const auto& c:scene.caps) if(c.frozen(s)) {
            current.push_back({LONG(std::ceil(c.x-c.size*.5f)),LONG(std::ceil(c.top-c.size*.185f)),
                               LONG(std::floor(c.x+c.size*.5f)),LONG(std::floor(c.top+c.size))});
        }
        if(current.empty()) {if(grip) disableGrip();return;}
        if(shapes.size()==current.size() &&
            std::memcmp(shapes.data(),current.data(),current.size()*sizeof(RECT))==0) return;
        // The snow surface stays click-through. A second, sparse window only
        // captures input for frost or the explicitly selected broom tool.
        auto& a=screen.work;
        if(!grip) {
            grip=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
                gripClass,L"",WS_POPUP,a.left,a.top,a.width,a.height,
                nullptr,nullptr,GetModuleHandleW(nullptr),this);
            if(!grip || !SetLayeredWindowAttributes(grip,0,1,LWA_ALPHA)) {disableGrip();return;}
        }
        HRGN region=CreateRectRgn(0,0,0,0);
        bool ok=region!=nullptr;
        for(const RECT& box:current) {
            HRGN part=CreateRectRgnIndirect(&box);
            if(!part || CombineRgn(region,region,part,RGN_OR)==ERROR)ok=false;
            if(part) DeleteObject(part);
            if(!ok) break;
        }
        if(!ok || !SetWindowRgn(grip,region,TRUE)) {
            if(region)DeleteObject(region);
            disableGrip();return;
        }
        input=true;shapes.swap(current);
    }
    void pointer(const Desktop& desk,double now,const snow::Settings& s) {
        if(s.broom) {
            if(brushing && !(GetAsyncKeyState(VK_LBUTTON)&0x8000))endBrush();
            return;
        }
        if(!s.icons || scene.caps.empty() || sleeping || obscured)return;
        POINT p{};
        if(!GetCursorPos(&p))return;
        const auto& a=screen.work;
        int x=p.x-a.left, y=p.y-a.top;
        auto& g=scene.gesture;
        if(g.held) {
            if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000)) {
                g.stop();if(grip && GetCapture()==grip) ReleaseCapture();
            } else if(scene.motion(float(x),float(y),now,s,false) && grip && GetCapture()==grip) {
                ReleaseCapture();
            }
        } else if(p.x!=lastCursor.x || p.y!=lastCursor.y || g.id) {
            const bool here=x>=0 && y>=0 && x<a.width && y<a.height &&
                            !(GetAsyncKeyState(VK_LBUTTON)&0x8000) && desk.at(p);
            scene.motion(float(x),float(y),now,s,here);
        }
        lastCursor=p;
    }
    bool front() {
        auto r=screen.full;
        int w=r.right-r.left,h=r.bottom-r.top;
        if(!air.create(w,h))return false;
        if(!sky)sky=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
            weatherClass,L"",WS_POPUP,r.left,r.top,w,h,nullptr,nullptr,GetModuleHandleW(nullptr),this);
        if(!sky)return false;
        air.canvas.clear();
        snow::falling(air.canvas,scene);
        if(!present(sky,air,r.left,r.top)) {disableSky();return false;}
        raise(sky);
        return true;
    }
    bool frame(const snow::Settings& s,float dt) {
        if(!window || sleeping || s.paused)return false;
        const auto& a=screen.work;
        scene.tick(dt,s);
        bool above=s.front && front();
        if(!s.front && sky)disableSky();
        if(obscured)return above;
        if(!surface.create(a.width,a.height)) {hideDesktop(true);return above;}
        if(renderer.render(surface.canvas,scene,s,!above) || !ready)
            ready=present(window,surface,a.left,a.top);
        if(!ready)hideDesktop(true);
        else updateGrip(s);
        return ready || above;
    }
};
} // namespace win
