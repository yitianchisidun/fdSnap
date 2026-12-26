#pragma once
// Local, read-before-write refraction on the existing top-down DIB.
// All inputs are physical pixels. The optical surface never samples the desktop.
namespace Liquid {
enum Kind {Thumb, Selection, Key, Primary, Segment, Dark};
float unit(float x){return x<0?0:x>1?1:x;}
float smooth(float x){x=unit(x);return x*x*(3-2*x);}
float lesser(float a,float b){return a<b?a:b;}
float greater(float a,float b){return a>b?a:b;}
float positive(float x){return x>0?x:0;}
U mix(U a,U b,float t){return blend(a,b,int(unit(t)*256+.5f));}
static U snapshot[100000]; // UI thread scratch, cleared after each pass
// Defer the moving surface until the source glyphs, symbols and track have
// been rasterized. Pixels never feed back into the next frame or the export.
struct Flow {
    float cx=0,cy=0,w=0,h=0,k=1,force=0,vx=0,vy=0;
    void follow(float x,float y,float width,float height,float scale,float pressure,float dx=0,float dy=0){
        if(pressure>0)*this={x,y,width,height,scale,unit(pressure),dx,dy};
    }
    void apply(HDC dc)const{
        if(force<.006f||w<3||h<3)return;
        DIBSECTION dib{};
        if(GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(dib),&dib)!=sizeof(dib)||
           !dib.dsBm.bmBits||dib.dsBm.bmBitsPixel!=32)return;
        int pitch=dib.dsBm.bmWidthBytes/4;
        auto* pixels=(U*)dib.dsBm.bmBits;
        float hx=w*.5f,hy=h*.5f,r=lesser(hx,hy),flatX=hx-r,flatY=hy-r;
        int l=hi(0,int(cx-hx-3*k)),t=hi(0,int(cy-hy-3*k));
        int right=lo(dib.dsBm.bmWidth,int(cx+hx+3*k+1)),bottom=lo(dib.dsBm.bmHeight,int(cy+hy+3*k+1));
        int stride=right-l,rows=bottom-t;
        if(stride<3||rows<3||stride*rows>100000)return;
        GdiFlush();
        for(int j=0;j<rows;j++)CopyMemory(snapshot+j*stride,pixels+(t+j)*pitch+l,4*stride);
        auto read=[&](float x,float y){
            x=greater(0,lesser(x-l,stride-1.01f));y=greater(0,lesser(y-t,rows-1.01f));
            int u=int(x),v=int(y),a=int(256*(x-u)),b=int(256*(y-v));
            auto src=snapshot+v*stride+u;
            return blend(blend(src[0],src[1],a),blend(src[stride],src[stride+1],a),b);
        };
        float amplitude=force*k,inv=1.f/r;
        float xSlope=force*.055f*lesser(1.f,40*k/hx);
        for(int j=t;j<bottom;j++)for(int i=l;i<right;i++){
            float x=i+.5f-cx,y=j+.5f-cy;
            float ax=positive(fabsf(x)-flatX),ay=positive(fabsf(y)-flatY);
            float q=(ax*ax+ay*ay)*inv*inv;if(q>=1)continue;
            float nx=copysignf(ax*inv,x),ny=copysignf(ay*inv,y);
            float shell=smooth((q-.12f)*1.55f);
            float coverage=1-smooth((q-.53f)*2.128f);
            float bend=(.4f+3.1f*shell)*amplitude;
            float sx=i+coverage*(-nx*bend-x*xSlope+vx*amplitude*.9f);
            float sy=j+coverage*(-ny*bend-y*force*.055f+vy*amplitude*.9f);
            U ray=read(sx,sy);
            if(q>.10f){
                float scatter=coverage*amplitude*(.23f+shell*.9f);
                U a=read(sx+nx*scatter,sy+ny*scatter);
                U b=read(sx-nx*scatter,sy-ny*scatter);
                U dispersed=(a&0xff0000)|(ray&0x00ff00)|(b&0x0000ff);
                ray=mix(ray,blend(a,b,128),(.09f+.27f*shell)*force);
                ray=mix(ray,dispersed,.27f*shell*force);
            }
            pixels[j*pitch+i]=ray;
        }
        SecureZeroMemory(snapshot,stride*rows*4);
    }
};
bool lens(HDC dc,float cx,float cy,float width,float height,float radius,float scale,
          Kind kind,float hold,float lean=0,float offset=0){
    if(width<2||height<2)return false;
    hold=unit(hold);
    DIBSECTION img{};
    if(GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(img),&img)!=sizeof(img)||
       !img.dsBm.bmBits||img.dsBm.bmBitsPixel!=32)return false;
    int pitch=img.dsBm.bmWidthBytes/4;
    auto* dst=(U*)img.dsBm.bmBits;
    float hx=width/2,hy=height/2;
    radius=lesser(radius,lesser(hx,hy));
    bool thumb=kind==Thumb;
    float pad=(thumb?7:5)*scale;
    int l=hi(0,int(cx-hx-pad)),r=lo(img.dsBm.bmWidth,int(cx+hx+pad+1));
    int t=hi(0,int(cy-hy-pad)),b=lo(img.dsBm.bmHeight,int(cy+hy+pad+1));
    int w=r-l,h=b-t;
    if(w<2||h<2||w*h>100000)return false;
    GdiFlush();
    for(int j=0;j<h;j++)CopyMemory(snapshot+j*w,dst+(t+j)*pitch+l,w*4);
    auto sample=[&](float x,float y){
        x=greater(0,lesser(x-l-.5f,w-1.01f));y=greater(0,lesser(y-t-.5f,h-1.01f));
        int i=int(x),j=int(y),a=int((x-i)*256),f=int((y-j)*256);
        const U* p=snapshot+j*w+i;
        return blend(blend(*p,p[1],a),blend(p[w],p[w+1],a),f);
    };
    // The center is nearly planar. A short curved meniscus samples further
    // inside the track, with a sharper back reflection at grazing angles.
    float reach=(thumb?3.2f:4.4f)*scale;
    float invX=1.f/hx,invY=1.f/hy;
    float press=hold*(.85f+.15f*hold);
    float fall=1.f/(scale*scale*(thumb?6.f+10*hold:9.f));
    for(int j=t;j<b;j++)for(int i=l;i<r;i++){
        float x=i+.5f-cx,y=j+.5f-cy;
        float qx=fabsf(x)-hx+radius,qy=fabsf(y)-hy+radius;
        float u=positive(qx),v=positive(qy),norm=sqrtf(u*u+v*v);
        float d=norm+lesser(greater(qx,qy),0.f)-radius;
        U& pixel=dst[j*pitch+i];
        U base=pixel;
        if(d>-.5f){
            float tail=positive(d-(thumb?1.15f:1.6f)*scale*y*invY);
            float z=tail*tail*fall+1;
            float opacity=(thumb?.082f:kind==Key?.012f:kind==Selection?.013f:kind==Segment?.05f:.043f);
            opacity*=.7f+.3f*y*invY+.3f*press;
            opacity/=z*z;
            base=mix(base,0x0f1726,opacity);
            if(d>=.5f){pixel=base;continue;}
        }
        float nx,ny;
        if(qx<=0||qy<=0){nx=float(qx>qy);ny=1-nx;}
        else{float inv=1.f/norm;nx=u*inv;ny=v*inv;}
        if(x<0)nx=-nx;if(y<0)ny=-ny;
        float edge=1-smooth(-d/reach),rim=1-smooth((-d-.06f*scale)/(1.18f*scale));
        float convex=(thumb?.045f:.014f)+press*.045f;
        float bend=edge*scale*((thumb?2.8f:4.3f)+press*2.2f);
        float sx=cx+x*(1-convex)-nx*bend+lean*press*scale*.8f;
        float sy=cy+y*(1-convex)-ny*bend;
        if(thumb&&press>0){
            // A raised lens spreads the samples near its shoulder, revealing
            // both sides of the track instead of magnifying away its end.
            float side=unit(fabsf(x)*invX);
            // Oblique rays near a stop expose the rounded end below the lens.
            float stop=offset*offset;
            sx+=(x*(.09f+.31f*stop)+offset*scale*1.45f+nx*bend*1.42f)*press;
            sy+=(y*(.44f-.27f*side*side)+ny*bend*1.38f)*press;
        }
        U color=sample(sx,sy);
        if(thumb&&press>.01f){
            float spread=(.64f+.84f*(1-press))*scale;
            U horizontal=blend(sample(sx-spread,sy),sample(sx+spread,sy),128);
            U vertical=blend(sample(sx,sy-spread*.73f),sample(sx,sy+spread*.73f),128);
            color=mix(color,blend(horizontal,vertical,128),.59f);
        }
        if(edge>.04f){
            U scatter=sample(sx+nx*scale*1.15f,sy+ny*scale*1.15f);
            color=mix(color,scatter,.21f*edge);
        }
        float top=positive(-ny*.81f-nx*.58f),reverse=positive(.89f*ny+.46f*nx);
        float light=top*top+.84f*reverse*reverse;
        float glint=positive(1-fabsf((x*invX)-lean*.57f+.33f)*1.45f);
        if(thumb){
            float shelf=smooth((fabsf(y)*invY-.43f)*4.8f);
            color=mix(color,0xffffff,.985f-.818f*press);
            color=mix(color,0xffffff,(.33f*shelf+.075f*unit(y*invY))*press);
            float slant=unit(.54f+.45f*nx-.26f*ny);
            color=mix(color,slant>.53f?0xffeaca:0xb3efff,press*edge*edge*(.24f+.23f*light));
            if(rim>.01f)color=mix(color,sample(cx+x*.66f,cy+y*.53f),rim*press*unit(-ny+.12f)*.56f);
        }else if(kind==Primary){
            color=mix(color,0x15181f,.91f-.1f*press);
        }else if(kind==Dark){
            color=mix(color,0xffffff,.15f+.065f*hold);
        }else{
            float tint=kind==Selection?.59f:kind==Segment?.82f:.12f;
            color=mix(color,0xffffff,tint*(1-(kind==Segment?.36f:.59f)*press));
        }
        if(!thumb&&press>.01f){
            // Moving contact light. The body stays neutral once the user lets go.
            float tx=x*invX-lean*(1-press*.38f),ty=y*invY;
            float wave=unit(1-(tx*tx+ty*ty*.25f)/(.14f+press*1.2f));
            color=mix(color,0xffffff,wave*wave*press*(kind==Primary?.14f:.21f));
        }
        if(edge>0){
        float material=thumb?.28f+.72f*press:.11f+.89f*press;
        float reflection=(.16f+.84f*light)*rim*(.13f+.87f*material);
        color=mix(color,0x172335,edge*(1-rim)*(.004f+.062f*press));
        color=mix(color,0x172335,rim*(.012f+.15f*press)*(1-light));
        color=mix(color,0xffffff,reflection*(kind==Primary?.34f:1.f));
        }
        color=mix(color,0xffffff,glint*glint*(.011f+.12f*press)*unit(.35f-.65f*y*invY));
        pixel=d<=-.5f?color:mix(base,color,.5f-d);
    }
    SecureZeroMemory(snapshot,w*h*4);
    return true;
}
}
