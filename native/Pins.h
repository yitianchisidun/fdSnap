#pragma once
// Pinned windows own a flattened copy of the selection. A pin never references the desktop.
namespace Pins {
constexpr wchar_t name[]=L"fdSnap.Pin";
long long pixels=0;
struct Pin {
    HWND window{};
    Surface image,undo;
    int mode=0;
    bool drawing=false,reverted=false;
    POINT tail{};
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
        forget();drawing=true;reverted=false;tail=imagePoint(pt);return true;
    }
    void extend(POINT pt){
        if(!drawing)return;
        POINT to=imagePoint(pt);
        RECT a=stroke(image,image.bounds(),tail,to,mode==1,nullptr,&undo);tail=to;
        RECT dirty{int(a.left*zoom)-2,int(a.top*zoom)-2,int(a.right*zoom)+3,int(a.bottom*zoom)+3};
        InvalidateRect(window,&dirty,FALSE);
    }
    void undoLine(bool redo){
        if(!undo.dc||drawing||redo!=reverted)return;
        forget();GdiFlush();Surface saved=image;image=undo;undo=saved;reverted=!redo;
        InvalidateRect(window,nullptr,FALSE);
        if(!mode&&automaticText&&!testing)SetTimer(window,6,300,nullptr);
    }
    int opacity=255,delta=0,radius=0;
    int readId=0;
    double zoom=1,savedZoom=0;
    void forget(){
        readId=0;start=end=-1;selecting=false;
        KillTimer(window,6);
        if(text){SecureZeroMemory(text,sizeof(Words));HeapFree(GetProcessHeap(),0,text);text=nullptr;}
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
    int find(POINT pt,bool closest){
        return TextRange::locate(text,{LONG(floor(pt.x/zoom)),LONG(floor(pt.y/zoom))},closest);
    }
    void resize(POINT anchor,double ratio,bool absolute=false){
        RECT r;GetWindowRect(window,&r);
        double next=absolute?ratio:zoom*ratio;
        next=fmax(1./hi(image.w,image.h),fmin(next,fmin(16.,16000./hi(image.w,image.h))));
        int w=hi(4,int(image.w*next+.5)),h=hi(4,int(image.h*next+.5));
        int x=anchor.x-int((anchor.x-r.left)*next/zoom);
        int y=anchor.y-int((anchor.y-r.top)*next/zoom);
        zoom=next;
        SetWindowPos(window,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        int d=lo(lo(w,h),int(2*radius*zoom+.5));
        if(d>1){
            HRGN shape=CreateRoundRectRgn(0,0,w+1,h+1,d,d);
            if(shape&&!SetWindowRgn(window,shape,FALSE))DeleteObject(shape);
        }else SetWindowRgn(window,nullptr,FALSE);
        InvalidateRect(window,nullptr,FALSE);
    }
    void copy(){
        bool ok=text&&start>=0&&end>=0?copyWords(window,text,start,end):copySurface(window,image);
        if(!ok)say(window,L"剪贴板正忙，请重试。");
    }
    void paint(HDC dc){
        RECT a;GetClientRect(window,&a);
        SetStretchBltMode(dc,zoom<1?HALFTONE:COLORONCOLOR);SetBrushOrgEx(dc,0,0,nullptr);
        StretchBlt(dc,0,0,a.right,a.bottom,image.dc,0,0,image.w,image.h,SRCCOPY);
        Graphics g(dc);
        if(text&&start>=0&&end>=0){
            SolidBrush wash(Color(88,90,145,236));
            for(int i=TextRange::index(lo(start,end));i<=TextRange::index(hi(start,end));i++){
                auto r=TextRange::bounds(*text,i,start,end);
                g.FillRectangle(&wash,REAL(r.left*zoom),REAL(r.top*zoom),REAL(wid(r)*zoom),REAL(hgt(r)*zoom));
            }
        }
        Pen edge(Color(53,83,90,105),1.f);
        g.DrawRectangle(&edge,0,0,wid(a)-1,hgt(a)-1);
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
    else{pin->readId=0;SecureZeroMemory(j->data,w*h*4);HeapFree(GetProcessHeap(),0,j);}
}
bool receive(Words* result){
    if(!result||result->id>=0)return false;
    for(int i=0;i<count;i++){
        auto p=(Pin*)GetWindowLongPtrW(windows[i],GWLP_USERDATA);
        if(p&&p->readId==result->id&&!p->text&&automaticText){
            p->text=result;return true;
        }
    }
    return false;
}
void refreshText(){
    for(int i=0;i<count;i++){
        auto p=(Pin*)GetWindowLongPtrW(windows[i],GWLP_USERDATA);
        if(!p)continue;
        p->forget();
        if(automaticText&&!testing)SetTimer(windows[i],6,300,nullptr);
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
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM k,LPARAM l){
    auto pin=(Pin*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!pin)return DefWindowProcW(w,m,k,l);
    POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
    if((m==WM_DRAWITEM||m==WM_MEASUREITEM)&&Popup::handle(m,l))return TRUE;
    switch(m){
    case WM_NCDESTROY:
        SetWindowLongPtrW(w,GWLP_USERDATA,0);
        for(int i=0;i<count;i++)if(windows[i]==w){windows[i]=windows[--count];windows[count]=nullptr;break;}
        pixels-=pin->image.w*pin->image.h;
        pin->dropUndo();pin->forget();
        pin->image.clear();delete pin;
        return DefWindowProcW(w,m,k,l);
    case WM_TIMER:if(k==6)readImage(pin);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);pin->paint(dc);EndPaint(w,&ps);return 0;}
    case WM_LBUTTONDBLCLK:
        if(pin->mode)return SendMessageW(w,WM_LBUTTONDOWN,k,l);
        if(k&MK_SHIFT)pin->thumbnail();else DestroyWindow(w);return 0;
    case WM_LBUTTONDOWN:
        if(pin->mode&&GetKeyState(VK_SPACE)>=0){
            if(pin->beginLine(p)){SetCapture(w);pin->extend(p);}return 0;
        }
        pin->grab=p;SetCapture(w);
        pin->end=GetKeyState(VK_SPACE)<0?-1:pin->find(p,false);
        if(pin->start<0||pin->end<0||!(k&MK_SHIFT))pin->start=pin->end;
        pin->selecting=pin->start>=0;pin->moving=!pin->selecting;InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_MOUSEMOVE:
        if(pin->drawing)pin->extend(p);
        else if(pin->moving){ClientToScreen(w,&p);SetWindowPos(w,nullptr,p.x-pin->grab.x,p.y-pin->grab.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);}
        else if(pin->selecting){pin->end=pin->find(p,true);InvalidateRect(w,nullptr,FALSE);}
        else SetCursor(LoadCursorW(nullptr,pin->mode?IDC_CROSS:pin->find(p,false)>=0?IDC_IBEAM:IDC_SIZEALL));
        return 0;
    case WM_LBUTTONUP:
        pin->extend(p);
        if(pin->selecting){pin->end=pin->find(p,true);InvalidateRect(w,nullptr,FALSE);}
        if(GetCapture()==w)ReleaseCapture();
        pin->moving=pin->selecting=false;return 0;
    case WM_CAPTURECHANGED:pin->drawing=pin->moving=pin->selecting=false;return 0;
    case WM_MOUSEWHEEL:{
        pin->delta+=GET_WHEEL_DELTA_WPARAM(k);int steps=pin->delta/WHEEL_DELTA;pin->delta%=WHEEL_DELTA;
        if(!steps)return 0;
        if(k&MK_CONTROL){
            pin->opacity=limit(pin->opacity+steps*14,46,255);
            SetLayeredWindowAttributes(w,0,BYTE(pin->opacity),LWA_ALPHA);
        }else pin->resize(p,pow(GetKeyState(VK_MENU)<0?1.02:1.12,steps));
        return 0;
    }
    case WM_MBUTTONUP:pin->savedZoom=0;ClientToScreen(w,&p);pin->resize(p,1,true);pin->opacity=255;SetLayeredWindowAttributes(w,0,255,LWA_ALPHA);return 0;
    case WM_KEYDOWN:
        if(pin->drawing)return 0;
        if(GetKeyState(VK_CONTROL)<0&&(k=='Z'||k=='Y')){pin->undoLine(k=='Y');return 0;}
        if(k=='C'&&GetKeyState(VK_SHIFT)<0&&GetKeyState(VK_CONTROL)>=0){
            if(pin->text&&pin->text->count){
                pin->start=0;pin->end=TextRange::tail(*pin->text);
                pin->copy();InvalidateRect(w,nullptr,FALSE);
            }return 0;
        }
        if(pin->text&&pin->end>=0&&GetKeyState(VK_SHIFT)<0&&(k==VK_LEFT||k==VK_RIGHT)){
            pin->end=TextRange::step(*pin->text,pin->end,k==VK_LEFT?-1:1);
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(k==VK_ESCAPE&&pin->start>=0){pin->start=pin->end=-1;InvalidateRect(w,nullptr,FALSE);return 0;}
        if(k==VK_ESCAPE&&pin->mode){pin->modeChange(0);return 0;}
        if(!(l&(1LL<<30))&&GetKeyState(VK_CONTROL)>=0){
            if(k=='M'||k=='B'){pin->modeChange(k=='B'?1:2);return 0;}
            if(k=='P'){passthrough(w,!(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT));return 0;}
            if(k=='H'||k=='V'||k=='E'){pin->transform(k=='E'?(GetKeyState(VK_SHIFT)<0?3:1):0,k=='H',k=='V');return 0;}
        }
        if(k=='R'&&!(l&(1LL<<30))){pin->thumbnail();return 0;}
        if(k==VK_ESCAPE){DestroyWindow(w);return 0;}
        if(GetKeyState(VK_CONTROL)<0&&k=='C'){pin->copy();return 0;}
        if(GetKeyState(VK_CONTROL)<0&&k=='S'){saveStill(w,pin->image);return 0;}
        break;
    case WM_RBUTTONUP:{
        if(pin->drawing)return 0;
        HMENU menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING,1,pin->start>=0?L"复制选中文字\tCtrl+C":L"复制图片\tCtrl+C");
        AppendMenuW(menu,MF_STRING,2,L"保存图片\tCtrl+S");
        AppendMenuW(menu,MF_STRING|(pin->mode==1?MF_CHECKED:0),10,L"画笔\tB");
        AppendMenuW(menu,MF_STRING|(pin->mode==2?MF_CHECKED:0),11,L"深色遮盖\tM");
        if(pin->undo.dc)AppendMenuW(menu,MF_STRING,12,pin->reverted?L"重做\tCtrl+Y":L"撤销\tCtrl+Z");
        AppendMenuW(menu,MF_STRING,3,L"恢复大小与不透明度\t中键");
        AppendMenuW(menu,MF_STRING,5,pin->savedZoom?L"展开贴图\tR":L"缩为小图\tR");
        AppendMenuW(menu,MF_STRING,6,L"顺时针旋转 90°\tE");
        AppendMenuW(menu,MF_STRING,7,L"水平翻转\tH");
        AppendMenuW(menu,MF_STRING,8,L"垂直翻转\tV");
        AppendMenuW(menu,MF_STRING,9,L"鼠标穿透（托盘可找回）\tP");
        AppendMenuW(menu,MF_STRING,4,L"关闭贴图\tEsc");
        ClientToScreen(w,&p);int action=Popup::show(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,w);
        DestroyMenu(menu);
        if(!IsWindow(w))return 0;
        if(action==1)pin->copy();
        if(action==2)saveStill(w,pin->image);
        if(action==3)SendMessageW(w,WM_MBUTTONUP,0,l);
        if(action==4)DestroyWindow(w);
        if(action==5)pin->thumbnail();
        if(action>=6&&action<=8)pin->transform(action==6,action==7,action==8);
        if(action==9)passthrough(w,true);
        if(action==10||action==11)pin->modeChange(action-9);
        if(action==12)pin->undoLine(pin->reverted);
        return 0;
    }}
    return DefWindowProcW(w,m,k,l);
}
bool create(Surface& image,POINT pos,int radius=0,bool transferText=false){
    if(count>=32||!image.dc||pixels+image.w*image.h>64000000)return false;
    WNDCLASSW cls{};cls.style=CS_DBLCLKS;cls.lpfnWndProc=proc;cls.hInstance=instance;cls.lpszClassName=name;
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    auto p=new Pin{};
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,name,L"fdSnap 贴图",WS_POPUP,
        pos.x,pos.y,image.w,image.h,nullptr,nullptr,instance,nullptr);
    if(!w){delete p;return false;}
    p->window=w;p->image=image;p->radius=radius;image={};pixels+=p->image.w*p->image.h;
    if(transferText&&words&&!words->formula){p->text=words;words=nullptr;}
    windows[count++]=w;SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)p);
    SetLayeredWindowAttributes(w,0,255,LWA_ALPHA);
    MONITORINFO m{sizeof m};GetMonitorInfoW(MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST),&m);
    double fit=fmin(1.,fmin(double(wid(m.rcWork))/p->image.w,double(hgt(m.rcWork))/p->image.h));
    p->resize(pos,fit,true);
    // A rotated or long image can extend past the original display.
    RECT b;GetWindowRect(w,&b);
    SetWindowPos(w,nullptr,limit(pos.x,m.rcWork.left,m.rcWork.right-wid(b)),limit(pos.y,m.rcWork.top,m.rcWork.bottom-hgt(b)),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    if(!testing){ShowWindow(w,SW_SHOW);if(!p->text&&automaticText)SetTimer(w,6,300,nullptr);}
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
    if(n!=7||*s!='#')return false;
    U rgb=0;
    for(int i=1;i<=6;i++){
        int c=s[i];int q=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
        if(q<0)return false;
        rgb=rgb*16+q;
    }
    if(!img.create(180,104))return false;
    for(int i=0;i<180*104;i++)img.pixels[i]=rgb;
    auto old=SelectObject(img.dc,font);SetBkMode(img.dc,TRANSPARENT);
    SetTextColor(img.dc,(((rgb>>16)&255)*54+((rgb>>8)&255)*183+(rgb&255)*19>34000)?RGB(22,22,24):RGB(255,255,255));
    RECT r=img.bounds();DrawTextW(img.dc,s,7,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
    SelectObject(img.dc,old);return true;
}
void paste(){
    // Called only from the explicit tray action. Never monitor the clipboard.
    if(!OpenClipboard(host))return;
    Surface img;HBITMAP bmp=(HBITMAP)GetClipboardData(CF_BITMAP);
    BITMAP b{};
    if(bmp&&GetObjectW(bmp,sizeof b,&b)&&b.bmWidth>0&&b.bmHeight>0&&img.create(b.bmWidth,b.bmHeight)){
        HDC from=CreateCompatibleDC(nullptr);auto old=SelectObject(from,bmp);
        if(!old||!BitBlt(img.dc,0,0,img.w,img.h,from,0,0,SRCCOPY))img.clear();
        if(old)SelectObject(from,old);DeleteDC(from);
    }else if(HGLOBAL h=GetClipboardData(CF_UNICODETEXT)){
        auto s=(WCHAR*)GlobalLock(h);
        if(s){
            size_t n=0;
            if(SUCCEEDED(StringCchLengthW(s,GlobalSize(h)>16386?8193:GlobalSize(h)/sizeof(WCHAR),&n))&&n&&!swatch(img,s,n)){
                HDC tmp=CreateCompatibleDC(nullptr);auto old=SelectObject(tmp,font);
                RECT a{0,0,640,0};UINT style=DT_WORDBREAK|DT_NOPREFIX|DT_EXPANDTABS;
                DrawTextW(tmp,s,int(n),&a,style|DT_CALCRECT);SelectObject(tmp,old);DeleteDC(tmp);
                if(wid(a)<4096&&hgt(a)<16000&&img.create(wid(a)+32,hgt(a)+28)){
                    FillRect(img.dc,&a,(HBRUSH)GetStockObject(WHITE_BRUSH));PatBlt(img.dc,0,0,img.w,img.h,WHITENESS);
                    auto f=SelectObject(img.dc,font);OffsetRect(&a,16,14);SetTextColor(img.dc,RGB(33,34,39));
                    DrawTextW(img.dc,s,int(n),&a,style);SelectObject(img.dc,f);
                }
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    if(img.dc){GdiFlush();for(int i=0;i<img.w*img.h;i++)img.pixels[i]|=0xff000000;}
    POINT p;GetCursorPos(&p);
    if(!create(img,p))say(host,L"剪贴板中没有可用的图片或短文本，或贴图已达上限。");
    img.clear();
}
}
