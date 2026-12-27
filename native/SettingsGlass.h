#pragma once
// One private backdrop spans every page. No desktop pixels are sampled.
Surface backdrop;
bool frosted=false,backdropFailed=false;
bool glassAllowed(){return glass&&(testing||MenuStyle::available());}
// Content stays matte. Only the inset navigation receives ambient light.
constexpr U paperColor=0xffffff,groupColor=MenuStyle::solid,mutedInk=0x565861;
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
    backdropFailed=false;
    frosted=glassAllowed();
    if(!frosted){backdrop.clear();return false;}
    if(!backdrop.dc||backdrop.w!=px(198)||backdrop.h!=px(H)){
        if(!backdrop.create(px(198),px(H))){backdropFailed=true;frosted=false;return false;}
        // Bound the diffuse field independently of monitor resolution. All
        // controls, lens edges, text and navigation still use physical pixels.
        int grid=lo(96,dpi);
        int width=MulDiv(198,grid,96),height=MulDiv(H,grid,96);
        float k=96.f/grid;
        for(int j=0;j<height;j++)for(int i=0;i<width;i++){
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
        // Expand in reverse order. Each destination is at or after its
        // source; this uses no second backing surface at high DPI.
        if(grid<dpi){
            for(int y=backdrop.h-1;y>=0;--y){
                int vy=MulDiv(y,256*(height-1),backdrop.h-1),row=vy>>8;
                U* top=backdrop.pixels+row*backdrop.w;
                U* bottom=row+1<height?top+backdrop.w:top;
                U* out=backdrop.pixels+y*backdrop.w;
                for(int x=backdrop.w-1;x>=0;--x){
                    int vx=x*(256*(width-1))/(backdrop.w-1),a=vx>>8,b=lo(a+1,width-1);
                    out[x]=blend(blend(top[a],top[b],vx&255),blend(bottom[a],bottom[b],vx&255),vy&255);
                }
            }
        }
    }
    fillSolid(dc,{px(198),0,px(W),px(H)},paperColor);
    if(BitBlt(dc,0,0,backdrop.w,backdrop.h,backdrop.dc,0,0,SRCCOPY))return true;
    frosted=false;backdropFailed=true;return false;
}
