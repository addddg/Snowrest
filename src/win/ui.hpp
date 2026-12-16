#pragma once
#include "desktop.hpp"
#include <wincodec.h>
#include <shlwapi.h>
#include <map>
namespace win {
inline std::wstring wide(const std::string& text) {
    if(text.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0);
    std::wstring s(n,L'\0');
    MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),s.data(),n);
    return s;
}
inline float scaleFor(HMONITOR m) {
    UINT dx=96,dy=96;
    using GetDpi=HRESULT(WINAPI*)(HMONITOR,int,UINT*,UINT*);
    static auto library=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    static auto query=[](){
        GetDpi proc=nullptr;
        auto address=library?GetProcAddress(library,"GetDpiForMonitor"):nullptr;
        static_assert(sizeof(proc)==sizeof(address));
        std::memcpy(&proc,&address,sizeof(proc));return proc;
    }();
    if(!query || FAILED(query(m,0,&dx,&dy))) return 1;
    return std::clamp(dx/96.f,.75f,5.f);
}
struct DIB {
    HDC dc{};
    HBITMAP bmp{};
    HGDIOBJ previous{};
    snow::Canvas canvas{};
    DIB()=default;
    DIB(const DIB&)=delete;
    ~DIB(){reset();}
    void reset() {
        if(dc && previous) SelectObject(dc,previous);
        if(bmp) DeleteObject(bmp);
        if(dc) DeleteDC(dc);
        dc=nullptr; bmp=nullptr; previous=nullptr;canvas={};
    }
    bool create(int w,int h) {
        if(w==canvas.w && h==canvas.h && canvas.pixels) return true;
        reset();
        if(w<=0 || h<=0 || int64_t(w)*h>134217728) return false;
        dc=CreateCompatibleDC(nullptr);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=w;
        bi.bmiHeader.biHeight=-h;
        bi.bmiHeader.biPlanes=1;
        bi.bmiHeader.biBitCount=32;
        bi.bmiHeader.biCompression=BI_RGB;
        void *bits=nullptr;
        bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc || !bmp || !bits) {reset();return false;}
        previous=SelectObject(dc,bmp);
        canvas={static_cast<snow::Pixel*>(bits),w,h,w};
        SetBkMode(dc,TRANSPARENT);
        return true;
    }
};
inline bool decodePNG(int id,int w,int h,std::vector<snow::Pixel>& pixels) {
    auto resource=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!resource) return false;
    auto bytes=static_cast<const unsigned char*>(LockResource(LoadResource(nullptr,resource)));
    if(!bytes) return false;
    Com<IStream> stream;
    stream.p=SHCreateMemStream(bytes,SizeofResource(nullptr,resource));
    Com<IWICImagingFactory> factory;
    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;
    Com<IWICFormatConverter> converter;
    if(!stream.p ||
       FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory.p))) ||
       FAILED(factory->CreateDecoderFromStream(stream.p,nullptr,WICDecodeMetadataCacheOnLoad,&decoder.p)) ||
       FAILED(decoder->GetFrame(0,&frame.p)) ||
       FAILED(factory->CreateFormatConverter(&converter.p)) ||
       FAILED(converter->Initialize(frame.p,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,
                                   nullptr,0,WICBitmapPaletteTypeCustom))) return false;
    UINT width=0,height=0;
    if(FAILED(converter->GetSize(&width,&height)) || width!=UINT(w) || height!=UINT(h))return false;
    pixels.resize(size_t(w)*h);
    if(FAILED(converter->CopyPixels(nullptr,w*4,UINT(pixels.size()*4),
                                   reinterpret_cast<BYTE*>(pixels.data())))) {
        pixels.clear();return false;
    }
    return true;
}
inline bool loadPose(snow::Atlas& atlas,snow::Pose p) {
    if(atlas.ready(p))return true;
    std::vector<snow::Pixel> pixels;
    return decodePNG(103+int(p),640,640,pixels) && atlas.load(pixels,640,p);
}
inline bool loadArt(snow::Panel& ui) {
    if(!loadPose(ui.atlas,snow::Pose::Idle))return false;
    return !ui.art.empty() || decodePNG(102,snow::panelW*2,snow::artH*2,ui.art);
}
struct Controls {
    snow::Panel ui;
    std::map<int,HFONT> fonts;
    DIB surface;
    ~Controls(){freeCache();}
    void freeCache() {
        surface.reset();
        for(auto& p:fonts)if(p.second)DeleteObject(p.second);
        fonts.clear();
        ui.dropCache();
    }
    void resize(HWND h,HMONITOR m,int left=INT_MIN,int top=INT_MIN) {
        MONITORINFO info{};info.cbSize=sizeof info;
        GetMonitorInfoW(m,&info);
        RECT r=info.rcWork;
        int w=r.right-r.left,hgt=r.bottom-r.top;
        float k=std::min({scaleFor(m),(hgt-16.f)/snow::panelH,(w-8.f)/snow::panelW});
        freeCache();
        ui.resize(std::max(.5f,k));
        loadArt(ui);
        if(left==INT_MIN) left=r.left+(w-ui.w)/2;
        if(top==INT_MIN) top=r.top+(hgt-ui.h)/2;
        left=std::clamp(left,int(r.left),std::max(int(r.left),int(r.right-ui.w)));
        top=std::clamp(top,int(r.top),std::max(int(r.top),int(r.bottom-ui.h)));
        SetWindowPos(h,nullptr,left,top,ui.w,ui.h,SWP_NOACTIVATE|SWP_NOZORDER);
        int curve=2; // DWMWCP_ROUND on Windows 11.
        if(FAILED(DwmSetWindowAttribute(h,33,&curve,sizeof(curve)))) {
            auto rgn=CreateRoundRectRgn(0,0,ui.w+1,ui.h+1,int(22*ui.k),int(22*ui.k));
            if(!SetWindowRgn(h,rgn,TRUE)) DeleteObject(rgn);
        }
        InvalidateRect(h,nullptr,FALSE);
    }
    void text(const snow::Label& l) {
        float k=ui.k;
        int height=int(std::round(l.size*k)), key=height*(l.bold?-1:1);
        auto& font=fonts[key];
        if(!font) font=CreateFontW(-height,0,0,0,l.bold?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
            DEFAULT_PITCH|FF_DONTCARE,snow::english?L"Segoe UI":L"Microsoft YaHei UI");
        HGDIOBJ old=SelectObject(surface.dc,font);
        auto string=wide(l.text);
        SetTextColor(surface.dc,RGB(l.color>>16,(l.color>>8)&255,l.color&255));
        int x=int(l.x*k+.5f), y=int(l.y*k+.5f);
        RECT r={l.center?x-2000:x,y-height,x+2000,y+height};
        DrawTextW(surface.dc,string.c_str(),int(string.size()),&r,
                  DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|(l.center?DT_CENTER:DT_LEFT));
        SelectObject(surface.dc,old);
    }
    bool draw(const snow::Settings& settings) {
        if(ui.base.empty() || !surface.create(ui.w,ui.h)) return false;
        bool dirty=ui.dirty;
        if(dirty) {
            ui.layout(settings);
            std::memcpy(surface.canvas.pixels,ui.base.data(),ui.base.size()*4);
        }
        auto banner=surface.canvas;banner.h=ui.banner;
        ui.renderBanner(banner,settings);
        for(auto& l:ui.labels) if(dirty || l.hero) text(l);
        GdiFlush();
        return true;
    }
};
inline std::wstring prefPath() {
    PWSTR path=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path)))return {};
    std::wstring dir(path);CoTaskMemFree(path);
    dir+=L"\\Snowrest";
    if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return {};
    return dir+L"\\preferences-1.1.ini";
}
inline void loadPreferences(snow::Settings& s) {
    snow::english=PRIMARYLANGID(GetUserDefaultUILanguage())!=LANG_CHINESE;
    const auto file=prefPath();if(file.empty()) return;
    const auto get=[&](LPCWSTR key,int fallback) {
        return int(GetPrivateProfileIntW(L"Snow",key,fallback,file.c_str()));
    };
    s.amount=std::clamp(get(L"Amount",snow::defaultAmount),1,100);
    snow::english=get(L"English",int(snow::english))!=0;
    s.ground=get(L"Ground",1)!=0; s.icons=get(L"Icons",1)!=0; s.eco=get(L"Eco",1)!=0;
    s.front=get(L"Front",0)!=0;
    s.blanket=s.ground && get(L"Blanket",0)!=0;
    s.bury=s.icons && get(L"Bury",0)!=0;
    s.pets=unsigned(get(L"Pets",1))&15u;
    s.petSize=std::clamp(get(L"PetSize",1),0,2);
    s.petTop=get(L"PetTop",0)!=0;
}
inline void savePreferences(const snow::Settings& s) {
    auto file=prefPath();if(file.empty()) return;
    const auto set=[&](LPCWSTR key,int value) {
        WritePrivateProfileStringW(L"Snow",key,std::to_wstring(value).c_str(),file.c_str());
    };
    // Ice and broom are session-only. Persistent storm settings are
    // confirmed before scheduling the first frame of a new session.
    set(L"Amount",s.amount);set(L"Ground",s.ground);
    set(L"Icons",s.icons);set(L"Eco",s.eco);
    set(L"Front",s.front);set(L"Blanket",s.blanket);set(L"Bury",s.bury);
    set(L"Pets",int(s.pets));set(L"PetSize",s.petSize);set(L"PetTop",s.petTop);
    set(L"English",snow::english);
}
} // namespace win
