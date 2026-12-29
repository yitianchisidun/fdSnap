#pragma once
// Annotations live only for this capture. History stores changes to individual
// objects, never another screenshot per mouse gesture.
namespace Marks {
enum Type { Box, Oval, Arrow, Line, Number, Triangle, Diamond, Highlight, Spotlight, Magnifier, Types, Freehand, Cover, Caption };
constexpr const wchar_t* titles[]={L"矩形",L"椭圆",L"箭头",L"直线",L"序号",L"三角",L"菱形",L"荧光",L"聚光",L"放大"};
int &type=markKind,&ink=markInk;
int sequence=1;
constexpr int capacity=512,undoDepth=64;
struct Payload {
    int refs=1,count=0,room=0;
    POINT* path=nullptr;
    WCHAR* text=nullptr;
    ~Payload(){
        if(path)HeapFree(GetProcessHeap(),0,path);
        if(text){SecureZeroMemory(text,(lstrlenW(text)+1)*sizeof(WCHAR));HeapFree(GetProcessHeap(),0,text);}
    }
    bool add(POINT p){
        if(count==room){
            if(room>=131072)return false;
            int next=hi(32,room*2);
            auto mem=path?HeapReAlloc(GetProcessHeap(),0,path,next*sizeof(POINT)):
                          HeapAlloc(GetProcessHeap(),0,next*sizeof(POINT));
            if(!mem)return false;
            path=(POINT*)mem;room=next;
        }
        path[count++]=p;return true;
    }
};
struct Shared {
    Payload* ptr=nullptr;
    Shared()=default;
    Shared(const Shared& b){*this=b;}
    Shared& operator=(const Shared& b){
        if(b.ptr)++b.ptr->refs;
        if(ptr&&!--ptr->refs)delete ptr;
        ptr=b.ptr;return *this;
    }
    ~Shared(){if(ptr&&!--ptr->refs)delete ptr;}
};
struct Object {
    int kind=-1,size=0,number=0,mode=0,grain=0;
    U color=0;
    POINT a{},b{};
    RECT clip{},pathBox{};
    Shared data;
    bool exists()const{return kind>=0;}
    bool fixed()const{return kind==Cover&&mode!=1&&mode!=2;}
    bool samples()const{return kind==Magnifier||(kind==Cover&&!fixed());}
    bool segment()const{return kind==Line||kind==Arrow||kind==Highlight;}
    bool path()const{return kind==Cover||kind==Freehand;}
    int radius()const{return hi(28,19+size*3)/2+(number>99?5:0);}
    RECT box()const{
        if(kind==Number){int r=radius();return {a.x-r,a.y-r,a.x+r,a.y+r};}
        return between(a,b);
    }
    RECT damage()const{
        if(!exists())return {};
        if(kind==Spotlight)return clip;
        RECT r=box(),area{};
        int p=kind==Highlight?hi(10,3*size):kind==Arrow?hi(14,4*size):kind==Caption?0:size/2+4;
        InflateRect(&r,p,p);
        IntersectRect(&area,&r,&clip);return area;
    }
    PenStroke::Point inkPoint(int i)const{
        POINT p=data.ptr->path[i];
        return {a.x+double(p.x-pathBox.left)*(b.x-a.x)/hi(1,wid(pathBox)),
                a.y+double(p.y-pathBox.top)*(b.y-a.y)/hi(1,hgt(pathBox))};
    }
    POINT point(int i)const{
        POINT p=data.ptr->path[i];
        auto project=[](int x,int start,int end,int l,int r){
            return l+MulDiv(x-start,r-l,hi(1,end-start));
        };
        return {project(p.x,pathBox.left,pathBox.right,a.x,b.x),
                project(p.y,pathBox.top,pathBox.bottom,a.y,b.y)};
    }
};
Object items[capacity],pending;
int count=0,focus=-1,typing=-1;
bool detachedColor=false;
int priorFont=0,priorInk=0;
int checkedColor();
int widthFor(int,int);
void apply(int,bool live=false);
RECT original{};
struct Change {int id=-1,serial=1;Object other;};
struct Stack {
    Change list[undoDepth]{};
    int n=0;
    void clear(){while(n)list[--n]={};}
    void push(const Change& change){
        if(n==undoDepth){
            for(int i=1;i<n;i++)list[i-1]=list[i];
            --n;
        }
        list[n++]=change;
    }
} older,newer;
bool focused(){return focus>=0&&focus<count&&items[focus].exists();}
void clearFocus(){
    if(screen&&focused())redrawPart(items[focus].damage());
    focus=-1;
}
void reset(){
    clearFocus();typing=-1;
    for(int i=0;i<count;i++)items[i]={};
    count=0;pending={};older.clear();newer.clear();history.clear();
    sequence=1;original={};
}
// Grow the pristine backing only when the user edits outside the earlier crop.
// A crop change alone must never move a stroke or reveal a covered pixel.
bool begin(RECT clip){
    RECT area=clip;
    if(history.dc){
        UnionRect(&area,&clip,&original);
        if(EqualRect(&area,&original))return true;
    }
    Surface next;
    if(!next.take(frame,area))return false;
    if(history.dc&&!BitBlt(next.dc,original.left-area.left,original.top-area.top,history.w,history.h,history.dc,0,0,SRCCOPY)){
        next.clear();return false;
    }
    GdiFlush();history.clear();history=next;original=area;return true;
}
void warn(){
    if(!testing)say(screen,L"暂时无法调整标注，已保留原有内容。请缩小选区或保存当前截图。");
}
void shape(Surface& target,const Object& item,Surface& source){
    int mode=item.kind,size=item.size,number=item.number;
    POINT a=item.a,b=item.b;
    U paint=item.color;RECT area=item.clip;
    int l=lo(a.x,b.x),t=lo(a.y,b.y),w=hi(1,abs(a.x-b.x)),h=hi(1,abs(a.y-b.y));
    if(item.segment()||mode==Box||mode==Triangle||mode==Diamond){
        using PenStroke::Point;
        PenStroke::Painter pen(target,area,mode==Highlight?hi(13,size*5):size,paint,false,mode==Highlight?104:255);
        if(item.segment()){
            Point start=PenStroke::at(a),tip=PenStroke::at(b);
            pen.segment(start,tip);
            if(mode!=Arrow)return;
            double vx=b.x-a.x,vy=b.y-a.y,n=sqrt(vx*vx+vy*vy);
            if(n<1)return;
            double s=fmin(fmax(12.,size*4.6),n*.65)/n;
            Point p{b.x-vx*s,b.y-vy*s};
            pen.segment(tip,{p.x+vy*s*.49,p.y-vx*s*.49});
            pen.segment(tip,{p.x-vy*s*.49,p.y+vx*s*.49});
            return;
        }
        double x=l,y=t,r=x+w,bottom=y+h,mx=x+w*.5,my=y+h*.5;
        Point pts[]={{x,y},{r,y},{r,bottom},{x,bottom}};
        if(mode!=Box){
            pts[0]={mx,y};pts[1]={r,mode==Diamond?my:bottom};
            pts[2]={mode==Diamond?mx:x,bottom};pts[3]={x,my};
        }
        int n=mode==Triangle?3:4;
        for(int i=0;i<n;i++)pen.segment(pts[i],pts[(i+1)%n]);
        return;
    }
    Graphics g(target.dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetClip(Rect(area.left,area.top,wid(area),hgt(area)));
    Color col(0xff000000u|paint);
    Pen pen(col,float(size));
    if(mode==Oval)g.DrawEllipse(&pen,l,t,w,h);
    if(mode==Number){
        WCHAR s[12];StringCchPrintfW(s,12,L"%d",number);
        float d=hi(28,int(19+size*3))+(number>99?10:0);
        SolidBrush back(col),fg(Ink::darkText(paint)?Color(24,24,25):Color(255,255,255));
        g.FillEllipse(&back,a.x-d/2,a.y-d/2,d,d);
        Font font(L"Segoe UI",d*(number>99?.37f:.54f),FontStyleBold,UnitPixel);
        StringFormat fmt;fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.DrawString(s,-1,&font,PointF(float(a.x),float(a.y)),&fmt,&fg);
    }
    if(mode==Spotlight){
        GraphicsPath path;path.AddEllipse(l,t,w,h);auto state=g.Save();
        g.SetClip(&path,CombineModeExclude);SolidBrush shade(Color(85,10,13,20));
        g.FillRectangle(&shade,int(area.left),int(area.top),wid(area),hgt(area));g.Restore(state);
        g.DrawEllipse(&pen,l,t,w,h);
    }
    if(mode==Magnifier&&source.dc){
        GraphicsPath path;path.AddEllipse(l,t,w,h);auto state=g.Save();g.SetClip(&path,CombineModeIntersect);
        Bitmap src(source.w,source.h,source.w*4,PixelFormat32bppRGB,(BYTE*)source.pixels);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(&src,Rect(l,t,w,h),l-area.left+w/4,t-area.top+h/4,hi(1,w/2),hi(1,h/2),UnitPixel);
        g.Restore(state);g.DrawEllipse(&pen,l,t,w,h);
    }
}

// Render against the original capture, in creation order. The presentation DIB
// is scratch on the UI thread. Publish the dirty pixels only after all passes
// succeed, so failed allocation cannot expose a partially redrawn selection.
bool draw(Surface& target,const Object& item){
    if(item.kind==Caption){
        return typeLayer.paragraph(target,item.box(),item.data.ptr->text,item.size,item.color);
    }
    if(item.kind==Freehand){
        PenStroke::Painter pen(target,item.clip,item.size,item.color);
        int n=item.data.ptr->count;
        for(int i=0;i<n;i++)pen.add(item.inkPoint(i),i+1==n);
        return true;
    }
    Surface sample;
    bool filter=item.kind==Cover&&!item.fixed();
    if((filter||item.kind==Magnifier)&&!sample.take(target,item.clip))return false;
    if(item.kind==Cover){
        BrushMask paint;
        if(filter)paint.begin(item.mode,item.grain);
        POINT from=item.point(0);
        for(int j=0;j<item.data.ptr->count;j++){
            POINT to=item.point(j);
            maskStroke(target,item.clip,from,to,&paint,nullptr,item.size,item.color,&sample);
            from=to;
        }
    }else{
        shape(target,item,sample);
    }
    sample.clear();return true;
}
bool compose(RECT dirty,int replace=-1,const Object& value={}){
    if(IsRectEmpty(&dirty))return true;
    if(!history.dc||!base.dc)return false;
    int total=hi(count,replace+1);
    auto at=[&](int i)->const Object&{return i==replace?value:items[i];};
    // A moving lower layer may change distant pixels inside a lens or a
    // blur. Propagate their output bounds forward, then their inputs back.
    for(int i=replace+1;i<total;i++){
        const auto& o=at(i);
        if(!o.samples())continue;
        RECT a=o.damage(),r{},source=a;
        if(o.kind==Cover)InflateRect(&source,2*o.grain,2*o.grain);
        if(IntersectRect(&r,&source,&dirty))UnionRect(&dirty,&dirty,&a);
    }
    RECT read=dirty;
    // Sampling tools need the layers below them, including outside the damage.
    for(int i=total-1;i>=0;i--){
        auto& o=at(i);RECT a=o.damage(),r{};
        if(o.samples()&&IntersectRect(&r,&a,&read))
            UnionRect(&read,&read,&o.clip);
    }
    if(!BitBlt(base.dc,read.left,read.top,wid(read),hgt(read),history.dc,read.left-original.left,read.top-original.top,SRCCOPY))return false;
    for(int i=0;i<total;i++){
        auto& o=at(i);RECT a=o.damage(),r{};
        if(IntersectRect(&r,&a,&read)&&!draw(base,o))return false;
    }
    GdiFlush();
    for(int j=dirty.top;j<dirty.bottom;j++)
        CopyMemory(frame.pixels+j*frame.w+dirty.left,base.pixels+j*base.w+dirty.left,wid(dirty)*4);
    redrawPart(dirty);return true;
}
RECT damage(const Object& old,const Object& next){
    RECT a=old.damage(),b=next.damage(),r{};
    UnionRect(&r,&a,&b);return r;
}
void refresh(){
    if(strip.dc){material(strip,bar,night,false);redrawPart(bar);}
    if(panel.dc){material(panel,pane,panelNight,true);redrawPart(pane);}
}
bool commit(int id,const Object& value,bool rendered=false){
    if(id<0||id>=capacity)return false;
    if(value.exists()&&!begin(value.clip))return false;
    if(!rendered&&!compose(damage(items[id],value),id,value))return false;
    older.push({id,sequence,items[id]});newer.clear();
    if(!items[id].exists()&&value.kind==Number)sequence=sequence%999+1;
    items[id]=value;count=hi(count,id+1);
    while(count&&!items[count-1].exists())--count;
    if(!count){history.clear();original={};}
    freeText();changed=count!=0;
    return true;
}
bool step(bool forward){
    Stack& src=forward?newer:older;
    if(!src.n||typing>=0)return false;
    auto& change=src.list[src.n-1];int id=change.id;
    if(change.other.exists()&&!begin(change.other.clip))return false;
    if(!compose(damage(items[id],change.other),id,change.other))return false;
    clearFocus();
    auto& dest=forward?older:newer;
    dest.push({id,sequence,items[id]});
    items[id]=change.other;sequence=change.serial;change={};--src.n;
    while(count&&!items[count-1].exists())--count;
    count=hi(count,items[id].exists()?id+1:0);
    if(!count){history.clear();original={};}
    freeText();changed=count!=0;
    return true;
}
Surface brushSource;
PenStroke::Painter* livePen=nullptr;
void endStroke(){
    delete livePen;livePen=nullptr;
    pending={};brushSource.clear();edit.clear();
}
bool start(POINT p){
    endStroke();
    if(count>=capacity||!begin(region)){warn();return false;}
    Object& o=pending;
    o.clip=region;o.a=o.b=p;o.color=palette[ink];o.size=thickness;
    o.kind=tool==ShapeTool?type:tool==Mask?Cover:Freehand;
    o.number=sequence;
    if(o.path()){
        o.data.ptr=new Payload;
        if(o.kind==Freehand)livePen=new PenStroke::Painter(frame,region,o.size,o.color);
        if(o.kind==Cover){
            o.size=diam;o.mode=style;o.grain=grain;o.color=Ink::solid();
            if(!o.fixed()){
                edit.begin(style,grain);
                if(!edit.cache||!brushSource.take(frame,region)){
                    // Never silently use unfiltered pixels as a cover.
                    o.mode=0;edit.clear();o.color=Ink::maskDefaults[0];
                }
            }
        }
    }
    freeText();return true;
}
void abort(){
    if(pending.exists()&&!compose(pending.damage()))warn();
    endStroke();
}
bool brushPoint(POINT p,bool last=false){
    auto& o=pending;
    bool repeat=o.data.ptr->count&&p.x==previous.x&&p.y==previous.y;
    if(!repeat&&!o.data.ptr->add(p))return false;
    o.a={lo(o.a.x,p.x),lo(o.a.y,p.y)};o.b={hi(o.b.x,p.x),hi(o.b.y,p.y)};
    o.pathBox=between(o.a,o.b);
    RECT r=livePen?livePen->add(PenStroke::at(p),last):
                   maskStroke(frame,region,previous,p,&edit,nullptr,o.size,o.color,&brushSource);
    previous=p;
    if(!IsRectEmpty(&r))InvalidateRect(screen,&r,FALSE);
    return true;
}
bool update(POINT p){
    p.x=limit(p.x,region.left,region.right-1);p.y=limit(p.y,region.top,region.bottom-1);
    if(Keys::down(Keys::Constrain)&&(type==Box||type==Oval||type==Triangle||type==Diamond)){
        int d=lo(abs(p.x-down.x),abs(p.y-down.y));
        p={down.x+(p.x<down.x?-d:d),down.y+(p.y<down.y?-d:d)};
    }
    Object next=pending;next.b=p;
    if(!compose(damage(pending,next),count,next))return false;
    pending=next;previous=p;return true;
}
void finish(){
    if(pending.exists()&&commit(count,pending,true)){
        if(pending.kind<Types)focus=count-1;
    }else{abort();warn();}
    endStroke();
}
}
