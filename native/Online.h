#pragma once
#include <winhttp.h>

// Only release metadata is fetched automatically. An entry never supplies
// an executable URL. Both the tag and the file name are built locally.
namespace Online {
constexpr UINT completed=WM_APP+0x73;
constexpr UINT_PTR poll=4201,expire=4202;
constexpr DWORD interval=15*60000,feedLimit=1024*1024;
constexpr WCHAR repo[]=L"/yitianchisidun/fdSnap/releases";
enum State { Idle,Checking,Current,Available,Fetching,Ready,CheckError,FetchError,Invalid };
State state=Idle;
ULONGLONG offered=0;
WCHAR lastCheck[96]{};
void refresh();
bool onPage();
void versionText(ULONGLONG v,WCHAR (&s)[24]){
    StringCchPrintfW(s,24,L"%u.%u.%u",UINT(v>>48),UINT(v>>32)&65535,UINT(v>>16)&65535);
}
ULONGLONG parse(const char* a,const char* end){
    ULONGLONG result=0;
    for(int i=0;i<3;i++){
        if(a==end||*a<'0'||*a>'9')return 0;
        if(*a=='0'&&a+1<end&&a[1]>='0'&&a[1]<='9')return 0;
        UINT n=0;
        while(a<end&&*a>='0'&&*a<='9'){
            n=n*10+*a++-'0';if(n>65535)return 0;
        }
        result=(result<<16)|n;
        if(i<2&&(a==end||*a++!='.'))return 0;
    }
    return a==end?result<<16:0;
}
// Public Atom includes prereleases. Only use the canonical link in each
// entry header. Release notes are HTML and must not be treated as metadata.
ULONGLONG latest(const char* xml,DWORD n){
    if(!xml||!n||n>feedLimit||memchr(xml,0,n)||xml[n]!=0||!strstr(xml,"<feed ")||!strstr(xml,"</feed>"))return 0;
    const char prefix[]="href=\"https://github.com/yitianchisidun/fdSnap/releases/tag/v";
    ULONGLONG best=0;
    for(const char* cur=xml;(cur=strstr(cur,"<entry>"))!=nullptr;){
        cur+=7;const char* end=strstr(cur,"</entry>");
        if(!end)return 0;
        const char* link=strstr(cur,"<link ");
        const char* content=strstr(cur,"<content");
        if(link&&link<end&&(!content||link<content)){
            const char* stop=strchr(link,'>');
            const char* value=strstr(link,prefix);
            if(value&&stop&&value<stop&&stop<end){
                value+=sizeof(prefix)-1;
                const char* quote=strchr(value,'"');
                if(quote&&quote<stop){
                    auto v=parse(value,quote);if(v>best)best=v;
                }
            }
        }
        cur=end+8;
    }
    return best;
}
struct Internet{
    HINTERNET h=nullptr;
    ~Internet(){if(h)WinHttpCloseHandle(h);}
};
struct Buffer{
    BYTE* data=nullptr;
    DWORD size=0,capacity=0;
    void clear(){
        if(data)HeapFree(GetProcessHeap(),0,data);
        data=nullptr;size=capacity=0;
    }
    ~Buffer(){clear();}
    bool reserve(DWORD n){
        if(n<=capacity)return true;
        DWORD next=hi(n,hi(16384,capacity+capacity/2));
        if(next>Update::maxPackage+1)next=Update::maxPackage+1;
        if(n>next)return false;
        auto p=data?HeapReAlloc(GetProcessHeap(),0,data,next):HeapAlloc(GetProcessHeap(),0,next);
        if(!p)return false;
        data=(BYTE*)p;capacity=next;return true;
    }
};
struct Job{
    HANDLE thread=nullptr;
    volatile LONG cancel=0;
    bool manual=false;
    ULONGLONG request=0,found=0;
    State result=Idle;
    Buffer body;
} job;
bool validCDN(const WCHAR* name){
    return !lstrcmpiW(name,L"release-assets.githubusercontent.com")||
           !lstrcmpiW(name,L"objects.githubusercontent.com")||
           !lstrcmpiW(name,L"github-releases.githubusercontent.com");
}
bool request(Job& j){
    Internet session{WinHttpOpen(L"fdSnap/" FDSNAP_VERSION_TEXT,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.h||!WinHttpSetTimeouts(session.h,4000,6000,6000,9000))return false;
    WCHAR domain[128]=L"github.com",path[8192],v[24];
    if(j.request){
        versionText(j.request,v);
        StringCchPrintfW(path,ARRAYSIZE(path),L"%s/download/v%s/fdSnap-%s-x64.fdsnap",repo,v,v);
    }else StringCchPrintfW(path,ARRAYSIZE(path),L"%s.atom",repo);
    const DWORD cap=j.request?Update::maxPackage:feedLimit;
    const ULONGLONG deadline=GetTickCount64()+(j.request?120000:24000);
    auto alive=[&](){return !InterlockedCompareExchange(&j.cancel,0,0)&&GetTickCount64()<deadline;};
    for(int hop=0;hop<2&&alive();hop++){
        Internet conn{WinHttpConnect(session.h,domain,INTERNET_DEFAULT_HTTPS_PORT,0)};
        if(!conn.h)return false;
        Internet req{WinHttpOpenRequest(conn.h,L"GET",path,nullptr,WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH)};
        DWORD disable=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
        if(!req.h||!WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable)||
           !WinHttpSendRequest(req.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||
           !WinHttpReceiveResponse(req.h,nullptr)||!alive())return false;
        DWORD status=0,len=sizeof status;
        if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr))return false;
        if(!hop&&j.request&&(status==302||status==301||status==307||status==308)){
            WCHAR location[8192];len=sizeof location;
            if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_LOCATION,nullptr,location,&len,nullptr))return false;
            URL_COMPONENTS parts{sizeof parts};
            parts.lpszHostName=domain;parts.dwHostNameLength=ARRAYSIZE(domain);
            parts.lpszUrlPath=path;parts.dwUrlPathLength=ARRAYSIZE(path);
            parts.dwUserNameLength=parts.dwPasswordLength=DWORD(-1);
            if(!WinHttpCrackUrl(location,0,0,&parts)||parts.nScheme!=INTERNET_SCHEME_HTTPS||
               parts.nPort!=443||parts.dwUserNameLength||parts.dwPasswordLength||!validCDN(domain))return false;
            const WCHAR* slash=wcschr(location+8,L'/');
            if(!slash||FAILED(StringCchCopyW(path,ARRAYSIZE(path),slash)))return false;
            continue;
        }
        if(status!=200)return false;
        DWORD expected=0;len=sizeof expected;
        if(WinHttpQueryHeaders(req.h,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&expected,&len,nullptr)){
            if(!expected||expected>cap||!j.body.reserve(expected+1))return false;
        }
        BYTE piece[32768];
        while(alive()){
            DWORD count=0;
            if(!WinHttpReadData(req.h,piece,sizeof piece,&count))return false;
            if(!count){
                if(!j.body.size||(expected&&j.body.size!=expected))return false;
                j.body.data[j.body.size]=0;
                return true;
            }
            if(count>cap-j.body.size||!j.body.reserve(j.body.size+count+1))return false;
            CopyMemory(j.body.data+j.body.size,piece,count);j.body.size+=count;
        }
    }
    return false;
}
void run(Job& j){
    j.result=j.request?FetchError:CheckError;
    if(!request(j))return;
    if(j.request){
        j.result=Update::verify(j.body.data,j.body.size)?Ready:Invalid;
    }else{
        j.found=latest((char*)j.body.data,j.body.size);
        if(j.found)j.result=j.found>FDSNAP_VERSION_WORD?Available:Current;
    }
}
DWORD WINAPI worker(void*){
    run(job);
    PostMessageW(host,completed,0,0);return 0;
}
bool running(){return job.thread!=nullptr;}
bool quiet(){return Delay::busy()||Delay::deadline||Delay::menuOpen||editor;}
bool offer(){return offered>FDSNAP_VERSION_WORD&&state!=Checking&&state!=CheckError;}
// Keep an existing alert stable during transient network errors and rechecks.
// Acknowledging an update never hides the download button.
bool unread(){return autoUpdates&&offered>FDSNAP_VERSION_WORD&&offered>seenUpdate&&offered!=skipped;}
// A successful shell request is not an acknowledgement. The tray and
// sidebar badges survive suppressed OS notifications until actually read.
bool shouldNotify(){
    return !job.manual&&state==Available&&unread()&&offered>notifiedUpdate;
}
void notify(){
    if(testing||!tray.hWnd)return;
    NOTIFYICONDATAW info=tray;
    info.uFlags=NIF_INFO;
    info.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND|NIIF_RESPECT_QUIET_TIME;
    WCHAR version[24];versionText(offered,version);
    StringCchPrintfW(info.szInfoTitle,ARRAYSIZE(info.szInfoTitle),L"fdSnap %s 可用",version);
    StringCchCopyW(info.szInfo,ARRAYSIZE(info.szInfo),L"点击查看更新。下载和安装前会征求你的确认。");
    if(Shell_NotifyIconW(NIM_MODIFY,&info)){
        notifiedUpdate=offered;
        rememberSoon();
    }
}
void viewed(){
    if(!offer()||offered<=seenUpdate)return;
    seenUpdate=offered;updateTray();
    if(!rememberSoon())say(prefs,L"偏好未能写入，本次仍然有效。");
}
bool installing=false;
void schedule(DWORD ms){
    if(!host||testing)return;
    KillTimer(host,poll);
    if(autoUpdates)SetTimer(host,poll,ms,nullptr);
}
void forget(){
    if(host)KillTimer(host,expire);
    if(!running())job.body.clear();
    if(state==Ready)state=Available;
}
void start(bool manual,bool download=false){
    if(running()||installing||testing||!host||(!manual&&!autoUpdates))return;
    if(download&&(!manual||!offer()))return;
    if(download&&Update::busy()){say(prefs,L"请先结束截图或录制，保存工作并关闭贴图。");return;}
    forget();job.request=download?offered:0;
    job.manual=manual;job.found=0;job.cancel=0;
    state=download?Fetching:Checking;
    job.thread=CreateThread(nullptr,0,worker,nullptr,0,nullptr);
    if(!job.thread){
        state=download?FetchError:CheckError;
        if(!manual)StringCchCopyW(lastCheck,ARRAYSIZE(lastCheck),L"自动检查未能启动，稍后重试");
        schedule(5*60000);
    }
    refresh();
}
void install(){
    if(state!=Ready||running()||installing)return;
    if(Update::busy()){say(prefs,L"请先结束截图或录制，保存工作并关闭贴图。");return;}
    installing=true;KillTimer(host,expire);
    Update::Package package;
    package.data=job.body.data;package.length=job.body.size;
    job.body.data=nullptr;job.body.size=job.body.capacity=0;
    state=Available;refresh();
    Update::apply(package,offered);
    installing=false;
}
// This session's last completed background check. A manual download or
// cancelled request must never make a failed automatic check look healthy.
LPCWSTR automaticStatus(){
    if(!autoUpdates)return L"已关闭，可手动检查更新";
    return *lastCheck?lastCheck:L"等待自动检查，发现新版时通知并显示红点";
}
void resolve(bool cancelled){
    if(cancelled)state=offered?Available:Idle;
    else{
        state=job.result;
        if(!job.manual&&!job.request){
            SYSTEMTIME time{};GetLocalTime(&time);
            LPCWSTR result=state==CheckError?L"连接失败，稍后重试":
                state==Available?(job.found==skipped?L"已跳过此版本":L"发现新版本"):L"已是最新版本";
            StringCchPrintfW(lastCheck,ARRAYSIZE(lastCheck),L"上次自动检查  %02u/%02u %02u:%02u  ·  %s",
                unsigned(time.wMonth),unsigned(time.wDay),unsigned(time.wHour),unsigned(time.wMinute),result);
        }
        if(job.found)offered=state==Available&&(job.manual||job.found!=skipped)?job.found:0;
        if(state==Available&&!offered)state=Idle;
    }
    if(state!=Ready)job.body.clear();
}
void finish(){
    if(!job.thread)return;
    if(WaitForSingleObject(job.thread,0)!=WAIT_OBJECT_0){
        // Notification may arrive just before the worker returns.
        SetTimer(host,completed,16,nullptr);return;
    }
    KillTimer(host,completed);
    CloseHandle(job.thread);job.thread=nullptr;
    bool cancelled=job.cancel||(!job.manual&&!autoUpdates);
    resolve(cancelled);
    if(state==Ready)SetTimer(host,expire,10*60000,nullptr);
    schedule(state==CheckError?5*60000:interval);
    refresh();
    if(!cancelled&&shouldNotify()){
        if(quiet())schedule(60000);
        else if(!(onPage()&&prefs&&IsWindowVisible(prefs)&&GetForegroundWindow()==prefs&&!IsIconic(prefs)))notify();
    }
    if(state==Ready&&onPage()&&prefs&&IsWindowVisible(prefs)&&GetForegroundWindow()==prefs&&!Update::busy())install();
}
void toggle(){
    autoUpdates=!autoUpdates;
    if(!autoUpdates&&running()&&!job.manual)InterlockedExchange(&job.cancel,1);
    schedule(12000);updateTray();
}
void skip(){
    if(!offer()||running())return;
    skipped=offered;forget();offered=0;state=Idle;
    if(!remember())say(prefs,L"跳过选择未能保存。");
    refresh();
}
// Keep different button actions distinct across an asynchronous repaint.
int buttonId(){
    if(running())return 107;
    if(state==Ready)return 108;
    return offer()?109:103;
}
void action(){
    if(state==Ready)install();
    else if(running())InterlockedExchange(&job.cancel,1);
    else start(true,offer());
}
void shutdown(){
    if(host){KillTimer(host,poll);KillTimer(host,completed);KillTimer(host,expire);}
    if(job.thread){
        InterlockedExchange(&job.cancel,1);
        WaitForSingleObject(job.thread,INFINITE);
        CloseHandle(job.thread);job.thread=nullptr;
    }
    job.body.clear();
}
LPCWSTR button(){
    if(running())return L"取消";
    if(state==Ready)return L"安装更新";
    if(state==FetchError||state==Invalid)return L"重试下载";
    return offer()?L"下载更新":L"检查更新";
}
void status(WCHAR (&out)[144]){
    WCHAR v[24];versionText(offered,v);
    LPCWSTR message=state==Checking?L"正在检查新版本…":state==Fetching?L"正在下载并验证签名…":
        state==Ready?L"已验证签名，等待确认安装":state==Invalid?L"签名无效，已阻止安装":
        state==FetchError?L"下载失败，可重试或查看发布页":state==CheckError?L"暂时无法连接，请稍后重试":
        state==Current?L"已是最新版本":nullptr;
    if(message)StringCchCopyW(out,144,message);
    else if(offer())StringCchPrintfW(out,144,L"发现新版本 %s",v);
    else StringCchCopyW(out,144,skipped?L"已跳过此版本，可手动检查":L"检查正式版和预览版");
}
}
