#pragma once
constexpr UINT Finished=WM_APP+5;
constexpr int stopVideo=541,pauseVideo=542;
VideoJob movie{};
bool recording=false,quitting=false,stopKey=false,pauseKey=false;
HMODULE videoLib=nullptr;
RecordProc recordProc=nullptr;
HICON recIcon=nullptr,normalIcon=nullptr;
HANDLE encoder=nullptr;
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
void updateTray(){
    tray.hIcon=recording&&recIcon?recIcon:normalIcon;
    StringCchCopyW(tray.szTip,128,recording?(movie.paused?L"fdSnap  已暂停 · 单击结束":L"fdSnap  录制中 · 单击结束"):L"fdSnap");
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
void finishMovie(HRESULT hr){
    if(encoder){WaitForSingleObject(encoder,INFINITE);CloseHandle(encoder);encoder=nullptr;}
    if(movie.stop){CloseHandle(movie.stop);movie.stop=nullptr;}
    if(stopKey)UnregisterHotKey(host,2);
    if(pauseKey)UnregisterHotKey(host,3);
    stopKey=pauseKey=recording=false;updateTray();
    if(videoLib){FreeLibrary(videoLib);videoLib=nullptr;recordProc=nullptr;}
    if(FAILED(hr)&&hr!=E_ABORT){
        WCHAR msg[1400];StringCchPrintfW(msg,1400,L"视频导出失败（%08X）。请检查系统编码器、可用空间和写入权限。已写入的临时片段如可用会保留在目标目录。\n%s",(unsigned)hr,movie.path);
        say(host,msg);
    }else if(hr==S_FALSE)say(host,L"采集中断，已保存可用片段。");
    else if(movie.missed&&hr==S_OK){
        WCHAR msg[200];StringCchPrintfW(msg,200,L"已保存。采集跳过了 %lu 帧，可降低清晰度或帧率。",movie.missed);say(host,msg);
    }
    if(quitting)PostMessageW(host,WM_CLOSE,0,0);
}
void pauseMovie(){
    if(!recording||WaitForSingleObject(movie.stop,0)!=WAIT_TIMEOUT)return;
    InterlockedExchange(&movie.paused,!movie.paused);updateTray();
}
void startMovie(){
    if(recording||changed||!selected||saving)return;
    RECT area=region;OffsetRect(&area,originX,originY);
    HMONITOR monitor=MonitorFromRect(&area,MONITOR_DEFAULTTONULL);
    MONITORINFO mi{sizeof(mi)};RECT clipped{};
    int w,h;videoSize(area,quality,w,h);
    if(!monitor||!GetMonitorInfoW(monitor,&mi)||!IntersectRect(&clipped,&area,&mi.rcMonitor)||!EqualRect(&clipped,&area)||w<32||h<32){
        say(screen,L"请在单个显示器内选取区域，输出宽高均须至少 32 像素。");return;
    }
    if(!loadVideo()){say(screen,L"无法加载录屏模块。请检查本地缓存目录权限和系统媒体组件。");return;}
    movie={};movie.area=area;movie.fps=fpsList[rate];movie.quality=quality;movie.replace=ask;movie.gif=gifMode;
    if(movie.gif)movie.fps=lo(movie.fps,30);
    SYSTEMTIME t;GetLocalTime(&t);WCHAR filename[90];
    StringCchPrintfW(filename,90,L"fdSnap-%04d%02d%02d-%02d%02d%02d-%03d.%s",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,movie.gif?L"gif":L"mp4");
    if(ask){
        StringCchCopyW(movie.path,kMax,filename);
        OPENFILENAMEW f{};f.lStructSize=sizeof f;f.hwndOwner=screen;f.lpstrFilter=movie.gif?L"GIF 动图\0*.gif\0":L"MP4 视频\0*.mp4\0";f.lpstrDefExt=movie.gif?L"gif":L"mp4";
        f.lpstrInitialDir=folder;f.lpstrFile=movie.path;f.nMaxFile=kMax;
        f.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT;
        if(!GetSaveFileNameW(&f))return;
    }else{
        if((!isDir(folder)&&SHCreateDirectoryExW(screen,folder,nullptr)!=ERROR_SUCCESS)||
           FAILED(StringCchPrintfW(movie.path,kMax,L"%s\\%s",folder,filename))){
            say(screen,L"保存目录不可用，请检查设置。");return;
        }
    }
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
    closeCapture();recording=true;updateTray();
    encoder=CreateThread(nullptr,0,encodeScreen,nullptr,0,nullptr);
    if(!encoder)finishMovie(E_FAIL);
}
int movieTest(int scenario){
    testing=true;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    if(!loadVideo())return 51;
    WCHAR dir[kMax];GetCurrentDirectoryW(kMax,dir);
    movie.gif=scenario==4;
    StringCchPrintfW(movie.path,kMax,L"%s\\synthetic-%d.%s",dir,scenario,movie.gif?L"gif":L"mp4");
    if(exists(movie.path))return 52;
    movie.stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    movie.area={0,0,1920,1080};movie.fps=scenario==1?60:scenario==2?24:30;
    movie.quality=scenario==1?0:scenario==2?2:1;
    if(scenario==2)movie.area={0,0,955,661};
    if(movie.gif){movie.area={0,0,530,314};movie.fps=24;}
    movie.syntheticFrames=scenario==3?1800:movie.fps*2;
    HRESULT result=recordProc(&movie);
    CloseHandle(movie.stop);FreeLibrary(videoLib);return result==S_OK&&movie.written==movie.syntheticFrames?0:53;
}
