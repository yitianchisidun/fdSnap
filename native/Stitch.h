#pragma once
// A common row matcher is used on vertical images and transposed horizontal images.
namespace Stitch {
struct Join {int distance=0,cut=0;};
struct Buffer {
    U* data=nullptr;
    int w=0,h=0,allocated=0,lastHeight=0;
    int n=0,lastDistance=0,lastCut=0;
    void clear(){if(data)VirtualFree(data,0,MEM_RELEASE);*this={};}
    bool reserve(int rows){
        if(rows<=allocated)return true;
        int maximum=lo(60000,48000000/w);
        if(rows>maximum)return false;
        // Reserve address space once. Commit only the rows actually used,
        // avoiding full copies and transient peaks when the strip grows.
        if(!data)data=(U*)VirtualAlloc(nullptr,size_t(w)*maximum*4,MEM_RESERVE,PAGE_READWRITE);
        if(!data||!VirtualAlloc(data+size_t(allocated)*w,size_t(rows-allocated)*w*4,MEM_COMMIT,PAGE_READWRITE))return false;
        allocated=rows;return true;
    }
    bool begin(Surface& src,bool horizontal){
        clear();w=horizontal?src.h:src.w;h=lastHeight=horizontal?src.w:src.h;
        if(!src.dc||w<48||h<80||h>16384||!reserve(h)){clear();return false;}
        GdiFlush();
        if(!horizontal)CopyMemory(data,src.pixels,size_t(w)*h*4);
        else for(int y=0;y<h;y++)for(int x=0;x<w;x++)data[y*w+x]=src.pixels[x*h+y];
        return true;
    }
    static int difference(U a,U b){
        return abs(int(a&255)-int(b&255))+abs(int((a>>8)&255)-int((b>>8)&255))+abs(int((a>>16)&255)-int((b>>16)&255));
    }
    int mismatch(const U* a,const U* b,int stop=32)const{
        int bad=0;
        for(int k=0;k<32&&bad<stop;k++){
            int x=((k*2+1)*w)/64;
            bad+=difference(a[x],b[x])>28;
        }
        return bad;
    }
    Join locate(const U* old,const U* cur)const{
        const int rows=lastHeight;
        // Reject static chrome and blank rows before comparing candidate shifts.
        int probes[48],used=0;
        for(int i=0;i<48;i++){
            int best=1,at=-1;
            for(int y=i*rows/48;y<(i+1)*rows/48;y+=hi(1,rows/900)){
                auto b=cur+w*y;
                if(mismatch(old+w*y,b,2)<2)continue;
                int contrast=0;
                for(int k=1;k<32;k++)contrast+=difference(b[(k*2+1)*w/64],b[(k*2-1)*w/64])>45;
                if(contrast>best){at=y;best=contrast;}
            }
            if(at>=0)probes[used++]=at;
        }
        if(used<3)return {};
        int best=0,alt=0,delta=0,cut=0;
        int exactSupport=0;
        for(int d=2;d<=rows*4/5;d++){
            int hit=0,valid=0,score=0,first=rows,last=0;
            for(int k=0;k<used&&probes[k]+d<rows;k++){
                int y=probes[k];valid++;
                int bad=mismatch(old+(y+d)*w,cur+y*w,5);
                if(bad<=3){hit++;score+=8-2*bad;first=lo(y,first);last=y;}
            }
            if(hit<3||hit*5<valid*3||last-first<rows/10)continue;
            // Reject a second equally plausible displacement rather than inventing rows.
            if(score==8*valid&&valid>used/2)exactSupport++;
            if(score>best){alt=best;best=score;delta=d;cut=(first+last)/2;}
            else alt=hi(alt,score);
        }
        if(exactSupport>=2||!delta||best-alt<hi(2,best/24))return {};
        // Similar cards can align even though only a hover effect changed.
        // Require content to have left its old row AND arrived at the new
        // one. Test only the winning offset, never the whole desktop.
        int supported=0;
        for(int y=0;y+delta<rows;y+=hi(1,(rows-delta)/128)){
            int votes=0;
            for(int k=0;k<64;k++){
                int dst=y*w+(2*k+1)*w/128,src=dst+delta*w;
                if(difference(old[src],cur[dst])<=28&&difference(old[dst],cur[dst])>28&&
                   difference(old[src],cur[src])>28&&++votes>=2)break;
            }
            if(votes>=2&&++supported==3)return {delta,cut};
        }
        return {};
    }
    bool append(const U* src,Join j){
        if(j.distance<1||j.cut<0||j.cut+j.distance>=lastHeight||n>=512||!reserve(h+j.distance))return false;
        int begin=h-lastHeight+j.distance+j.cut;
        CopyMemory(data+begin*w,src+j.cut*w,size_t(lastHeight-j.cut)*w*4);
        h+=j.distance;n++;lastDistance=j.distance;lastCut=j.cut+j.distance;return true;
    }
    bool rollback(const U* previous){
        if(!previous||!n||!lastDistance)return false;
        h-=lastDistance;lastDistance=0;n--;
        // Only the tail after the last seam has been replaced.
        CopyMemory(data+(h-lastHeight+lastCut)*w,previous+lastCut*w,size_t(lastHeight-lastCut)*w*4);
        return true;
    }
    bool flatten(Surface& image,bool horizontal,bool reverse=false)const{
        if(!data||!image.create(horizontal?h:w,horizontal?w:h))return false;
        if(horizontal){
            for(int y=0;y<h;y++)for(int x=0;x<w;x++)image.pixels[x*h+(reverse?h-1-y:y)]=data[y*w+x]|0xff000000u;
        }else for(int y=0;y<h;y++){
            auto dest=image.pixels+(reverse?h-1-y:y)*w;
            for(int x=0;x<w;x++)dest[x]=data[y*w+x]|0xff000000u;
        }
        return true;
    }
} buffer;
Surface before,after,turned,backup;
RECT source{},targetBounds{};
HWND control=nullptr,targetWindow=nullptr,receiver=nullptr;
CaptureEdge::Outline edge;
bool horizontal=false,reverse=false,automatic=false,paused=false,blocked=false,dialog=false;
bool floating=false,parkControls=false;
int still=0,bad=0,hoverIndex=-1,pressedIndex=-1;
float contact=-1;
int indexAt(POINT p){
    return p.y>=5&&p.y<53&&p.x>=146&&p.x<602?(p.x-146)/57:-1;
}
bool disabled(int i){
    return (!i&&(buffer.n||blocked||(paused&&!parkControls)))||((i==1||i==2)&&blocked)||(i==3&&!backup.dc)||(i>=4&&i<=6&&!buffer.n);
}
constexpr int panelWidth=606,panelHeight=58;
int panelDpi=96;
int px(int n){return MulDiv(n,panelDpi,96);}
POINT localPoint(POINT p){return {MulDiv(p.x,96,panelDpi),MulDiv(p.y,96,panelDpi)};}
// Prefer an outside strip. On a full display preserve the original pixels
// and float the strip over them only when the compositor excludes it.
RECT floatingPanel(RECT work,int dpi){
    panelDpi=lo(limit(dpi,96,384),lo(wid(work)*96/panelWidth,hgt(work)*96/(panelHeight+20)));
    if(panelDpi<48){panelDpi=96;return {};}
    int w=px(panelWidth),h=px(panelHeight);
    int x=work.left+(wid(work)-w)/2,y=work.bottom-h-px(10);
    return {x,y,x+w,y+h};
}
bool placePanel(RECT area,RECT selection,int dpi,RECT& bounds){
    for(int scale=limit(dpi,96,384);;scale=hi(96,scale-12)){
        int w=MulDiv(panelWidth,scale,96),h=MulDiv(panelHeight,scale,96),gap=MulDiv(6,scale,96);
        if(w<=wid(area)&&h<=hgt(area)){
            int x=limit((selection.left+selection.right-w)/2,area.left,area.right-w);
            int y=selection.bottom+gap;
            if(y+h>area.bottom)y=selection.top-h-gap;
            if(y<area.top){
                y=limit(selection.top,area.top,area.bottom-h);
                if(selection.left>=area.left+w+gap)x=selection.left-w-gap;
                else if(selection.right+w+gap<=area.right)x=selection.right+gap;
                else x=area.left-1;
            }
            if(x>=area.left){bounds={x,y,x+w,y+h};panelDpi=scale;return true;}
        }
        if(scale==96)break;
    }
    bounds=floatingPanel(area,dpi);
    return !IsRectEmpty(&bounds);
}
#include "StitchPreview.h"
void stop(){
    if(writing)return;
    edge.close();closeOverview();
    panelDpi=96;floating=parkControls=false;stripBox=monitor=source={};
    if(control){auto w=control;control=nullptr;KillTimer(w,1);DestroyWindow(w);}
    before.clear();after.clear();turned.clear();backup.clear();buffer.clear();
    targetWindow=receiver=nullptr;paused=automatic=horizontal=reverse=blocked=dialog=false;still=bad=0;pressedIndex=hoverIndex=-1;contact=-1;
}
const U* rowsOf(const Surface& s){
    if(!horizontal&&!reverse)return s.pixels;
    for(int y=0;y<s.h;y++){
        auto row=s.pixels+y*s.w;
        if(!horizontal)CopyMemory(turned.pixels+(s.h-1-y)*s.w,row,s.w*4);
        else for(int x=0;x<s.w;x++)turned.pixels[(reverse?s.w-1-x:x)*s.h+y]=row[x];
    }
    return turned.pixels;
}
// A monitor-sized selection can include the taskbar or desktop. Remember
// the actual owners at the nine probes. Never accept a replacement window.
HWND ownersAtStart[9]{};
POINT probes[9]{};
void rememberProbes(){
    for(int i=0;i<9;i++){
        POINT p{source.left+wid(source)*(1+i%3*4)/10,source.top+hgt(source)*(1+i/3*4)/10};
        if(PtInRect(&stripBox,p)){
            p.y=stripBox.top-source.top>source.bottom-stripBox.bottom?
                hi(source.top,stripBox.top-2):lo(source.bottom-1,stripBox.bottom+2);
        }
        probes[i]=p;
        ownersAtStart[i]=GetAncestor(WindowFromPoint(p),GA_ROOT);
    }
}
bool sameScene(){
    RECT bounds{};
    if(!targetWindow||!GetWindowRect(targetWindow,&bounds)||!EqualRect(&bounds,&targetBounds)||
       IsIconic(targetWindow)||!IsWindow(receiver)||GetAncestor(receiver,GA_ROOT)!=targetWindow)return false;
    // Refuse to append if another top-level window covers a sampled part of the viewport.
    for(int i=0;i<9;i++){
        HWND owner=GetAncestor(WindowFromPoint(probes[i]),GA_ROOT);
        if(!owner||owner!=ownersAtStart[i])return false;
        if(owner!=targetWindow&&(!floating||PtInRect(&targetBounds,probes[i])))return false;
    }
    return true;
}
bool sampleFrame(Surface& dst){
    if(expanded||writing||!sameScene())return false;
    if(control&&IsWindowVisible(control)){
        RECT box{},hit{};
        if(!GetWindowRect(control,&box))return false;
        if(IntersectRect(&hit,&source,&box)&&!CaptureEdge::excluded(control)){
            if(!parkControls){
                parkControls=true;
                ShowWindow(control,SW_HIDE);DwmFlush();
            }else return false;
        }
    }
    if(overview&&IsWindowVisible(overview)){
        RECT box{},hit{};if(!GetWindowRect(overview,&box)||IntersectRect(&hit,&source,&box))return false;
    }
    HDC dc=GetDC(nullptr);
    bool ok=dc&&BitBlt(dst.dc,0,0,dst.w,dst.h,dc,source.left,source.top,SRCCOPY|CAPTUREBLT);
    if(dc)ReleaseDC(nullptr,dc);
    GdiFlush();return ok&&sameScene();
}
void pause(bool value){
    paused=value;automatic=false;
    edge.tint(paused?RGB(217,145,42):Theme::brush(Theme::primary(0x4778b7)));
    if(!control)return;
    if(value)KillTimer(control,1);
    else if(!SetTimer(control,1,235,nullptr))paused=blocked=true;
    // Older compositors would record a black rectangle. Only display the
    // overlapping controls when paused; flush on transitions, not every frame.
    if(parkControls){
        if(paused)ShowWindow(control,SW_SHOWNOACTIVATE);
        else{ShowWindow(control,SW_HIDE);DwmFlush();}
    }
}
void activate(){
    if(!control||writing||dialog)return;
    if(parkControls&&!paused)pause(true);
    SetForegroundWindow(control);InvalidateRect(control,nullptr,FALSE);
}
void toggleOverview(){
    if(!control||dialog||writing)return;
    if(!expanded){
        resumeAfter=!paused;pause(true);expanded=true;updateOverview();
        if(!overview||!IsWindowVisible(overview)){
            expanded=false;if(resumeAfter&&!blocked)pause(false);
        }
    }else{
        expanded=false;updateOverview();DwmFlush();
        if(resumeAfter&&!blocked)pause(false);
    }
    InvalidateRect(control,nullptr,FALSE);
}
// Freeze the stitched buffer while the encoder borrows its pixels. Down and
// up use direct strides. Horizontal views are transposed by the worker.
void borrowScroll(SaveTask& task){
    task.pixels.w=buffer.w;task.pixels.h=buffer.h;task.pixels.pixels=buffer.data;
    task.stride=buffer.w*4;task.scroll=true;task.progress=&ExportStatus::percent;
    if(horizontal){task.options.turns=1;task.options.mirrorX=!reverse;}
    else if(reverse){task.pixels.pixels+=(buffer.h-1)*buffer.w;task.stride=-task.stride;}
}
bool saveScroll(){
    if(pendingExports||saving||!buffer.data)return false;
    auto task=chooseFile(control);
    if(!task)return false;
    borrowScroll(*task);
    auto thread=CreateThread(nullptr,0,exportStill,task,0,nullptr);
    if(!thread){delete task;say(control,L"无法启动保存任务。");return false;}
    writing=true;pendingExports++;CloseHandle(thread);
    if(overview)ShowWindow(overview,SW_HIDE);
    edge.close();ShowWindow(control,SW_HIDE);ExportStatus::begin(L"正在保存长截图");return true;
}
void finishSave(bool ok){
    writing=dialog=false;
    if(ok){stop();return;}
    edge.show(source,monitor,panelDpi,RGB(217,145,42));
    ShowWindow(control,SW_SHOW);updateOverview();InvalidateRect(control,nullptr,FALSE);
}
void poll(){
    if(dialog||paused||writing||expanded)return;
    if(!sampleFrame(after)){blocked=true;pause(true);InvalidateRect(control,nullptr,FALSE);return;}
    auto fresh=rowsOf(after);
    int width=buffer.w,height=buffer.lastHeight;
    bool moved=false;
    for(int y=0;y<height;y+=hi(1,height/94)){
        if(buffer.mismatch(before.pixels+y*width,fresh+y*width,2)>=2){moved=true;break;}
    }
    if(moved){
        auto j=buffer.locate(before.pixels,fresh);
        if(j.distance>0){
            if(!buffer.append(fresh,j)){blocked=true;pause(true);}
            else{
                // Rotate ownership. Undo keeps the last untouched scene,
                // and the next grab reuses the oldest DIB.
                Surface& current=horizontal||reverse?turned:after;
                if(backup.dc||backup.create(after.w,after.h)){
                    Surface spare=backup;backup=before;before=current;current=spare;
                }else{
                    Surface spare=before;before=current;current=spare;
                }
                bad=0;still=0;updateOverview();
            }
        }else if(++bad>=3){automatic=false;}
    }else{bad=0;still++;}
    if(automatic&&still>=5)automatic=false;
    if(automatic&&!bad&&!paused&&sameScene()){
        int amount=horizontal!=reverse?120:-120;
        if(!PostMessageW(receiver,horizontal?WM_MOUSEHWHEEL:WM_MOUSEWHEEL,MAKEWPARAM(0,amount),
                MAKELPARAM((source.left+source.right)/2,(source.top+source.bottom)/2)))automatic=false;
    }
    if(still<7||moved)InvalidateRect(control,nullptr,FALSE);
}
void act(int id){
    if(dialog||writing)return;
    if(expanded){
        toggleOverview();
        if(id==5||id==6)return;
    }
    if(id==5){stop();return;}
    if(id==0){
        if(disabled(0))return;
        automatic=false;bad=still=0;
        bool restore=parkControls&&IsWindowVisible(control);
        if(restore){ShowWindow(control,SW_HIDE);DwmFlush();}
        bool ok=sampleFrame(after);
        if(restore)ShowWindow(control,SW_SHOW);
        if(!ok){blocked=true;pause(true);}
        else{
            if(horizontal)reverse=!reverse;
            horizontal=!horizontal;
            if((horizontal||reverse)&&!turned.dc&&!turned.create(after.h,after.w)){
                stop();say(host,L"无法分配长截图转向缓冲区。");return;
            }
            if(!horizontal&&!reverse)turned.clear();
            if(!buffer.begin(after,horizontal)){stop();return;}
            if(reverse)CopyMemory(buffer.data,rowsOf(after),size_t(buffer.w)*buffer.h*4);
            CopyMemory(before.pixels,buffer.data,size_t(buffer.w)*buffer.h*4);updateOverview();
        }
    }
    if(id==1&&!blocked){if(paused)pause(false);automatic=!automatic&&!paused;still=0;}
    if(id==6&&!blocked)pause(!paused);
    if(id==7&&backup.dc&&buffer.rollback(backup.pixels)){
        pause(true);
        before.clear();before=backup;backup={};
        bad=still=0;updateOverview();
    }
    if(id>=2&&id<=4){
        automatic=false;
        if(!paused)poll();
        pause(true);
        if(!buffer.n){if(!blocked)pause(false);InvalidateRect(control,nullptr,FALSE);return;}
        if(id==3){
            dialog=true;
            if(!saveScroll()){dialog=false;InvalidateRect(control,nullptr,FALSE);}
            return;
        }
        Surface out;
        if(!buffer.flatten(out,horizontal,reverse)){say(control,L"内存不足，无法导出。");return;}
        dialog=true;
        bool ok=id==2?copySurface(control,out):
              Pins::create(out,{source.left,source.top});
        dialog=false;out.clear();
        if(ok){stop();return;}
    }
    if(control)InvalidateRect(control,nullptr,FALSE);
}
void paint(HDC out){
    Surface body;
    if(!body.create(px(panelWidth),px(panelHeight)))return;
    HDC dc=body.dc;bool clear=glass&&Popup::allowed();
    Popup::background(body,0,body.h,clear);
    if(clear)Popup::rim(body,0,panelDpi);
    float scale=panelDpi/96.f;
    auto label=[&](RECT r,LPCWSTR text,int size,U color,bool bold=false,UINT align=DT_LEFT){
        typeLayer.add({px(r.left),px(r.top),px(r.right),px(r.bottom)},text,px(size),color,bold,align);
    };
    insetTrack(dc,146,8,224,42,false,26,panelDpi);
    insetTrack(dc,376,8,166,42,false,29,panelDpi);
    bool pressed=pressedIndex>=0;
    if(pressed||hoverIndex>=0){
        float x=pressed?contact:173.f+57*hoverIndex;
        MenuStyle::highlight(dc,x*scale,29*scale,(pressed?64:54)*scale,(pressed?46:36)*scale,18*scale,scale,clear,false,pressed?1:0);
    }
    WCHAR size[56];StringCchPrintfW(size,56,L"%d × %d",horizontal?buffer.h:buffer.w,horizontal?buffer.w:buffer.h);
    RECT top{12,5,146,30},bottom{12,29,146,52};
    bool compact=buffer.data&&(!overview||!IsWindowVisible(overview));
    if(compact){
        framedPreview(body,{px(9),px(9),px(45),px(49)},9);top.left=bottom.left=51;
    }
    label(top,size,compact?(lstrlenW(size)>10?11:12):14,MenuStyle::ink,true);
    LPCWSTR hint=blocked?L"已停止采集":bad>=3?L"请回滚至重叠区":paused?L"已暂停":automatic?L"自动滚动中":buffer.n?L"已拼接，继续滚动":horizontal?(reverse?L"请向左滚动":L"请向右滚动"):(reverse?L"请向上滚动":L"请向下滚动");
    if(parkControls&&paused&&!blocked&&!expanded)hint=L"托盘调回工具条";
    label(bottom,expanded?L"已暂停 · 收起":compact&&buffer.n&&!paused&&!blocked&&!automatic&&bad<3?L"已拼接":hint,compact?12:MenuStyle::font,MenuStyle::secondary);
    const WCHAR* items[]={horizontal?(reverse?L"向左":L"向右"):(reverse?L"向上":L"向下"),
        automatic?L"停止":L"自动",paused?L"继续":L"暂停",L"撤回",L"复制",L"保存",L"贴图",L"取消"};
    for(int i=0;i<8;i++){
        RECT r{146+57*i,8,200+57*i,50};
        bool off=disabled(i);
        label(r,items[i],MenuStyle::font,off?0x818189:i==hoverIndex?Theme::ink(MenuStyle::ink):MenuStyle::ink,i==hoverIndex&&!off,DT_CENTER);
    }
    typeLayer.flush(dc,body.bounds());
    BitBlt(out,0,0,body.w,body.h,dc,0,0,SRCCOPY);body.clear();
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM k,LPARAM l){
    if(m==WM_CREATE)Keys::commandWindow(w);
    if(m==WM_PAINT){PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);paint(dc);EndPaint(w,&ps);return 0;}
    if(m==WM_TIMER&&control==w){poll();return 0;}
    if(m==WM_DISPLAYCHANGE||m==WM_DWMCOMPOSITIONCHANGED){
        blocked=true;pause(true);InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(m==WM_CLOSE){act(5);return 0;}
    if(dialog||writing)return DefWindowProcW(w,m,k,l);
    if(m==WM_CAPTURECHANGED||m==WM_MOUSELEAVE){
        if(m==WM_CAPTURECHANGED)pressedIndex=-1;
        hoverIndex=-1;InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP){
        POINT pt=localPoint({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
        if(m==WM_LBUTTONUP&&pt.x>=0&&pt.x<146&&pressedIndex<0){toggleOverview();return 0;}
        int i=indexAt(pt);if(i>=0&&disabled(i))i=-1;
        if(m==WM_LBUTTONDOWN&&i>=0){pressedIndex=i;SetCapture(w);}
        if(pressedIndex>=0)contact=float(limit(pt.x,173,572));
        if(m==WM_LBUTTONUP&&pressedIndex>=0){
            const int actions[]={0,1,6,7,2,3,4,5};
            bool accept=i==pressedIndex;pressedIndex=-1;ReleaseCapture();
            InvalidateRect(w,nullptr,FALSE);if(accept)act(actions[i]);return 0;
        }
        if(m==WM_MOUSEMOVE&&hoverIndex<0){TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,w,0};TrackMouseEvent(&e);}
        if(hoverIndex!=i||pressedIndex>=0){hoverIndex=i;InvalidateRect(w,nullptr,FALSE);}
        SetCursor(LoadCursorW(nullptr,i<0?IDC_ARROW:IDC_HAND));return 0;
    }
    if((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&!(l&(1LL<<30))){
        int id=Keys::event(Keys::Long,k),cmd=-1;
        switch(id){
        case Keys::Direction:cmd=0;break;
        case Keys::Auto:cmd=1;break;
        case Keys::LongCopy:case Keys::LongConfirm:case Keys::LongCopy2:cmd=2;break;
        case Keys::LongSave:case Keys::LongSave2:cmd=3;break;
        case Keys::LongPin:case Keys::LongPin2:cmd=4;break;
        case Keys::Quit:cmd=5;break;
        case Keys::Hold:cmd=6;break;
        case Keys::Back:cmd=7;break;
        }
        if(cmd>=0)act(cmd);
        return 0;
    }
    return DefWindowProcW(w,m,k,l);
}
void start(){
    if(control||saving||pendingExports||changed||imageEdit.any()){
        say(screen,L"请在标注或调整图片前开始长截图。");return;
    }
    auto display=displayFor(pointerPx,region);
    RECT area=display.area,bounds{};
    int width=wid(region),height=hgt(region);
    if(width>16384||height>16384||int64_t(width)*height>12000000){
        say(screen,L"长截图首屏最多 1200 万像素，请缩小选区。");return;
    }
    if(width<80||height<80||
       region.left<area.left||region.right>area.right||region.top<area.top||region.bottom>area.bottom){
        say(screen,L"请选择单个屏幕内至少 80 × 80 的内容区域。");return;
    }
    RECT desktop=area,overlap{};OffsetRect(&desktop,originX,originY);
    MONITORINFO mi{sizeof mi};
    if(GetMonitorInfoW(MonitorFromRect(&desktop,MONITOR_DEFAULTTONULL),&mi)&&EqualRect(&mi.rcMonitor,&desktop)){
        area=mi.rcWork;OffsetRect(&area,-originX,-originY);
    }
    if(!placePanel(area,region,display.dpi,bounds)){
        say(screen,L"当前显示器工作区过小，无法显示长截图工具条。");return;
    }
    if(!before.create(width,height)||!after.create(width,height)){
        stop();say(screen,L"长截图内存不足。");return;
    }
    WNDCLASSW cls{};cls.lpfnWndProc=proc;cls.hInstance=instance;cls.lpszClassName=L"fdSnap.Stitch";cls.hCursor=LoadCursorW(nullptr,IDC_HAND);
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){stop();return;}
    control=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,cls.lpszClassName,L"fdSnap 长截图",WS_POPUP,
        bounds.left+originX,bounds.top+originY,wid(bounds),hgt(bounds),nullptr,nullptr,instance,nullptr);
    if(!control){stop();return;}
    source=region;OffsetRect(&source,originX,originY);
    monitor=desktop;
    if(!GetWindowRect(control,&stripBox)){stop();return;}
    floating=IntersectRect(&overlap,&source,&stripBox)!=FALSE;
    if(floating&&!CaptureEdge::excludeWindow(control)){
        parkControls=true;
        // Prefer another visible display over hiding the controls.
        for(int i=0;i<displayCount;i++){
            RECT other=displays[i].area;OffsetRect(&other,originX,originY);
            if(IntersectRect(&overlap,&source,&other))continue;
            int prior=panelDpi;
            MONITORINFO alt{sizeof alt};
            if(GetMonitorInfoW(MonitorFromRect(&other,MONITOR_DEFAULTTONULL),&alt))other=alt.rcWork;
            RECT next=floatingPanel(other,displays[i].dpi);
            if(!IsRectEmpty(&next)&&SetWindowPos(control,nullptr,next.left,next.top,wid(next),hgt(next),
                    SWP_NOZORDER|SWP_NOACTIVATE)&&GetWindowRect(control,&stripBox)){
                parkControls=IntersectRect(&overlap,&source,&stripBox)!=FALSE;break;
            }
            panelDpi=prior;
        }
    }
    closeCapture();DwmFlush();
    receiver=WindowFromPoint({(source.left+source.right)/2,(source.top+source.bottom)/2});
    targetWindow=GetAncestor(receiver,GA_ROOT);rememberProbes();
    if(!GetWindowRect(targetWindow,&targetBounds)||!sampleFrame(before)||!buffer.begin(before,false)){
        stop();say(host,L"无法读取滚动区域，请重新选取。");return;
    }
    HRGN round=CreateRoundRectRgn(0,0,wid(stripBox)+1,hgt(stripBox)+1,px(2*MenuStyle::radius),px(2*MenuStyle::radius));
    if(round&&!SetWindowRgn(control,round,FALSE))DeleteObject(round);
    edge.show(source,monitor,panelDpi,Theme::brush(Theme::primary(0x4778b7)));
    ShowWindow(control,SW_SHOW);SetForegroundWindow(control);updateOverview();
    pause(parkControls);
}
}
