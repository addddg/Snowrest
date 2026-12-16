#pragma once
#include "companions.hpp"
#include <string>
#include <cstdio>

namespace snow {
enum Action : int {
    None, WeatherTab, PetsTab, Slider, Front, Ground, Blanket, Icons, Bury, Freeze, Eco,
    Robot, Whale, Hedgehog, Fox, SmallPet, MediumPet, LargePet, PinPet, Recall, AllPets,
    Broom, Clear, Pause, Hide, Quit, Folder, Title, Menu, Language,
    Light, Medium, Heavy, Blizzard, Maximum, FillSnow
};
enum class IconState { Unknown, Reading, Available, Hidden, NoPermission, Unavailable };
struct Label {
    std::string text;
    float x,y,size;
    Pixel color;
    bool bold,center;
    bool hero;
};
struct Box {
    float x,y,w,h;
    bool inside(float px,float py) const {
        return px>=x && py>=y && px<x+w && py<y+h;
    }
};
inline constexpr int panelW=516, panelH=740, artH=194;
inline bool english=false;
inline const char* tr(const char* cn,const char* en) {return english?en:cn;}
inline const char* intensity(int n) {
    static constexpr const char* cn[]={"小雪","中雪","大雪","大暴雪"};
    static constexpr const char* en[]={"Light","Moderate","Heavy","Blizzard"};
    return english?en[n]:cn[n];
}
inline constexpr const char* warningStorm=
    "60% 相当于原版大暴雪，100% 的雪量是它的 1.7 倍。高雪量会增加 CPU、显卡占用和耗电量，多屏或高分辨率下更明显。";
inline constexpr const char* warningFreeze=
    "积雪够厚时，带蓝色雪花的图标会暂时挡住鼠标点击。按住图标左右摇晃两次，或用扫帚扫掉积雪，即可恢复。"
    "\n\n随时可从菜单清空积雪、暂停或退出。此选项只在本次运行生效。";
inline const char* stormMessage() {
    return tr(warningStorm,"60% matches the original blizzard. At 100% there are 1.7 times as many flakes. It can increase CPU and GPU use and drain your battery faster, especially on multiple or high-resolution displays.");
}
inline const char* iceMessage() {
    return tr(warningFreeze,"A blue snowflake marks an icon covered with ice. Shake it left and right twice or use the broom to restore clicks."
        "\n\nYou can also clear the snow, pause or quit from the menu. This setting lasts only for this session.");
}
inline constexpr float sliderLeft=45, sliderRight=471;
inline float thumbX(int percent){return sliderLeft+(sliderRight-sliderLeft)*(percent-1)/99.f;}
inline int percentAt(float x) {return 1+int(unit((x-sliderLeft)/(sliderRight-sliderLeft))*99+.5f);}
inline std::string amountLabel(int amount) {
    return std::to_string(amount)+"%  ·  "+
        (amount==100?tr("极地暴雪","Polar storm"):intensity(band(amount)));
}
inline Box bounds(Action a) {
    if(a>=Front && a<=Eco) return {24,354.f+45.5f*(a-Front),468,45.5f};
    if(a>=Robot && a<=Fox) return {24.f+239*((a-Robot)%2),289.f+127*((a-Robot)/2),229,117};
    if(a>=SmallPet && a<=LargePet)return {231.f+83*(a-SmallPet),554,78,32};
    switch(a) {
        case WeatherTab:return {25,201,230,38};
        case PetsTab:return {261,201,230,38};
        case Slider:return {30,280,456,56};
        case PinPet:return {24,596,468,53};
        case Recall:return {294,250,96,32};
        case AllPets:return {395,250,97,32};
        case Broom:return {103,687,123,39};
        case Clear:return {236,687,120,39};
        case Pause:return {366,687,126,39};
        case Quit:return {19,687,77,39};
        case Hide:return {463,15,36,36};
        case Folder:return {23,100,72,73};
        case Title:return {0,0,panelW,artH};
        default:return {};
    }
}
inline bool onTab(Action a,bool pets) {
    if(a>=Slider && a<=Eco) return !pets;
    if(a>=Robot && a<=AllPets)return pets;
    return true;
}
inline Action hit(float x,float y,bool pets=false) {
    for(int i=WeatherTab;i<=Title;i++)
        if(onTab(Action(i),pets) && bounds(Action(i)).inside(x,y))return Action(i);
    return None;
}
inline bool allowed(Action a,const Settings& s,IconState state) {
    if(a==Freeze && !s.freeze && (!s.icons || state!=IconState::Available))return false;
    if((a==Folder || a==Broom) && s.paused)return false;
    if(a==Recall && !s.pets)return false;
    if(a==FillSnow && !s.icons && !s.ground)return false;
    return a!=None;
}
struct Panel {
    bool petsTab=false;
    int pending=0;
    Atlas atlas;
    std::array<Sprite,petCount> faces;
    Action button(float x,float y) const {return hit(x,y,petsTab);}
    Scene demo{318821};
    std::vector<Label> labels;
    std::vector<Pixel> art, base;
    float k=1;
    int w=0,h=0,banner=0;
    Action hover=None, focus=None;
    IconState state=IconState::Unknown;
    int count=0;
    bool dirty=true;
    double noticeUntil=0;
    std::string notice;
    void setStatus(IconState status,int n) {
        if(state!=status || n!=count) { state=status;count=n;dirty=true; }
    }
    void tell(const char *s,double now) { notice=s;noticeUntil=now+2.6;dirty=true; }
    void resize(float ratio) {
        k=ratio;
        w=int(panelW*k+.5f); h=int(panelH*k+.5f);banner=int(artH*k+.5f);
        base.resize(size_t(w)*h);
        demo.resize(w,banner,k,true);
        demo.sync({{1,57*k,116*k,49*k}});
        demo.caps[0].mass=.94f;
        dirty=true;
    }
    void dropCache() {
        std::vector<Pixel>().swap(base);
        std::vector<Pixel>().swap(art);
        dirty=true;
    }
    Settings preview(const Settings& s) const {
        auto copy=s;copy.icons=true;copy.freeze=false;copy.blanket=false;copy.front=false;
        if(pending)copy.amount=pending;
        return copy;
    }
    bool startDemo(float x,float y,double now,const Settings& s) {
        if(s.paused) return false;
        demo.gesture.begin(1,true,x*k,y*k,now,k);
        demo.caps[0].pulse=.45f; dirty=true;
        return true;
    }
    bool moveDemo(float x,float y,double now,const Settings& s) {
        if(!demo.gesture.held)return false;
        if(demo.motion(x*k,y*k,now,preview(s),false)) {
            tell(tr("抖落啦！","Snow cleared!"),now); return true;
        }
        return false;
    }
    void stopDemo(){ demo.gesture.stop();dirty=true; }
    void tick(float seconds,double now,const Settings& s) {
        if(!notice.empty() && now>=noticeUntil) {notice.clear(); dirty=true;}
        auto v=preview(s);
        if(!v.ground) std::fill(demo.bank.begin(),demo.bank.end(),0.f);
        demo.tick(seconds,v);
    }
    void label(const std::string& t,float x,float y,float size,Pixel col,bool bold=false,bool ctr=false) {
        labels.push_back({t,x,y,size,col,bold,ctr,y<artH});
    }
    // Draw once on a change. Only the banner is animated between changes.
    void layout(const Settings& s) {
        const Pixel ink=0x162b44,muted=0x61728a,accent=0x286bcd,soft=0x93a2b6;
        labels.clear();dirty=false;
        Canvas b{base.data(),w,h,w}; b.fill(0,0,w,h,0xf3f6fb);
        if(!art.empty()) {
            for(int y=0;y<banner;++y) for(int x=0;x<w;x++) {
                // Sampling the included double-resolution artwork.
                const int sw=panelW*2;
                float u=(x+.5f)*sw/w-.5f, v=(y+.5f)*(artH*2)/banner-.5f;
                int i=std::clamp(int(u),0,sw-2), j=std::clamp(int(v),0,artH*2-2);
                const auto p=art.data()+j*sw+i;
                b.at(x,y)=0xff000000|rgb(rgb(p[0],p[1],u-i),rgb(p[sw],p[sw+1],u-i),v-j);
            }
        } else b.fill(0,0,w,banner,0x1b3f65);
        for(int y=int(84*k);y<banner;++y) for(int x=0;x<std::min(w,int(318*k));++x) {
            float u=(x/k-162)/152.f, v=(y/k-149)/55.f;
            float shade=unit(1.f-u*u-v*v);
            b.put(x,y,0x0b2340,.56f*shade*shade);
        }
        auto box=[&](float x,float y,float wi,float he,float r,Pixel c,float a=1){
            b.roundRect(k*x,k*y,k*wi,k*he,k*r,c,a);
        };
        auto dot=[&](float x,float y,float r,Pixel c){
            b.dot(k*x,k*y,k*r,c);
        };
        auto ln=[&](float x,float y,float ex,float ey,float t,Pixel c){
            b.line(k*x,k*y,k*ex,k*ey,t*k,c);
        };
        auto crystal=[&](float x,float y,float r,float t,Pixel c) {
            b.crystal(x*k,y*k,r*k,t*k,c);
        };
        auto outline=[&](Box r,float radius,Pixel border,Pixel fill,float stroke=1) {
            box(r.x,r.y,r.w,r.h,radius,border);
            box(r.x+stroke,r.y+stroke,r.w-2*stroke,r.h-2*stroke,radius-stroke,fill);
        };
        crystal(40,39,13.8f,2.2f,white);
        label(tr("雪栖","Snowrest"),63,38,24,white,true);
        label(tr("S N O W R E S T","D E S K T O P   S N O W"),28,70,11,0xc2dcf5,true);
        const bool hi=hover==Hide||focus==Hide;
        box(467,19,28,28,14,white,hi?.29f:.12f);
        ln(477,29,485,37,1.6,white);ln(485,29,477,37,1.6,white);
        if (hi) label(tr("收起到托盘","Hide to tray"),411,33,12,white,false,true);
        if(s.paused) {
            label(tr("降雪已暂停","Snow paused"),103,134,15,white,true);
            label(tr("恢复后可继续体验","Resume to try it"),103,156,12,0xd8e7f8);
        } else if(s.broom) {
            label(tr("按住左键拖动扫雪","Drag to sweep snow"),103,133,15,white,true);
            label(tr("右键或按 Esc 收起扫帚","Right click or Esc to stop"),103,156,12,0xe1f1ff);
        } else {
            label(!notice.empty()?notice:demo.gesture.held?tr("左右晃一晃","Left and right!"):tr("按住文件夹摇一摇","Shake this folder"),103,134,15,white,true);
            label(tr("在这里试试抖落积雪","Drag it left and right"),103,156,12,0xd8e7f8);
        }
        auto hot=[&](Action a){return hover==a || focus==a;};
        auto toggle=[&](float cx,float y,bool enabled,bool checked,bool ring) {
            Pixel track=!enabled?0xe0e6ed:checked?accent:0xc2cddd;
            if(ring)box(cx-23,y-13.5f,46,27,14,0xb7d5fe);
            box(cx-20,y-10.5f,40,21,10.5f,track);
            dot(cx+(checked?9.5f:-9.5f),y+.6f,8.6f,checked?0x1d56aa:0xa0aec2);
            dot(cx+(checked?9.5f:-9.5f),y,8.1f,white);
        };
        auto smallButton=[&](Action a,const char* t,bool on=false) {
            Box r=bounds(a);bool enabled=allowed(a,s,state);
            outline(r,9,on?accent:hot(a)?0x9ebfe9:0xdbe5f1,on?0xe5efff:hot(a)?0xf7faff:white);
            label(t,r.x+r.w*.5f,r.y+r.h*.5f,12.8f,enabled?(on?accent:0x365375):soft,true,true);
        };
        b.fill(0,banner,w,int(239*k+.5f),white);
        for(int i=0;i<2;++i) {
            Action a=i?PetsTab:WeatherTab;
            Box r=bounds(a);bool active=petsTab==bool(i);
            float cx=r.x+r.w*.5f,cy=216;
            Pixel c=active?accent:muted;
            if(hot(a))box(r.x,199,r.w,34,10,0xf1f6ff);
            float tx=cx-(english?(i?57:46):40);
            if(!i) crystal(tx,cy,8.4f,1.6f,c);
            else {
                dot(tx,cy+3.5f,5.4f,c);
                dot(tx-6.5f,cy-.4f,2.5f,c);dot(tx+6.5f,cy-.4f,2.5f,c);
                dot(tx-2.8f,cy-5.4f,2.4f,c);dot(tx+2.8f,cy-5.4f,2.4f,c);
            }
            label(i?tr("冬日桌宠","Winter pets"):tr("雪景设置","Snowfall"),cx+10,cy,15,c,true,true);
            if(active)box(cx-41,235,82,3.5f,2,accent);
        }
        if(!petsTab) {
            int amount=pending?pending:s.amount;
            if(!amount)amount=milestones[std::clamp(s.level,0,3)];
            bool high=amount>=stormAt;
            float sx=thumbX(amount),warn=thumbX(stormAt);
            Pixel value=high?0xb76118:accent;
            outline({24,251,468,93},14,focus==Slider?0x8cb6eb:0xdde7f2,white);
            label(tr("降雪量","Snowfall"),43,273,15,ink,true);
            if(high)label(tr("高负载","High load"),english?119:102,273,12,0xab611f,true);
            label(amountLabel(amount),english?398:416,273,15,value,true,true);
            float sy=300;
            ln(sliderLeft,sy,sliderRight,sy,6,0xe0eaf7);
            ln(warn,sy,sliderRight,sy,6,0xffe5c4);
            ln(sliderLeft,sy,std::min(sx,warn),sy,6,accent);
            if(high)ln(warn,sy,sx,sy,6,0xe79940);
            dot(warn,sy,4.3f,0xe59137);dot(warn,sy,1.8f,white);
            if(hot(Slider) || pending)dot(sx,sy,14,high?0xffe8cc:0xddecff);
            dot(sx,sy+1,10.4f,0xc0d2e8);dot(sx,sy,10,value);dot(sx,sy,6.4f,white);
            label(tr("1%  小雪","1%  Light"),42,323,11.8f,muted);
            label(tr("60%  大暴雪","60%  Blizzard"),warn,323,11.8f,0xa86a29,false,true);
            label(tr("100%  ×1.7","100%  ×1.7"),441,323,11.8f,muted,false,true);

            std::string details;
            if(!s.icons) details=tr("让雪花落在每个桌面图标上","Let flakes settle on each desktop icon");
            else if(state==IconState::Hidden) details=tr("系统已隐藏桌面图标","Desktop icons are hidden");
            else if(state==IconState::Unavailable)details=tr("暂时无法定位图标，已保留普通降雪","Icon locations unavailable. Snowfall continues.");
            else if(state==IconState::Reading || state==IconState::Unknown)details=tr("正在定位桌面图标…","Locating desktop icons…");
            else if(!count)details=tr("桌面上没有可见图标","No visible desktop icons");
            else details=std::to_string(count)+tr(" 个图标  ·  在图标上晃动鼠标可抖落积雪",
                count==1?" icon  ·  Wiggle the pointer to clear snow":" icons  ·  Wiggle the pointer to clear snow");
            std::string energy=tr("减少雪花数量，每秒最多 ","Fewer snowflakes, up to ");
            auto tmp=s;tmp.amount=amount;
            energy+=std::to_string(profile(tmp).ecoFps)+tr(" 帧"," fps");
            const char* titles[]={
                tr("窗口前飘雪","Snow over windows"),tr("桌面积雪","Snowdrifts"),
                tr("积雪铺满屏幕","Fill the desktop with snow"),tr("图标积雪","Snow on icons"),
                tr("积雪盖满图标","Cover the entire icon"),tr("积满后冻结图标","Freeze snow-covered icons"),
                tr("节能模式","Energy saver")};
            const std::string desc[]={
                tr("只让飘雪出现在应用上方，鼠标照常点击","Flakes float over apps. Clicks pass through."),
                tr("雪花在桌面底部堆起小雪坡","Build low snowbanks at the bottom"),
                tr("积雪从底部慢慢升起，只覆盖桌面","Snow rises to the top, behind open windows"),
                details,
                tr("雪层向下覆盖图案，保留图标名称","Snow spreads down the icon, leaving its name"),
                s.freeze?tr("按住图标摇一摇，或用扫帚解冻","Hold and shake or sweep to thaw"):
                         tr("冻结时需先除雪，默认可直接点击","Block clicks on icy icons until you clear them"),
                energy};
            bool flags[]={s.front,s.ground,s.blanket,s.icons,s.bury,s.freeze,s.eco};
            outline({24,354,468,318.5f},14,0xdde7f2,white);
            for(int j=0;j<7;j++) {
                Action a=Action(Front+j);auto r=bounds(a);
                bool enabled=allowed(a,s,state);
                float y=r.y+r.h*.5f;
                if(hot(a)&&enabled)box(27,r.y+2,462,r.h-4,9,0xf2f7ff);
                if(j)ln(77,r.y,468,r.y,1,0xe9eef5);
                Pixel c=enabled?0x5076a4:soft;
                if(j==0) {
                    box(44,y-8,22,16,3,c);box(45.7f,y-6.3f,18.6f,12.6f,1.8f,white);
                    ln(46,y-3.5f,64,y-3.5f,1.4f,c);
                    dot(61,y+2,7,white);crystal(61,y+2,6,1.25f,c);
                } else if(j==1) {
                    ln(44,y+6,53,y-6,1.8,c);ln(53,y-6,61,y+6,1.8,c);
                    ln(44,y+6,66,y+6,1.8,c);ln(58,y+1,61,y-3,1.8,c);
                    ln(61,y-3,66,y+6,1.8,c);dot(62,y-8,1.8,c);
                } else if(j==2) {
                    ln(45,y+7,65,y+7,1.75f,c);ln(47,y+3,63,y+3,1.75f,c);
                    ln(55,y,55,y-9,1.7f,c);
                    ln(50,y-4,55,y-9,1.7f,c);ln(60,y-4,55,y-9,1.7f,c);
                } else if(j==3) {
                    box(45,y-6,20,14,3,c);box(45,y-8,9,6,2.5,c);
                    box(46.6f,y-4.3f,16.8f,10.6f,1.5f,white);
                    ln(48,y-.9f,62,y-.9f,1.6,c);
                } else if(j==4) {
                    box(45,y-9,20,18,5,c);box(46.6f,y-7.4f,16.8f,14.8f,3.5f,0xe2f3ff);
                    crystal(55,y,5.2f,1.15f,c);
                } else if(j==5) {
                    crystal(55,y,6,1.32f,c);
                    for(float side:{-1.f,1.f}) {
                        float x=55+side*11;
                        ln(x,y,x-3*side,y-4,1.57f,c);ln(x,y,x-3*side,y+4,1.57f,c);
                    }
                } else {
                    for(int v=0;v<22;v++) {
                        float t=v/22.f,u=(v+1)/22.f;
                        for(int side:{-1,1}) {
                            const auto f=[&](float a){return side*5.4f*std::sin(3.14159f*a);};
                            ln(48+15*t+f(t),y+6-15*t+f(t),48+15*u+f(u),y+6-15*u+f(u),1.6f,c);
                        }
                    }
                    ln(46,y+9,56,y-1,1.6,c);
                }
                label(titles[j],77,y-9.5f,13.9f,enabled?ink:soft,true);
                label(desc[j],77,y+9.3f,11.7f,enabled?muted:soft);
                toggle(450,y,enabled,flags[j],focus==a);
            }
        } else {
            label(tr("选择小伙伴，可多选","Choose one or more"),27,266,14,ink,true);
            smallButton(Recall,tr("召回主屏","Recall"));
            smallButton(AllPets,s.pets==15?tr("全部收起","Hide all"):tr("全部出动","Show all"));
            const char* nick[]={tr("薄荷小机灵","Mint robot"),tr("围巾蓝鲸","Bundled whale"),
                                tr("暖橘刺猬","Cozy hedgehog"),tr("星光雪狐","Starlight fox")};
            for(int i=0;i<petCount;i++) {
                Action a=Action(Robot+i);
                auto r=bounds(a);bool on=(s.pets&(1u<<i))!=0;
                Pixel color=petColors[i];
                outline(r,15,on?color:hot(a)?0x91b8df:0xdce7f2,hot(a)||on?petTints[i]:white,on||focus==a?1.8f:1);
                if(!on&&!hot(a))dot(r.x+56,r.y+59,42,petTints[i]);
                auto& face=faces[i];
                if(face.h!=int(88*k+.5f))face.scaled(atlas.get(i,Pose::Idle),int(88*k+.5f));
                face.blit(b,(r.x+56)*k,(r.y+103)*k);
                label(petNames[i],r.x+111,r.y+32,17,ink,true);
                label(nick[i],r.x+111,r.y+54,12.6f,muted);
                float cy=r.y+86;
                if(on) {
                    dot(r.x+119,cy,7.7f,color);
                    ln(r.x+115.6f,cy,r.x+118,cy+2.6f,1.5f,white);
                    ln(r.x+118,cy+2.6f,r.x+122.6f,cy-2.6f,1.5f,white);
                } else {
                    dot(r.x+119,cy,7.7f,0xafc2d9);dot(r.x+119,cy,6.3f,white);
                    ln(r.x+116,cy,r.x+122,cy,1.25f,muted);ln(r.x+119,cy-3,r.x+119,cy+3,1.25f,muted);
                }
                label(on?tr("已选择","Selected"):tr("加入桌面","Add pet"),r.x+133,cy,12.6f,on?color:muted,true);
            }
            outline({24,540,468,109},15,0xdde7f2,white);
            label(tr("桌宠大小","Pet size"),44,570,14,ink,true);
            smallButton(SmallPet,tr("迷你","Small"),s.petSize==0);
            smallButton(MediumPet,tr("标准","Medium"),s.petSize==1);
            smallButton(LargePet,tr("大号","Large"),s.petSize==2);
            ln(43,597,472,597,1,0xe7eef7);
            label(tr("桌宠置顶","Keep pets on top"),44,622,14,ink,true);
            toggle(450,623,true,s.petTop,hot(PinPet));
            label(tr("点一下打招呼，拖动再松手可以抛起，右键打开菜单",
                     "Click to greet, drag and release to toss, right-click for options"),258,666,12.2f,muted,false,true);
        }
        auto a=bounds(Clear),p=bounds(Pause),u=bounds(Broom);
        outline(a,11,hot(Clear)?0x6a9cd7:0xd7e1ee,white);
        outline(u,11,s.broom?0xc37c27:hot(Broom)?0xeaaf67:0xf0d7b0,s.broom?0xffe0a9:0xfff6e6);
        broomArt(b,124*k,715*k,.48f*k);
        label(s.broom?tr("收起扫帚","Put away"):tr("扫帚扫雪","Sweep"),177,706.5f,13.8f,s.paused?soft:0x915313,true,true);
        box(p.x,p.y,p.w,p.h,11,hot(Pause)?0x1d56a6:accent);
        Pixel exitColor=hot(Quit)?0x254f7e:muted;
        for(int i=0;i<18;i++) {
            float a=.62f+5.04f*i/18,b=a+5.04f/18;
            ln(35+6.4f*std::sin(a),707-6.4f*std::cos(a),
               35+6.4f*std::sin(b),707-6.4f*std::cos(b),1.6f,exitColor);
        }
        ln(35,699,35,706,1.65f,exitColor);
        label(tr("退出","Quit"),50,706.5f,13.6f,exitColor);
        label(tr("清空积雪","Clear snow"),296,706.5f,13.8f,0x315171,true,true);
        if(!s.paused) {
            box(390,701,3,11,1,white);box(396,701,3,11,1,white);
        } else for(int i=0;i<10;i++) ln(391+i,700+i*.65f,391+i,713-i*.65f,1,white);
        label(s.paused?tr("恢复降雪","Resume"):tr("暂停降雪","Pause"),410,706.5f,13.8f,white,true);
    }
    void renderBanner(Canvas& b,const Settings& s) const {
        for(int j=0;j<banner;j++)
            std::memcpy(b.pixels+j*b.stride,base.data()+j*w,w*sizeof(Pixel));
        // The yellow folder is a toy in the preview; it never references a file.
        float dx=demo.gesture.dx, dy=demo.gesture.dy;
        bool hot=(hover==Folder || demo.gesture.held);
        auto box=[&](float x,float y,float wi,float he,float radius,Pixel c,float a=1) {
            b.roundRect(dx+x*k,dy+y*k,wi*k,he*k,radius*k,c,a);
        };
        box(32,123,50,38,6,0x0d223a,.44f);
        box(33,117,22,13,4,0xffbc4f);
        box(33,121,48,35,4,0xf3a342);
        box(36,125,42,20,3,0xfff1cd);
        box(31,129,52,28,4,hot?0xffedaa:0xffd883);
        box(31,133,52,24,4,hot?0xffda83:0xffc562);
        b.crystal(dx+57*k,dy+143*k,7*k,1.3f*k,0xfffcf2);
        paint(b,demo,preview(s));
    }
};
} // namespace snow
