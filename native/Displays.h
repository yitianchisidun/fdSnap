#pragma once
struct Display { RECT area; int dpi; };
Display displays[64]{};
int displayCount=0,borderDpi=96,fullMode=0,wheelDelta=0;
POINT pointerPx{};
bool windowsOnly=false,manualDrag=false;
HWND owners[512]{};
using DpiReader=HRESULT(WINAPI*)(HMONITOR,int,UINT*,UINT*);
BOOL CALLBACK collectDisplay(HMONITOR monitor,HDC,LPRECT area,LPARAM param){
    if(displayCount==64)return FALSE;
    UINT x=96,y=96;
    auto read=(DpiReader)param;
    if(read&&FAILED(read(monitor,0,&x,&y)))x=96;
    RECT r=*area;OffsetRect(&r,-originX,-originY);
    displays[displayCount++]={r,limit(x,96,192)};
    return TRUE;
}
void readDisplays(){
    displayCount=0;
    auto lib=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto read=lib?GetProcAddress(lib,"GetDpiForMonitor"):nullptr;
    EnumDisplayMonitors(nullptr,nullptr,collectDisplay,(LPARAM)read);
    if(lib)FreeLibrary(lib);
}
Display displayFor(POINT p,RECT selection={}){
    Display best={frame.bounds(),96};int largest=-1;
    for(int i=0;i<displayCount;i++){
        auto d=displays[i];RECT hit=d.area;
        if(!IsRectEmpty(&selection)&&!IntersectRect(&hit,&selection,&d.area))continue;
        if(PtInRect(&d.area,p))return d;
        int area=wid(hit)*hgt(hit);if(area>largest){best=d;largest=area;}
    }
    return best;
}
void beginSelection(POINT p){
    pointerPx=p;selected=manualDrag=windowsOnly=false;fullMode=wheelDelta=0;
    region={};borderDpi=displayFor(p).dpi;imageEdit={};
}
// For controls painted into a single HWND, accept a flat, enclosed rectangle
// only when independent samples confirm all four edges. Limit probe distance.
RECT visualElement(POINT p,RECT outer){
    if(outer.left<0||outer.top<0||outer.bottom>frame.h||outer.right>frame.w)return outer;
    if(wid(outer)<40||hgt(outer)<22)return outer;
    auto pixel=[](int x,int y){return frame.pixels[y*frame.w+x];};
    auto similar=[](U a,U b){
        for(int k=0;k<=16;k+=8)if(abs(int((a>>k)&255)-int((b>>k)&255))>5)return false;
        return true;
    };
    const POINT offsets[]={{0,0},{-9,-9},{10,9},{-18,7},{17,-7}};
    for(auto o:offsets){
        int x=p.x+o.x,y=p.y+o.y;
        if(x<=outer.left||y<=outer.top||x>=outer.right-1||y>=outer.bottom-1)continue;
        U bg=pixel(x,y);
        if(!similar(bg,pixel(x-1,y))||!similar(bg,pixel(x,y+1)))continue;
        // Find a second vertical probe near the left padding. A label may
        // intersect every probe close to the cursor on a text-heavy card.
        int left=x;
        while(left>outer.left&&x-left<1440&&similar(bg,pixel(left-1,y)))--left;
        if(left>outer.left&&left+7<x)x=left+6;
        int t=y,b=y,l=x,r=x;
        while(t>outer.top&&y-t<720&&similar(bg,pixel(x,t-1)))--t;
        while(b<outer.bottom&&b-y<720&&similar(bg,pixel(x,b)))++b;
        if(t<=outer.top||b>=outer.bottom||b-t<18||p.y<t||p.y>=b)continue;
        // Probe the padding to avoid a line of text intervening.
        int line=t+lo(6,(b-t)/5);
        if(!similar(bg,pixel(x,line)))continue;
        while(l>outer.left&&x-l<1440&&similar(bg,pixel(l-1,line)))--l;
        while(r<outer.right&&r-x<1440&&similar(bg,pixel(r,line)))++r;
        if(l<=outer.left||r>=outer.right||r-l<28||p.x<l||p.x>=r)continue;
        int edges[4]{};
        for(int i=1;i<=7;i++){
            int u=l+(r-l)*i/8,v=t+(b-t)*i/8;
            edges[0]+=similar(bg,pixel(u,t+2))&&!similar(bg,pixel(u,t-1));
            edges[1]+=similar(bg,pixel(u,b-3))&&!similar(bg,pixel(u,b));
            edges[2]+=similar(bg,pixel(l+2,v))&&!similar(bg,pixel(l-1,v));
            edges[3]+=similar(bg,pixel(r-3,v))&&!similar(bg,pixel(r,v));
        }
        if(edges[0]>=6&&edges[1]>=6&&edges[2]>=6&&edges[3]>=6)return {l,t,r,b};
    }
    return outer;
}
RECT elementAt(HWND root,POINT p,RECT rootArea){
    // Descend only through the original window. The overlay owns WindowFromPoint.
    for(int depth=0;root&&depth<16;depth++){
        POINT client={originX+p.x,originY+p.y};
        if(!ScreenToClient(root,&client))break;
        HWND child=ChildWindowFromPointEx(root,client,CWP_SKIPINVISIBLE|CWP_SKIPTRANSPARENT);
        if(!child||child==root)break;
        RECT r,hit;
        if(!GetWindowRect(child,&r))break;
        OffsetRect(&r,-originX,-originY);
        if(!IntersectRect(&hit,&r,&rootArea)||!PtInRect(&hit,p)||wid(hit)<8||hgt(hit)<8)break;
        rootArea=hit;root=child;
    }
    return visualElement(p,rootArea);
}
void freeText();
void selectAllCandidate(){
    if(changed||dragKind||saving||editor)return;
    hidePanel();freeText();selected=false;tool=Move;hover=-1;imageEdit={};
    auto display=displayFor(pointerPx);borderDpi=display.dpi;
    fullMode=fullMode==1&&displayCount>1?2:1;
    region=fullMode==2?frame.bounds():display.area;
    InvalidateRect(screen,nullptr,FALSE);
}
