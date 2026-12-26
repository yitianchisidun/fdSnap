#pragma once
// Inside Pref. Only the sidebar has a translucent background. The document
// surface is stable across all pages, so a tab change cannot change its light.
Surface backdrop;
bool frosted=false;
bool glassAllowed(){
    HIGHCONTRASTW hc{};hc.cbSize=sizeof hc;
    return glass&&(testing||(!GetSystemMetrics(SM_REMOTESESSION)&&
        !(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON))));
}
U ambient(float x,float y){
    using namespace Liquid;
    // Broad, diffused folds in cool silver. Color comes from the window itself.
    float a=y+.42f*x-.0038f*(x-89)*(x-89);
    float b=y+.66f*x+.0029f*(x-70)*(x-70);
    U c=mix(0xe6e8ee,0xc5ccdd,smooth((a-18)/206));
    c=mix(c,0xa9bdd8,smooth((a-96)/133));
    c=mix(c,0xf1f4f9,smooth((a-216)/23));
    c=mix(c,0xd0dded,smooth((a-230)/119));
    c=mix(c,0xb9c4db,smooth((b-345)/117));
    c=mix(c,0xe6e9f0,smooth((b-444)/28));
    return mix(c,0xe8e8e9,smooth((b-455)/152));
}
bool drawBackdrop(HDC dc){
    frosted=glassAllowed();
    if(!frosted){backdrop.clear();return false;}
    if(!backdrop.dc||backdrop.w!=px(198)||backdrop.h!=px(H)){
        if(!backdrop.create(px(198),px(H))){frosted=false;return false;}
        float k=96.f/dpi;
        for(int j=0;j<backdrop.h;j++)for(int i=0;i<backdrop.w;i++){
            float x=(i+.5f)*k,y=(j+.5f)*k;
            float u=fabsf(x-99)-75,v=fabsf(y-H*.5f)-H*.5f+24;
            float a=Liquid::positive(u),b=Liquid::positive(v);
            float dist=sqrtf(a*a+b*b)+fminf(0,fmaxf(u,v))-16;
            U c=blend(ambient(x,y),0xfcfcfd,172);
            if(dist<=k*.5f){
                float e=1-Liquid::smooth(-dist/5);
                float sx=x-(x-99)*(.022f+.08f*e),sy=y-(y-H*.5f)*(.018f+.027f*e);
                U refracted=blend(ambient(sx,sy-12),ambient(sx,sy+12),128);
                refracted=blend(refracted,ambient(sx,sy),94);
                refracted=Liquid::mix(refracted,0xffffff,.315f+.07f*(1-y/H));
                refracted=Liquid::mix(refracted,0xffffff,(1-Liquid::smooth(-dist/1.3f))*.68f);
                c=Liquid::mix(c,refracted,.5f-dist/k);
            }
            c=Liquid::mix(c,0xfcfcfd,Liquid::smooth((x-187)/11));
            backdrop.pixels[j*backdrop.w+i]=c;
        }
    }
    RECT r={0,0,px(W),px(H)};
    SetDCBrushColor(dc,RGB(252,252,253));FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    return BitBlt(dc,0,0,backdrop.w,backdrop.h,backdrop.dc,0,0,SRCCOPY)!=FALSE;
}
