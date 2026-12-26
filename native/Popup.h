#pragma once
// Share the menu surface while retaining the native modal loop, keyboard
// navigation, cancellation, command IDs and accessibility strings.
namespace Popup {
struct Row {WCHAR label[112]{};bool checked=false;};
struct Skin {Row rows[32];int count=0,dpi=96;bool clear=false;};
Skin* active=nullptr;
bool allowed(){
    HIGHCONTRASTW hc{sizeof hc};
    return !GetSystemMetrics(SM_REMOTESESSION)&&
        !(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON));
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
            RECT r{4,1,w-4,h-1};SetDCBrushColor(face.dc,RGB(225,225,231));
            FillRect(face.dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        }
    }
    if(selected&&clear&&!testing&&(GetKeyState(VK_LBUTTON)<0||GetKeyState(VK_RBUTTON)<0)){
        Liquid::Flow flow;flow.follow(w*.5f,h*.5f,w-10*k,h-3*k,k,.48f);flow.apply(face.dc);
    }
    WCHAR title[112]{};StringCchCopyW(title,112,row.label);
    WCHAR* shortcut=wcschr(title,L'\t');
    if(shortcut)*shortcut++=0;
    int left=MulDiv(31,dpi,96),right=w-MulDiv(19,dpi,96);
    int size=MulDiv(14,dpi,96);
    if(shortcut)typeLayer.add({right-MulDiv(135,dpi,96),0,right,h},shortcut,size,0x5d5e67,false,DT_RIGHT);
    typeLayer.add({left,0,shortcut?right-MulDiv(125,dpi,96):right,h},title,size,0x202024,row.checked);
    typeLayer.flush(face.dc,face.bounds());
    if(row.checked){
        Graphics g(face.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen ink(Color(44,55,70),1.65f*k);ink.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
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
        p->itemWidth=MulDiv(306,active->dpi,96);p->itemHeight=MulDiv(34,active->dpi,96);return true;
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
        auto dpi=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
        if(dpi)skin.dpi=limit((int)dpi(owner),96,240);
        for(int i=0;i<skin.count;i++){
            auto& row=skin.rows[i];MENUITEMINFOW mi{sizeof mi};
            mi.fMask=MIIM_STRING|MIIM_STATE|MIIM_FTYPE;
            mi.dwTypeData=row.label;mi.cch=111;
            if(!GetMenuItemInfoW(menu,i,TRUE,&mi)||!mi.cch||(mi.fType&MFT_SEPARATOR))continue;
            row.checked=(mi.fState&MFS_CHECKED)!=0;
            mi.fMask=MIIM_FTYPE|MIIM_DATA;mi.fType|=MFT_OWNERDRAW;mi.dwItemData=tag+i;
            SetMenuItemInfoW(menu,i,TRUE,&mi);
        }
        active=&skin;
    }
    int value=TrackPopupMenu(menu,flags,x,y,0,owner,nullptr);
    active=previous;return value;
}
}
