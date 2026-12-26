#pragma once
// Times are absolute, so a slow paint skips stale samples, never queues them.
constexpr UINT_PTR motionTimer=81;
int segStart(int id){return id>=40&&id<=43?40:id>=44&&id<=46?44:id>=200&&id<=205?200:-1;}
bool toggleId(int id){return id>=20&&id<=26&&id!=22&&id!=23;}
bool brushTrack(int id){return id>=60&&id<64;}
int brushLimit(int id,bool upper){
    const int mins[]={1,12,6,4},maxs[]={16,96,160,48};
    return upper?maxs[id-60]:mins[id-60];
}
int& brushValue(int id){
    return id==60?thickness:id==61?txtSize:id==62?diam:grain;
}
int brushReading(int id,float v){
    int a=brushLimit(id,false),b=brushLimit(id,true);
    int step=id==62?2:1;
    return a+int(roundf(Liquid::unit(v)*(b-a)/step))*step;
}
bool tabId(int id){return id>=10&&id<=16;}
float relax(float t){
    t=Liquid::unit(t);
    float u=1-t;
    return 1-u*u*u*(1-1.7f*t);
}
struct Gesture {
    int id=-1;
    float contact=0,priorForce=0,anchor=0,at=0,to=0,initial=0,lean=0,press=0,displacement=0;
    bool down=false,dragged=false;
    ULONGLONG start=0;
    float age(ULONGLONG now)const{return now>=start?float(now-start):0;}
    float value(ULONGLONG now)const{
        if(!down)return at+(to-at)*relax(age(now)/212.f);
        if(segStart(id)>=0&&!dragged)return initial+(at-initial)*relax(age(now)/147.f);
        return at;
    }
    float force(ULONGLONG now)const{
        float dt=age(now);
        if(down){
            float u=1-Liquid::unit(dt/117.f);
            return 1-(1-priorForce)*u*u*u;
        }
        float u=1-Liquid::smooth(dt/190.f);
        return u*(press+(.95f-press)*Liquid::smooth(dt/42.f));
    }
} gesture;
struct PageSlide {
    float from=0;
    int previous=0;
    bool active=false;
    ULONGLONG start=0;
    float phase(ULONGLONG now)const{return active?Liquid::unit(float(now-start)/265.f):1;}
    float position(ULONGLONG now)const{return from+(page-from)*relax(phase(now));}
} slide;
Surface canvas,departing,arriving;
bool partial=false;
RECT motionArea(){
    int id=gesture.id;
    if(slide.active)return {0,0,px(W),px(H)};
    if(segStart(id)==200)return {0,0,px(W),px(H)};
    if(tabId(id))return {0,px(65),px(198),px(391)};
    for(int i=0;i<count;i++)if(hits[i].id==id){
        auto a=hits[i].box;
        if(toggleId(id)){a.left=px(668);a.right=px(757);}
        else if(segStart(id)>=0){a.left=px(477);a.right=px(756);InflateRect(&a,0,px(10));}
        else return {0,0,px(W),px(H)};
        return a;
    }
    return {0,0,px(W),px(H)};
}
void refreshMotion(HWND w){
    RECT r=motionArea();
    InvalidateRect(w,&r,FALSE);
}
bool simulated=false,ticking=false;
ULONGLONG sampleClock=0;
ULONGLONG clockMs(){
    if(simulated)return sampleClock;
    static LARGE_INTEGER hz{};
    if(!hz.QuadPart)QueryPerformanceFrequency(&hz);
    LARGE_INTEGER now;QueryPerformanceCounter(&now);
    return ULONGLONG(now.QuadPart*1000/hz.QuadPart);
}
bool animated(){return simulated||motion();}
void schedule(){
    if(!simulated&&prefs&&animated()&&!ticking)ticking=SetTimer(prefs,motionTimer,15,nullptr)!=0;
}
void endMotion(){
    if(prefs&&ticking)KillTimer(prefs,motionTimer);
    ticking=partial=false;gesture={};slide={};departing.clear();arriving.clear();pressed=-1;
}
void tick(ULONGLONG now){
    if(slide.active&&slide.phase(now)>=1){slide.active=false;departing.clear();arriving.clear();}
    bool moving=slide.active;
    if(gesture.id>=0){
        bool alive=gesture.age(now)<(gesture.down?155:220);
        if(!gesture.down&&!alive)gesture={};
        moving|=alive;
    }
    if(!moving&&ticking){KillTimer(prefs,motionTimer);ticking=false;}
}
float navPosition(ULONGLONG now){
    return tabId(gesture.id)&&gesture.down&&gesture.dragged?gesture.at:slide.position(now);
}
float current(int id){
    if(brushTrack(id))return float(brushValue(id)-brushLimit(id,false))/(brushLimit(id,true)-brushLimit(id,false));
    if(toggleId(id))return switchState(id)?1.f:0.f;
    if(segStart(id)==40)return float(rate);
    if(segStart(id)==44)return float(quality);
    if(segStart(id)==200)return float(Keys::tab);
    return tabId(id)?float(page):0.f;
}
void startGesture(int id,POINT p){
    ULONGLONG now=clockMs();
    float start=current(id);
    bool resume=!gesture.down&&((gesture.id==id&&id>=0)||(segStart(id)>=0&&segStart(gesture.id)==segStart(id)));
    float pressure=resume?gesture.force(now):0.f;
    if(resume)start=gesture.value(now);
    gesture={};gesture.id=id;gesture.start=now;gesture.down=true;
    gesture.priorForce=pressure;
    gesture.contact=p.x*96.f/dpi;
    gesture.anchor=(tabId(id)?p.y:p.x)*96.f/dpi;
    gesture.initial=gesture.at=start;
    if(segStart(id)>=0)gesture.at=id-segStart(id);
    if(brushTrack(id))gesture.at=Liquid::unit((gesture.contact-408)/143);
    schedule();
}
void track(POINT p){
    auto& g=gesture;int id=g.id;
    if(id<0||!g.down)return;
    float x=p.x*96.f/dpi,y=p.y*96.f/dpi;
    float delta=(tabId(id)?y:x)-g.anchor;
    if(fabsf(delta)>3)g.dragged=true;
    float old=g.at;
    if(brushTrack(id))g.at=Liquid::unit((x-408)/143);
    else if(toggleId(id)&&g.anchor>=681){
        float v=g.initial+delta/17;
        g.at=Liquid::unit(v)+.095f*tanhf((v-Liquid::unit(v))*1.25f);
    }else if(tabId(id)&&g.dragged){
        g.at=6*Liquid::unit((y-98.5f)/264);
    }else if(segStart(id)==200&&g.dragged){
        g.at=5*Liquid::unit((x-268)/450.f);
    }else if(segStart(id)>=0&&g.dragged){
        int n=segStart(id)==40?4:3,width=n==4?62:83;
        g.at=(n-1)*Liquid::unit(((x-741+n*width)/width-.5f)/(n-1));
    }else g.displacement=2.8f*tanhf(delta*.08f);
    g.contact=x;
    if(fabsf(g.at-old)>.0001f||!g.dragged)
        g.lean=.32f*g.lean+.68f*tanhf((g.at-old)*5+delta*.008f);
}
void releaseGesture(){
    ULONGLONG now=clockMs();
    auto& g=gesture;g.at=g.value(now);g.press=g.force(now);g.start=now;g.down=false;
    g.to=current(g.id);
    if(!animated())g={};else schedule();
}
void changePage(int next){
    partial=false;arriving.clear();
    auto now=clockMs();float position=navPosition(now);
    if(animated()&&(next!=page||fabsf(position-next)>.01f)){
        if(next==page)departing.clear();
        if(next!=page&&canvas.dc){
            departing.take(canvas,{px(205),px(14),px(782),px(492)});
        }
        slide={position,page,true,now};schedule();
    }else{slide={};departing.clear();}
    page=next;focus=page;over=-1;
}
void transition(HDC dc,ULONGLONG now){
    if(!slide.active||!departing.dc)return;
    float t=slide.phase(now);
    int x=px(205),y=px(14),w=departing.w,h=departing.h;
    if(t>=.91f){if(arriving.dc)BitBlt(dc,x,y,w,h,arriving.dc,0,0,SRCCOPY);return;}
    if(!arriving.dc||dc!=canvas.dc||x+w>canvas.w||y+h>canvas.h||w>arriving.w||h>arriving.h)return;
    // A traveling dissolve keeps the rest of the document visible. Each
    // scanline has just one baseline. Keep the window buttons stationary.
    GdiFlush();
    bool forward=slide.previous<page;
    for(int j=0;j<h;j++){
        float phase=(forward?j:h-1-j)/float(h);
        float u=Liquid::unit((t-.52f*phase)/.38f);
        bool old=u<.39f;
        float fade=old?Liquid::smooth(u/.39f):1-Liquid::smooth((u-.39f)/.61f);
        Surface& source=old?departing:arriving;
        int shift=int(roundf((forward?1:-1)*(old?-1:1)*fade*px(4)));
        int line=limit(j-shift,0,h-1);
        U* dst=canvas.pixels+(y+j)*canvas.w+x;
        U* src=source.pixels+source.w*line;
        int span=j+y<px(75)?px(679)-x:w;
        int a=int(fade*256);
        if(!a)CopyMemory(dst,src,span*4);
        else for(int i=0;i<span;i++)dst[i]=blend(src[i],paperColor,a);
    }
}
