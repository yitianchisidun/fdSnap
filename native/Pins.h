#pragma once
// Pinned windows own a flattened copy of the selection. A pin never references the desktop.
namespace Pref {
ULONGLONG clockMs();
bool startPinClock(HWND w);
void stopPinClock(HWND w);
}
namespace Pins {
constexpr UINT zoomTimerId=9;
constexpr wchar_t name[]=L"fdSnap.Pin";
long long pixels=0;
int dockAxis(int at,int extent,int start,int end,int gap){
    if(extent+2*gap>end-start)return at;
    if(abs(at-start-gap)<=gap*2)return start+gap;
    if(abs(at+extent-end+gap)<=gap*2)return end-gap-extent;
    return at;
}
bool renderNote(HDC dc,RECT bounds,Words* source,double zoom);
struct Pin {
    HWND window{};
    Surface image,undo;
    int mode=0;
    bool drawing=false,reverted=false;
    POINT tail{};
    PenStroke::Painter* pen=nullptr;
    int viewW=0,viewH=0;
    ~Pin(){delete pen;}
    void endLine(){
        delete pen;pen=nullptr;drawing=false;
    }
    void dropUndo(){
        if(undo.dc){pixels-=undo.w*undo.h;undo.clear();}
        reverted=false;
    }
    void modeChange(int next){
        if(drawing)return;
        mode=mode==next?0:next;
        if(!mode&&automaticText&&!testing&&!text)SetTimer(window,6,300,nullptr);
        SetCursor(LoadCursorW(nullptr,mode?IDC_CROSS:IDC_SIZEALL));
    }
    POINT imagePoint(POINT pt)const{
        return {limit(int(pt.x/zoom),0,image.w-1),limit(int(pt.y/zoom),0,image.h-1)};
    }
    bool beginLine(POINT pt){
        if(!undo.dc){
            if(pixels+image.w*image.h>64000000||!undo.create(image.w,image.h)){
                say(window,L"贴图占用已达上限，请先关闭部分贴图。");return false;
            }
            pixels+=image.w*image.h;
        }
        GdiFlush();CopyMemory(undo.pixels,image.pixels,size_t(image.w)*image.h*4);
        forget();endLine();drawing=true;reverted=false;tail=imagePoint(pt);
        if(mode==1){
            RECT r{};
            if(window)GetClientRect(window,&r);
            viewW=wid(r)>0?wid(r):hi(1,int(image.w*zoom+.5));
            viewH=hgt(r)>0?hgt(r):hi(1,int(image.h*zoom+.5));
            pen=new PenStroke::Painter(image,image.bounds(),thickness,Marks::palette[markInk],true);
            extend(pt);
        }
        return true;
    }
    void extend(POINT pt,bool last=false){
        if(!drawing)return;
        RECT a{};
        if(pen){
            auto map=[](int v,int n,int size){return fmin(n-1.,fmax(0.,(v+.5)*n/size-.5));};
            a=pen->add({map(pt.x,image.w,viewW),map(pt.y,image.h,viewH)},last);
        }else{
            POINT to=imagePoint(pt);
            a=maskStroke(image,image.bounds(),tail,to,nullptr,&undo);tail=to;
        }
        if(!window||IsRectEmpty(&a))return;
        RECT dirty{int((a.left-2)*zoom)-2,int((a.top-2)*zoom)-2,
                   int((a.right+2)*zoom)+3,int((a.bottom+2)*zoom)+3};
        InvalidateRect(window,&dirty,FALSE);
    }
    void undoLine(bool redo){
        if(!undo.dc||drawing||redo!=reverted)return;
        forget();GdiFlush();Surface saved=image;image=undo;undo=saved;reverted=!redo;
        InvalidateRect(window,nullptr,FALSE);
        if(!mode&&automaticText&&!testing)SetTimer(window,6,300,nullptr);
    }
    int opacity=255,delta=0,radius=0,rounding=0;
    bool hover=false,dragged=false;
    POINT wheelAnchor{};
    double sourceX=0,sourceY=0;
    bool anchored=false;
    int dpi()const{
        auto read=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
        return read?limit(read(window),96,384):96;
    }
    void corners(int w,int h){
        // Display geometry is independent of image pixels and export radius.
        int side=lo(w,h);
        rounding=radius?lo(side/2,int(radius*zoom+.5)):lo(side/16,MulDiv(7,dpi(),96));
        int d=2*rounding;
        if(d>1){
            HRGN shape=CreateRoundRectRgn(0,0,w+1,h+1,d,d);
            if(shape&&!SetWindowRgn(window,shape,FALSE))DeleteObject(shape);
        }else SetWindowRgn(window,nullptr,FALSE);
    }
    void moveTo(POINT pt){
        RECT r;GetWindowRect(window,&r);
        int x=pt.x-grab.x,y=pt.y-grab.y;
        if(!dragged&&abs(x-r.left)<3&&abs(y-r.top)<3)return;
        dragged=true;anchored=false;
        MONITORINFO m{sizeof m};
        if(GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&m)){
            int gap=MulDiv(10,dpi(),96);
            x=dockAxis(x,wid(r),m.rcWork.left,m.rcWork.right,gap);
            y=dockAxis(y,hgt(r),m.rcWork.top,m.rcWork.bottom,gap);
        }
        if(x!=r.left||y!=r.top)SetWindowPos(window,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    int readId=0;
    double zoom=1,savedZoom=0;
    void forget(){
        readId=0;start=end=-1;selecting=false;
        KillTimer(window,6);
        discardWords(text);
    }
    void transform(int turns,bool horizontal,bool vertical){
        Surface result;int w=turns?image.h:image.w,h=turns?image.w:image.h;
        if(!result.create(w,h)){say(window,L"内存不足，贴图未改变。");return;}
        ImageOptions options{turns,radius,horizontal,vertical};
        GdiFlush();transformPixels(image.pixels,image.w,image.w,image.h,options,result.pixels);
        dropUndo();forget();image.clear();image=result;result={};
        RECT rect;GetWindowRect(window,&rect);
        POINT anchor{(rect.left+rect.right)/2,(rect.top+rect.bottom)/2};
        resize(anchor,zoom,true);
        GetWindowRect(window,&rect);
        SetWindowPos(window,nullptr,anchor.x-wid(rect)/2,anchor.y-hgt(rect)/2,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        if(automaticText&&!testing)SetTimer(window,6,300,nullptr);
    }
    void thumbnail(){
        RECT box;GetWindowRect(window,&box);POINT at{box.left,box.top};
        if(savedZoom){double z=savedZoom;savedZoom=0;resize(at,z,true);}
        else{savedZoom=zoom;resize(at,fmin(zoom*.5,200./hi(image.w,image.h)),true);}
    }
    POINT grab{};
    bool moving=false,selecting=false;
    Words* text=nullptr;
    int start=-1,end=-1;
    bool readable()const{return automaticText&&text&&text->count>0;}
    bool hasSelection()const{return readable()&&start>=0&&end>=0;}
    int find(POINT pt,bool closest){
        if(!readable())return -1;
        RECT client{};
        if(window)GetClientRect(window,&client);
        double sx=!text->note&&image.w>0&&client.right>0?double(client.right)/image.w:zoom;
        double sy=!text->note&&image.h>0&&client.bottom>0?double(client.bottom)/image.h:zoom;
        return TextRange::locate(text,{LONG(floor((pt.x+.5)/sx)),LONG(floor((pt.y+.5)/sy))},closest);
    }
    void resetView(POINT anchor){
        // Restoring a thumbnail near an edge may otherwise move the top or
        // left part of the full-size image off this monitor.
        HMONITOR monitor=MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST);
        savedZoom=0;delta=0;resize(anchor,1,true);
        MONITORINFO m{sizeof m};RECT b{};
        if(GetMonitorInfoW(monitor,&m)&&GetWindowRect(window,&b)){
            RECT area=m.rcWork;
            int x=limit(b.left,area.left,area.right-lo(wid(b),wid(area)));
            int y=limit(b.top,area.top,area.bottom-lo(hgt(b),hgt(area)));
            if(x!=b.left||y!=b.top)SetWindowPos(window,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        opacity=255;SetLayeredWindowAttributes(window,0,255,LWA_ALPHA);
    }
    void zoomKey(int id){
        RECT box;
        if(moving||selecting||drawing||!GetWindowRect(window,&box))return;
        POINT center{box.left+wid(box)/2,box.top+hgt(box)/2};
        if(id==Keys::PinReset){resetView(center);return;}
        // Use a fixed center for a run of key repeats, including odd sizes.
        if(anchored&&abs(wheelAnchor.x-center.x)<=1&&abs(wheelAnchor.y-center.y)<=1)
            center=wheelAnchor;
        savedZoom=0;nudge(center,id==Keys::PinZoomIn?1.12:1./1.12);
    }
    bool zooming=false;
    POINT pivot{};
    double goal=1,speed=0;
    ULONGLONG clock=0;
    double bound(double value)const{
        int side=hi(image.w,image.h);
        // Also bound the layered window backing store on near-square images.
        double cap=fmax(1.,sqrt(24000000./(double(image.w)*image.h)));
        return fmax(fmin(1.,48./side),fmin(value,fmin(cap,fmin(16.,16000./side))));
    }
    void stopZoom(){
        if(stripe.dc){GdiFlush();SecureZeroMemory(stripe.pixels,stripe.w*stripe.h*4);stripe.clear();}
        if(!zooming)return;
        Pref::stopPinClock(window);KillTimer(window,zoomTimerId);zooming=false;speed=0;
        InvalidateRect(window,nullptr,FALSE);
    }
    void advance(ULONGLONG now){
        if(!zooming||now<=clock)return;
        // Critically damped response in log scale. Retarget in place so
        // repeated wheel events do not restart the motion or lose distance.
        double dt=double(now-clock),k=.046,fall=exp(-k*dt);
        double error=log(zoom/goal),term=speed+k*error;
        double remaining=(error+term*dt)*fall;
        speed=(speed-k*term*dt)*fall;clock=now;
        double next=bound(goal*exp(remaining));
        if(dt>220||(fabs(next-goal)*hi(image.w,image.h)<.35&&fabs(speed)<.00006)){
            stopZoom();next=goal;
        }
        place(pivot,next,false);
    }
    void nudge(POINT anchor,double factor){
        if(!zooming&&!motion()){resize(anchor,factor);return;}
        double next=bound((zooming?goal:zoom)*factor);
        if(!zooming){
            if(fabs(next-zoom)<1e-9)return;
            if(!Pref::startPinClock(window)&&!SetTimer(window,zoomTimerId,15,nullptr)){
                place(anchor,next,false);return;
            }
            zooming=true;clock=Pref::clockMs();
        }
        // Coalesce wheel bursts. Never draw a stale target on reversal.
        if(speed*(next-zoom)<=0)speed=0;
        pivot=anchor;goal=next;
    }
    void resize(POINT anchor,double ratio,bool absolute=false){
        stopZoom();
        place(anchor,bound(absolute?ratio:zoom*ratio),absolute);
    }
    void place(POINT anchor,double next,bool absolute){
        RECT r{};
        if(!GetWindowRect(window,&r)||IsRectEmpty(&r)){stopZoom();return;}
        if(!absolute&&next==zoom)return;
        int w=hi(4,int(image.w*next+.5)),h=hi(4,int(image.h*next+.5));
        // Match the painter's pixel centers and the actual integer extent.
        // Keep this fraction across frames, even when the wheel reverses.
        auto offset=[](double fraction,int size){return int(round(fraction*size-.5));};
        if(absolute||!anchored||anchor.x!=wheelAnchor.x||anchor.y!=wheelAnchor.y||
           anchor.x-offset(sourceX,wid(r))!=r.left||anchor.y-offset(sourceY,hgt(r))!=r.top){
            wheelAnchor=anchor;
            sourceX=(anchor.x-r.left+.5)/wid(r);
            sourceY=(anchor.y-r.top+.5)/hgt(r);
        }
        anchored=!absolute;
        int x=anchor.x-offset(sourceX,w),y=anchor.y-offset(sourceY,h);
        double prior=zoom;zoom=next;
        if(!absolute&&x==r.left&&y==r.top&&w==wid(r)&&h==hgt(r))return;
        if(!SetWindowPos(window,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOCOPYBITS|SWP_NOREDRAW)){
            zoom=prior;anchored=false;stopZoom();return;
        }
        corners(w,h);
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE|(IsWindowVisible(window)?RDW_UPDATENOW:0));
    }
    bool canJoin()const{return hasSelection()&&!text->formula;}
    void singleLine(){
        if(canJoin()&&!copyWords(window,text,start,end,true))say(window,L"无法复制所选文字，请重试。");
    }
    void copy(bool imageOnly=false){
        bool ok=hasSelection()&&!imageOnly?copyWords(window,text,start,end):copySurface(window,image);
        if(!ok)say(window,L"剪贴板正忙，请重试。");
    }
    void copyAllText(){
        if(!readable())return;
        int last=TextRange::tail(*text);
        if(!copyWords(window,text,0,last)){say(window,L"剪贴板正忙，请重试。");return;}
        start=0;end=last;InvalidateRect(window,nullptr,FALSE);
    }
    // Reuse a small strip instead of allocating a full destination bitmap
    // at every size. Interpolate the unmodified source, never the last frame.
    Surface stripe;
    bool livePaint(HDC dc,int w,int h){
        RECT clip{},box{0,0,w,h};
        if(GetClipBox(dc,&clip)==ERROR||!IntersectRect(&clip,&clip,&box))return false;
        int width=wid(clip);
        if(width<1||width>16000)return false;
        if((!stripe.dc||stripe.w<width)&&!stripe.create((width+255)&~255,64))return false;
        struct Column {int a,b,weight;};
        Column map[16000];
        auto pos=[](int i,int from,int to){
            return limit(int((int64_t(i)*2+1)*from*128/to)-128,0,(from-1)*256);
        };
        for(int x=0;x<width;x++){
            int f=pos(clip.left+x,image.w,w);
            map[x]={f>>8,lo(image.w-1,(f>>8)+1),f&255};
        }
        GdiFlush();
        for(int top=clip.top;top<clip.bottom;top+=stripe.h){
            int rows=lo(stripe.h,clip.bottom-top);
            for(int y=0;y<rows;y++){
                int f=pos(top+y,image.h,h);
                auto a=image.pixels+(f>>8)*image.w,b=image.pixels+lo(image.h-1,(f>>8)+1)*image.w;
                auto dst=stripe.pixels+y*stripe.w;
                for(int x=0;x<width;x++){
                    auto m=map[x];
                    dst[x]=blend(blend(a[m.a],a[m.b],m.weight),blend(b[m.a],b[m.b],m.weight),f&255);
                }
            }
            if(!BitBlt(dc,clip.left,top,width,rows,stripe.dc,0,0,SRCCOPY))return false;
            GdiFlush();
        }
        return true;
    }
    void presentPin(HDC front){
        // Present artwork, text highlight and border together. Keep no
        // extra copy when idle. Bound allocation for very large images.
        RECT r{};GetClientRect(window,&r);
        Surface composed;
        if(text&&start>=0&&!zooming&&int64_t(wid(r))*hgt(r)<=4194304&&composed.create(wid(r),hgt(r))){
            paint(composed.dc);
            BitBlt(front,0,0,wid(r),hgt(r),composed.dc,0,0,SRCCOPY);
            composed.clear();
        }else paint(front);
    }
    void paint(HDC dc){
        RECT a;GetClientRect(window,&a);
        bool painted=false;
        if(a.right==image.w&&a.bottom==image.h){
            painted=BitBlt(dc,0,0,image.w,image.h,image.dc,0,0,SRCCOPY)!=FALSE;
        }else if(zooming){
            painted=livePaint(dc,a.right,a.bottom);
        }else if(text&&text->note){
            painted=renderNote(dc,a,text,zoom);
        }else{
            // BGRX DIBs do not have reliable alpha. Clamp the interpolation
            // footprint to the image so the outermost pixels keep their color.
            GdiFlush();
            Bitmap src(image.w,image.h,image.w*4,PixelFormat32bppRGB,(BYTE*)image.pixels);
            Graphics draw(dc);ImageAttributes clamp;clamp.SetWrapMode(WrapModeTileFlipXY);
            draw.SetPixelOffsetMode(PixelOffsetModeHalf);
            draw.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            painted=draw.DrawImage(&src,Rect(0,0,a.right,a.bottom),0,0,image.w,image.h,UnitPixel,&clamp)==Ok;
        }
        if(!painted){
            SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
            StretchBlt(dc,0,0,a.right,a.bottom,image.dc,0,0,image.w,image.h,SRCCOPY);
        }
        Graphics g(dc);
        if(text&&start>=0&&end>=0){
            SolidBrush wash(Theme::textSelection());
            double sx=text->note?zoom:double(a.right)/hi(1,image.w);
            double sy=text->note?zoom:double(a.bottom)/hi(1,image.h);
            for(int i=TextRange::index(lo(start,end));i<=TextRange::index(hi(start,end));i++){
                auto r=TextRange::bounds(*text,i,start,end);
                g.FillRectangle(&wash,REAL(r.left*sx),REAL(r.top*sy),REAL(wid(r)*sx),REAL(hgt(r)*sy));
            }
        }
        int alpha=moving?105:hover?78:45;
        Pen edge(Color(alpha,63,75,93),1.f);
        int d=rounding*2,w=wid(a)-1,h=hgt(a)-1;
        if(d>=2&&d<w&&d<h){
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            GraphicsPath line;
            line.AddArc(0,0,d,d,180,90);line.AddArc(w-d,0,d,d,270,90);
            line.AddArc(w-d,h-d,d,d,0,90);line.AddArc(0,h-d,d,d,90,90);line.CloseFigure();
            g.DrawPath(&edge,&line);
        }else g.DrawRectangle(&edge,0,0,w,h);
    }
};
HWND windows[32]{};
int count=0;
int serial=0;
void readImage(Pin* pin){
    KillTimer(pin->window,6);
    int w=pin->image.w,h=pin->image.h;
    if(pin->drawing||pin->text||pin->readId||!automaticText||testing||w<8||h<8||w>4096||h>4096||int64_t(w)*h>9000000)return;
    if(workerBusy||IsWindowVisible(screen)){
        SetTimer(pin->window,6,750,nullptr);return;
    }
    auto j=(Job*)HeapAlloc(GetProcessHeap(),0,sizeof(Job)+w*h*4);if(!j)return;
    j->formula=false;j->w=w;j->h=h;j->id=--serial;GdiFlush();
    CopyMemory(j->data,pin->image.pixels,w*h*4);
    pin->readId=j->id;
    HANDLE thread=CreateThread(nullptr,0,recognize,j,0,nullptr);
    if(thread){CloseHandle(thread);workerBusy=1;}
    else{pin->readId=0;disposeJob(j);}
}
void readFailed(int id){
    for(int i=0;i<count;i++){
        auto p=(Pin*)GetWindowLongPtrW(windows[i],GWLP_USERDATA);
        if(p&&p->readId==id){p->readId=0;return;}
    }
}
bool receive(Words* result){
    if(!result||result->id>=0)return false;
    for(int i=0;i<count;i++){
        auto p=(Pin*)GetWindowLongPtrW(windows[i],GWLP_USERDATA);
        if(p&&p->readId==result->id&&!p->text&&automaticText){
            p->readId=0;p->text=result;return true;
        }
    }
    return false;
}
void refreshText(){
    for(int i=0;i<count;i++){
        auto p=(Pin*)GetWindowLongPtrW(windows[i],GWLP_USERDATA);
        if(!p)continue;
        if(p->text&&p->text->note&&p->text->verbatim){
            p->start=p->end=-1;p->selecting=false;
        }else{
            p->forget();
            if(automaticText&&!testing)SetTimer(windows[i],6,300,nullptr);
        }
        InvalidateRect(windows[i],nullptr,FALSE);
    }
}
void passthrough(HWND w,bool enabled){
    auto style=GetWindowLongPtrW(w,GWL_EXSTYLE);
    SetWindowLongPtrW(w,GWL_EXSTYLE,enabled?style|WS_EX_TRANSPARENT:style&~LONG_PTR(WS_EX_TRANSPARENT));
    SetWindowPos(w,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOSIZE|SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
}
void recall(){
    for(int i=0;i<count;i++){
        HWND w=windows[i];passthrough(w,false);
        RECT b;GetWindowRect(w,&b);MONITORINFO m{sizeof m};
        if(GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m)){
            int x=limit(b.left,m.rcWork.left,m.rcWork.right-lo(wid(b),wid(m.rcWork)));
            int y=limit(b.top,m.rcWork.top,m.rcWork.bottom-lo(hgt(b),hgt(m.rcWork)));
            SetWindowPos(w,HWND_TOPMOST,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE);
        }
        if(!testing)ShowWindow(w,SW_SHOWNOACTIVATE);
    }
}
void clear(){
    while(count&&DestroyWindow(windows[count-1])){}
}
void toggle(){
    if(!count)return;
    int mode=IsWindowVisible(windows[0])?SW_HIDE:SW_SHOWNOACTIVATE;
    for(int i=0;i<count;i++)ShowWindow(windows[i],mode);
}
HMENU contextMenu(const Pin* pin){
    HMENU menu=CreatePopupMenu();
    Keys::menu(menu,MF_STRING,1,pin->hasSelection()?L"复制选中文字":L"复制图片",Keys::PinCopy);
    if(pin->canJoin())Keys::menu(menu,MF_STRING,15,L"复制为单行",Keys::PinSingle);
    if(pin->readable())Keys::menu(menu,MF_STRING,16,L"复制全部文字",Keys::PinText);
    if(pin->hasSelection())AppendMenuW(menu,MF_STRING,17,L"复制图片");
    Keys::menu(menu,MF_STRING,2,L"保存图片",Keys::PinSave);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    Keys::menu(menu,MF_STRING|(pin->mode==1?MF_CHECKED:0),10,L"画笔",Keys::PinPen);
    Keys::menu(menu,MF_STRING,13,pin->mode==2?L"遮盖颜色…":L"画笔颜色…",Keys::PinPalette);
    Keys::menu(menu,MF_STRING|(pin->mode==2?MF_CHECKED:0),11,L"实色遮盖",Keys::PinMask);
    if(pin->undo.dc)Keys::menu(menu,MF_STRING,12,pin->reverted?L"重做":L"撤销",pin->reverted?Keys::PinRedo:Keys::PinUndo);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    Keys::menu(menu,MF_STRING,3,L"重置大小和透明度",Keys::PinReset);
    Keys::menu(menu,MF_STRING,5,pin->savedZoom?L"展开贴图":L"缩为小图",Keys::PinShrink);
    Keys::menu(menu,MF_STRING,6,L"顺时针旋转 90°",Keys::CW);
    Keys::menu(menu,MF_STRING,14,L"逆时针旋转 90°",Keys::CCW);
    Keys::menu(menu,MF_STRING,7,L"水平翻转",Keys::FlipX);
    Keys::menu(menu,MF_STRING,8,L"垂直翻转",Keys::FlipY);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    Keys::menu(menu,MF_STRING,9,L"鼠标穿透",Keys::Through);
    Keys::menu(menu,MF_STRING,4,L"关闭贴图",Keys::PinLeave);
    return menu;
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM k,LPARAM l){
    if(m==WM_CREATE)Keys::commandWindow(w);
    auto pin=(Pin*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!pin)return DefWindowProcW(w,m,k,l);
    POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
    switch(m){
    case WM_NCDESTROY:
        pin->stopZoom();
        SetWindowLongPtrW(w,GWLP_USERDATA,0);
        for(int i=0;i<count;i++)if(windows[i]==w){windows[i]=windows[--count];windows[count]=nullptr;break;}
        pixels-=pin->image.w*pin->image.h;
        pin->dropUndo();pin->forget();
        pin->image.clear();delete pin;
        return DefWindowProcW(w,m,k,l);
    case WM_SHOWWINDOW:if(!k)pin->stopZoom();break;
    case WM_TIMER:
        if(k==6)readImage(pin);
        else if(k==zoomTimerId)pin->advance(Pref::clockMs());
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_SETCURSOR:
        if(pin->selecting){SetCursor(LoadCursorW(nullptr,IDC_IBEAM));return TRUE;}break;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);pin->presentPin(dc);EndPaint(w,&ps);return 0;}
    case WM_LBUTTONDBLCLK:
        if(pin->mode)return SendMessageW(w,WM_LBUTTONDOWN,k,l);
        if(Keys::down(Keys::PinCompact,k))pin->thumbnail();else DestroyWindow(w);return 0;
    case WM_LBUTTONDOWN:
        pin->stopZoom();
        if(pin->mode&&!Keys::down(Keys::PinCarry,k)){
            if(pin->beginLine(p)){SetCapture(w);if(!pin->pen)pin->extend(p);}return 0;
        }
        pin->grab=p;pin->dragged=false;SetCapture(w);
        pin->end=Keys::down(Keys::PinCarry,k)?-1:pin->find(p,false);
        if(pin->start<0||pin->end<0||!Keys::down(Keys::PinExtend,k))pin->start=pin->end;
        pin->selecting=pin->start>=0;pin->moving=!pin->selecting;
        if(pin->selecting)SetCursor(LoadCursorW(nullptr,IDC_IBEAM));
        InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_DPICHANGED:{
        RECT b;GetClientRect(w,&b);pin->corners(wid(b),hgt(b));InvalidateRect(w,nullptr,FALSE);return 0;
    }
    case WM_MOUSELEAVE:pin->hover=false;InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_MOUSEMOVE:
        if(!pin->hover){
            TRACKMOUSEEVENT watch{sizeof watch,TME_LEAVE,w,0};
            if(TrackMouseEvent(&watch)){pin->hover=true;InvalidateRect(w,nullptr,FALSE);}
        }
        if(pin->drawing)pin->extend(p);
        else if(pin->moving){ClientToScreen(w,&p);pin->moveTo(p);}
        else if(pin->selecting){
            int next=pin->find(p,true);
            if(next!=pin->end){pin->end=next;InvalidateRect(w,nullptr,FALSE);}
        }
        else SetCursor(LoadCursorW(nullptr,pin->mode?IDC_CROSS:pin->find(p,false)>=0?IDC_IBEAM:IDC_SIZEALL));
        return 0;
    case WM_LBUTTONUP:
        pin->extend(p,true);pin->endLine();
        if(pin->selecting){
            int next=pin->find(p,true);
            if(next!=pin->end){pin->end=next;InvalidateRect(w,nullptr,FALSE);}
        }
        if(GetCapture()==w)ReleaseCapture();
        pin->moving=pin->selecting=false;return 0;
    case WM_CAPTURECHANGED:
        if(pin->moving)InvalidateRect(w,nullptr,FALSE);
        pin->endLine();pin->moving=pin->selecting=false;return 0;
    case WM_MOUSEWHEEL:{
        if(pin->drawing||pin->moving||pin->selecting)return 0;
        int ticks=GET_WHEEL_DELTA_WPARAM(k);if(!ticks)return 0;
        if(Keys::down(Keys::Opacity,k)){
            pin->delta+=ticks;int steps=pin->delta/WHEEL_DELTA;pin->delta%=WHEEL_DELTA;
            if(!steps)return 0;
            pin->opacity=limit(pin->opacity+steps*14,46,255);
            SetLayeredWindowAttributes(w,0,BYTE(pin->opacity),LWA_ALPHA);
        }else{
            pin->delta=0;pin->savedZoom=0;
            pin->nudge(p,pow(Keys::down(Keys::FineZoom,k)?1.02:1.12,double(ticks)/WHEEL_DELTA));
        }
        return 0;
    }
    case WM_MBUTTONUP:
        if(!pin->drawing&&!pin->moving&&!pin->selecting){ClientToScreen(w,&p);pin->resetView(p);}
        return 0;
    case WM_KEYDOWN:case WM_SYSKEYDOWN:{
        if(pin->drawing)return 0;
        int id=Keys::event(Keys::Pinned,k);
        if(id==Keys::PinZoomIn||id==Keys::PinZoomOut||id==Keys::PinReset){
            if(id!=Keys::PinReset||!(l&(1LL<<30)))pin->zoomKey(id);
            return 0;
        }
        if((l&(1LL<<30))&&id!=Keys::PinLeft&&id!=Keys::PinRight)return 0;
        switch(id){
        case Keys::PinPalette:{POINT at;GetCursorPos(&at);Ink::show(w,at,false,pin->mode==2);return 0;}
        case Keys::PinUndo:case Keys::PinRedo:pin->undoLine(id==Keys::PinRedo);return 0;
        case Keys::PinSingle:pin->singleLine();return 0;
        case Keys::PinText:pin->copyAllText();return 0;
        case Keys::PinLeft:case Keys::PinRight:
            if(pin->text&&pin->end>=0){
                pin->end=TextRange::step(*pin->text,pin->end,id==Keys::PinLeft?-1:1);
                InvalidateRect(w,nullptr,FALSE);
            }
            return 0;
        case Keys::PinLeave:
            if(pin->start>=0){pin->start=pin->end=-1;InvalidateRect(w,nullptr,FALSE);}
            else if(pin->mode)pin->modeChange(0);
            else DestroyWindow(w);
            return 0;
        case Keys::PinPen:case Keys::PinMask:pin->modeChange(id==Keys::PinPen?1:2);return 0;
        case Keys::Through:passthrough(w,!(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT));return 0;
        case Keys::CW:case Keys::CCW:case Keys::FlipX:case Keys::FlipY:
            pin->transform(id==Keys::CW?1:id==Keys::CCW?3:0,id==Keys::FlipX,id==Keys::FlipY);return 0;
        case Keys::PinShrink:pin->thumbnail();return 0;
        case Keys::PinCopy:pin->copy();return 0;
        case Keys::PinSave:saveStill(w,pin->image);return 0;
        }
        break;
    }
    case WM_CONTEXTMENU:
        if(l!=-1)return 0;
        p={16,16};l=MAKELPARAM(p.x,p.y);
        [[fallthrough]];
    case WM_RBUTTONUP:{
        pin->stopZoom();
        if(pin->drawing)return 0;
        HMENU menu=contextMenu(pin);
        ClientToScreen(w,&p);int action=Popup::show(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,w,&pin->image);
        DestroyMenu(menu);
        if(!IsWindow(w))return 0;
        if(action==1)pin->copy();
        if(action==15)pin->singleLine();
        if(action==16)pin->copyAllText();
        if(action==17)pin->copy(true);
        if(action==2)saveStill(w,pin->image);
        if(action==3)pin->zoomKey(Keys::PinReset);
        if(action==4)DestroyWindow(w);
        if(action==5)pin->thumbnail();
        if(action>=6&&action<=8)pin->transform(action==6,action==7,action==8);
        if(action==14)pin->transform(3,false,false);
        if(action==9)passthrough(w,true);
        if(action==10||action==11)pin->modeChange(action-9);
        if(action==12)pin->undoLine(pin->reverted);
        if(action==13)Ink::show(w,p,false,pin->mode==2);
        return 0;
    }}
    return DefWindowProcW(w,m,k,l);
}
bool create(Surface& image,POINT pos,int radius=0,bool transferText=false,Words* known=nullptr,bool activate=true){
    if(count>=32||!image.dc||pixels+image.w*image.h>64000000)return false;
    WNDCLASSW cls{};cls.style=CS_DBLCLKS|CS_DROPSHADOW;cls.lpfnWndProc=proc;cls.hInstance=instance;cls.lpszClassName=name;
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    auto p=new Pin{};
    DWORD styleFlags=WS_EX_TOOLWINDOW;
#ifdef FDSNAP_VISUAL_TEST
    styleFlags=WS_EX_APPWINDOW;
#endif
    HWND w=CreateWindowExW(styleFlags|WS_EX_TOPMOST|WS_EX_LAYERED,name,L"fdSnap 贴图",WS_POPUP,
        pos.x,pos.y,image.w,image.h,nullptr,nullptr,instance,nullptr);
    if(!w){delete p;return false;}
    p->window=w;p->image=image;p->radius=radius;image={};pixels+=p->image.w*p->image.h;
    if(known)p->text=known;
    else if(transferText&&words&&!words->formula){p->text=words;words=nullptr;}
    windows[count++]=w;SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)p);
    SetLayeredWindowAttributes(w,0,255,LWA_ALPHA);
    MONITORINFO m{sizeof m};GetMonitorInfoW(MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST),&m);
    double fit=fmin(1.,fmin(double(wid(m.rcWork))/p->image.w,double(hgt(m.rcWork))/p->image.h));
    p->resize(pos,fit,true);
    // A rotated or long image can extend past the original display.
    RECT b;GetWindowRect(w,&b);
    SetWindowPos(w,nullptr,limit(pos.x,m.rcWork.left,m.rcWork.right-wid(b)),limit(pos.y,m.rcWork.top,m.rcWork.bottom-hgt(b)),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    if(!testing){ShowWindow(w,activate?SW_SHOW:SW_SHOWNOACTIVATE);if(!p->text&&automaticText)SetTimer(w,6,300,nullptr);}
    return true;
}
bool selection(){
    int w=wid(region),h=hgt(region);bool odd=imageEdit.turns%2;
    Surface img;if(!img.create(odd?h:w,odd?w:h))return false;
    GdiFlush();transformPixels(frame.pixels+frame.w*region.top+region.left,frame.w,w,h,imageEdit,img.pixels);
    bool ok=create(img,{region.left+originX,region.top+originY},imageEdit.radius,!changed&&!imageEdit.any());
    img.clear();return ok;
}
bool swatch(Surface& img,LPCWSTR s,size_t n){
    U rgb=0;
    if((n!=4&&n!=7)||*s!='#'||!Ink::parse(s,rgb))return false;
    if(!img.create(180,104))return false;
    for(int i=0;i<180*104;i++)img.pixels[i]=rgb;
    auto old=SelectObject(img.dc,font);SetBkMode(img.dc,TRANSPARENT);
    SetTextColor(img.dc,Ink::darkText(rgb)?RGB(22,22,24):RGB(255,255,255));
    RECT r=img.bounds();DrawTextW(img.dc,s,int(n),&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
    SelectObject(img.dc,old);return true;
}
bool textSurface(Surface& img,LPCWSTR s,int n,int dpi,Words*& known);
void paste(){
    // Called only by an explicit command. Release the clipboard before layout.
    POINT p;GetCursorPos(&p);
    WCHAR buffer[8193]{};int length=0;Words* known=nullptr;
    if(!OpenClipboard(host))return;
    // Rich clipboard selections may also advertise a bitmap rendition.
    // Prefer their exact Unicode payload when the source lists text first.
    Surface img;bool preferText=true;
    for(UINT format=EnumClipboardFormats(0);format;format=EnumClipboardFormats(format)){
        if(format==CF_UNICODETEXT||format==CF_TEXT)break;
        if(format==CF_BITMAP||format==CF_DIB||format==CF_DIBV5){preferText=false;break;}
    }
    auto bitmap=[&](){
        HBITMAP bmp=(HBITMAP)GetClipboardData(CF_BITMAP);BITMAP b{};
        if(!bmp||!GetObjectW(bmp,sizeof b,&b)||b.bmWidth<=0||b.bmHeight<=0||!img.create(b.bmWidth,b.bmHeight))return;
        HDC from=CreateCompatibleDC(nullptr);auto old=SelectObject(from,bmp);
        if(!old||!BitBlt(img.dc,0,0,img.w,img.h,from,0,0,SRCCOPY))img.clear();
        if(old)SelectObject(from,old);DeleteDC(from);
    };
    if(!preferText)bitmap();
    if(!img.dc)if(HGLOBAL h=GetClipboardData(CF_UNICODETEXT)){
        auto s=(WCHAR*)GlobalLock(h);
        if(s){
            size_t n=0;
            if(SUCCEEDED(StringCchLengthW(s,GlobalSize(h)>16386?8193:GlobalSize(h)/sizeof(WCHAR),&n))&&n){
                length=int(n);CopyMemory(buffer,s,n*sizeof(WCHAR));
            }
            GlobalUnlock(h);
        }
    }
    if(!length&&preferText)bitmap();
    CloseClipboard();
    if(length){
        if(!swatch(img,buffer,length))textSurface(img,buffer,length,Popup::dpiAt(p,host),known);
        SecureZeroMemory(buffer,sizeof buffer);
    }
    if(img.dc){GdiFlush();for(int i=0;i<img.w*img.h;i++)img.pixels[i]|=0xff000000;}
    if(!create(img,p,0,false,known,false)){
        discardWords(known);say(host,L"剪贴板中没有可用的图片或短文本，或贴图已达上限。");
    }
    img.clear();
}
}
