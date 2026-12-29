#pragma once
// All coordinates are physical desktop pixels. A border is four small
// click-through windows outside the source, never a screen-sized overlay.
namespace CaptureEdge {
bool excluded(HWND w){
    DWORD mode=0;
    return GetWindowDisplayAffinity(w,&mode)&&mode==0x11;
}
bool excludeWindow(HWND w){
    // Earlier builds map 0x11 to a black rectangle. Never place a preview
    // inside the source unless the compositor confirms real exclusion.
    OSVERSIONINFOW info{sizeof info};
    auto version=(LONG(WINAPI*)(OSVERSIONINFOW*))GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");
    BOOL active=FALSE;
    return version&&version(&info)==0&&info.dwBuildNumber>=19041&&
           SUCCEEDED(DwmIsCompositionEnabled(&active))&&active&&
           SetWindowDisplayAffinity(w,0x11)&&excluded(w);
}
struct Outline {
    HWND strips[4]{};
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
        if(m==WM_NCHITTEST)return HTTRANSPARENT;
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_PAINT){
            PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);
            SetDCBrushColor(dc,COLORREF(GetWindowLongPtrW(w,GWLP_USERDATA)));
            FillRect(dc,&ps.rcPaint,(HBRUSH)GetStockObject(DC_BRUSH));
            EndPaint(w,&ps);return 0;
        }
        return DefWindowProcW(w,m,wp,lp);
    }
    void close(){
        for(auto& w:strips){if(w)DestroyWindow(w);w=nullptr;}
    }
    void tint(COLORREF color){
        for(auto w:strips)if(w){
            SetWindowLongPtrW(w,GWLP_USERDATA,color);InvalidateRect(w,nullptr,FALSE);
        }
    }
    void show(RECT a,RECT monitor,int dpi,COLORREF color){
        close();
        if(testing)return;
        WNDCLASSW cls{};cls.hInstance=instance;cls.lpszClassName=L"fdSnap.CaptureEdge";cls.lpfnWndProc=proc;
        if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
        int n=hi(2,MulDiv(2,dpi,96));
        RECT sides[]={{a.left-n,a.top-n,a.right+n,a.top},{a.left-n,a.bottom,a.right+n,a.bottom+n},
                      {a.left-n,a.top,a.left,a.bottom},{a.right,a.top,a.right+n,a.bottom}};
        for(int i=0;i<4;i++){
            RECT r{},actual{},hit{};
            if(!IntersectRect(&r,&monitor,&sides[i]))continue;
            HWND w=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT,
                     cls.lpszClassName,L"",WS_POPUP,r.left,r.top,wid(r),hgt(r),nullptr,nullptr,instance,nullptr);
            if(!w)continue;
            if(!GetWindowRect(w,&actual)||IntersectRect(&hit,&a,&actual)||!SetLayeredWindowAttributes(w,0,218,LWA_ALPHA)){
                DestroyWindow(w);continue;
            }
            strips[i]=w;SetWindowLongPtrW(w,GWLP_USERDATA,color);ShowWindow(w,SW_SHOWNOACTIVATE);
        }
    }
};
}
namespace MoviePreview {
constexpr UINT ready=WM_APP+0x50,held=WM_APP+0x51;
constexpr int W=228,H=128;
CaptureEdge::Outline edge;
HWND view=nullptr;
Surface face,stripBase;
FloatingPanel::InsetCorners<16> pictureCorners;
bool clear=false,draining=false;
int dpi=96,hot=0,pressed=0;
bool pauseOnly=false,excluded=false,layered=false;
bool present(){
    if(layered)return FloatingPanel::present(view,face);
    InvalidateRect(view,nullptr,FALSE);return true;
}
int lastSecond=-1;
RECT picture{},buttons[2]{};
int px(int d){return MulDiv(d,dpi,96);}
RECT place(RECT area,RECT work,int w,int h,int gap){
    if(w+2*gap>wid(work)||h+2*gap>hgt(work))return {};
    int x=limit(area.right-w,work.left+gap,work.right-w-gap);
    int y=limit(area.top,work.top+gap,work.bottom-h-gap);
    POINT pos[]={{area.right+gap,y},{area.left-gap-w,y},{x,area.bottom+gap},{x,area.top-gap-h}};
    for(auto p:pos){
        RECT box{p.x,p.y,p.x+w,p.y+h},hit{};
        if(box.left>=work.left&&box.top>=work.top&&box.right<=work.right&&box.bottom<=work.bottom&&
           !IntersectRect(&hit,&area,&box))return box;
    }
    return {};
}
// Exactly one mailbox shared with the encoder. It never waits on a paint
// and never hands a full-size frame pointer to the UI thread.
struct Thumbnail {
    DWORD* pixels;
    int w,h,second;
    volatile LONG busy;
    template<int bytes>
    void sample(const BYTE* data,int width,int height,int seconds){
        int pitch=(width*bytes+3)&~3;
        auto rgb=[&](int row,int col){
            auto p=data+row+col*bytes;
            return DWORD(p[0])|(DWORD(p[1])<<8)|(DWORD(p[2])<<16);
        };
        double k=fmin(1.,fmin(double(wid(picture))/width,double(hgt(picture))/height));
        w=hi(1,int(width*k+.5));h=hi(1,int(height*k+.5));second=seconds;
        for(int y=0;y<h;y++){
            // Both encoders receive a bottom-up DIB.
            int a=(height-1-(4*y+1)*height/(4*h))*pitch;
            int b=(height-1-(4*y+3)*height/(4*h))*pitch;
            for(int x=0;x<w;x++){
                int l=(4*x+1)*width/(4*w),r=(4*x+3)*width/(4*w);
                auto avg=[](DWORD u,DWORD v){return (u&v)+(((u^v)&0xfefefe)>>1);};
                pixels[y*w+x]=avg(avg(rgb(a,l),rgb(a,r)),avg(rgb(b,l),rgb(b,r)));
            }
        }
    }
} thumb{};
void WINAPI submit(const BYTE* data,int width,int height,int seconds,int bytes){
    if(!data){PostMessageW(view,held,0,0);return;}
    if(InterlockedCompareExchange(&thumb.busy,1,0))return; // An unread frame is enough.
    if(bytes==3)thumb.sample<3>(data,width,height,seconds);
    else thumb.sample<4>(data,width,height,seconds);
    InterlockedExchange(&thumb.busy,2);
    if(!PostMessageW(view,ready,0,0))InterlockedExchange(&thumb.busy,0);
}
int hit(POINT p){return PtInRect(buttons,p)?1:PtInRect(buttons+1,p)?2:0;}
void footer(){
    int top=px(140);
    RECT area{0,top,face.w,face.h};
    BitBlt(face.dc,0,top,face.w,face.h-top,stripBase.dc,0,0,SRCCOPY);
    int t=hi(0,lastSecond);
    WCHAR label[48];StringCchPrintfW(label,48,L"%s  %02d:%02d",movie.gif?L"GIF":L"MP4",t/60,t%60);
    {
        Graphics g(face.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        SolidBrush dot(movie.paused?Color(242,154,48):Color(242,69,65));
        g.FillEllipse(&dot,px(11),top+px(16),px(8),px(8));
    }
    typeLayer.add({px(24),top,px(125),face.h},label,px(13),MenuStyle::ink,true);
    for(int i=0;i<2;i++){
        auto a=buttons[i];
        bool down=pressed==i+1;
        if(down||hot==i+1){
            float k=dpi/96.f;
            MenuStyle::highlight(face.dc,(a.left+a.right)*.5f,(a.top+a.bottom)*.5f,
                    wid(a)-px(3),px(down?25:29),13*k,k,clear,false,down?1:0);
        }
        typeLayer.add(a,i?L"停止":movie.paused?L"继续":L"暂停",px(14),i?0xc22f30:MenuStyle::ink,true,DT_CENTER);
    }
    typeLayer.flush(face.dc,area);
    if(layered)FloatingPanel::mask(face,dpi,clear,top);
}
void accept(){
    if(InterlockedCompareExchange(&thumb.busy,2,2)!=2)return;
    int t=thumb.second;
    BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),thumb.w,-thumb.h,1,32,BI_RGB};
    StretchDIBits(face.dc,picture.left,picture.top,wid(picture),hgt(picture),0,0,thumb.w,thumb.h,
                  thumb.pixels,&info,DIB_RGB_COLORS,SRCCOPY);
    GdiFlush();InterlockedExchange(&thumb.busy,0);
    if(t!=lastSecond){lastSecond=t;footer();}
    if(layered)for(int y=picture.top;y<picture.bottom;y++){
        auto line=face.pixels+y*face.w;
        for(int x=picture.left;x<picture.right;x++)line[x]|=0xff000000u;
    }
    pictureCorners.apply(face);
    if(!draining&&excluded&&!CaptureEdge::excluded(view)){
        ShowWindow(view,SW_HIDE);pauseOnly=true;excluded=false;
    }
    if(!draining&&!pauseOnly&&!testing){
        if(present()&&!IsWindowVisible(view))ShowWindow(view,SW_SHOWNOACTIVATE);
    }
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT&&!layered){
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        BitBlt(dc,0,0,face.w,face.h,face.dc,0,0,SRCCOPY);EndPaint(w,&ps);return 0;
    }
    if(msg==WM_CLOSE)return 0;
    if(msg==WM_DISPLAYCHANGE||msg==WM_DWMCOMPOSITIONCHANGED){
        draining=true;ShowWindow(w,SW_HIDE);if(recording)SetEvent(movie.stop);return 0;
    }
    if(msg==ready){accept();return 0;}
    if(msg==held){
        if(InterlockedCompareExchange(&movie.paused,0,0)==2&&recording&&WaitForSingleObject(movie.stop,0)==WAIT_TIMEOUT){
            footer();if(!draining&&!testing&&present()&&pauseOnly)ShowWindow(w,SW_SHOWNOACTIVATE);
        }
        return 0;
    }
    POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(msg==WM_MOUSEMOVE){
        int id=hit(pt);SetCursor(LoadCursorW(nullptr,id?IDC_HAND:IDC_ARROW));
        if(hot!=id){
            TRACKMOUSEEVENT e{sizeof(e),TME_LEAVE,w,0};TrackMouseEvent(&e);
            hot=id;footer();present();
        }
        return 0;
    }
    if(msg==WM_LBUTTONDOWN){
        pressed=hit(pt);
        if(!pressed&&excluded&&PtInRect(&picture,pt)){
            SendMessageW(w,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());return 0;
        }
        if(pressed)SetCapture(w);footer();present();return 0;
    }
    if(msg==WM_LBUTTONUP||msg==WM_CAPTURECHANGED||msg==WM_MOUSELEAVE){
        int action=pressed;pressed=0;
        if(msg==WM_MOUSELEAVE)hot=0;
        if(GetCapture()==w)ReleaseCapture();
        if(msg==WM_LBUTTONUP&&action&&hit(pt)==action)PostMessageW(host,WM_COMMAND,action==1?pauseVideo:stopVideo,0);
        footer();present();return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
void hide(){
    draining=true;edge.close();if(view)ShowWindow(view,SW_HIDE);
}
void close(){
    // Called only after the encoding thread has exited.
    edge.close();
    if(view){DestroyWindow(view);view=nullptr;}
    if(face.pixels){GdiFlush();SecureZeroMemory(face.pixels,face.w*face.h*4);}
    face.clear();stripBase.clear();if(!IsWindowVisible(prefs)&&!IsWindowVisible(screen))typeLayer.release();
    if(thumb.pixels){
        SecureZeroMemory(thumb.pixels,size_t(wid(picture))*hgt(picture)*4);
        HeapFree(GetProcessHeap(),0,thumb.pixels);
    }
    SecureZeroMemory(&thumb,sizeof thumb);
    movie.preview=nullptr;hot=pressed=0;lastSecond=-1;pauseOnly=excluded=false;
}
void open(const MONITORINFO& mi,int scale){
    draining=false;dpi=limit(scale,96,192);
    edge.show(movie.area,mi.rcMonitor,dpi,RGB(239,75,66));
    RECT work=mi.rcWork;
    // Size only the UI. The encoder keeps the exact physical selection.
    dpi=lo(dpi,lo(wid(work)*96/264,hgt(work)*96/200));
    if(dpi<64)return;
    int width=px(244),height=px(180),gap=px(10);
    RECT box=place(movie.area,work,width,height,gap);
    if(IsRectEmpty(&box)){
        for(int i=0;i<displayCount;i++){
            RECT a=displays[i].area,overlap{};OffsetRect(&a,originX,originY);
            if(IntersectRect(&overlap,&a,&movie.area)||wid(a)<width+2*gap||hgt(a)<height+2*gap)continue;
            box={a.left+gap,a.top+gap,a.left+gap+width,a.top+gap+height};break;
        }
    }
    pauseOnly=IsRectEmpty(&box)!=FALSE;
    if(pauseOnly)box={work.right-gap-width,work.bottom-gap-height,work.right-gap,work.bottom-gap};
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=proc;wc.lpszClassName=L"fdSnap.MoviePreview";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    if(!face.create(width,height))return;
    clear=glass&&Popup::allowed();
    Popup::background(face,0,height,clear);
    if(clear)Popup::rim(face,0,dpi);
    if(!stripBase.take(face,{0,px(140),width,height})){face.clear();return;}
    int w,h;videoSize(movie.area,movie.quality,w,h,movie.gif);
    double k=fmin(double(px(W))/w,double(px(H))/h);
    int cw=hi(1,int(w*k+.5)),ch=hi(1,int(h*k+.5));
    int x=(width-cw)/2,y=px(8)+(px(H)-ch)/2;
    picture={x,y,x+cw,y+ch};
    buttons[0]={px(126),px(140),px(179),px(176)};
    buttons[1]={px(181),px(140),px(236),px(176)};
    // Layered windows cannot reliably request compositor exclusion.
    layered=!pauseOnly;
    if(layered)FloatingPanel::mask(face,dpi,clear);
    pictureCorners.remember(face,picture,dpi,8,layered);
    thumb.pixels=(DWORD*)HeapAlloc(GetProcessHeap(),0,size_t(cw)*ch*4);
    if(!thumb.pixels){stripBase.clear();face.clear();return;}
    SetStretchBltMode(face.dc,HALFTONE);SetBrushOrgEx(face.dc,0,0,nullptr);footer();
    view=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|(layered?WS_EX_LAYERED:0),wc.lpszClassName,L"fdSnap 录制预览",WS_POPUP,
            box.left,box.top,width,height,nullptr,nullptr,instance,nullptr);
    if(!view)return;
    if(!layered){
        HRGN r=CreateRoundRectRgn(0,0,width+1,height+1,px(2*MenuStyle::radius),px(2*MenuStyle::radius));
        if(r&&!SetWindowRgn(view,r,FALSE))DeleteObject(r);
    }
    RECT actual{},overlap{};
    if(!GetWindowRect(view,&actual)||IntersectRect(&overlap,&actual,&movie.area))pauseOnly=true;
    if(pauseOnly&&!testing&&CaptureEdge::excludeWindow(view)){pauseOnly=false;excluded=true;}
    movie.preview=submit;
}
void toggle(){
    if(movie.paused){
        if(view&&pauseOnly){ShowWindow(view,SW_HIDE);DwmFlush();}
        InterlockedExchange(&movie.paused,0);
    }else InterlockedExchange(&movie.paused,1);
    edge.tint(movie.paused?RGB(217,145,42):RGB(239,75,66));
    if(view){footer();if(IsWindowVisible(view))present();}
}
}
