#pragma once
// Times are absolute, so a slow paint skips stale samples, never queues them.
constexpr UINT_PTR motionTimer=81;
int segStart(int id){return id>=40&&id<=43?40:id>=44&&id<=46?44:id>=200&&id<=205?200:-1;}
bool toggleId(int id){return id>=20&&id<=26&&id!=22;}
bool brushTrack(int id){return id>=60&&id<=64;}
int brushLimit(int id,bool upper){
    const int mins[]={1,12,6,4,1},maxs[]={16,96,160,48,60};
    return upper?maxs[id-60]:mins[id-60];
}
int& brushValue(int id){
    return id==60?thickness:id==61?txtSize:id==62?diam:id==63?grain:delaySeconds;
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
    Liquid::SegmentTravel travel;
    float dragVelocity=0;
    ULONGLONG lastMove=0;
    int id=-1;
    float contact=0,priorForce=0,anchor=0,at=0,to=0,initial=0,lean=0,press=0,displacement=0;
    bool down=false,dragged=false;
    bool caughtOpening=false;
    POINT pressPoint{};
    ULONGLONG start=0;
    float age(ULONGLONG now)const{return now>=start?float(now-start):0;}
    float value(ULONGLONG now)const{
        if(segStart(id)>=0){
            float v=down&&dragged?at:travel.sample(now);
            return Liquid::greater(0,Liquid::lesser(segStart(id)==40?3.f:segStart(id)==44?2.f:5.f,v));
        }
        if(!down)return at+(to-at)*relax(age(now)/212.f);
        return at;
    }
    float flow(ULONGLONG now)const{
        if(down&&dragged)return lean;
        return tanhf(travel.sample(now,true)*58);
    }
    float force(ULONGLONG now)const{
        float dt=age(now);
        if(down){
            float u=1-Liquid::unit(dt/117.f);
            return 1-(1-priorForce)*u*u*u;
        }
        if(segStart(id)>=0){
            float lift=press+(.83f-press)*Liquid::smooth(dt/78.f);
            return lift*(1-Liquid::smooth((dt-45)/220.f));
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
Surface canvas,arriving;
int paintedShift=0;
bool partial=false;
// The first settings frame is the real interface. Only its content and
// brand mark move. Keep the title bar and the window hit bounds fixed.
struct Arrival {
    bool pending=false,active=false;
    ULONGLONG start=0;
    int shift=-1,opacity=-1;
    static constexpr int duration=285;
    static float progress(float t){
        t=Liquid::unit(t);
        return (1-(1+6*t)*expf(-6*t))/(1-7*expf(-6.f));
    }
} arrival;
RECT motionArea(){
    int id=gesture.id;
    if(slide.active)return {0,0,px(W),px(H)};
    if(segStart(id)==200)return {px(204),px(65),px(782),px(122)};
    if(tabId(id))return {0,px(76),px(198),px(391)};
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
// Share a display-paced wakeup between segment travel and pin zoom.
// No global timer resolution changes, background thread or idle polling.
struct FrameClock {
    HWND pin=nullptr;
    bool yielded=false;
    HANDLE timer=nullptr;
    HMONITOR monitor=nullptr;
    int rate=60;
    bool enabled=false;
    LONGLONG next=0,frequency=0;
    void stop(){
        if(timer){CloseHandle(timer);timer=nullptr;}
        pin=nullptr;yielded=false;
    }
    bool arm(){
        LARGE_INTEGER t,due;
        QueryPerformanceCounter(&t);
        LONGLONG step=frequency/rate;
        if(next<t.QuadPart-step)next=t.QuadPart;
        next+=step;
        if(next<=t.QuadPart)next+=step;
        due.QuadPart=-((next-t.QuadPart)*10000000/frequency+1);
        return SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)!=FALSE;
    }
    bool start(HWND target=nullptr){
        if(!enabled||timer||(!target&&segStart(gesture.id)<0))return false;
        // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION is optional on early builds.
        timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_MODIFY_STATE|SYNCHRONIZE);
        if(!timer)return false;
        pin=target;
        HMONITOR current=MonitorFromWindow(pin?pin:prefs,MONITOR_DEFAULTTONEAREST);
        if(!monitor||current!=monitor){
            MONITORINFOEXW info{};info.cbSize=sizeof(info);
            DEVMODEW mode{};mode.dmSize=sizeof(mode);
            rate=60;
            if(GetMonitorInfoW(current,&info)&&EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode)&&
               mode.dmDisplayFrequency>=30)rate=lo(144,int(mode.dmDisplayFrequency));
            monitor=current;
        }
        LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);frequency=hz.QuadPart;next=0;
        if(arm())return true;
        stop();return false;
    }
    void fallback(){
        HWND target=pin;stop();
        if(target){
            if(!SetTimer(target,Pins::zoomTimerId,15,nullptr)){
                auto p=(Pins::Pin*)GetWindowLongPtrW(target,GWLP_USERDATA);
                if(p)p->advance(p->clock+221);
            }
        }else ticking=SetTimer(prefs,motionTimer,15,nullptr)!=0;
    }
    bool message(MSG& event){
        while(timer){
            if(yielded){
                yielded=false;
                if(PeekMessageW(&event,nullptr,0,0,PM_REMOVE))return true;
                if(!timer)break;
            }
            DWORD status=MsgWaitForMultipleObjectsEx(1,&timer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(status==WAIT_OBJECT_0){
                if(!arm()){fallback();return false;}
                if(pin){
                    // Dispatch one zoom step; a continuous input stream
                    // must not defer every frame until the wheel stops.
                    yielded=true;
                    event={};event.hwnd=pin;event.message=WM_TIMER;event.wParam=Pins::zoomTimerId;
                    return true;
                }
                // A slow paint must not starve a reversal, release or quit.
                if(PeekMessageW(&event,nullptr,0,0,PM_REMOVE))return true;
                SendMessageW(prefs,WM_TIMER,motionTimer,0);
                UpdateWindow(prefs);
                return false;
            }
            if(status==WAIT_FAILED){fallback();break;}
            if(PeekMessageW(&event,nullptr,0,0,PM_REMOVE))return true;
        }
        return false;
    }
} frames;
bool startPinClock(HWND w){return frames.start(w);}
void stopPinClock(HWND w){if(frames.pin==w)frames.stop();}
bool nextEvent(MSG& event){
    while(frames.timer){
        if(frames.message(event))return event.message!=WM_QUIT;
    }
    return GetMessageW(&event,nullptr,0,0)>0;
}
void schedule(){
    if(simulated||!prefs||!animated())return;
    if(ticking&&!frames.timer&&frames.enabled&&segStart(gesture.id)>=0){
        if(frames.start())KillTimer(prefs,motionTimer);
    }else if(!ticking)ticking=frames.start()||SetTimer(prefs,motionTimer,15,nullptr)!=0;
}
void stopClock(){
    if(frames.timer&&!frames.pin)frames.stop();
    else if(prefs&&ticking)KillTimer(prefs,motionTimer);
    ticking=false;
}
void endMotion(){
    stopClock();
    paintedShift=0;
    arrival={};ticking=partial=false;gesture={};slide={};arriving.clear();pressed=-1;
}
void tick(ULONGLONG now){
    if(slide.active&&slide.phase(now)>=1){slide.active=false;arriving.clear();}
    bool moving=slide.active;
    if(gesture.id>=0){
        bool segment=segStart(gesture.id)>=0;
        bool alive=gesture.age(now)<(gesture.down?155:segment?265:220)||
                   (segment&&gesture.travel.moving(now));
        if(!gesture.down&&!alive)gesture={};
        moving|=alive;
    }
    if(!moving&&ticking)stopClock();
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
    float velocity=resume?gesture.travel.sample(now,true):0;
    float pressure=resume?gesture.force(now):0.f;
    if(resume)start=gesture.value(now);
    gesture={};gesture.id=id;gesture.start=now;gesture.down=true;
    gesture.priorForce=pressure;
    gesture.contact=p.x*96.f/dpi;
    gesture.anchor=(tabId(id)?p.y:p.x)*96.f/dpi;
    gesture.initial=gesture.at=start;
    if(segStart(id)>=0){
        gesture.at=id-segStart(id);gesture.lastMove=now;
        gesture.travel.aim(start,velocity,gesture.at,now);
        if(!animated())gesture.travel.duration=0;
    }
    if(brushTrack(id))gesture.at=Liquid::unit((gesture.contact-408)/143);
    schedule();
}
void track(POINT p){
    auto& g=gesture;int id=g.id;
    if(id<0||!g.down)return;
    float x=p.x*96.f/dpi,y=p.y*96.f/dpi;
    float delta=(tabId(id)?y:x)-g.anchor;
    bool wasDragging=g.dragged;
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
    if(segStart(id)>=0&&g.dragged&&fabsf(g.at-old)>.0001f){
        auto now=clockMs();
        float dt=float(now-g.lastMove);
        if(wasDragging&&dt>0&&dt<65)
            g.dragVelocity=.45f*g.dragVelocity+.55f*(g.at-old)/dt;
        else if(dt>=65)g.dragVelocity=0;
        g.lastMove=now;
    }
    g.contact=x;
    if(fabsf(g.at-old)>.0001f||!g.dragged)
        g.lean=.32f*g.lean+.68f*tanhf((g.at-old)*5+delta*.008f);
}
void releaseGesture(){
    ULONGLONG now=clockMs();
    auto& g=gesture;
    g.at=g.value(now);g.press=g.force(now);g.start=now;g.down=false;
    g.to=current(g.id);
    if(segStart(g.id)>=0&&(g.dragged||g.travel.target!=g.to)){
        float speed=g.dragged?(now-g.lastMove<65?g.dragVelocity:0):g.travel.sample(now,true);
        g.travel.aim(g.at,Liquid::greater(-.006f,Liquid::lesser(.006f,speed)),g.to,now);
    }
    if(!animated())g={};else schedule();
}
void changePage(int next){
    partial=false;
    if(!slide.active||page==next)arriving.clear();
    auto now=clockMs();float position=navPosition(now);
    if(animated()&&(next!=page||fabsf(position-next)>.01f)){
        slide={position,page,true,now};schedule();
    }else slide={};
    page=next;focus=page;over=-1;
}
// Translate a single, fully typeset page on integer pixels. Never fade text
// through white or mix two pages. Title and window buttons stay stationary.
// Include room for the full travel above the shortcut tabs and below the last row.
RECT pageBody(){return {px(205),px(63),px(782),px(504)};}
int bodyShift(ULONGLONG now){
    if(!slide.active||page==slide.previous)return 0;
    float left=1-Liquid::unit(slide.phase(now)/.78f);
    return (page>slide.previous?1:-1)*int(roundf(px(8)*left*left*(.5f+.5f*left)));
}
void transition(HDC dc,ULONGLONG now,bool railOnly=false){
    if(dc!=canvas.dc)return;
    // Slide the existing pixels in place. The only source rows that can
    // disappear beyond the clip are the first or last eight DIPs. Preserve
    // those rows until the animation settles, including interrupted slides.
    int old=railOnly?paintedShift:0;
    int dy=bodyShift(now);
    if(railOnly&&old==dy)return;
    paintedShift=0;
    if(!slide.active||page==slide.previous)return;
    RECT a=pageBody();
    int n=wid(a),h=hgt(a),pad=px(8);
    if(a.right>canvas.w||a.bottom>canvas.h||pad>=h)return;
    if(!railOnly){
        if((!arriving.dc||arriving.w!=n||arriving.h!=pad)&&!arriving.create(n,pad))return;
        int y=page>slide.previous?a.bottom-pad:a.top;
        if(!BitBlt(arriving.dc,0,0,n,pad,dc,a.left,y,SRCCOPY)){arriving.clear();return;}
    }
    if(!arriving.dc||old==dy)return;
    int first=hi(0,-lo(old,dy)),last=h-hi(0,hi(old,dy));
    bool ok=BitBlt(dc,a.left,a.top+first+dy,n,last-first,dc,a.left,a.top+first+old,SRCCOPY)!=FALSE;
    if(ok&&old>0&&dy<old)
        ok=BitBlt(dc,a.left,a.bottom-old+dy,n,old-dy,arriving.dc,0,pad-old,SRCCOPY)!=FALSE;
    if(ok&&old<0&&dy>old)
        ok=BitBlt(dc,a.left,a.top,n,dy-old,arriving.dc,0,-dy,SRCCOPY)!=FALSE;
    if(!ok){arriving.clear();return;}
    paintedShift=dy;
    if(dy>0)fillSolid(dc,{a.left,a.top,a.right,a.top+dy},paperColor);
    if(dy<0)fillSolid(dc,{a.left,a.bottom+dy,a.right,a.bottom},paperColor);
}
