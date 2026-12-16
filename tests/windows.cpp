#define SNOW_TEST
#include "../src/win/main.cpp"
#include <psapi.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <set>

static void bitmap(const char* path,const Canvas& b) {
    BITMAPFILEHEADER hdr{}; BITMAPINFOHEADER info{};
    hdr.bfType=0x4d42;hdr.bfOffBits=sizeof(hdr)+sizeof(info);
    hdr.bfSize=hdr.bfOffBits+b.w*b.h*4;
    info.biSize=sizeof(info);info.biWidth=b.w;info.biHeight=-b.h;info.biPlanes=1;
    info.biBitCount=32;info.biCompression=BI_RGB;
    auto f=std::fopen(path,"wb");assert(f);
    std::fwrite(&hdr,sizeof(hdr),1,f);std::fwrite(&info,sizeof(info),1,f);
    for(int y=0;y<b.h;y++)std::fwrite(b.pixels+y*b.stride,4,b.w,f);
    std::fclose(f);
}
static void verifyLayout() {
    Layout a,b;
    readIcons(a);readIcons(b);
    if(a.status!=IconState::Available || b.status!=IconState::Available) {
        std::puts("SKIP   desktop icons are not exposed by the current shell");return;
    }
    std::set<Id> keys;
    for(const auto& site:a.sites)keys.insert(site.id);
    size_t retained=0;
    for(const auto& site:b.sites)retained+=keys.count(site.id);
    std::printf("OK   two read-only desktop queries, %zu and %zu icons, %zu matching keys\n",
                a.sites.size(),b.sites.size(),retained);
    assert(keys.size()==a.sites.size());
    if(a.sites.size()>10) assert(retained*10>=a.sites.size()*9);
}
static void preview() {
    Controls c;
    for(bool en:{false,true})for(float k:{1.f,1.25f,1.5f,2.f,.84f}) {
        english=en;
        c.freeCache();c.ui.resize(k);
        assert(loadArt(c.ui));
        Settings s=windowsDefaults();
        c.ui.setStatus(IconState::Available,36);
        c.ui.tick(.1,1,s);
        assert(c.draw(s));
        char path[MAX_PATH];std::snprintf(path,sizeof(path),".build/panel-%s%d.bmp",en?"en-":"",int(k*100));
        bitmap(path,c.surface.canvas);
        for(auto& label:c.ui.labels) {
            if(label.x!=77) continue;
            int height=int(std::round(label.size*k));
            HFONT font=c.fonts.at(label.bold?-height:height);
            auto prev=SelectObject(c.surface.dc,font);
            auto t=win::wide(label.text);SIZE size{};
            GetTextExtentPoint32W(c.surface.dc,t.c_str(),int(t.size()),&size);
            SelectObject(c.surface.dc,prev);
            assert(size.cx/k<345);
        }
        s.pets=15;c.ui.petsTab=true;c.ui.dirty=true;
        assert(c.draw(s));
        if(k==1)bitmap(en?".build/panel-pets-en.bmp":".build/panel-pets.bmp",c.surface.canvas);
        s.pets=1;c.ui.petsTab=false;
        s.freeze=s.bury=s.blanket=s.front=s.broom=true;s.amount=100;c.ui.dirty=true;
        c.ui.tick(.1,1.1,s);assert(c.draw(s));
        if(k==1)bitmap(en?".build/panel-storm-en.bmp":".build/panel-storm.bmp",c.surface.canvas);
        for(int pose=0;pose<poseCount;++pose) {
            assert(loadPose(c.ui.atlas,Pose(pose)));
            for(int id=0;id<petCount;id++) {
                auto& sp=c.ui.atlas.get(id,Pose(pose));
                assert(sp.h>185 && sp.w>120 && sp.h<320 && sp.w<320);
            }
        }
    }
    english=false;
    std::puts("OK   embedded artwork, both languages, five scales, label widths");
    c.freeCache();
    const auto gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    const auto user=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
    for(int i=0;i<45;++i) {
        Settings s=windowsDefaults();s.amount=(i*5)%100+1;
        c.ui.resize(1.f+(i%4)*.25f);
        assert(loadArt(c.ui));c.ui.tick(.06f,double(i),s);
        assert(c.draw(s));c.freeCache();
        assert(!c.surface.bmp && c.fonts.empty() && c.ui.base.empty() && c.ui.art.empty());
        assert(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)==gdi);
        assert(GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)==user);
    }
    std::printf("OK   45 panel load/unload cycles, back to baseline %lu GDI / %lu USER objects\n",gdi,user);
}
static void pump(double secondsToRun) {
    double end=seconds()+secondsToRun;
    while(seconds()<end) {
        MSG m{};
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) {
            if(m.message==WM_QUIT)return;
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        MsgWaitForMultipleObjects(0,nullptr,FALSE,12,QS_ALLINPUT);
    }
}
static long long ticks() {
    FILETIME start,stop,k,u;
    GetProcessTimes(GetCurrentProcess(),&start,&stop,&k,&u);
    return ((static_cast<long long>(k.dwHighDateTime)+u.dwHighDateTime)<<32) +k.dwLowDateTime+u.dwLowDateTime;
}
static void measure(const char* label,double duration) {
    SYSTEM_INFO info{};GetSystemInfo(&info);
    double start=seconds();auto t=ticks();pump(duration);
    double cpu=(ticks()-t)/1.e7/(seconds()-start)*100;
    PROCESS_MEMORY_COUNTERS_EX stats{};
    GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&stats),sizeof(stats));
    int awake=0,ready=0,count=0;
    for(auto& l:app.layers) {awake+=!l->sleeping;ready+=l->ready;count+=int(l->scene.caps.size());}
    std::printf("%s: awake %d/%d, ready %d, icons %d, active timer %d, CPU %.2f%% total (%.2f%% of 1 logical processor), WS %.2f MiB, private %.2f MiB\n",
        label,awake,int(app.layers.size()),ready,count,app.timerFps,cpu/info.dwNumberOfProcessors,cpu,
        stats.WorkingSetSize/1048576.,stats.PrivateUsage/1048576.);
    std::fflush(stdout);
}
static void endurance() {
    app.start(GetModuleHandleW(nullptr));
    assert(app.window && app.tray);
    app.hide();pump(1.5);
    DWORD gdiInitial=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    DWORD userInitial=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
    for(int i=0;i<6;i++) {
        measure("default background",15.);
        auto gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
        auto user=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
        printf("t=%d panel=%d GDI handles %lu USER handles %lu\n",15*(i+1),int(app.visible()),gdi,user);
        assert(gdi<=gdiInitial+12 && user<=userInitial+12);
        assert(!app.s.freeze && !app.s.paused && app.s.eco);
    }
    app.action(Pause);measure("paused",3.);
    assert(!app.timerFps);
    app.action(Quit);
    puts("OK   90-second run, bounded GDI and USER object counts, idle suspend");
}
static void click(Action a) {
    Box r=bounds(a);LPARAM p=MAKELPARAM(int((r.x+r.w*.5f)*app.controls.ui.k),int((r.y+r.h*.5f)*app.controls.ui.k));
    SendMessageW(app.window,WM_LBUTTONDOWN,MK_LBUTTON,p);
    SendMessageW(app.window,WM_LBUTTONUP,0,p);
}
static int respond=0;
static void CALLBACK answer(HWND h,UINT,UINT_PTR id,DWORD) {
    HWND prompt=GetLastActivePopup(h);
    wchar_t cls[32]{};GetClassNameW(prompt,cls,32);
    DWORD pid=0;GetWindowThreadProcessId(prompt,&pid);
    if(prompt!=h && pid==GetCurrentProcessId() && !lstrcmpW(cls,L"#32770") &&
       GetDlgItem(prompt,IDYES) && GetDlgItem(prompt,IDNO)) {
        KillTimer(h,id);PostMessageW(prompt,WM_COMMAND,respond,0);
    }
}
static void confirmWith(Action a,int decision) {
    respond=decision;
    SetTimer(app.window,262,100,answer);click(a);KillTimer(app.window,262);
}
static void exerciseGrip(){
    // Insert a single simulated cap. Do not move the pointer, open any file
    // or send any input to Explorer. Ask USER32 who owns the two test points.
    for(auto& l:app.layers) {
        if(!l->ready || l->sleeping)continue;
        const auto& area=l->screen.work;
        POINT point{};
        bool found=false;
        for(int x=38;x<area.width-80 && !found;x+=160)for(int y=60;y<area.height-50;y+=130) {
            POINT p{area.left+x,area.top+y};
            if(app.desk.at(p) && app.desk.at({p.x+49,p.y})) {
                point=p;found=true;break;
            }
        }
        if(!found)continue;
        float x=float(point.x-area.left),y=float(point.y-area.top);
        l->scene.sync({{789564,x,y-20,48}});
        l->scene.caps.front().mass=1;
        app.s.freeze=true;
        l->updateGrip(app.s);app.position();
        assert(l->input && l->grip && IsWindowVisible(l->grip));
        assert(WindowFromPoint(point)==l->grip);
        assert(WindowFromPoint({point.x+49,point.y})!=l->grip);
        assert(WindowFromPoint({point.x+49,point.y})!=l->window);
        auto msg=[&](UINT m,int dx){
            SendMessageW(l->grip,m,MK_LBUTTON,MAKELPARAM(int(x)+dx,int(y)));
        };
        msg(WM_LBUTTONDOWN,0);assert(l->scene.gesture.held);
        msg(WM_MOUSEMOVE,30);msg(WM_MOUSEMOVE,-25);msg(WM_MOUSEMOVE,30);
        assert(l->scene.caps.front().mass==0);
        l->updateGrip(app.s);
        assert(!l->input && !l->grip && app.desk.at(point));
        app.s.freeze=false;app.refreshSites();
        puts("OK   sparse input region, press and shake, click-through restored");return;
    }
    puts("SKIP no exposed desktop pixels for the pointer routing test");
}
static void slide(int target,int decision=IDNO) {
    float k=app.controls.ui.k;
    auto p=[&](int value){return MAKELPARAM(int(thumbX(value)*k+.5f),int(300*k));};
    int before=app.s.amount;
    SendMessageW(app.window,WM_LBUTTONDOWN,MK_LBUTTON,p(before));
    SendMessageW(app.window,WM_MOUSEMOVE,MK_LBUTTON,p(target));
    assert(app.s.amount==before && app.controls.ui.pending==target);
    respond=decision;SetTimer(app.window,262,100,answer);
    SendMessageW(app.window,WM_LBUTTONUP,0,p(target));KillTimer(app.window,262);
    assert(app.controls.ui.pending==0);
}
static void foreground() {
    // Use an independent test-owned window, since the user's actual foreground
    // app may be covering the complete control panel during an unattended run.
    auto d=app.layers.back()->screen;
    auto area=d.work;
    int left=area.left+area.width/2-100,top=area.top+area.height/2-80;
    auto probe=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
        gripClass,L"",WS_POPUP,left,top,200,160,nullptr,nullptr,app.instance,nullptr);
    assert(probe && SetLayeredWindowAttributes(probe,0,1,LWA_ALPHA));
    ShowWindow(probe,SW_SHOWNOACTIVATE);
    POINT anchor{left+120,top+72};
    assert(WindowFromPoint(anchor)==probe);
    POINT panel{40,80};ClientToScreen(app.window,&panel);
    HWND original=WindowFromPoint(panel);
    std::vector<POINT> points;
    for(int y=16;y<app.controls.ui.h-15;y+=31)
        for(int x=18;x<app.controls.ui.w-17;x+=29) {
            POINT at{x,y};ClientToScreen(app.window,&at);
            if(WindowFromPoint(at)==app.window)points.push_back(at);
        }
    printf("Control hit test before: visible=%d foreground=%d owns test point=%d visible samples=%zu\n",app.visible(),GetForegroundWindow()==app.window,original==app.window,points.size());
    click(Front);assert(app.s.front && !app.s.blanket);
    int seen=0,passed=0;
    for(auto& l:app.layers) {
        assert(l->sky && IsWindowVisible(l->sky));
        auto style=GetWindowLongW(l->sky,GWL_EXSTYLE);
        assert((style&WS_EX_TRANSPARENT) && (style&WS_EX_NOACTIVATE) && (style&WS_EX_TOPMOST));
        assert(!(GetWindowLongW(l->window,GWL_EXSTYLE)&WS_EX_TOPMOST));
        assert(l->air.canvas.w==l->screen.full.right-l->screen.full.left);
        auto& a=l->air.canvas;
        if(l->screen.monitor==d.monitor) {
            for(int y=top;y<top+160;y+=2)for(int x=left;x<left+200;x+=2) {
                if(a.at(x-l->screen.full.left,y-l->screen.full.top)>>24) {
                    assert(WindowFromPoint({x,y})==probe);
                    ++passed;
                }
            }
        }
        for(int y=0;y<a.h;y+=3)for(int x=0;x<a.w;x+=7)if(a.at(x,y)>>24) {
            POINT p{l->screen.full.left+x,l->screen.full.top+y};
            assert(WindowFromPoint(p)!=l->sky);seen++;
        }
    }
    assert(seen>0 && passed>0);
    printf("Foreground pass-through on a known target: %d hits\n",passed);
    int kept=0;
    for(auto pt:points)kept+=WindowFromPoint(pt)==app.window;
    printf("Control hit test after: same target=%d, kept %d of %zu samples\n",WindowFromPoint(panel)==original,kept,points.size());
    for(auto& a:app.layers)assert(WindowFromPoint(panel)!=a->sky);
    assert(kept==int(points.size()));
    DestroyWindow(probe);
    click(Blanket);assert(app.s.blanket && app.s.front && app.s.ground);
    click(Bury);assert(app.s.bury && !app.s.freeze);
    click(Front);assert(app.s.blanket && !app.s.front);
    for(auto& l:app.layers)assert(!l->sky && !l->air.bmp);
    click(Blanket);assert(!app.s.blanket && !app.s.front);
    click(Bury);assert(!app.s.bury && !app.s.freeze);
    printf("OK   independent switches and %d actual foreground flake pixels pass hit testing\n",seen);
}
static void exerciseBroom() {
    app.action(FillSnow);
    for(auto& l:app.layers) {
        assert(l->scene.depth(50)>0 && l->scene.cover==0);
        for(auto& c:l->scene.caps)assert(c.mass==1);
    }
    click(Broom);assert(app.s.broom);
    Layer* target=nullptr;
    for(auto& l:app.layers)if(l->ready && l->input) {target=l.get();break;}
    if(!target) {
        // The user may be working with a maximized window on every monitor.
        // Keep a synthetic surface below apps for message routing coverage.
        target=app.layers.front().get();
        target->sleeping=target->obscured=false;
        target->frame(app.s,.01f);app.position();
    }
    auto& l=*target;
    assert(l.brush && l.grip && IsWindowVisible(l.grip));
    ICONINFO icon{};
    assert(GetIconInfo(l.brush,&icon) && !icon.fIcon && icon.xHotspot && icon.yHotspot);
    DeleteObject(icon.hbmMask);DeleteObject(icon.hbmColor);
    RECT r{};GetClientRect(l.grip,&r);assert(r.right==l.screen.work.width);
    auto msg=[&](UINT m,int x,int y,WPARAM k=MK_LBUTTON) {
        SendMessageW(l.grip,m,k,MAKELPARAM(x,y));
    };
    l.scene.sync({{12345,360,176,48}});
    l.scene.caps[0].mass=1;
    app.s.freeze=true;app.s.blanket=true;
    l.scene.fill(app.s);assert(l.scene.cover==1);
    msg(WM_LBUTTONDOWN,300,200);assert(l.brushing);
    msg(WM_MOUSEMOVE,560,200);msg(WM_LBUTTONUP,700,200,0);
    assert(!l.brushing && GetCapture()!=l.grip);
    assert(l.scene.caps[0].mass==0 && !l.scene.tracks.erased.empty());
    l.scene.clear();app.s.freeze=app.s.blanket=false;
    msg(WM_RBUTTONUP,400,200,0);
    MSG end{};
    if(PeekMessageW(&end,app.window,wmPutAway,wmPutAway,PM_REMOVE))DispatchMessageW(&end);
    assert(!app.s.broom);
    for(auto& a:app.layers)assert(!a->input && !a->grip);
    app.refreshSites();
    click(Broom);SendMessageW(app.window,WM_KEYDOWN,VK_ESCAPE,0);
    assert(!app.s.broom && app.visible());
    click(Broom);click(Pause);
    assert(!app.s.broom && app.s.paused);
    for(auto& a:app.layers)assert(!a->input && !a->grip);
    click(Pause);
    puts("OK   real broom cursor, full desktop grip, sweep, right-click, Esc and pause release");
}
static void petControls() {
    click(PetsTab);
    assert(app.controls.ui.petsTab);
    click(AllPets);assert(app.s.pets==15);
    click(LargePet);assert(app.s.petSize==2);
    click(PinPet);assert(app.s.petTop);
    for(auto& p:app.companions.items) {
        assert(p.window && p.ready && IsWindowVisible(p.window));
        assert(GetWindowLongW(p.window,GWL_EXSTYLE)&WS_EX_TOPMOST);
        assert(p.surface.canvas.pixels && p.surface.canvas.at(0,0)==0);
        assert(p.layer==primary(app.layers));
    }
    auto& p=app.companions.items[0];
    int mid=p.surface.canvas.w/2,low=int(p.surface.canvas.h*.66f);
    auto msg=[&](UINT m,int dx,int dy,WPARAM k=MK_LBUTTON){
        SendMessageW(p.window,m,k,MAKELPARAM(mid+dx,low+dy));
    };
    msg(WM_LBUTTONDOWN,0,0);assert(p.actor.held);msg(WM_LBUTTONUP,0,0,0);
    assert(!p.actor.held && p.actor.react>0);
    msg(WM_LBUTTONDOWN,0,0);msg(WM_MOUSEMOVE,-80,-60);assert(p.actor.moved);
    msg(WM_LBUTTONUP,0,0,0);assert(!p.actor.held && p.actor.air);
    if(app.layers.size()>1) {
        auto* origin=p.layer;
        for(auto& l:app.layers) if(l.get()!=origin) {
            msg(WM_LBUTTONDOWN,0,0);
            auto& a=l->screen.work;
            p.mouse(app.layers,{a.left+a.width/2,a.top+a.height/2},seconds()+.05,app.s);
            assert(p.layer==l.get());p.cancel();
            click(Recall);assert(p.layer==origin);
            break;
        }
    }
    click(PinPet);assert(!app.s.petTop);
    click(SmallPet);assert(app.s.petSize==0);
    click(Whale);assert(app.s.pets==13 && !app.companions.items[1].window);
    click(MediumPet);click(AllPets);click(AllPets);assert(app.s.pets==0);
    for(auto& a:app.companions.items)assert(!a.window && !a.surface.bmp);
    click(Robot);click(WeatherTab);assert(!app.controls.ui.petsTab && app.s.pets==1);
    puts("OK   pet windows, click, capture, cross-monitor drag, recall, pin, size and close");
}
static void live(double run) {
    app.start(GetModuleHandleW(nullptr));assert(app.window && app.tray);
    pump(1.1);
    std::printf("Live shell status %d, active sites %d\n",int(app.status),int(app.sites.size()));
    for(auto& l:app.layers) {
        auto& a=l->screen.work;
        std::printf("Monitor %dx%d, scale %g, %d caps, ready %d, sleep %d, visible %d\n",a.width,a.height,
           l->screen.scale,int(l->scene.caps.size()),l->ready,l->sleeping,IsWindowVisible(l->window));
        if(l->ready){
            assert(IsWindowVisible(l->window));
            assert(GetWindowLongW(l->window,GWL_EXSTYLE)&WS_EX_TRANSPARENT);
            assert(!(GetWindowLongW(l->window,GWL_EXSTYLE)&WS_EX_TOPMOST));
            HWND next=GetWindow(l->window,GW_HWNDNEXT);
            int limit=20;
            while(next && next!=app.desk.host && --limit)next=GetWindow(next,GW_HWNDNEXT);
            assert(next==app.desk.host);
        }
    }
    assert(!app.s.freeze && !app.s.paused && app.s.eco);
    slide(100,IDNO);assert(app.s.amount==defaultAmount);
    slide(60,IDYES);assert(app.s.amount==60);
    slide(100);assert(app.s.amount==100);
    slide(1);assert(app.s.amount==1);
    SendMessageW(app.window,WM_KEYDOWN,VK_RIGHT,0);assert(app.s.amount==2);
    slide(defaultAmount);assert(app.s.amount==defaultAmount);
    foreground();petControls();exerciseBroom();
    click(Ground);assert(!app.s.ground);click(Ground);
    click(Eco);assert(!app.s.eco);click(Eco);
    click(Icons);assert(!app.s.icons && app.sites.empty());
    click(Icons);pump(.7);
    if(app.status==IconState::Available) {
        confirmWith(Freeze,IDNO);assert(!app.s.freeze);
        confirmWith(Freeze,IDYES);assert(app.s.freeze);
        click(Freeze);assert(!app.s.freeze);
        exerciseGrip();
    }
    click(Clear);click(Pause);assert(app.s.paused && app.timerFps==0);
    for(auto& l:app.layers) assert(!IsWindowVisible(l->window)&&!l->grip);
    click(Pause);click(Hide);assert(!app.visible() && app.tray);
    pump(.7);measure("default in tray",run);
    for(auto& l:app.layers) {
        for(auto& c:l->scene.caps)c.mass=1;
        std::fill(l->scene.bank.begin(),l->scene.bank.end(),l->scene.maxDepth);
    }
    measure("default mature snow",run);
    app.action(Pause);pump(.3);measure("paused",std::min(run,3.));
    app.action(Menu);assert(app.visible());pump(.15);
    app.action(Quit);assert(app.layers.empty() && !app.tray);
    std::puts("OK   live shell, Z order, buttons, tray, pause and shutdown");
}
int main(int argc,char**argv) {
    CoInitialize(nullptr);
    if (argc>1 && !std::strcmp(argv[1],"layout")) verifyLayout();
    else if (argc>1 && !std::strcmp(argv[1],"endurance")) endurance();
    else if (argc>1 && !std::strcmp(argv[1],"live")) live(argc>2?std::max(1.,std::atof(argv[2])):3.);
    else preview();
    CoUninitialize();
}
