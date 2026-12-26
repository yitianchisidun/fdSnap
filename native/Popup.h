#pragma once
// Each menu uses one rounded surface. Read commands and shortcut text from
// the original HMENU, which also remains intact for the accessible fallback.
namespace Popup {
bool allowed(){return MenuStyle::available();}
int dpiAt(POINT point,HWND owner){
    UINT x=0,y=0;
    auto lib=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto read=lib?(DpiReader)GetProcAddress(lib,"GetDpiForMonitor"):nullptr;
    if(read&&FAILED(read(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),0,&x,&y)))x=0;
    if(lib)FreeLibrary(lib);
    auto fallback=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
    return limit(x?x:fallback?fallback(owner):96,96,384);
}
void background(Surface& s,int top,int height,bool clear){
    for(int y=0;y<s.h;y++){
        int v=MulDiv(y+top,256,hi(1,height));
        for(int x=0;x<s.w;x++){
            int u=x*256/s.w;
            int reflected=limit(255-abs(v+u/3-125)*2,0,255);
            U body=blend(MenuStyle::silver,0xc8d3df,68+reflected/4);
            s.pixels[y*s.w+x]=clear?body:MenuStyle::solid;
        }
    }
}
// Reflect the nearest owner pixels only at the curved shoulder. The tint is
// constant on flat backgrounds. This is cached once before drawing any text.
void rim(Surface& s,int pad,int dpi,const Surface* source=nullptr,RECT owner={},POINT pos={}){
    float k=dpi/96.f,r=MenuStyle::radius*k;
    bool sample=source&&source->pixels&&wid(owner)>0&&hgt(owner)>0;
    int margin=int(r+pad+6*k+1);
    for(int y=pad;y<s.h-pad;y++){
        int ey=lo(y,s.h-1-y)-pad;
        for(int x=pad;x<s.w-pad;x++){
            if(ey>=6*k&&x==margin&&s.w>2*margin)x=s.w-margin;
            int ex=lo(x,s.w-1-x)-pad;
            float u=Liquid::positive(r-ex-.5f),v=Liquid::positive(r-ey-.5f);
            float d=r-sqrtf(u*u+v*v);
            if(d<-.5f||d>5*k)continue;
            float a=1-Liquid::smooth(d/(5*k));
            float nx=(x<s.w/2?u:-u)/r,ny=(y<s.h/2?v:-v)/r;
            U& c=s.pixels[y*s.w+x];
            if(sample){
                int ax=pos.x+x-owner.left,ay=pos.y+y-owner.top;
                auto tap=[&](float step){
                    int sx=limit(ax+int(nx*step*k),0,wid(owner)-1),sy=limit(ay+int(ny*step*k),0,hgt(owner)-1);
                    return source->pixels[int(int64_t(sy)*source->h/hgt(owner))*source->w+int(int64_t(sx)*source->w/wid(owner))]&0xffffff;
                };
                float bend=1.2f+5.f*a;
                U nearRay=tap(bend-1.25f),farRay=tap(bend+1.25f),mid=tap(bend);
                U split=(nearRay&0xff0000)|(mid&0xff00)|(farRay&0xff);
                U ray=Liquid::mix(mid,split,.8f*Liquid::contrast(nearRay,farRay));
                c=Liquid::mix(c,ray,.23f*a);
            }
            float light=.52f+.22f*nx+.26f*ny;
            c=Liquid::mix(c,0xffffff,light*(.10f*a+.39f*(1-Liquid::smooth(d/(1.4f*k)))));
        }
    }
}
// Build a shared backdrop from a coarse grid. Clamp to the nearest app pixel
// when part of a popover extends past its owner. No desktop reads.
bool backdrop(Surface& plate,bool glassy,bool& night,const Surface* image,RECT window,POINT pos,int dpi,int pad=0){
    int width=plate.w,height=plate.h;
    background(plate,0,height,glassy);
    night=false;
    if(glassy&&image&&image->pixels&&wid(window)>0&&hgt(window)>0){
        GdiFlush();
        const int tile=hi(1,MulDiv(10,dpi,96));
        int sum=0;
        for(int j=0;j<5;j++)for(int i=0;i<5;i++){
            int x=limit(pos.x+width*(2*i+1)/10-window.left,0,wid(window)-1);
            int y=limit(pos.y+height*(2*j+1)/10-window.top,0,hgt(window)-1);
            sum+=luminance(image->pixels[int(int64_t(y)*image->h/hgt(window))*image->w+int(int64_t(x)*image->w/wid(window))]);
        }
        night=sum<25*MenuStyle::shadeThreshold;
        auto sample=[&](int x,int y){
            int u=pos.x+x-window.left,v=pos.y+y-window.top;
            int red=0,green=0,blue=0;
            for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
                int ax=u+i*tile/2,ay=v+j*tile/2;
                ax=limit(ax,0,wid(window)-1);ay=limit(ay,0,hgt(window)-1);
                int sx=int(int64_t(ax)*image->w/wid(window)),sy=int(int64_t(ay)*image->h/hgt(window));
                U c=image->pixels[sy*image->w+sx];
                red+=(c>>16)&255;green+=(c>>8)&255;blue+=c&255;
            }
            return U((red/25)<<16|(green/25)<<8|(blue/25));
        };
        U upper[64]{},lower[64]{};
        int cols=(width+tile-1)/tile+1;
        if(cols>64)return false;
        for(int i=0;i<cols;i++)upper[i]=sample(i*tile,0);
        for(int y=0;y<height;y+=tile){
            for(int i=0;i<cols;i++)lower[i]=sample(i*tile,y+tile);
            for(int j=0;j<tile&&y+j<height;j++){
                U left=blend(upper[0],lower[0],j*256/tile);
                for(int i=1;i<cols;i++){
                    U right=blend(upper[i],lower[i],j*256/tile);
                    for(int k=0;k<tile;k++){
                        int x=(i-1)*tile+k;if(x>=width)break;
                        U& c=plate.pixels[(y+j)*width+x];
                        U blurred=blend(left,right,k*256/tile);
                        c=blend(night?MenuStyle::smoke:c,MenuStyle::frost(blurred,night),night?215:152);
                    }
                    left=right;
                }
            }
            CopyMemory(upper,lower,sizeof upper);
        }
    }
    if(glassy)rim(plate,pad,dpi,image,window,pos);
    return true;
}
struct Row {
    WCHAR title[160]{};
    LPCWSTR key=nullptr;
    int id=0,top=0,bottom=0,accel=0;
    bool checked=false;
};
struct Sheet {
    Row rows[32]{};
    int count=0,dpi=96,width=0,height=0,pad=0,inset=0;
    int hot=-1,pressed=-1,result=0;
    bool glassy=false,night=false,done=false;
    ULONGLONG began=0;
    float from=0;
    POINT lastMouse{-32768,-32768};
    POINT pos{};
    Surface plate,face;
    ~Sheet(){face.clear();plate.clear();}
    int px(int n)const{return MulDiv(n,dpi,96);}
    bool layout(HMENU menu,int scale){
        dpi=scale;pad=px(9);inset=pad+px(MenuStyle::padding);count=GetMenuItemCount(menu);
        if(count<=0||count>int(ARRAYSIZE(rows)))return false;
        int content=0;height=inset;
        IDWriteTextFormat* format=nullptr;
        if(typeLayer.prepare())typeLayer.writer->CreateTextFormat(typeLayer.local?L"fd Sans":L"Microsoft YaHei UI",
            typeLayer.local,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
            float(px(MenuStyle::font)),L"zh-CN",&format);
        auto extent=[&](LPCWSTR text){
            if(!text||!*text)return 0;
            int n=lstrlenW(text),w=n*px(MenuStyle::font);
            IDWriteTextLayout* layout=nullptr;
            if(format&&SUCCEEDED(typeLayer.writer->CreateTextLayout(text,n,format,4096,128,&layout))){
                DWRITE_TEXT_METRICS info{};
                if(SUCCEEDED(layout->GetMetrics(&info)))w=int(ceilf(info.widthIncludingTrailingWhitespace));
                layout->Release();
            }
            return w;
        };
        bool ok=true;
        for(int i=0;i<count;i++){
            Row& a=rows[i];a={};a.top=height;
            MENUITEMINFOW mi{sizeof mi};mi.fMask=MIIM_STRING|MIIM_STATE|MIIM_FTYPE|MIIM_ID|MIIM_SUBMENU;
            mi.dwTypeData=a.title;mi.cch=ARRAYSIZE(a.title);
            if(!GetMenuItemInfoW(menu,i,TRUE,&mi)||mi.hSubMenu){ok=false;break;}
            if(mi.fType&MFT_SEPARATOR){a.bottom=height+=px(MenuStyle::gap);continue;}
            if(!mi.cch||!mi.wID||(mi.fState&MFS_DISABLED)){ok=false;break;}
            a.id=int(mi.wID);a.checked=(mi.fState&MFS_CHECKED)!=0;
            if(auto key=wcschr(a.title,L'\t')){*key++=0;a.key=key;a.accel=extent(key)+px(2);}
            content=hi(content,extent(a.title)+(a.key?a.accel+px(MenuStyle::shortcutGap):0));
            a.bottom=height+=px(MenuStyle::row);
        }
        if(format)format->Release();
        height+=inset;
        width=hi(px(MenuStyle::bodyWidth),content+px(MenuStyle::left)+px(MenuStyle::right))+2*pad;
        return ok&&width<=px(480);
    }
    bool place(POINT anchor,RECT work){
        if(height>hgt(work)){
            // On a short work area, shrink all command rows equally, never crop the last action.
            int live=0;for(int i=0;i<count;i++)live+=rows[i].id!=0;
            if(!live)return false;
            int span=px(MenuStyle::row)-(height-hgt(work)+live-1)/live;
            if(span<px(22))return false;
            height=inset;
            for(int i=0;i<count;i++){
                rows[i].top=height;height+=rows[i].id?span:px(MenuStyle::gap);rows[i].bottom=height;
            }
            height+=inset;
        }
        if(width>wid(work)||height>hgt(work))return false;
        int x=anchor.x-pad,y=anchor.y-pad;
        if(x+width>work.right)x=anchor.x+pad-width;
        if(y+height>work.bottom)y=anchor.y+pad-height;
        pos={limit(x,work.left,work.right-width),limit(y,work.top,work.bottom-height)};
        return true;
    }
    int hit(POINT p)const{
        if(p.x<pad||p.x>=width-pad)return -1;
        for(int i=0;i<count;i++)if(rows[i].id&&p.y>=rows[i].top&&p.y<rows[i].bottom)return i;
        return -1;
    }
    void step(int direction,bool jump=false){
        int i=hot;
        if(jump||i<0)i=direction>0?-1:count;
        for(int n=0;n<count;n++){
            i=(i+direction+count)%count;
            if(rows[i].id){hot=i;break;}
        }
    }
    // Sample only the app-owned flattened image under this menu. No desktop
    // capture, no live foreign window content, and no retained pointer to a pin.
    bool prepare(const Surface* image,RECT window){
        if(!plate.create(width,height)||!face.create(width,height))return false;
        if(!backdrop(plate,glassy,night,image,window,pos,dpi,pad))return false;
        for(int i=0;i<count;i++)if(!rows[i].id){
            int y=(rows[i].top+rows[i].bottom)/2;
            for(int x=inset+px(10);x<width-inset-px(10);x++){
                auto& pixel=plate.pixels[y*width+x];pixel=blend(pixel,night?0xffffff:0x414657,34);
            }
        }
        return true;
    }
    float center(int i)const{return (rows[i].top+rows[i].bottom)*.5f;}
    float progress(ULONGLONG now)const{return began?Liquid::unit(float(now-began)/105.f):1.f;}
    float position(ULONGLONG now,int i)const{return from+(center(i)-from)*Liquid::smooth(progress(now));}
    void retarget(HWND w,int old){
        ULONGLONG now=opticsNow();
        if(old>=0&&hot>=0&&glassy&&motion()){
            from=position(now,old);
            began=now;
            if(SetTimer(w,1,15,nullptr))return;
        }
        KillTimer(w,1);began=0;
    }
    void draw(){
        GdiFlush();CopyMemory(face.pixels,plate.pixels,size_t(width)*height*4);
        HDC dc=face.dc;float k=dpi/96.f;
        if(hot>=0){
            auto& a=rows[hot];
            ULONGLONG now=opticsNow();
            float q=progress(now),travel=4*q*(1-q),cy=position(now,hot);
            bool down=pressed==hot;
            float force=down?.92f:.70f*travel;
            float h=a.bottom-a.top-(down?4:2)*k+travel*2*k;
            float w=width-2*inset-(down?3*k:0);
            MenuStyle::highlight(dc,width*.5f,cy,w,h,MenuStyle::corner*k,k,glassy,night,force,
                                 (center(hot)>=from?travel:-travel));
        }
        int left=pad+px(MenuStyle::left),right=width-pad-px(MenuStyle::right);
        for(int i=0;i<count;i++){
            auto& a=rows[i];if(!a.id)continue;
            int end=a.key?right-a.accel-px(MenuStyle::shortcutGap):right;
            U ink=(i==hot||a.checked)?Theme::ink(MenuStyle::text(night),night):MenuStyle::text(night);
            typeLayer.add({left,a.top,end,a.bottom},a.title,px(MenuStyle::font),ink,a.checked||i==hot);
            if(a.key)typeLayer.add({right-a.accel,a.top,right,a.bottom},a.key,px(MenuStyle::font),i==hot?ink:MenuStyle::muted(night),false,DT_RIGHT);
            if(a.checked){
                Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
                Pen check(Theme::paint(ink),1.65f*k);
                check.SetLineCap(LineCapRound,LineCapRound,DashCapRound);check.SetLineJoin(LineJoinRound);
                float x=pad+16*k,y=(a.top+a.bottom)*.5f;
                PointF points[]={{x-4*k,y},{x-k,y+3*k},{x+5*k,y-4*k}};g.DrawLines(&check,points,3);
            }
        }
        typeLayer.flush(dc,face.bounds());GdiFlush();
        // Premultiplied corners and a short, diffuse contact shadow. Keep
        // text opaque, even where the body transmits some background light.
        float radius=MenuStyle::radius*k;
        for(int y=0;y<height;y++)for(int x=0;x<width;x++){
            U& c=face.pixels[y*width+x];
            float u=Liquid::positive(pad+radius-lo(x,width-1-x)-.5f);
            float v=Liquid::positive(pad+radius-lo(y,height-1-y)-.5f);
            float d=sqrtf(u*u+v*v)-radius;
            int a=glassy&&!night&&luminance(c)<244?255-limit((luminance(c)-170)/18,0,4):255;
            if(d>-.5f){
                float cover=Liquid::unit(.5f-d),s=Liquid::unit(1-d/(pad+.1f));
                float shadow=(y>height/2?40.f:20.f)*s*s;
                int body=int(cover*a+.5f),shade=int(shadow*(1-cover));
                c=(U(body+shade)<<24)|blend(0,c,body+(body==255));
            }else if(a==255)c|=0xff000000;
            else c=(U(a)<<24)|blend(0,c,a);
        }
    }
    bool present(HWND w){
        draw();
        SIZE size{width,height};POINT origin{};
        BLENDFUNCTION mix={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        return UpdateLayeredWindow(w,nullptr,&pos,&size,face.dc,&origin,0,&mix,ULW_ALPHA)!=FALSE;
    }
    bool key(UINT vk){
        if(vk==VK_ESCAPE||vk==VK_MENU||vk==VK_F10)done=true;
        else if(vk==VK_DOWN||vk==VK_UP||vk==VK_HOME||vk==VK_END)
            step(vk==VK_UP||vk==VK_END?-1:1,vk==VK_HOME||vk==VK_END);
        else if((vk==VK_RETURN||vk==VK_SPACE)&&hot>=0){result=rows[hot].id;done=true;}
        else return false;
        return true;
    }
};
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_NCCREATE)SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
    auto s=(Sheet*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!s)return DefWindowProcW(w,m,wp,lp);
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){ValidateRect(w,nullptr);return 0;}
    if(m==WM_NCDESTROY){s->done=true;SetWindowLongPtrW(w,GWLP_USERDATA,0);}
    if(m==WM_CLOSE||m==WM_CANCELMODE||m==WM_CAPTURECHANGED||m==WM_DPICHANGED||
       m==WM_DISPLAYCHANGE||(m==WM_ACTIVATE&&LOWORD(wp)==WA_INACTIVE)){
        s->done=true;return 0;
    }
    if(m==WM_TIMER&&wp==1){
        if(s->progress(opticsNow())>=1){KillTimer(w,1);s->began=0;}
        if(!s->present(w))s->done=true;
        return 0;
    }
    int before=s->hot,held=s->pressed;
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_LBUTTONUP||m==WM_RBUTTONUP){
        POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(m==WM_MOUSEMOVE&&pt.x==s->lastMouse.x&&pt.y==s->lastMouse.y)return 0;
        s->lastMouse=pt;s->hot=s->hit(pt);
        if(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN){
            s->pressed=s->hot;
            if(pt.x<s->pad||pt.x>=s->width-s->pad||pt.y<s->pad||pt.y>=s->height-s->pad)s->done=true;
        }else if(m==WM_LBUTTONUP||m==WM_RBUTTONUP){
            if(s->pressed>=0&&s->hot==s->pressed){s->result=s->rows[s->hot].id;s->done=true;}
            else if(s->hot<0&&s->pressed>=0)s->done=true;
            s->pressed=-1;
        }
    }else if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN)s->key(UINT(wp));
    else if(m==WM_MOUSEWHEEL)s->step(GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1);
    else return DefWindowProcW(w,m,wp,lp);
    if(!s->done&&s->hot!=before)s->retarget(w,before);
    if(!s->done&&(s->hot!=before||held!=s->pressed)&&!s->present(w))s->done=true;
    return 0;
}
bool running=false;
int show(HMENU menu,UINT flags,int x,int y,HWND owner,const Surface* pin){
    if(running||!menu||!IsWindow(owner))return 0;
    auto fallback=[&](){return TrackPopupMenu(menu,flags,x,y,0,owner,nullptr);};
    if(MenuStyle::needsSystemUI())return fallback();
    Sheet s;POINT anchor{x,y};
    MONITORINFO mi{sizeof mi};RECT area{};
    s.glassy=glass&&allowed();
    if(!GetMonitorInfoW(MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST),&mi)||
       !s.layout(menu,dpiAt(anchor,owner))||!s.place(anchor,mi.rcWork))return fallback();
    GetWindowRect(owner,&area);
    if(!s.prepare(owner==screen?&frame:pin,area))return fallback();
    WNDCLASSW cls{};cls.lpfnWndProc=proc;cls.hInstance=instance;
    cls.lpszClassName=L"fdSnap.Menu";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return fallback();
    HWND prior=GetFocus();
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,cls.lpszClassName,
        L"fdSnap 菜单",WS_POPUP,s.pos.x,s.pos.y,s.width,s.height,owner,nullptr,instance,&s);
    if(!w)return fallback();
    if(!s.present(w)){DestroyWindow(w);return fallback();}
    running=true;
    ShowWindow(w,SW_SHOW);SetForegroundWindow(w);SetFocus(w);SetCapture(w);
    bool ready=GetCapture()==w;
    while(ready&&!s.done&&IsWindow(owner)){
        MSG msg{};int rc=GetMessageW(&msg,nullptr,0,0);
        if(rc<=0){if(rc==0)PostQuitMessage(int(msg.wParam));break;}
        if(msg.message==WM_HOTKEY){s.done=true;PostMessageW(msg.hwnd,msg.message,msg.wParam,msg.lParam);break;}
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    bool restore=GetForegroundWindow()==w;
    if(GetCapture()==w)ReleaseCapture();
    if(IsWindow(w))DestroyWindow(w);
    running=false;
    if(!IsWindow(owner))return 0;
    if(restore&&prior&&IsWindow(prior))SetFocus(prior);
    if(!ready)return fallback();
    if(flags&TPM_RETURNCMD)return s.result;
    if(s.result)PostMessageW(owner,WM_COMMAND,s.result,0);
    return s.result!=0;
}
}
