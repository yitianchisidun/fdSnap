#pragma once
#include <wtsapi32.h>
namespace Delay {
constexpr UINT_PTR timer=4200;
ULONGLONG deadline=0;
bool menuOpen=false;
void cancel(){
    if(!deadline)return;
    deadline=0;
    if(host)KillTimer(host,timer);
    if(tray.hWnd&&!testing)updateTray();
}
bool desktopReady(){
    HDESK d=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if(!d)return false;
    WCHAR name[128];DWORD n=0;
    bool ok=GetUserObjectInformationW(d,UOI_NAME,name,sizeof name,&n)&&!lstrcmpiW(name,L"Default");
    CloseDesktop(d);return ok;
}
bool busy(){return recording||saving||Stitch::control||IsWindowVisible(screen);}
enum Step {Stop,Wait,Take};
Step next(ULONGLONG now){
    if(!deadline||busy()||now>deadline+1500)return Stop;
    if(now<deadline)return Wait;
    return menuOpen?Stop:Take;
}
void tick(){
    auto now=GetTickCount64();
    Step step=next(now);
    if(step!=Wait){
        cancel();
        if(step==Take&&!testing&&desktopReady())capture();
        return;
    }
    DWORD left=DWORD(deadline-now);
    if(!SetTimer(host,timer,lo(1000,left),nullptr)){
        cancel();say(host,L"无法启动倒计时，请重试。");return;
    }
    if(testing)return;
    StringCchPrintfW(tray.szTip,128,L"fdSnap  %u 秒后截图 · 单击取消",(left+999)/1000);
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
void toggle(){
    if(deadline){cancel();return;}
    if(busy()||testing||!host||(prefs&&!IsWindowEnabled(prefs)))return;
    if(IsWindowVisible(prefs))ShowWindow(prefs,SW_HIDE);
    deadline=GetTickCount64()+delaySeconds*1000;
    tick();
}
}
