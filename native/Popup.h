#pragma once
// Each menu uses one rounded surface. Read commands and shortcut text from
// the original HMENU, which also remains intact for the accessible fallback.
namespace Popup {
bool allowed(){return MenuStyle::available();}
void unframe(HWND window){
    // Both the composited menu and its optional diffusion window are
    // borderless. Don't let a system frame or a trailing hide animation
    // show through the rounded surface. Older compositors ignore this.
    COLORREF none=0xfffffffe;
    DwmSetWindowAttribute(window,34,&none,sizeof none);
    DWORD customCorners=1; // DWMWCP_DONOTROUND, the menu supplies its own mask.
    DwmSetWindowAttribute(window,33,&customCorners,sizeof customCorners);
    BOOL disable=TRUE;
    DwmSetWindowAttribute(window,DWMWA_TRANSITIONS_FORCEDISABLED,&disable,sizeof disable);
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
void background(Surface& s,int top,int height,bool clear){
    for(int y=0;y<s.h;y++){
        if(!clear){
            for(int x=0;x<s.w;x++)s.pixels[y*s.w+x]=MenuStyle::solid;
            continue;
        }
        int v=MulDiv(y+top,256,hi(1,height));
        for(int x=0;x<s.w;x++){
            int u=x*256/s.w;
            int reflected=limit(255-abs(v+u/3-125)*2,0,255);
            s.pixels[y*s.w+x]=blend(0xfcfcfd,0xe5e6e8,37+reflected/2);
        }
    }
}
// Reflect the nearest owner pixels only at the curved shoulder. The tint is
// constant on flat backgrounds. This is cached once before drawing any text.
void rim(Surface& s,int pad,int dpi,const Surface* source=nullptr,RECT owner={},POINT pos={}){
    float k=dpi/96.f,r=MenuStyle::radius*k;
    bool sample=source&&source->pixels&&wid(owner)>0&&hgt(owner)>0;
    const bool sameSize=sample&&source->w==wid(owner)&&source->h==hgt(owner);
    int margin=int(r+pad+6*k+1);
    for(int y=pad;y<s.h-pad;y++){
        int ey=lo(y,s.h-1-y)-pad;
        for(int x=pad;x<s.w-pad;x++){
            if(ey>=8*k&&x==margin&&s.w>2*margin)x=s.w-margin;
            int ex=lo(x,s.w-1-x)-pad;
            float u=Liquid::positive(r-ex-.5f),v=Liquid::positive(r-ey-.5f);
            float d=r-sqrtf(u*u+v*v);
            // The coverage pixel belongs to the silhouette, never a white
            // highlight. Move reflections into the body on every DPI grid.
            if(d<=.5f||d>7*k)continue;
            float a=(1-Liquid::smooth(d/(7*k)))*Liquid::smooth((d-.5f)/(1.85f*k));
            float nx=(x<s.w/2?u:-u)/r,ny=(y<s.h/2?v:-v)/r;
            U& c=s.pixels[y*s.w+x];
            if(sample){
                int ax=pos.x+x-owner.left,ay=pos.y+y-owner.top;
                if(ax>=0&&ay>=0&&ax<wid(owner)&&ay<hgt(owner)){
                    auto tap=[&](float step){
                        int sx=limit(ax+int(nx*step*k),0,wid(owner)-1),sy=limit(ay+int(ny*step*k),0,hgt(owner)-1);
                        if(sameSize)return source->pixels[sy*source->w+sx]&0xffffff;
                        return source->pixels[int(int64_t(sy)*source->h/hgt(owner))*source->w+int(int64_t(sx)*source->w/wid(owner))]&0xffffff;
                    };
                    float bend=1.f+7.5f*a*a;
                    U nearRay=tap(bend-1.6f),farRay=tap(bend+1.6f),mid=tap(bend);
                    U split=(nearRay&0xff0000)|(mid&0xff00)|(farRay&0xff);
                    // A broad patch of dark content must not draw a dark rim
                    // around an otherwise light sheet.
                    float detail=Liquid::contrast(nearRay,farRay);
                    U ray=Liquid::mix(mid,split,.8f*detail);
                    c=Liquid::mix(c,ray,.53f*detail*a);
                }
            }
            float light=.52f+.22f*nx+.26f*ny;
            c=Liquid::mix(c,0xffffff,light*.15f*a);
        }
    }
}
// Build a shared backdrop from a coarse grid. Clamp to the nearest app pixel
// when part of a popover extends past its owner. No desktop reads.
bool backdrop(Surface& plate,bool glassy,bool& night,const Surface* image,RECT window,POINT pos,int dpi,int pad=0,RECT opaque={}){
    int width=plate.w,height=plate.h;
    bool hasImage=glassy&&image&&image->pixels&&wid(window)>0&&hgt(window)>0;
    if(!hasImage)background(plate,0,height,glassy);
    night=false;
    if(hasImage){
        GdiFlush();
        const int tile=hi(1,MulDiv(8,dpi,96));
        const bool sameSize=image->w==wid(window)&&image->h==hgt(window);
        int sum=0;
        for(int j=0;j<5;j++)for(int i=0;i<5;i++){
            int x=limit(pos.x+width*(2*i+1)/10-window.left,0,wid(window)-1);
            int y=limit(pos.y+height*(2*j+1)/10-window.top,0,hgt(window)-1);
            sum+=luminance(image->pixels[int(int64_t(y)*image->h/hgt(window))*image->w+int(int64_t(x)*image->w/wid(window))]);
        }
        night=sum<25*MenuStyle::shadeThreshold;
        auto sample=[&](int x,int y){
            // Refract towards the center before taking the wider scatter samples.
            int u=pos.x+x-window.left+(width/2-x)/23;
            int v=pos.y+y-window.top+(height/2-y)/23;
            int red=0,green=0,blue=0;
            for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
                int ax=u+i*tile/2,ay=v+j*tile/2;
                ax=limit(ax,0,wid(window)-1);ay=limit(ay,0,hgt(window)-1);
                int sx=sameSize?ax:int(int64_t(ax)*image->w/wid(window));
                int sy=sameSize?ay:int(int64_t(ay)*image->h/hgt(window));
                U c=image->pixels[sy*image->w+sx];
                red+=(c>>16)&255;green+=(c>>8)&255;blue+=c&255;
            }
            U c=U((red/25)<<16|(green/25)<<8|(blue/25));
            // Extend the owner's light for a few DIP only. Clamping its last
            // blue pixel across a taller menu used to produce a colored column.
            int outside=hi(hi(-u,u-wid(window)+1),hi(-v,v-hgt(window)+1));
            if(outside>0)c=Liquid::mix(c,night?0x28282a:0xeaeaeb,Liquid::smooth(outside/(tile*4.f)));
            return c;
        };
        U upper[72]{},lower[72]{};
        int cols=(width+tile-1)/tile+1;
        if(cols>int(ARRAYSIZE(upper)))return false;
        for(int i=0;i<cols;i++)upper[i]=sample(i*tile,0);
        for(int y=0;y<height;y+=tile){
            for(int i=0;i<cols;i++)lower[i]=sample(i*tile,y+tile);
            for(int j=0;j<tile&&y+j<height;j++){
                U left=blend(upper[0],lower[0],j*256/tile);
                for(int i=1;i<cols;i++){
                    U right=blend(upper[i],lower[i],j*256/tile);
                    // The magnifier overwrites these tiles with source pixels.
                    // Still advance the interpolation at both ends of the gap.
                    if(y+j>=opaque.top&&y+j<opaque.bottom&&(i-1)*tile>=opaque.left&&i*tile<=opaque.right){
                        left=right;continue;
                    }
                    if(left==right){
                        U solid=MenuStyle::frost(left,night);
                        for(int x=(i-1)*tile;x<lo(width,i*tile);x++)plate.pixels[(y+j)*width+x]=solid;
                        continue;
                    }
                    for(int k=0;k<tile;k++){
                        int x=(i-1)*tile+k;if(x>=width)break;
                        U& c=plate.pixels[(y+j)*width+x];
                        U blurred=blend(left,right,k*256/tile);
                        c=MenuStyle::frost(blurred,night);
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
    Keys::WheelSteps scroll;
    bool glassy=false,night=false,done=false,standalone=false,diffused=false;
    int contact=-1;
    ULONGLONG began=0;
    float from=0;
    // Pixels outside the moving highlight and its former position already
    // contain the final text, rounded edges and premultiplied shadow.
    bool rendered=false;
    int previousTop=0,previousBottom=0;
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
        auto extent=[&](LPCWSTR text,bool title=false){
            if(!text||!*text)return 0;
            int n=lstrlenW(text),w=n*px(MenuStyle::font);
            IDWriteTextLayout* layout=nullptr;
            if(format&&SUCCEEDED(typeLayer.writer->CreateTextLayout(text,n,format,4096,128,&layout))){
                DWRITE_TEXT_METRICS info{};
                if(SUCCEEDED(layout->GetMetrics(&info)))w=int(ceilf(info.widthIncludingTrailingWhitespace));
                // Hover and checked rows use the heavier face. Reserve both
                // advances so a highlighted row never gains an ellipsis.
                if(title&&SUCCEEDED(layout->SetFontWeight(DWRITE_FONT_WEIGHT_SEMI_BOLD,{0,UINT32(n)}))&&
                   SUCCEEDED(layout->GetMetrics(&info)))w=hi(w,int(ceilf(info.widthIncludingTrailingWhitespace)));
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
            content=hi(content,extent(a.title,true)+px(2)+(a.key?a.accel+px(MenuStyle::shortcutGap):0));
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
    bool arrange(HMENU menu,int scale,POINT anchor,RECT work){
        if(!layout(menu,scale))return false;
        if(place(anchor,work))return true;
        // A clipped second display may not fit even the compact rows.
        // Re-measure glyphs at the actual output size, never stretch a DIB.
        // Retain native menu scrolling for very small work areas.
        int minHeight=2*(9+MenuStyle::padding);
        for(int i=0;i<count;i++)minHeight+=rows[i].id?22:MenuStyle::gap;
        int fit=lo((hgt(work)-count/2-3)*96/minHeight,(wid(work)-4)*scale/width);
        int minimum=hi(96,scale*4/5);
        if(fit<minimum)fit=minimum;
        return fit<scale&&layout(menu,fit)&&place(anchor,work);
    }
    int hit(POINT p)const{
        if(p.x<pad||p.x>=width-pad)return -1;
        for(int i=0;i<count;i++)if(rows[i].id&&p.y>=rows[i].top&&p.y<rows[i].bottom)return i;
        return -1;
    }
    void wheel(int delta){
        int steps=scroll.consume(delta);
        for(int n=abs(steps);n>0;n--)step(steps<0?-1:1);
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
        rendered=false;standalone=!image||!image->pixels;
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
    static constexpr DWORD travelMs=152;
    float progress(ULONGLONG now)const{return began?Liquid::unit(float(now-began)/travelMs):1.f;}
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
        HDC dc=face.dc;float k=dpi/96.f;
        ULONGLONG now=opticsNow();
        float cy=hot<0?0:position(now,hot);
        int top=height,bottom=0;
        if(hot>=0){
            // Include the complete lens read footprint and focused label,
            // even during a jump from Home to End.
            int reach=(rows[hot].bottom-rows[hot].top+1)/2+px(7)+1;
            top=hi(0,lo(rows[hot].top,int(cy)-reach));
            bottom=lo(height,hi(rows[hot].bottom,int(cy)+reach));
        }
        int first=rendered?lo(top,previousTop):0,last=rendered?hi(bottom,previousBottom):height;
        previousTop=top;previousBottom=bottom;rendered=true;
        if(first>=last)return;
        // Never rasterize a fraction of a label in a new DirectWrite box.
        for(int i=0;i<count;i++){
            auto& row=rows[i];
            if(row.top<first&&row.bottom>first)first=row.top;
            if(row.top<last&&row.bottom>last)last=row.bottom;
        }
        GdiFlush();
        CopyMemory(face.pixels+first*width,plate.pixels+first*width,size_t(width)*(last-first)*4);
        float lensW=0,lensH=0;
        if(hot>=0){
            auto& a=rows[hot];
            float q=progress(now),travel=4*q*(1-q);
            bool down=pressed==hot;
            float force=down?.92f:.70f*travel;
            float h=a.bottom-a.top-(down?4:2)*k+travel*2*k;
            float w=width-2*inset-(down?3*k:0);
            lensW=w; lensH=h;
            float lean=contact<0?0:Liquid::unit(float(contact)/width)*2-1;
            MenuStyle::highlight(dc,width*.5f,cy,w,h,MenuStyle::corner*k,k,glassy,night,force,
                                 lean*(1-travel)+(center(hot)>=from?travel:-travel));
        }
        int left=pad+px(MenuStyle::left),right=width-pad-px(MenuStyle::right);
        for(int i=0;i<count;i++){
            auto& a=rows[i];if(!a.id||a.top>=last||a.bottom<=first)continue;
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
        typeLayer.flush(dc,{0,first,width,last});GdiFlush();
        // Premultiplied corners and a short, diffuse contact shadow. Keep
        // text opaque, even where the body transmits some background light.
        float radius=MenuStyle::radius*k;
        int shoulder=pad+int(ceilf(radius));
        for(int y=first;y<last;y++)for(int x=0;x<width;x++){
            // No coverage, shadow or lens math is needed in the opaque body.
            if(!(standalone&&glassy)&&x==shoulder&&y>=pad&&y<height-pad&&2*shoulder<width){
                U* row=face.pixels+y*width;
                for(int i=shoulder;i<width-shoulder;i++)row[i]|=0xff000000u;
                x=width-shoulder;
            }
            U& c=face.pixels[y*width+x];
            float u=Liquid::positive(pad+radius-lo(x,width-1-x)-.5f);
            float v=Liquid::positive(pad+radius-lo(y,height-1-y)-.5f);
            float d=sqrtf(u*u+v*v)-radius;
            // No contact shadow around the tray. Clear the entire outer
            // margin, including the cutouts of the four rounded corners.
            if(standalone&&d>=.5f){c=0;continue;}
            // Owner pixels are already refracted. Only transmit the system
            // backdrop when there is no app image. Protect glyphs and rim.
            int a=255;
            if(standalone&&glassy){
                // DWM has already diffused the live background. Transmit more
                // of it without sacrificing the contrast of ink or hot rows.
                int trans=diffused?102:MenuStyle::transmissionAlpha;
                if(hot>=0){
                    float dx=Liquid::positive(fabsf(x+.5f-width*.5f)-(lensW*.5f-MenuStyle::corner*k));
                    float dy=Liquid::positive(fabsf(y+.5f-cy)-(lensH*.5f-MenuStyle::corner*k));
                    float cover=Liquid::unit(.5f+MenuStyle::corner*k-sqrtf(dx*dx+dy*dy));
                    trans-=int(cover*trans/3);
                }
                a=MenuStyle::shellAlpha(c,trans);
            }
            if(d>-.5f){
                float cover=Liquid::unit(.5f-d),s=Liquid::unit(1-d/(pad+.1f));
                // Continuous falloff along the sides. A step at half
                // height used to leave a dark ledge beside the middle row.
                float down=Liquid::smooth(float(y)/height);
                float shadow=standalone?0.f:(4.f+11.f*down)*s*s;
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
    int before=s->hot,held=s->pressed,prior=s->contact;
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_LBUTTONUP||m==WM_RBUTTONUP){
        POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(m==WM_MOUSEMOVE&&pt.x==s->lastMouse.x&&pt.y==s->lastMouse.y)return 0;
        s->lastMouse=pt;s->hot=s->hit(pt);
        if(s->glassy&&s->hot>=0&&abs(pt.x-s->contact)>=s->px(10))s->contact=pt.x;
        if(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN){
            s->pressed=s->hot;
            if(pt.x<s->pad||pt.x>=s->width-s->pad||pt.y<s->pad||pt.y>=s->height-s->pad)s->done=true;
        }else if(m==WM_LBUTTONUP||m==WM_RBUTTONUP){
            if(s->pressed>=0&&s->hot==s->pressed){s->result=s->rows[s->hot].id;s->done=true;}
            else if(s->hot<0&&s->pressed>=0)s->done=true;
            s->pressed=-1;
        }
    }else if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){s->contact=-1;s->key(UINT(wp));}
    else if(m==WM_MOUSEWHEEL)s->wheel(GET_WHEEL_DELTA_WPARAM(wp));
    else return DefWindowProcW(w,m,wp,lp);
    if(!s->done&&s->hot!=before)s->retarget(w,before);
    if(!s->done&&(s->hot!=before||held!=s->pressed||(prior!=s->contact&&s->hot>=0))&&!s->present(w))s->done=true;
    return 0;
}
// System-only diffusion for menus without a frozen image. A clipped,
// non-activating background lives exactly as long as the command sheet.
// No screen capture, copied window pixels, polling or permanent worker.
struct SystemBackdrop {
    HWND window=nullptr;
    ~SystemBackdrop(){if(window&&IsWindow(window))DestroyWindow(window);}
    bool prepare(const Sheet& s,HWND owner){
        if(!s.standalone||!s.glassy||!allowed())return false;
        BOOL active=FALSE;
        if(FAILED(DwmIsCompositionEnabled(&active))||!active)return false;
        DWORD enabled=1,size=sizeof enabled;
        if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"EnableTransparency",RRF_RT_REG_DWORD,nullptr,&enabled,&size)==ERROR_SUCCESS&&!enabled)return false;
        // Keep the compositor's integer clip one physical pixel inside
        // the antialiased menu. Its outer fringe must never be exposed.
        int p=s.pad+1,w=s.width-2*p,h=s.height-2*p,d=s.px(2*MenuStyle::radius)-2;
        WNDCLASSW cls{};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=instance;
        cls.lpszClassName=L"fdSnap.Diffusion";
        if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
                 cls.lpszClassName,L"",WS_POPUP,s.pos.x+p,s.pos.y+p,w,h,owner,nullptr,instance,nullptr);
        if(!window)return false;
        unframe(window);
        HRGN clip=CreateRoundRectRgn(0,0,w+1,h+1,d,d);
        if(!clip)return false;
        if(!SetWindowRgn(window,clip,FALSE)){DeleteObject(clip);return false;}
        // DWMWA_SYSTEMBACKDROP_TYPE / DWMSBT_TRANSIENTWINDOW. The old SDK
        // doesn't declare them. No required imports from newer OS versions.
        int transient=3;
        MARGINS margins{-1,-1,-1,-1};
        if(SUCCEEDED(DwmSetWindowAttribute(window,38,&transient,sizeof transient))&&
           SUCCEEDED(DwmExtendFrameIntoClientArea(window,&margins)))return true;
        // Optional compositor blur on earlier systems. The static, slightly
        // translucent surface is usable even if this capability disappears.
        struct Accent {int state,flags;DWORD tint;int animation;} blur{3,0,0,0};
        struct Attribute {int id;void* data;SIZE_T bytes;} attr{19,&blur,sizeof blur};
        auto apply=(BOOL(WINAPI*)(HWND,Attribute*))GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                                  "SetWindowCompositionAttribute");
        return apply&&apply(window,&attr);
    }
};
bool running=false;
int show(HMENU menu,UINT flags,int x,int y,HWND owner,const Surface* pin){
    if(running||!menu||!IsWindow(owner))return 0;
    auto fallback=[&](){return TrackPopupMenu(menu,flags,x,y,0,owner,nullptr);};
    if(MenuStyle::needsSystemUI())return fallback();
    Sheet s;POINT anchor{x,y};
    MONITORINFO mi{sizeof mi};RECT area{};
    s.glassy=glass&&allowed();
    if(!GetMonitorInfoW(MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST),&mi)||
       !s.arrange(menu,dpiAt(anchor,owner),anchor,mi.rcWork))return fallback();
    GetWindowRect(owner,&area);
    if(!s.prepare(pin,area))return fallback();
    WNDCLASSW cls{};cls.lpfnWndProc=proc;cls.hInstance=instance;
    cls.lpszClassName=L"fdSnap.Menu";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return fallback();
    HWND prior=GetFocus();
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,cls.lpszClassName,
        L"fdSnap 菜单",WS_POPUP,s.pos.x,s.pos.y,s.width,s.height,owner,nullptr,instance,&s);
    if(!w)return fallback();
    unframe(w);
    SystemBackdrop backdrop;
    s.diffused=backdrop.prepare(s,owner);
    if(!s.present(w)){DestroyWindow(w);return fallback();}
    if(s.diffused)ShowWindow(backdrop.window,SW_SHOWNOACTIVATE);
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
