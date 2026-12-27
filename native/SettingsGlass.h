#pragma once
// One private backdrop spans every page. No desktop pixels are sampled.
Surface backdrop;
bool frosted=false;
bool glassAllowed(){return glass&&(testing||MenuStyle::available());}
// Content stays matte. Only the inset navigation receives ambient light.
constexpr U paperColor=0xffffff,groupColor=MenuStyle::solid,mutedInk=0x60616a;
U ambient(float x,float y){
    using namespace Liquid;
    float d=y+.72f*x;
    U c=mix(0xf5f5f6,0xceced1,smooth((d-105)/189));
    c=mix(c,0xf2f2f3,smooth((d-274)/90));
    c=mix(c,0xe0e0e2,smooth((d-359)/139));
    return mix(c,0xeeedec,smooth((y-.77f*x-280)/145));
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
                float e=1-Liquid::smooth(-dist/8.f);
                float sx=x-(x-99)*(.026f+.092f*e),sy=y-(y-H*.5f)*(.021f+.031f*e);
                U refracted=blend(ambient(sx,sy-14),ambient(sx,sy+14),128);
                refracted=blend(refracted,ambient(sx,sy),94);
                refracted=MenuStyle::frost(refracted,false);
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
