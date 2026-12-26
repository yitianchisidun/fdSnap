#pragma once
// The bitmap includes its own continuous alpha falloff, so the shell is drawn once.
constexpr int fringe=17;
struct Ray {uint16_t x,y;BYTE alpha,spec,shadow;};
struct Optics {
    int width=0,height=0;
    Ray* map=nullptr;
    void reset(){if(map)HeapFree(GetProcessHeap(),0,map);map=nullptr;width=height=0;}
    bool prepare(int w,int h,bool menu){
        if(width==w&&height==h&&map)return true;
        reset();width=w;height=h;
        map=(Ray*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(w+2*fringe)*(h+2*fringe)*sizeof(Ray));
        if(!map)return false;
        float rx=w*.5f,ry=h*.5f,r=menu?19.f:ry;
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
            float edge=expf(-pos(-d)*.32f),gain=menu?.052f:.035f;
            // A wide, weak convex profile covers the center. A short bevel bends the perimeter more.
            float sx=i-gain*x-edge*nx*5.2f,sy=j-(menu?.068f:.11f)*y-edge*ny*4.7f;
            ray.x=(uint16_t)((sx+12)*64);ray.y=(uint16_t)((sy+12)*64);
            float incidence=pos(-.58f*nx-.82f*ny)+.43f*pos(.75f*nx+.66f*ny);
            ray.spec=(BYTE)limit(int(4+edge*edge*(24+incidence*138)),0,165);
        }
        return true;
    }
} barOptics,menuOptics;
bool transparent=false;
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
    constexpr int maxCols=(42*Count+13)/4+7;
    if(cols>maxCols||rows>58){dest.clear();return;}
    U raw[58][maxCols],grid[58][maxCols];int brightness=0,detail=0;
    if(transparent){
        GdiFlush();
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
            int x=limit(box.left+4*i-12,0,frame.w-1),y=limit(box.top+4*j-12,0,frame.h-1);
            U c=raw[j][i]=average(x-2,y-2,x+2,y+2,frame);
            int l=luminance(c);brightness+=l;
            if(i)detail+=abs(l-luminance(raw[j][i-1]));
        }
        int jump=menu?2:1;
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
            int l=hi(i-jump,0),r=lo(i+jump,cols-1),t=hi(j-jump,0),b=lo(j+jump,rows-1);
            U corners=blend(blend(raw[t][l],raw[t][r],128),blend(raw[b][l],raw[b][r],128),128);
            U sides=blend(blend(raw[j][l],raw[j][r],128),blend(raw[t][i],raw[b][i],128),128);
            grid[j][i]=blend(blend(corners,sides,162),raw[j][i],menu?33:56);
        }
    }
    int mean=brightness/(rows*cols),contrast=limit(detail/(rows*cols),0,42);
    dark=transparent&&mean<118;
    int shadow=(menu?15:11)+contrast/2;
    int tint=(menu?65:41)+contrast;
    for(int i=0;i<sw*sh;i++){
        const Ray& ray=optics.map[i];
        int a=ray.alpha;
        if(!a){dest.pixels[i]=((ray.shadow*shadow/255u)<<24)|0x132034;continue;}
        U c=0xf6f6f5;
        if(transparent){
            int u=lo(cols-2,ray.x>>8),v=lo(rows-2,ray.y>>8),r=ray.x&255,q=ray.y&255;
            U local=blend(blend(grid[v][u],grid[v][u+1],r),blend(grid[v+1][u],grid[v+1][u+1],r),q);
            int l=luminance(local);
            int mix=hi(tint,dark?limit(266-23500/hi(1,l),0,182):limit(262-20200/hi(1,255-l),0,188));
            c=blend(local,dark?0x101725:0xffffff,mix);
            c=blend(c,0xffffff,dark?ray.spec*2/3:ray.spec);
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
ULONGLONG openedAt=0,releasedAt=0;
bool motion(){
    BOOL enabled=TRUE;
    return !testing&&!GetSystemMetrics(SM_REMOTESESSION)&&
        (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0)||enabled);
}
void redrawPart(RECT area){
    if(!screen)return;InflateRect(&area,fringe+2,fringe+2);InvalidateRect(screen,&area,FALSE);
}
void animate(){
    if(screen&&motion())SetTimer(screen,7,15,nullptr);
}
struct PanelMotion {
    int thumb=0,choice=0;
    bool down=false;
    float force=0,releaseForce=0,velocity=0,toolFrom=0;
    ULONGLONG start=0,moveTime=0;
    float position(ULONGLONG now)const{
        if(!moveTime)return float(tool);
        float t=Liquid::unit((now-moveTime)/205.f);
        return tool+(toolFrom-tool)*(1-t)*(1-t)*(1-t)*(1-1.4f*t);
    }
    void begin(int id){
        thumb=id>=61&&id<=65?id:0;choice=thumb?0:id;
        velocity=0;down=true;force=motion()?0:1;
        start=GetTickCount64();animate();
    }
    void finish(){
        releaseForce=force;down=false;start=GetTickCount64();
        if(!motion()){force=0;thumb=choice=0;}
        else animate();
    }
} panelMotion;
void animateStep(){
    ULONGLONG now=GetTickCount64();
    if(opening<1&&panel.dc){
        float t=lo(172,(int)(now-openedAt))/172.f;
        opening=1-(1-t)*(1-t)*(1-t);
        redrawPart(pane);
    }else opening=1;
    if(bounce>=0){
        float t=lo(155,(int)(now-releasedAt))/155.f;
        pressAmount=cosf(t*5)*(1-t)*(1-t);
        if(t>=1)bounce=-1;
        redrawPart(bar);
    }
    bool active=false;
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
    if(!active&&opening>=1&&bounce<0)KillTimer(screen,7);
}
