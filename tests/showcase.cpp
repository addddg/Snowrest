// Render a fictional desktop with the same snow simulation as the application.
// No screen capture and no real shell items are used. Pipe stdout to FFmpeg.
#define WINVER 0x0a00
#define _WIN32_WINNT 0x0a00
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "../src/win/ui.hpp"
#include <io.h>
#include <fcntl.h>
#include <cstdio>
using namespace snow;

static void folder(Canvas b,float x,float y,Pixel front,Pixel dark) {
    b.roundRect(x-33,y+6,68,55,7,0x102038,.4f);
    b.roundRect(x-32,y,31,23,5,dark);b.roundRect(x-32,y+7,64,49,6,dark);
    b.roundRect(x-28,y+12,56,29,4,0xf6fcff);
    b.roundRect(x-35,y+18,70,42,6,rgb(front,white,.38f));
    b.roundRect(x-35,y+22,70,38,6,front);
    b.line(x-23,y+29,x-10,y+29,2.5f,white,.64f);
}
static void document(Canvas b,float x,float y) {
    b.roundRect(x-26,y+3,56,66,6,0x102038,.35f);
    b.roundRect(x-27,y,54,66,6,0xf3f9ff);
    b.roundRect(x-18,y+10,16,4,2,0x5d85bd);
    for(int i=0;i<4;i++)b.roundRect(x-18,y+23+i*8,i==3?23:36,3,1.5f,0xb0c4e0);
}
static void music(Canvas b,float x,float y) {
    b.roundRect(x-32,y+4,66,66,16,0x0d1b34,.38f);
    b.roundRect(x-33,y,66,66,16,0xe86c86);b.roundRect(x-33,y,66,30,16,0xffb39d,.15f);
    b.line(x-9,y+21,x+14,y+15,6,white);
    b.line(x-9,y+20,x-9,y+43,3.7f,white);b.line(x+14,y+14,x+14,y+38,3.7f,white);
    b.dot(x-14,y+45,7,white);b.dot(x+9,y+40,7,white);
}
static void pointer(Canvas b,float x,float y,bool down) {
    if(down) {
        b.dot(x,y,19,white,.28f);b.dot(x,y,14,0x307bd4,.4f);
    }
    float a[][2]={{0,0},{1,25},{7,19},{12,30},{17,27},{12,17},{21,17}};
    for(int j=-2;j<33;j++)for(int i=-2;i<25;i++) {
        bool fill=false;float dst2=1e5f;
        for (int k=0;k<7;k++) {
            auto& v=a[k];auto& u=a[(k+1)%7];
            float dx=u[0]-v[0],dy=u[1]-v[1];
            if((v[1]>j)!=(u[1]>j) && i<dx*(j-v[1])/dy+v[0])fill=!fill;
            float q=unit(((i-v[0])*dx+(j-v[1])*dy)/(dx*dx+dy*dy));
            float ax=i-v[0]-q*dx,ay=j-v[1]-q*dy;
            dst2=std::min(dst2,ax*ax+ay*ay);
        }
        if(fill || dst2<2.6f)b.put(int(x)+i,int(y)+j,fill?white:0x10223c);
    }
}
static float ease(float t,float from,float to) {
    float f=unit((t-from)/(to-from));
    return f*f*(3-2*f);
}
static void merge(Canvas b,Canvas upper) {
    for(int y=0;y<b.h;y++)for(int i=0;i<b.w;i++) {
        auto p=upper.at(i,y);
        if(p)b.at(i,y)=over(b.at(i,y),p);
    }
}
static void heading(win::Controls& g,float t,int amount) {
    auto b=g.surface.canvas;
    auto label=[&](const std::string& text,float x,float y,float h,Pixel c,bool bold=false) {
        g.text({text,x,y,h,c,bold,false,false});
    };
    float x=815,y=34;
    b.roundRect(x,y,418,103,24,0x102e51,.92f);
    b.crystal(x+32,y+31,12,2.2f,0xe6faff);
    if(t<4.65f) {
        label("雪栖   /   降雪量",x+58,y+31,21,white,true);
        label(amountLabel(amount),x+227,y+31,20,0xffcf8c,true);
        float x0=x+29, x1=x+389, stop=x0+(x1-x0)*(amount-1)/99;
        b.line(x0,y+72,x1,y+72,7,0x517496);
        b.line(x0,y+72,stop,y+72,7,amount>=60?0xffc66e:0x7dcffa);
        b.dot(stop,y+72,11,white);b.dot(stop,y+72,6,0x3687e0);
    } else {
        const char *title,*sub;
        if(t<7.6f) {
            title="积雪盖满图标";sub="开启冻结后，按住晃一晃就能解冻";
        } else if(t<11.3f) {
            title="窗口前也能飘雪";sub="点按照常，厚雪留在桌面";
        } else if(t<16.4f) {
            title="扫帚扫雪";sub="按住左键清扫，按 Esc 或右键收起";
        } else if(t<21.f) {
            title="冬日桌宠";sub="点击打招呼，拖动后松手抛起来";
        } else {
            title="雪栖   /   Snowrest";sub="四个冬日小伙伴，陪你看雪";
        }
        label(title,x+58,y+31,22,white,true);
        label(sub,x+28,y+72,17,0xd0e8ff);
    }
    GdiFlush();
}
static void mockApp(win::Controls& g,float t) {
    auto b=g.surface.canvas;
    float x=373,y=191,w=456,h=274;
    b.roundRect(x+2,y+10,w,h,18,0x0c2848,.22f);
    b.roundRect(x,y,w,h,18,0xf2f7fe);
    b.roundRect(x+18,y+60,w-36,h-78,12,white);
    g.text({"周末计划",x+28,y+29,20,0x254469,true,false,false});
    for(int i=0;i<3;i++) {
        bool on=i==0 || (t>9.08f && i==1);
        float xx=x+40,yy=y+104+i*56;
        b.roundRect(xx,yy-11,22,22,6,on?0x2970d5:0xabc1da);
        if(!on)b.roundRect(xx+2,yy-9,18,18,4,white);
        else {
            b.line(xx+5,yy,xx+10,yy+5,2.4f,white);
            b.line(xx+10,yy+5,xx+17,yy-5,2.4f,white);
        }
        const char* tasks[]={"给窗台的花浇水","和朋友去看初雪","回家煮一壶热可可"};
        g.text({tasks[i],xx+42,yy,20,on?0x7088a2u:0x183656u,false,false,false});
        if(i<2)b.line(xx+42,yy+29,x+w-40,yy+29,1,0xe5eef8);
    }
    g.text({"×",x+w-43,y+28,22,0x446586,false,false,false});
    GdiFlush();
}

int main() {
    _setmode(_fileno(stdout),_O_BINARY);
    CoInitialize(nullptr);
    win::Controls panel;
    if(!win::loadArt(panel.ui))return 1;
    for(int i=0;i<poseCount;i++)if(!win::loadPose(panel.ui.atlas,Pose(i)))return 1;
    constexpr int w=1280,h=720,fps=30,seconds=24;
    panel.ui.k=1;panel.surface.create(w,h);
    auto b=panel.surface.canvas;
    // Crop the bundled winter painting without capturing the user's screen.
    int sw=panelW*2,sh=artH*2;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) {
        float u=sw-w*float(sh)/h-55+x*float(sh)/h,v=y*float(sh)/h;
        int i=int(u),j=std::min(int(v),sh-2);
        auto p=panel.ui.art.data()+j*sw+i;
        b.at(x,y)=0xff000000|rgb(rgb(p[0],p[1],u-i),rgb(p[sw],p[sw+1],u-i),v-j);
    }
    std::vector<Site> sites={{1,94,81,66},{2,98,290,66},{3,301,207,66},{4,118,482,66}};
    folder(b,94,81,0xf6bf52,0xec983e);
    document(b,98,290);
    folder(b,301,207,0x58b3ef,0x398cca);
    music(b,118,482);
    for(int i=0;i<4;i++) {
        float x=sites[i].x,y=sites[i].top+86;
        auto text=std::vector<const char*>{"照片","笔记","旅行","音乐"}[i];
        panel.text({text,x+1,y+1,17,0x142941,true,true,true});
        panel.text({text,x,y,17,white,true,true,true});
    }
    GdiFlush();
    std::vector<Pixel> base(b.pixels,b.pixels+w*h),plane(size_t(w)*h);
    Canvas overlay{plane.data(),w,h,w};
    Scene scene(7023);
    scene.resize(w,h,1.f);scene.sync(sites);
    std::array<Actor,4> pets;std::array<PetArt,4> frames;
    for(int i=0;i<4;i++) {
        pets[i].spawn(i,526+i*184,680,132);
        pets[i].rest=i+1.4f;
    }
    Settings cfg=windowsDefaults();cfg.bury=true;cfg.eco=false;
    bool cleared=false,brushed=false,thrown=false;
    float oldX=0,oldY=0;
    for(int n=0;n<fps*seconds;n++) {
        float t=float(n)/fps;
        std::memcpy(b.pixels,base.data(),w*h*4);
        overlay.clear();
        cfg.amount=int(1+59*ease(t,.45f,2.45f)+40*ease(t,2.7f,4.25f)-65*ease(t,4.8f,6.5f));
        cfg.freeze=t>4.45f && t<7.5f;
        cfg.front=t>=7.6f && t<11.3f;
        cfg.broom=t>=11.3f && t<16.4f;
        cfg.blanket=t>=7 && t<16.4f;
        if(t<4.65f) {
            for(auto& c:scene.caps)c.mass=unit(ease(t,.18f,4.2f)*1.08f*c.rate);
            std::fill(scene.bank.begin(),scene.bank.end(),scene.maxDepth*ease(t,0,4.65f));
        }
        if(cfg.blanket)scene.cover=ease(t,7,11.7f);
        if(n==492) {
            scene.clear();cfg.bury=false;
            for(int j=0;j<4;++j) {
                pets[j].spawn(j,516+j*181,693,132);
                pets[j].rest=11;
            }
        }
        if(t>=16.4f)std::fill(scene.bank.begin(),scene.bank.end(),scene.maxDepth*ease(t,16.4f,20));
        scene.tick(1.f/fps,cfg);
        float x=0,y=h+40;bool pressed=false;
        if(t>=4.65f && t<7.6f) {
            float s=ease(t,4.65f,5.66f);
            x=389-88*s;y=765-535*s;
            if(t>=5.66f && t<6.8f) {
                float delta=t-5.66f;
                x+=std::sin(delta*10.8f)*40;y+=std::sin(delta*19.6f)*4;
                if(!cleared && !scene.gesture.id)scene.press(x,y,t,cfg);
                if(scene.gesture.held && scene.motion(x,y,t,cfg,false))cleared=true;
                pressed=!cleared;
            } else if(t>=6.8f) {
                scene.gesture.stop();x+=470*ease(t,6.8f,7.6f);y+=190*ease(t,6.8f,7.6f);
            }
        }
        if(cfg.front) {
            float f=ease(t,7.75f,9.06f),g=ease(t,9.65f,11.22f);
            x=771-348*f+372*g;y=420-69*f-131*g;
            pressed=(t>9.05f && t<9.29f) || t>11.19f;
        }
        if(cfg.broom) {
            float s=ease(t,11.3f,12.25f);
            x=795-702*s;y=220-121*s;
            if(t>=12.25f) {
                float u=ease(t,12.25f,13.61f);
                x=93+528*u;
                y=99+222.2f*u+42*std::sin(3.14159f*u);
                if(t>13.61f) {
                    float a=-1.5707963f+6.2831853f*unit((t-13.61f)/2.37f);
                    float q=std::sin(a);
                    x=827+206*q*q*q;
                    y=366-11.2f*(13*std::cos(a)-5*std::cos(2*a)-2*std::cos(3*a)-std::cos(4*a));
                }
                if(!brushed) {oldX=x;oldY=y;brushed=true;}
                scene.sweep(oldX,oldY,x,y,cfg);oldX=x;oldY=y;
            }
        }
        deposits(overlay,scene,cfg);merge(b,overlay);
        if(cfg.front)mockApp(panel,t);
        particles(b,scene);
        if(t>16.4f && t<21.f) {
            auto& p=pets[0];
            x=352+164*ease(t,16.42f,17.36f);y=769-146*ease(t,16.42f,17.36f);
            if(n==523){p.down(x,y,t);p.release(t,1);}
            pressed=n>=522 && n<527;
            if(n==553)p.down(x,y,t);
            if(n>=553 && n<580) {
                float f=unit((t-18.44f)/.90f);
                x=516-229*f;y=623-280*f*f;
                p.drag(x,y,t,1);pressed=true;
            }
            if(n==580){p.release(t,1);thrown=p.air;}
            if(n>=580){x=288-160*ease(t,19.35f,20.95f);y=343+455*ease(t,19.35f,20.95f);}
        }
        for(int j=0;j<4;j++) {
            auto& a=pets[j];
            if(t<16.4f && j && a.x-pets[j-1].x<142) {
                a.direction=1;pets[j-1].direction=-1;
                a.x=std::max(a.x,pets[j-1].x+141);
            }
            if(n==635+j*9)a.cheer(1);
            float floor=h-std::max(3.f,.64f*scene.depth(a.x));
            float impact=a.tick(1.f/fps,w,floor,1);
            if(impact>60)scene.spray(a.x,a.foot,0,18);
            frames[j].draw(b,panel.ui.atlas,a,a.x,a.foot);
        }
        if(cfg.broom)broomArt(b,x,y,1.6f);
        else if(y<h)pointer(b,x,y,pressed);
        heading(panel,t,cfg.amount);
        if(std::fwrite(b.pixels,4,w*h,stdout)!=w*h)return 2;
    }
    CoUninitialize();
    std::fprintf(stderr,"Simulated shake %d, broom %d, toss %d\n",cleared,brushed,thrown);
    return cleared&&brushed&&thrown?0:3;
}
