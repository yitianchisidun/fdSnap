#pragma once
namespace MovieExport {
constexpr UINT draining=WM_APP+0x52,transferred=WM_APP+0x53;
void WINAPI finalizing(){PostMessageW(host,draining,0,0);}
constexpr DWORD retainedCopy=0xffffffffu;
bool prompt=false,choosing=false;
WCHAR proposed[90]{},destination[kMax]{};
HRESULT result=S_OK;
bool prepare(){
    prompt=ask;
    SYSTEMTIME t;GetLocalTime(&t);
    StringCchPrintfW(proposed,90,L"fdSnap-%04d%02d%02d-%02d%02d%02d-%03d.%s",t.wYear,t.wMonth,t.wDay,t.wHour,
                     t.wMinute,t.wSecond,t.wMilliseconds,movie.gif?L"gif":L"mp4");
    WCHAR local[MAX_PATH]{},staging[kMax]{};
    if(prompt&&(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,local))||
       FAILED(StringCchPrintfW(staging,kMax,L"%s\\fdSnap\\Recordings",local))))return false;
    LPCWSTR dir=prompt?staging:folder;
    if(!isDir(dir)&&SHCreateDirectoryExW(nullptr,dir,nullptr)!=ERROR_SUCCESS&&!isDir(dir))return false;
    return SUCCEEDED(StringCchPrintfW(movie.path,kMax,L"%s\\%s",dir,proposed))&&!exists(movie.path);
}
DWORD CALLBACK progress(LARGE_INTEGER total,LARGE_INTEGER copied,LARGE_INTEGER,LARGE_INTEGER,DWORD,DWORD,HANDLE,HANDLE,LPVOID){
    if(total.QuadPart>0)InterlockedExchange(&ExportStatus::percent,limit(int(100.*copied.QuadPart/total.QuadPart),0,99));
    return PROGRESS_CONTINUE;
}
// Commit only after every byte is available on the destination volume.
// On failure both the original recording and the previous target survive.
DWORD copyAcross(LPCWSTR src,LPCWSTR dst){
    WCHAR part[kMax];
    if(FAILED(StringCchPrintfW(part,kMax,L"%s.%lu.%llu.tmp",dst,GetCurrentProcessId(),GetTickCount64())))return ERROR_FILENAME_EXCED_RANGE;
    if(!CopyFileExW(src,part,progress,nullptr,nullptr,COPY_FILE_FAIL_IF_EXISTS)){
        DWORD err=GetLastError();
        if(err!=ERROR_FILE_EXISTS&&err!=ERROR_ALREADY_EXISTS&&err!=ERROR_ACCESS_DENIED)DeleteFileW(part);
        return err;
    }
    if(!MoveFileExW(part,dst,MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING)){
        DWORD err=GetLastError();DeleteFileW(part);return err;
    }
    return DeleteFileW(src)?ERROR_SUCCESS:retainedCopy;
}
DWORD move(LPCWSTR src,LPCWSTR dst){
    if(lstrcmpW(src,dst)==0||MoveFileExW(src,dst,MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return ERROR_SUCCESS;
    DWORD err=GetLastError();return err==ERROR_NOT_SAME_DEVICE?copyAcross(src,dst):err;
}
DWORD WINAPI transfer(void*){
    DWORD err=move(movie.path,destination);
    PostMessageW(host,transferred,err,0);return 0;
}
void report(DWORD err){
    if(err){
        WCHAR message[1400];
        LPCWSTR title=err==ERROR_CANCELLED?L"已取消另存":err==retainedCopy?L"已保存，临时副本仍在":L"未能另存";
        if(err==ERROR_CANCELLED||err==retainedCopy)StringCchPrintfW(message,1400,L"录制已保留在本机。\n%s",movie.path);
        else StringCchPrintfW(message,1400,L"录制已保留在本机（%lu）。\n%s",err,movie.path);
        if(Notice::show(host,title,message,L"打开文件夹")==IDOK){
            WCHAR dir[kMax];StringCchCopyW(dir,kMax,movie.path);
            if(auto end=wcsrchr(dir,L'\\')){*end=0;ShellExecuteW(host,L"open",dir,nullptr,nullptr,SW_SHOWNORMAL);}
        }
    }else if(result==S_FALSE)say(host,L"采集中断，已保存可用片段。");
    else if(movie.missed){
        WCHAR msg[200];StringCchPrintfW(msg,200,L"已保存。采集跳过了 %lu 帧，可降低清晰度或帧率。",movie.missed);say(host,msg);
    }
    if(quitting)PostMessageW(host,WM_CLOSE,0,0);
}
void complete(HRESULT status){
    result=status;
    if(!prompt){ExportStatus::finish(true);report(0);return;}
    ExportStatus::close();
    choosing=true;pendingExports++;
    StringCchCopyW(destination,kMax,proposed);
    OPENFILENAMEW f{};f.lStructSize=sizeof f;f.hwndOwner=host;
    f.lpstrFilter=movie.gif?L"GIF 动图\0*.gif\0":L"MP4 视频\0*.mp4\0";f.lpstrDefExt=movie.gif?L"gif":L"mp4";
    f.lpstrTitle=movie.gif?L"保存 GIF 动图":L"保存 MP4 视频";
    f.lpstrInitialDir=folder;f.lpstrFile=destination;f.nMaxFile=kMax;
    f.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT;
    BOOL accepted=GetSaveFileNameW(&f);
    DWORD err=accepted?0:CommDlgExtendedError();choosing=false;
    if(accepted){
        ExportStatus::begin(movie.gif?L"正在保存 GIF":L"正在保存 MP4");
        if(QueueUserWorkItem(transfer,nullptr,WT_EXECUTELONGFUNCTION))return;
        err=GetLastError();ExportStatus::close();
    }
    pendingExports--;report(err?err:ERROR_CANCELLED);
}
}
