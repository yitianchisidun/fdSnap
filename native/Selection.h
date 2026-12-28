#pragma once
// Selection chrome exists only on the preview DIB.
namespace Marks {
constexpr int objectDrag=7;
bool occludesBadge(const RECT& box);
}
bool steadySelection(){return selected&&(!dragKind||dragKind==4||dragKind==Marks::objectDrag);}
void selectionOutline(Graphics& g){
    const int w=wid(region),h=hgt(region);
    if(w<=0||h<=0||region.left<0||region.top<0||region.right>frame.w||region.bottom>frame.h)return;
    const bool settled=steadySelection();
    const bool hoverOnly=!selected&&!dragKind;
    const bool sizing=settled||dragKind==1||dragKind==2;
    const float scale=limit(borderDpi,96,192)/96.f;
    float x0=region.left-1.f,y0=region.top-1.f,x1=(float)region.right,y1=(float)region.bottom;
    // Inset grips at physical edges so full-screen selections remain adjustable.
    RECT a=displayFor(pointerPx,region).area;
    if(w>32&&h>32){
        if(region.left==a.left||!region.left)x0+=4*scale;
        if(region.top==a.top||!region.top)y0+=4*scale;
        if(region.right==a.right||region.right==frame.w)x1-=4*scale;
        if(region.bottom==a.bottom||region.bottom==frame.h)y1-=4*scale;
    }
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    int total=0;
    for(int i=0;i<8;i++){
        int x=region.left+w*(i*2+1)/16,y=region.top+h*(i*2+1)/16;
        total+=luminance(frame.pixels[region.top*frame.w+x])+luminance(frame.pixels[(region.bottom-1)*frame.w+x]);
        total+=luminance(frame.pixels[y*frame.w+region.left])+luminance(frame.pixels[y*frame.w+region.right-1]);
    }
    bool light=total>32*148;
    int opacity=hoverOnly?134:85;
    float length=lo(14*scale,lo(w,h)/4),radius=length>6?4*scale:0;
    Pen line(Theme::paint(Theme::ink(light?0x304967:0xf5f9ff,!light),light?opacity:opacity+49),1.f);
    Pen contrast(light?Color(70,255,255,255):Color(41,10,20,35),1.f);
    g.DrawLine(&line,x0+length,y0,x1-length,y0);g.DrawLine(&line,x0+length,y1,x1-length,y1);
    g.DrawLine(&line,x0,y0+length,x0,y1-length);g.DrawLine(&line,x1,y0+length,x1,y1-length);
    g.DrawLine(&contrast,x0+length,y0-1,x1-length,y0-1);g.DrawLine(&contrast,x0+length,y1+1,x1-length,y1+1);
    g.DrawLine(&contrast,x0-1,y0+length,x0-1,y1-length);g.DrawLine(&contrast,x1+1,y0+length,x1+1,y1-length);
    if(length<3.f)return;
    for(int i=0;i<4;i++){
        float x=i&1?x1:x0,y=i&2?y1:y0,dx=i&1?-1.f:1.f,dy=i&2?-1.f:1.f;
        GraphicsPath p;
        p.AddLine(x+dx*length,y,x+dx*radius,y);
        if(radius>0)p.AddBezier(x+dx*radius,y,x+dx*radius*.42f,y,x,y+dy*radius*.42f,x,y+dy*radius);
        p.AddLine(x,y+dy*radius,x,y+dy*length);
        float stroke=(sizing?2.35f:1.6f)*scale;
        Pen halo(light?Color(152,255,255,255):Color(115,18,26,39),stroke+1.65f);
        Pen grip(Theme::paint(Theme::ink(light?0x304968:0xf8fbff,!light),light?(hoverOnly?137:209):230),stroke);
        halo.SetLineCap(LineCapRound,LineCapRound,DashCapRound);grip.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawPath(&halo,&p);g.DrawPath(&grip,&p);
    }
    if(!settled||!sizing)return;
    auto bar=[&](float x,float y,float dx,float dy){
        Pen rim(Theme::paint(Theme::ink(0x3b495c),140),5.2f*scale),core(Color(254,251,253,255),3.55f*scale);
        rim.SetLineCap(LineCapRound,LineCapRound,DashCapRound);core.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&rim,x-dx,y-dy,x+dx,y+dy);g.DrawLine(&core,x-dx,y-dy,x+dx,y+dy);
    };
    if(w>90*scale){bar((x0+x1)/2,y0,5.5f*scale,0);bar((x0+x1)/2,y1,5.5f*scale,0);}
    if(h>90*scale){bar(x0,(y0+y1)/2,0,5.5f*scale);bar(x1,(y0+y1)/2,0,5.5f*scale);}
}
RECT lastSizeBox{};
RECT sizeBox(){
    if(IsRectEmpty(&region)||dragKind==3)return {};
    bool preview=!selected&&!dragKind&&!fullMode;
    POINT anchor=steadySelection()?POINT{region.left,region.top}:pointerPx;
    RECT a=displayFor(anchor,region).area;
    int unit=MulDiv(13,borderDpi,96),height=2*unit;
    int width=unit*(fullMode==recalledRegion?17:fullMode==2?16:fullMode?15:preview?14:11);
    int x=limit(region.left,a.left+8,a.right-width-8);
    int y=region.top-height-9;
    if(y<a.top+4){
        y=hi(a.top,region.top)+10;
        // Keep the window title and the close button visible on a maximized window.
        int left=hi(a.left,region.left),right=lo(a.right,region.right);
        if(right-left>=width*2)x=(left+right-width)/2;
    }
    y=limit(y,a.top+4,a.bottom-height-4);
    if(width+16>wid(a)||height+8>hgt(a))return {};
    // Try the other end and the bottom before hiding the badge. Never split it.
    int right=limit(region.right-width,a.left+8,a.right-width-8);
    int below=region.bottom+9;
    POINT options[]={{x,y},{right,y},{x,below},{right,below}};
    for(auto at:options){
        RECT box={at.x,at.y,at.x+width,at.y+height};
        if(box.bottom>a.bottom-4)continue;
        if(steadySelection()){
            RECT pad=box,hit{};InflateRect(&pad,6,6);
            if(Marks::occludesBadge(pad)||IntersectRect(&hit,&pad,&bar)||(panel.dc&&IntersectRect(&hit,&pad,&pane)))continue;
        }
        return box;
    }
    return {};
}
// A menu can move or suppress a complete label even if it crosses only one pixel.
// Extend the update region before BeginPaint, while the window clip can still grow.
bool sizeDamage(RECT& oldBox,RECT& nextBox){
    oldBox=lastSizeBox;nextBox=sizeBox();
    if(EqualRect(&oldBox,&nextBox))return false;
    lastSizeBox=nextBox;
    if(!IsRectEmpty(&oldBox))InflateRect(&oldBox,2,2);
    if(!IsRectEmpty(&nextBox))InflateRect(&nextBox,2,2);
    return true;
}
void drawSize(HDC dc,RECT dirty){
    RECT box=sizeBox(),hit{};
    if(!IntersectRect(&hit,&box,&dirty))return;
    bool preview=!selected&&!dragKind&&!fullMode;
    int x=box.left,y=box.top,width=wid(box),height=hgt(box),unit=height/2;
    WCHAR label[80];
    const auto& path=pathUnderMouse;
    LPCWSTR scope=path.at==path.paragraph?L"段落   ":path.at==path.line?L"文字行   ":path.at?L"控件   ":L"窗口   ";
    StringCchPrintfW(label,80,L"%s%d × %d px",fullMode==recalledRegion?L"上次选区   ":fullMode==2?L"全部屏幕   ":fullMode?L"当前屏   ":preview?scope:L"",wid(region),hgt(region));
    {
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);GraphicsPath path;
        path.AddArc(x,y,height,height,90,180);path.AddArc(x+width-height,y,height,height,270,180);path.CloseFigure();
        SolidBrush fill(Color(202,30,36,48));g.FillPath(&fill,&path);
    }
    typeLayer.add(box,label,unit,0xffffff,false,DT_CENTER);typeLayer.flush(dc,box);
}
int selectionSample(){
    testing=true;selected=true;tool=Move;region={68,49,534,239};
    if(!frame.create(602,288))return 71;
    SaveTask out{};if(!out.pixels.create(602,288))return 72;
    for(int v=0;v<2;v++){
        RECT all=frame.bounds();
        SetDCBrushColor(frame.dc,v?RGB(28,34,46):RGB(251,252,254));
        FillRect(frame.dc,&all,(HBRUSH)GetStockObject(DC_BRUSH));
        U ink=v?0xf3f6fb:0x25303d,sub=v?0xbfcada:0x566274;
        typeLayer.add({101,76,490,110},L"选区预览",20,ink,true);
        typeLayer.add({101,120,510,150},L"拖动边缘调整范围，按住空格移动选区。",16,sub);
        typeLayer.add({101,172,503,201},L"Enter  复制图片             Ctrl + S  保存",15,sub);
        typeLayer.flush(frame.dc,all);GdiFlush();
        BitBlt(out.pixels.dc,0,0,602,288,frame.dc,0,0,SRCCOPY);
        { Graphics g(out.pixels.dc);selectionOutline(g); }
        GdiFlush();
        StringCchCopyW(out.path,kMax,v?L"fdSnap-border-dark.png":L"fdSnap-border.png");
        if(!writePng(&out))return 73;
    }
    out.pixels.clear();frame.clear();return 0;
}
