#pragma once
// The shell owns the displayed copy. Keep one reusable normal and badged
// icon, only rebuilding when the notification area's pixel size changes.
namespace TrayIcon {
HICON marked=nullptr,owned=nullptr;
int extent=0;
HICON compose(HICON base,int n){
    if(!base||n<12||n>128)return nullptr;
    Surface tile;
    if(!tile.create(n,n))return nullptr;
    ZeroMemory(tile.pixels,n*n*4);
    if(!DrawIconEx(tile.dc,0,0,base,n,n,0,nullptr,DI_NORMAL)){tile.clear();return nullptr;}
    GdiFlush();
    // A transparent moat uses the actual taskbar color in both themes.
    float radius=n*.176f,c=n*.201f,gap=fmaxf(1.f,n*.055f);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        float u=x+.5f-(n-c),v=y+.5f-c,d=sqrtf(u*u+v*v);
        if(d>=radius+gap+.5f)continue;
        int keep=limit(int((d-radius-gap+.5f)*255+.5f),0,255);
        int red=limit(int((radius+.5f-d)*255+.5f),0,255);
        U& pixel=tile.pixels[y*n+x];
        auto part=[&](int shift,int value){return ((((pixel>>shift)&255)*keep+value*red+127)/255)<<shift;};
        pixel=part(24,255)|part(16,252)|part(8,63)|part(0,65);
    }
    BYTE bits[2048]{};
    HBITMAP mask=CreateBitmap(n,n,1,1,bits);
    HICON result=nullptr;
    if(mask){
        SelectObject(tile.dc,tile.prev);tile.prev=nullptr;
        ICONINFO info{TRUE,0,0,mask,tile.bmp};result=CreateIconIndirect(&info);
        DeleteObject(mask);
    }
    tile.clear();return result;
}
int size(){
    HWND shell=FindWindowW(L"Shell_TrayWnd",nullptr);
    auto dpi=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
    auto metric=(int(WINAPI*)(int,UINT))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetSystemMetricsForDpi");
    UINT scale=shell&&dpi?dpi(shell):0;
    return limit(scale&&metric?metric(SM_CXSMICON,scale):GetSystemMetrics(SM_CXSMICON),16,128);
}
void release(){
    if(marked)DestroyIcon(marked);
    if(owned)DestroyIcon(owned);
    marked=owned=nullptr;extent=0;
}
void load(){
    int n=size();if(n==extent)return;
    release();extent=n;
    owned=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,n,n,LR_DEFAULTCOLOR);
    normalIcon=owned?owned:LoadIconW(instance,MAKEINTRESOURCEW(1));
}
HICON get(bool unread){
    if(!unread)return normalIcon;
    if(!marked)marked=compose(normalIcon,extent);
    return marked?marked:normalIcon;
}
}
void updateTray(){
    if(testing||!tray.hWnd)return;
    TrayIcon::load();
    bool unread=Online::unread()&&!recording&&!Delay::deadline;
    tray.hIcon=recording&&recIcon?recIcon:TrayIcon::get(unread);
    if(unread){
        WCHAR v[24];Online::versionText(Online::offered,v);
        StringCchPrintfW(tray.szTip,128,L"fdSnap %s 可用 · 右键查看更新",v);
    }else if(!Delay::deadline||recording)
        StringCchCopyW(tray.szTip,128,recording?(movie.paused?L"fdSnap  已暂停 · 单击结束":L"fdSnap  录制中 · 单击结束"):L"fdSnap");
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
