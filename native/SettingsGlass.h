#pragma once
// One private backdrop spans every page. No desktop pixels are sampled.
Surface backdrop;
bool frosted=false;
bool glassAllowed(){
    HIGHCONTRASTW hc{};hc.cbSize=sizeof hc;
    return glass&&(testing||(!GetSystemMetrics(SM_REMOTESESSION)&&
        !(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON))));
}
// Content stays matte. Only the inset navigation receives ambient light.
constexpr U paperColor=0xffffff,groupColor=0xf5f5f7,mutedInk=0x60616a;
U ambient(float x,float y){
    using namespace Liquid;
    float d=y+.72f*x;
    U c=mix(0xe0e2e8,0xc7cddd,smooth((d-105)/189));
    c=mix(c,0xe2e5eb,smooth((d-274)/90));
    c=mix(c,0xdadbe2,smooth((d-359)/139));
    return mix(c,0xe7e6e5,smooth((y-.77f*x-280)/145));
}
void fillSolid(HDC dc,RECT a,U color){
    SetDCBrushColor(dc,RGB(color>>16,(color>>8)&255,color&255));
    FillRect(dc,&a,(HBRUSH)GetStockObject(DC_BRUSH));
}
bool drawBackdrop(HDC dc){
    frosted=glassAllowed();
    if(!frosted){backdrop.clear();return false;}
    if(!backdrop.dc||backdrop.w!=px(198)||backdrop.h!=px(H)){
        if(!backdrop.create(px(198),px(H))){frosted=false;return false;}
        float k=96.f/dpi;
        for(int j=0;j<backdrop.h;j++)for(int i=0;i<backdrop.w;i++){
            float x=(i+.5f)*k,y=(j+.5f)*k;
            U paper=paperColor;
            float u=fabsf(x-99)-75,v=fabsf(y-H*.5f)-H*.5f+24;
            float a=Liquid::positive(u),b=Liquid::positive(v);
            float dist=sqrtf(a*a+b*b)+fminf(0,fmaxf(u,v))-16;
            U c=blend(ambient(x,y),paperColor,235);
            if(dist<=k*.5f){
                float e=1-Liquid::smooth(-dist/5.65f);
                float sx=x-(x-99)*(.026f+.092f*e),sy=y-(y-H*.5f)*(.021f+.031f*e);
                U refracted=blend(ambient(sx,sy-14),ambient(sx,sy+14),128);
                refracted=blend(refracted,ambient(sx,sy),94);
                refracted=Liquid::mix(refracted,0xffffff,.265f+.095f*(1-y/H));
                refracted=Liquid::mix(refracted,0xffffff,(1-Liquid::smooth(-dist/1.3f))*.68f);
                c=Liquid::mix(c,refracted,.5f-dist/k);
            }
            c=Liquid::mix(c,paper,Liquid::smooth((x-187)/11));
            backdrop.pixels[j*backdrop.w+i]=c;
        }
    }
    fillSolid(dc,{px(198),0,px(W),px(H)},paperColor);
    return BitBlt(dc,0,0,backdrop.w,backdrop.h,backdrop.dc,0,0,SRCCOPY)!=FALSE;
}
