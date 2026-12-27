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
// Pin the identity while the modal file picker pumps messages. Never use
// its mutable destination buffer (or an old recording path) for cleanup.
struct Staged {
    HANDLE handle=INVALID_HANDLE_VALUE;
    DWORD error=0;
    explicit Staged(LPCWSTR path){
        handle=CreateFileW(path,DELETE|FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(handle==INVALID_HANDLE_VALUE)error=GetLastError();
        else{
            BY_HANDLE_FILE_INFORMATION info{};
            if(!GetFileInformationByHandle(handle,&info))error=GetLastError();
            else if(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))error=ERROR_ACCESS_DENIED;
        }
    }
    ~Staged(){release();}
    Staged(const Staged&)=delete;
    Staged& operator=(const Staged&)=delete;
    void release(){
        if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);
        handle=INVALID_HANDLE_VALUE;
    }
    DWORD discard(){
        if(error)return error;
        FILE_DISPOSITION_INFO info{TRUE};
        if(!SetFileInformationByHandle(handle,FileDispositionInfo,&info,sizeof info))return GetLastError();
        release();return ERROR_SUCCESS;
    }
};
void report(DWORD err){
    if(err){
        WCHAR message[1400];
        LPCWSTR title=err==retainedCopy?L"已保存，临时副本仍在":L"未能另存";
        if(err==retainedCopy)StringCchPrintfW(message,1400,L"录制已保留在本机。\n%s",movie.path);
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
void afterPicker(Staged& stage,bool accepted,DWORD err){
    // A false return with no extended error is an explicit cancellation.
    // A broken dialog is a save failure, so keep the recording recoverable.
    if(!accepted&&!err){
        DWORD removed=stage.discard();
        stage.release();
        if(removed&&removed!=ERROR_FILE_NOT_FOUND&&removed!=ERROR_PATH_NOT_FOUND){
            WCHAR msg[1400];StringCchPrintfW(msg,1400,L"已取消保存，但未能移除临时录制（%lu）。\n%s",removed,movie.path);
            Notice::show(host,L"未能清理临时文件",msg);
        }
        choosing=false;pendingExports--;
        if(quitting)PostMessageW(host,WM_CLOSE,0,0);
        return;
    }
    stage.release();choosing=false;
    if(accepted){
        ExportStatus::begin(movie.gif?L"正在保存 GIF":L"正在保存 MP4");
        if(QueueUserWorkItem(transfer,nullptr,WT_EXECUTELONGFUNCTION))return;
        err=GetLastError();ExportStatus::close();
    }
    pendingExports--;report(err?err:ERROR_WRITE_FAULT);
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
    Staged stage(movie.path);
    BOOL accepted=GetSaveFileNameW(&f);
    afterPicker(stage,accepted!=FALSE,accepted?0:CommDlgExtendedError());
}
}
