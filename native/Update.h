#pragma once
#include <bcrypt.h>
#include <winver.h>
#include "Version.h"
#include "ReleaseKey.h"
namespace Update {
constexpr DWORD maxPackage=64*1024*1024;
bool verify(const BYTE* package,DWORD count){
    if(count<=66||count>maxPackage||package[64]!='M'||package[65]!='Z')return false;
    BCRYPT_ALG_HANDLE sha{},ec{};BCRYPT_KEY_HANDLE key{};BCRYPT_HASH_HANDLE hash{};
    BYTE digest[32]{};
    bool ok=BCryptOpenAlgorithmProvider(&sha,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0&&
        BCryptCreateHash(sha,&hash,nullptr,0,nullptr,0,0)>=0&&
        BCryptHashData(hash,const_cast<BYTE*>(package+64),count-64,0)>=0&&
        BCryptFinishHash(hash,digest,sizeof digest,0)>=0&&
        BCryptOpenAlgorithmProvider(&ec,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0)>=0&&
        BCryptImportKeyPair(ec,nullptr,BCRYPT_ECCPUBLIC_BLOB,&key,const_cast<BYTE*>(releaseKey),sizeof releaseKey,0)>=0&&
        BCryptVerifySignature(key,nullptr,digest,sizeof digest,const_cast<BYTE*>(package),64,0)>=0;
    if(key)BCryptDestroyKey(key);if(hash)BCryptDestroyHash(hash);
    if(ec)BCryptCloseAlgorithmProvider(ec,0);if(sha)BCryptCloseAlgorithmProvider(sha,0);
    return ok;
}
struct Package{
    BYTE* data=nullptr;DWORD length=0;
    ~Package(){if(data)HeapFree(GetProcessHeap(),0,data);}
    bool read(const WCHAR* path){
        HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        LARGE_INTEGER size{};DWORD read=0;
        bool ok=GetFileSizeEx(h,&size)&&size.QuadPart>66&&size.QuadPart<=maxPackage;
        if(ok){
            length=size.LowPart;data=(BYTE*)HeapAlloc(GetProcessHeap(),0,length);
            ok=data&&ReadFile(h,data,length,&read,nullptr)&&read==length;
        }
        CloseHandle(h);return ok&&verify(data,length);
    }
};
ULONGLONG version(const WCHAR* path){
    DWORD dummy=0,n=GetFileVersionInfoSizeW(path,&dummy);
    if(!n||n>1024*1024)return 0;
    void* info=HeapAlloc(GetProcessHeap(),0,n);
    VS_FIXEDFILEINFO* fixed=nullptr;UINT size=0;
    ULONGLONG result=0;
    if(info&&GetFileVersionInfoW(path,0,n,info)&&VerQueryValueW(info,L"\\",(void**)&fixed,&size)&&
       size>=sizeof(*fixed)&&fixed->dwSignature==VS_FFI_SIGNATURE)
        result=(ULONGLONG(fixed->dwFileVersionMS)<<32)|fixed->dwFileVersionLS;
    if(info)HeapFree(GetProcessHeap(),0,info);
    return result;
}
constexpr LPCWSTR installHint=L"安装时需退出应用，现有设置会保留。";
constexpr LPCWSTR installAction=L"开始更新";
void installTitle(WCHAR (&out)[96],ULONGLONG next){
    StringCchPrintfW(out,96,L"更新到 fdSnap %u.%u.%u",
        unsigned(next>>48),unsigned(next>>32)&65535,unsigned(next>>16)&65535);
}
bool busy(){return Delay::deadline||saving||pendingExports||Stitch::control||Pins::count||recording||IsWindowVisible(screen)||workerBusy||editor||(prefs&&!IsWindowEnabled(prefs));}
bool acceptable(ULONGLONG next,ULONGLONG expected){
    return next>FDSNAP_VERSION_WORD&&(!expected||next==expected);
}
void apply(Package& p,ULONGLONG expected){
    if(busy()){say(prefs,L"请先结束截图、倒计时或录制，保存工作并关闭贴图。");return;}
    if(!p.data||!verify(p.data,p.length)){say(prefs,L"无法验证更新包签名。");return;}
    WCHAR folder[MAX_PATH],path[kMax];
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,folder))||
       FAILED(StringCchPrintfW(path,kMax,L"%s\\fdSnap\\Update",folder))||
       (!CreateDirectoryW(path,nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)||
       (GetFileAttributesW(path)&FILE_ATTRIBUTE_REPARSE_POINT)){say(prefs,L"无法创建本地更新目录。");return;}
    StringCchCatW(path,kMax,L"\\fdSnap-setup.exe");
    if(exists(path)&&!DeleteFileW(path)){say(prefs,L"更新程序正在运行或无法写入，请稍后重试。");return;}
    HANDLE h=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    DWORD written=0;bool ok=h!=INVALID_HANDLE_VALUE&&WriteFile(h,p.data+64,p.length-64,&written,nullptr)&&written==p.length-64;
    if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);
    // Re-read under a read-only sharing lock. Hold the lock through process creation.
    h=ok?CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr):INVALID_HANDLE_VALUE;
    DWORD n=0;
    if(h==INVALID_HANDLE_VALUE||GetFileSize(h,nullptr)!=written||!ReadFile(h,p.data+64,written,&n,nullptr)||
       n!=written||!verify(p.data,p.length)){
        if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);say(prefs,L"更新文件写入或校验失败。");return;
    }
    auto next=version(path);
    bool started=false;
    if(!next)say(prefs,L"更新包缺少有效的版本信息。");
    else if(expected&&next!=expected)say(prefs,L"更新包版本与发布信息不符，已取消更新。");
    else if(!acceptable(next,expected))say(prefs,L"所选版本与当前版本相同或更早，已取消更新。");
    else{
        WCHAR prompt[96];
        installTitle(prompt,next);
        if(Notice::show(prefs,prompt,installHint,installAction,true)==IDOK&&!busy()){
            STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
            started=CreateProcessW(path,nullptr,nullptr,nullptr,FALSE,0,nullptr,folder,&si,&pi)!=0;
            if(started){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
            else say(prefs,L"无法启动更新程序。当前版本已保留。");
        }
    }
    CloseHandle(h);if(!started)DeleteFileW(path);
}
void launch(){
    if(busy()){say(prefs,L"请先关闭贴图并结束截图、倒计时、录制或保存任务。");return;}
    WCHAR source[kMax]{};
    OPENFILENAMEW file{};file.lStructSize=sizeof file;file.hwndOwner=prefs;
    file.lpstrFile=source;file.nMaxFile=kMax;file.lpstrTitle=L"选择 fdSnap 离线更新包";
    file.lpstrFilter=L"fdSnap 签名更新包\0*.fdsnap\0";
    file.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(!GetOpenFileNameW(&file))return;
    Package p;
    if(!p.read(source)){say(prefs,L"无法验证更新包签名。请检查文件是否完整，或从原发布方重新获取。");return;}
    apply(p,0);
}
int test(){
    Package p;
    if(!p.read(L"update-test.fdsnap"))return 151;
    p.data[p.length/2]^=1;
    if(verify(p.data,p.length))return 152;
    p.data[p.length/2]^=1;p.data[0]^=1;
    if(verify(p.data,p.length)||verify(p.data,64))return 153;
    WCHAR self[kMax];GetModuleFileNameW(nullptr,self,kMax);
    return version(self)==FDSNAP_VERSION_WORD?0:154;
}
}
