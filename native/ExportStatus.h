#pragma once
// Only the shell transmits light. Preview pixels and dark text stay opaque.
// Pass freshly drawn rows only, never premultiply the same row twice.
namespace FloatingPanel {
// Keep only the four small patches underneath an inset preview. Movie
// frames reuse the original shell, so the edge never accumulates old pixels.
template<int maxRadius> struct InsetCorners {
    struct Patch { BYTE x,y; WORD weight; U shell[4]; };
    Patch patches[maxRadius*maxRadius];
    int count=0,left=0,top=0,right=0,bottom=0;
    void remember(const Surface& s,RECT box,int dpi,int inset,bool layered){
        count=0;
        int w=wid(box),h=hgt(box);
        if(w<4||h<4||box.left<0||box.top<0||box.right>s.w||box.bottom>s.h)return;
        int r=lo(lo(w,h)/4,lo(maxRadius,MulDiv(MenuStyle::radius-inset,dpi,96)));
        right=box.right-1;bottom=(box.bottom-1)*s.w;
        left=box.left;top=box.top*s.w;
        GdiFlush();
        for(int y=0;y<r;y++)for(int x=0;x<r;x++){
            float u=r-x-.5f,v=r-y-.5f;
            float a=Liquid::unit(r+.5f-sqrtf(u*u+v*v));
            if(a>=1)continue;
            auto& p=patches[count++];
            p.x=BYTE(x);p.y=BYTE(y);p.weight=WORD(a*256+.5f);
            U opaque=layered?0:0xff000000u;
            p.shell[0]=s.pixels[top+y*s.w+left+x]|opaque;
            p.shell[1]=s.pixels[top+y*s.w+right-x]|opaque;
            p.shell[2]=s.pixels[bottom-y*s.w+left+x]|opaque;
            p.shell[3]=s.pixels[bottom-y*s.w+right-x]|opaque;
        }
    }
    void apply(Surface& s)const{
        // Both inputs are premultiplied. The new image itself is opaque.
        for(int i=0;i<count;i++){
            auto& p=patches[i];int dy=p.y*s.w;
            int l=left+p.x,t=top+dy,r=right-p.x,b=bottom-dy;
            auto cover=[&](int offset,U shell){
                auto& pixel=s.pixels[offset];
                int alpha=((shell>>24)*(256-p.weight)+255*p.weight+128)>>8;
                pixel=blend(shell,pixel,p.weight)|(U(alpha)<<24);
            };
            cover(t+l,p.shell[0]);cover(t+r,p.shell[1]);
            cover(b+l,p.shell[2]);cover(b+r,p.shell[3]);
        }
    }
};
void mask(Surface& s,int dpi,bool clear,int first=0){
    GdiFlush();
    float r=MenuStyle::radius*dpi/96.f;
    for(int y=first;y<s.h;y++)for(int x=0;x<s.w;x++){
        U& c=s.pixels[y*s.w+x];
        int a=clear?MenuStyle::shellAlpha(c):255;
        float u=r-lo(x,s.w-1-x)-.5f,v=r-lo(y,s.h-1-y)-.5f;
        if(u>0&&v>0)a=int(a*Liquid::unit(r+.5f-sqrtf(u*u+v*v))+.5f);
        c=a==255?c|0xff000000u:(U(a)<<24)|blend(0,c,a);
    }
}
bool present(HWND w,Surface& s){
    BLENDFUNCTION mix{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    SIZE size{s.w,s.h};POINT pt{};
    return UpdateLayeredWindow(w,nullptr,nullptr,&size,s.dc,&pt,0,&mix,ULW_ALPHA)!=FALSE;
}
}
namespace ExportStatus {
HWND panel=nullptr;
Surface face;
volatile LONG percent=-1;
int dpi=96;
ULONGLONG start=0;
LPCWSTR caption=nullptr;
bool done=false,clear=false,motion=true;
int px(int n){return MulDiv(n,dpi,96);}
void close(){
    if(panel){KillTimer(panel,1);DestroyWindow(panel);panel=nullptr;}
    face.clear();
}
void paint(ULONGLONG elapsed){
    Popup::background(face,0,face.h,clear);
    if(clear)Popup::rim(face,0,dpi);
    int value=done?100:int(InterlockedCompareExchange(&percent,0,0));
    WCHAR counter[40];
    if(value>=0)StringCchPrintfW(counter,40,L"%d%%",value);
    else StringCchPrintfW(counter,40,L"%02llu:%02llu",elapsed/60000,elapsed/1000%60);
    typeLayer.add({px(16),px(5),px(184),px(37)},done?L"已保存":caption,px(14),MenuStyle::ink,true);
    typeLayer.add({px(185),px(5),face.w-px(16),px(37)},counter,px(13),MenuStyle::secondary,false,DT_RIGHT);
    typeLayer.flush(face.dc,face.bounds());
    Graphics g(face.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    float left=px(18),width=face.w-2*left,y=px(43),thick=dpi/24.f;
    Pen track(Color(211,213,218),thick),progress(Theme::paint(Theme::primary(0x454a53)),thick);
    track.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    progress.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    g.DrawLine(&track,left,y,left+width,y);
    if(value>=0){
        if(value)g.DrawLine(&progress,left,y,left+width*value/100.f,y);
    }else if(motion){
        float x=left+width*.35f*(1-cosf(float(elapsed%1600)*.003927f));
        g.DrawLine(&progress,x,y,x+width*.30f,y);
    }else for(int i=0;i<11;i++)g.DrawLine(&progress,left+i*width/11,y,left+(i+.55f)*width/11,y);
}
void tick(){
    auto now=GetTickCount64();
    if(!done&&now-start<200)return;
    paint(now-start);FloatingPanel::mask(face,dpi,clear);
    if(!FloatingPanel::present(panel,face)){close();return;}
    if(!IsWindowVisible(panel))ShowWindow(panel,SW_SHOWNOACTIVATE);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_NCHITTEST)return HTTRANSPARENT;
    if(m==WM_TIMER){
        if(done)close();else tick();
        return 0;
    }
    if(m==WM_CLOSE){close();return 0;}
    return DefWindowProcW(w,m,wp,lp);
}
void begin(LPCWSTR label){
    close();InterlockedExchange(&percent,-1);done=false;caption=label;start=GetTickCount64();
    POINT pt{};GetCursorPos(&pt);MONITORINFO mi{sizeof mi};
    if(!GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi))return;
    dpi=Popup::dpiAt(pt,host);clear=glass&&Popup::allowed();
    BOOL animate=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);motion=animate!=FALSE;
    WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=proc;cls.lpszClassName=L"fdSnap.ExportProgress";
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    if(!face.create(px(260),px(60)))return;
    panel=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TRANSPARENT,
        cls.lpszClassName,label,WS_POPUP,mi.rcWork.right-px(18)-face.w,mi.rcWork.bottom-px(18)-face.h,
        face.w,face.h,nullptr,nullptr,instance,nullptr);
    if(!panel||!SetTimer(panel,1,motion?40:200,nullptr))close();
}
void finish(bool ok){
    if(!ok||!panel||!IsWindowVisible(panel)){close();return;}
    done=true;KillTimer(panel,1);tick();
    if(panel&&!SetTimer(panel,1,900,nullptr))close();
}
}
