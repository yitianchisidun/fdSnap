#pragma once
namespace MenuStyle {
// DIP measurements are shared by every contextual command list. Reserve the
// check column even when no command is currently checked.
constexpr int bodyWidth=218,row=29,gap=9,padding=6,left=28,right=16,shortcutGap=18;
constexpr int radius=16,corner=9,font=13;
constexpr U solid=0xf4f5f7,silver=0xe9e9eb,smoke=0x323236;
constexpr U ink=0x202126,secondary=0x4b4b50;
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
// One pass over the scattered light. Bound the luminance of the content
// behind labels while retaining the hue of the underlying surface.
struct TintCurve {
    BYTE day[256]{},night[256]{};
    constexpr TintCurve(){
        for(int i=0;i<256;i++){
            // Preserve a gentle luminance slope. A constant floor turns all
            // dark and mid-tone content into the same opaque grey.
            int a=(209*256-220*i)/(i<249?250-i:1),b=256-10800/(i>25?i-24:1);
            day[i]=BYTE(a<0?0:a>214?214:a);
            night[i]=BYTE(b<0?0:b>212?212:b);
        }
    }
};
constexpr TintCurve curve;
constexpr int transmissionAlpha=44;
int shellAlpha(U pixel,int transmission=transmissionAlpha){
    return 255-transmission*limit((luminance(pixel)-135)*4,0,256)/256;
}
// Limit chroma in the diffused body without attenuating luminance detail.
// The focused edge rays use unmodified source samples after this step.
struct Transmission {
    BYTE weight[256]{};
    constexpr Transmission(){
        for(int i=0;i<256;i++)weight[i]=BYTE(256*14/(36+i));
    }
};
constexpr Transmission transmission;
U transmitted(U sample){
    int r=sample>>16&255,g=sample>>8&255,b=sample&255;
    int chroma=hi(r,hi(g,b))-lo(r,lo(g,b));
    return chroma<4?sample:blend(luminance(sample)*0x010101u,sample,transmission.weight[chroma]);
}
U frost(U sample,bool night,bool menu=true){
    int l=luminance(sample);
    int density=menu?84:57;
    if(night){
        int tint=hi(density,curve.night[l]);
        U result=blend(sample,0x1c1c1e,tint);
        return transmitted(l<48?blend(result,0x49494c,48-l):result);
    }
    int tint=hi(density,curve.day[l]);
    U result=blend(sample,0xfafafa,tint);
    return transmitted(l>218?blend(result,0xc8c8ca,l-218):result);
}
// Selection and hover use the same light material. Reserve the filled accent
// for explicit primary actions, never for a row under the pointer.
U selection(bool down=false){return Theme::tint(down?0xd5d8df:0xe1e1e6,38);}
// High-frequency hover targets stay still. Only the light on their
// background changes. No timer, scaling or second backdrop sample.
void focusLight(HDC dc,float cx,float cy,float w,float h,float radius,bool night,bool optical){
    if(w<2||h<2)return;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    float l=cx-w*.5f,t=cy-h*.5f,d=Liquid::lesser(2*radius,Liquid::lesser(w,h));
    GraphicsPath path;
    if(d==w&&w==h)path.AddEllipse(l,t,w,h);
    else{
        path.AddArc(l,t,d,d,180.f,90.f);path.AddArc(l+w-d,t,d,d,270.f,90.f);
        path.AddArc(l+w-d,t+h-d,d,d,0.f,90.f);path.AddArc(l,t+h-d,d,d,90.f,90.f);path.CloseFigure();
    }
    U hue=night?0xffffff:Theme::tint(0x262832,46);
    if(optical){
        LinearGradientBrush light(PointF(cx,t),PointF(cx,t+h),
            Theme::paint(hue,night?45:15),Theme::paint(hue,night?27:26));
        g.FillPath(&light,&path);
    }else{
        SolidBrush light(Theme::paint(hue,night?36:20));g.FillPath(&light,&path);
    }
}
void highlight(HDC dc,float cx,float cy,float w,float h,float r,float k,bool optical,bool night,float force,float lean=0){
    if(optical){
        if(Liquid::lens(dc,cx,cy,w,h,r,k,night?Liquid::Dark:Liquid::Hover,force,lean)){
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
