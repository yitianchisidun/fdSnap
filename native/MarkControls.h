#pragma once
namespace Marks {
constexpr int body=16,firstTip=17,lastTip=18;
int handle=0;
bool moved=false,editOnClick=false;
Object preview;
POINT anchor{};
bool occludesBadge(const RECT& box){
    RECT r{};
    if(!IntersectRect(&r,&region,&box))return false;
    if(editor&&IntersectRect(&r,&draftRect,&box))return true;
    for(int i=0;i<count;i++){
        if(i==typing||!items[i].exists())continue;
        RECT area=(i==focus&&dragKind==objectDrag?preview:items[i]).box();
        InflateRect(&area,6,6);
        if(IntersectRect(&r,&area,&box))return true;
    }
    return false;
}
int toolFor(const Object& o){
    return o.kind==Freehand?PenTool:o.kind==Cover?Mask:o.kind==Caption?TextTool:ShapeTool;
}
bool editable(){
    return selected&&!editor&&tool<=TextTool&&!(tool==Move&&imageEdit.any());
}
bool allowed(const Object& o){
    if(!o.exists()||o.fixed())return false;
    RECT bound=o.damage(),r{};
    return IntersectRect(&r,&region,&bound)!=0;
}
int pad(){return hi(5,MulDiv(6,borderDpi,96));}
bool nearSegment(POINT p,POINT a,POINT b,float slop){
    float x=b.x-a.x,y=b.y-a.y;
    float t=Liquid::unit(((p.x-a.x)*x+(p.y-a.y)*y)/fmaxf(1,x*x+y*y));
    float u=p.x-a.x-t*x,v=p.y-a.y-t*y;
    return u*u+v*v<=slop*slop;
}
bool hit(const Object& o,POINT p,bool inside){
    if(!PtInRect(&o.clip,p))return false;
    RECT box=o.box();
    float margin=pad()+o.size*.5f;
    if(o.kind==Highlight)margin=pad()+fmaxf(6.5f,o.size*2.5f);
    RECT area=o.damage();InflateRect(&area,pad(),pad());
    if(!PtInRect(&area,p))return false;
    if(o.segment()){
        if(nearSegment(p,o.a,o.b,margin))return true;
        if(o.kind!=Arrow)return false;
        float x=o.b.x-o.a.x,y=o.b.y-o.a.y;
        float w=Liquid::lesser(.65f,fmaxf(12,o.size*4.6f)/fmaxf(1,sqrtf(x*x+y*y)));
        for(int side=-1;side<=1;side+=2){
            POINT end{o.b.x-LONG(w*(x+.49f*y*side)),o.b.y-LONG(w*(y-.49f*x*side))};
            if(nearSegment(p,o.b,end,margin))return true;
        }
        return false;
    }
    if(o.path()){
        if(inside&&PtInRect(&box,p))return true;
        POINT last=o.point(0);
        for(int i=0;i<o.data.ptr->count;i++){
            POINT v=o.point(i);
            if(nearSegment(p,last,v,margin))return true;
            last=v;
        }
        return false;
    }
    if(o.kind==Caption)return PtInRect(&box,p)!=0;
    int l=box.left,r=box.right,t=box.top,b=box.bottom,m=(l+r)/2,n=(t+b)/2;
    if(o.kind==Oval||o.kind==Magnifier||o.kind==Spotlight||o.kind==Number){
        float a=hi(1,wid(box))*.5f,h=hi(1,hgt(box))*.5f;
        float dx=(p.x-m)/a,dy=(p.y-n)/h;
        float v=sqrtf(dx*dx+dy*dy);
        if(v<1&&(inside||o.kind==Number||o.kind==Magnifier))return true;
        float x=dx/fmaxf(.001f,v),y=dy/fmaxf(.001f,v);
        return fabsf(v-1.f)<=margin*sqrtf(x*x/(a*a)+y*y/(h*h));
    }
    POINT pts[]={{l,t},{r,t},{r,b},{l,b}};
    if(o.kind==Diamond||o.kind==Triangle){
        pts[0]={m,t};pts[1]={r,o.kind==Diamond?n:b};pts[2]={o.kind==Diamond?m:l,b};pts[3]={l,n};
    }
    int sides=o.kind==Triangle?3:4;
    for(int i=0;i<sides;++i)if(nearSegment(p,pts[i],pts[(i+1)%sides],margin))return true;
    if(!inside||!PtInRect(&box,p))return false;
    for(int i=0;i<sides;i++){
        POINT a=pts[i],b=pts[(i+1)%sides];
        if(int64_t(b.x-a.x)*(p.y-a.y)<int64_t(b.y-a.y)*(p.x-a.x))return false;
    }
    return true;
}
template<class Visit> void handles(const Object& o,Visit visit){
    if(o.segment()){
        visit(firstTip,o.a);visit(lastTip,o.b);return;
    }
    RECT r=o.box();
    if(!wid(r)&&!hgt(r))return;
    int d=pad()*4;
    for(int i=1;i<=10;i++){
        if(i==3||i==7)continue;
        if(i==1||i==2){if(hgt(r)<d||o.kind==Caption||o.kind==Number)continue;}
        if(i==4||i==8){if(wid(r)<d||o.kind==Caption||o.kind==Number)continue;}
        if(o.path()&&(!wid(r)||!hgt(r))&&i!=5&&i!=10)continue;
        visit(i,POINT{i&1?r.left:i&2?r.right:(r.left+r.right)/2,
                      i&4?r.top:i&8?r.bottom:(r.top+r.bottom)/2});
    }
}
struct Hit {int index=-1,part=0;};
bool captionAt(POINT p){
    if(!PtInRect(&region,p))return false;
    for(int i=count-1;i>=0;i--)
        if(i!=typing&&items[i].kind==Caption&&hit(items[i],p,false))return true;
    return false;
}
bool editsCaption(Hit h){
    return h.index>=0&&h.part==body&&items[h.index].kind==Caption&&
           (tool==TextTool||(tool==Move&&h.index==focus));
}
Hit pick(POINT p){
    if(!editable()||!PtInRect(&region,p))return {};
    if(focused()){
        int which=0;
        handles(items[focus],[&](int edge,POINT v){
            if(!which&&abs(p.x-v.x)<=pad()&&abs(p.y-v.y)<=pad())which=edge;
        });
        if(which)return {focus,which};
        if(hit(items[focus],p,false))return {focus,body};
    }
    // A brush can cross an earlier stroke without grabbing it. Select a
    // stroke with the move tool or Tab before making adjustments.
    bool painting=tool==Mask||tool==PenTool;
    for(int i=count-1;i>=0;i--){
        if(painting||i==focus)continue;
        const auto& o=items[i];
        if(!allowed(o)||(tool!=Move&&toolFor(o)!=tool))continue;
        if(hit(o,p,false))return {i,body};
    }
    // An outline always wins over the empty interior of another object.
    if(focused()&&hit(items[focus],p,true))return {focus,body};
    if(tool==Move)for(int i=count-1;i>=0;i--)
        if(allowed(items[i])&&hit(items[i],p,true))return {i,body};
    return {};
}
LPCWSTR cursor(int edge){
    if(edge==body)return IDC_SIZEALL;
    if(edge==firstTip||edge==lastTip)return IDC_CROSS;
    if((edge&3)&&(edge&12))return edge==5||edge==10?IDC_SIZENWSE:IDC_SIZENESW;
    return edge&3?IDC_SIZEWE:IDC_SIZENS;
}
void outline(Graphics& g){
    if(!focused()||!editable()||(dragKind&&dragKind!=objectDrag))return;
    auto& o=dragKind==objectDrag?preview:items[focus];
    auto state=g.Save();
    g.SetClip(Rect(region.left,region.top,wid(region),hgt(region)),CombineModeIntersect);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    float k=limit(borderDpi,96,192)/96.f;
    RECT a=o.box();
    if(!o.segment()&&o.kind!=Box){
        Pen edge(Color(159,45,55,69),k),light(Color(179,255,255,255),2*k);
        edge.SetDashStyle(DashStyleDash);
        g.DrawRectangle(&light,int(a.left),int(a.top),wid(a),hgt(a));
        g.DrawRectangle(&edge,int(a.left),int(a.top),wid(a),hgt(a));
    }
    SolidBrush fill(Color(255,254,254,255));
    Pen edge(Color(224,52,65,83),1.15f*k);
    float radius=3.85f*k;
    handles(o,[&](int id,POINT pt){
        float x=pt.x+.5f,y=pt.y+.5f,r=id==handle?radius*1.19f:radius;
        g.FillEllipse(&fill,x-r,y-r,2*r,2*r);
        g.DrawEllipse(&edge,x-r,y-r,2*r,2*r);
    });
    g.Restore(state);
}

// Keep the existing anchor until a selected object actually needs the space.
void avoidPanel(const Object& o,bool canHide){
    if(!panel.dc||closingAt||sliding)return;
    RECT bounds=o.box(),over{};
    const int gap=pad()+toolPx(5);
    InflateRect(&bounds,gap,gap);
    if(!IntersectRect(&over,&pane,&bounds))return;
    RECT area=displayFor({bar.left,bar.top}).area;
    InflateRect(&area,-5,-5);
    const int w=wid(pane),h=hgt(pane);
    RECT best{};
    int cost=INT_MAX;
    auto test=[&](int x,int y){
        RECT candidate{x,y,x+w,y+h},r{};
        if(x<area.left||y<area.top||x+w>area.right||y+h>area.bottom||
           IntersectRect(&r,&candidate,&bar)||IntersectRect(&r,&candidate,&bounds))return;
        int d=abs(x-pane.left)+abs(y-pane.top);
        if(d<cost){cost=d;best=candidate;}
    };
    test(pane.left,bar.bottom+toolPx(6));test(pane.left,bar.top-h-toolPx(6));
    test(bounds.right,pane.top);test(bounds.left-w,pane.top);
    test(pane.left,bounds.bottom);test(pane.left,bounds.top-h);
    if(IsRectEmpty(&best)){
        if(canHide)hidePanel();
        return;
    }
    redrawPart(pane);pane=best;panelMotion={};hotChoice=0;
    material(panel,pane,panelNight,true);redrawPart(pane);
}
void avoidSelection(bool canHide=true){
    if(focused())avoidPanel(items[focus],canHide);
}
void choose(int id){
    clearFocus();
    if(id>=0){
        focus=id;
        first=last=-1;redrawPart(items[id].damage());
    }
    if(panel.dc)redrawPart(pane);
}
void cycle(int delta){
    if(!editable()||!count)return;
    int start=focused()?focus:delta>0?-1:0;
    for(int j=1;j<=count;j++){
        int i=(start+j*delta+count)%count;
        if(allowed(items[i])){
            if(tool!=Move&&tool!=toolFor(items[i])){hidePanel();tool=Move;redrawPart(bar);}
            choose(i);avoidSelection();return;
        }
    }
}
void erase(){
    if(!focused()||!editable())return;
    if(!commit(focus,{})){warn();return;}
    focus=-1;refresh();if(!changed)queueText();
}
bool same(const Object& o,const Object& v){
    return o.a.x==v.a.x&&o.a.y==v.a.y&&o.b.x==v.b.x&&o.b.y==v.b.y&&
           o.color==v.color&&o.kind==v.kind&&o.size==v.size&&o.grain==v.grain&&o.mode==v.mode;
}
bool fitCaption(Object& v,int size,RECT limits,int grip){
    IDWriteTextFormat* fmt=nullptr;
    if(!typeLayer.prepare()||FAILED(typeLayer.writer->CreateTextFormat(L"Microsoft YaHei UI",nullptr,
        DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"zh-CN",&fmt)))return false;
    IDWriteTextLayout* layout=nullptr;
    auto text=v.data.ptr->text;
    int maxW=lo(wid(limits),hi(1,MulDiv(wid(v.box()),size,v.size)));
    HRESULT hr=typeLayer.writer->CreateTextLayout(text,lstrlenW(text),fmt,float(maxW),float(hgt(limits)),&layout);
    fmt->Release();
    if(FAILED(hr))return false;
    DWRITE_TEXT_METRICS info{};
    hr=layout->GetMetrics(&info);layout->Release();
    if(FAILED(hr)||info.height>hgt(limits)+.5f||info.width>maxW+.5f)return false;
    int h=lo(hgt(limits),hi(size+2,int(ceilf(info.height))));
    int x=limit(grip&1?v.b.x-maxW:v.a.x,limits.left,limits.right-maxW);
    int y=limit(grip&4?v.b.y-h:v.a.y,limits.top,limits.bottom-h);
    v.a={x,y};v.b={x+maxW,y+h};v.size=size;return true;
}
void constrain(Object& o){
    RECT both{};
    UnionRect(&both,&o.clip,&region);
    o.clip=both;
    if(o.kind==Number)o.b=o.a;
}
Object transform(const Object& o,POINT p){
    Object v=o;RECT r=o.box();
    int dx=p.x-anchor.x,dy=p.y-anchor.y;
    if(!dx&&!dy)return v;
    if(handle==body){
        dx=limit(dx,lo(0,region.left-r.left),hi(0,region.right-1-r.right));
        dy=limit(dy,lo(0,region.top-r.top),hi(0,region.bottom-1-r.bottom));
        v.a.x+=dx;v.a.y+=dy;v.b.x+=dx;v.b.y+=dy;
    }else if(o.segment()){
        POINT& q=handle==firstTip?v.a:v.b;
        q.x=limit(q.x+dx,region.left,region.right-1);
        q.y=limit(q.y+dy,region.top,region.bottom-1);
        if(v.a.x==v.b.x&&v.a.y==v.b.y)return o;
    }else if(o.kind==Number){
        int d=((handle&1?-dx:dx)+(handle&4?-dy:dy))/2;
        v.size=limit(o.size+MulDiv(d,2,3),1,16);
    }else if(o.kind==Caption){
        double sx=double(wid(r)+(handle&1?-dx:dx))/hi(1,wid(r));
        double sy=double(hgt(r)+(handle&4?-dy:dy))/hi(1,hgt(r));
        int font=limit(int(round(o.size*(fabs(sx-1)>fabs(sy-1)?sx:sy))),12,96);
        if(font==o.size||!fitCaption(v,font,region,handle))return o;
    }else{
        if(wid(r)||!o.path()){
            if(handle&1)r.left=limit(r.left+dx,lo(r.left,region.left),r.right-1);
            if(handle&2)r.right=limit(r.right+dx,r.left+1,hi(r.right,region.right-1));
        }
        if(hgt(r)||!o.path()){
            if(handle&4)r.top=limit(r.top+dy,lo(r.top,region.top),r.bottom-1);
            if(handle&8)r.bottom=limit(r.bottom+dy,r.top+1,hi(r.bottom,region.bottom-1));
        }
        v.a={r.left,r.top};v.b={r.right,r.bottom};
    }
    if(!same(o,v))constrain(v);
    return v;
}
void grab(Hit hit,POINT p){
    // Remember the selection before choose(). In Move, the first click
    // selects and a second click edits. A drag is always a move.
    editOnClick=editsCaption(hit);
    choose(hit.index);preview=items[focus];
    handle=hit.part;anchor=p;moved=false;dragKind=objectDrag;
    SetCapture(screen);SetCursor(LoadCursorW(nullptr,cursor(handle)));
}
void release(bool cancel){
    if(dragKind!=objectDrag)return;
    if(moved&&!same(items[focus],preview)){
        if(cancel){
            if(!compose(damage(items[focus],preview)))warn();
        }else if(!commit(focus,preview,true))warn();
    }
    handle=dragKind=0;preview={};editOnClick=false;
    if(GetCapture()==screen)ReleaseCapture();
    refresh();avoidSelection();redrawPart(items[focus].damage());
}
void reopen(int id,const POINT* at=nullptr);
void track(POINT p,bool up){
    int threshold=preview.kind==Caption&&handle==body?hi(3,pad()/2):2;
    if(!moved&&(abs(p.x-anchor.x)>=threshold||abs(p.y-anchor.y)>=threshold)){
        moved=true;
        if(panel.dc)redrawPart(pane);
    }
    if(moved){
        auto next=transform(items[focus],p);
        if(!same(preview,next)){
            if(!begin(next.clip)||!compose(damage(preview,next),focus,next)){
                release(true);warn();return;
            }
            preview=next;
        }
    }
    if(up){
        bool editText=!moved&&editOnClick;
        release(false);
        if(editText)reopen(focus,&p);
    }
}
int checkedColor(){
    if(!focused()||editor||Ink::dialog||tool==Mask)return Ink::checkedWell(tool==Mask);
    for(int i=0;i<6;i++)if(palette[i]==items[focus].color)return i;
    return -1;
}
int widthFor(int id,int fallback){
    if(!focused()||editor||sliding==id||toolFor(items[focus])!=tool)return fallback;
    return id==62?items[focus].grain:items[focus].size;
}
bool styleChange(Object& v,int id){
    if(id==62)v.grain=grain;
    else if(id==61)v.size=diam;
    else if(id==63)v.size=thickness;
    else if(id==64)return fitCaption(v,txtSize,region,0);
    else if(id>=100&&id<=106&&v.kind!=Cover)v.color=palette[ink];
    else return false;
    return true;
}
void apply(int id,bool live){
    if(!focused()||editor||id==65)return;
    const auto& before=items[focus];
    Object v=before;
    if(!styleChange(v,id))return;
    if(v.kind==Caption)v.clip=region;
    if(live){
        if(compose(damage(preview,v),focus,v))preview=v;
    }else if(!same(v,before)){
        if(!commit(focus,v))warn();
        refresh();
    }
}
void slide(bool cancel){
    if(!focused()||editor||!preview.exists())return;
    if(!same(preview,items[focus])){
        if(cancel){if(!compose(damage(preview,items[focus])))warn();}
        else if(!commit(focus,preview,true))warn();
    }
    preview={};refresh();
}
}
