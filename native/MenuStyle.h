#pragma once
namespace MenuStyle {
// DIP measurements are shared by every contextual command list. Reserve the
// check column even when no command is currently checked.
constexpr int bodyWidth=212,row=29,gap=9,padding=6,left=28,right=16,shortcutGap=18;
constexpr int radius=16,corner=9,font=13;
constexpr U solid=0xf4f5f7,silver=0xe4e8ef,smoke=0x30333c;
constexpr U ink=0x202126,secondary=0x535763;
constexpr int shadeThreshold=118;
constexpr U inverse=0xf7f8fa,mutedInverse=0xdde0e6;
U text(bool dark){return dark?inverse:ink;}
U muted(bool dark){return dark?mutedInverse:secondary;}
bool highContrast(){
    HIGHCONTRASTW hc{sizeof hc};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON);
}
bool needsSystemUI(){
    BOOL reader=FALSE;
    return highContrast()||(SystemParametersInfoW(SPI_GETSCREENREADER,0,&reader,0)&&reader);
}
bool available(){return !GetSystemMetrics(SM_REMOTESESSION)&&!highContrast();}
U frost(U blurred,bool night=false){
    int light=luminance(blurred);
    if(night)return blend(smoke,blurred,limit(185-light,26,145));
    return blend(silver,blurred,limit(light-81,26,96));
}
// Selection and hover use the same light material. Reserve the filled accent
// for explicit primary actions, never for a row under the pointer.
U selection(bool down=false){return Theme::tint(down?0xd5d8df:0xe1e1e6,38);}
void highlight(HDC dc,float cx,float cy,float w,float h,float r,float k,bool optical,bool night,float force,float lean=0){
    if(optical){
        if(Liquid::lens(dc,cx,cy,w,h,r,k,night?Liquid::Dark:Liquid::Segment,force,lean)){
            if(force>.01f){
                Liquid::Flow lens;
                lens.follow(cx,cy,w,h,k,force,0,lean);
                lens.apply(dc);
            }
            return;
        }
    }
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath path;
    float l=cx-w*.5f,t=cy-h*.5f,d=Liquid::lesser(2*r,h-1);
    path.AddArc(l,t,d,d,180.f,90.f);path.AddArc(l+w-d,t,d,d,270.f,90.f);
    path.AddArc(l+w-d,t+h-d,d,d,0.f,90.f);path.AddArc(l,t+h-d,d,d,90.f,90.f);path.CloseFigure();
    SolidBrush fill(Theme::paint(night?0x515664:selection(force>.5f)));
    g.FillPath(&fill,&path);
}
}
