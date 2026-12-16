#pragma once
#include <exdisp.h>
#include <shlobj.h>
#include <shlguid.h>
#include <servprov.h>
#include <commctrl.h>
#include <dwmapi.h>
#include "../core/layout.hpp"
#include "panel.hpp"

namespace win {
struct Desktop {
    HWND host{},view{},list{};
    static BOOL CALLBACK discover(HWND h,LPARAM data) {
        HWND v=FindWindowExW(h,nullptr,L"SHELLDLL_DefView",nullptr);
        if (!v) return TRUE;
        HWND list=FindWindowExW(v,nullptr,L"SysListView32",nullptr);
        if (!list) return TRUE;
        wchar_t name[80]{};
        GetClassNameW(h,name,80);
        if(lstrcmpW(name,L"Progman") && lstrcmpW(name,L"WorkerW")) return TRUE;
        *reinterpret_cast<Desktop*>(data)={h,v,list};
        return FALSE;
    }
    static Desktop find() {
        Desktop d;
        EnumWindows(discover,reinterpret_cast<LPARAM>(&d));
        return d;
    }
    bool live() const { return IsWindow(host) && IsWindow(list); }
    bool visible() const { return live() && IsWindowVisible(list); }
    bool at(POINT pt) const {
        auto h=WindowFromPoint(pt);
        return h==list || h==view || h==host || (h && IsChild(list,h));
    }
};
template<class T> struct Com {
    T* p=nullptr;
    T* operator->() const { return p; }
    Com()=default;
    Com(const Com&)=delete;
    ~Com(){if(p) p->Release();}
};
struct Layout {
    std::vector<snow::Site> sites;
    snow::IconState status=snow::IconState::Unavailable;
    HWND source{};
    unsigned generation=0;
};
// Query the real shell view over COM. Never open a file, inject code into
// Explorer, change its layout, or persist the PIDLs. Only an in-memory key
// survives each enumeration, so snow follows an icon when it moves.
inline snow::Id itemKey(PCUITEMID_CHILD id) {
    const auto bytes=reinterpret_cast<const unsigned char*>(id);
    const unsigned n=ILGetSize(id);
    snow::Id h=14695981039346656037ULL;
    for(unsigned i=0;i<n;i++) {h^=bytes[i];h*=1099511628211ULL;}
    return h ? h:1;
}
inline void readIcons(Layout& out) {
    using snow::IconState;
    auto desk=Desktop::find();
    if(!desk.live()) return;
    out.source=desk.list;
    if(!desk.visible()) {out.status=IconState::Hidden;return;}
    Com<IShellWindows> windows;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,
                                 IID_PPV_ARGS(&windows.p)))) return;
    VARIANT blank{};
    long handle=0;
    Com<IDispatch> dispatch;
    if (windows->FindWindowSW(&blank,&blank,SWC_DESKTOP,&handle,
        SWFO_NEEDDISPATCH,&dispatch.p)!=S_OK || !dispatch.p) return;
    Com<IServiceProvider> services;
    Com<IShellBrowser> browser;
    Com<IShellView> view;
    Com<IFolderView2> folder;
    if (FAILED(dispatch->QueryInterface(IID_PPV_ARGS(&services.p))) ||
        FAILED(services->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser.p))) ||
        FAILED(browser->QueryActiveShellView(&view.p)) ||
        FAILED(view->QueryInterface(IID_PPV_ARGS(&folder.p)))) return;
    HWND actual{};
    if (FAILED(view->GetWindow(&actual)) || actual!=desk.view) return;
    FOLDERVIEWMODE mode=FVM_AUTO;
    int size=0;
    POINT spacing{},origin{};
    if (FAILED(folder->GetViewModeAndIconSize(&mode,&size)) ||
        FAILED(folder->GetSpacing(&spacing)) ||
        !ClientToScreen(desk.list,&origin) || spacing.x<8 || size<8) return;
    // Avoid guessing locations in unsupported list and detail modes.
    if (mode!=FVM_ICON && mode!=FVM_SMALLICON && mode!=FVM_AUTO) return;
    Com<IEnumIDList> items;
    HRESULT hr=folder->Items(SVGIO_ALLVIEW,IID_PPV_ARGS(&items.p));
    if (hr==S_FALSE) {out.status=IconState::Available;return;}
    if (FAILED(hr) || !items.p) return;
    unsigned total=0;
    for(;;) {
        PITEMID_CHILD ids[32]{};
        ULONG n=0;
        hr=items->Next(32,ids,&n);
        for(ULONG j=0;j<n;j++) {
            auto id=ids[j]; ++total;
            POINT p{};
            if(id && SUCCEEDED(folder->GetItemPosition(id,&p))) {
                const float x=float(origin.x)+p.x+spacing.x*.5f;
                const float y=float(origin.y)+p.y+std::max(1,size/24);
                out.sites.push_back({itemKey(id),x,y,float(std::min<LONG>(size,spacing.x))});
            }
            CoTaskMemFree(id);
        }
        if(FAILED(hr)) {out.sites.clear();return;}
        if(hr==S_FALSE || !n) break;
    }
    if(!total || !out.sites.empty()) out.status=IconState::Available;
}

constexpr UINT wmLayout=WM_APP+3;
struct Job { HWND target; unsigned generation; };
inline DWORD WINAPI layoutThread(void* raw) {
    auto job=*static_cast<Job*>(raw);
    delete static_cast<Job*>(raw);
    auto layout=new Layout;
    layout->generation=job.generation;
    if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) {
        readIcons(*layout);
        CoUninitialize();
    }
    if(!PostMessageW(job.target,wmLayout,0,reinterpret_cast<LPARAM>(layout))) delete layout;
    return 0;
}
inline bool requestLayout(HWND target,unsigned gen) {
    auto job=new Job{target,gen};
    HANDLE worker=CreateThread(nullptr,0,layoutThread,job,0,nullptr);
    if(!worker) {delete job;return false;}
    CloseHandle(worker);
    return true;
}
// A fully covered desktop doesn't need animation. Include borderless full-
// screen games and regular maximized windows, ignoring the shell and panels.
inline bool covered(const snow::WorkArea& a,HWND host) {
    struct Check {
        snow::WorkArea bounds;
        HWND host;
        bool covered;
        static BOOL CALLBACK window(HWND h,LPARAM data) {
            auto& s=*reinterpret_cast<Check*>(data);
            if(h==s.host)return FALSE;
            if(!IsWindowVisible(h) || IsIconic(h))return TRUE;
            auto style=GetWindowLongW(h,GWL_EXSTYLE);
            if(style&(WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_NOACTIVATE))return TRUE;
            RECT r{};
            auto contains=[&](){
                auto& area=s.bounds;
                return r.left<=area.left+1 && r.top<=area.top+1 &&
                       r.right>=area.left+area.width-1 && r.bottom>=area.top+area.height-1;
            };
            if(!GetWindowRect(h,&r) || !contains())return TRUE;
            wchar_t name[80]{};GetClassNameW(h,name,80);
            if(!lstrcmpW(name,L"WorkerW") || !lstrcmpW(name,L"Progman") ||
               !lstrcmpW(name,L"Shell_TrayWnd"))return TRUE;
            DWORD cloaked=0;
            if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) &&
                cloaked)return TRUE;
            if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof(r))) &&
                !contains())return TRUE;
            s.covered=true;return FALSE;
        }
    } check{a,host,false};
    EnumWindows(Check::window,reinterpret_cast<LPARAM>(&check));
    return check.covered;
}
} // namespace win
