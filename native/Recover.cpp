// A standalone rescue path. No graphics stack, plugins or fdSnap runtime.
#include <windows.h>
#include <shlobj.h>
#include <strsafe.h>
constexpr int capacity=1024;
enum Status { Done, Off, Error };
Status recover(LPCWSTR path,WCHAR* backup){
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)
        return GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND?Off:Error;
    if(GetPrivateProfileIntW(L"ui",L"glassOptIn",0,path)==0)return Off;
    WCHAR tmp[capacity];
    FILETIME stamp{};GetSystemTimeAsFileTime(&stamp);
    if(FAILED(StringCchPrintfW(backup,capacity,L"%s.%08x%08x.bak",path,stamp.dwHighDateTime,stamp.dwLowDateTime))||
       FAILED(StringCchPrintfW(tmp,capacity,L"%s.new",backup))||!CopyFileW(path,backup,TRUE)||!CopyFileW(path,tmp,TRUE))return Error;
    bool ok=WritePrivateProfileStringW(L"ui",L"glassOptIn",L"0",tmp)&&
            GetPrivateProfileIntW(L"ui",L"glassOptIn",2,tmp)==0&&
            MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(tmp);
    return ok?Done:Error;
}
int check(){
    WCHAR dir[MAX_PATH]{},path[MAX_PATH]{},backup[capacity]{},v[128]{};
    if(!GetTempPathW(MAX_PATH,dir)||!GetTempFileNameW(dir,L"fds",0,path))return 1;
    WCHAR fixture[]=L"\xfeff[ui]\r\nglassOptIn=1\r\nfolder=样本目录\r\n[hotkeys]\r\nstart=46\r\n";
    HANDLE h=CreateFileW(path,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,0,nullptr);
    DWORD n=0;if(h==INVALID_HANDLE_VALUE)return 2;
    bool ok=WriteFile(h,fixture,sizeof(fixture)-2,&n,nullptr)&&n==sizeof(fixture)-2;CloseHandle(h);
    ok=ok&&recover(path,backup)==Done&&GetPrivateProfileIntW(L"ui",L"glassOptIn",2,path)==0&&
        GetPrivateProfileIntW(L"ui",L"glassOptIn",2,backup)==1&&
        GetPrivateProfileIntW(L"hotkeys",L"start",0,path)==46&&
        GetPrivateProfileStringW(L"ui",L"folder",L"",v,128,path)&&!lstrcmpW(v,L"样本目录")&&recover(path,backup)==Off;
    DeleteFileW(path);if(*backup)DeleteFileW(backup);return ok?0:3;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR args,int){
    if(!lstrcmpW(args,L"--self-test"))return check();
    LPCWSTR title=L"fdSnap · 恢复启动";
    if(MessageBoxW(nullptr,L"关闭液态玻璃并备份当前设置？\n\n请先退出 fdSnap。截图、快捷键和保存位置都会保留。",title,
                   MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return 0;
    HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\fdSnapPreview32");
    if(!lock||GetLastError()==ERROR_ALREADY_EXISTS){
        if(lock)CloseHandle(lock);
        MessageBoxW(nullptr,L"fdSnap 仍在运行。请先保存工作并退出，再打开恢复工具。如果程序已经无响应，可以在任务管理器结束 fdSnap。",title,MB_ICONWARNING);
        return 2;
    }
    WCHAR path[capacity]{},backup[capacity]{};
    Status result=SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,path))&&
        SUCCEEDED(StringCchCatW(path,capacity,L"\\fdSnap\\prefs.ini"))?recover(path,backup):Error;
    CloseHandle(lock);
    MessageBoxW(nullptr,result==Done?L"已关闭液态玻璃。现在可以重新打开 fdSnap。\n\n原设置已备份到配置目录，文件名以 .bak 结尾。":
         result==Off?L"液态玻璃已关闭，未改动任何设置。如果仍然卡住，请保留现有配置以便排查。":
         L"无法备份或更新设置，请检查配置目录的写入权限和磁盘空间。",title,result==Done?MB_ICONINFORMATION:MB_ICONWARNING);
    return result==Error?3:0;
}
