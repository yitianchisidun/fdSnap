#pragma once
// Local, read-before-write refraction on the existing top-down DIB.
// All inputs are physical pixels. The optical surface never samples the desktop.
namespace Liquid {
enum Kind {Thumb, Selection, Key, Primary, Segment, Dark};
float unit(float x){return x<0?0:x>1?1:x;}
float smooth(float x){x=unit(x);return x*x*(3-2*x);}
float positive(float x){return x>0?x:0;}
U mix(U a,U b,float t){return blend(a,b,int(unit(t)*256+.5f));}
bool lens(HDC dc,float cx,float cy,float width,float height,float radius,float scale,
          Kind kind,float hold,float lean=0){
    if(width<2||height<2)return false;
    hold=unit(hold);
    DIBSECTION img{};
    if(GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(img),&img)!=sizeof(img)||
       !img.dsBm.bmBits||img.dsBm.bmBitsPixel!=32)return false;
    int pitch=img.dsBm.bmWidthBytes/4;
    auto* dst=(U*)img.dsBm.bmBits;
    float hx=width/2,hy=height/2;
    radius=fminf(radius,fminf(hx,hy));
    bool thumb=kind==Thumb;
    float pad=(thumb?7:5)*scale;
    int l=hi(0,int(cx-hx-pad)),r=lo(img.dsBm.bmWidth,int(cx+hx+pad+1));
    int t=hi(0,int(cy-hy-pad)),b=lo(img.dsBm.bmHeight,int(cy+hy+pad+1));
    int w=r-l,h=b-t;
    if(w<2||h<2||w*h>100000)return false;
    static U snapshot[100000]; // shared by non-reentrant UI-thread draws, zeroed after use
    GdiFlush();
    for(int j=0;j<h;j++)CopyMemory(snapshot+j*w,dst+(t+j)*pitch+l,w*4);
    auto sample=[&](float x,float y){
        x=fmaxf(0,fminf(x-l-.5f,w-1.01f));y=fmaxf(0,fminf(y-t-.5f,h-1.01f));
        int i=int(x),j=int(y),a=int((x-i)*256),f=int((y-j)*256);
        const U* p=snapshot+j*w+i;
        return blend(blend(*p,p[1],a),blend(p[w],p[w+1],a),f);
    };
    // The center is nearly planar. A short curved meniscus samples further
    // inside the track, with a sharper back reflection at grazing angles.
    float reach=(thumb?3.2f:4.4f)*scale;
    float press=hold*(.85f+.15f*hold);
    float fall=1.f/(scale*scale*(thumb?6.f+10*hold:9.f));
    for(int j=t;j<b;j++)for(int i=l;i<r;i++){
        float x=i+.5f-cx,y=j+.5f-cy;
        float qx=fabsf(x)-hx+radius,qy=fabsf(y)-hy+radius;
        float u=positive(qx),v=positive(qy),norm=sqrtf(u*u+v*v);
        float d=norm+fminf(fmaxf(qx,qy),0.f)-radius;
        U& pixel=dst[j*pitch+i];
        U base=pixel;
        if(d>-.5f){
            float tail=positive(d-(thumb?1.15f:1.6f)*scale*y/hy);
            float z=tail*tail*fall+1;
            float opacity=(thumb?.082f:kind==Key?.012f:kind==Selection?.013f:kind==Segment?.05f:.043f);
            opacity*=.7f+.3f*y/hy+.3f*press;
            opacity/=z*z;
            base=mix(base,0x0f1726,opacity);
            if(d>=.5f){pixel=base;continue;}
        }
        float nx=norm>.001f?u/norm:float(qx>qy),ny=norm>.001f?v/norm:float(qy>=qx);
        if(x<0)nx=-nx;if(y<0)ny=-ny;
        float edge=1-smooth(-d/reach),rim=1-smooth((-d-.06f*scale)/(1.18f*scale));
        float convex=(thumb?.045f:.014f)+press*.045f;
        float bend=edge*scale*((thumb?2.8f:4.3f)+press*2.2f);
        float sx=cx+x*(1-convex)-nx*bend+lean*press*scale*.8f;
        float sy=cy+y*(1-convex)-ny*bend;
        if(thumb&&press>0){
            // A raised lens spreads the samples near its shoulder, revealing
            // both sides of the track instead of magnifying away its end.
            sx+=(x*.085f+nx*bend*1.54f)*press;
            sy+=(y*.16f+ny*bend*1.42f)*press;
        }
        U color=sample(sx,sy);
        if(edge>.04f){
            U scatter=sample(sx+nx*scale*1.15f,sy+ny*scale*1.15f);
            color=mix(color,scatter,.21f*edge);
        }
        float top=positive(-ny*.81f-nx*.58f),reverse=positive(.89f*ny+.46f*nx);
        float light=top*top+.84f*reverse*reverse;
        float glint=positive(1-fabsf((x/hx)-lean*.57f+.33f)*1.45f);
        if(thumb){
            color=mix(color,0xffffff,.998f-.902f*press);
            color=mix(color,0xffffff,(.02f+.18f*unit(y/hy))*press);
        }else if(kind==Primary){
            color=mix(color,0x15181f,.91f-.1f*press);
        }else if(kind==Dark){
            color=mix(color,0xffffff,.15f+.065f*hold);
        }else{
            float tint=kind==Selection?.63f:kind==Segment?.93f:.12f;
            color=mix(color,0xffffff,tint*(1-.57f*press));
        }
        float material=thumb?.28f+.72f*press:.11f+.89f*press;
        float reflection=(.16f+.84f*light)*rim*(.13f+.87f*material);
        color=mix(color,0x172335,edge*(1-rim)*(.004f+.062f*press));
        color=mix(color,0x172335,rim*(.012f+.15f*press)*(1-light));
        color=mix(color,0xffffff,reflection*(kind==Primary?.34f:1.f));
        color=mix(color,0xffffff,glint*glint*(.011f+.12f*press)*unit(.35f-.65f*y/hy));
        pixel=mix(base,color,.5f-d);
    }
    SecureZeroMemory(snapshot,w*h*4);
    return true;
}
}
