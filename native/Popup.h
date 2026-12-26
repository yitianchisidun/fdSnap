#pragma once
// Share the menu surface while retaining the native modal loop, keyboard
// navigation, cancellation, command IDs and accessibility strings.
namespace Popup {
struct Row {WCHAR label[112]{};bool checked=false;int accel=0;};
struct Skin {Row rows[32];int count=0,dpi=96,width=156,height=28;bool clear=false,checks=false;};
Skin* active=nullptr;
bool allowed(){
    HIGHCONTRASTW hc{sizeof hc};
    return !GetSystemMetrics(SM_REMOTESESSION)&&
        !(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON));
}
int dpiAt(POINT point,HWND owner){
    UINT x=0,y=0;
    auto lib=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto read=lib?(DpiReader)GetProcAddress(lib,"GetDpiForMonitor"):nullptr;
    if(read&&FAILED(read(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),0,&x,&y)))x=0;
    if(lib)FreeLibrary(lib);
    auto fallback=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
    return limit(x?x:fallback?fallback(owner):96,96,384);
}
void measure(Skin& skin){
    auto px=[&](int v){return MulDiv(v,skin.dpi,96);};
    IDWriteTextFormat* format=nullptr;
    if(typeLayer.prepare())typeLayer.writer->CreateTextFormat(typeLayer.local?L"fd Sans":L"Microsoft YaHei UI",
        typeLayer.local,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
        float(px(13)),L"zh-CN",&format);
    auto extent=[&](LPCWSTR text,int n){
        if(!n)return 0;
        int width=n*px(13);
        IDWriteTextLayout* layout=nullptr;
        if(format&&SUCCEEDED(typeLayer.writer->CreateTextLayout(text,n,format,4096,128,&layout))){
            DWRITE_TEXT_METRICS info{};
            if(SUCCEEDED(layout->GetMetrics(&info)))width=int(ceilf(info.widthIncludingTrailingWhitespace));
            layout->Release();
        }
        return width;
    };
    int body=0;
    for(int i=0;i<skin.count;i++){
        Row& row=skin.rows[i];auto tab=wcschr(row.label,L'\t');
        row.accel=tab?extent(tab+1,lstrlenW(tab+1)):0;
        int width=extent(row.label,tab?int(tab-row.label):lstrlenW(row.label));
        body=hi(body,width+(row.accel?row.accel+px(20):0));
        skin.checks|=row.checked;
    }
    if(format)format->Release();
    skin.width=limit(body+px(skin.checks?46:30),px(148),px(410));
    skin.height=px(28);
}
void background(Surface& s,int top,int height,bool clear){
    for(int y=0;y<s.h;y++){
        int v=MulDiv(y+top,256,hi(1,height));
        for(int x=0;x<s.w;x++){
            int u=x*256/s.w;
            int reflected=limit(255-abs(v+u/3-125)*2,0,255);
            U body=blend(0xf8f8f9,0xdcdfe7,reflected/2);
            s.pixels[y*s.w+x]=clear?blend(body,0xffffff,limit(abs(u-v)/3,0,76)):0xf6f6f8;
        }
    }
}
void paint(HDC dest,RECT rect,const Row& row,int dpi,bool selected,bool clear,int pos,int count){
    Surface face;
    if(!face.create(wid(rect),hgt(rect)))return;
    int w=face.w,h=face.h;
    float k=dpi/96.f;
    background(face,h*pos,h*count,clear);
    if(selected){
        if(clear)Liquid::lens(face.dc,w*.5f,h*.5f,w-10*k,h-3*k,13*k,k,Liquid::Selection,.35f);
        else{
            RECT r{4,1,w-4,h-1};SetDCBrushColor(face.dc,Theme::brush(Theme::tint(0xe1e1e7,42)));
            FillRect(face.dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        }
    }
    if(selected&&clear&&!testing&&(GetKeyState(VK_LBUTTON)<0||GetKeyState(VK_RBUTTON)<0)){
        Liquid::Flow flow;flow.follow(w*.5f,h*.5f,w-10*k,h-3*k,k,.48f);flow.apply(face.dc);
    }
    WCHAR title[112]{};StringCchCopyW(title,112,row.label);
    WCHAR* shortcut=wcschr(title,L'\t');
    if(shortcut)*shortcut++=0;
    int left=MulDiv((row.checked||(active&&active->checks))?27:13,dpi,96),right=w-MulDiv(13,dpi,96);
    int size=MulDiv(13,dpi,96);
    int stop=right-(row.accel?row.accel+MulDiv(2,dpi,96):MulDiv(89,dpi,96));
    if(shortcut)typeLayer.add({stop,0,right,h},shortcut,size,0x5d5e67,false,DT_RIGHT);
    typeLayer.add({left,0,shortcut?stop-MulDiv(12,dpi,96):right,h},title,size,selected||row.checked?Theme::ink(0x202024):0x202024,row.checked);
    typeLayer.flush(face.dc,face.bounds());
    if(row.checked){
        Graphics g(face.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen ink(Theme::paint(Theme::ink(0x2c3746)),1.65f*k);ink.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&ink,13*k,h*.5f,16*k,h*.5f+3*k);g.DrawLine(&ink,16*k,h*.5f+3*k,22*k,h*.5f-4*k);
    }
    BitBlt(dest,rect.left,rect.top,w,h,face.dc,0,0,SRCCOPY);face.clear();
}
constexpr ULONG_PTR tag=0x46441000;
bool handle(UINT msg,LPARAM arg){
    if(!active||!arg)return false;
    if(msg==WM_MEASUREITEM){
        auto p=(MEASUREITEMSTRUCT*)arg;
        if(p->CtlType!=ODT_MENU||p->itemData-tag>=ULONG_PTR(active->count))return false;
        p->itemWidth=active->width;p->itemHeight=active->height;return true;
    }
    if(msg==WM_DRAWITEM){
        auto p=(DRAWITEMSTRUCT*)arg;
        if(p->CtlType!=ODT_MENU||p->itemData-tag>=ULONG_PTR(active->count))return false;
        int id=int(p->itemData-tag);
        paint(p->hDC,p->rcItem,active->rows[id],active->dpi,(p->itemState&ODS_SELECTED)!=0,active->clear,id,active->count);
        return true;
    }
    return false;
}
int show(HMENU menu,UINT flags,int x,int y,HWND owner){
    Skin skin;skin.count=GetMenuItemCount(menu);
    auto previous=active;
    if(skin.count>0&&skin.count<=32&&allowed()){
        skin.clear=glass;
        skin.dpi=dpiAt({x,y},owner);
        for(int i=0;i<skin.count;i++){
            auto& row=skin.rows[i];MENUITEMINFOW mi{sizeof mi};
            mi.fMask=MIIM_STRING|MIIM_STATE|MIIM_FTYPE;
            mi.dwTypeData=row.label;mi.cch=111;
            if(!GetMenuItemInfoW(menu,i,TRUE,&mi)||!mi.cch||(mi.fType&MFT_SEPARATOR))continue;
            row.checked=(mi.fState&MFS_CHECKED)!=0;
            mi.fMask=MIIM_FTYPE|MIIM_DATA;mi.fType|=MFT_OWNERDRAW;mi.dwItemData=tag+i;
            SetMenuItemInfoW(menu,i,TRUE,&mi);
        }
        measure(skin);active=&skin;
    }
    int value=TrackPopupMenu(menu,flags,x,y,0,owner,nullptr);
    active=previous;return value;
}
}
