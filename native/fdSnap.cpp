#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <imm.h>
#include <commdlg.h>
#include <objidl.h>
#include <wincodec.h>
#include <gdiplus.h>
#include <d2d1.h>
#include <dwrite_3.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <strsafe.h>
#include <math.h>
#include <stdint.h>
#include <emmintrin.h>
#include "Video.h"
#include <stdio.h>
using namespace Gdiplus;
using U=uint32_t;
void* operator new(size_t n){void* p=HeapAlloc(GetProcessHeap(),HEAP_GENERATE_EXCEPTIONS,n);return p;}
void operator delete(void* p) noexcept {if(p)HeapFree(GetProcessHeap(),0,p);}
void operator delete(void* p,size_t) noexcept {if(p)HeapFree(GetProcessHeap(),0,p);}
constexpr UINT Tray=WM_APP+2, Result=WM_APP+3, Saved=WM_APP+4;
constexpr int kStart=501,kSetup=502,kExit=503,kChoose=504,kAuto=505,kAsk=506,kSnap=507,kGlass=508,kOk=509,kOpenFolder=515,kRecall=516,kDelay=517,kCancelDelay=518;
constexpr int kMax=1024;
HINSTANCE instance;HWND host,screen,prefs,editor;
HFONT font;NOTIFYICONDATAW tray{};UINT taskbar;bool hot=false,testing=false;
WCHAR root[kMax],cfg[kMax],folder[kMax],startLink[kMax];
int rate=2,quality=1;
bool gifMode=false,lowMemoryVideo=false;
int markInk=0,markKind=2;
int delaySeconds=3;
bool autoUpdates=true;
ULONGLONG skipped=0,seenUpdate=0,notifiedUpdate=0;
bool automaticText=true,softDim=true;
#include "Shortcuts.h"
constexpr int fpsList[]={15,24,30,60};
bool glass=false,snap=true,ask=true;
int thickness=4,diam=48,grain=16,style=0,txtSize=26;
int lo(int a,int b){return a<b?a:b;}
int hi(int a,int b){return a>b?a:b;}
int limit(int v,int m,int n){return hi(m,lo(v,n));}
int wid(RECT a){return a.right-a.left;}
int hgt(RECT a){return a.bottom-a.top;}
RECT between(POINT a,POINT b){return {lo(a.x,b.x),lo(a.y,b.y),hi(a.x,b.x),hi(a.y,b.y)};}
void say(HWND w,const wchar_t* s);
void filePath(WCHAR* out,const WCHAR* part){StringCchPrintfW(out,kMax,L"%s%s",root,part);}
bool exists(const WCHAR* p){return GetFileAttributesW(p)!=INVALID_FILE_ATTRIBUTES;}
bool isDir(const WCHAR* p){auto a=GetFileAttributesW(p);return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);}
#include "Bundle.h"
#include "Theme.h"
#include "ColorMath.h"
void paths(){
    GetModuleFileNameW(nullptr,root,kMax);
    wcsrchr(root,L'\\')[1]=0;
    WCHAR p[MAX_PATH];
    SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,p);
    StringCchPrintfW(cfg,kMax,L"%s\\fdSnap",p);
    CreateDirectoryW(cfg,nullptr);StringCchCatW(cfg,kMax,L"\\prefs.ini");
    SHGetFolderPathW(nullptr,CSIDL_STARTUP,nullptr,0,p);
    StringCchPrintfW(startLink,kMax,L"%s\\fdSnap.lnk",p);
    SHGetFolderPathW(nullptr,CSIDL_MYPICTURES,nullptr,0,p);
    StringCchCatW(p,MAX_PATH,L"\\fdSnap");
    GetPrivateProfileStringW(L"ui",L"folder",p,folder,kMax,cfg);
    auto option=[](LPCWSTR key,int d,int a,int b){return limit(GetPrivateProfileIntW(L"ui",key,d,cfg),a,b);};
    delaySeconds=option(L"delaySeconds",3,1,60);
    autoUpdates=option(L"autoUpdates",1,0,1);
    WCHAR skip[32]{};
    GetPrivateProfileStringW(L"ui",L"skipped",L"0",skip,ARRAYSIZE(skip),cfg);
    skipped=_wcstoui64(skip,nullptr,10);
    GetPrivateProfileStringW(L"ui",L"seenUpdate",L"0",skip,ARRAYSIZE(skip),cfg);
    seenUpdate=_wcstoui64(skip,nullptr,10);
    GetPrivateProfileStringW(L"ui",L"notifiedUpdate",L"0",skip,ARRAYSIZE(skip),cfg);
    notifiedUpdate=_wcstoui64(skip,nullptr,10);
    gifMode=option(L"gif",0,0,1);
    lowMemoryVideo=option(L"lowMemoryVideo",0,0,1);
    markInk=option(L"ink",0,0,5);markKind=option(L"geometry",2,0,9);
    automaticText=option(L"ocr",1,0,1);softDim=option(L"shadeOutside",1,0,1);
    Keys::read(cfg);Ink::read(cfg);Theme::read(cfg);
    rate=option(L"rate",2,0,3);quality=option(L"quality",1,0,2);
    glass=option(L"glassOptIn",0,0,1);ask=option(L"ask",1,0,1);
    thickness=option(L"pen",4,1,16);diam=option(L"brush",48,6,160);grain=option(L"grain",16,4,48);
    style=option(L"style",0,0,4);if(style!=3&&style!=4)style=0;txtSize=option(L"size",26,12,96);
}
namespace GlassHealth {
    // A changed preference becomes durable only after a successful paint.
    bool pending=false,fallback=false;
    int stalls=0;
    bool slow(ULONGLONG ms){
        stalls=ms>=56?stalls+1:0;
        return ms>=220||stalls>=3;
    }
    void request(bool on){glass=pending=on;fallback=false;stalls=0;}
    constexpr UINT disable=WM_APP+0x64;
    constexpr UINT_PTR timer=0x4f12;
    WCHAR marker[kMax]{};
    bool armed=false;
    bool interrupted(){
        if(!*cfg||FAILED(StringCchPrintfW(marker,kMax,L"%s.glass-starting",cfg)))return false;
        return exists(marker);
    }
    // A crash or hard hang cannot run a timeout handler. If the process
    // disappears before this trial settles, start the next session flat.
    void arm(){
        if(!*marker||testing||!glass)return;
        if(!armed){
            HANDLE file=CreateFileW(marker,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(file==INVALID_HANDLE_VALUE){request(false);fallback=true;return;}
            CloseHandle(file);armed=true;
        }
        KillTimer(host,timer);
    }
    void settle(){
        if(host)KillTimer(host,timer);
        if(armed&&*marker){DeleteFileW(marker);armed=false;}
    }
}
namespace PreferenceIO {
    // Only this immutable snapshot crosses into the writer. Key registration
    // and other transactional changes retain their synchronous return value.
    constexpr UINT_PTR timer=0x4f11;
    bool dirty=false;
    HANDLE worker=nullptr;
    WCHAR buf[6144];
    bool snapshot(){
        HRESULT hr=StringCchPrintfW(buf,6144,L"\xfeff[ui]\r\nfolder=%s\r\nglassOptIn=%d\r\nask=%d\r\npen=%d\r\nbrush=%d\r\ngrain=%d\r\nstyle=%d\r\nsize=%d\r\nrate=%d\r\nquality=%d\r\nocr=%d\r\nshadeOutside=%d\r\nink=%d\r\ngeometry=%d\r\ngif=%d\r\nlowMemoryVideo=%d\r\ndelaySeconds=%d\r\nautoUpdates=%d\r\nskipped=%llu\r\nseenUpdate=%llu\r\nnotifiedUpdate=%llu\r\n",folder,glass&&!GlassHealth::pending,ask,thickness,diam,grain,style,txtSize,rate,quality,automaticText,softDim,markInk,markKind,gifMode,lowMemoryVideo,delaySeconds,autoUpdates,skipped,seenUpdate,notifiedUpdate);
        if(FAILED(hr)||!Keys::write(buf,6144)||!Ink::write(buf,6144)||!Theme::write(buf,6144))return false;
        return true;
    }
    DWORD WINAPI write(void*){
        WCHAR tmp[kMax];
        if(FAILED(StringCchPrintfW(tmp,kMax,L"%s.new",cfg)))return false;
        HANDLE h=CreateFileW(tmp,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        DWORD n=0,bytes=lstrlenW(buf)*2;
        bool ok=WriteFile(h,buf,bytes,&n,nullptr)&&n==bytes&&FlushFileBuffers(h);CloseHandle(h);
        if(ok&&MoveFileExW(tmp,cfg,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
        DeleteFileW(tmp);return false;
    }
    bool finish(){
        if(!worker)return true;
        DWORD result=0;
        bool ok=WaitForSingleObject(worker,INFINITE)==WAIT_OBJECT_0&&GetExitCodeThread(worker,&result)&&result;
        CloseHandle(worker);worker=nullptr;return ok;
    }
    void disarm(){if(host)KillTimer(host,timer);dirty=false;}
    void pump(){
        if(worker&&WaitForSingleObject(worker,0)==WAIT_TIMEOUT)return;
        bool ok=finish();
        if(dirty){
            dirty=false;
            if(snapshot()){
                worker=CreateThread(nullptr,0,write,nullptr,0,nullptr);
                if(worker)return;
                ok=write(nullptr)!=0;
            }else ok=false;
        }
        disarm();
        if(!ok)say(prefs,L"偏好未能写入，本次仍然有效。");
    }
    bool flush(){
        bool save=dirty;
        disarm();
        bool ok=finish();
        return save?(snapshot()&&write(nullptr)):ok;
    }
}
bool remember(){
#ifdef FDSNAP_VISUAL_TEST
    return true;
#endif
    if(testing)return true;
    PreferenceIO::dirty=true;
    return PreferenceIO::flush();
}
bool rememberSoon(){
#ifdef FDSNAP_VISUAL_TEST
    return true;
#endif
    if(testing)return true;
    if(!host||!SetTimer(host,PreferenceIO::timer,350,nullptr))return remember();
    PreferenceIO::dirty=true;return true;
}
// Only manage our own shortcut, and only after an explicit change in Settings.
bool startup(bool enable){
    if(enable==exists(startLink))return true;
    if(!enable){
        IShellLinkW* existing=nullptr;IPersistFile* data=nullptr;WCHAR path[kMax],current[kMax],args[128];
        GetModuleFileNameW(nullptr,current,kMax);
        bool mine=SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&existing)))&&
            SUCCEEDED(existing->QueryInterface(IID_PPV_ARGS(&data)))&&SUCCEEDED(data->Load(startLink,STGM_READ))&&
            SUCCEEDED(existing->GetPath(path,kMax,nullptr,SLGP_RAWPATH))&&!lstrcmpiW(current,path)&&
            SUCCEEDED(existing->GetArguments(args,128))&&!lstrcmpW(args,L"--tray");
        if(data)data->Release();if(existing)existing->Release();
        return mine&&DeleteFileW(startLink)!=0;
    }
    IShellLinkW* link=nullptr;IPersistFile* f=nullptr;WCHAR exe[kMax];
    GetModuleFileNameW(nullptr,exe,kMax);
    bool ok=SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))&&
        SUCCEEDED(link->SetPath(exe))&&SUCCEEDED(link->SetWorkingDirectory(root))&&
        SUCCEEDED(link->SetArguments(L"--tray"))&&SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&f)))&&
        SUCCEEDED(f->Save(startLink,TRUE));
    if(f)f->Release();if(link)link->Release();return ok;
}
bool fitsSaveFolder(LPCWSTR path){
    // Reserve room for the separator, generated name and sibling temporary file.
    size_t n=0;
    return path&&SUCCEEDED(StringCchLengthW(path,kMax-80,&n))&&n>0;
}
bool chooseFolder(){
    IFileDialog* d=nullptr;
    IShellItem* item=nullptr;PWSTR path=nullptr;
    DWORD opts=0;
    HRESULT hr=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d));
    if(SUCCEEDED(hr))hr=d->GetOptions(&opts);
    if(SUCCEEDED(hr))hr=d->SetOptions(opts|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT);
    if(SUCCEEDED(hr))hr=d->Show(prefs);
    if(SUCCEEDED(hr))hr=d->GetResult(&item);
    if(SUCCEEDED(hr))hr=item->GetDisplayName(SIGDN_FILESYSPATH,&path);
    bool ok=SUCCEEDED(hr)&&fitsSaveFolder(path);
    if(ok)StringCchCopyW(folder,kMax,path);
    CoTaskMemFree(path);
    if(item)item->Release();
    if(d)d->Release();
    if(!ok&&hr!=HRESULT_FROM_WIN32(ERROR_CANCELLED))
        say(prefs,SUCCEEDED(hr)?L"保存路径过长，请选择层级更少的目录。":L"无法选择目录，原保存位置已保留。");
    return ok;
}
enum Tool {Move,ShapeTool,PenTool,Mask,TextTool,Undo,Adjust,LongTool,Record,PinTool,Save,Copy,Cancel,Count};
int tool=Move,hover=-1;
Bitmap* icons[Count]{};
Bundle::Png toolbarSources[Count];
constexpr int iconIds[]={Bundle::Move,0,Bundle::Pen,Bundle::Mask,Bundle::Type,Bundle::Undo,0,0,
    Bundle::Record,0,Bundle::Save,Bundle::Copy,Bundle::Back};
static_assert(ARRAYSIZE(iconIds)==Count);
bool loadIcons(bool load){
    bool ok=true;
    for(int i=0;i<Count;i++){
        if(!iconIds[i])continue;
        if(load)ok=toolbarSources[i].load(iconIds[i],icons[i])&&ok;
        else toolbarSources[i].clear(icons[i]);
    }
    return ok;
}
struct Surface{
    HDC dc{};HBITMAP bmp{};HGDIOBJ prev{};U* pixels{};int w{},h{};
    bool solidPlate=false;
    bool create(int width,int height){
        clear();
        if(width<1||height<1||int64_t(width)*height>64000000)return false;
        w=width;h=height;
        BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
        if(!bmp||!pixels){clear();return false;}
        prev=SelectObject(dc,bmp);
        if(!prev||prev==HGDI_ERROR){prev=nullptr;clear();return false;}
        return true;
    }
    void clear(){
        if(dc&&prev)SelectObject(dc,prev);
        if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);
        bmp=nullptr;dc=nullptr;prev=nullptr;pixels=nullptr;solidPlate=false;
    }
    bool take(Surface& src,RECT a){
        if(!create(wid(a),hgt(a)))return false;
        if(!src.dc||!BitBlt(dc,0,0,w,h,src.dc,a.left,a.top,SRCCOPY)){clear();return false;}
        return true;
    }
    RECT bounds()const{return {0,0,w,h};}
};
Surface frame,base,history,strip,draftImage;
#include "BrushMask.h"
RECT draftRect{};
bool manualBar=false;
POINT heldPoint{};
inline U displayedPixel(int x,int y){
    if(draftImage.pixels&&x>=draftRect.left&&x<draftRect.right&&y>=draftRect.top&&y<draftRect.bottom)
        return draftImage.pixels[(y-draftRect.top)*draftImage.w+x-draftRect.left];
    return frame.pixels[y*frame.w+x];
}
struct Word{RECT r;int line,n;WCHAR text[257];int source;};
struct GlyphMap {int token,count;bool rtl;int cuts[257],starts[257];};
// Keep recognition results in small, stable pages. A pin with a few words
// must not retain storage for the maximum 4096 items.
struct WordPages {
    static constexpr int chunk=16,limit=4096;
    Word* pages[limit/chunk];
    Word& operator[](int i){return pages[i/chunk][i%chunk];}
    const Word& operator[](int i)const{return pages[i/chunk][i%chunk];}
    bool reserve(int i){
        if(i<0||i>=limit)return false;
        Word*& p=pages[i/chunk];
        if(!p)p=(Word*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,chunk*sizeof(Word));
        return p!=nullptr;
    }
};
struct Words{
    int id,count;bool formula,verbatim;WordPages items;GlyphMap maps[2];unsigned turn;
    UINT16* advances;WCHAR* literal;int length;IDWriteTextLayout* note;U paper,ink;int pad;
};
Words* makeWords(){
    return (Words*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Words));
}
void discardWords(Words*& text){
    if(!text)return;
    if(text->note)text->note->Release();
    if(text->literal){
        SecureZeroMemory(text->literal,sizeof(WCHAR)*(text->length+1));HeapFree(GetProcessHeap(),0,text->literal);
    }
    if(text->advances)HeapFree(GetProcessHeap(),0,text->advances);
    for(Word* p:text->items.pages)if(p){
        SecureZeroMemory(p,WordPages::chunk*sizeof(Word));HeapFree(GetProcessHeap(),0,p);
    }
    SecureZeroMemory(text,sizeof(Words));HeapFree(GetProcessHeap(),0,text);text=nullptr;
}
#include "TextRange.h"
Words* words=nullptr;
int generation=0,first=-1,last=-1,originX,originY,dragKind=0,hotEdge=0;
bool selected=false,changed=false,saving=false,secureMode=true;
RECT region{},bar{},oldRegion{},targets[512];int numTargets;
POINT down{},previous{},textPos{};
DWORD workerBusy=0;bool pendingFormula=false;
struct ImageOptions{
    int turns=0,radius=0;
    bool mirrorX=false,mirrorY=false;
    bool any()const{return turns||radius||mirrorX||mirrorY;}
} imageEdit;
void hidePanel();
#include "Displays.h"
// The UI owns this event until the worker posts Result. A pin has a
// negative id and must never be cancelled by resizing the capture.
HANDLE readerStop=nullptr;
int readerId=0;
void cancelReader(int id){
    if(readerStop&&readerId==id)SetEvent(readerStop);
}
void readerReturned(){
    if(readerStop){CloseHandle(readerStop);readerStop=nullptr;}
    workerBusy=0;
}
void freeText(){
    cancelReader(generation);
    KillTimer(screen,1);pendingFormula=false;generation++;first=last=-1;
    discardWords(words);
}
void queueText(){freeText();if(selected&&!editor&&!changed&&!imageEdit.any()&&automaticText)SetTimer(screen,1,int64_t(wid(region))*hgt(region)<=1200000?95:210,nullptr);}
VOID CALLBACK expireWorker(PVOID handle,BOOLEAN){TerminateProcess((HANDLE)handle,124);}
struct Job{HANDLE stop;bool formula;int id,w,h;U data[1];};
// Larger regions already use Gray8 in the Windows reader. Convert once
// at snapshot time so that storage, the pipe and the wipe all use one byte
// per pixel. Keep full colour for smaller fields and formula recognition.
bool grayJob(int w,int h,bool formula){return !formula&&int64_t(w)*h>1200000;}
DWORD inputBytes(int w,int h,bool formula){return DWORD(w*h)*(grayJob(w,h,formula)?1u:4u);}
__m128i luma4(const U* src){
    __m128i v=_mm_loadu_si128((const __m128i*)src);
    __m128i rb=_mm_madd_epi16(_mm_and_si128(v,_mm_set1_epi16(255)),_mm_set1_epi32((77<<16)|29));
    __m128i g=_mm_mullo_epi16(_mm_srli_epi16(v,8),_mm_set1_epi32(150));
    return _mm_srli_epi32(_mm_add_epi32(_mm_add_epi32(rb,g),_mm_set1_epi32(128)),8);
}
void copyGray(BYTE* dst,const U* src,int n){
    int x=0;
    for(;x+16<=n;x+=16){
        auto a=_mm_packs_epi32(luma4(src+x),luma4(src+x+4));
        auto b=_mm_packs_epi32(luma4(src+x+8),luma4(src+x+12));
        _mm_storeu_si128((__m128i*)(dst+x),_mm_packus_epi16(a,b));
    }
    for(;x<n;++x){
        U c=src[x];dst[x]=BYTE(((c&255)*29+((c>>8)&255)*150+((c>>16)&255)*77+128)>>8);
    }
}
Job* snapshotJob(const U* src,int stride,int w,int h,bool formula,int id){
    if(!src||stride<w||w<8||h<8||w>4096||h>4096||int64_t(w)*h>9000000)return nullptr;
    auto j=(Job*)HeapAlloc(GetProcessHeap(),0,sizeof(Job)+inputBytes(w,h,formula));
    if(!j)return nullptr;
    j->formula=formula;j->id=id;j->w=w;j->h=h;j->stop=nullptr;
    GdiFlush();
    if(grayJob(w,h,formula)){
        for(int y=0;y<h;++y)copyGray((BYTE*)j->data+y*w,src+stride*y,w);
    }else{
        for(int y=0;y<h;++y)CopyMemory(j->data+y*w,src+stride*y,w*4);
    }
    return j;
}
bool exact(HANDLE h,void* p,DWORD bytes){
    DWORD n=0;while(bytes){if(!ReadFile(h,p,bytes,&n,nullptr)||!n)return false;bytes-=n;p=(BYTE*)p+n;}return true;
}
void disposeJob(Job*& j){
    if(!j)return;
    SecureZeroMemory(j->data,inputBytes(j->w,j->h,j->formula));
    HeapFree(GetProcessHeap(),0,j);j=nullptr;
}
DWORD WINAPI recognize(LPVOID param){
    auto j=(Job*)param;
    const int jobId=j->id,width=j->w,height=j->h;
    const bool formula=j->formula;
    HANDLE stop=j->stop;
    auto found=makeWords();
    if(found){found->id=j->id;found->formula=j->formula;}
    SECURITY_ATTRIBUTES sa={sizeof(sa),nullptr,TRUE};
    HANDLE inR=nullptr,inW=nullptr,outR=nullptr,outW=nullptr;
    PROCESS_INFORMATION pi{};STARTUPINFOW si{};si.cb=sizeof si;
    WCHAR exe[kMax]{},args[kMax*3]{};
    Bundle::File reader;
    if(WaitForSingleObject(stop,0)==WAIT_TIMEOUT&&reader.open(Bundle::Reader)){
        StringCchCopyW(exe,kMax,reader.path);
        if(formula||grayJob(width,height,false))
            StringCchPrintfW(args,kMax*3,L"\"%s\" %s",exe,formula?L"--formula":L"--gray");
    }
    if(found&&*exe&&WaitForSingleObject(stop,0)==WAIT_TIMEOUT&&(!j->formula||args[0])&&CreatePipe(&inR,&inW,&sa,0)&&CreatePipe(&outR,&outW,&sa,0)&&
        SetHandleInformation(inW,HANDLE_FLAG_INHERIT,0)&&SetHandleInformation(outR,HANDLE_FLAG_INHERIT,0)){
        si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=inR;si.hStdOutput=outW;si.hStdError=outW;
        HANDLE err=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_WRITE|FILE_SHARE_READ,&sa,OPEN_EXISTING,0,nullptr);
        if(err!=INVALID_HANDLE_VALUE)si.hStdError=err;
        bool started=CreateProcessW(exe,args[0]?args:nullptr,nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,root,&si,&pi)!=FALSE;
        if(err!=INVALID_HANDLE_VALUE)CloseHandle(err);
        if(started){
            HANDLE watchdog=nullptr;
            // ReadFile and WriteFile can both block. Stop the private worker
            // from the thread pool so either pipe operation unblocks.
            if(!RegisterWaitForSingleObject(&watchdog,stop,expireWorker,pi.hProcess,
                formula?30000:15000,WT_EXECUTEONLYONCE))TerminateProcess(pi.hProcess,124);
            CloseHandle(inR);inR=nullptr;CloseHandle(outW);outW=nullptr;
            DWORD n=0,bytes=8+inputBytes(width,height,formula);
            bool sent=WriteFile(inW,&j->w,bytes,&n,nullptr)&&n==bytes;
            // The synchronous pipe write is complete. Do not retain a second
            // screen-sized buffer while waiting for inference or its timeout.
            CloseHandle(inW);inW=nullptr;disposeJob(j);
            while(sent&&found->count<WordPages::limit){
                int v[6];if(!exact(outR,v,sizeof v)||v[5]<1||v[5]>256)break;
                if(!found->items.reserve(found->count)){found->count=0;break;}
                Word& w=found->items[found->count];
                if(!exact(outR,w.text,v[5]*2))break;
                w.text[v[5]]=0;
                if(!formula&&(v[0]<0||v[1]<0||v[0]>=width||v[1]>=height||v[2]<1||v[3]<1||v[2]>4096||v[3]>4096))continue;
                w.r={v[0],v[1],lo(width,v[0]+v[2]),lo(height,v[1]+v[3])};w.n=v[5];w.line=v[4];found->count++;
            }
            CloseHandle(outR);outR=nullptr;
            DWORD status=0;
            if(WaitForSingleObject(pi.hProcess,2000)!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,124);found->count=0;}
            if(!GetExitCodeProcess(pi.hProcess,&status)||status!=0)found->count=0;
            if(watchdog)UnregisterWaitEx(watchdog,INVALID_HANDLE_VALUE);
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
    }
    HANDLE handles[]={inR,inW,outR,outW};for(HANDLE h:handles)if(h)CloseHandle(h);
    disposeJob(j);
    if(WaitForSingleObject(stop,0)!=WAIT_TIMEOUT)discardWords(found);
    if(!PostMessageW(host,Result,(WPARAM)jobId,(LPARAM)found))discardWords(found);
    return 0;
}
bool startReader(Job*& j){
    if(workerBusy||readerStop){disposeJob(j);return false;}
    readerStop=j->stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    readerId=j->id;
    workerBusy=j->formula?2:1;
    HANDLE thread=readerStop?CreateThread(nullptr,0,recognize,j,0,nullptr):nullptr;
    if(!thread){readerReturned();disposeJob(j);return false;}
    j=nullptr;CloseHandle(thread);return true;
}
void recognizeLater(){
    if(workerBusy||dragKind)return;
    KillTimer(screen,1);
    if(!frame.pixels||(!automaticText&&!pendingFormula))return;
    int w=wid(region),h=hgt(region);
    if(changed||imageEdit.any()||!selected||w<8||h<8||w>4096||h>4096||int64_t(w)*h>9000000)return;
    auto j=snapshotJob(frame.pixels+frame.w*region.top+region.left,frame.w,w,h,pendingFormula,generation);
    pendingFormula=false;
    if(j)startReader(j);
}
int wordAt(POINT p,bool closest=false){
    if(changed||(!closest&&!PtInRect(&region,p)))return -1;
    return TextRange::locate(words,{p.x-region.left,p.y-region.top},closest);
}
#include "ImageEdit.h"
bool copyWords(HWND owner,Words* source,int start,int end,bool single=false){
    if(single&&(!source||source->formula))return false;
    int n=TextRange::extract(source,start,end);
    if(!n)return false;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(WCHAR)*(n+1));
    if(!mem)return false;
    auto out=(WCHAR*)GlobalLock(mem);
    if(!out){GlobalFree(mem);return false;}
    TextRange::extract(source,start,end,out);
    if(single&&!TextRange::flatten(out,n)){GlobalUnlock(mem);GlobalFree(mem);return false;}
    GlobalUnlock(mem);bool ok=false;
    if(OpenClipboard(owner)){if(EmptyClipboard())ok=SetClipboardData(CF_UNICODETEXT,mem)!=nullptr;CloseClipboard();}
    if(!ok)GlobalFree(mem);return ok;
}
bool copySurface(HWND owner,const Surface& s){
    if(!s.pixels)return false;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(BITMAPV5HEADER)+size_t(s.w)*s.h*4);
    if(!mem)return false;
    auto bi=(BITMAPV5HEADER*)GlobalLock(mem);
    if(!bi){GlobalFree(mem);return false;}
    bi->bV5Size=sizeof(*bi);bi->bV5Width=s.w;bi->bV5Height=-s.h;bi->bV5Planes=1;
    bi->bV5BitCount=32;bi->bV5Compression=BI_BITFIELDS;bi->bV5SizeImage=s.w*s.h*4;
    bi->bV5RedMask=0xff0000;bi->bV5GreenMask=0xff00;bi->bV5BlueMask=0xff;
    bi->bV5AlphaMask=0xff000000;bi->bV5CSType=LCS_sRGB;bi->bV5Intent=LCS_GM_IMAGES;
    GdiFlush();CopyMemory(bi+1,s.pixels,size_t(s.w)*s.h*4);GlobalUnlock(mem);
    bool ok=false;
    if(OpenClipboard(owner)){if(EmptyClipboard())ok=SetClipboardData(CF_DIBV5,mem)!=nullptr;CloseClipboard();}
    if(!ok)GlobalFree(mem);return ok;
}
bool copyingText(){return words&&first>=0&&last>=0&&!changed&&!imageEdit.any();}
bool copyOut(bool imageOnly=false){
    if(imageEdit.any())return copyTransformed();
    if(!imageOnly&&copyingText())return copyWords(screen,words,first,last);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,40+wid(region)*hgt(region)*4);
    if(!mem)return false;
    BYTE* p=(BYTE*)GlobalLock(mem);
    if(!p){GlobalFree(mem);return false;}
    {
        int w=wid(region),h=hgt(region);
        *(BITMAPINFOHEADER*)p={40,w,h,1,32,BI_RGB};GdiFlush();
        for(int y=0;y<h;y++)CopyMemory(p+40+(h-1-y)*w*4,frame.pixels+(region.top+y)*frame.w+region.left,w*4);
    }
    GlobalUnlock(mem);
    bool ok=false;
    if(OpenClipboard(screen)){if(EmptyClipboard())ok=SetClipboardData(CF_DIB,mem)!=nullptr;CloseClipboard();}
    if(!ok)GlobalFree(mem);return ok;
}

struct SaveTask{Surface pixels;WCHAR path[kMax];bool replace,alpha=false,ensureDir=false;int stride=0;ImageOptions options{};bool scroll=false;volatile LONG* progress=nullptr;};
#include "ScrollPng.h"
void borrowCrop(SaveTask& t,Surface& source,RECT r){
    // The editor holds the frozen DIB and rejects edits/close until Saved.
    t.pixels.w=wid(r);t.pixels.h=hgt(r);t.stride=source.w*4;
    t.pixels.pixels=source.pixels+source.w*r.top+r.left;
}
bool writePng(SaveTask* t){
    if(t->scroll)return ScrollPng::save(*t);
    if(t->ensureDir){
        WCHAR dir[kMax];StringCchCopyW(dir,kMax,t->path);
        auto slash=wcsrchr(dir,L'\\');if(!slash)return false;
        *slash=0;
        if(!isDir(dir)){
            int result=SHCreateDirectoryExW(nullptr,dir,nullptr);
            if(result!=ERROR_SUCCESS&&result!=ERROR_ALREADY_EXISTS)return false;
        }
    }
    if(t->options.any()){
        auto& s=t->pixels;
        SaveTask rotated{};rotated.replace=t->replace;StringCchCopyW(rotated.path,kMax,t->path);
        bool odd=t->options.turns%2;
        if(!rotated.pixels.create(odd?s.h:s.w,odd?s.w:s.h))return false;
        transformPixels(s.pixels,t->stride?t->stride/4:s.w,s.w,s.h,t->options,rotated.pixels.pixels);
        rotated.alpha=true;
        bool ok=writePng(&rotated);rotated.pixels.clear();return ok;
    }
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0,0xf8,0x1e,0xf3,0x2e}};
    WCHAR tmp[kMax];if(FAILED(StringCchPrintfW(tmp,kMax,L"%s.%lu.tmp",t->path,GetCurrentProcessId())))return false;
    HANDLE file=CreateFileW(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    CloseHandle(file);
    auto& s=t->pixels;Bitmap b(s.w,s.h,t->stride?t->stride:s.w*4,t->alpha?PixelFormat32bppARGB:PixelFormat32bppRGB,(BYTE*)s.pixels);
    bool ok=b.Save(tmp,&png,nullptr)==Ok&&MoveFileExW(tmp,t->path,MOVEFILE_WRITE_THROUGH|(t->replace?MOVEFILE_REPLACE_EXISTING:0));
    if(!ok)DeleteFileW(tmp);return ok;
}
DWORD WINAPI saveThread(LPVOID p){
    auto t=(SaveTask*)p;bool ok=writePng(t);t->pixels.clear();delete t;
    PostMessageW(host,Saved,ok,0);return 0;
}
SaveTask* chooseFile(HWND owner){
    SYSTEMTIME d;GetLocalTime(&d);WCHAR name[100];
    StringCchPrintfW(name,100,L"fdSnap-%04d%02d%02d-%02d%02d%02d-%03d.png",d.wYear,d.wMonth,d.wDay,d.wHour,d.wMinute,d.wSecond,d.wMilliseconds);
    auto t=new SaveTask{};t->replace=ask;
    if(ask){
        StringCchCopyW(t->path,kMax,name);
        OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=owner;o.lpstrFile=t->path;o.nMaxFile=kMax;
        o.lpstrFilter=L"PNG 图片\0*.png\0";o.lpstrDefExt=L"png";o.lpstrInitialDir=folder;
        o.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT;
        if(!GetSaveFileNameW(&o)){
            DWORD err=CommDlgExtendedError();delete t;
            if(err)say(owner,L"无法打开保存窗口，图片尚未保存。");
            return nullptr;
        }
    }else{
        // Directory checks can involve a network share. Do this on the encoder thread.
        t->ensureDir=true;
        if(!fitsSaveFolder(folder)||FAILED(StringCchPrintfW(t->path,kMax,L"%s\\%s",folder,name))){
            delete t;say(owner,L"保存路径无效或过长，请在设置中更改保存位置。");return nullptr;
        }
    }
    return t;
}
int pendingExports=0;
extern bool recording;
namespace ExportStatus {void begin(LPCWSTR);}
constexpr UINT exported=WM_APP+31;
DWORD WINAPI exportStill(LPVOID data){
    auto t=(SaveTask*)data;
    bool ok=writePng(t);t->pixels.clear();delete t;
    PostMessageW(host,exported,ok,0);return 0;
}
bool saveStill(HWND owner,Surface& image){
    if(pendingExports||saving||recording){say(owner,L"正在录制或保存，请稍后重试。");return false;}
    Surface view;
    if(!view.take(image,image.bounds())){view.clear();return false;}
    GdiFlush();auto t=chooseFile(owner);if(!t){view.clear();return false;}
    t->pixels=view;view={};
    GdiFlush();t->alpha=true;
    HANDLE job=CreateThread(nullptr,0,exportStill,t,0,nullptr);
    if(!job){t->pixels.clear();delete t;return false;}
    pendingExports++;CloseHandle(job);ExportStatus::begin(L"正在保存图片");return true;
}
void save(){
    if(saving||pendingExports)return;
    auto t=chooseFile(screen);if(!t)return;
    if(!frame.dc||!selected){delete t;return;}
    GdiFlush();borrowCrop(*t,frame,region);t->options=imageEdit;saving=true;
    HANDLE h=CreateThread(nullptr,0,saveThread,t,0,nullptr);
    if(h){
        CloseHandle(h);
        // Keep the frozen source alive for retry, without blocking the desktop.
        ShowWindow(screen,SW_HIDE);ExportStatus::begin(L"正在保存截图");
    }else{saving=false;t->pixels.clear();delete t;say(screen,L"无法启动保存任务。");}
}
#include "InkStroke.h"
// Privacy tools have a hard, opaque edge, independent of decorative ink.
RECT maskStroke(Surface& dst,RECT clip,POINT from,POINT to,BrushMask* fill=nullptr,const Surface* original=nullptr,
                int width=0,U color=0xffffffff,const Surface* sample=nullptr){
    if(!width)width=diam;
    if(!sample)sample=&history;
    int rad=width/2+1;
    RECT bounds=between(from,to);InflateRect(&bounds,rad+2,rad+2);
    RECT area{};if(!IntersectRect(&area,&bounds,&clip))return {};
    {
        GdiFlush();
        const U solid=color==0xffffffff?Ink::solid():color;
        int vx=to.x-from.x,vy=to.y-from.y;
        double len=fmax(1.,double(vx)*vx+double(vy)*vy);
        bool tiled=fill&&fill->cache&&sample->pixels&&sample->w==wid(clip)&&sample->h==hgt(clip);
        // Bound the active column span to avoid evicting tiles before the
        // following scanline on a long horizontal stroke.
        int step=tiled?BrushMask::side:wid(clip);
        for(int col=(area.left-clip.left)/step*step;col<area.right-clip.left;col+=step){
            int start=hi(area.left,clip.left+col),end=lo(area.right,clip.left+col+step);
            const BrushMask::Tile* tile=nullptr;
            for(int y=area.top;y<area.bottom;y++){
                int a=start,b=end;
                if(vy){
                    double mid=from.x+double(y-from.y)*vx/vy,span=rad*(1+fabs(double(vx)/vy))+1;
                    if(mid+span+1<a||mid-span>b)continue;
                    a=hi(a,int(fmin(double(b),fmax(double(a),mid-span))));
                    b=lo(b,int(fmax(double(a),fmin(double(b),mid+span+1))));
                }
                for(int x=a;x<b;x++){
                    double dx=x-from.x,dy=y-from.y;
                    double t=fmin(1.,fmax(0.,(dx*vx+dy*vy)/len));
                    if((dx-t*vx)*(dx-t*vx)+(dy-t*vy)*(dy-t*vy)>rad*rad)continue;
                    U color=solid;
                    if(tiled){
                        int v=y-clip.top;
                        if(!tile||v>=tile->top+step)tile=&fill->tile(*sample,col,v/step*step);
                        color=tile->data[(v-tile->top)*step+(x-clip.left-col)];
                    }
                    dst.pixels[y*dst.w+x]=color;
                }
            }
        }
    }
    if(original){
        GdiFlush();
        for(int y=area.top;y<area.bottom;y++)for(int x=area.left;x<area.right;x++){
            int i=y*dst.w+x;U a=original->pixels[i]&0xff000000;
            dst.pixels[i]=a?(dst.pixels[i]&0xffffff)|a:0;
        }
    }
    return area;
}
bool motion();
namespace Popup {int dpiAt(POINT,HWND);int show(HMENU,UINT,int,int,HWND,const Surface* pin=nullptr);}
#include "Pins.h"
BOOL CALLBACK enumTarget(HWND window,LPARAM){
    if(!IsWindowVisible(window)||IsIconic(window)||window==GetShellWindow()||window==screen||window==host||numTargets>=512)return TRUE;
    WCHAR cls[80]{};GetClassNameW(window,cls,80);
    if(!lstrcmpW(cls,L"WorkerW")||!lstrcmpW(cls,L"Progman"))return TRUE;
    int cloaked=0;DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof cloaked);
    if(cloaked||GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TRANSPARENT)return TRUE;
    RECT b,t;if(FAILED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&b,sizeof b))&&!GetWindowRect(window,&b))return TRUE;
    OffsetRect(&b,-originX,-originY);RECT bounds=frame.bounds();
    if(IntersectRect(&t,&b,&bounds)&&wid(t)>18&&hgt(t)>18){owners[numTargets]=window;targets[numTargets++]=t;}
    return TRUE;
}
bool bypassSnap(){
    // Only sample the configured gesture during a preview. A queued
    // GetKeyState can still report Alt after activation moved to this window.
    UINT vk=Keys::items[Keys::Bypass].value;
    if(!testing)bypassPressed=vk&&(GetAsyncKeyState(int(vk))&0x8000)!=0;
    if(!bypassPressed)shortcutHeld=false;
    return bypassPressed&&!shortcutHeld;
}
RECT target(POINT p,int steps=0){
    auto& path=pathUnderMouse;
    if(!snap||bypassSnap()){path={};return {};}
    bool reuse=path.retains(p);
    bool sameLine=path.line>=0&&PtInRect(path.level+path.line,p);
    if(reuse&&path.frozen&&!steps)return path.level[path.at];
    if(!path.frozen&&sameLine&&!windowsOnly&&!steps){
        path.anchor=p;return path.level[path.at];
    }
    if(!reuse||(!path.frozen&&!sameLine)){
        int partial=reuse?path.delta:0;path={};path.anchor=p;path.delta=partial;
        for(int i=0;i<numTargets;i++)if(PtInRect(targets+i,p)){
            if(windowsOnly&&!steps)path.add(targets[i]);
            else{
                RECT surface=elementAt(owners[i],p,targets[i],&path);
                TextSnap::append(path,p,surface);
            }
            break;
        }
        // Shell surfaces and some custom hosts have no eligible HWND.
        // Probe only the frozen monitor under the pointer, never the gap
        // between displays. Empty wallpaper must stay dim.
        bool visualOnly=!path.count;
        if(visualOnly){
            if(windowsOnly||!frame.pixels)return {};
            RECT monitor=displayFor(p).area,bounds=frame.bounds(),clip{};
            if(!IntersectRect(&clip,&monitor,&bounds)||!PtInRect(&clip,p))return {};
            RECT surface=elementAt(nullptr,p,clip,&path);
            TextSnap::append(path,p,surface);
            if(path.count<2){path={};return {};}
        }
        path.at=windowsOnly?0:path.count-1;
        if(!windowsOnly&&path.paragraph>=0)path.at=path.paragraph;
        else if(!windowsOnly&&path.compact&&path.at>0)path.at--;
        else if(!visualOnly&&!windowsOnly&&!explicitScope&&path.at&&path.line<0){
            // A full-height document host should not steal the surrounding
            // window. Smaller targets inside it still win automatically.
            RECT outer=path.level[0],inner=path.level[path.at];
            if(int64_t(wid(inner))*hgt(inner)*2>=int64_t(wid(outer))*hgt(outer))path.at=0;
        }
    }
    if(steps){
        path.at=limit(path.at-steps,0,path.count-1);
        path.frozen=true;
    }
    return path.level[path.at];
}
void refreshOutline(HWND w,RECT a);
void updatePreview(HWND w,POINT p,int steps=0){
    if(selected||fullMode||dragKind||!frame.dc)return;
    borderDpi=displayFor(p).dpi;
    RECT next=target(p,steps);
    if(EqualRect(&next,&region))return;
    refreshOutline(w,region);region=next;refreshOutline(w,region);
}
void initialPreview(HWND w,POINT cursor){
    if(!snap||selected||dragKind||fullMode||!frame.dc)return;
    pointerPx=cursor;
    updatePreview(w,cursor);
    // Do not wait on mouse input or an idle timer for the first outline.
    if(!testing&&!IsRectEmpty(&region))UpdateWindow(w);
}
int buttonWidth=40,savedButtonWidth=40;
int toolDpi=96,savedToolDpi=96,grip=24;
int toolPx(int dip){return MulDiv(dip,toolDpi,96);}
int toolDip(int px){return MulDiv(px,96,toolDpi);}
void measureBar(Display display){
    // The same scale controls layout, drawing and mouse hit testing. Retain
    // room to open the largest panel on at least one side of the bar.
    int fit=lo(wid(display.area)*96/360,hgt(display.area)*96/440);
    toolDpi=limit(lo(display.dpi,fit),96,192);
    grip=toolPx(24);
    buttonWidth=lo(toolPx(42),hi(16,(wid(display.area)-toolPx(24)-grip)/Count));
}
bool onGrip(POINT p){return selected&&PtInRect(&bar,p)&&p.x>=bar.right-grip;}
int buttonAt(POINT p){return selected&&PtInRect(&bar,p)&&!onGrip(p)?limit((p.x-bar.left-toolPx(5))/buttonWidth,0,Count-1):-1;}
void getBar(){
    auto d=displayFor(pointerPx,region);borderDpi=d.dpi;
    RECT a=d.area,local{};if(!IntersectRect(&local,&region,&a))local=a;
    measureBar(d);
    int w=Count*buttonWidth+toolPx(10)+grip,h=buttonWidth+toolPx(8);
    int x=limit((local.left+local.right-w)/2,a.left+6,a.right-w-6);
    int y=local.bottom+12;if(y+h>a.bottom-6)y=local.top-h-12;
    if(y<a.top+6)y=hi(a.top+6,a.bottom-h-8);
    bar={x,y,x+w,y+h};
}
U blend(U a,U b,int t){
    int f=256-t;
    return ((((a&0xff00ff)*f+(b&0xff00ff)*t)>>8)&0xff00ff)|((((a&0x00ff00)*f+(b&0x00ff00)*t)>>8)&0x00ff00);
}
U average(int l,int t,int r,int b,const Surface& src){
    int red=0,green=0,blue=0,n=0;
    for(int y=hi(t,0);y<lo(src.h,b);y++)for(int x=hi(l,0);x<lo(src.w,r);x++){
        U v=(&src==&frame&&draftImage.pixels)?displayedPixel(x,y):src.pixels[y*src.w+x];red+=(v>>16)&255;green+=(v>>8)&255;blue+=v&255;n++;
    }
    return n?((red/n)<<16)|((green/n)<<8)|(blue/n):0;
}
// One low-resolution local sample grid per settled selection, no timer-driven animation.
bool night=false,panelNight=false;
Surface panel;RECT pane{};
#include "Liquid.h"
#include "Optics.h"
#include "TypeLayer.h"
#include "PinText.h"
#include "Popup.h"
#include "Notice.h"
#include "Selection.h"
#include "Marks.h"
#include "MenuSurface.h"
void lens(){getBar();material(strip,bar,night,false);}
void hidePanel(){
    if(panel.dc){panel.clear();if(screen)redrawPart(pane);}
    if(tool==Record||tool==Adjust){tool=Move;if(screen)redrawPart(bar);}
    sliding=hotChoice=0;opening=1;closingAt=0;panelMotion={};
}
void dismissPanel(){
    if(!panel.dc||!motion()||opening<=0||closingAt){hidePanel();return;}
    if(!testing&&!SetTimer(screen,7,15,nullptr)){hidePanel();return;}
    closingAt=opticsNow();closingFrom=opening;
    sliding=hotChoice=0;
}
int panelAnchor(){return bar.left+toolPx(5)+tool*buttonWidth+buttonWidth/2;}
bool showPanel(){
    RECT a=displayFor({bar.left,bar.top}).area;
    if(tool==Move||wid(a)<360||hgt(a)<390||(tool!=Record&&tool!=Adjust&&
       MenuStyle::needsSystemUI()))return false;
    int center=panelAnchor(),width=toolPx(346),gap=toolPx(6);
    int x=wid(bar)>=width?limit(center-width/2,bar.left,bar.right-width):center-width/2;
    x=limit(x,a.left+5,a.right-width-5);
    int h=tool==ShapeTool?164:tool==Mask?146:tool==Record?184:tool==Adjust?126:tool==TextTool?111:90;
    h=toolPx(h);
    const int above=bar.top-gap-h,below=bar.bottom+gap;
    bool fitsAbove=above>=a.top+4,fitsBelow=below+h<=a.bottom-4;
    if(!fitsAbove&&!fitsBelow)return false;
    // Keep the panel on the outside of the selection whenever there is room.
    int y=fitsAbove&&(!fitsBelow||bar.bottom<=region.top)?above:below;
    // If the panel folds back into the selection, keep the edge under
    // the cursor free for the next resize, even on a short display.
    if(!manualBar&&!barMoving){
        int space=toolPx(12);
        if(bar.top>=region.bottom&&y==above&&y+h>region.bottom-space)
            y=hi(a.top+4,region.bottom-space-h);
        if(bar.bottom<=region.top&&y==below&&y<region.top+space)
            y=lo(a.bottom-4-h,region.top+space);
    }
    pane={x,y,x+width,y+h};material(panel,pane,panelNight,true);
    if(panel.dc&&screen&&!barMoving&&motion()&&(testing||SetTimer(screen,7,15,nullptr))){openedAt=opticsNow();opening=0;}
    return panel.dc!=nullptr;
}
void moveBar(POINT pt,bool restore=false){
    RECT prior=bar,oldPane=pane;
    bool open=panel.dc!=nullptr;
    auto display=displayFor(pt);
    auto area=display.area;
    if(restore){bar=barBefore;buttonWidth=savedButtonWidth;toolDpi=savedToolDpi;grip=toolPx(24);}
    else{
        measureBar(display);
        int w=Count*buttonWidth+toolPx(10)+grip,h=buttonWidth+toolPx(8);
        int x=limit(pt.x-MulDiv(grabAt.x,w,wid(barBefore)),area.left+4,hi(area.left+4,area.right-w-4));
        int y=limit(pt.y-MulDiv(grabAt.y,h,hgt(barBefore)),area.top+4,hi(area.top+4,area.bottom-h-4));
        bar={x,y,x+w,y+h};
    }
    panVelocity=barMoving?.52f*panVelocity+.48f*tanhf(float(bar.left-prior.left)*.085f):0;
    panLift=barMoving?.52f*panLift+.48f*tanhf(float(bar.top-prior.top)*.085f):0;
    material(strip,bar,night,false);
    if(open){
        if(!showPanel())hidePanel();opening=1;
        redrawPart(oldPane);if(panel.dc)redrawPart(pane);
    }
    if(pendingFormula||workerBusy==2||(words&&words->formula))InvalidateRect(screen,nullptr,FALSE);
    else{redrawPart(prior);redrawPart(bar);}
}
int pointX=0;
int choiceGroup(int cmd){
    if(cmd>=10&&cmd<=13)return 10;
    if(cmd>=70&&cmd<=73)return 70;
    if(cmd>=74&&cmd<=76)return 74;
    if(cmd>=78&&cmd<=79)return 78;
    if(cmd>=81&&cmd<=84)return 81;
    if(cmd>=90&&cmd<=99)return 90;
    if(cmd>=100&&cmd<=105)return 100;
    return 0;
}
// The mask command IDs follow the persistent format, not the on-screen order.
int panelIndex(int cmd){
    if(cmd>=10&&cmd<=13){constexpr int index[]={0,2,3,1};return index[cmd-10];}
    return cmd-choiceGroup(cmd);
}
int currentIndex(int group){
    if(group==10)return style==4?0:panelIndex(style+10);
    if(group==70)return gifMode?lo(rate,2):rate;
    if(group==74)return quality;
    return int(gifMode);
}
int panelStep(int group){return group==10||group==81?82:group==78?76:group==74||gifMode?87:65;}
int panelMax(int group){return group==10||group==81?3:group==78?1:group==74||gifMode?2:3;}
void insetTrack(HDC dc,int x,int y,int w,int h,bool dark,int alpha=28,int localDpi=0){
    Graphics g(dc);
    if(localDpi)g.ScaleTransform(localDpi/96.f,localDpi/96.f);
    else menuSpace(g);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath path;int d=lo(h-1,38);
    path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
    path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);path.CloseFigure();
    SolidBrush ink(Theme::paint(dark?Theme::ink(0xf5f6ff,true):Theme::primary(0x21222b),alpha));
    g.FillPath(&ink,&path);
    Pen edge(dark?Color(20,255,255,255):Color(10,34,35,44),1.f);g.DrawPath(&edge,&path);
}
int panelControl(POINT pt,HDC dc=nullptr){
    if(!panel.dc||(!dc&&(closingAt||!PtInRect(&pane,pt))))return 0;
    if(dc&&opening<=0)return 0;
    MenuReveal reveal;
    Liquid::Flow refraction;
    bool dark=panelNight;
    constexpr int x=0,y=0;
    float scale=toolDpi/96.f;
    pt={toolDip(pt.x-pane.left),toolDip(pt.y-pane.top)};
    auto absX=[&](float u){return pane.left+u*scale;};
    auto absY=[&](float v){return pane.top+v*scale;};
    if(dc&&!reveal.draw(dc,panelAnchor()))return 0;
    if(dc){
        if(tool==ShapeTool){
            Graphics g(dc);menuSpace(g);Pen divider(dark?Color(38,255,255,255):Color(34,40,42,51),1.f);
            g.DrawLine(&divider,x+19,y+81,x+327,y+81);
        }
        if(tool==Mask)insetTrack(dc,x+7,y+6,332,39,dark);
        if(tool==Record){
            insetTrack(dc,x+72,y+7,265,37,dark,28);
            insetTrack(dc,x+72,y+51,265,37,dark,28);
            insetTrack(dc,x+182,y+95,154,36,dark,28);
        }
        if(tool==Adjust)insetTrack(dc,x+7,y+43,332,39,dark);
    }
    auto hit=[&](RECT r){return PtInRect(&r,pt)!=FALSE;};
    int state=0;
    if(dc){state=SaveDC(dc);SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);}
    auto text=[&](RECT a,LPCWSTR title,bool chosen,int cmd=0){
        if(!dc)return;
        int group=choiceGroup(cmd);
        bool tracked=group&&panelMotion.track==group;
        // Rotation is momentary. The two flips are independent toggles.
        // Keep their state separate from the single travelling contact.
        bool action=group==81;
        if(tracked&&!action)chosen=panelIndex(cmd)==currentIndex(group);
        bool live=tracked&&!action?chosen:cmd&&panelMotion.choice==cmd;
        bool pressed=live&&panelMotion.down;
        if(cmd==85){
            // Reset is momentary, so it has no selected plate.
            float strength=live?panelMotion.force:0;
            if(pressed||strength>0){
                if(transparent)refraction.follow(absX((a.left+a.right)*.5f),absY((a.top+a.bottom)*.5f),
                    wid(a)*scale,hgt(a)*scale,scale,strength,panelMotion.velocity);
                if(pressed)OffsetRect(&a,0,1);
            }
            menuLabel(a,title,MenuStyle::font,MenuStyle::text(dark),pressed,DT_CENTER);return;
        }
        if(chosen||pressed||live){
            int l=a.left,t=a.top,w=wid(a),h=hgt(a);
            float p=live?panelMotion.force:0;
            float flow=panelMotion.velocity;
            if(tracked&&live){
                auto now=opticsNow();
                float v=Liquid::greater(0,Liquid::lesser(float(panelMax(group)),panelMotion.index(now)));
                l+=int(roundf((v-panelIndex(cmd))*panelStep(group)));
                if(!panelMotion.dragging)flow=tanhf(panelMotion.travel.sample(now,true)*58);
            }else if(pressed&&group){
                int left=group==70?75:group==74?75:group==78?185:9;
                int right=(group==70||group==74)?334:group==78?333:337;
                l=limit(toolDip(pointX-pane.left)-w/2,x+left,x+right-w);
                if(group==90)t=limit(toolDip(panelMotion.contactY-pane.top)-h/2,y+9,y+45);
            }
            float cx=l+w*.5f,cy=t+h*.5f;
            float height=h+6*p,width=w+(9+6*fabsf(flow))*p;
            float visibility=1;
            if(action&&live&&!pressed&&!chosen)
                visibility=1-Liquid::smooth(Liquid::unit((opticsNow()-panelMotion.start)/205.f));
            if(transparent){
                Liquid::lens(dc,absX(cx),absY(cy),width*scale,height*scale,height*.5f*scale,scale,dark?Liquid::Dark:Liquid::Segment,p,flow,0,visibility);
                refraction.follow(absX(cx),absY(cy),width*scale,height*scale,scale,p,flow);
            }else{
                Graphics flat(dc);menuSpace(flat);flat.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath shape;float size=float(h-1);
                shape.AddArc(float(l),float(t),size,size,90.f,180.f);
                shape.AddArc(float(l+w-h),float(t),size,size,-90.f,180.f);shape.CloseFigure();
                SolidBrush fill(Theme::paint(Theme::tint(pressed?0xeeeef1:0xffffff,36),int(255*visibility+.5f)));flat.FillPath(&fill,&shape);
            }
        }
        if(cmd>=90&&cmd<100){
            shapeSymbol(dc,cmd-90,a.left+14,(a.top+a.bottom)/2,dark);
            a.left+=19;
            U glyphColor=MenuStyle::text(dark);
            menuLabel(a,title,MenuStyle::font,chosen?Theme::ink(glyphColor,dark):glyphColor,chosen&&!hotChoice,DT_CENTER);
            return;
        }
        const bool hint=!cmd&&tool==Mask&&a.top>=y+116;
        const bool detail=!cmd&&(hint||a.left>=x+275||wid(a)>150);
        U color=detail?MenuStyle::muted(dark):MenuStyle::text(dark);
        menuLabel(a,title,MenuStyle::font,chosen?Theme::ink(color,dark):color,chosen&&(tracked||!hotChoice),DT_CENTER);
    };
    int id=-1;
    auto cell=[&](int row,int col,int cmd,LPCWSTR title,bool active,bool wide){
        int l=x+(wide?9:75)+col*(wide?82:87),t=y+9+row*37;
        if(!wide)t=y+53;
        RECT a={l,t,l+(wide?80:83),t+33};
        int group=choiceGroup(cmd);
        text(a,title,group&&group!=81&&group==choiceGroup(hotChoice)?cmd==hotChoice:active,cmd);
        // Adjacent controls share one continuous hit area. Only the
        // visual capsules have spacing between them.
        if(group==81||group==10){
            InflateRect(&a,1,3);
            if(col==0)a.left=7;
            if(col==3)a.right=339;
        }
        if(group==74)InflateRect(&a,2,2);
        if(PtInRect(&a,pt))id=cmd;
    };
    auto sizes=[&](int row,LPCWSTR title,int cmd,int value,int min,int max){
        int t=y+10+row*37;
        text({x+6,t,x+69,t+33},title,false);
        RECT track={x+68,t,x+280,t+33};
        if(hit(track))id=cmd;
        if(dc){
            int l=x+80,r=x+269,cy=t+16,m=l+MulDiv(value-min,r-l,max-min);
            {
            Graphics g(dc);menuSpace(g);g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen line(dark?Color(65,255,255,255):Color(74,36,37,48),4);
            line.SetStartCap(LineCapRound);line.SetEndCap(LineCapRound);g.DrawLine(&line,l,cy,r,cy);
            Pen ink(Theme::paint(Theme::ink(dark?0xf8f9fb:0x292930,dark),dark?220:215),4);
            ink.SetStartCap(LineCapRound);ink.SetEndCap(LineCapRound);g.DrawLine(&ink,l,cy,m,cy);
            }
            float p=panelMotion.thumb==cmd?panelMotion.force:0;
            if(transparent){
                float h=14+9*p,w=22+(11+4*fabsf(panelMotion.velocity))*p;
                Liquid::lens(dc,absX(m),absY(cy),w*scale,h*scale,h*scale/2,scale,Liquid::Thumb,p,panelMotion.velocity);
                refraction.follow(absX(m),absY(cy),w*scale,h*scale,scale,p,panelMotion.velocity);
            }else{
                Graphics g(dc);menuSpace(g);g.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath path;path.AddArc(m-11,cy-7,14,14,90,180);path.AddArc(m-3,cy-7,14,14,270,180);path.CloseFigure();
                SolidBrush fill(Color(255,255,255,255));Pen rim(Color(68,22,33,56),1.f);
                g.FillPath(&fill,&path);g.DrawPath(&rim,&path);
            }
        }
        WCHAR valueText[22];StringCchPrintfW(valueText,22,L"%d px",value);
        text({x+277,t,x+342,t+33},valueText,false);
    };
    auto palette=[&](int row){
        for(int i=0;i<6;i++){
            int cx=x+28+48*i,cy=y+row;RECT target{cx-24,cy-17,cx+24,cy+17};
            if(hit(target))id=100+i;
            if(dc){
                Graphics g(dc);menuSpace(g);g.SetSmoothingMode(SmoothingModeAntiAlias);
                SolidBrush tone(Color(0xff000000u|Ink::atWell(i,tool==Mask)));
                g.FillEllipse(&tone,cx-9,cy-9,18,18);
                Pen edge(dark?Color(119,255,255,255):Color(65,42,44,48));g.DrawEllipse(&edge,cx-9,cy-9,18,18);
            }
        }
        if(dc){
            bool live=panelMotion.choice>=100&&panelMotion.choice<=105;
            int checked=Marks::checkedColor();
            if(live){
                float force=panelMotion.force;
                float target=28+48*(hotChoice?panelMotion.choice-100:hi(0,checked));
                float contact=limit(toolDip(pointX-pane.left),28,268);
                float cx=target+(contact-target)*(hotChoice?1.f:force);
                if(transparent&&force>0){
                    float w=(28+12*force)*scale,h=(27+7*force)*scale;
                    Liquid::lens(dc,absX(cx),absY(row),w,h,h*.5f,scale,Liquid::Clear,force,panelMotion.velocity);
                }else if(!transparent&&hotChoice){
                    Graphics g(dc);menuSpace(g);g.SetSmoothingMode(SmoothingModeAntiAlias);
                    Pen edge(Color(205,255,255,255),2.f);
                    g.DrawEllipse(&edge,cx-12.f,float(row-12),24.f,24.f);
                }
            }
            if(checked>=0){
                Graphics g(dc);menuSpace(g);g.SetSmoothingMode(SmoothingModeAntiAlias);
                Theme::check(g,Ink::atWell(checked,tool==Mask),28.f+48*checked,float(row),.85f);
            }
        }
        RECT wheel{296,row-19,338,row+19};
        if(hit(wheel))id=106;
        if(dc)Ink::rainbow(dc,int(absX(317)),int(absY(row)),toolPx(hotChoice==106?10:12),tool==Mask);
    };
    if(tool==ShapeTool){
        for(int i=0;i<Marks::Types;i++){
            int l=x+9+i%5*66,t=y+9+i/5*36;RECT r{l,t,l+64,t+32};
            text(r,Marks::titles[i],hotChoice>=90&&hotChoice<100?hotChoice==90+i:(Marks::focused()&&Marks::items[Marks::focus].kind<Marks::Types?Marks::items[Marks::focus].kind:Marks::type)==i,90+i);
            InflateRect(&r,1,2);if(hit(r))id=90+i;
        }
        sizes(2,L"线宽",63,Marks::widthFor(63,thickness),1,16);
        palette(136);
    }else if(tool==Adjust){
        sizes(0,L"圆角",65,imageEdit.radius,0,radiusLimit());
        cell(1,0,81,L"左转 90°",false,true);cell(1,1,82,L"右转 90°",false,true);
        cell(1,2,83,L"水平翻转",imageEdit.mirrorX,true);cell(1,3,84,L"垂直翻转",imageEdit.mirrorY,true);
        WCHAR size[64];bool odd=imageEdit.turns%2;
        StringCchPrintfW(size,64,L"输出尺寸   %d × %d px",odd?hgt(region):wid(region),odd?wid(region):hgt(region));
        text({x+9,y+83,x+248,y+116},size,false);
        cell(2,3,85,L"重置",false,true);
    }else if(tool==Record){
        text({x+6,y+9,x+72,y+42},L"帧率",false);
        // Keep the MP4 preference intact when switching to a lower-cap format.
        int effectiveRate=gifMode?lo(rate,2):rate;
        for(int i=0;i<(gifMode?3:4);i++){
            int l=x+75+(gifMode?87:65)*i;RECT a={l,y+10,l+(gifMode?84:62),y+41};
            WCHAR fps[20];StringCchPrintfW(fps,20,L"%d",fpsList[i]);
            text(a,fps,hotChoice>=70&&hotChoice<=73?hotChoice==70+i:i==effectiveRate,70+i);
            a.left--;a.right+=2;a.top-=3;a.bottom+=3;
            if(hit(a))id=70+i;
        }
        text({x+6,y+53,x+72,y+86},L"清晰度",false);
        cell(1,0,74,L"720p",!quality,false);cell(1,1,75,L"1080p",quality==1,false);cell(1,2,76,L"原尺寸",quality==2,false);
        int w,h;videoSize(region,quality,w,h,gifMode);
        WCHAR desc[80];StringCchPrintfW(desc,80,L"%d × %d · %d fps",w,h,gifMode?lo(fpsList[rate],30):fpsList[rate]);
        text({x+5,y+97,x+181,y+128},desc,false);
        RECT mp{ x+185,y+98,x+257,y+128 },gif{ x+261,y+98,x+333,y+128 };
        text(mp,L"MP4",choiceGroup(hotChoice)==78?hotChoice==78:!gifMode,78);text(gif,L"GIF",choiceGroup(hotChoice)==78?hotChoice==79:gifMode,79);
        InflateRect(&mp,2,3);InflateRect(&gif,2,3);
        if(hit(mp))id=78;if(hit(gif))id=79;
        RECT go={x+12,y+139,x+334,y+175};if(dc&&hotChoice==77)InflateRect(&go,-4,-2);
        if(dc){
            float pressure=panelMotion.choice==77?panelMotion.force:0;
            if(transparent){
                Liquid::lens(dc,absX(173),absY(157),322*scale,36*scale,18*scale,scale,Liquid::Primary,pressure);
                refraction.follow(absX(173),absY(157),322*scale,36*scale,scale,pressure);
            }else insetTrack(dc,x+12,y+139,322,36,false,248);
            WCHAR caption[144]=L"开始录制";
            if(Keys::items[Keys::Stop].value)
                StringCchPrintfW(caption,144,L"开始录制    ·    %s 停止",Keys::Label(Keys::Stop).text);
            menuLabel(go,caption,14,0xffffff,true,DT_CENTER);
        }if(hit(go))id=77;
    }else     if(tool==Mask){
        int maskMode=Marks::focused()&&Marks::items[Marks::focus].kind==Marks::Cover?Marks::items[Marks::focus].mode:style;
        bool custom=maskMode==4||(Ink::owner==screen&&Ink::covering);
        cell(0,0,10,custom?L"自定遮盖":L"深色遮盖",maskMode==0||custom,true);
        cell(0,1,13,L"浅色遮盖",!custom&&maskMode==3,true);
        cell(0,2,11,L"像素化",!custom&&maskMode==1,true);cell(0,3,12,L"模糊",!custom&&maskMode==2,true);
        sizes(1,L"笔刷",61,Marks::widthFor(61,diam),6,160);
        if(!custom&&(maskMode==1||maskMode==2)){
            sizes(2,maskMode==2?L"强度":L"颗粒",62,Marks::widthFor(62,grain),4,48);
            text({x+8,y+116,x+296,y+141},L"不适合保密，点色盘切换到实色遮盖",false);
            if(hit({x+296,y+116,x+338,y+143}))id=106;
            if(dc)Ink::rainbow(dc,int(absX(317)),int(absY(128)),toolPx(hotChoice==106?10:11),true);
        }else{
            palette(98);
            if(dc)menuLabel({9,116,337,140},L"实色遮盖 · 请涂满敏感内容",12,dark?0xe7e7ec:0x40444c,false,DT_CENTER);
        }
    }else{
        if(tool==PenTool)sizes(0,L"线宽",63,Marks::widthFor(63,thickness),1,16);
        else sizes(0,L"字号",64,Marks::widthFor(64,txtSize),12,96);
        palette(63);
        if(dc&&tool==TextTool){
            WCHAR help[200];
            if(!editor)StringCchCopyW(help,200,L"点空白处添加文字，点已有标注改字");
            else StringCchPrintfW(help,200,L"%s 换行    %s 完成    拖动边框移动",
                Keys::Label(Keys::NewLine).text,Keys::Label(Keys::Finish).text);
            menuLabel({9,81,337,104},help,12,dark?0xe7e7ec:0x40444c,false,DT_CENTER);
        }
    }
    if(dc){
        bool overInk=panelMotion.choice>0&&panelMotion.choice<100&&panelMotion.choice!=77;
        if(!overInk)refraction.apply(dc);
        typeLayer.flush(dc,pane);
        if(overInk)refraction.apply(dc,true);
        RestoreDC(dc,state);reveal.finish();
    }
    return id;
}
float heldAt=0,heldLean=0;
bool selectTool(int index){return index>=Move&&index<=TextTool;}
void drawToolbar(HDC dc){
    if(!strip.dc)return;
    Liquid::Flow refraction;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    int x0=bar.left,y0=bar.top;
    float k=toolDpi/96.f;
    drawGlass(g,strip,x0,y0);g.SetPixelOffsetMode(PixelOffsetModeHalf);
    bool tracking=selectTool(held);
    float selectedX=x0+toolPx(5)+((tracking?heldAt:panelMotion.position(opticsNow()))+.5f)*buttonWidth;
    float size=buttonWidth-6*k;
    bool transientTool=!tracking&&(tool==Adjust||tool==Record);
    if(transientTool){
        // A panel launcher is not a persistent drawing tool. Emphasize
        // its symbol without leaving a white disc on the toolbar.
        float dot=1.45f*k;
        SolidBrush active(Theme::paint(Theme::ink(night?0xf6f7fa:0x191d22,night),night?232:217));
        g.FillEllipse(&active,panelAnchor()-dot,y0+hgt(bar)-7*k-dot,dot*2,dot*2);
    }else if(transparent){
        g.Flush(FlushIntentionSync);
        float p=tracking?heldPressure:bounce==tool?Liquid::unit(pressAmount):panelMotion.moveTime?.6f*(1-Liquid::unit((opticsNow()-panelMotion.moveTime)/205.f)):0.f;
        refraction.follow(selectedX,y0+toolPx(4)+buttonWidth*.5f,size+34*p*k,size+18*p*k,k,p,tracking?heldLean:0);
        Liquid::lens(dc,selectedX,y0+toolPx(4)+buttonWidth*.5f,size+34*p*k,size+18*p*k,size,k,night?Liquid::Dark:Liquid::Selection,p,tracking?heldLean:0);
    }else{
        SolidBrush flat(Theme::paint(Theme::tint(0xdee3ea,62)));
        g.FillEllipse(&flat,selectedX-size*.5f,float(y0+toolPx(7)),size,size);
    }
    Liquid::Flow selector=refraction;refraction={};
    ColorMatrix mat={{{0,0,0,0,0},{0,0,0,0,0},{0,0,0,0,0},{0,0,0,1,0},{.97f,.97f,.98f,0,1}}};
    ImageAttributes light;light.SetColorMatrix(&mat);
    for(int i=0;i<Count;i++){
        int x=bar.left+toolPx(5)+i*buttonWidth,y=bar.top+toolPx(4),n=buttonWidth;
        float depth=tracking?heldPressure*Liquid::unit(1-fabsf(heldAt-i)):held==i?heldPressure:bounce==i?pressAmount:0.f;
        if(!tracking&&i!=tool&&(i==hover||depth>0)){
            g.Flush(FlushIntentionSync);
            if(depth>0&&transparent){
                refraction.follow(x+n*.5f,y+n*.5f,n-4*k+6*k*depth,n-4*k+5*k*depth,k,depth,heldLean);
                Liquid::lens(dc,x+n*.5f,y+n*.5f,n-4*k+6*k*depth,n-4*k+5*k*depth,n,k,night?Liquid::Dark:Liquid::Selection,depth,heldLean);
                refraction.apply(dc);refraction={};
            }else MenuStyle::focusLight(dc,x+n*.5f,y+n*.5f,n-toolPx(6),n-toolPx(6),n,night,transparent);
        }
        int sz=lo(toolPx(20),hi(12,n-toolPx(7)))-int(2.5f*depth*k);
        if((i==Undo||i==PinTool)&&n>=34){
            Pen divider(night?Color(52,255,255,255):Color(44,27,28,33),1.f);
            g.DrawLine(&divider,x,y+toolPx(12),x,y+n-toolPx(12));
        }
        if(i==ShapeTool||i==PinTool||i==LongTool){
            Pen line(night?Color(249,249,251):Color(38,42,48),1.55f);
            line.SetLineCap(LineCapRound,LineCapRound,DashCapRound);line.SetLineJoin(LineJoinRound);
            auto prev=g.Save();g.TranslateTransform(x+n*.5f,y+n*.5f);g.ScaleTransform(sz/20.f,sz/20.f);
            if(i==ShapeTool){
                g.DrawRectangle(&line,-8,-8,11,11);g.DrawEllipse(&line,-2,-2,10,10);
            }else if(i==PinTool){
                g.RotateTransform(39);
                Point pts[]={{-5,-8},{5,-8},{3,-6},{3,-1},{6,2},{-6,2},{-3,-1},{-3,-6}};
                g.DrawPolygon(&line,pts,8);g.DrawLine(&line,0,2,0,9);
            }else{
                g.DrawLine(&line,-7,-3,-7,-8);g.DrawLine(&line,-7,-8,7,-8);g.DrawLine(&line,7,-8,7,-3);
                g.DrawLine(&line,-7,3,-7,8);g.DrawLine(&line,-7,8,7,8);g.DrawLine(&line,7,8,7,3);
                g.DrawLine(&line,0,-4,0,4);g.DrawLine(&line,-3,1,0,4);g.DrawLine(&line,0,4,3,1);
            }
            g.Restore(prev);
        }else if(i==Adjust){
            Pen pen(night?Color(248,248,250):Color(35,39,46),1.65f*k);
            pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            float cx=x+n*.5f,cy=y+n*.5f,r=sz*.36f;
            g.DrawArc(&pen,cx-r,cy-r,r*2,r*2,-136.f,266.f);
            g.DrawLine(&pen,cx-r*.75f,cy-r*.66f,cx-r*.75f,cy-r*1.2f);
            g.DrawLine(&pen,cx-r*.75f,cy-r*.66f,cx-r*.2f,cy-r*.66f);
            g.DrawLine(&pen,cx-r,cy-.5f,cx-r,cy+r*.33f);
            g.DrawLine(&pen,cx-r,cy+r*.33f,cx-r*.65f,cy+r*.33f);
        }else if(icons[i])g.DrawImage(icons[i],Rect(x+(n-sz)/2,y+(n-sz)/2,sz,sz),0,0,(int)icons[i]->GetWidth(),(int)icons[i]->GetHeight(),UnitPixel,night?&light:nullptr);
    }
    SolidBrush handle(night?Color(193,255,255,255):Color(162,36,43,55));
    for(int i=0;i<2;i++)for(int j=0;j<3;j++)
        g.FillEllipse(&handle,int(bar.right)-toolPx(20-5*i),int(bar.top)+hgt(bar)/2-toolPx(6-j*5),toolPx(2),toolPx(2));
    g.Flush(FlushIntentionSync);
    selector.apply(dc,true);
}
#include "MarkControls.h"
#include "TextDraft.h"
#include "ColorPanel.h"
void present(HDC front,RECT dirty){
    RECT r{},bounds=frame.bounds();
    if(!base.dc||!IntersectRect(&r,&dirty,&bounds))return;
    // Composite in an opaque private DIB. Never expose intermediate unshaded pixels.
    HDC dc=base.dc;int state=SaveDC(dc);
    IntersectClipRect(dc,r.left,r.top,r.right,r.bottom);
    BitBlt(dc,r.left,r.top,wid(r),hgt(r),frame.dc,r.left,r.top,SRCCOPY);
    if(Ink::picking){
        Ink::magnify(dc);RestoreDC(dc,state);
        BitBlt(front,r.left,r.top,wid(r),hgt(r),dc,r.left,r.top,SRCCOPY);return;
    }
    {
        Graphics g(dc);SolidBrush dim(Color(79,12,16,24));
        bool hasRegion=!IsRectEmpty(&region);
        if(softDim){
            if(hasRegion)g.SetClip(Rect(region.left,region.top,wid(region),hgt(region)),CombineModeExclude);
            g.FillRectangle(&dim,(int)r.left,(int)r.top,wid(r),hgt(r));g.ResetClip();
        }
        if(hasRegion){
            RECT visible;
            if(selected&&!dragKind&&imageEdit.any()&&(tool==Move||tool==Adjust)&&IntersectRect(&visible,&region,&r))
                previewImage(g);
            Marks::outline(g);
            selectionOutline(g);
        }
        if(words&&!words->formula&&first>=0&&last>=0){
            SolidBrush selection(Theme::textSelection());
            for(int i=TextRange::index(lo(first,last));i<=TextRange::index(hi(first,last));i++){
                RECT a=TextRange::bounds(*words,i,first,last);g.FillRectangle(&selection,(int)(a.left+region.left),(int)(a.top+region.top),wid(a),hgt(a));
            }
        }
    }
    if(editor&&dragKind==2){
        int saved=SaveDC(dc);
        IntersectClipRect(dc,region.left,region.top,region.right,region.bottom);
        Draft::draw(dc,r);
        RestoreDC(dc,saved);
    }else Draft::draw(dc,r);
    drawSize(dc,r);
    if(selected&&(!dragKind||dragKind==4||dragKind==Marks::objectDrag)){
        drawToolbar(dc);
        if(dragKind!=Marks::objectDrag||!Marks::moved)panelControl({},dc);
        if(!panel.dc&&((words&&words->formula&&first>=0)||pendingFormula||workerBusy==2)){
            WCHAR text[2304]=L"正在识别公式…";
            if(words&&words->formula&&first>=0){
                StringCchPrintfW(text,2304,L"%s    ",Keys::Label(Keys::Copy).text);
                for(int i=0;i<words->count;i++)StringCchCatW(text,2304,words->items[i].text);
            }
            int gap=toolPx(6),h=toolPx(36),extra=toolPx(120);
            RECT area=displayFor({bar.left,bar.top}).area;
            int y=bar.bottom+gap+h<=area.bottom?bar.bottom+gap:hi(area.top,bar.top-h-gap);
            RECT r={hi(area.left,bar.left-extra),y,lo(area.right,bar.right+extra),y+h};
            float k=toolDpi/96.f;
            // Give formula text a readable plate even on a busy or very dark selection.
            {
                Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
                GraphicsPath path;
                path.AddArc(r.left,y,h,h,90,180);path.AddArc(r.right-h,y,h,h,-90,180);path.CloseFigure();
                SolidBrush b(Theme::paint(transparent?(night?MenuStyle::smoke:MenuStyle::silver):MenuStyle::solid,transparent?219:255));
                g.FillPath(&b,&path);
            }
            if(transparent)Liquid::lens(dc,(r.left+r.right)*.5f,y+h*.5f,float(wid(r)),float(h),h*.5f,k,night?Liquid::Dark:Liquid::Key,0);
            InflateRect(&r,-toolPx(12),0);
            typeLayer.add(r,text,toolPx(MenuStyle::font),MenuStyle::text(transparent&&night),false,DT_CENTER);typeLayer.flush(dc,r);
        }
    }
    RestoreDC(dc,state);
    BitBlt(front,r.left,r.top,wid(r),hgt(r),dc,r.left,r.top,SRCCOPY);
}
void refreshOutline(HWND w,RECT a){
    if(IsRectEmpty(&a))return;
    // Include the size label, even when the region lies against a display edge.
    RECT badge{a.left-480,a.top-80,a.right+480,a.top+80};
    InvalidateRect(w,&badge,FALSE);
    if(softDim){InflateRect(&a,10,10);InvalidateRect(w,&a,FALSE);return;}
    RECT lines[]={{a.left-8,a.top-8,a.right+8,a.top+8},{a.left-8,a.bottom-8,a.right+8,a.bottom+8},
                  {a.left-8,a.top-8,a.left+8,a.bottom+8},{a.right-8,a.top-8,a.right+8,a.bottom+8}};
    for(auto line:lines)InvalidateRect(w,&line,FALSE);
}
void closeCapture(){
    if(saving)return;
    if(Ink::owner==screen)Ink::dismiss(false);
    barMoving=false;panVelocity=panLift=0;
    manualBar=false;
    if(editor)Draft::discard();
    resetPreview();typeLayer.release();KillTimer(screen,7);held=bounce=-1;
    barOptics.reset();menuOptics.reset();hidePanel();freeText();
    // WM_CAPTURECHANGED is synchronous and must not re-enter this teardown.
    dragKind=0;
    if(GetCapture()==screen)ReleaseCapture();
    ShowWindow(screen,SW_HIDE);
    frame.clear();base.clear();edit.clear();Marks::endStroke();Marks::preview={};Marks::handle=0;Marks::reset();strip.clear();loadIcons(false);
    selected=changed=false;region={};lastSizeBox={};hover=-1;tool=Move;
}
#include "Recording.h"
void recallArea(HWND w){
    if(selected||dragKind||editor||saving||!frame.dc)return;
    if(fullMode==recalledRegion){
        fullMode=0;updatePreview(w,pointerPx);InvalidateRect(w,nullptr,FALSE);return;
    }
    if(!lastArea.fits()){
        bool stale=lastArea.count!=0;
        lastArea={};
        say(w,stale?L"屏幕布局已变化，请重新框选。":L"本次启动后还没有复制、保存或贴出截图。");
        return;
    }
    resetPreview();wheelDelta=0;
    fullMode=recalledRegion;region=lastArea.rect;
    borderDpi=displayFor(pointerPx,region).dpi;
    InvalidateRect(w,nullptr,FALSE);
}
namespace Delay {void cancel();}
void capture(UINT launchChord=0,bool recall=false){
    Delay::cancel();
    if(recording||MovieExport::choosing)return;
    if(IsWindowVisible(screen)||saving)return;
    if(ExportStatus::panel){ExportStatus::close();DwmFlush();}
    // Keep ordinary application windows in the same desktop snapshot that
    // will be used to select the recording area. Flush the button release.
    if(IsWindowVisible(prefs)){UpdateWindow(prefs);DwmFlush();}
    originX=GetSystemMetrics(SM_XVIRTUALSCREEN);originY=GetSystemMetrics(SM_YVIRTUALSCREEN);
    int width=GetSystemMetrics(SM_CXVIRTUALSCREEN),height=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if(!frame.create(width,height)||!base.create(width,height)){frame.clear();base.clear();say(host,L"屏幕过大或内存不足。");return;}
    readDisplays();
    HDC desktop=GetDC(nullptr);
    bool ok=desktop&&BitBlt(frame.dc,0,0,width,height,desktop,originX,originY,SRCCOPY|CAPTUREBLT);
    GdiFlush();if(desktop)ReleaseDC(nullptr,desktop);
    if(!ok){closeCapture();say(host,L"当前桌面不可用。");return;}
    if(displayCount>1){
        // Undefined pixels between staggered monitors must not reach the export.
        int state=SaveDC(frame.dc);
        for(int i=0;i<displayCount;i++){
            RECT a=displays[i].area;ExcludeClipRect(frame.dc,a.left,a.top,a.right,a.bottom);
        }
        PatBlt(frame.dc,0,0,width,height,BLACKNESS);RestoreDC(frame.dc,state);GdiFlush();
    }
    numTargets=0;EnumWindows(enumTarget,0);
    if(!loadIcons(true)){closeCapture();say(host,L"截图工具图标加载失败，请重新下载完整程序。");return;}
    POINT p{originX,originY};GetCursorPos(&p);
    beginSelection({p.x-originX,p.y-originY},launchChord);
    SetWindowPos(screen,HWND_TOPMOST,originX,originY,width,height,SWP_SHOWWINDOW);
    SetForegroundWindow(screen);SetFocus(screen);RedrawWindow(screen,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
    if(recall){
        recallArea(screen);
        if(fullMode==recalledRegion)return;
    }
    // The dimmed first frame has been presented. The cursor may have
    // moved during capture, before the overlay could receive WM_MOUSEMOVE.
    GetCursorPos(&p);
    initialPreview(screen,{p.x-originX,p.y-originY});
}

void brush(POINT p){
    auto area=maskStroke(frame,region,previous,p,&edit);
    previous=p;if(!IsRectEmpty(&area))InvalidateRect(screen,&area,FALSE);
}
void prepareMask(){edit.begin(style,grain);}

HMENU toolCommands(){
    HMENU m=CreatePopupMenu();
    auto item=[&](int id,LPCWSTR label,bool check){AppendMenuW(m,MF_STRING|(check?MF_CHECKED:0),id,label);};
    if(tool==ShapeTool){
        for(int i=0;i<Marks::Types;i++)item(90+i,Marks::titles[i],i==Marks::type);
    }else if(tool==Mask){
        item(10,L"深色遮盖",style==0);item(11,L"像素化（不保密）",style==1);
        item(12,L"柔化模糊（不保密）",style==2);item(13,L"浅色遮盖",style==3);
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        item(21,L"笔刷 24 px",diam==24);item(22,L"笔刷 48 px",diam==48);item(23,L"笔刷 72 px",diam==72);
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        item(31,L"颗粒 8 px",grain==8);item(32,L"颗粒 16 px",grain==16);item(33,L"颗粒 24 px",grain==24);
    }else if(tool==PenTool){
        item(41,L"细线 2 px",thickness==2);item(42,L"中线 4 px",thickness==4);item(43,L"粗线 6 px",thickness==6);
    }else if(tool==TextTool){
        item(51,L"字号 18",txtSize==18);item(52,L"字号 26",txtSize==26);item(53,L"字号 38",txtSize==38);
    }else{DestroyMenu(m);return nullptr;}
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    Keys::menu(m,MF_STRING,106,tool==Mask?L"遮盖颜色…":L"调色盘…",Keys::Palette);
    return m;
}
void toolMenu(POINT pt,int v=0){
    if(!v){
        HMENU m=toolCommands();if(!m)return;
        ClientToScreen(screen,&pt);v=Popup::show(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,screen,&frame);DestroyMenu(m);
    }
    else ClientToScreen(screen,&pt);
    if(v==106){Ink::show(screen,pt,false,tool==Mask);return;}
    if(v<1)return;
    if(v>=100&&v<106){
        if(tool==Mask){Marks::clearFocus();Ink::maskIndex=v-100;style=4;}
        else Marks::ink=v-100;
    }
    else if(v>=90&&v<100)Marks::type=v-90;
    else if(v<20)style=v-10;else if(v<30)diam=(v-20)*24;else if(v<40)grain=(v-30)*8;
    else if(v<50)thickness=(v-40)*2;else txtSize=v==51?18:v==52?26:38;
    if(v>=90&&v<100)Marks::clearFocus();
    if(v>=100&&v<106)Marks::detachedColor=false;
    if(editor){Draft::update();SetFocus(editor);}
    else if(v>=100&&v<106)Marks::apply(v);
    else if(v>40&&v<60)Marks::apply(v<50?63:64);
    else if(v>=21&&v<=33)Marks::apply(v<30?61:62);
    else if(v>=10&&v<20)Marks::clearFocus();
    if(!rememberSoon())say(screen,L"设置未能保存，本次仍然有效。");
}
#include "Stitch.h"
void stepAnnotation(bool forward){
    if(!Marks::step(forward))return;
    if(!changed)queueText();
    material(strip,bar,night,false);
    if(panel.dc)material(panel,pane,panelNight,true);
    InvalidateRect(screen,nullptr,FALSE);
}
void command(int cmd,POINT p){
    if(editor){
        if(cmd==TextTool){
            if(!panel.dc)showPanel();
            opening=1;closingAt=0;SetFocus(editor);redrawPart(pane);return;
        }
        if(cmd==Undo){
            if(SendMessageW(editor,EM_CANUNDO,0,0))SendMessageW(editor,WM_UNDO,0,0);
            else commitText(false);
            return;
        }
        if(!commitText(cmd!=Cancel))return;
    }
    if(cmd==Undo){stepAnnotation(false);return;}
    if(cmd==TextTool&&Marks::focused()&&Marks::items[Marks::focus].kind==Marks::Caption){
        Marks::reopen(Marks::focus);return;
    }
    if(Marks::focused()&&cmd!=Marks::toolFor(Marks::items[Marks::focus]))Marks::clearFocus();
    float prior=panelMotion.position(opticsNow());
    if(panel.dc&&tool==cmd){dismissPanel();redrawPart(bar);return;}
    hidePanel();
    if(cmd==PinTool){if(Pins::selection()){lastArea.record();closeCapture();}else say(screen,L"无法创建贴图，请先关闭部分贴图。");return;}
    if(cmd==LongTool){Stitch::start();return;}
    if(cmd==Adjust){
        tool=Adjust;first=last=-1;
        if(!showPanel()){tool=Move;say(screen,L"当前屏幕无法展开图片调整。");}
    }else if(cmd==Record){
        if(changed||imageEdit.any()){say(screen,L"为避免录到被遮盖的原始内容，请退出编辑并重新框选录制区域。");return;}
        tool=Record;first=last=-1;
        if(!showPanel()){tool=Move;say(screen,L"当前屏幕无法展开录制选项。");}
    }else if(cmd<=TextTool){
        bool repeat=tool==cmd;tool=cmd;first=last=-1;
        if(cmd!=Move&&!showPanel()&&repeat)toolMenu(p);
    }else if(cmd==Save){save();return;}
    else if(cmd==Copy){
        bool text=copyingText();
        if(copyOut()){if(!text)lastArea.record();closeCapture();}
        else say(screen,L"剪贴板正忙，请重试。");
        return;
    }
    else if(cmd==Cancel){closeCapture();return;}
    if(prior!=tool&&motion()){panelMotion.moveTime=opticsNow();panelMotion.toolFrom=prior;animate();}
    InvalidateRect(screen,nullptr,FALSE);
}
void editMark(){
    if(!Marks::focused())return;
    int id=Marks::focus,next=Marks::toolFor(Marks::items[id]);
    if(next==TextTool){Marks::reopen(id);return;}
    if(tool!=next||!panel.dc)command(next,{});
    if(!panel.dc)toolMenu(pointerPx);
    else Marks::avoidSelection(false);
}
void copySingle(){
    if(!copyingText()||words->formula)return;
    if(copyWords(screen,words,first,last,true))closeCapture();
    else say(screen,L"无法复制所选文字，请重试。");
}
void copyAllText(){
    if(changed||!words||!words->count||imageEdit.any())return;
    if(copyWords(screen,words,0,TextRange::tail(*words)))closeCapture();
    else say(screen,L"剪贴板正忙，请重试。");
}
HMENU textCommands(){
    if(!copyingText())return nullptr;
    HMENU menu=CreatePopupMenu();if(!menu)return nullptr;
    Keys::menu(menu,MF_STRING,1,L"复制选中文字",Keys::Copy);
    if(!words->formula)Keys::menu(menu,MF_STRING,2,L"复制为单行",Keys::Single);
    if(!words->formula)Keys::menu(menu,MF_STRING,3,L"复制全部文字",Keys::Text);
    AppendMenuW(menu,MF_STRING,4,L"复制图片");
    return menu;
}
void selectionMenu(POINT p){
    if(Marks::focused()){
        HMENU menu=CreatePopupMenu();if(!menu)return;
        int id=Marks::focus,session=generation;
        Keys::menu(menu,MF_STRING,1,Marks::items[id].kind==Marks::Caption?L"编辑文字":L"调整样式",Keys::EditMark);
        Keys::menu(menu,MF_STRING,2,L"删除标注",Keys::DeleteMark);
        POINT at=p;ClientToScreen(screen,&at);
        int action=Popup::show(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,at.x,at.y,screen,&frame);
        DestroyMenu(menu);
        if(session==generation&&id==Marks::focus){
            if(action==1)editMark();
            else if(action==2)Marks::erase();
        }
        return;
    }
    if(tool!=Move||!copyingText()){toolMenu(p);return;}
    HMENU menu=textCommands();if(!menu)return;
    int session=generation;
    POINT at=p;ClientToScreen(screen,&at);
    int action=Popup::show(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,at.x,at.y,screen,&frame);
    DestroyMenu(menu);
    if(session!=generation||!copyingText())return;
    if(action==1)command(Copy,p);
    if(action==2)copySingle();
    if(action==3)copyAllText();
    if(action==4){
        if(copyOut(true)){lastArea.record();closeCapture();}
        else say(screen,L"剪贴板正忙，请重试。");
    }
}
int edgeAt(POINT p){
    if(!selected)return 0;
    int dpi=limit(borderDpi,96,192),pad=MulDiv(6,dpi,96);
    RECT a=region;InflateRect(&a,pad,pad);if(!PtInRect(&a,p))return 0;
    // Keep strokes near the inside edge usable. Give the midpoint handles
    // and the inset grips at monitor edges their full hit targets.
    int l=abs(p.x-region.left),r=abs(p.x-region.right),t=abs(p.y-region.top),b=abs(p.y-region.bottom);
    if(lo(l,r)>=pad&&lo(t,b)>=pad)return 0;
    int px=pad,py=pad;
    if(tool!=Move&&PtInRect(&region,p)){
        RECT monitor=displayFor(p,region).area;
        int slop=MulDiv(9,dpi,96);
        if(!(hgt(region)>MulDiv(90,dpi,96)&&abs(p.y-(region.top+region.bottom)/2)<=slop)&&
           (l<=r?region.left!=monitor.left:region.right!=monitor.right))px=MulDiv(3,dpi,96);
        if(!(wid(region)>MulDiv(90,dpi,96)&&abs(p.x-(region.left+region.right)/2)<=slop)&&
           (t<=b?region.top!=monitor.top:region.bottom!=monitor.bottom))py=MulDiv(3,dpi,96);
    }
    return (lo(l,r)<px?(l<=r?1:2):0)|(lo(t,b)<py?(t<=b?4:8):0);
}
void refreshCrop(){
    Marks::clearFocus();
    imageEdit.radius=lo(imageEdit.radius,radiusLimit());
    if(!manualBar)getBar();
    if(editor)Draft::update(true);
    material(strip,bar,night,false);
    if(panel.dc){
        if(!showPanel())hidePanel();
        opening=1;
    }
    queueText();
}
int savedSlider=0;
int& sliderValue(int id){
    return id==61?diam:id==62?grain:id==63?thickness:id==64?txtSize:imageEdit.radius;
}
void slideTo(int x){
    int p=limit(toolDip(x-pane.left)-80,0,189);
    if(sliding==65){
        int radius=MulDiv(p,radiusLimit(),189);
        if(radius!=imageEdit.radius){imageEdit.radius=radius;queueText();InvalidateRect(screen,&region,FALSE);}
    }
    if(sliding==61)diam=6+MulDiv(p,154,189);
    if(sliding==62)grain=4+MulDiv(p,44,189);
    if(sliding==63)thickness=1+MulDiv(p,15,189);
    if(sliding==64){
        txtSize=12+MulDiv(p,84,189);
        if(editor)Draft::update();
    }
    if(sliding&&sliding!=65)Marks::apply(sliding,true);
    redrawPart(pane);
}
LRESULT CALLBACK captureProc(HWND w,UINT m,WPARAM key,LPARAM lp){
    if(m==WM_CREATE)Keys::commandWindow(w);
    POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(m==WM_ERASEBKGND)return TRUE;
    if(m==WM_SETCURSOR&&dragKind==4){SetCursor(LoadCursorW(nullptr,IDC_IBEAM));return TRUE;}
    if(m==WM_PAINT){
        RECT before{},after{};
        if(frame.dc&&sizeDamage(before,after)){
            if(!IsRectEmpty(&before))InvalidateRect(w,&before,FALSE);
            if(!IsRectEmpty(&after))InvalidateRect(w,&after,FALSE);
        }
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);if(frame.dc)present(dc,ps.rcPaint);EndPaint(w,&ps);return 0;
    }
    if(Ink::handle(m,key,p))return 0;
    if(dragKind==Marks::objectDrag){
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONUP){Marks::track(p,m==WM_LBUTTONUP);return 0;}
        if(m==WM_CANCELMODE||m==WM_CAPTURECHANGED||m==WM_RBUTTONUP||
           ((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&Keys::event(Keys::Edit,key)==Keys::Leave)){
            Marks::release(true);return 0;
        }
        if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN||m==WM_LBUTTONDOWN||m==WM_MOUSEWHEEL)return 0;
    }
    if((dragKind==3||dragKind==6)&&(m==WM_CANCELMODE||m==WM_CAPTURECHANGED||m==WM_RBUTTONUP||
       ((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&Keys::event(Keys::Edit,key)==Keys::Leave))){
        dragKind=0;Marks::abort();if(GetCapture()==w)ReleaseCapture();
        InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(m==WM_COMMAND&&editor&&(HWND)lp==editor&&HIWORD(key)==EN_CHANGE){Draft::update();return 0;}
    if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE){
        Draft::moving=Draft::selecting=false;
        if(held>=0||hotChoice||sliding){
            if(sliding){
                sliderValue(sliding)=savedSlider;Marks::slide(true);
                if(sliding==64&&editor)Draft::update();
                if(sliding==65){queueText();InvalidateRect(screen,&region,FALSE);}
            }
            held=-1;hotChoice=sliding=0;panelMotion={};
            if(m==WM_CANCELMODE&&GetCapture()==w)ReleaseCapture();
            redrawPart(bar);if(panel.dc)redrawPart(pane);return 0;
        }
    }
    if(editor&&(Draft::moving||Draft::selecting)&&(m==WM_MOUSEMOVE||m==WM_LBUTTONUP)){
        Draft::track(p,m==WM_LBUTTONUP);return 0;
    }
    if(barMoving){
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONUP){
            barMoving=m!=WM_LBUTTONUP;
            moveBar(p);if(!barMoving){
                manualBar=true;if(GetCapture()==w)ReleaseCapture();
                if(editor)SetFocus(editor);
            }
            return 0;
        }
        if(m==WM_CANCELMODE||m==WM_CAPTURECHANGED||((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&Keys::event(Keys::Edit,key)==Keys::Leave)){
            barMoving=false;moveBar({},true);if(GetCapture()==w)ReleaseCapture();return 0;
        }
        if(m==WM_KEYDOWN||m==WM_MOUSEWHEEL||m==WM_RBUTTONUP)return 0;
    }
    if(m==WM_DISPLAYCHANGE||m==WM_CLOSE||m==WM_CANCELMODE){if(m!=WM_CANCELMODE||dragKind)closeCapture();return 0;}
    if(m==WM_TIMER&&key==7){animateStep();return 0;}
    if(m==WM_TIMER&&key==1){recognizeLater();return 0;}
    if(saving||!frame.dc)return DefWindowProcW(w,m,key,lp);
    if(closingAt&&(m==WM_LBUTTONDOWN||m==WM_KEYDOWN||m==WM_SYSKEYDOWN||m==WM_RBUTTONUP||m==WM_MOUSEWHEEL))hidePanel();
    if(m==WM_CAPTURECHANGED&&dragKind){
        dragKind=0;edit.clear();closeCapture();return 0;
    }
    if(m==WM_MOUSEWHEEL&&!selected&&!dragKind&&!fullMode&&snap){
        p.x-=originX;p.y-=originY;
        if(p.x<0||p.x>=frame.w||p.y<0||p.y>=frame.h||bypassSnap())return 0;
        pointerPx=p;
        auto& path=pathUnderMouse;
        if(!path.retains(p))updatePreview(w,p);
        int delta=GET_WHEEL_DELTA_WPARAM(key);
        if((delta<0&&path.delta>0)||(delta>0&&path.delta<0))path.delta=0;
        path.delta+=delta;
        int steps=path.delta/WHEEL_DELTA,rest=path.delta%WHEEL_DELTA;
        if(steps)updatePreview(w,p,steps);
        path.delta=rest;
        return 0;
    }
    if(m==WM_MOUSEWHEEL&&selected&&!dragKind&&held<0&&!sliding&&!hotChoice&&
       !Draft::moving&&!Draft::selecting){
        p.x-=originX;p.y-=originY;
        if(!PtInRect(&region,p)||PtInRect(&bar,p)||(panel.dc&&PtInRect(&pane,p)))return 0;
        wheelDelta+=GET_WHEEL_DELTA_WPARAM(key);
        int steps=wheelDelta/WHEEL_DELTA;wheelDelta%=WHEEL_DELTA;
        if(!steps)return 0;
        pointerPx=p;
        auto resize=[&](LONG& a,LONG& b,int extent){
            int delta=limit(steps*hi(1,(b-a)/24),-(b-a-4)/2,extent);
            a=hi(0,a-delta);b=lo(extent,b+delta);
        };
        resize(region.left,region.right,frame.w);resize(region.top,region.bottom,frame.h);
        refreshCrop();InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP){
        if(m==WM_MOUSEMOVE&&!selected&&!dragKind&&p.x==pointerPx.x&&p.y==pointerPx.y)return 0;
        pointerPx=p;
    }
    if(m==WM_RBUTTONUP&&(hotChoice||sliding))return captureProc(w,WM_CANCELMODE,0,0);
    if((m==WM_SYSKEYDOWN||m==WM_SYSKEYUP||m==WM_KEYDOWN||m==WM_KEYUP)&&key&&
       key==Keys::items[Keys::Bypass].value&&!selected&&!dragKind&&!fullMode){
        bool down=m==WM_SYSKEYDOWN||m==WM_KEYDOWN;
        if(down&&shortcutHeld&&(lp&(1LL<<30)))return 0;
        shortcutHeld=false;bypassPressed=down;pathUnderMouse={};
        updatePreview(w,pointerPx);
        return 0;
    }
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){
        if(held>=0||hotChoice||sliding){
            if((sliding||hotChoice)&&Keys::event(Keys::Edit,key)==Keys::Leave)
                captureProc(w,WM_CANCELMODE,0,0);
            return 0;
        }
        int id=Keys::event(!selected?Keys::Before:tool==Record?Keys::Video:Keys::Edit,key);
        if(id==Keys::None)return m==WM_SYSKEYDOWN?DefWindowProcW(w,m,key,lp):0;
        bool repeat=(lp&(1LL<<30))!=0;
        if(repeat&&id!=Keys::Left&&id!=Keys::Right&&id!=Keys::RateUp&&id!=Keys::RateDown&&
           id!=Keys::QualityUp&&id!=Keys::QualityDown)return 0;
        if(id==Keys::Leave&&!selected&&!dragKind&&fullMode==recalledRegion){recallArea(w);return 0;}
        if(id==Keys::Leave){if(Marks::focused())Marks::choose(-1);else if(panel.dc)dismissPanel();else if(first>=0&&!dragKind){first=last=-1;InvalidateRect(w,nullptr,FALSE);}else closeCapture();return 0;}
        if(dragKind)return 0;
        if(id==Keys::Recall){recallArea(w);return 0;}
        if(id==Keys::All){selectAllCandidate();return 0;}
        if(id==Keys::Snap){
            windowsOnly=pathUnderMouse.count>1?pathUnderMouse.at>0:!windowsOnly;
            explicitScope=true;
            fullMode=0;pathUnderMouse={};region=target(pointerPx);
            borderDpi=displayFor(pointerPx).dpi;InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(id==Keys::Palette||id==Keys::Sample){
            POINT anchor=pointerPx;ClientToScreen(w,&anchor);Ink::show(w,anchor,id==Keys::Sample,selected&&tool==Mask);return 0;
        }
        if(!selected)return 0;
        switch(id){
        case Keys::Menu:case Keys::Apps:hidePanel();selectionMenu({bar.left,bar.bottom});break;
        case Keys::Single:copySingle();break;
        case Keys::Text:copyAllText();break;
        case Keys::Left:case Keys::Right:
            if(words&&!words->formula&&first>=0&&last>=0){
                last=TextRange::step(*words,last,id==Keys::Left?-1:1);InvalidateRect(w,&region,FALSE);
            }
            break;
        case Keys::NextMark:case Keys::PrevMark:Marks::cycle(id==Keys::NextMark?1:-1);break;
        case Keys::DeleteMark:Marks::erase();break;
        case Keys::EditMark:editMark();break;
        case Keys::Pin:command(PinTool,p);break;
        case Keys::Scroll:command(LongTool,p);break;
        case Keys::Shapes:command(ShapeTool,p);break;
        case Keys::Redo:case Keys::Again:stepAnnotation(true);break;
        case Keys::Adjust:command(Adjust,p);break;
        case Keys::Record:command(Record,p);break;
        case Keys::Begin:startMovie();break;
        case Keys::RateDown:case Keys::RateUp:case Keys::QualityDown:case Keys::QualityUp:
            if(id==Keys::RateDown||id==Keys::RateUp){
                int maximum=gifMode?2:3;
                if(id==Keys::RateDown||rate<maximum)rate=limit(lo(rate,maximum)+(id==Keys::RateDown?-1:1),0,maximum);
            }
            else quality=limit(quality+(id==Keys::QualityUp?1:-1),0,2);
            if(!rememberSoon())say(screen,L"参数未能保存。");
            if(panel.dc)redrawPart(pane);break;
        case Keys::Confirm:case Keys::Copy:command(Copy,p);break;
        case Keys::Math:
            if(changed||imageEdit.any()||wid(region)<8||hgt(region)<8||wid(region)>4096||hgt(region)>4096||int64_t(wid(region))*hgt(region)>3000000)
                say(screen,L"请在标注前框住单个公式，选区不超过 300 万像素。");
            else if(workerBusy!=2){freeText();pendingFormula=true;SetTimer(screen,1,60,nullptr);InvalidateRect(w,&bar,FALSE);}
            break;
        case Keys::Save:command(Save,p);break;
        case Keys::Undo:command(Undo,p);break;
        case Keys::Type:command(TextTool,down);break;
        case Keys::Mask:command(Mask,down);break;
        case Keys::Pen:command(PenTool,down);break;
        case Keys::Move:command(Move,down);break;
        }
        return 0;
    }
    if(m==WM_RBUTTONUP&&!editor&&!dragKind&&selected&&!PtInRect(&bar,p)&&!panelControl(p)){
        auto hit=Marks::pick(p);
        if(hit.index>=0){Marks::choose(hit.index);selectionMenu(p);return 0;}
    }
    if(m==WM_RBUTTONUP){if(editor){toolMenu(p);if(!Ink::dialog)SetFocus(editor);return 0;}if(panel.dc&&(tool==Record||tool==Adjust)){dismissPanel();redrawPart(bar);return 0;}hidePanel();if(selected&&(tool!=Move||copyingText()))selectionMenu(p);else closeCapture();return 0;}
    if(m==WM_LBUTTONDOWN){
        if(onGrip(p)||(selected&&PtInRect(&bar,p)&&Keys::down(Keys::BarGrab,key))){
            grabAt={p.x-bar.left,p.y-bar.top};barBefore=bar;savedButtonWidth=buttonWidth;savedToolDpi=toolDpi;barMoving=true;hover=-1;
            SetCapture(w);moveBar(p);return 0;
        }
        int option=panelControl(p);
        if(option){
            if(option<0)return 0;
            opening=1;
            int group=choiceGroup(option);
            if(motion()&&(group==10||group==70||group==74||group==78||group==81))
                panelMotion.aim(group,p.x,group==81?panelIndex(option):currentIndex(group),panelIndex(option));
            else panelMotion.track=0;
            SetCapture(w);hotChoice=option;pointX=p.x;panelMotion.begin(option);panelMotion.contactY=p.y;
            if(option>=61&&option<=65){
                sliding=option;savedSlider=sliderValue(option);
                if(Marks::focused()&&!editor)Marks::preview=Marks::items[Marks::focus];
                slideTo(p.x);
            }
            redrawPart(pane);return 0;
        }
        int cmd=buttonAt(p);
        if(cmd>=0){
            heldPoint=p;held=cmd;heldAt=float(cmd);heldLean=0;bounce=-1;
            heldSince=opticsNow();heldPressure=motion()?0:1;animate();
            SetCapture(w);redrawPart(bar);return 0;
        }
        if(dragKind)return 0;
        hotEdge=edgeAt(p);
        // Finish a different draft first, then hit-test this very click
        // against the updated annotation list before starting a new box.
        if(!hotEdge&&editor){
            bool emptyOverText=Marks::typing<0&&!Draft::composing&&!*Draft::text&&Marks::captionAt(p);
            if(!emptyOverText&&Draft::start(p))return 0;
            if(!commitText(true))return 0;
        }
        if(!editor&&!Keys::down(Keys::Carry,key)){
            auto hit=Marks::pick(p);
            if(hit.index>=0&&(!hotEdge||hit.part!=Marks::body)){Marks::grab(hit,p);return 0;}
        }
        Marks::clearFocus();
        if(!hotEdge){
            bool editing=selected&&PtInRect(&region,p)&&tool>=ShapeTool&&tool<=TextTool;
            if(!editing)hidePanel();
        }
        int character=selected&&tool==Move&&!Keys::down(Keys::Carry,key)?wordAt(p):-1;
        int anchor=Keys::down(Keys::SelectMore,key)?first:-1;
        first=last=-1;down=previous=p;oldRegion=region;
        if(character>=0&&PtInRect(&region,p))hotEdge=0;
        if(hotEdge){freeText();dragKind=2;}
        else if(!selected||!PtInRect(&region,p)){
            if(changed)return 0;
            if(!fullMode&&(selected||!PtInRect(&region,p)||bypassSnap()))region=target(p);
            // Clear preview-only gesture state before manual selection.
            resetPreview();
            fullMode=0;manualDrag=false;manualBar=false;imageEdit={};tool=Move;
            dragKind=1;selected=false;freeText();
        }else if(tool==ShapeTool){
            if(!Marks::start(p))return 0;
            if(!Marks::update(p)){Marks::abort();Marks::warn();return 0;}
            dragKind=6;
        }else if(tool==TextTool){
            if(!panel.dc)showPanel();
            addText(p);return 0;
        }
        else if(tool==PenTool||tool==Mask){
            if(!Marks::start(p))return 0;
            if(!Marks::brushPoint(p)){Marks::abort();Marks::warn();return 0;}
            dragKind=3;
        }else if(character>=0){first=anchor>=0?anchor:character;last=character;dragKind=4;SetCursor(LoadCursorW(nullptr,IDC_IBEAM));}
        else if(tool==Move){freeText();dragKind=5;}
        if(dragKind)SetCapture(w);
        InvalidateRect(w,dragKind==4?&region:nullptr,FALSE);return 0;
    }
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONUP){
        if(m==WM_MOUSEMOVE&&dragKind&&dragKind!=3&&dragKind!=4)borderDpi=displayFor(p).dpi;
        if(held>=0){
            if(m==WM_MOUSEMOVE&&(p.y<bar.top-toolPx(7)||p.y>=bar.bottom+toolPx(7))){
                // A vertical pull detaches the bar. Horizontal motion still
                // scrubs the tool choices, even above recognized text.
                grabAt={heldPoint.x-bar.left,heldPoint.y-bar.top};barBefore=bar;
                savedButtonWidth=buttonWidth;savedToolDpi=toolDpi;
                held=hover=bounce=-1;barMoving=true;moveBar(p);return 0;
            }
            int cmd=held;
            int at=buttonAt(p);
            bool tracking=selectTool(held);
            if(tracking&&selectTool(at)){
                float next=float(TextTool)*Liquid::unit(((p.x-bar.left-toolPx(5))/float(buttonWidth)-.5f)/float(TextTool));
                heldLean=tanhf((next-heldAt)*3.f);heldAt=next;cmd=at;
            }else heldLean=tanhf((p.x-bar.left-toolPx(5)-(cmd+.5f)*buttonWidth)*.08f);
            if(m==WM_MOUSEMOVE)redrawPart(bar);
            if(m==WM_LBUTTONUP){
                held=-1;ReleaseCapture();
                if(motion()){bounce=cmd;pressAmount=releasePressure=heldPressure;releasedAt=opticsNow();animate();}
                redrawPart(bar);
                if(at==cmd)command(cmd,p);
                if(tracking&&motion()&&selected){
                    panelMotion.moveTime=opticsNow();panelMotion.toolFrom=heldAt;animate();
                }
            }
            return 0;
        }
        if(hotChoice){
            panelMotion.velocity=tanhf((p.x-pointX)*.14f);pointX=p.x;int next=panelControl(p);
            if(sliding)slideTo(p.x);
            panelMotion.contactY=p.y;
            if(int group=panelMotion.track){
                if(abs(p.x-panelMotion.origin)>toolPx(3))panelMotion.dragging=true;
                if(panelMotion.dragging){
                    float center=group==10||group==81?49.f:group==78?221.f:group==70&&!gifMode?106.f:117.f;
                    panelMotion.dragAt=Liquid::greater(0,Liquid::lesser(float(panelMax(group)),
                                        (toolDip(p.x-pane.left)-center)/panelStep(group)));
                }
            }
            if(choiceGroup(hotChoice)&&choiceGroup(next)==choiceGroup(hotChoice)){
                hotChoice=next;panelMotion.choice=next;
            }
            if(m==WM_LBUTTONUP){
                int cmd=hotChoice;bool wasSliding=sliding!=0;
                if(int group=panelMotion.track)
                    panelMotion.settle(cmd==next||group==81?panelIndex(cmd):currentIndex(group));
                panelMotion.choice=wasSliding||(!panelMotion.track&&cmd!=next)?0:cmd;panelMotion.finish();
                sliding=hotChoice=0;ReleaseCapture();
                if(wasSliding){Marks::slide(false);if(cmd!=65&&!rememberSoon())say(screen,L"参数未能保存。");}
                else if(cmd==next){
                    if(cmd==77){startMovie();return 0;}
                    if(cmd==10&&style==4&&!Marks::focused())toolMenu(p,106);
                    else if(cmd>=90)toolMenu(p,cmd);
                    else if(cmd>=81)adjustImage(cmd);
                    else if(cmd>=70){
                        if(cmd>=78)gifMode=cmd==79;else if(cmd<74)rate=cmd-70;else quality=cmd-74;
                        if(!rememberSoon())say(screen,L"参数未能保存。");
                    }else toolMenu(p,cmd);
                }
            }
            redrawPart(pane);return 0;
        }
        if(!dragKind){
            int edge=edgeAt(p);
            // Match button-down priority when a glyph reaches the frame.
            if(edge&&tool==Move&&!Keys::down(Keys::Carry,key)&&wordAt(p)>=0)edge=0;
            if(!edge&&Draft::contains(p)&&!PtInRect(&bar,p)&&!panelControl(p)){
                SetCursor(LoadCursorW(nullptr,PtInRect(&draftRect,p)?IDC_IBEAM:IDC_SIZEALL));return 0;
            }
            if(panelControl(p)){SetCursor(LoadCursorW(nullptr,IDC_HAND));return 0;}
            if(onGrip(p)){SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));return 0;}
            int b=buttonAt(p);if(hover!=b){hover=b;InvalidateRect(w,&bar,FALSE);}
            if(!selected&&!fullMode){
                updatePreview(w,p);
            }
            if(b<0&&!Keys::down(Keys::Carry,key)){
                auto hit=Marks::pick(p);
                if(hit.index>=0&&(!edge||hit.part!=Marks::body)){
                    SetCursor(LoadCursorW(nullptr,Marks::editsCaption(hit)?IDC_IBEAM:Marks::cursor(hit.part)));return 0;
                }
            }
            SetCursor(LoadCursorW(nullptr,b>=0?IDC_HAND:edge?((edge&3)&&(edge&12)?((edge==5||edge==10)?IDC_SIZENWSE:IDC_SIZENESW):edge&3?IDC_SIZEWE:IDC_SIZENS):
                selected&&(tool==TextTool||(tool==Move&&wordAt(p)>=0))?IDC_IBEAM:IDC_CROSS));
            return 0;
        }
        RECT before=region;
        p.x=limit(p.x,0,frame.w);p.y=limit(p.y,0,frame.h);
        if(dragKind==1){
            manualDrag|=abs(p.x-down.x)>3||abs(p.y-down.y)>3;
            if(manualDrag)region=between(p,down);
        }else if(dragKind==2){
            // Preserve the cursor-to-handle offset (including inset grips).
            auto edge=[](int start,int point,int anchor,int end){
                return point==0||point==end?point:limit(start+point-anchor,0,end);
            };
            if(hotEdge&1)region.left=lo(edge(oldRegion.left,p.x,down.x,frame.w),region.right-4);
            if(hotEdge&2)region.right=hi(edge(oldRegion.right,p.x,down.x,frame.w),region.left+4);
            if(hotEdge&4)region.top=lo(edge(oldRegion.top,p.y,down.y,frame.h),region.bottom-4);
            if(hotEdge&8)region.bottom=hi(edge(oldRegion.bottom,p.y,down.y,frame.h),region.top+4);
        }else if(dragKind==3||dragKind==6){
            if(!(dragKind==3?Marks::brushPoint(p,m==WM_LBUTTONUP):Marks::update(p))){
                captureProc(w,WM_CANCELMODE,0,0);Marks::warn();return 0;
            }
            if(m==WM_LBUTTONUP){Marks::finish();Marks::avoidSelection();}
        }
        else if(dragKind==4){
            int idx=wordAt(p,true);
            if(idx>=0&&idx!=last){last=idx;InvalidateRect(w,&region,FALSE);}
            if(m==WM_LBUTTONUP){
                dragKind=0;
                if(GetCapture()==w)ReleaseCapture();
            }
            return 0;
        }
        else{
            region=oldRegion;
            OffsetRect(&region,limit(p.x-down.x,-region.left,frame.w-region.right),limit(p.y-down.y,-region.top,frame.h-region.bottom));
        }
        if(m==WM_LBUTTONUP){
            int k=dragKind;dragKind=0;ReleaseCapture();edit.clear();
            selected=wid(region)>=4&&hgt(region)>=4;
            if(!selected)region={};
            if(selected){
                if(k==3||k==6){
                    material(strip,bar,night,false);
                    if(panel.dc)material(panel,pane,panelNight,true);
                }else refreshCrop();
            }
            InvalidateRect(w,nullptr,FALSE);
        }else if(dragKind!=3&&!EqualRect(&before,&region)){
            RECT dirty{};UnionRect(&dirty,&before,&region);InflateRect(&dirty,hi(10,MulDiv(154,borderDpi,96)),MulDiv(46,borderDpi,96));
            InvalidateRect(w,&dirty,FALSE);
        }
        return 0;
    }
    return DefWindowProcW(w,m,key,lp);
}

#include "Delay.h"
#include "Update.h"
#include "Online.h"
#include "TrayIcon.h"
bool resolveSaveFolder(LPCWSTR path,WCHAR (&dest)[kMax]){
    if(!path||!*path)return false;
    DWORD n=GetFullPathNameW(path,kMax,dest,nullptr);
    return n&&n<kMax&&isDir(dest);
}
void openSaveFolder(HWND owner){
    WCHAR path[kMax]{};
    if(!resolveSaveFolder(folder,path)){
        say(owner,L"保存目录不存在或无法访问。请在「保存」中更改位置，或先保存一张截图。");
        return;
    }
    if(!testing&&INT_PTR(ShellExecuteW(owner,L"explore",path,nullptr,nullptr,SW_SHOWNORMAL))<=32)
        say(owner,L"无法打开保存目录，请检查是否有访问权限。");
}
#include "Settings.h"
bool Online::onPage(){return Pref::page==6;}
void Online::refresh(){
    updateTray();
    if(prefs&&IsWindowVisible(prefs)){Pref::partial=false;InvalidateRect(prefs,nullptr,FALSE);}
}
HMENU trayMenu(){
    HMENU menu=CreatePopupMenu();
    if(Stitch::control){
        AppendMenuW(menu,MF_STRING,kStart,L"显示长截图工具条");
    }else if(recording){
        Keys::menu(menu,MF_STRING,stopVideo,L"停止并保存",Keys::Stop);
        Keys::menu(menu,MF_STRING,pauseVideo,movie.paused?L"继续录制":MoviePreview::pauseOnly&&MoviePreview::view?L"暂停并预览":L"暂停录制",Keys::Pause);
    }else{Keys::menu(menu,MF_STRING,kStart,L"截图",Keys::Start);
        WCHAR delayed[48];StringCchPrintfW(delayed,48,L"延时截图 · %d 秒",delaySeconds);
        Keys::menu(menu,MF_STRING,Delay::deadline?kCancelDelay:kDelay,Delay::deadline?L"取消延时截图":delayed,Keys::DelayShot);
        if(lastArea.count)AppendMenuW(menu,MF_STRING,kRecall,L"按上次选区截图");
        Keys::menu(menu,MF_STRING,511,L"贴出剪贴板内容",Keys::Paste);
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        if(Pins::count){Keys::menu(menu,MF_STRING,512,L"显示或隐藏贴图",Keys::ShowPins);AppendMenuW(menu,MF_STRING,514,L"找回贴图并取消穿透");AppendMenuW(menu,MF_STRING,513,L"关闭所有贴图");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);}
        AppendMenuW(menu,MF_STRING,kOpenFolder,L"打开保存目录");
        AppendMenuW(menu,MF_STRING,kSetup,L"设置");AppendMenuW(menu,MF_STRING,510,Online::offer()?L"有新版本 · 查看更新":L"版本与更新");}
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,kExit,L"退出");
    return menu;
}
LRESULT CALLBACK hostProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_TIMER&&wp==GlassHealth::timer){GlassHealth::settle();return 0;}
    if(m==WM_TIMER&&wp==PreferenceIO::timer){PreferenceIO::pump();return 0;}
    if(m==WM_ENDSESSION&&wp)PreferenceIO::flush();
    if(m==GlassHealth::disable){Pref::disableGlass(false);showSettings();return 0;}
    if(m==Online::completed||(m==WM_TIMER&&wp==Online::completed)){Online::finish();return 0;}
    if(m==WM_TIMER&&wp==Online::poll){
        if(Online::quiet()||Online::running()||Online::state==Online::Ready||Online::installing)Online::schedule(60000);
        else Online::start(false);
        return 0;
    }
    if(m==WM_POWERBROADCAST&&wp==PBT_APMRESUMEAUTOMATIC&&autoUpdates)Online::schedule(12000);
    if(m==WM_TIMER&&wp==Online::expire){Online::forget();Online::refresh();return 0;}
    if(m==WM_TIMER&&wp==Delay::timer){Delay::tick();return 0;}
    if(m==WM_DISPLAYCHANGE||m==WM_WTSSESSION_CHANGE||m==WM_ENDSESSION||
       (m==WM_POWERBROADCAST&&wp==PBT_APMSUSPEND))Delay::cancel();
    if(m==WM_DISPLAYCHANGE)lastArea={};
    if((m==WM_DISPLAYCHANGE||m==WM_SETTINGCHANGE)&&tray.hWnd&&TrayIcon::size()!=TrayIcon::extent)updateTray();
    if(m==WM_APP+0x61){
        if(Update::busy())return 2;
        if(wp==1)PostMessageW(w,WM_APP+0x62,0,0);
        return 1;
    }
    if(m==WM_APP+0x62){if(!Update::busy())SendMessageW(w,WM_CLOSE,0,0);return 0;}
    if(m==taskbar&&taskbar){updateTray();Shell_NotifyIconW(NIM_ADD,&tray);return 0;}
    if(m==Result){
        readerReturned();auto found=(Words*)lp;
        if(!found&&int(wp)<0)Pins::readFailed(int(wp));
        if(Pins::receive(found))return 0;
        if(found&&found->id==generation&&selected&&!changed){
            words=found;
            if(found->formula){
                if(found->count){first=0;last=TextRange::tail(*found);}
                else {say(screen,L"未能确认公式结构。请单独框住一条清晰的印刷公式。");queueText();}
            }
            InvalidateRect(screen,nullptr,FALSE);
        }
        else discardWords(found);
        return 0;
    }
    if(m==MovieExport::draining&&recording){
        MoviePreview::hide();
        ExportStatus::begin(movie.gif?L"正在导出 GIF":L"正在导出 MP4");
        return 0;
    }
    if(m==MovieExport::transferred){
        pendingExports--;ExportStatus::finish(!wp);MovieExport::report((DWORD)wp);return 0;
    }
    if(m==exported){
        ExportStatus::finish(wp!=0);
        if(pendingExports)pendingExports--;
        if(Stitch::writing)Stitch::finishSave(wp!=0);
        if(!wp)say(Stitch::control?Stitch::control:host,L"保存图片失败，请检查目录或剩余空间。");
        return 0;
    }
    if(m==Saved){
        ExportStatus::finish(wp!=0);saving=false;
        if(wp){lastArea.record();closeCapture();}
        else{
            ShowWindow(screen,SW_SHOW);SetForegroundWindow(screen);InvalidateRect(screen,nullptr,FALSE);
            say(screen,L"PNG 写入失败，请检查文件名、权限和剩余空间。选区已保留。");
        }
        return 0;
    }
    if(m==Finished){finishMovie((HRESULT)wp);return 0;}
    if(recording&&(m==WM_DISPLAYCHANGE||m==WM_ENDSESSION)){SetEvent(movie.stop);return 0;}
    if(m==WM_HOTKEY&&listening){
        Pref::acceptKey(HIWORD(lp),LOWORD(lp)&7);return 0;
    }
    if(recording&&(m==WM_HOTKEY||m==WM_COMMAND)){
        if((m==WM_HOTKEY&&wp==2)||(m==WM_COMMAND&&wp==stopVideo))SetEvent(movie.stop);
        if((m==WM_HOTKEY&&wp==3)||(m==WM_COMMAND&&wp==pauseVideo))pauseMovie();
        if(m==WM_COMMAND&&wp==kExit){quitting=true;SetEvent(movie.stop);}
        return 0;
    }
    if(Stitch::writing&&m==WM_HOTKEY)return 0;
    if(Stitch::control&&(m==WM_HOTKEY||(m==WM_COMMAND&&(wp==kStart||wp==kRecall||wp==kDelay||wp==kSetup||wp==510)))){Stitch::activate();return 0;}
    if(m==WM_HOTKEY){
        if(Keys::pasteChord(Keys::chord(HIWORD(lp),LOWORD(lp)&7)))return 0;
        for(int i=0;i<Keys::Stop;i++)if(Keys::globals[i].active&&wp==UINT(Keys::globals[i].id)){
            if(i==Keys::Start)capture(Keys::chord(HIWORD(lp),LOWORD(lp)));
            else if(i==Keys::DelayShot)Delay::toggle();
            else if(!IsWindowVisible(screen)){
                if(i==Keys::Paste)Pins::paste();else Pins::toggle();
            }
            break;
        }
        return 0;
    }
    if(m==WM_COMMAND){
        if(wp==kCancelDelay)Delay::cancel();
        if(wp==kDelay&&!Delay::deadline)Delay::toggle();
        if(wp==kStart||wp==kRecall)capture(0,wp==kRecall);if(wp==kSetup)showSettings(true);if(wp==kOpenFolder)openSaveFolder(w);
        if(wp==511&&!lp)Pins::paste();if(wp==512)Pins::toggle();if(wp==513)Pins::clear();if(wp==514)Pins::recall();
        if(wp==510){Pref::page=6;showSettings();}if(wp==kExit)PostMessageW(w,WM_CLOSE,0,0);return 0;
    }
    if(m==Tray){
        if(lp==NIN_BALLOONUSERCLICK){PostMessageW(w,WM_COMMAND,510,0);return 0;}
        if(lp==WM_LBUTTONUP){if(Delay::deadline)Delay::cancel();else if(Stitch::control)Stitch::activate();else if(recording)SetEvent(movie.stop);else capture();}
        if(lp==WM_RBUTTONUP){
            HMENU menu=trayMenu();POINT p;GetCursorPos(&p);SetForegroundWindow(w);
            Delay::menuOpen=true;
            Popup::show(menu,TPM_RIGHTBUTTON,p.x,p.y,w);DestroyMenu(menu);
            Delay::menuOpen=false;
        }return 0;
    }
    if(m==WM_CLOSE){Delay::cancel();if(MovieExport::choosing)return 0;if(recording){quitting=true;SetEvent(movie.stop);return 0;}if(saving||pendingExports)return 0;ExportStatus::close();Stitch::stop();Pins::clear();closeCapture();PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,m,wp,lp);
}
// Reproducible visual test, with no desktop access or OS preferences.
int sample(bool menu=false,bool video=false){
    glass=true;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    loadIcons(true);tool=PenTool;SaveTask result{};
    if(!frame.create(512,396)||!result.pixels.create(512,396))return 30;
    for(int y=0;y<396;y++)for(int x=0;x<512;x++){
        int row=y/132;
        float v=(y%132)+27*sinf(.013f*x+.65f*row)+18*cosf(.023f*x)+.065f*(x-256);
        U a=row==0?0x4383dc:row==1?0xf5f6fa:0x0c1427;
        U b=row==0?0xa5d7ff:row==1?0xfefeff:0x234676;
        U c=row==0?0xffd5af:row==1?0xe3e8ef:0x483552;
        U col=blend(a,b,limit(int(3*v),0,256));
        U ridge=blend(c,b,limit(int((v-60)*3),0,256));
        col=blend(col,ridge,limit(int((v-57)*112),0,256));
        if(row==1&&x>36&&x<476&&(y%132)==98)col=0xd4d8e0;
        if(menu){
            // A continuous, softly folded background crossing the center of both surfaces.
            float p=y+.35f*x+57.f*sinf(.011f*x+.006f*y+1.1f);
            float v=(x-240)*.43f-y;
            auto smooth=[](float t){t=t<0?0.f:t>1?1.f:t;return int(256*t*t*(3-2*t));};
            col=blend(0x739bd2,0xcfdffa,smooth((p+60)/210));
            col=blend(col,0x7ba8df,smooth((p-90)/100));
            col=blend(col,0xffe4cf,smooth((p-169)/6));
            col=blend(col,0xb3c4e6,smooth((p-171)/83));
            col=blend(col,0x6b8bbc,smooth((p-254)/142));
            col=blend(col,0xebf6ff,smooth((-v-237)/140));
            float ribbon=y-242-54*sinf(.012f*x-1.1f)-.12f*x;
            col=blend(col,blend(0xe9f7ff,0x668ed0,smooth(ribbon/150)),smooth(ribbon/4));
        }
        frame.pixels[y*512+x]=col;
    }
    BitBlt(result.pixels.dc,0,0,512,396,frame.dc,0,0,SRCCOPY);
    for(int i=0;i<3;i++){
        if(menu&&i!=0)continue;
        region=menu?RECT{32,123,480,375}:RECT{70,1,442,i*132+29};lens();
        if(menu)tool=video?Record:Mask;
        drawToolbar(result.pixels.dc);
        if(menu&&showPanel()){
            panelControl({},result.pixels.dc);
            if(!video){
                SaveTask active{};
                if(!active.pixels.take(result.pixels,frame.bounds()))return 32;
                panelMotion.thumb=61;panelMotion.force=1;panelMotion.velocity=.4f;
                BitBlt(active.pixels.dc,0,0,512,396,frame.dc,0,0,SRCCOPY);
                drawToolbar(active.pixels.dc);panelControl({},active.pixels.dc);GdiFlush();
                StringCchCopyW(active.path,kMax,L"fdSnap-slider.png");
                if(!writePng(&active))return 33;
                active.pixels.clear();
            }
            hidePanel();
        }
    }
    GdiFlush();StringCchCopyW(result.path,kMax,video?L"fdSnap-video.png":menu?L"fdSnap-options.png":L"fdSnap-glass.png");
    bool ok=writePng(&result);loadIcons(false);result.pixels.clear();frame.clear();strip.clear();return ok?0:31;
}
// Pipe integration test. Expects a synthetic BGRA fixture in the working directory.
int testReader(bool math,bool fields,bool cycle=false){
    testing=true;GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    constexpr LPCWSTR cases[]={L"Report ID 0057",L"0OI-1lo",L"12.501304 38.041027",L"mail@example.net"};
    if(fields){
        if(!frame.create(440,178))return 41;
        Graphics g(frame.dc);
        g.Clear(Color(244,244,244));
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Font f(L"Segoe UI",20,FontStyleRegular,UnitPixel);
        SolidBrush ink(Color(82,82,82));
        for(int i=0;i<4;i++)
            g.DrawString(cases[i],-1,&f,PointF(16.f,9.f+i*40.f),StringFormat::GenericTypographic(),&ink);
    }else{
        HANDLE f=CreateFileW(math?L"math.dat":L"text.dat",GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(f==INVALID_HANDLE_VALUE)return 40;
        int wh[2]{};bool ok=exact(f,wh,8)&&wh[0]>0&&wh[1]>0&&wh[0]<=4096&&wh[1]<=4096&&int64_t(wh[0])*wh[1]<=9000000&&
            frame.create(wh[0],wh[1])&&exact(f,frame.pixels,wh[0]*wh[1]*4);
        CloseHandle(f);if(!ok)return 41;
    }
    host=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    screen=host;region=frame.bounds();selected=true;pendingFormula=math;
    if(cycle){
        if(inputBytes(3840,2160,false)!=8294400||inputBytes(1920,1080,true)!=8294400||
           inputBytes(1200,1000,false)!=4800000||inputBytes(1201,1000,false)!=1201000)return 53;
        U rgb[269];BYTE gray[269];U state=31;
        for(int n=8;n<=268;n++){
            for(int i=0;i<n;i++){state=state*1664525+1013904223;rgb[i+1]=state;}
            gray[n]=47;copyGray(gray,rgb+1,n);
            if(gray[n]!=47)return 54;
            for(int i=0;i<n;i++){
                auto p=(BYTE*)(rgb+1+i);
                if(gray[i]!=(p[0]*29+p[1]*150+p[2]*77+128)/256)return 55;
            }
        }
        Surface full;
        if(!full.create(1943,1080))return 56;
        for(int i=0;i<1943*1080;i++)full.pixels[i]=0xfff8f8f8;
        for(int y=0;y<frame.h;y++)
            CopyMemory(full.pixels+(y+32)*full.w+48,frame.pixels+y*frame.w,frame.w*4);
        const int delays[]={0,15,60,130,220,-1};
        for(int delay:delays){
            int id=generation;
            auto j=snapshotJob(full.pixels+8,full.w,1921,1080,false,id);
            if(!j||!startReader(j))return 57;
            cancelReader(-1); // A stale pin cannot cancel this selection.
            if(delay>=0){Sleep(delay);freeText();}
            auto tick=GetTickCount64();
            MSG done;
            if(GetMessageW(&done,host,Result,Result)<=0||int(done.wParam)!=id)return 58;
            readerReturned();
            auto data=(Words*)done.lParam;
            if(delay>=0){
                if(GetTickCount64()-tick>1800||id==generation)return 59;
            }else{
                bool hasDigits=false;
                if(data)for(int i=0;i<data->count;i++)if(wcsstr(data->items[i].text,L"0057"))hasDigits=true;
                if(!hasDigits)return 60;
            }
            discardWords(data);
        }
        full.clear();
    }
    recognizeLater();if(!workerBusy)return 42;
    MSG msg;int result=43;
    if(GetMessageW(&msg,host,Result,Result)>0){
        readerReturned();
        auto output=(Words*)msg.lParam;
        if(output){
            WCHAR value[1024]{};
            for(int i=0;i<output->count;i++)StringCchCatW(value,1024,output->items[i].text);
            result=(math?!lstrcmpW(value,L"\\frac{a+b}{c}"):wcsstr(value,L"1234")!=nullptr)?0:44;
            if(fields){
                result=46;
                if(output->count>0){
                    int last=TextRange::tail(*output),n=TextRange::extract(output,last,0);
                    WCHAR expected[256]{};
                    StringCchPrintfW(expected,256,L"%s\r\n%s\r\n%s\r\n%s",cases[0],cases[1],cases[2],cases[3]);
                    if(n>0&&n<1024&&TextRange::extract(output,last,0,value)==n&&!lstrcmpW(expected,value)&&
                       TextRange::extract(output,0,last,value)==n&&!lstrcmpW(expected,value))result=0;
                }
            }else if(!math&&!result){
                result=45;
                for(int i=0;i<output->count;i++){
                    auto& token=output->items[i];
                    auto digits=wcsstr(token.text,L"1234");if(!digits)continue;
                    auto point=[&](int off){
                        int pos=i*TextRange::stride+int(digits-token.text)+off;
                        RECT r=TextRange::bounds(*output,i,pos,pos);
                        return TextRange::locate(output,{(r.left+r.right)/2,(r.top+r.bottom)/2},false);
                    };
                    int from=point(2),to=point(1);WCHAR piece[4]{};
                    if(TextRange::extract(output,from,to)==2&&TextRange::extract(output,from,to,piece)==2&&!lstrcmpW(piece,L"23"))result=0;
                    break;
                }
            }
            discardWords(output);
        }
    }
    DestroyWindow(host);frame.clear();return result;
}
int benchPng(){
    if(!frame.create(1952,1112))return 1;
    for(int y=0;y<1112;y++)for(int x=0;x<1952;x++)frame.pixels[y*1952+x]=
        ((x>>3)<<16)|((y>>3)<<8)|((x+y)&255);
    RECT crop={11,8,1931,1088};SaveTask t{};borrowCrop(t,frame,crop);
    WCHAR dir[kMax];GetTempPathW(kMax,dir);
    StringCchPrintfW(t.path,kMax,L"%sfdSnap-bench-%lu.png",dir,GetCurrentProcessId());
    LARGE_INTEGER a,b,f;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);
    bool ok=writePng(&t);QueryPerformanceCounter(&b);
    if(!ok)return 2;
    {Bitmap png(t.path);Color pixel;png.GetPixel(0,0,&pixel);
     ok=png.GetWidth()==1920&&png.GetHeight()==1080&&pixel.GetRed()==1&&pixel.GetGreen()==1&&pixel.GetBlue()==19;}
    DeleteFileW(t.path);frame.clear();
    return ok?int((b.QuadPart-a.QuadPart)*1000000LL/f.QuadPart):3;
}
#include "../tests/DeliveryChecks.h"
#include "../tests/SelectionChecks.h"
#include "../tests/SnapChecks.h"
#include "../tests/MotionChecks.h"
#include "../tests/FeatureChecks.h"
#include "../tests/SurfaceChecks.h"
#include "../tests/ShortcutChecks.h"
#include "../tests/EditorChecks.h"
int selfCheck(){
    testing=true;
    screen=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    if(!screen||!frame.create(640,480))return 2;
    for(int y=0;y<480;y++)for(int x=0;x<640;x++)frame.pixels[x+y*640]=x*333+y*17;
    region={10,10,410,210};selected=true;
    targets[0]={-8,5,80,90};numTargets=1;
    if(target({35,33}).right!=80)return 3;
    snap=false;if(wid(target({35,33})))return 4;
    lens();if(!strip.dc||bar.right>640||glass||transparent)return 5;
    int center=(strip.h/2)*strip.w+strip.w/2;
    U solid=strip.pixels[center];if((solid&0xffffff)!=MenuStyle::solid)return 74;
    glass=true;lens();
    if(transparent&&strip.pixels[center]==solid)return 75;
    glass=false;lens();if(transparent||strip.pixels[center]!=solid)return 76;
    if(!base.create(640,480))return 29;
    Surface output;if(!output.create(640,480))return 30;
    for(int step=0;step<160;step++){
        softDim=step>=80;
        region={10,10,410+step,210};dragKind=step%2?1:0;
        present(output.dc,frame.bounds());GdiFlush();
        if((output.pixels[100*640+90]&0xffffff)!=(frame.pixels[100*640+90]&0xffffff))return 31;
        int index=390*640+310;
        if(((output.pixels[index]&0xffffff)==(frame.pixels[index]&0xffffff))==softDim)return 32;
        if(frame.pixels[10*640+10]!=10*333+10*17)return 77;
    }
    dragKind=0;region={10,10,410,210};output.clear();base.clear();
    int tw,th;videoSize({0,0,1920,1080},0,tw,th);
    if(tw!=1280||th!=720)return 22;
    tool=Mask;
    if(showPanel()){
        sliding=61;
        if(panelControl({pane.left+120,pane.top+55})!=61)return 24;
        slideTo(pane.left+269);if(diam!=160)return 23;
        sliding=0;hidePanel();diam=48;
    }
    tool=Move;
    auto mouse=[](UINT msg,int x,int y){captureProc(screen,msg,0,MAKELPARAM(x,y));};
    int rx=bar.left+toolPx(5)+Record*buttonWidth+20,ry=bar.top+20;
    mouse(WM_LBUTTONDOWN,rx,ry);if(held!=Record||tool!=Move)return 25;
    mouse(WM_LBUTTONUP,rx,ry-80);if(held!=-1||tool!=Move)return 26;
    mouse(WM_LBUTTONDOWN,rx,ry);mouse(WM_LBUTTONUP,rx,ry);
    if(tool!=Record||!panel.dc)return 27;
    mouse(WM_LBUTTONDOWN,pane.left+96,pane.top+20);
    mouse(WM_MOUSEMOVE,pane.left+291,pane.top+20);
    mouse(WM_LBUTTONUP,pane.left+291,pane.top+20);
    if(rate!=3)return 28;
    hidePanel();DestroyWindow(screen);screen=nullptr;
    for(style=0;style<4;style++){
        if(!history.take(frame,region))return 6;
        GdiFlush();prepareMask();if(bool(edit.cache)!=(style==1||style==2))return 7;
        tool=Mask;previous={80,40};brush({330,130});
        if((style==0||style==3)&&frame.pixels[40*640+80]!=Ink::solid())return 8;
    }
    SaveTask test{};if(!test.pixels.take(frame,region))return 9;GdiFlush();
    GetTempPathW(kMax,test.path);WCHAR name[96];StringCchPrintfW(name,96,L"fdSnap-check-%lu.png",GetCurrentProcessId());StringCchCatW(test.path,kMax,name);
    if(!writePng(&test))return 10;bool ok=false;
    { Bitmap png(test.path);ok=png.GetWidth()==400&&png.GetHeight()==200; }
    DeleteFileW(test.path);test.pixels.clear();history.clear();edit.clear();strip.clear();frame.clear();return ok?0:11;
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR raw,int){
    // Shell launchers can quote the switch or append whitespace. Parse
    // exactly one argument so e.g. "--tray " still launches to the tray.
    WCHAR args[64]{};
    if(raw&&*raw){
        int argc=0;
        LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        if(argv){
            if(argc==2&&lstrlenW(argv[1])<int(ARRAYSIZE(args)))StringCchCopyW(args,ARRAYSIZE(args),argv[1]);
            LocalFree(argv);
        }
    }
    instance=app;auto dpi=(BOOL(WINAPI*)(HANDLE))GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext");
    if(!dpi||!dpi((HANDLE)-4)){
        auto lib=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto set=lib?(HRESULT(WINAPI*)(int))GetProcAddress(lib,"SetProcessDpiAwareness"):nullptr;
        if(!set||FAILED(set(2)))SetProcessDPIAware();
        if(lib)FreeLibrary(lib);
    }
    GdiplusStartupInput in;ULONG_PTR token;if(GdiplusStartup(&token,&in,nullptr)!=Ok)return 1;
    bool cycle=!lstrcmpW(args,L"--check-reader-cycle");
    if(!lstrcmpW(args,L"--check-text")||!lstrcmpW(args,L"--check-math")||!lstrcmpW(args,L"--check-fields")||cycle){
        int code=testReader(!lstrcmpW(args,L"--check-math"),cycle||!lstrcmpW(args,L"--check-fields"),cycle);GdiplusShutdown(token);return code;
    }
    if(!lstrcmpW(args,L"--test-gif"))return movieTest(4);
    if(!lstrcmpW(args,L"--test-720"))return movieTest(1);
    if(!lstrcmpW(args,L"--test-native"))return movieTest(2);
    if(!lstrcmpW(args,L"--test-60s"))return movieTest(3);
    if(!lstrcmpW(args,L"--test-compact"))return movieTest(5);
    if(!lstrcmpW(args,L"--test-compact-odd"))return movieTest(6);
    if(!lstrcmpW(args,L"--test-compact-gif"))return movieTest(7);
    if(!lstrcmpW(args,L"--test-compact-fast"))return movieTest(8);
    if(!lstrcmpW(args,L"--test-compact-4k"))return movieTest(9);
    if(!lstrcmpW(args,L"--test-cpu"))return movieTest(10);
    if(!lstrcmpW(args,L"--test-cpu-odd"))return movieTest(11);
    if(!lstrcmpW(args,L"--video-sample")||!lstrcmpW(args,L"--glass-sample")||!lstrcmpW(args,L"--menu-sample")){
        GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
        font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
        int code=sample(lstrcmpW(args,L"--glass-sample")!=0,!lstrcmpW(args,L"--video-sample"));DeleteObject(font);GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--bench-png")){int code=benchPng();GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--bench-glass")){
        glass=true;
        if(!frame.create(640,480))return 1;
        for(int i=0;i<640*480;i++)frame.pixels[i]=i*333;
        region={10,10,410,210};lens();LARGE_INTEGER freq,a,b;
        QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&a);
        for(int i=0;i<400;i++){region.left=i%100;lens();}
        QueryPerformanceCounter(&b);strip.clear();frame.clear();GdiplusShutdown(token);
        return (int)((b.QuadPart-a.QuadPart)*1000000LL/freq.QuadPart/400);
    }
    if(!lstrcmpW(args,L"--launch-demo")||!lstrcmpW(args,L"--motion-test")||!lstrcmpW(args,L"--motion-demo")||!lstrcmpW(args,L"--brush-test")){
        int code=motionChecks(!lstrcmpW(args,L"--motion-demo"),!lstrcmpW(args,L"--brush-test"),!lstrcmpW(args,L"--launch-demo"));typeLayer.release();GdiplusShutdown(token);return code;
    }
#ifdef FDSNAP_VISUAL_TEST
    if(!*args)return editorChecks(true);
#endif
    if(!lstrcmpW(args,L"--editor-test")||!lstrcmpW(args,L"--color-demo")){int code=editorChecks(false,!lstrcmpW(args,L"--color-demo"));typeLayer.release();GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--shortcut-test")){int code=shortcutChecks();typeLayer.release();GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--settings-sample")){int code=settingsSample();if(!code&&!typeLayer.verified)code=66;typeLayer.release();GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--border-sample")){int code=selectionSample();typeLayer.release();GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--selection-test")||!lstrcmpW(args,L"--snap-test")){
        GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
        font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
        int code=!lstrcmpW(args,L"--snap-test")?snapChecks():selectionChecks();DeleteObject(font);typeLayer.release();GdiplusShutdown(token);return code;
    }
    if(!lstrcmpW(args,L"--features-test")||!lstrcmpW(args,L"--surfaces-test")||!lstrcmpW(args,L"--surfaces-demo")){
        font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
        int code=!lstrcmpW(args,L"--features-test")?featureChecks():surfaceChecks(!lstrcmpW(args,L"--surfaces-demo"));DeleteObject(font);typeLayer.release();GdiplusShutdown(token);return code;
    }
    if(!lstrcmpW(args,L"--self-test")){int code=selfCheck();typeLayer.release();GdiplusShutdown(token);return code;}
    if(!lstrcmpW(args,L"--delivery-test"))return deliveryChecks();
    if(!lstrcmpW(args,L"--feed-live-test"))return feedLiveCheck();
    if(!lstrcmpW(args,L"--update-test"))return Update::test();
    HANDLE maintenance=OpenMutexW(SYNCHRONIZE,FALSE,L"Local\\fdSnap.Maintenance");
    if(maintenance){CloseHandle(maintenance);return 0;}
    WCHAR executable[kMax]{};
    GetModuleFileNameW(nullptr,executable,kMax);
    auto file=wcsrchr(executable,L'\\');
    bool safe=!lstrcmpiW(args,L"--safe-mode")||(file&&!lstrcmpiW(file+1,L"fdSnap-safe.exe"));
    HANDLE single=CreateMutexW(nullptr,FALSE,L"Local\\fdSnapPreview32");
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        HWND old=FindWindowW(L"fdSnapPreviewHost",nullptr);
        if(old)PostMessageW(old,safe?GlassHealth::disable:WM_COMMAND,kSetup,0);return 0;
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);paths();
    bool recovered=GlassHealth::interrupted();
    if(safe||recovered){
        GlassHealth::request(false);GlassHealth::fallback=recovered;
        if(remember()&&recovered)DeleteFileW(GlassHealth::marker);
    }
    font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
    WNDCLASSW wc{};wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(app,MAKEINTRESOURCEW(1));wc.lpfnWndProc=hostProc;wc.lpszClassName=L"fdSnapPreviewHost";
    RegisterClassW(&wc);host=CreateWindowW(wc.lpszClassName,L"fdSnap",0,0,0,0,0,nullptr,nullptr,app,nullptr);
    wc.lpfnWndProc=captureProc;wc.lpszClassName=L"fdSnapCapture";wc.hCursor=nullptr;RegisterClassW(&wc);
    screen=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"fdSnap",WS_POPUP|WS_CLIPCHILDREN,0,0,0,0,nullptr,nullptr,app,nullptr);
    wc.hbrBackground=nullptr;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpfnWndProc=prefProc;wc.lpszClassName=L"fdPrefs";RegisterClassW(&wc);
    if(!host||!screen)return 12;
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize=sizeof(tray);tray.hWnd=host;tray.uID=1;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=Tray;
    // Select the small optical master directly at the taskbar's requested size.
    TrayIcon::load();recIcon=LoadIconW(app,MAKEINTRESOURCEW(2));tray.hIcon=normalIcon;StringCchCopyW(tray.szTip,128,L"fdSnap");bool trayOk=Shell_NotifyIconW(NIM_ADD,&tray);
    WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION);
    Online::schedule(12000);
    bool keysOK=Keys::start();
    if(lstrcmpW(args,L"--tray")||!trayOk||!keysOK){
        if(!keysOK)Pref::page=5;showSettings(lstrcmpW(args,L"--tray")!=0&&keysOK);
        if(!keysOK)say(prefs,L"部分快捷键冲突或已被占用。请在快捷键设置中更改标出的按键。");
    }
    MSG msg;
    Pref::frames.enabled=true;
    while(Pref::nextEvent(msg)){
        if(prefs&&IsWindowVisible(prefs)&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.hwnd==prefs){DispatchMessageW(&msg);continue;}
        if(Pref::Find::edit&&msg.hwnd==Pref::Find::edit){
            TranslateMessage(&msg);DispatchMessageW(&msg);continue;
        }
        if(prefs&&IsWindowVisible(prefs)&&IsDialogMessageW(prefs,&msg))continue;
        if(msg.hwnd==editor&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&
           !Draft::composing&&Keys::event(Keys::Typing,msg.wParam)!=Keys::None){DispatchMessageW(&msg);continue;}
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(PreferenceIO::flush())GlassHealth::settle();Delay::cancel();WTSUnRegisterSessionNotification(host);
    Keys::stop();Shell_NotifyIconW(NIM_DELETE,&tray);TrayIcon::release();if(prefs)DestroyWindow(prefs);
    Online::shutdown();
    DestroyWindow(screen);DestroyWindow(host);DeleteObject(font);
    typeLayer.release();CoUninitialize();CloseHandle(single);GdiplusShutdown(token);return 0;
}
