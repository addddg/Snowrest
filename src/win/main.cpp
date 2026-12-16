#define WINVER 0x0a00
#define _WIN32_WINNT 0x0a00
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <wtsapi32.h>
#include <memory>
#include "pet_window.hpp"
using namespace snow;
using namespace win;

namespace {
constexpr UINT wmTray=WM_APP+1, wmShow=WM_APP+2, wmMenu=WM_APP+4, wmPutAway=WM_APP+5;
constexpr UINT_PTR frameTimer=1, idleTimer=2, rebootTimer=3;
constexpr UINT wmPowerState=WM_POWERBROADCAST;
LPCWSTR titleText() {return english?L"Snowrest":L"雪栖";}
#ifdef SNOW_TEST
constexpr bool testing=true;
#else
constexpr bool testing=false;
#endif
LRESULT CALLBACK windowProc(HWND,UINT,WPARAM,LPARAM);

LRESULT CALLBACK petProc(HWND,UINT,WPARAM,LPARAM);

struct App {
    HINSTANCE instance{};
    HWND window{};
    HICON icon{};
    Settings s=windowsDefaults();
    Controls controls;
    Desktop desk;
    Layers layers;
    Companions companions;
    std::vector<Site> sites;
    bool tray=false,locked=false,dragging=false,busy=false,quitting=false,scheduled=false;
    bool powerSleep=false;
    UINT taskbarMessage=0;
    unsigned generation=1;
    int timerFps=-1,wheel=0;
    double lastFrame=0,nextScan=0,startedScan=0,lastDemo=0,nextLocate=0;
    long lastKnownCount=-1;
    IconState status=IconState::Unknown;
    Action pressed=None;
    bool visible() const {return IsWindowVisible(window) && !IsIconic(window);}
    bool inactive() const {return s.paused || locked || powerSleep;}
    bool anyAwake() const {
        for(auto& l:layers)if(!l->sleeping && l->window)return true;
        return false;
    }
    void updateTimer() {
        int frames=inactive()?0:(anyAwake()?fps(s):(visible()?std::min(15,fps(s)):0));
        if(!inactive() && desk.live() && s.pets && s.petTop)frames=std::max(frames,16);
        if(timerFps==frames)return;
        timerFps=frames;
        KillTimer(window,frameTimer);
        if(frames) SetTimer(window,frameTimer,UINT((1000+frames-1)/frames),nullptr);
        lastFrame=seconds();
    }
    void updateTray(bool remove=false) {
        NOTIFYICONDATAW info{};info.cbSize=sizeof(info);
        info.hWnd=window;info.uID=1;
        if(remove) {Shell_NotifyIconW(NIM_DELETE,&info);tray=false;return;}
        info.uFlags=NIF_TIP|NIF_ICON|NIF_MESSAGE;
        info.hIcon=icon;info.uCallbackMessage=wmTray;
        std::wstring title=titleText();title+=L"  ·  ";
        title+=wide(s.paused?tr("已暂停","Paused"):amountLabel(s.amount));
        if(s.broom)title+=wide(tr("  ·  扫雪中","  ·  Sweeping"));
        if(s.freeze)title+=wide(tr("  ·  冻结已开启","  ·  Freeze enabled"));
        lstrcpynW(info.szTip,title.c_str(),int(sizeof(info.szTip)/sizeof(wchar_t)));
        tray=Shell_NotifyIconW(tray?NIM_MODIFY:NIM_ADD,&info)!=FALSE;
    }
    void show() {
        if(!visible()) {
            POINT p{}; GetCursorPos(&p);
            controls.resize(window,MonitorFromPoint(p,MONITOR_DEFAULTTOPRIMARY));
            controls.ui.tick(.01f,seconds(),s);
            ShowWindow(window,SW_SHOWNORMAL);
        }
        SetForegroundWindow(window);updateTimer();InvalidateRect(window,nullptr,FALSE);
    }
    void hide() {
        if(!tray)updateTray();
        if(!tray) {
            MessageBoxW(window,wide(tr("系统托盘暂不可用。请稍后再试，或点击左下角退出。","The system tray is unavailable. Try again later, or select Quit.")).c_str(),titleText(),MB_OK);
            return;
        }
        pressed=None;
        auto& ui=controls.ui;ui.focus=None;ui.hover=None;ui.pending=0;ui.stopDemo();
        ShowWindow(window,SW_HIDE);
        controls.freeCache();
        if(!s.pets)controls.ui.atlas.drop();
        updateTimer();
    }
    void redraw() {
        controls.ui.dirty=true;
        if(visible())InvalidateRect(window,nullptr,FALSE);
    }
    void refreshSites() {
        int count=0;
        for(auto& l:layers) {
            l->scene.sync(l->screen.work.local(sites));
            count+=int(l->scene.caps.size());
            l->updateGrip(s);
        }
        controls.ui.setStatus(status,count);
        if(controls.ui.dirty)redraw();
    }
    void invalidateSites(IconState state) {
        ++generation;
        status=state;sites.clear();refreshSites();
        nextScan=0;
    }
    void scan(double now) {
        if(!s.icons || inactive() || busy || now<nextScan || !desk.visible())return;
        if(!anyAwake() && !visible())return;
        busy=requestLayout(window,generation);
        if(busy) {
            startedScan=now;
            if(status==IconState::Unknown) {
                status=IconState::Reading;controls.ui.setStatus(status,0);redraw();
            }
        }
        nextScan=now+(s.freeze?2.5:7.0);
    }
    void checkDesktop(double now) {
        if(!s.icons || s.broom || inactive() || !desk.visible())return;
        POINT p{};
        bool down=(GetAsyncKeyState(VK_LBUTTON)&0x8000) && (dragging || (GetCursorPos(&p) && desk.at(p)));
        if(dragging && !down) {
            // Give Explorer time to commit the drop before querying the view.
            nextLocate=now+.16;nextScan=std::min(nextScan,nextLocate);
        }
        dragging=down;
        if(nextLocate && !down && now>=nextLocate && !busy) {
            nextLocate=0;scan(now);
        }
    }
    void received(Layout* raw) {
        std::unique_ptr<Layout> result(raw);
        busy=false;
        if(s.icons && result->generation==generation && desk.visible() &&
           (!result->source || desk.list==result->source)) {
            sites.swap(result->sites);
            status=result->status;
            refreshSites();
        }
    }
    // Position desktop-only surfaces directly above Explorer. Foreground
    // flakes have a separate, always click-through HWND. A pinned pet only
    // accepts mouse input at its visible pixels.
    void position() {
        if(!desk.live() || inactive())return;
        HWND below=desk.host;
        auto place=[&](HWND h) {
            if(!h || !IsWindow(h))return;
            HWND prev=GetWindow(below,GW_HWNDPREV);
            if(prev!=h || !IsWindowVisible(h) || IsIconic(h)) {
                if(IsIconic(h))ShowWindow(h,SW_SHOWNOACTIVATE);
                DWORD flags=SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW;
                if(prev==h)flags|=SWP_NOZORDER;
                if(!SetWindowPos(h,prev==h?nullptr:prev,0,0,0,0,flags))
                    SetWindowPos(h,HWND_BOTTOM,0,0,0,0,flags);
            }
            below=h;
        };
        for(auto& l:layers) {
            if(l->sky && s.front)raise(l->sky);
            if(!l->ready || l->sleeping || l->obscured) continue;
            place(l->window);if(l->input)place(l->grip);
        }
        for(auto& p:companions.items)if(p.ready) {
            if(s.petTop)raise(p.window);else place(p.window);
        }
    }
    // A captured stroke can reach another monitor. Continue the same line
    // across the seam, but release as soon as it leaves the desktop.
    void continueBrush(Layer& from,float x,float y) {
        if(!from.brushing)return;
        auto a=from.screen.work;
        POINT at{a.left+LONG(x),a.top+LONG(y)};
        HWND target=WindowFromPoint(at);
        if(target==from.grip) {from.stroke(x,y,s);return;}
        for(auto& next:layers) if(target && target==next->grip && next->broomMode) {
            auto b=next->screen.work;
            float px=from.brushX+a.left-b.left,py=from.brushY+a.top-b.top;
            from.stroke(x,y,s);from.endBrush();
            next->brushing=true;next->brushX=px;next->brushY=py;
            SetCapture(next->grip);
            next->stroke(float(at.x-b.left),float(at.y-b.top),s);
            if(next->brush)SetCursor(next->brush);
            return;
        }
        from.endBrush();
    }
    void frame() {
        double now=seconds();
        float dt=float(std::clamp(now-lastFrame,0.,.15));lastFrame=now;
        if(!inactive() && desk.live()) {
            if(s.broom && GetForegroundWindow()!=window && (GetAsyncKeyState(VK_ESCAPE)&0x8000)) {
                action(Broom);return;
            }
            if(s.broom && (GetAsyncKeyState(VK_LBUTTON)&0x8000)) {
                POINT pt{};
                for(auto& l:layers)if(l->brushing && GetCursorPos(&pt)) {
                    auto& area=l->screen.work;
                    continueBrush(*l,float(pt.x-area.left),float(pt.y-area.top));break;
                }
            }
            checkDesktop(now);
            bool place=false;
            for(auto& l:layers)if(!l->sleeping) {
                l->pointer(desk,now,s);
                bool shown=l->ready, before=l->input;
                l->frame(s,dt);
                if(l->ready && (!shown || before!=l->input)) place=true;
            }
            if(s.pets && companions.tick(layers,s,controls.ui.atlas,dt,now))place=true;
            if(place)position();
        }
        if(visible() && !inactive() && now-lastDemo>=.055) {
            auto& ui=controls.ui;
            ui.tick(float(now-lastDemo),now,s);lastDemo=now;
            RECT r{0,0,ui.w,ui.banner};
            InvalidateRect(window,ui.dirty?nullptr:&r,FALSE);
        }
    }
    void rebuild() {
        scheduled=false;
        KillTimer(window,rebootTimer);
        companions.close();layers.clear();
        for(auto& d:displays()) {
            auto l=std::make_unique<Layer>(d);
            if(l->window)layers.push_back(std::move(l));
        }
        desk=Desktop::find();
        companions.sync(layers,s);
        invalidateSites(IconState::Unknown);
        if(visible())controls.resize(window,MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST));
        updateTimer();idle();frame();
    }
    void schedule() {
        if(scheduled || quitting)return;
        scheduled=true;
        s.broom=false;companions.hide();
        for(auto& l:layers)l->conceal();
        SetTimer(window,rebootTimer,350,nullptr);
    }
    void idle() {
        if(quitting || scheduled)return;
        double now=seconds();
        if(!tray)updateTray();
        if(!controls.ui.notice.empty() && now>=controls.ui.noticeUntil) {
            controls.ui.notice.clear();redraw();
        }
        if(!desk.live()) {
            desk=Desktop::find();
            invalidateSites(IconState::Unavailable);
        }
        if(s.icons && !desk.visible() && !sites.empty()) invalidateSites(IconState::Hidden);
        if(s.icons && !desk.visible() && desk.live() && status!=IconState::Hidden)
            invalidateSites(IconState::Hidden);
        if(s.icons && status==IconState::Hidden && desk.visible()) nextScan=0;
        if(busy && now-startedScan>7 && status!=IconState::Unavailable)
            invalidateSites(IconState::Unavailable);
        bool suspended=inactive() || !desk.live();
        if(suspended) {
            companions.hide();
            if(s.broom) {s.broom=false;updateTray();redraw();}
        }
        for(auto& l:layers) {
            bool blocked=suspended || covered(l->screen.work,desk.host);
            bool sleep=suspended || (blocked && !s.front);
            if(blocked && (!l->obscured || l->ready || l->input))l->hideDesktop(true);
            if((sleep || !s.front) && l->sky)l->disableSky();
            if(!blocked && l->obscured)nextScan=0;
            l->obscured=blocked;l->sleeping=sleep;
        }
        if(!inactive() && s.icons && (anyAwake() || visible()) && desk.visible()) {
            DWORD_PTR count=0;
            if(SendMessageTimeoutW(desk.list,LVM_GETITEMCOUNT,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,40,&count)) {
                if(lastKnownCount!=long(count))nextScan=0;
                lastKnownCount=long(count);
            }
            if(!dragging && !nextLocate)scan(now);
        }
        updateTimer();position();
    }
    bool confirm(const char* title,const char* text) {
        auto m=wide(std::string(text)+tr("\n\n要继续吗？","\n\nContinue?"));
        return MessageBoxW(visible()?window:nullptr,m.c_str(),wide(title).c_str(),
                           MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING|MB_SETFOREGROUND)==IDYES;
    }
    void commit(Action a) {
        auto& ui=controls.ui;
        if(s.paused)s.broom=false;
        if(s.broom)dragging=false;
        for(auto& l:layers) {l->scene.apply(s);l->updateGrip(s);}
        companions.sync(layers,s,a==Recall);
        if(!s.pets)ui.atlas.drop(visible());
        if(!testing && a!=Clear && a!=FillSnow && a!=Pause && a!=Freeze && a!=Broom && a!=Recall)savePreferences(s);
        updateTray();redraw();idle();frame();position();
    }
    void amount(int n) {
        controls.ui.pending=0;
        n=std::clamp(n,1,100);
        if(s.amount==n) {redraw();return;}
        if(n>=stormAt && s.amount<stormAt &&
           !confirm(tr("开启高强度降雪","Increase snowfall"),stormMessage())) {
            redraw();return;
        }
        s.amount=n;commit(Slider);
    }
    void action(Action a) {
        if(!allowed(a,s,status))return;
        auto& ui=controls.ui;
        if(a==Hide){hide();return;}
        if(a==Quit){DestroyWindow(window);return;}
        if(a==Menu){show();return;}
        if(a==WeatherTab || a==PetsTab) {
            ui.petsTab=a==PetsTab;ui.hover=None;ui.focus=a;
            redraw();return;
        }
        if(a>=Light && a<=Maximum) {amount(milestones[int(a)-int(Light)]);return;}
        if(a==Front)s.front=!s.front;
        else if(a==Ground) {
            s.ground=!s.ground;
            if(!s.ground)s.blanket=false;
        } else if(a==Blanket) {
            s.blanket=!s.blanket;
            if(s.blanket)s.ground=true;
        } else if(a==Icons) {
            s.icons=!s.icons;
            if(!s.icons)s.freeze=s.bury=false;
            invalidateSites(IconState::Unknown);
        } else if(a==Bury) {
            s.bury=!s.bury;
            if(s.bury && !s.icons) {s.icons=true;invalidateSites(IconState::Unknown);}
        } else if(a==Freeze) {
            if(!s.freeze && !confirm(tr("开启图标冻结","Freeze icons"),iceMessage()))return;
            s.freeze=!s.freeze; nextScan=0;
        } else if(a==Eco)s.eco=!s.eco;
        else if(a==Broom) {
            s.broom=!s.broom;ui.stopDemo();ui.notice.clear();
        } else if(a==FillSnow) {
            for(auto& l:layers) {l->scene.fill(s);l->renderer.invalidate();}
            ui.demo.fill(ui.preview(s));ui.tell(tr("积雪已堆满","Snow piled up!"),seconds());
        } else if(a==Clear) {
            for(auto& l:layers) {l->scene.clear();l->renderer.invalidate();}
            ui.demo.clear();ui.tell(tr("积雪已清空","Snow cleared!"),seconds());
        } else if(a==Language) {
            english=!english;
            ui.notice.clear();SetWindowTextW(window,titleText());
            for(auto& f:controls.fonts)if(f.second)DeleteObject(f.second);
            controls.fonts.clear();
        } else if(a==Pause) {s.paused=!s.paused;ui.stopDemo();}
        else if(a>=Robot && a<=Fox) s.pets^=1u<<(a-Robot);
        else if(a==AllPets)s.pets=s.pets==15?0:15;
        else if(a>=SmallPet && a<=LargePet)s.petSize=int(a)-int(SmallPet);
        else if(a==PinPet)s.petTop=!s.petTop;
        else if(a==Recall)ui.tell(tr("桌宠回来了","Pets recalled"),seconds());
        else return;
        commit(a);
    }
    void menu(POINT pt,int pet=-1) {
        HMENU m=CreatePopupMenu();
        if(!m)return;
        auto add=[&](Action a,const wchar_t* text,bool checked=false) {
            AppendMenuW(m,MF_STRING|(checked?MF_CHECKED:0)|
                       (allowed(a,s,status)?0:MF_GRAYED),a,text);
        };
        auto separator=[&](){AppendMenuW(m,MF_SEPARATOR,0,nullptr);};
        add(Menu,english?L"Show Snowrest":L"打开雪栖");SetMenuDefaultItem(m,Menu,FALSE);separator();
        if(pet>=0 && pet<petCount) {
            add(PinPet,english?L"Keep pets on top":L"桌宠置顶",s.petTop);
            add(Recall,english?L"Recall pets":L"召回主屏");
            add(Action(Robot+pet),wide(std::string(tr("收起 ","Hide "))+petNames[pet]).c_str());
        } else {
            add(Pause,wide(s.paused?tr("恢复降雪","Resume snow"):tr("暂停降雪","Pause snow")).c_str());
            add(Broom,wide(s.broom?tr("收起扫帚  (Esc)","Put away broom  (Esc)"):tr("扫帚扫雪","Sweep snow")).c_str(),s.broom);
            add(FillSnow,english?L"Fill snow now":L"立即堆满积雪");
            add(Clear,english?L"Clear snow":L"清空积雪");separator();
            for(int i=0;i<5;i++) {
                auto text=amountLabel(milestones[i]);
                if(i>=3)text+=tr("（高负载）"," (high load)");
                add(Action(Light+i),wide(text).c_str(),s.amount==milestones[i]);
            }
            separator();
            add(Front,english?L"Snow over windows":L"窗口前飘雪",s.front);
            add(Ground,english?L"Snowdrifts":L"桌面积雪",s.ground);
            add(Blanket,english?L"Fill the desktop with snow":L"积雪铺满屏幕",s.blanket);
            add(Icons,english?L"Snow on icons":L"图标积雪",s.icons);
            add(Bury,english?L"Cover the entire icon":L"积雪盖满图标",s.bury);
            add(Freeze,english?L"Freeze snow-covered icons":L"积满后冻结图标",s.freeze);
            add(Eco,english?L"Energy saver":L"节能模式",s.eco);separator();
            add(PetsTab,english?L"Winter pets…":L"冬日桌宠…");
            add(Language,english?L"简体中文":L"English");
        }
        separator();add(Quit,english?L"Quit Snowrest":L"退出雪栖");
        SetForegroundWindow(window);
        auto choice=TrackPopupMenu(m,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,
                                   pt.x,pt.y,0,window,nullptr);
        DestroyMenu(m);PostMessageW(window,WM_NULL,0,0);
        if(choice==PetsTab)show();
        if(choice)action(Action(choice));
    }
    void close() {
        quitting=true;locked=true;
        WTSUnRegisterSessionNotification(window);
        companions.close();layers.clear();
        updateTray(true);
        PostQuitMessage(0);
    }
    void start(HINSTANCE h) {
        instance=h;
        taskbarMessage=RegisterWindowMessageW(L"TaskbarCreated");
        icon=LoadIconW(instance,MAKEINTRESOURCEW(101));
        if(!testing) {
            loadPreferences(s);
            if(s.amount>=stormAt && !confirm(tr("恢复高强度降雪","Resume heavy snowfall"),stormMessage())) {
                s.amount=defaultAmount;savePreferences(s);
            }
        }
        for(const auto cls:{panelClass,weatherClass,gripClass,petClass}) {
            WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.hInstance=instance;
            wc.lpfnWndProc=cls==petClass?petProc:windowProc;wc.lpszClassName=cls;wc.hIcon=wc.hIconSm=icon;
            wc.hCursor=LoadCursorW(nullptr,cls==gripClass || cls==petClass?IDC_HAND:IDC_ARROW);
            if(cls==panelClass)wc.style=CS_DROPSHADOW;
            if(cls==gripClass)wc.hbrBackground=static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
            RegisterClassExW(&wc);
        }
        window=CreateWindowExW(WS_EX_APPWINDOW,panelClass,titleText(),WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX,
            0,0,panelW,panelH,nullptr,nullptr,instance,nullptr);
        if(!window)return;
        WTSRegisterSessionNotification(window,NOTIFY_FOR_THIS_SESSION);
        updateTray();rebuild();
        SetTimer(window,idleTimer,550,nullptr);
        show();
    }
};
App app;

LRESULT CALLBACK petProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_NCCREATE) {
        auto p=reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams;
        SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));
    }
    auto* p=reinterpret_cast<PetWindow*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(!p || !p->layer)return DefWindowProcW(h,msg,w,l);
    auto& actor=p->actor;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_NCHITTEST && app.s.broom)return HTTRANSPARENT;
    if(msg==WM_CLOSE)return 0;
    if(msg==WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr,actor.held?IDC_SIZEALL:IDC_HAND));return TRUE;
    }
    if(msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE) {
        p->cancel();return 0;
    }
    if(app.s.broom || app.inactive())return DefWindowProcW(h,msg,w,l);
    if(msg==WM_RBUTTONUP) {
        POINT at{};GetCursorPos(&at);
        app.menu(at,actor.id);return 0;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_MOUSEMOVE) {
        POINT at{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&at);
        double now=seconds();
        if(msg==WM_LBUTTONDOWN) {
            auto& a=p->layer->screen.work;
            actor.down(float(at.x-a.left),float(at.y-a.top),now);
            SetCapture(h);
            SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
        } else if(actor.held) {
            p->mouse(app.layers,at,now,app.s);
            if(msg==WM_LBUTTONUP) {
                actor.release(now,p->layer->screen.scale);
                if(GetCapture()==h)ReleaseCapture();
                SetCursor(LoadCursorW(nullptr,IDC_HAND));
            }
        } else return 0;
        p->draw(app.s,app.controls.ui.atlas);
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}

LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_NCCREATE) {
        auto param=reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams;
        if(param)SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(param));
    }
    auto* layer=reinterpret_cast<Layer*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(layer) {
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_CLOSE)return 0;
        if(msg==WM_NCHITTEST && h!=layer->grip)return HTTRANSPARENT;
        if(h==layer->grip) {
            auto& sc=layer->scene;
            const float x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
            switch(msg) {
                case WM_SETCURSOR:
                    if(app.s.broom) {
                        SetCursor(layer->brush?layer->brush:LoadCursorW(nullptr,IDC_CROSS));return TRUE;
                    }
                    break;
                case WM_LBUTTONDOWN:
                    if(app.s.broom) {
                        SetCapture(h);layer->stroke(x,y,app.s,true);
                        return 0;
                    }
                    if(sc.press(x,y,seconds(),app.s)) SetCapture(h);
                    return 0;
                case WM_MOUSEMOVE:
                    if(app.s.broom) {
                        if(layer->brushing && (w&MK_LBUTTON))layer->stroke(x,y,app.s);
                        return 0;
                    }
                    if(sc.gesture.held && sc.motion(x,y,seconds(),app.s,false)) {
                        if(GetCapture()==h) ReleaseCapture();
                        PostMessageW(app.window,WM_TIMER,frameTimer,0);
                    }
                    return 0;
                case WM_LBUTTONUP:case WM_CANCELMODE:case WM_CAPTURECHANGED:
                    if(msg==WM_LBUTTONUP && layer->brushing)layer->stroke(x,y,app.s);
                    layer->brushing=false;
                    sc.gesture.stop();
                    if(msg!=WM_CAPTURECHANGED && GetCapture()==h)ReleaseCapture();
                    return 0;
                case WM_RBUTTONUP:PostMessageW(app.window,app.s.broom?wmPutAway:wmMenu,0,0);return 0;
            }
        }
        return DefWindowProcW(h,msg,w,l);
    }
    if(!app.window || h!=app.window)return DefWindowProcW(h,msg,w,l);
    if(app.taskbarMessage && msg==app.taskbarMessage) {
        app.tray=false;app.updateTray();app.schedule();return 0;
    }
    auto& ui=app.controls.ui;
    float px=GET_X_LPARAM(l)/ui.k,py=GET_Y_LPARAM(l)/ui.k;
    switch(msg) {
        case wmTray:
            if(l==WM_LBUTTONUP || l==NIN_SELECT || l==NIN_KEYSELECT) app.show();
            if(l!=WM_RBUTTONUP && l!=WM_CONTEXTMENU)return 0;
            [[fallthrough]];
        case wmMenu: {
            POINT p{};GetCursorPos(&p);app.menu(p);return 0;
        }
        case wmPutAway:if(app.s.broom)app.action(Broom);return 0;
        case wmLayout:app.received(reinterpret_cast<Layout*>(l));return 0;
        case wmShow:app.show();return 0;
        case WM_TIMER:
            if(w==frameTimer && !app.scheduled)app.frame();
            else if(w==idleTimer)app.idle();
            else if(w==rebootTimer)app.rebuild();
            return 0;
        case WM_DISPLAYCHANGE:app.schedule();return 0;
        case WM_SETTINGCHANGE:
            if(w==SPI_SETWORKAREA || w==SPI_SETICONMETRICS || w==SPI_SETNONCLIENTMETRICS)app.schedule();
            return 0;
        case WM_DPICHANGED:
            if(app.visible()) {
                auto r=reinterpret_cast<RECT*>(l);
                app.controls.resize(h,MonitorFromRect(r,MONITOR_DEFAULTTONEAREST),r->left,r->top);
            }
            return 0;
        case WM_WTSSESSION_CHANGE:
            if(w==WTS_SESSION_LOCK)app.locked=true;
            if(w==WTS_SESSION_UNLOCK){app.locked=false;app.nextScan=0;}
            app.idle();return 0;
        case wmPowerState:
            if(w==PBT_APMSUSPEND)app.powerSleep=true;
            if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND)app.powerSleep=false;
            app.idle();return TRUE;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
            if(app.controls.draw(app.s)) {
                auto r=ps.rcPaint;
                BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,app.controls.surface.dc,r.left,r.top,SRCCOPY);
            }
            EndPaint(h,&ps);return 0;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(h);
            Action a=ui.button(px,py);
            if(!allowed(a,app.s,app.status))return 0;
            ui.focus=a==Slider?Slider:None;
            if(a==Title) {
                ReleaseCapture();
                SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);
            } else {
                app.pressed=a;SetCapture(h);
                if(a==snow::Folder)ui.startDemo(px,py,seconds(),app.s);
                if(a==Slider)ui.pending=percentAt(px);
            }
            app.redraw();return 0;
        }
        case WM_MOUSEMOVE: {
            if(app.pressed==Slider) {
                int n=percentAt(px);
                if(ui.pending!=n) {ui.pending=n;app.redraw();}
                return 0;
            }
            if(app.pressed==snow::Folder) {
                ui.moveDemo(px,py,seconds(),app.s);
                InvalidateRect(h,nullptr,FALSE);return 0;
            }
            auto a=ui.button(px,py);
            if(!allowed(a,app.s,app.status))a=None;
            if(a!=ui.hover) {
                ui.hover=a;app.redraw();
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};TrackMouseEvent(&track);
            }
            SetCursor(LoadCursorW(nullptr,a==None || a==Title?IDC_ARROW:IDC_HAND));return 0;
        }
        case WM_SETCURSOR:
            if(LOWORD(l)==HTCLIENT && ui.hover!=None && ui.hover!=Title) {
                SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
            }
            break;
        case WM_MOUSELEAVE:
            ui.hover=None;app.redraw();return 0;
        case WM_LBUTTONUP: {
            auto a=app.pressed;
            app.pressed=None;if(GetCapture()==h)ReleaseCapture();
            if(a==Slider)app.amount(percentAt(px));
            else if(a==snow::Folder){ui.stopDemo();app.redraw();}
            else if(a==ui.button(px,py))app.action(a);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT at{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&at);
            if(app.pressed==None && ui.button(at.x/ui.k,at.y/ui.k)==Slider) {
                app.wheel+=GET_WHEEL_DELTA_WPARAM(w);
                int amount=app.wheel/WHEEL_DELTA;
                app.wheel%=WHEEL_DELTA;
                if(amount)app.amount(app.s.amount+amount);
            }
            return 0;
        }
        case WM_CAPTURECHANGED:case WM_CANCELMODE:
            app.pressed=None;ui.pending=0;ui.stopDemo();app.redraw();return 0;
        case WM_KEYDOWN:
            if(w==VK_ESCAPE) {
                if(app.pressed!=None && GetCapture()==h)ReleaseCapture();
                else if(app.s.broom)app.action(Broom);
                else app.hide();
                return 0;
            }
            if(ui.focus==Slider && !ui.petsTab && app.pressed==None) {
                int n=app.s.amount;
                if(w==VK_LEFT || w==VK_DOWN)--n;
                if(w==VK_RIGHT || w==VK_UP)++n;
                if(w==VK_PRIOR)n+=10;
                if(w==VK_NEXT)n-=10;
                if(w==VK_HOME)n=1;
                if(w==VK_END)n=100;
                if(n!=app.s.amount) {app.amount(n);return 0;}
            }
            if(w==VK_RETURN || w==VK_SPACE) {
                if(!(l&(1<<30)))app.action(ui.focus==None?Pause:ui.focus);
                return 0;
            }
            if(w==VK_TAB||w==VK_LEFT||w==VK_RIGHT||w==VK_UP||w==VK_DOWN) {
                int step=(w==VK_UP || w==VK_LEFT || (w==VK_TAB && (GetKeyState(VK_SHIFT)&0x8000)))?-1:1;
                int next=ui.focus;
                do {
                    next+=step;
                    if(next>Quit)next=WeatherTab;
                    if(next<WeatherTab)next=Quit;
                }while(!onTab(Action(next),ui.petsTab)||!allowed(Action(next),app.s,app.status));
                ui.focus=Action(next);app.redraw();return 0;
            }
            break;
        case WM_SYSCOMMAND:
            if((w&0xfff0)==SC_MINIMIZE){app.hide();return 0;}
            break;
        case WM_CLOSE:app.hide();return 0;
        case WM_QUERYENDSESSION:return TRUE;
        case WM_ENDSESSION:if(w)DestroyWindow(h);return 0;
        case WM_DESTROY:app.close();return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
} // namespace

#ifndef SNOW_TEST
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR,int) {
    HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\Snowrest.Desktop.v1.1");
    if(lock && GetLastError()==ERROR_ALREADY_EXISTS) {
        auto other=FindWindowW(panelClass,nullptr);
        if(other) {
            DWORD pid{};
            GetWindowThreadProcessId(other,&pid);
            if(pid)AllowSetForegroundWindow(pid);
            PostMessageW(other,wmShow,0,0);
        }
        CloseHandle(lock);return 0;
    }
    bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    app.start(h);
    if(!app.window) {
        MessageBoxW(nullptr,english?L"Unable to open Snowrest.":L"无法创建雪栖窗口。",titleText(),MB_OK|MB_ICONERROR);
    } else {
        MSG m{};
        while(GetMessageW(&m,nullptr,0,0)>0) {
            TranslateMessage(&m);DispatchMessageW(&m);
        }
    }
    if(com) CoUninitialize();
    if(lock) CloseHandle(lock);
    return app.window?0:1;
}
#endif
