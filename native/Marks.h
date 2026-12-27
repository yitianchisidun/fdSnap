#pragma once
// Store only selected pixels. The undo budget includes redo snapshots.
namespace Marks {
enum Type { Box, Oval, Arrow, Line, Number, Triangle, Diamond, Highlight, Spotlight, Magnifier, Types };
constexpr const wchar_t* titles[]={L"矩形",L"椭圆",L"箭头",L"直线",L"序号",L"三角",L"菱形",L"荧光",L"聚光",L"放大"};
int &type=markKind,&ink=markInk;
int sequence=1,priorSequence=1;
// The crop can move between edits. Every snapshot belongs to a fixed
// rectangle of the frozen desktop, including the current undo image.
RECT priorArea{};
struct Entry {Surface image;int sequence;RECT area;};
struct Stack {
    Entry list[16]{};
    int n=0;
    void popInto(Surface& dst,int& number,RECT& area){
        if(!n){area={};return;}
        Entry& e=list[--n];dst=e.image;number=e.sequence;area=e.area;e={};
    }
    void drop(){
        if(!n)return;
        list[0].image.clear();
        for(int i=1;i<n;i++)list[i-1]=list[i];
        list[--n]={};
    }
    void clear(){while(n)drop();}
    void push(Surface& src,int number,RECT area){
        if(n==16)drop();
        list[n++]={src,number,area};src={};
    }
} older,newer;
void reset(){
    older.clear();newer.clear();history.clear();
    sequence=priorSequence=1;priorArea={};
}
bool begin(){
    Surface s;
    if(!s.take(frame,region)){s.clear();return false;}
    GdiFlush();
    newer.clear();
    if(history.dc)older.push(history,priorSequence,priorArea);
    int64_t pixels=int64_t(s.w)*s.h;
    for(int i=0;i<older.n;i++)pixels+=int64_t(older.list[i].image.w)*older.list[i].image.h;
    while(older.n&&(older.n>=16||pixels>24000000)){
        pixels-=int64_t(older.list[0].image.w)*older.list[0].image.h;
        older.drop();
    }
    history=s;priorSequence=sequence;priorArea=region;
    freeText();changed=true;
    return true;
}
bool step(bool forward){
    if(forward?!newer.n:!history.dc)return false;
    // Swap in place. Undo and redo together keep exactly one bitmap per
    // operation, even when a large edit is outside today's smaller crop.
    Entry entry{};
    if(forward)newer.popInto(entry.image,entry.sequence,entry.area);
    else{entry={history,priorSequence,priorArea};history={};}
    GdiFlush();
    for(int y=0;y<entry.image.h;y++){
        U* a=frame.pixels+(entry.area.top+y)*frame.w+entry.area.left;
        U* b=entry.image.pixels+y*entry.image.w;
        for(int x=0;x<entry.image.w;x++){
            U tmp=a[x];a[x]=b[x];b[x]=tmp;
        }
    }
    int number=sequence;sequence=entry.sequence;
    if(forward){
        if(history.dc)older.push(history,priorSequence,priorArea);
        history=entry.image;priorSequence=number;priorArea=entry.area;
    }else{
        newer.push(entry.image,number,entry.area);
        older.popInto(history,priorSequence,priorArea);
    }
    return true;
}
void shape(Graphics& g,int mode,POINT a,POINT b,float size,int number,bool symbol=false){
    int l=lo(a.x,b.x),t=lo(a.y,b.y),w=hi(1,abs(a.x-b.x)),h=hi(1,abs(a.y-b.y));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    if(!symbol)g.SetClip(Rect(region.left,region.top,wid(region),hgt(region)));
    Color col(0xff000000u|(symbol?(night?0xf9fafb:0x25282e):palette[ink]));
    Pen pen(col,size);pen.SetLineJoin(LineJoinRound);
    pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    if(mode==Box)g.DrawRectangle(&pen,l,t,w,h);
    if(mode==Oval)g.DrawEllipse(&pen,l,t,w,h);
    if(mode==Line)g.DrawLine(&pen,Point(a.x,a.y),Point(b.x,b.y));
    if(mode==Arrow){
        float vx=b.x-a.x,vy=b.y-a.y,n=sqrtf(vx*vx+vy*vy);
        if(n<1)return;
        float s=fminf(symbol?10.f:fmaxf(12.f,size*4.6f),n*.65f)/n;
        PointF tip(float(b.x),float(b.y)),p(b.x-vx*s,b.y-vy*s);
        g.DrawLine(&pen,PointF(float(a.x),float(a.y)),tip);
        g.DrawLine(&pen,tip,PointF(p.X+vy*s*.49f,p.Y-vx*s*.49f));
        g.DrawLine(&pen,tip,PointF(p.X-vy*s*.49f,p.Y+vx*s*.49f));
    }
    if(mode==Triangle||mode==Diamond){
        Point pts[]={{l+w/2,t},{l+w,t+(mode==Diamond?h/2:h)},{mode==Diamond?l+w/2:l,t+h},{l,t+h/2}};
        g.DrawPolygon(&pen,pts,mode==Diamond?4:3);
    }
    if(mode==Number){
        WCHAR s[12];StringCchPrintfW(s,12,L"%d",number);
        float d=hi(28,int(19+size*3))+(number>99?10:0);
        SolidBrush back(col),fg(Ink::darkText(palette[ink])?Color(24,24,25):Color(255,255,255));
        g.FillEllipse(&back,a.x-d/2,a.y-d/2,d,d);
        Font font(L"Segoe UI",d*(number>99?.37f:.54f),FontStyleBold,UnitPixel);
        StringFormat fmt;fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.DrawString(s,-1,&font,PointF(float(a.x),float(a.y)),&fmt,&fg);
    }
    if(mode==Highlight){
        Pen marker(Color(104,col.GetR(),col.GetG(),col.GetB()),fmaxf(13.f,size*5));
        marker.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&marker,Point(a.x,a.y),Point(b.x,b.y));
    }
    if(mode==Spotlight){
        GraphicsPath path;path.AddEllipse(l,t,w,h);auto state=g.Save();
        g.SetClip(&path,CombineModeExclude);SolidBrush shade(Color(85,10,13,20));
        g.FillRectangle(&shade,int(region.left),int(region.top),wid(region),hgt(region));g.Restore(state);
        g.DrawEllipse(&pen,l,t,w,h);
    }
    if(mode==Magnifier&&history.dc){
        GraphicsPath path;path.AddEllipse(l,t,w,h);auto state=g.Save();g.SetClip(&path,CombineModeIntersect);
        Bitmap src(history.w,history.h,history.w*4,PixelFormat32bppRGB,(BYTE*)history.pixels);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(&src,Rect(l,t,w,h),l-region.left+w/4,t-region.top+h/4,hi(1,w/2),hi(1,h/2),UnitPixel);
        g.Restore(state);g.DrawEllipse(&pen,l,t,w,h);
    }
}
void update(POINT p,bool final){
    p.x=limit(p.x,region.left,region.right-1);p.y=limit(p.y,region.top,region.bottom-1);
    if(Keys::down(Keys::Constrain)&&(type==Box||type==Oval||type==Triangle||type==Diamond)){
        int d=lo(abs(p.x-down.x),abs(p.y-down.y));
        p={down.x+(p.x<down.x?-d:d),down.y+(p.y<down.y?-d:d)};
    }
    RECT old=between(down,previous),now=between(down,p),dirty={};
    InflateRect(&old,72,72);InflateRect(&now,72,72);UnionRect(&dirty,&old,&now);
    if(type==Spotlight)dirty=region;
    IntersectRect(&dirty,&dirty,&region);
    BitBlt(frame.dc,dirty.left,dirty.top,wid(dirty),hgt(dirty),history.dc,dirty.left-region.left,dirty.top-region.top,SRCCOPY);
    {Graphics g(frame.dc);shape(g,type,down,p,float(thickness),sequence);}
    if(final&&type==Number)sequence=sequence%999+1;
    previous=p;InvalidateRect(screen,&dirty,FALSE);
}
}
