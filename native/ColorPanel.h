#pragma once
namespace Pref {extern Surface canvas;extern bool partial;}
namespace Ink {
constexpr int W=324,H=400;
constexpr int padTop=50,padBottom=240,hueY=281;
int dpi=96,held=-1,over=-1,focusId=-1;
bool optical=false,dim=false,typing=false,replace=true,invalid=false,shown=false;
WCHAR hex[7]{},status[48]{};
HSV hsv;
Surface face,plate,field,loupe;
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
int checkedIndex(){return contact.wells()&&contact.down?contact.prior:index;}
int checkedWell(bool mask){
    return owner&&!appearance&&mask==covering?checkedIndex():active(mask);
}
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
            success=parseClipboard(src,size,color);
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
    face.clear();plate.clear();field.clear();loupe.clear();fieldHue=-1;contact={};
    if(appearance)Pref::partial=false;
    dialog=nullptr;owner=nullptr;appearance=covering=false;held=over=focusId=-1;picking=typing=shown=false;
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
    if(parent==screen&&covering&&apply)Marks::clearFocus();
    const bool editingInk=parent==screen&&!appearance&&!covering;
    bool restore=GetForegroundWindow()==w||GetForegroundWindow()==parent;
    dialog=nullptr;shown=false;picking=false;
    if(GetCapture()==w)ReleaseCapture();
    DestroyWindow(w);release();
    if(IsWindow(parent)){
        if(editingInk&&apply){
            Marks::detachedColor=false;
            if(!editor)Marks::apply(106);
        }
        if(parent==screen&&editor)Draft::update(true);
        InvalidateRect(parent,nullptr,FALSE);
        if(restore)SetFocus(parent==screen&&editor?editor:parent);
    }
}
bool inactive(int id){return invalid&&(id==4||id==5||id==8);}
int at(POINT p){
    auto inside=[&](RECT a){return PtInRect(&a,p)!=0;};
    if(inside(rect(12,44,300,200)))return 1;
    if(inside(rect(12,265,300,31)))return 2;
    if(inside(rect(16,302,107,34)))return 3;
    if(inside(rect(127,302,86,34)))return 4;
    if(inside(rect(216,302,92,34)))return 5;
    if(owner==screen&&inside(rect(11,353,109,38)))return 6;
    if(inside(rect(136,353,80,38)))return 7;
    if(inside(rect(222,353,88,38)))return 8;
    for(int i=0;i<6;i++)if(inside(rect(66+32*i,6,32,37)))return 10+i;
    if(inside(rect(259,6,55,37)))return 9;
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
    if(!Popup::backdrop(plate,optical,dim,src,hostRect,location,dpi)){
        dim=false;Popup::background(plate,0,plate.h,optical);
    }
}
bool render(){
    backdrop();
    if(!plate.dc||(!face.dc&&!face.create(plate.w,plate.h)))return false;
    GdiFlush();CopyMemory(face.pixels,plate.pixels,plate.w*plate.h*4);
    auto dc=face.dc;float k=dpi/96.f;
    U ink=MenuStyle::text(dim),secondary=MenuStyle::muted(dim);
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
    auto circle=[&](float cx,float cy,float radius,U color){
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        float r=radius*k,x=cx*k-r,y=cy*k-r;
        SolidBrush paint(Color(0xff000000|color));
        g.FillEllipse(&paint,x,y,2*r,2*r);
        Pen border(dim?Color(67,255,255,255):Color(48,29,32,38),k);
        g.DrawEllipse(&border,x,y,2*r,2*r);
    };
    label(rect(12,7,48,35),appearance?L"界面":covering?L"遮盖":L"标注",14,ink,true);
    bool scrub=contact.wells();
    for(int i=0;i<6;i++){
        bool chosen=i==checkedIndex();
        circle(82.f+i*32,24,chosen?11:over==10+i?10:9,draft[i]);
    }
    if(scrub){
        float settled=(82+index*32)*k,lift=contact.lift;
        float cx=contact.down?contact.stripX:settled+(contact.stripX-settled)*lift;
        float width=(26+10*lift)*k,height=(25+6*lift)*k;
        if(optical&&lift>.01f)
            Liquid::lens(dc,cx,24*k,width,height,height*.5f,k,Liquid::Clear,lift,contact.dx*contact.drift());
        else if(!optical&&contact.down){
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen edge(Color(215,255,255,255),2*k);
            g.DrawEllipse(&edge,cx-12*k,12*k,24*k,24*k);
        }
    }
    {
        int slot=checkedIndex();
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        Theme::check(g,draft[slot],(82+32*slot)*k,24*k,k);
    }
    if(over==9||held==9||focusId==9)
        MenuStyle::highlight(dc,287*k,24*k,54*k,28*k,12*k,k,optical,dim,held==9?.9f:0);
    label(rect(258,6,58,36),L"还原",13,over==9?Theme::ink(ink,dim):secondary);
    RECT area=rect(16,padTop,292,padBottom-padTop);
    int width=wid(area),height=hgt(area);
    if(!field.dc&&!field.create(width,height+1)){typeLayer.used=0;return false;}
    if(hsv.h!=fieldHue){
        if(fieldHue<0){
            for(int x=0;x<width;x++)field.pixels[width*height+x]=rgb(x/float(width-1),.87f,.98f);
        }
        fieldHue=hsv.h;
        U hue=rgb(hsv.h,1,1);
        for(int x=0;x<width;x++)field.pixels[x]=blend(0xffffff,hue,MulDiv(x,256,width-1));
        for(int y=1;y<height;y++){
            int weight=MulDiv(y,256,height-1);
            for(int x=0;x<width;x++)field.pixels[y*width+x]=blend(field.pixels[x],0,weight);
        }
    }
    // One full-resolution row shared by the entire hue strip. The field owns
    // a spare scanline, so a drag needs no scratch allocation per frame.
    U* spectrum=field.pixels+width*height;
    auto surface=[&](RECT a,int rad,bool hue){
        GdiFlush();
        int r=px(rad);
        for(int y=0;y<hgt(a);y++){
            int v=hi(0,r-lo(y,hgt(a)-1-y));
            U* line=face.pixels+(a.top+y)*face.w+a.left;
            const U* source=hue?spectrum:field.pixels+y*width;
            if(!v){CopyMemory(line,source,width*sizeof(U));continue;}
            for(int x=0;x<wid(a);x++){
                int u=hi(0,r-lo(x,wid(a)-1-x));
                U color=source[x];
                line[x]=u&&v?Liquid::mix(line[x],color,r+.5f-sqrtf(float(u*u+v*v))):color;
            }
        }
    };
    surface(area,17,false);surface(rect(16,274,292,13),6,true);
    // The two axes move continuously between dots, even near black or white.
    float u=16+291*hsv.s,v=padTop+(padBottom-padTop-1)*(1-hsv.v);
    float amount=contact.part==1?contact.lift:0,hueLift=contact.part==2?contact.lift:0;
    float vx=contact.dx*contact.drift(),vy=contact.dy*contact.drift();
    {
        // Direct coverage avoids 345 separate brush changes and ellipse draws.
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
            int left=hi(0,int(x-radius-1)),right=lo(face.w,int(x+radius+1));
            int top=hi(0,int(y-radius-1)),bottom=lo(face.h,int(y+radius+1));
            for(int py=top;py<bottom;py++)for(int px=left;px<right;px++){
                float a=px+.5f-x,b=py+.5f-y;
                float coverage=Liquid::unit(radius+.5f-sqrtf(a*a+b*b));
                U& pixel=face.pixels[py*face.w+px];
                pixel=Liquid::mix(pixel,tone,coverage*strength);
            }
        }
    }
    auto cursor=[&](float x,float y,float intensity,bool pad){
        float r=(pad?5.1f:7.4f)+intensity*(pad?1.3f:2.3f);
        if(intensity>.01f&&optical){
            // A raised lens refracts the dots and hue track, without tinting the value under the pointer.
            float w=(2*r+intensity*(25+fabsf(vx)*9))*k;
            float h=(2*r+intensity*((pad?25:9)+fabsf(vy)*9))*k;
            float cx=x*k,cy=y*k;
            Liquid::lens(dc,cx,cy,w,h,fminf(w,h)*.5f,k,Liquid::Clear,intensity,vx);
        }
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        // The open center exposes the exact sample even close to white.
        Pen edge(Color(255,255,255),2.1f*k);
        float radius=r*k;
        g.DrawEllipse(&edge,x*k-radius,y*k-radius,2*radius,2*radius);
        if(pad&&hsv.v>.77f&&Theme::light(hsv.color())>.64f){
            Pen inner(Color(140,96,107,125),k);
            radius-=1.5f*k;
            g.DrawEllipse(&inner,x*k-radius,y*k-radius,2*radius,2*radius);
        }
    };
    cursor(u,v,amount,true);
    cursor(16+291*hsv.h,hueY-.5f,hueLift,false);
    int values[]={int(hsv.h*360+.5f),int(hsv.s*100+.5f),int(hsv.v*100+.5f)};
    const WCHAR* channels[]={L"色相",L"饱和度",L"明度"};
    for(int i=0;i<3;i++){
        WCHAR reading[14];StringCchPrintfW(reading,14,i?L"%d%%":L"%d°",values[i]);
        int x=13+100*i;
        label(rect(x,242,51,28),channels[i],12,secondary);
        label(rect(x+44,242,45,28),reading,13,ink,true);
    }
    auto button=[&](int id,RECT a,LPCWSTR name){
        bool disabled=inactive(id);
        bool active=held==id&&over==id&&!disabled,primary=id==8;
        if(active)InflateRect(&a,-px(1),-px(1));
        bool hot=!disabled&&(active||over==id||focusId==id);
        if(disabled){
            capsule(a,dim?0xffffff:0x404655,16,dim?20:12);
            label(a,name,MenuStyle::font,secondary);return;
        }
        if(!primary&&hot){
            MenuStyle::highlight(dc,(a.left+a.right)*.5f,(a.top+a.bottom)*.5f,float(wid(a)),float(hgt(a)),
                                 16*k,k,optical,dim,active?.85f:0.f);
        }else{
            U bg=primary?(dim?Theme::ink(0xdfe5ee,true):Theme::primary(0x282c33)):(dim?0xffffff:0x404655);
            capsule(a,bg,16,primary?244:dim?29:20);
            if(optical&&active)
                Liquid::lens(dc,(a.left+a.right)*.5f,(a.top+a.bottom)*.5f,float(wid(a)),float(hgt(a)),16*k,k,
                             dim?Liquid::Segment:Liquid::Primary,.85f);
        }
        label(a,name,MenuStyle::font,primary?(dim?0x16191d:0xfcfcff):hot?Theme::ink(ink,dim):ink,primary||hot);
    };
    WCHAR line[64];StringCchPrintfW(line,64,L"#%s%s",hex,typing&&!replace?L"│":L"");
    U preview=draft[index];
    capsule(rect(16,302,107,34),ink,11,typing?236:90);
    capsule(rect(17,303,105,32),preview,10);
    label(rect(16,302,107,34),line,14,darkText(preview)?0x090a0b:0xffffff,true);
    button(4,rect(128,302,85,34),L"复制 HEX");
    button(5,rect(218,302,90,34),L"复制 RGB");
    if(*status||invalid)label(rect(12,340,300,16),invalid?L"请填写 3 或 6 位十六进制色值":status,11,secondary);
    if(owner==screen)button(6,rect(16,356,103,32),L"从截图取色");
    else label(rect(10,356,122,32),appearance?L"仅改变界面颜色":L"点色位可编辑",12,secondary);
    button(7,rect(138,356,78,32),L"取消");button(8,rect(222,356,86,32),L"完成");
    // Use the same short keyboard marker as the confirmation dialogs.
    if(focusId>0){
        int x=0,y=0;
        switch(focusId){
        case 10:x=82+32*index;y=40;break;
        case 9:x=287;y=41;break;
        case 1:x=162;y=45;break;
        case 2:x=162;y=294;break;
        case 3:case 4:case 5:x=focusId==3?69:focusId==4?170:263;y=338;break;
        case 6:case 7:case 8:x=focusId==6?67:focusId==7?177:265;y=391;break;
        }
        capsule(rect(x-8,y,16,3),Theme::ink(ink,dim),1);
    }
    typeLayer.flush(dc,face.bounds());GdiFlush();
    return true;
}
void roundFrame(bool premultiply){
    float r=MenuStyle::radius*dpi/96.f;
    for(int j=0;j<face.h;j++){
        U* line=face.pixels+j*face.w;
        float y=Liquid::positive(r-lo(j,face.h-j-1)-.5f);
        int start=y>0?int(ceilf(r)):0;
        for(int i=start;i<face.w-start;i++)line[i]|=0xff000000;
        for(int i=0;i<start;i++)for(int side=0;side<2;side++){
            U& c=line[side?face.w-1-i:i];
            float x=Liquid::positive(r-i-.5f);
            float dist=r+.5f-sqrtf(float(x*x+y*y));
            int a=int(255*Liquid::unit(dist)+.5f);
            c=(U(a)<<24)|(premultiply?blend(0,c,a+(a==255)):(c&0xffffff));
        }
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
    if(inactive(id))return;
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
void tabFocus(bool backwards){
    constexpr int order[]={10,9,1,2,3,4,5,6,7,8};
    constexpr int count=ARRAYSIZE(order);
    int i=0;
    while(i<count&&order[i]!=focusId)++i;
    if(i==count)i=backwards?0:count-1;
    do{
        i=(i+(backwards?-1:1)+count)%count;
        focusId=order[i];
    }while((focusId==6&&owner!=screen)||inactive(focusId));
    typing=focusId==3;replace=true;over=-1;
}
void keyDown(UINT key){
    bool ctrl=GetKeyState(VK_CONTROL)<0;
    if(key==VK_ESCAPE){dismiss(false);return;}
    if(held>0)return;
    if(key==VK_TAB){tabFocus(GetKeyState(VK_SHIFT)<0);return;}
    if(key==VK_RETURN||key==VK_SPACE){
        if(focusId>=4&&focusId<=9)activate(focusId);
        else if(key==VK_RETURN)activate(8);
        return;
    }
    if(ctrl&&key=='C'){activate(4);return;}
    if(ctrl&&key=='V'){
        if(pasteColor()){focusId=3;typing=true;sync();}
        else StringCchCopyW(status,48,L"请粘贴 HEX 或 RGB 色值");
        return;
    }
    if(ctrl&&key=='A'){focusId=3;typing=replace=true;return;}
    if(ctrl)return;
    if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)key=key-VK_NUMPAD0+'0';
    if(key==VK_BACK||key==VK_DELETE||(key>='0'&&key<='9')||(key>='A'&&key<='F')){
        focusId=3;status[0]=0;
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
        int step=key==VK_LEFT||key==VK_DOWN?-1:1;
        if(focusId==10){select(limit(index+step,0,5));return;}
        if(focusId==2)hsv.h=Liquid::unit(hsv.h+step/360.f);
        else{
            focusId=1;typing=false;
            if(key==VK_LEFT||key==VK_RIGHT)hsv.s=Liquid::unit(hsv.s+step*.01f);
            else hsv.v=Liquid::unit(hsv.v+step*.01f);
        }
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
    if(msg==WM_KEYDOWN){
        if((lp&(1LL<<30))&&(key==VK_RETURN||key==VK_SPACE))return 0;
        keyDown(UINT(key));if(dialog)InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_LBUTTONDOWN){
        int id=at(p);if(id<0||inactive(id))return 0;
        held=id;
        focusId=-1;over=held;
        SetCapture(w);contact.begin(held,p);typing=held==3;drag(p);InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_MOUSEMOVE){
        int id=at(p);if(over<0){TRACKMOUSEEVENT tr{sizeof tr,TME_LEAVE,w,0};TrackMouseEvent(&tr);}
        SetCursor(LoadCursorW(nullptr,id==1?IDC_CROSS:id==3?IDC_IBEAM:id<0||inactive(id)?IDC_ARROW:IDC_HAND));
        if(held==1||held==2||(held>=10&&held<=15))drag(p);else if(id==over)return 0;
        over=id;InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(msg==WM_LBUTTONUP&&held>0){
        int id=held;drag(p);contact.end();held=-1;
        if(GetCapture()==w)ReleaseCapture();
        if(id>=10&&id<=15){
            if(at(p)<10||at(p)>15)select(contact.prior);
            else if(index!=contact.prior)live(); // Repaint the owner after the preview becomes the checked slot.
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
    if(parent==screen&&!theme&&!mask&&(Marks::focused()||Marks::typing>=0)){
        U paint=Marks::focused()?Marks::items[Marks::focus].color:
            Marks::detachedColor?Marks::items[Marks::typing].color:wells[markInk];
        for(int i=0;i<6;i++)if(wells[i]==paint){slot=i;break;}
        draft[slot]=paint;
    }
    select(slot<0?maskIndex:slot);
    if(sample){beginSample();return;}
    paint();
    if(!face.dc){dismiss(false);say(parent,L"无法绘制调色盘。");return;}
    if(testing)return;
    ShowWindow(dialog,SW_SHOWNORMAL);SetForegroundWindow(dialog);SetFocus(dialog);shown=true;
}
void takeSample(bool use){
    if(!picking)return;
    picking=false;loupe.clear();
    if(use){
        GdiFlush();
        hsv.set(frame.pixels[sampleAt.y*frame.w+sampleAt.x]&0xffffff);sync();
    }
    InvalidateRect(screen,nullptr,FALSE);
    paint();if(!face.dc){dismiss(false);return;}
    if(testing)return;
    ShowWindow(dialog,SW_SHOWNORMAL);SetForegroundWindow(dialog);SetFocus(dialog);shown=true;
}
RECT lensRect(int* scale=nullptr){
    auto monitor=displayFor(sampleAt);
    RECT a{},bounds=frame.bounds();
    if(!IntersectRect(&a,&monitor.area,&bounds))a=bounds;
    int d=limit(lo(monitor.dpi,lo(wid(a)*96/148,hgt(a)*96/196)),72,192);
    if(scale)*scale=d;
    int width=MulDiv(148,d,96),height=MulDiv(196,d,96),gap=MulDiv(22,d,96);
    if(width>wid(a)||height>hgt(a))return {};
    auto place=[&](int point,int start,int end,int size){
        int next=point+gap+size<=end?point+gap:point-gap-size;
        return limit(next,start,end-size);
    };
    int x=place(sampleAt.x,a.left,a.right,width),y=place(sampleAt.y,a.top,a.bottom,height);
    return {x,y,x+width,y+height};
}
void magnify(HDC dc){
    int scale=96;RECT r=lensRect(&scale);
    if(IsRectEmpty(&r)||!RectVisible(dc,&r))return;
    auto dip=[&](int v){return MulDiv(v,scale,96);};
    if((!loupe.dc||loupe.w!=wid(r)||loupe.h!=hgt(r))&&!loupe.create(wid(r),hgt(r)))return;
    // Only diffuse the shell. The sample and every enlarged pixel come
    // from the frozen source, independent of theme and overlay contents.
    int cell=(loupe.w-2*dip(6))/13,span=cell*13;
    int left=(loupe.w-span)/2,top=dip(8);
    int inner=dip(9);
    RECT opaque{left+inner,top,left+span-inner,top+span};
    bool dark=false;
    GdiFlush();
    if(!Popup::backdrop(loupe,optical,dark,&frame,frame.bounds(),{r.left,r.top},scale,0,opaque))return;
    auto coverage=[](int x,int y,int w,int h,int radius){
        float u=Liquid::positive(radius-lo(x,w-1-x)-.5f);
        float v=Liquid::positive(radius-lo(y,h-1-y)-.5f);
        return radius+.5f-sqrtf(u*u+v*v);
    };
    for(int j=0;j<13;j++)for(int i=0;i<13;i++){
        int sx=limit(sampleAt.x+i-6,0,frame.w-1),sy=limit(sampleAt.y+j-6,0,frame.h-1);
        U c=frame.pixels[sy*frame.w+sx]&0xffffff;
        for(int y=j*cell;y<(j+1)*cell;y++){
            U* row=loupe.pixels+(top+y)*loupe.w+left;
            for(int x=i*cell;x<(i+1)*cell;x++){
                if((x<inner||x>=span-inner)&&(y<inner||y>=span-inner))
                    row[x]=Liquid::mix(row[x],c,coverage(x,y,span,span,inner));
                else row[x]=c;
            }
        }
    }
    RECT center{left+6*cell,top+6*cell,left+7*cell,top+7*cell};
    FrameRect(loupe.dc,&center,(HBRUSH)GetStockObject(BLACK_BRUSH));InflateRect(&center,-1,-1);
    FrameRect(loupe.dc,&center,(HBRUSH)GetStockObject(WHITE_BRUSH));
    U color=frame.pixels[sampleAt.y*frame.w+sampleAt.x]&0xffffff;
    int baseline=loupe.h-dip(36);
    {
        Graphics g(loupe.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        SolidBrush fill(Theme::paint(color));Pen line(Theme::paint(MenuStyle::text(dark),55),1.f);
        int x=dip(30),y=baseline-dip(6),d=dip(12);
        g.FillEllipse(&fill,x,y,d,d);g.DrawEllipse(&line,x,y,d,d);
    }
    WCHAR hexValue[48];format(color,false,hexValue);
    typeLayer.add({dip(49),baseline-dip(12),loupe.w,baseline+dip(12)},hexValue,dip(14),MenuStyle::text(dark),true);
    WCHAR pos[48],info[64];coords(pos);
    StringCchPrintfW(info,64,L"%s  %s",selected?L"选区":L"屏幕",pos);
    typeLayer.add({dip(4),loupe.h-dip(26),loupe.w-dip(4),loupe.h-dip(5)},info,dip(12),MenuStyle::muted(dark),false,DT_CENTER);
    typeLayer.flush(loupe.dc,{0,top+span,loupe.w,loupe.h});
    GdiFlush();
    int radius=dip(MenuStyle::radius);
    for(int y=0;y<loupe.h;y++){
        for(int x=0;x<loupe.w;x++){
            if(y>radius&&y<loupe.h-radius-1&&x==radius+1)x=loupe.w-radius-1;
            float a=coverage(x,y,loupe.w,loupe.h,radius);
            if(a>2)continue;
            U& pixel=loupe.pixels[y*loupe.w+x];
            U behind=frame.pixels[(r.top+y)*frame.w+r.left+x];
            pixel=Liquid::mix(behind,blend(pixel,MenuStyle::text(dark),int(32*Liquid::unit(2-a))),a);
        }
    }
    BitBlt(dc,r.left,r.top,loupe.w,loupe.h,loupe.dc,0,0,SRCCOPY);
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
        if(msg==WM_MOUSEMOVE&&sampleAt.x==p.x&&sampleAt.y==p.y)return true;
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
