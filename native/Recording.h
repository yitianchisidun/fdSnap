#pragma once
constexpr UINT Finished=WM_APP+5;
constexpr int stopVideo=541,pauseVideo=542;
VideoJob movie{};
bool recording=false,quitting=false,stopKey=false,pauseKey=false;
HMODULE videoLib=nullptr;
RecordProc recordProc=nullptr;
HICON recIcon=nullptr,normalIcon=nullptr;
HANDLE encoder=nullptr;
#include "ExportStatus.h"
#include "MoviePreview.h"
#include "MovieExport.h"
bool loadVideo(){
    if(recordProc)return true;
    Bundle::File dll;
    if(!dll.open(Bundle::Video))return false;
    videoLib=LoadLibraryExW(dll.path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    if(videoLib)recordProc=(RecordProc)GetProcAddress(videoLib,"RecordVideo");
    if(!recordProc&&videoLib){FreeLibrary(videoLib);videoLib=nullptr;}
    return recordProc!=nullptr;
}
DWORD WINAPI encodeScreen(void*){
    HRESULT hr=recordProc(&movie);
    PostMessageW(host,Finished,(WPARAM)hr,0);return 0;
}
void updateTray();
void finishMovie(HRESULT hr){
    if(encoder){WaitForSingleObject(encoder,INFINITE);CloseHandle(encoder);encoder=nullptr;}
    MoviePreview::close();
    if(movie.stop){CloseHandle(movie.stop);movie.stop=nullptr;}
    if(stopKey)UnregisterHotKey(host,2);
    if(pauseKey)UnregisterHotKey(host,3);
    stopKey=pauseKey=recording=false;updateTray();
    if(videoLib){FreeLibrary(videoLib);videoLib=nullptr;recordProc=nullptr;}
    if(SUCCEEDED(hr)){MovieExport::complete(hr);return;}
    ExportStatus::close();
    if(hr!=E_ABORT){
        WCHAR msg[1400];StringCchPrintfW(msg,1400,L"视频导出失败（%08X）。请检查系统编码器、可用空间和写入权限。已写入的临时片段如可用会保留在目标目录。\n%s",(unsigned)hr,movie.path);
        say(host,msg);
    }
    if(quitting)PostMessageW(host,WM_CLOSE,0,0);
}
void pauseMovie(){
    if(!recording||WaitForSingleObject(movie.stop,0)!=WAIT_TIMEOUT)return;
    MoviePreview::toggle();updateTray();
}
void startMovie(){
    if(recording||changed||!selected||saving)return;
    if(pendingExports){say(screen,L"正在保存文件，请稍后重试。");return;}
    RECT area=region;OffsetRect(&area,originX,originY);
    HMONITOR monitor=MonitorFromRect(&area,MONITOR_DEFAULTTONULL);
    MONITORINFO mi{sizeof(mi)};RECT clipped{};
    int w,h;videoSize(area,quality,w,h,gifMode);
    if(!monitor||!GetMonitorInfoW(monitor,&mi)||!IntersectRect(&clipped,&area,&mi.rcMonitor)||!EqualRect(&clipped,&area)||w<32||h<32){
        say(screen,L"请在单个显示器内选取区域，输出宽高均须至少 32 像素。");return;
    }
    if(quality==2&&(wid(area)>w||hgt(area)>h)){
        WCHAR note[160];
        StringCchPrintfW(note,160,L"选区超过原尺寸录制上限。继续将缩小至 %d × %d，取消可重新框选。",w,h);
        if(Notice::show(screen,L"选区超过 4K",note,L"缩小录制")!=IDOK||!selected||changed||!frame.dc)return;
    }
    if(!loadVideo()){say(screen,L"无法加载录屏模块。请检查本地缓存目录权限和系统媒体组件。");return;}
    movie={};movie.area=area;movie.fps=fpsList[rate];movie.quality=quality;movie.finalizing=MovieExport::finalizing;movie.gif=gifMode;movie.lowMemory=lowMemoryVideo;
    if(movie.gif)movie.fps=lo(movie.fps,30);
    if(!MovieExport::prepare()){say(screen,L"录制目录不可用，请检查磁盘空间和写入权限。");return;}
    if(!selected||changed||!frame.dc)return;
    movie.stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!movie.stop){say(screen,L"无法启动录制。");return;}
    stopKey=Keys::bind(2,Keys::items[Keys::Stop].value);
    pauseKey=Keys::bind(3,Keys::items[Keys::Pause].value);
    if((!stopKey&&Keys::items[Keys::Stop].value)||(!pauseKey&&Keys::items[Keys::Pause].value)){
        int ok=Notice::show(screen,L"部分录制快捷键已被占用",L"仍可单击托盘图标停止录制，右键打开菜单暂停或继续。",L"继续录制");
        if(ok!=IDOK){finishMovie(E_ABORT);return;}
    }
    if(!stopKey&&!Shell_NotifyIconW(NIM_MODIFY,&tray)){finishMovie(E_ABORT);say(screen,L"没有可用的停止入口。");return;}
    if(!remember())say(screen,L"无法记住本次录制设置。");
    int previewDpi=displayFor(pointerPx,region).dpi;
    closeCapture();recording=true;updateTray();
    MoviePreview::open(mi,previewDpi);
    encoder=CreateThread(nullptr,0,encodeScreen,nullptr,0,nullptr);
    if(!encoder)finishMovie(E_FAIL);
}
int movieTest(int scenario){
    testing=true;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    if(!loadVideo())return 51;
    WCHAR dir[kMax];GetCurrentDirectoryW(kMax,dir);
    movie.gif=scenario==4||scenario==7;
    movie.lowMemory=scenario>=5&&scenario<=9;
    movie.cpuTest=scenario==10||scenario==11;
    StringCchPrintfW(movie.path,kMax,L"%s\\synthetic-%d.%s",dir,scenario,movie.gif?L"gif":L"mp4");
    if(exists(movie.path))return 52;
    movie.stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    movie.area={0,0,1920,1080};movie.fps=scenario==1?60:scenario==2?24:30;
    movie.quality=scenario==1?0:scenario==2?2:1;
    if(scenario==2||scenario==6)movie.area={0,0,955,661};
    if(movie.gif){movie.area={0,0,530,314};movie.fps=24;}
    if(scenario==6||scenario==8||scenario==9)movie.quality=2;
    if(scenario==8||scenario==9)movie.fps=60;
    if(scenario==9)movie.area={0,0,3840,2160};
    if(scenario==10)movie.area={0,0,640,360};
    if(scenario==11){movie.area={0,0,955,661};movie.fps=24;movie.quality=2;}
    movie.syntheticFrames=scenario==3||scenario==5?1800:movie.fps*2;
    if(scenario==9)movie.syntheticFrames=30;
    MONITORINFO mi{sizeof(mi)};mi.rcMonitor=mi.rcWork={0,0,5120,2880};
    MoviePreview::open(mi,96);
    if(!MoviePreview::view||MoviePreview::pauseOnly)return 54;
    HRESULT result=recordProc(&movie);
    MSG msg;
    while(PeekMessageW(&msg,MoviePreview::view,MoviePreview::ready,MoviePreview::ready,PM_REMOVE))DispatchMessageW(&msg);
    if(MoviePreview::lastSecond!=0||MoviePreview::thumb.busy||MoviePreview::thumb.w<1)return 55;
    SaveTask demo{};auto& panel=MoviePreview::face;
    borrowCrop(demo,panel,panel.bounds());
    StringCchPrintfW(demo.path,kMax,L"%s\\fdSnap-live-%d.png",dir,scenario);
    if(!writePng(&demo))return 56;
    MoviePreview::close();if(MoviePreview::view||MoviePreview::face.dc||movie.preview)return 57;
    CloseHandle(movie.stop);FreeLibrary(videoLib);return result==S_OK&&movie.written==movie.syntheticFrames?0:53;
}
