// Build separately. No fake clock, hotkeys, startup, or desktop capture.
// Use the native timer and window procedure, painting into an offscreen DIB.
#define wWinMain unusedFdSnapEntry
#include "../native/fdSnap.cpp"
#undef wWinMain
#include <stdio.h>

bool zoomTimer(bool enabled){
    Surface image,display;
    if(!image.create(640,360)||!display.create(960,540))return false;
    for(int i=0;i<image.w*image.h;i++)image.pixels[i]=U(i*2654435761u);
    testing=true; // Create without showing the window or starting recognition.
    bool created=Pins::create(image,{160,160});
    testing=false;
    if(!created)return false;
    HWND w=Pins::windows[0];
    auto pin=(Pins::Pin*)GetWindowLongPtrW(w,GWLP_USERDATA);
    RECT start{},end{};GetWindowRect(w,&start);
    POINT anchor{start.left+160,start.top+100};
    double initial=pin->zoom;
    auto before=GetTickCount64();int frames=0,intermediate=0;
    MSG msg{};
    pin->nudge(anchor,1.25);
    bool reversed=false;
    while(pin->zooming&&GetTickCount64()-before<1000){
        MsgWaitForMultipleObjects(0,nullptr,FALSE,30,QS_TIMER);
        if(PeekMessageW(&msg,w,WM_TIMER,WM_TIMER,PM_REMOVE)){
            DispatchMessageW(&msg);pin->paint(display.dc);GdiFlush();frames++;
            if(pin->zoom>initial&&pin->zoom<initial*1.25)intermediate++;
            if(!reversed&&frames==3){pin->nudge(anchor,.8);reversed=true;}
        }
    }
    if(!enabled)pin->nudge(anchor,.8);
    auto elapsed=GetTickCount64()-before;
    GetWindowRect(w,&end);
    Sleep(55);
    bool idle=!pin->zooming&&!pin->stripe.dc&&!PeekMessageW(&msg,w,WM_TIMER,WM_TIMER,PM_REMOVE);
    bool matched=EqualRect(&start,&end)&&fabs(initial-pin->zoom)<.00001;
    printf("zoom enabled=%d frames=%d intermediate=%d elapsed=%llu ms anchor=%d idle=%d\n",
        enabled,frames,intermediate,elapsed,matched,idle);
    Pins::clear();display.clear();
    return matched&&idle&&(enabled?(intermediate>=2&&reversed):!frames);
}

int main(){
    using namespace Pref;
    instance=GetModuleHandleW(nullptr);
    GdiplusStartupInput in;ULONG_PTR token;
    if(GdiplusStartup(&token,&in,nullptr)!=Ok)return 1;
    WNDCLASSW c{};c.lpfnWndProc=prefProc;c.hInstance=instance;c.lpszClassName=L"fdSnapNativeTimerTest";
    if(!RegisterClassW(&c))return 2;
    prefs=createPreferences(c.lpszClassName);
    if(!prefs||!canvas.create(px(W),px(H)))return 3;
    if(!GetCurrentDirectoryW(kMax,root)||FAILED(StringCchCatW(root,kMax,L"\\")))return 4;
    glass=hot=true;resources(true);
    drawPrefs(canvas.dc);partial=true;
    bool enabled=motion();
    for(int mode=0;mode<=1;mode++){
        endMotion();glass=mode!=0;
        auto render=clockMs();
        drawPrefs(canvas.dc);GdiFlush();partial=true;
        auto before=clockMs();beginArrival();GdiFlush();
        auto ready=clockMs();
        int frames=0;
        MSG incoming{};
        while(ticking&&clockMs()-before<1200){
            MsgWaitForMultipleObjects(0,nullptr,FALSE,50,QS_TIMER);
            while(PeekMessageW(&incoming,prefs,WM_TIMER,WM_TIMER,PM_REMOVE)){
                DispatchMessageW(&incoming);GdiFlush();frames++;
            }
        }
        auto elapsed=clockMs()-before;
        MsgWaitForMultipleObjects(0,nullptr,FALSE,80,QS_TIMER);
        bool stopped=!ticking&&!arrival.active&&!arriving.dc&&!paintedShift&&
            !PeekMessageW(&incoming,prefs,WM_TIMER,WM_TIMER,PM_REMOVE);
        printf("entry glass=%d draw_ms=%llu first_step_ms=%llu duration_ms=%llu ticks=%d idle=%d\n",
            mode,before-render,ready-before,elapsed,frames,stopped);
        if(!stopped||(enabled?frames<3:frames!=0))return 7;
    }
    auto begin=clockMs();useSetting(11);
    int events=0,between=0;bool redirected=false;
    ULONGLONG last=0;
    if(enabled&&!ticking)return 5;
    while(ticking&&clockMs()-begin<1500){
        MsgWaitForMultipleObjects(0,nullptr,FALSE,50,QS_TIMER);
        MSG msg{};
        while(PeekMessageW(&msg,prefs,WM_TIMER,WM_TIMER,PM_REMOVE)){
            DispatchMessageW(&msg);
            drawPrefs(canvas.dc);GdiFlush();partial=true;
            auto now=clockMs();float value=navPosition(now);
            if(value>0&&value<page)between++;
            events++;last=now-begin;
            if(!redirected&&last>=75){
                useSetting(13);redirected=true;
            }
        }
    }
    MsgWaitForMultipleObjects(0,nullptr,FALSE,100,QS_TIMER);
    MSG msg{};
    bool idle=!ticking&&!slide.active&&!PeekMessageW(&msg,prefs,WM_TIMER,WM_TIMER,PM_REMOVE);
    bool passed=idle&&(enabled?(events>2&&between>0&&redirected&&page==3):(!events&&page==1));
    printf("enabled=%d glass=%d ticks=%d intermediate=%d redirected=%d elapsed=%llu ms page=%d idle=%d\n",
           enabled,frosted,events,between,redirected,last,page,idle);
    if(enabled&&passed){
        rate=0;begin=clockMs();int samples=0,inside=0;
        // A hidden HWND cannot keep foreground mouse capture. Exercise the
        // same animation entry points without changing focus or saving prefs.
        POINT point{px(708),px(153)};
        if(hit(point)!=43)return 7;
        startGesture(43,point);rate=3;partial=false;releaseGesture();
        while(ticking&&clockMs()-begin<1500){
            MsgWaitForMultipleObjects(0,nullptr,FALSE,45,QS_TIMER);
            while(PeekMessageW(&msg,prefs,WM_TIMER,WM_TIMER,PM_REMOVE)){
                DispatchMessageW(&msg);drawPrefs(canvas.dc);GdiFlush();partial=true;
                float v=gesture.id<0?float(rate):gesture.value(clockMs());
                if(v>.1f&&v<2.97f)inside++;
                samples++;
            }
        }
        printf("segment ticks=%d intermediate=%d elapsed=%llu ms rate=%d idle=%d\n",
               samples,inside,clockMs()-begin,rate,!ticking);
        passed=rate==3&&inside>=2&&!ticking&&gesture.id==-1;
    }
    if(passed)passed=zoomTimer(enabled);
    resources(false);DestroyWindow(prefs);UnregisterClassW(c.lpszClassName,instance);
    typeLayer.release();GdiplusShutdown(token);return passed?0:6;
}
