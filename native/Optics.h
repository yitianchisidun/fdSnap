#pragma once
// The bitmap includes its own continuous alpha falloff, so the shell is drawn once.
constexpr int fringe=17;
struct Ray {uint32_t x;uint16_t y;BYTE alpha,spec,shadow,edge;int8_t nx,ny;};
struct Optics {
    int width=0,height=0;
    Ray* map=nullptr;
    void reset(){if(map)HeapFree(GetProcessHeap(),0,map);map=nullptr;width=height=0;}
    bool prepare(int w,int h,bool menu){
        if(width==w&&height==h&&map)return true;
        reset();width=w;height=h;
        map=(Ray*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(w+2*fringe)*(h+2*fringe)*sizeof(Ray));
        if(!map)return false;
        float k=menu?w/346.f:h/50.f;
        float rx=w*.5f,ry=h*.5f,r=menu?22.f*w/346:ry;
        auto pos=[](float a){return a<0?0.f:a;};
        auto sd=[&](float x,float y){
            float u=fabsf(x)-rx+r,v=fabsf(y)-ry+r;
            float a=pos(u),b=pos(v),m=u>v?u:v;
            return sqrtf(a*a+b*b)+(m<0?m:0)-r;
        };
        for(int j=-fringe;j<h+fringe;j++)for(int i=-fringe;i<w+fringe;i++){
            Ray& ray=map[(j+fringe)*(w+2*fringe)+i+fringe];
            float x=i+.5f-rx,y=j+.5f-ry,d=sd(x,y);
            if(d>-.5f){
                float z=pos(sd(x,y-(menu?3.3f:2.1f)));
                ray.shadow=(BYTE)(255.f*expf(-z*z/(menu?70.f:46.f)));
            }
            if(d>=.5f)continue;
            ray.alpha=(BYTE)limit(int(255*(.5f-d)),0,255);
            float nx=sd(x+.5f,y)-sd(x-.5f,y),ny=sd(x,y+.5f)-sd(x,y-.5f);
            float edge=expf(-pos(-d)*.282f/k),gain=menu?.058f:.039f;
            ray.edge=BYTE(255*edge);
            ray.nx=int8_t(limit(int(nx*96),-96,96));ray.ny=int8_t(limit(int(ny*96),-96,96));
            // A wide, weak convex profile covers the center. A short bevel bends the perimeter more.
            float sx=i-gain*x-edge*nx*5.8f*k,sy=j-(menu?.076f:.119f)*y-edge*ny*5.2f*k;
            ray.x=(uint32_t)((sx+12)*64);ray.y=(uint16_t)((sy+12)*64);
            float incidence=pos(-.58f*nx-.82f*ny)+.43f*pos(.75f*nx+.66f*ny);
            ray.spec=(BYTE)limit(int(4+edge*edge*(24+incidence*138)),0,165);
        }
        return true;
    }
} barOptics,menuOptics;
bool transparent=false,barMoving=false;
float panVelocity=0,panLift=0;
POINT grabAt{};
RECT barBefore{};
int luminance(U c){return (((c>>16)&255)*54+((c>>8)&255)*183+(c&255)*19)>>8;}
void material(Surface& dest,RECT box,bool& dark,bool menu){
    int w=wid(box),h=hgt(box),sw=w+fringe*2,sh=h+fringe*2;
    if((!dest.dc||dest.w!=sw||dest.h!=sh)&&!dest.create(sw,sh))return;
    auto& optics=menu?menuOptics:barOptics;
    if(!optics.prepare(w,h,menu)){dest.clear();return;}
    HIGHCONTRASTW hc{};hc.cbSize=sizeof hc;
    transparent=glass&&!GetSystemMetrics(SM_REMOTESESSION)&&
        !(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON));
    const int cols=(w+3)/4+7,rows=(h+3)/4+7;
    constexpr int maxCols=(84*Count+72)/4+7,maxRows=100;
    if(cols>maxCols||rows>maxRows){dest.clear();return;}
    U raw[maxRows][maxCols],grid[maxRows][maxCols];int brightness=0,detail=0;
    if(transparent){
        GdiFlush();
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
            int x=limit(box.left+4*i-12,0,frame.w-1),y=limit(box.top+4*j-12,0,frame.h-1);
            U c=raw[j][i]=average(x-2,y-2,x+2,y+2,frame);
            int l=luminance(c);brightness+=l;
            if(i)detail+=abs(l-luminance(raw[j][i-1]));
        }
        // A separable, symmetric five-tap kernel suppresses ghost glyphs
        // without turning the whole menu into an opaque white block.
        auto blur=[](U a,U b,U c,U d,U e){
            U inner=blend(b,d,128),outer=blend(a,e,128);
            return blend(inner,blend(c,outer,64),128);
        };
        U line[maxCols];
        for(int j=0;j<rows;j++){
            for(int i=0;i<cols;i++){
                auto p=raw[j];
                line[i]=blur(p[hi(i-2,0)],p[hi(i-1,0)],p[i],p[lo(i+1,cols-1)],p[lo(i+2,cols-1)]);
            }
            CopyMemory(raw[j],line,cols*4);
        }
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
            grid[j][i]=blur(raw[hi(j-2,0)][i],raw[hi(j-1,0)][i],raw[j][i],
                            raw[lo(j+1,rows-1)][i],raw[lo(j+2,rows-1)][i]);
        }
    }
    // Diffuse high-frequency ink before combining it with the focused ray.
    // The secondary pass works on the quarter-resolution grid only.
    if(transparent&&detail>cols*rows*2){
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
            U a=blend(grid[j][hi(i-2,0)],grid[j][lo(i+2,cols-1)],128);
            U b=blend(grid[hi(j-2,0)][i],grid[lo(j+2,rows-1)][i],128);
            raw[j][i]=blend(grid[j][i],blend(a,b,128),160);
        }
        for(int j=0;j<rows;j++)CopyMemory(grid[j],raw[j],cols*sizeof(U));
    }
    int mean=brightness/(rows*cols),contrast=limit(detail/(rows*cols),0,42);
    dark=transparent&&mean<(barMoving?(dark?127:109):118);
    int shadow=(menu?13:11)+contrast/2;
    int tint=(menu?45:28)+contrast;
    auto tap=[&](int x,int y){return displayedPixel(limit(x,0,frame.w-1),limit(y,0,frame.h-1));};
    // Keep a full-resolution ray alongside the low-frequency scatter grid.
    // Sampling only the downscaled grid erased fine type and lines entirely.
    auto rayAt=[&](int ux,int uy){
        int x=box.left+(ux>>6)-12,y=box.top+(uy>>6)-12;
        int a=(ux&63)*4,b=(uy&63)*4;
        return blend(blend(tap(x,y),tap(x+1,y),a),blend(tap(x,y+1),tap(x+1,y+1),a),b);
    };
    float speed=Liquid::unit(fabsf(panVelocity)+fabsf(panLift));
    int dx=barMoving?int(124*panVelocity):0,dy=barMoving?int(124*panLift):0;
    float travel=.49f*panVelocity+.57f*panLift;
    if(barMoving)travel+=.6f*tanhf(((box.left-barBefore.left)+.73f*(box.top-barBefore.top))/160.f);
    const float dpiScale=menu?w/346.f:h/50.f;
    for(int i=0;i<sw*sh;i++){
        const Ray& ray=optics.map[i];
        int a=ray.alpha;
        if(!a){dest.pixels[i]=((ray.shadow*shadow/255u)<<24)|0x132034;continue;}
        U c=0xf6f6f5;
        if(transparent){
            int u=lo(cols-2,ray.x>>8),v=lo(rows-2,ray.y>>8),r=ray.x&255,q=ray.y&255;
            U local=blend(blend(grid[v][u],grid[v][u+1],r),blend(grid[v+1][u],grid[v+1][u+1],r),q);
            int weight=barMoving?(menu?28:41)+lo(108,ray.spec*2):(menu?hi(5,18-contrast):hi(9,28-contrast))+lo(30,ray.spec/2);
            int sx=int(ray.x)+dx,sy=int(ray.y)+dy;
            U focus=rayAt(sx,sy);
            U spill=focus;float separation=0;
            if(barMoving&&ray.edge>23){
                // Blue bends further inward than red. Steep shoulders and
                // motion increase the gap only on pixels with real contrast.
                int strength=int((.70f+1.18f*speed)*ray.edge*dpiScale);
                int ax=ray.nx*strength/256,ay=ray.ny*strength/256;
                U warm=rayAt(sx+ax*2/3,sy+ay*2/3),cool=rayAt(sx-ax,sy-ay);
                spill=(warm&0xff0000)|(focus&0xff00)|(cool&255);
                separation=Liquid::contrast(warm,cool)*(ray.edge/255.f);
                focus=blend(focus,spill,int(221*separation));
            }
            local=blend(local,focus,weight);
            int l=luminance(local);
            int mix=hi(tint,dark?limit(266-23500/hi(1,l),0,182):limit(262-20200/hi(1,255-l),0,188));
            if(barMoving)mix=lo(mix,menu?167:159);
            c=blend(local,dark?0x18191e:0xf8f8fa,mix);
            // Give featureless white pages a neutral, low-contrast silver body.
            if(!dark&&l>204)c=blend(c,0xc5c9d1,(l-204)*(menu?19:10)/10);
            if(dark&&l<46)c=blend(c,0x474851,(46-l)*2);
            c=blend(c,0xffffff,dark?ray.spec*2/3:ray.spec);
            if(barMoving&&ray.edge>22){
                float u=(i%sw-fringe+.5f)*2/w-1,v=(i/sw-fringe+.5f)*2/h-1;
                // Pick up color reflected by objects just outside the frame.
                int x=box.left+i%sw-fringe,y=box.top+i/sw-fringe;
                U adjacent=tap(x+int(ray.nx*.084f*dpiScale),y+int(ray.ny*.084f*dpiScale));
                // A reflected edge follows objects crossing the normal, never
                // the outline of the control. Avoid painting a colored ring.
                U inside=tap(x-int(ray.nx*.032f*dpiScale),y-int(ray.ny*.032f*dpiScale));
                float signal=Liquid::contrast(inside,adjacent);
                if(signal>0)c=Liquid::mix(c,adjacent,signal*ray.edge*(.00048f+.00089f*speed));
                if(separation>0)c=Liquid::mix(c,spill,(.19f+.15f*speed)*separation);
                c=Liquid::glimmer(c,u,v,ray.edge/255.f,.56f+.44f*speed,travel);
            }
        }
        dest.pixels[i]=c|(U(a)<<24);
    }
}
void drawGlass(Graphics& g,Surface& bitmap,int x,int y){
    Bitmap pixels(bitmap.w,bitmap.h,bitmap.w*4,PixelFormat32bppARGB,(BYTE*)bitmap.pixels);
    g.DrawImage(&pixels,x-fringe,y-fringe,bitmap.w,bitmap.h);
}
int held=-1,sliding=0,hotChoice=0;
float opening=1,pressAmount=0;
int bounce=-1;
ULONGLONG openedAt=0,releasedAt=0,closingAt=0;
float closingFrom=1;
ULONGLONG replayClock=0,heldSince=0;
float heldPressure=0,releasePressure=0;
ULONGLONG opticsNow(){return testing&&replayClock?replayClock:GetTickCount64();}
bool motion(){
    if(testing&&replayClock)return true;
    BOOL enabled=TRUE;
    return !testing&&!GetSystemMetrics(SM_REMOTESESSION)&&
        (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0)||enabled);
}
void redrawPart(RECT area){
    if(!screen)return;InflateRect(&area,fringe+2,fringe+2);InvalidateRect(screen,&area,FALSE);
}
void animate(){
    if(screen&&!testing&&motion())SetTimer(screen,7,15,nullptr);
}
struct PanelMotion {
    int thumb=0,choice=0;
    bool down=false;
    float force=0,releaseForce=0,velocity=0,toolFrom=0;
    int contactY=0;
    ULONGLONG start=0,moveTime=0;
    float position(ULONGLONG now)const{
        if(!moveTime)return float(tool);
        float t=Liquid::unit((now-moveTime)/205.f);
        return tool+(toolFrom-tool)*(1-t)*(1-t)*(1-t)*(1-1.4f*t);
    }
    void begin(int id){
        thumb=id>=61&&id<=65?id:0;choice=thumb?0:id;
        velocity=0;down=true;force=motion()?0:1;
        start=opticsNow();animate();
    }
    void finish(){
        releaseForce=force;down=false;start=opticsNow();
        if(!motion()){force=0;thumb=choice=0;}
        else animate();
    }
} panelMotion;
void animateStep(){
    ULONGLONG now=opticsNow();
    if(closingAt&&panel.dc){
        float t=Liquid::unit(float(now-closingAt)/128.f);
        opening=closingFrom*(1-Liquid::smooth(t));
        redrawPart(pane);
        if(t>=1)hidePanel();
    }else if(opening<1&&panel.dc){
        float t=lo(188,(int)(now-openedAt))/188.f;
        opening=1-(1-t)*(1-t)*(1-t);
        redrawPart(pane);
    }else opening=1;
    bool active=false;
    if(held>=0&&heldPressure<1){
        float u=1-Liquid::unit((now-heldSince)/93.f);
        heldPressure=1-u*u*u;active=heldPressure<1;redrawPart(bar);
    }
    if(bounce>=0){
        float t=lo(155,(int)(now-releasedAt))/155.f;
        pressAmount=(1-Liquid::smooth(t))*(releasePressure+(1-releasePressure)*Liquid::smooth(t*4));
        if(t>=1)bounce=-1;
        redrawPart(bar);
    }
    if(panelMotion.moveTime){
        if(now-panelMotion.moveTime>=210)panelMotion.moveTime=0;
        else active=true;
        redrawPart(bar);
    }
    if((panelMotion.thumb||panelMotion.choice)&&panel.dc){
        float t=Liquid::unit((now-panelMotion.start)/(panelMotion.down?94.f:166.f));
        panelMotion.force=panelMotion.down?1-(1-t)*(1-t):(1-Liquid::smooth(t))*(panelMotion.releaseForce+(1-panelMotion.releaseForce)*Liquid::smooth(t*4));
        if(t>=1&&!panelMotion.down)panelMotion.thumb=panelMotion.choice=0;
        if(t<1)active=true;
        redrawPart(pane);
    }
    if(!active&&!closingAt&&opening>=1&&bounce<0)KillTimer(screen,7);
}
