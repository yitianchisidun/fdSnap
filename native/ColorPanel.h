#pragma once
namespace Pref {extern Surface canvas;extern bool partial;}
namespace Ink {
constexpr int W=324,H=400;
constexpr int padTop=50,padBottom=240,hueY=281;
int dpi=96,held=-1,over=-1;
bool optical=false,dim=false,typing=false,replace=true,invalid=false,shown=false;
WCHAR hex[7]{},status[48]{};
HSV hsv;
Surface face,plate,field;
float fieldHue=-1;
// Only the contact and its neighbourhood spring back. The sampled HSV is never interpolated.
struct Contact {
    float lift=0,from=0,dx=0,dy=0;
    int part=0,prior=0;
    float stripX=0;
    bool wells()const{return part==3;}
    ULONGLONG start=0,travel=0;
    POINT last{};
    bool down=false,animated=false;
    void wake(){
        if(animated&&!testing&&!SetTimer(dialog,9,15,nullptr))animated=false;
    }
    void begin(int which,POINT p){
        if(which>=10&&which<=15){which=3;prior=index;stripX=float(p.x);}
        if(which!=1&&which!=2&&which!=3)return;
        if(part!=which)lift=0;
        part=which;last=p;from=lift;down=true;start=travel=opticsNow();dx=dy=0;
        animated=motion()&&Popup::allowed();wake();if(!animated)lift=1;
    }
    void update(POINT p){
        if(!down||!animated||(last.x==p.x&&last.y==p.y))return;
        auto now=opticsNow();
        float span=fmaxf(7.f,float(now-travel))*dpi/96.f;
        dx=tanhf((p.x-last.x)/span);dy=part==1?tanhf((p.y-last.y)/span):0.f;
        last=p;travel=now;wake();
    }
    void end(){
        if(!down)return;
        from=lift;down=false;start=opticsNow();wake();
        if(!animated){lift=0;part=0;}
    }
    bool tick(ULONGLONG now){
        if(!animated||!part)return false;
        float t=Liquid::unit(float(now-start)/(down?118.f:205.f));
        if(down)lift=from+(1-from)*(1-powf(1-t,3));
        else lift=from*(1-Liquid::smooth(t))*(1-.23f*sinf(t*6.28318f));
        if(t>=1&&!down)part=0;
        return t<1||now-travel<120;
    }
    float drift()const{return animated?1-Liquid::smooth(float(opticsNow()-travel)/120.f):0;}
} contact;
POINT location{};
int px(int dip){return MulDiv(dip,dpi,96);}
RECT rect(int x,int y,int w,int h){return {px(x),px(y),px(x+w),px(y+h)};}
void rainbow(HDC dc,int x,int y,int radius,bool mask){
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    float r=float(radius);
    for(int i=0;i<48;i++){
        Pen pen(Color(0xff000000u|rgb(i/48.f,.84f,.98f)),r*.41f);
        g.DrawArc(&pen,x-r*.78f,y-r*.78f,r*1.56f,r*1.56f,i*7.5f-90,11.f);
    }
    SolidBrush fill(Color(0xff000000u|current(mask)));g.FillEllipse(&fill,x-r*.42f,y-r*.42f,r*.84f,r*.84f);
}
void format(U color,bool components,WCHAR* dst){
    if(components)StringCchPrintfW(dst,48,L"rgb(%u, %u, %u)",(color>>16)&255,(color>>8)&255,color&255);
    else StringCchPrintfW(dst,48,L"#%06X",color&0xffffff);
}
void coords(WCHAR* text){
    POINT rel=sampleAt;
    if(selected){rel.x-=region.left;rel.y-=region.top;}
    else ClientToScreen(screen,&rel);
    StringCchPrintfW(text,48,L"%ld, %ld",rel.x,rel.y);
}
bool copyColor(HWND w,U color,bool components,bool point=false){
    WCHAR text[48];if(point)coords(text);else format(color,components,text);
    if(testing)return false;
    int bytes=(lstrlenW(text)+1)*sizeof(WCHAR);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,bytes);auto dst=GlobalLock(mem);
    if(!dst){if(mem)GlobalFree(mem);return false;}
    CopyMemory(dst,text,bytes);GlobalUnlock(mem);
    bool ok=false;
    if(OpenClipboard(w)){ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem);CloseClipboard();}
    if(!ok)GlobalFree(mem);return ok;
}
bool pasteColor(){
    if(testing||!OpenClipboard(dialog))return false;
    auto data=GetClipboardData(CF_UNICODETEXT);
    bool success=false;U color=0;
    if(data){
        size_t size=GlobalSize(data)/sizeof(WCHAR);
        const auto src=(const WCHAR*)GlobalLock(data);
        if(src){
            size_t n=0;while(n<8&&n<size&&src[n])n++;
            if(n<8&&n<size)success=parse(src,color);
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    if(success)hsv.set(color);
    return success;
}
void live(){
    if(owner==prefs&&owner){if(appearance)Pref::partial=false;InvalidateRect(prefs,nullptr,FALSE);}
    if(owner==screen&&owner){
        if(editor)Draft::update(true);
        if(panel.dc)redrawPart(pane);
    }
}
void sync(bool resetField=true){
    draft[index]=hsv.color();status[0]=0;invalid=false;
    if(resetField){
        StringCchPrintfW(hex,7,L"%06X",draft[index]);
        replace=true;
    }
    live();
}
void select(int i){index=i;hsv.set(draft[i]);sync();typing=false;}
void release(){
    face.clear();plate.clear();field.clear();fieldHue=-1;contact={};
    if(appearance)Pref::partial=false;
    dialog=nullptr;owner=nullptr;appearance=covering=false;held=over=-1;picking=typing=shown=false;
}
void dismiss(bool apply){
    HWND w=dialog,parent=owner;
    if(!w)return;
    if(apply){
        if(invalid)return;
        static_assert(ARRAYSIZE(draft)==Theme::count);
        U* colors=appearance?Theme::colors:covering?covers:wells;
        int& selectedIndex=appearance?Theme::slot:covering?maskIndex:markInk;
        U backup[6];CopyMemory(backup,colors,sizeof backup);
        int prior=selectedIndex,previousStyle=style;
        selectedIndex=index;CopyMemory(colors,draft,sizeof draft);
        if(covering)style=4;
        if(!remember()){
            selectedIndex=prior;style=previousStyle;CopyMemory(colors,backup,sizeof backup);
            StringCchCopyW(status,48,L"保存失败，请重试");return;
        }
        if(appearance)Theme::select(index);
    }
    bool restore=GetForegroundWindow()==w||GetForegroundWindow()==parent;
    dialog=nullptr;shown=false;picking=false;
    if(GetCapture()==w)ReleaseCapture();
    DestroyWindow(w);release();
    if(IsWindow(parent)){
        if(parent==screen&&editor)Draft::update(true);
        InvalidateRect(parent,nullptr,FALSE);
        if(restore)SetFocus(parent==screen&&editor?editor:parent);
    }
}
int at(POINT p){
    auto inside=[&](RECT a){return PtInRect(&a,p)!=0;};
    if(inside(rect(12,44,300,200)))return 1;
    if(inside(rect(12,265,300,31)))return 2;
    if(inside(rect(16,302,107,34)))return 3;
    if(inside(rect(127,302,86,34)))return 4;
    if(inside(rect(216,302,92,34)))return 5;
    if(inside(rect(11,353,107,38)))return 6;
    if(inside(rect(136,353,80,38)))return 7;
    if(inside(rect(222,353,88,38)))return 8;
    for(int i=0;i<6;i++)if(inside(rect(66+32*i,6,32,37)))return 10+i;
    if(inside(rect(263,6,51,37)))return 9;
    return -1;
}
void drag(POINT p){
    contact.update(p);
    if(held>=10&&held<=15){
        contact.stripX=float(limit(p.x,px(82),px(242)));
        int next=limit((MulDiv(p.x,96,dpi)-66)/32,0,5);
        if(index!=next||invalid)select(next);
        return;
    }
    if(held==1){
        hsv.s=Liquid::unit(float(p.x-px(16))/(px(308)-px(16)-1));
        hsv.v=1-Liquid::unit(float(p.y-px(padTop))/(px(padBottom)-px(padTop)-1));
    }else if(held==2)hsv.h=Liquid::unit(float(p.x-px(16))/(px(308)-px(16)-1));
    else return;
    if(hsv.color()!=draft[index]||invalid||typing)sync();
}
void backdrop(){
    if(plate.dc)return;
    if(!plate.create(px(W),px(H)))return;
    // Build one frosted plate from app-owned pixels. Never read other windows.
    RECT hostRect{};
    const Surface* src=nullptr;
    if(optical&&GetWindowRect(owner,&hostRect)){
        if(owner==screen)src=&frame;
        else if(owner==prefs)src=&Pref::canvas;
        else{
            auto pin=(Pins::Pin*)GetWindowLongPtrW(owner,GWLP_USERDATA);
            if(pin&&pin->window==owner)src=&pin->image;
        }
    }
    bool sample=src&&src->dc&&wid(hostRect)>0&&hgt(hostRect)>0;
    const int x0=location.x-hostRect.left,y0=location.y-hostRect.top;
    int pitch=plate.w;
    GdiFlush();
    // Choose once per open. Scrubbing across dark hues must not flip the panel theme.
    dim=false;
    if(sample&&owner!=prefs){
        int sum=0;
        for(int j=0;j<5;j++)for(int i=0;i<5;i++){
            int x=limit(MulDiv(x0+pitch*(2*i+1)/10,src->w,wid(hostRect)),0,src->w-1);
            int y=limit(MulDiv(y0+plate.h*(2*j+1)/10,src->h,hgt(hostRect)),0,src->h-1);
            sum+=luminance(src->pixels[y*src->w+x]);
        }
        dim=owner==screen&&panel.dc?panelNight:sum<25*108;
    }
    for(int y=0;y<plate.h;y++)for(int x=0;x<pitch;x++){
        U tint=0xe9ebef;
        if(sample){
            int u=limit(MulDiv(x0+x,src->w,wid(hostRect)),0,src->w-1);
            int v=limit(MulDiv(y0+y,src->h,hgt(hostRect)),0,src->h-1);
            U incoming=src->pixels[v*src->w+u]&0xffffff;
            tint=dim?blend(0x343842,incoming,96-22*y/plate.h)
                    :blend(0xd6dbe4,incoming,112-39*y/plate.h);
        }
        plate.pixels[y*pitch+x]=tint;
    }
    if(sample){
        int r=px(8);
        for(int pass=0;pass<2;pass++)for(int k=0;k<2;k++){
            int n=k?plate.h:pitch,rows=k?pitch:plate.h,inc=k?pitch:1;
            U line[1024];
            for(int j=0;j<rows;j++){
                U* start=plate.pixels+j*(k?1:pitch);
                int a=0,b=0,c=0;
                for(int i=-r;i<n+r;i++){
                    U v=start[limit(i,0,n-1)*inc];a+=v>>16;b+=(v>>8)&255;c+=v&255;
                    if(i>=r){
                        int d=2*r+1;
                        line[i-r]=(a/d<<16)|(b/d<<8)|(c/d);
                        v=start[hi(i-2*r,0)*inc];a-=v>>16;b-=(v>>8)&255;c-=v&255;
                    }
                }
                for(int i=0;i<n;i++)start[i*inc]=line[i];
            }
        }
    }
}
bool render(){
    backdrop();
    if(!plate.dc||(!face.dc&&!face.create(plate.w,plate.h)))return false;
    GdiFlush();CopyMemory(face.pixels,plate.pixels,plate.w*plate.h*4);
    auto dc=face.dc;float k=dpi/96.f;
    if(optical){
        U pigment=rgb(hsv.h,.44f,.94f);
        for(int y=0;y<face.h;y++){
            int strength=12+int(19*(1-Liquid::smooth(y/float(face.h))));
            for(int x=0;x<face.w;x++){
                U& c=face.pixels[y*face.w+x];
                c=blend(c,pigment,strength*x/face.w);
            }
        }
    }
    U ink=dim?0xf7f8fa:0x1d2026,secondary=dim?0xdde0e6:0x424854;
    auto label=[&](RECT a,LPCWSTR text,int size=13,U color=0xf6f7fa,bool bold=false){
        typeLayer.add(a,text,px(size),color,bold,DT_CENTER);
    };
    auto capsule=[&](RECT a,U color,int radius,int alpha=255){
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        int x=a.left,y=a.top,r=a.right-1,b=a.bottom-1,d=lo(px(2*radius),lo(b-y,r-x));
        GraphicsPath path;
        path.AddArc(x,y,d,d,180,90);path.AddArc(r-d,y,d,d,270,90);
        path.AddArc(r-d,b-d,d,d,0,90);path.AddArc(x,b-d,d,d,90,90);path.CloseFigure();
        SolidBrush fill(Color((U(alpha)<<24)|color));g.FillPath(&fill,&path);
    };
    auto circle=[&](float cx,float cy,float radius,U color,bool cursor){
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        float r=radius*k,x=cx*k-r,y=cy*k-r;
        SolidBrush paint(Color(0xff000000|color));
        g.FillEllipse(&paint,x,y,2*r,2*r);
        Pen border(cursor?Color(156,28,29,33):dim?Color(67,255,255,255):Color(54,29,32,38),cursor?3*k:k);
        g.DrawEllipse(&border,x,y,2*r,2*r);
        if(cursor){
            Pen edge(Color(255,255,255),2*k);
            g.DrawEllipse(&edge,x,y,2*r,2*r);
        }
    };
    label(rect(12,7,48,35),appearance?L"界面":covering?L"遮盖":L"标注",14,ink,true);
    bool scrub=contact.wells();
    for(int i=0;i<6;i++){
        bool chosen=i==index&&!scrub;
        circle(82.f+i*32,24,chosen?11:over==10+i?10:9,draft[i],chosen);
    }
    if(scrub){
        float settled=(82+index*32)*k,lift=contact.lift;
        float cx=contact.down?contact.stripX:settled+(contact.stripX-settled)*lift;
        float width=(26+10*lift)*k,height=(25+6*lift)*k;
        if(optical&&lift>.01f){
            Liquid::Flow flow;flow.follow(cx,24*k,width,height,k,lift,contact.dx);
            flow.apply(dc);Liquid::lens(dc,cx,24*k,width,height,height*.5f,k,Liquid::Dark,lift,contact.dx);
        }
        circle(cx/k,24,11+lift,draft[index],true);
    }
    label(rect(258,6,58,36),L"还原",13,over==9?ink:secondary);
    RECT area=rect(16,padTop,292,padBottom-padTop);
    int width=wid(area),height=hgt(area);
    if(!field.dc&&!field.create(width,height)){typeLayer.used=0;return false;}
    if(hsv.h!=fieldHue){
        fieldHue=hsv.h;
        U hue=rgb(hsv.h,1,1);
        for(int x=0;x<width;x++){
            U top=blend(0xffffff,hue,MulDiv(x,256,width-1));
            for(int y=0;y<height;y++)field.pixels[y*width+x]=blend(top,0,MulDiv(y,256,height-1));
        }
    }
    auto surface=[&](RECT a,int rad,bool hue){
        GdiFlush();
        int r=px(rad);
        for(int y=0;y<hgt(a);y++)for(int x=0;x<wid(a);x++){
            int u=hi(0,r-lo(x,wid(a)-1-x)),v=hi(0,r-lo(y,hgt(a)-1-y));
            U color=hue?rgb(x/float(wid(a)-1),.87f,.98f):field.pixels[y*width+x];
            auto& dst=face.pixels[(a.top+y)*face.w+a.left+x];
            if(optical&&!hue)color=blend(color,dst,dim?28:10);
            dst=u&&v?Liquid::mix(dst,color,r+.5f-sqrtf(float(u*u+v*v))):color;
        }
    };
    surface(area,17,false);surface(rect(16,274,292,13),6,true);
    // The two axes move continuously between dots, even near black or white.
    float u=16+291*hsv.s,v=padTop+(padBottom-padTop-1)*(1-hsv.v);
    float amount=contact.part==1?contact.lift:0,hueLift=contact.part==2?contact.lift:0;
    float vx=contact.dx*contact.drift(),vy=contact.dy*contact.drift();
    {
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        SolidBrush dot(Color(255,255,255));
        for(int j=0;j<15;j++)for(int i=0;i<23;i++){
            float x=24+12.5f*i,y=57.5f+j*12.5f,dx=u-x,dy=v-y;
            float axis=1-Liquid::smooth(fminf(fabsf(dx),fabsf(dy))/10.5f);
            float close=Liquid::unit(1-(dx*dx+dy*dy)/3800.f),pull=amount*close*close;
            float radius=(.88f+1.03f*axis+.74f*pull)*k;
            x=(x+pull*(.24f*dx-3*vx))*k;
            y=(y+pull*(.24f*dy-3*vy))*k;
            U c=field.pixels[limit(int(y)-area.top,0,height-1)*width+limit(int(x)-area.left,0,width-1)];
            float l=((c>>16)*54+(c>>8&255)*183+(c&255)*19)/65280.f;
            float strength=Liquid::unit(.35f+axis*.63f+pull*.19f);
            U tone=Liquid::mix(0xffffff,0x121820,Liquid::smooth((l-.6f)/.22f));
            dot.SetColor(Color((U(strength*255)<<24)|tone));
            g.FillEllipse(&dot,x-radius,y-radius,2*radius,2*radius);
        }
    }
    auto cursor=[&](float x,float y,float intensity,U color,bool pad){
        float r=(pad?5.1f:7.4f)+intensity*(pad?1.3f:2.3f);
        if(intensity>.01f&&optical){
            // A raised lens refracts the dots and hue track, without tinting the value under the pointer.
            float w=(2*r+intensity*(25+fabsf(vx)*9))*k;
            float h=(2*r+intensity*((pad?25:9)+fabsf(vy)*9))*k;
            float cx=x*k,cy=y*k;
            Liquid::Flow distortion;
            distortion.follow(cx,cy,w,h,k,intensity,vx,vy);
            distortion.apply(dc,true);
            Liquid::lens(dc,cx,cy,w,h,fminf(w,h)*.5f,k,Liquid::Dark,intensity,vx);
        }
        if(pad){
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            SolidBrush halo(Color(45,16,18,22)),white(Color(255,255,255));
            float a=(r+1.3f)*k;
            g.FillEllipse(&halo,x*k-a,y*k-a,2*a,2*a);
            g.FillEllipse(&white,(x-r)*k,(y-r)*k,2*r*k,2*r*k);
        }else circle(x,y,r,color,true);
    };
    cursor(u,v,amount,hsv.color(),true);
    cursor(16+291*hsv.h,hueY-.5f,hueLift,rgb(hsv.h,1,1),false);
    int values[]={int(hsv.h*360+.5f),int(hsv.s*100+.5f),int(hsv.v*100+.5f)};
    const WCHAR* channels[]={L"色相",L"饱和度",L"明度"};
    for(int i=0;i<3;i++){
        WCHAR reading[14];StringCchPrintfW(reading,14,i?L"%d%%":L"%d°",values[i]);
        int x=13+100*i;
        label(rect(x,242,51,28),channels[i],12,secondary);
        label(rect(x+44,242,45,28),reading,13,ink,true);
    }
    auto button=[&](int id,RECT a,LPCWSTR name){
        bool active=held==id,primary=id==8;
        if(active)InflateRect(&a,-px(1),-px(1));
        U bg=primary?(dim?Theme::ink(0xdfe5ee,true):Theme::primary(0x282c33)):(dim?0xffffff:0x404655);
        capsule(a,bg,16,primary?244:dim?(active?60:over==id?48:29):(active?49:over==id?34:20));
        if(optical&&active)
            Liquid::lens(dc,(a.left+a.right)*.5f,(a.top+a.bottom)*.5f,float(wid(a)),float(hgt(a)),16*k,k,
                         Liquid::Dark,.85f);
        label(a,name,13,primary?(dim?0x16191d:0xfcfcff):ink,primary);
    };
    WCHAR line[64];StringCchPrintfW(line,64,L"#%s%s",hex,typing&&!replace?L"│":L"");
    U preview=invalid?0x682929:draft[index];
    capsule(rect(16,302,107,34),ink,11,typing?236:90);
    capsule(rect(17,303,105,32),preview,10);
    label(rect(16,302,107,34),line,14,darkText(preview)?0x090a0b:0xffffff,true);
    button(4,rect(128,302,85,34),L"复制 HEX");
    button(5,rect(218,302,90,34),L"复制 RGB");
    if(*status||invalid)label(rect(12,338,300,16),invalid?L"请填写 3 或 6 位十六进制色值":status,11,invalid?(dim?0xffb3a9:0x942819):secondary);
    if(owner==screen)button(6,rect(16,356,103,32),L"从截图取色");
    else label(rect(10,356,122,32),appearance?L"仅改变界面颜色":L"点色位可编辑",12,secondary);
    button(7,rect(138,356,78,32),L"取消");button(8,rect(222,356,86,32),L"完成");
    typeLayer.flush(dc,face.bounds());GdiFlush();
    return true;
}
void roundFrame(bool premultiply){
    int r=px(22);
    for(int j=0;j<face.h;j++)for(int i=0;i<face.w;i++){
        U& c=face.pixels[j*face.w+i];
        int x=hi(0,r-lo(i,face.w-i-1)),y=hi(0,r-lo(j,face.h-j-1));
        if(x&&y){
            float dist=r+.5f-sqrtf(float(x*x+y*y));
            int a=int(255*Liquid::unit(dist)+.5f);
            c=(U(a)<<24)|(premultiply?blend(0,c,a+(a==255)):(c&0xffffff));
        }else c|=0xff000000;
    }
}
void paint(){
    if(!dialog||picking||!render())return;
    roundFrame(true);
    POINT src{};SIZE s{face.w,face.h};BLENDFUNCTION mix{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    UpdateLayeredWindow(dialog,nullptr,&location,&s,face.dc,&src,0,&mix,ULW_ALPHA);
}
void takeSample(bool use);
void beginSample(){
    if(owner!=screen||!frame.dc)return;
    picking=true;shown=false;
    if(!testing){ShowWindow(dialog,SW_HIDE);SetForegroundWindow(screen);SetFocus(screen);}
    GetCursorPos(&sampleAt);ScreenToClient(screen,&sampleAt);
    sampleAt.x=limit(sampleAt.x,0,frame.w-1);sampleAt.y=limit(sampleAt.y,0,frame.h-1);
    InvalidateRect(screen,nullptr,FALSE);
}
void activate(int id){
    if(id!=3)typing=false;
    if(id==3){typing=replace=true;return;}
    if(id==7){dismiss(false);return;}
    if(id==8){dismiss(true);return;}
    if(id>=10&&id<=15){select(id-10);return;}
    if(id==9){hsv.set(appearance?Theme::defaults[index]:covering?maskDefaults[index]:defaults[index]);sync();return;}
    if(id==6){beginSample();return;}
    if(invalid)return;
    if(id==4||id==5){
        bool ok=copyColor(dialog,draft[index],id==5);
        StringCchCopyW(status,48,ok?L"已复制色值":L"无法写入剪贴板，请重试");
    }
}
void keyDown(UINT key){
    bool ctrl=GetKeyState(VK_CONTROL)<0;
    if(key==VK_ESCAPE){dismiss(false);return;}
    if(held>0)return;
    if(key==VK_RETURN){activate(8);return;}
    if(ctrl&&key=='C'){activate(4);return;}
    if(ctrl&&key=='V'){
        if(pasteColor())sync();else {invalid=true;typing=replace=true;}
        return;
    }
    if(ctrl&&key=='A'){typing=replace=true;return;}
    if(key==VK_TAB){typing=replace=true;return;}
    if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)key=key-VK_NUMPAD0+'0';
    if(key==VK_BACK||key==VK_DELETE||(key>='0'&&key<='9')||(key>='A'&&key<='F')){
        if(!typing||replace)hex[0]=0;
        int n=lstrlenW(hex);typing=true;replace=false;
        if(key==VK_BACK||key==VK_DELETE){if(n)hex[n-1]=0;}
        else if(n<6){hex[n]=WCHAR(key);hex[n+1]=0;}
        U color=0;
        invalid=!parse(hex,color);
        if(!invalid){hsv.set(color);sync(false);}
        return;
    }
    if(key>=VK_LEFT&&key<=VK_DOWN){
        if(key==VK_LEFT||key==VK_RIGHT)hsv.s=Liquid::unit(hsv.s+(key==VK_LEFT?-.01f:.01f));
        else hsv.v=Liquid::unit(hsv.v+(key==VK_DOWN?-.01f:.01f));
        sync();
    }
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM key,LPARAM lp){
    POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(msg==WM_CREATE)Keys::commandWindow(w);
    if(msg==WM_ERASEBKGND)return TRUE;
    if(msg==WM_NCDESTROY&&w==dialog)release();
    if(w!=dialog)return DefWindowProcW(w,msg,key,lp);
    if(msg==WM_ACTIVATE&&LOWORD(key)==WA_INACTIVE&&shown&&!picking){PostMessageW(w,WM_CLOSE,0,0);return 0;}
    if(msg==WM_CLOSE){if(!picking)dismiss(false);return 0;}
    if(msg==WM_PAINT){ValidateRect(w,nullptr);paint();return 0;}
    if(msg==WM_TIMER&&key==9){
        if(!contact.tick(opticsNow()))KillTimer(w,9);
        InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_CAPTURECHANGED||msg==WM_CANCELMODE){
        if(held>=10&&held<=15)select(contact.prior);
        contact.end();held=-1;InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_SETCURSOR)return TRUE;
    if(msg==WM_MOUSELEAVE){over=-1;InvalidateRect(w,nullptr,FALSE);return 0;}
    if(msg==WM_KEYDOWN){keyDown(UINT(key));if(dialog)InvalidateRect(w,nullptr,FALSE);return 0;}
    if(msg==WM_LBUTTONDOWN){
        held=at(p);if(held<0)return 0;
        SetCapture(w);contact.begin(held,p);typing=held==3;drag(p);InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_MOUSEMOVE){
        int id=at(p);if(over<0){TRACKMOUSEEVENT tr{sizeof tr,TME_LEAVE,w,0};TrackMouseEvent(&tr);}
        SetCursor(LoadCursorW(nullptr,id==1?IDC_CROSS:id==3?IDC_IBEAM:id<0?IDC_ARROW:IDC_HAND));
        if(held==1||held==2||(held>=10&&held<=15))drag(p);else if(id==over)return 0;
        over=id;InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_LBUTTONUP&&held>0){
        int id=held;drag(p);contact.end();held=-1;
        if(GetCapture()==w)ReleaseCapture();
        if(id>=10&&id<=15){
            if(at(p)<10||at(p)>15)select(contact.prior);
        }else if(at(p)==id)activate(id);
        if(dialog)InvalidateRect(w,nullptr,FALSE);
        return 0;
    }
    return DefWindowProcW(w,msg,key,lp);
}
void show(HWND parent,POINT anchor,bool sample,bool mask,bool theme){
    if(dialog){if(!picking)SetForegroundWindow(dialog);return;}
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"fdSnapColor";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    MONITORINFO info{sizeof info};
    GetMonitorInfoW(MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST),&info);
    RECT work=info.rcWork;
    auto query=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
    int scale=query?int(query(parent)):96;
    if(parent==screen)scale=testing?toolDpi:displayFor(pointerPx).dpi;
    dpi=limit(lo(scale,lo((wid(work)-12)*96/W,(hgt(work)-12)*96/H)),72,192);
    int x=anchor.x+px(21),y=anchor.y-px(H/2);
    if(x+px(W)+5>work.right)x=anchor.x-px(W+21);
    location={limit(x,work.left+4,work.right-px(W)-4),limit(y,work.top+4,work.bottom-px(H)-4)};
    DWORD flags=WS_EX_LAYERED|WS_EX_TOOLWINDOW;
#ifdef FDSNAP_VISUAL_TEST
    flags=WS_EX_LAYERED|WS_EX_APPWINDOW;
#endif
    if(GetWindowLongPtrW(parent,GWL_EXSTYLE)&WS_EX_TOPMOST)flags|=WS_EX_TOPMOST;
    dialog=CreateWindowExW(flags,wc.lpszClassName,L"fdSnap 调色盘",WS_POPUP,location.x,location.y,px(W),px(H),parent,nullptr,instance,nullptr);
    if(!dialog){say(parent,L"无法打开调色盘。");return;}
    optical=glass&&Popup::allowed();covering=mask;appearance=theme;
    int slot=theme?hi(0,Theme::slot):mask?active(true):markInk;
    owner=parent;CopyMemory(draft,theme?Theme::colors:mask?covers:wells,sizeof draft);
    select(slot<0?maskIndex:slot);
    if(sample){beginSample();return;}
    paint();
    if(!face.dc){dismiss(false);say(parent,L"无法绘制调色盘。");return;}
    if(testing)return;
    ShowWindow(dialog,SW_SHOWNORMAL);SetForegroundWindow(dialog);SetFocus(dialog);shown=true;
}
void takeSample(bool use){
    if(!picking)return;
    picking=false;
    if(use){
        GdiFlush();
        hsv.set(frame.pixels[sampleAt.y*frame.w+sampleAt.x]&0xffffff);sync();
    }
    InvalidateRect(screen,nullptr,FALSE);
    paint();if(!face.dc){dismiss(false);return;}
    if(testing)return;
    ShowWindow(dialog,SW_SHOWNORMAL);SetForegroundWindow(dialog);SetFocus(dialog);shown=true;
}
RECT lensRect(){
    POINT p=sampleAt;
    int n=px(148),h=px(196),gap=px(22);
    int x=p.x+n+gap<frame.w?p.x+gap:p.x-n-gap;
    int y=p.y+h+gap<frame.h?p.y+gap:p.y-h-gap;
    x=limit(x,0,hi(0,frame.w-n));y=limit(y,0,hi(0,frame.h-h));
    return {x,y,x+n,y+h};
}
void magnify(HDC dc){
    RECT r=lensRect();
    int m=px(6),cell=hi(2,(wid(r)-m*2)/13),span=cell*13;
    int x=r.left+(wid(r)-span)/2,y=r.top+m;
    SetDCBrushColor(dc,RGB(31,33,38));FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    GdiFlush();
    for(int j=0;j<13;j++)for(int i=0;i<13;i++){
        int sx=limit(sampleAt.x+i-6,0,frame.w-1),sy=limit(sampleAt.y+j-6,0,frame.h-1);
        U c=frame.pixels[sy*frame.w+sx];
        RECT a{x+i*cell,y+j*cell,x+(i+1)*cell,y+(j+1)*cell};
        SetDCBrushColor(dc,RGB((c>>16)&255,(c>>8)&255,c&255));FillRect(dc,&a,(HBRUSH)GetStockObject(DC_BRUSH));
        if(i==6&&j==6){
            FrameRect(dc,&a,(HBRUSH)GetStockObject(BLACK_BRUSH));InflateRect(&a,-1,-1);
            FrameRect(dc,&a,(HBRUSH)GetStockObject(WHITE_BRUSH));
        }
    }
    WCHAR hexValue[48];format(frame.pixels[sampleAt.y*frame.w+sampleAt.x],false,hexValue);
    RECT caption{r.left,y+span,r.right,r.bottom-px(22)};
    typeLayer.add(caption,hexValue,px(14),0xffffff,true,DT_CENTER);
    WCHAR pos[48],info[64];coords(pos);
    StringCchPrintfW(info,64,L"%s  %s",selected?L"选区":L"屏幕",pos);
    typeLayer.add({r.left,caption.bottom-px(3),r.right,r.bottom-px(4)},info,px(12),0xced2de,false,DT_CENTER);
    typeLayer.flush(dc,r);
}
bool handle(UINT msg,WPARAM vk,POINT p){
    if(!dialog||owner!=screen)return false;
    if(!picking){
        // A click outside the picker cancels it without accidentally adding a stroke or committing text.
        if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN){dismiss(false);return true;}
        return false;
    }
    if(msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP){
        SetCursor(LoadCursorW(nullptr,IDC_CROSS));
        RECT old=lensRect();
        sampleAt={limit(p.x,0,frame.w-1),limit(p.y,0,frame.h-1)};
        RECT now=lensRect();
        InvalidateRect(screen,&old,FALSE);InvalidateRect(screen,&now,FALSE);
        if(msg==WM_LBUTTONUP)takeSample(true);
        return true;
    }
    if(msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN){
        int command=Keys::event(Keys::Sampling,vk);
        if(command==Keys::PickCancel)takeSample(false);
        else if(command==Keys::PickAccept)takeSample(true);
        else if(command==Keys::PickHex||command==Keys::PickRGB||command==Keys::PickPoint){
            if(copyColor(screen,frame.pixels[sampleAt.y*frame.w+sampleAt.x],command==Keys::PickRGB,command==Keys::PickPoint))dismiss(false);
            else say(screen,L"剪贴板正忙，请重试。");
        }else{
            RECT old=lensRect();
            sampleAt.x=limit(sampleAt.x+(command==Keys::PickRight)-(command==Keys::PickLeft),0,frame.w-1);
            sampleAt.y=limit(sampleAt.y+(command==Keys::PickDown)-(command==Keys::PickUp),0,frame.h-1);
            RECT now=lensRect();
            InvalidateRect(screen,&old,FALSE);InvalidateRect(screen,&now,FALSE);
        }
        return true;
    }
    if(msg==WM_RBUTTONUP){takeSample(false);return true;}
    return msg==WM_MOUSEWHEEL;
}
}
