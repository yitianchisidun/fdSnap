// Build separately. No fake clock, hotkeys, startup, or desktop capture.
// Use the native timer and window procedure, painting into an offscreen DIB.
#define wWinMain unusedFdSnapEntry
#include "../native/fdSnap.cpp"
#undef wWinMain
#include <stdio.h>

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
    resources(false);DestroyWindow(prefs);UnregisterClassW(c.lpszClassName,instance);
    typeLayer.release();GdiplusShutdown(token);return passed?0:6;
}
