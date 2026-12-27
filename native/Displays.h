#pragma once
struct Display { RECT area; int dpi; };
Display displays[64]{};
int displayCount=0,borderDpi=96,fullMode=0,wheelDelta=0;
POINT pointerPx{};
bool windowsOnly=false,explicitScope=false,manualDrag=false;
// Root first. Give the wheel a stable path rather than probing a new target
// at every notch. A control can have many host HWNDs with the same bounds.
struct SnapPath{
    RECT level[24]{};
    POINT anchor{};
    int count=0,at=0,delta=0;
    int paragraph=-1,line=-1;
    bool frozen=false,compact=false;
    void add(RECT r){
        if(count>=int(ARRAYSIZE(level))||IsRectEmpty(&r))return;
        if(count){
            RECT last=level[count-1];
            if(wid(last)-wid(r)<=4&&hgt(last)-hgt(r)<=4)return;
        }
        level[count++]=r;
    }
    bool retains(POINT p)const{
        if(!count||!PtInRect(level+at,p))return false;
        // Keep an explicitly chosen compact object until its boundary.
        // A large pane must still let the pointer discover nearby children.
        if(frozen&&at>0&&wid(level[at])<=MulDiv(380,borderDpi,96)&&
           hgt(level[at])<=MulDiv(88,borderDpi,96))return true;
        int margin=MulDiv(frozen?24:6,borderDpi,96);
        return abs(anchor.x-p.x)<=margin&&abs(anchor.y-p.y)<=margin;
    }
} pathUnderMouse;
bool bypassPressed=false,shortcutHeld=false;
void resetPreview(){
    pathUnderMouse={};bypassPressed=shortcutHeld=false;
}
bool launchUsesBypass(UINT chord){
    UINT key=Keys::items[Keys::Bypass].value;
    if(!key||!chord)return false;
    UINT mod=key==VK_MENU?MOD_ALT:key==VK_CONTROL?MOD_CONTROL:key==VK_SHIFT?MOD_SHIFT:0;
    return key==(chord&255)||((chord>>8)&mod)!=0;
}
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
// Session-only geometry. Never retain frame pixels, annotations or OCR.
constexpr int recalledRegion=3;
struct RegionMemory {
    RECT rect{},desktop{};
    POINT origin{};
    Display layout[ARRAYSIZE(displays)]{};
    int count=0;
    void record(){
        if(!selected||displayCount<=0||displayCount>=int(ARRAYSIZE(displays))||
           !frame.dc||wid(region)<4||hgt(region)<4)return;
        RECT bounds=frame.bounds(),clipped{};
        if(!IntersectRect(&clipped,&region,&bounds)||!EqualRect(&clipped,&region))return;
        rect=region;desktop=bounds;origin={originX,originY};count=displayCount;
        CopyMemory(layout,displays,count*sizeof(Display));
    }
    bool fits()const{
        RECT bounds=frame.bounds();
        if(!count||count!=displayCount||!EqualRect(&bounds,&desktop)||
           originX!=origin.x||originY!=origin.y)return false;
        for(int i=0;i<count;i++){
            if(layout[i].dpi!=displays[i].dpi||!EqualRect(&layout[i].area,&displays[i].area))return false;
        }
        return true;
    }
} lastArea;
void beginSelection(POINT p,UINT launchChord=0){
    resetPreview();
    // The hotkey is delivered before the overlay takes focus. Its modifier
    // can still be down or its key-up can belong to the previous window.
    shortcutHeld=launchUsesBypass(launchChord);
    pointerPx=p;selected=manualDrag=false;explicitScope=windowsOnly=false;fullMode=wheelDelta=0;
    region={};borderDpi=displayFor(p).dpi;imageEdit={};
}
// In a custom-drawn view, sample changes between neighbours rather than
// comparing every pixel against the cursor colour. A gradient has a small
// local slope. A boundary must recur at independent points on all four sides.
struct EdgeProbe {
    RECT clip;
    int budget=36000;
    int px(int n)const{return MulDiv(n,borderDpi,96);}
    static bool edge(U a,U b){
        if(!((a^b)&0xffffff))return false;
        return abs(int(a&255)-int(b&255))>3||
               abs(int(a>>8&255)-int(b>>8&255))>3||
               abs(int(a>>16&255)-int(b>>16&255))>3;
    }
    int reach(int x,int y,int dir,bool vertical){
        int pos=vertical?y:x;
        int end=dir<0?(vertical?clip.top:clip.left):(vertical?clip.bottom:clip.right)-1;
        int count=lo(abs(end-pos),lo(budget,vertical?800:1560));
        const U* at=frame.pixels+y*frame.w+x;
        int step=vertical?dir*frame.w:dir;
        while(count-->0){
            --budget;
            if(edge(at[0],at[step]))return pos;
            pos+=dir;at+=step;
        }
        return -1;
    }
    bool supported(int x,int y,int stride)const{
        const U* a=frame.pixels+y*frame.w+x;
        // The first partially covered pixel of a curved edge can be one
        // or two pixels outside the solid interior at high DPI.
        if(edge(a[0],a[-stride])&&!edge(a[0],a[stride]))return true;
        return edge(a[0],a[stride])&&!edge(a[stride],a[stride*2]);
    }
    bool verify(int l,int t,int r,int b)const{
        if(l<=clip.left||r>=clip.right-1||t<=clip.top||b>=clip.bottom-1)return false;
        int scores[4]{};
        for(int i=1;i<=9;i++){
            int u=l+(r-l)*i/10,v=t+(b-t)*i/10;
            scores[0]+=supported(u,t,frame.w);scores[1]+=supported(u,b,-frame.w);
            scores[2]+=supported(l,v,1);scores[3]+=supported(r,v,-1);
        }
        // The straight section of a pill can be only a few pixels tall.
        int side=(r-l>2*(b-t))?2:5;
        return scores[0]>=6&&scores[1]>=6&&scores[2]>=side&&scores[3]>=side;
    }
    RECT find(POINT p){
        int offsets[]={0,-13,14,-28,29,-42,43,-57,58,-76,77,-107,108};
        int clearColumns=0;
        for(int dip:offsets){
            int x=p.x+px(dip);
            if(x<=clip.left||x>=clip.right-1||budget<=0)continue;
            int t=reach(x,p.y,-1,true),b=reach(x,p.y,1,true);
            if(t<0&&b<0&&++clearColumns>=3)break;
            if(t<0||b-t<hi(15,px(13)))continue;
            int inset=limit((b-t)/6,3,px(8)),mid=(b+t)/2;
            int lines[]={t+inset,b-inset,mid};
            for(int y:lines){
                int l=reach(x,y,-1,false),r=reach(x,y,1,false);
                if(l<0||r-l<hi(22,px(20))||l>p.x||r<p.x)continue;
                if(y!=mid){
                    // A rounded corner shortens the padding scan. Find its
                    // tangent without crossing a label in the middle.
                    int a=reach(l+1,mid,-1,false),z=reach(r-1,mid,1,false);
                    if(a>=0&&a<=l&&l-a<=inset*4)l=a;
                    if(z>=r&&z-r<=inset*4)r=z;
                }
                if(budget>0&&verify(l,t,r,b))return {l,t,r+1,b+1};
            }
        }
        return clip;
    }
};
// For controls painted into a single HWND, accept a flat, enclosed rectangle
// only when independent samples confirm all four edges. Limit probe distance.
RECT visualElement(POINT p,RECT outer){
    if(!frame.pixels||!PtInRect(&outer,p)||outer.left<0||outer.top<0||outer.bottom>frame.h||outer.right>frame.w)return outer;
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
        if(edges[0]>=6&&edges[1]>=6&&edges[2]>=6&&edges[3]>=6){
            // A strip of a gradual ramp can fall inside the old tolerance.
            // Reject strips whose apparent top and bottom are not edges.
            int mid=l+(r-l)/2;
            if(!EdgeProbe::edge(pixel(mid,t),pixel(mid,t-1))&&
               !EdgeProbe::edge(pixel(mid,b-1),pixel(mid,b)))continue;
            return {l,t,r,b};
        }
    }
    return EdgeProbe{outer}.find(p);
}
RECT elementAt(HWND root,POINT p,RECT rootArea,SnapPath* path=nullptr){
    if(path)path->add(rootArea);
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
        if(path)path->add(rootArea);
    }
    // The point probe can land directly on a painted button. Inspect its
    // padding for an enclosing card, keeping only strictly nested boxes.
    RECT inner=visualElement(p,rootArea);
    if(!path||EqualRect(&inner,&rootArea))return inner;
    // An offset on a label can first find the row behind the button.
    // Check the enclosed area before promoting the row to the default.
    if(hgt(inner)>MulDiv(52,borderDpi,96)||wid(inner)>MulDiv(380,borderDpi,96)){
        RECT deep=EdgeProbe{inner}.find(p);
        if(!EqualRect(&deep,&inner))inner=deep;
    }
    RECT chain[4]={inner};int count=1;
    while(count<4){
        RECT a=chain[count-1];
        POINT outside[]={{a.left-5,p.y},{a.right+4,p.y},{p.x,a.top-5},{p.x,a.bottom+4}};
        RECT parent=rootArea;
        for(auto q:outside){
            if(!PtInRect(&rootArea,q))continue;
            RECT r=visualElement(q,rootArea);
            if(r.left<=a.left&&r.top<=a.top&&r.right>=a.right&&r.bottom>=a.bottom&&
               (wid(r)>wid(a)+4||hgt(r)>hgt(a)+4)&&!EqualRect(&r,&rootArea)){
                parent=r;break;
            }
        }
        if(EqualRect(&parent,&rootArea))break;
        chain[count++]=parent;
    }
    while(count)path->add(chain[--count]);
    return inner;
}
#include "TextSnap.h"
void freeText();
void selectAllCandidate(){
    if(changed||dragKind||saving||editor)return;
    resetPreview();hidePanel();freeText();selected=false;tool=Move;hover=-1;imageEdit={};
    auto display=displayFor(pointerPx);borderDpi=display.dpi;
    fullMode=fullMode==1&&displayCount>1?2:1;
    region=fullMode==2?frame.bounds():display.area;
    InvalidateRect(screen,nullptr,FALSE);
}
