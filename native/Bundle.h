#pragma once
#include "Version.h"
#include <bcrypt.h>

// A copied EXE carries the same resources as an installed build.
namespace Bundle {
enum { Move=301, Pen, Mask, Type, Undo, Record, Save, Copy, Back, Prefs, Screen, Folder, Keys, Logo,
       Regular=320, SemiBold, Reader, Video };
struct Data{
    const BYTE* bytes=nullptr;
    DWORD size=0;
    explicit Data(int id){
        auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
        if(!res)return;
        bytes=(const BYTE*)LockResource(LoadResource(nullptr,res));
        if(bytes)size=SizeofResource(nullptr,res);
    }
};
// GDI+ can read the stream lazily. Release it only after the bitmap.
struct Png{
    IStream* source=nullptr;
    void clear(Bitmap*& bitmap){
        delete bitmap;bitmap=nullptr;
        if(source){source->Release();source=nullptr;}
    }
    bool load(int id,Bitmap*& bitmap){
        if(bitmap)return true;
        Data png(id);
        if(!png.size||FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&source)))return false;
        ULONG written=0;
        if(SUCCEEDED(source->Write(png.bytes,png.size,&written))&&written==png.size&&
           SUCCEEDED(source->Seek({},STREAM_SEEK_SET,nullptr))){
            bitmap=Bitmap::FromStream(source);
            if(bitmap&&bitmap->GetLastStatus()==Ok&&bitmap->GetWidth()&&bitmap->GetHeight())return true;
        }
        clear(bitmap);return false;
    }
};
// DirectWrite on older systems and the two optional workers require actual
// files. Hold a read handle across validation and use. Never run an arbitrary
// same-named helper from a shared Downloads folder.
struct File{
    WCHAR path[kMax]{};
    HANDLE lock=INVALID_HANDLE_VALUE;
    File()=default;
    File(const File&)=delete;
    File& operator=(const File&)=delete;
    ~File(){close();}
    void close(){if(lock!=INVALID_HANDLE_VALUE){CloseHandle(lock);lock=INVALID_HANDLE_VALUE;}}
    // Keep the embedded reader's pages cold when a verified copy exists.
    // Hash the locked file, never an independently reopened path. Builds
    // without a generated digest retain the byte-by-byte comparison.
#ifdef FDSNAP_READER_DIGEST
    bool readerMatches(DWORD remaining){
        static constexpr BYTE expected[]={FDSNAP_READER_DIGEST};
        static_assert(sizeof expected==32);
        BCRYPT_ALG_HANDLE provider=nullptr;
        BCRYPT_HASH_HANDLE hash=nullptr;
        BYTE digest[32],chunk[65536];
        bool ok=BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0&&
            BCryptCreateHash(provider,&hash,nullptr,0,nullptr,0,0)>=0;
        while(ok&&remaining){
            DWORD len=lo(DWORD(sizeof chunk),remaining),got=0;
            ok=ReadFile(lock,chunk,len,&got,nullptr)&&got==len&&BCryptHashData(hash,chunk,got,0)>=0;
            remaining-=len;
        }
        ok=ok&&BCryptFinishHash(hash,digest,sizeof digest,0)>=0&&!memcmp(digest,expected,sizeof expected);
        if(hash)BCryptDestroyHash(hash);
        if(provider)BCryptCloseAlgorithmProvider(provider,0);
        return ok;
    }
#endif
    bool matches(const Data& data,int id){
        close();
        lock=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(lock==INVALID_HANDLE_VALUE)return false;
        BY_HANDLE_FILE_INFORMATION info{};
        bool ok=GetFileInformationByHandle(lock,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
            !info.nFileSizeHigh&&info.nFileSizeLow==data.size;
#ifdef FDSNAP_READER_DIGEST
        if(ok&&id==Reader){
            if(readerMatches(data.size))return true;
            close();return false;
        }
#endif
        BYTE chunk[8192];
        for(DWORD pos=0;ok&&pos<data.size;){
            DWORD want=lo(sizeof chunk,data.size-pos),n=0;
            ok=ReadFile(lock,chunk,want,&n,nullptr)&&n==want&&!memcmp(chunk,data.bytes+pos,n);
            pos+=n;
        }
        if(!ok)close();
        return ok;
    }
    bool open(int id){
        if(id<Regular||id>Video)return false;
        Data data(id);if(!data.size)return false;
        const WCHAR* parts[]={L"assets\\fdSans.ttf",L"assets\\fdSans-SemiBold.ttf",L"fdSnap.TextReader.exe",L"fdSnap.Video.dll"};
        LPCWSTR part=parts[id-Regular];
        DWORD n=GetModuleFileNameW(nullptr,path,kMax);
        auto leaf=n&&n<kMax?wcsrchr(path,L'\\'):nullptr;
        if(leaf&&SUCCEEDED(StringCchCopyW(leaf+1,kMax-(leaf+1-path),part))&&matches(data,id))return true;
        // Only the component requested is materialized. No installer, admin
        // access, network or write permission in the EXE directory required.
        WCHAR dir[kMax]{};
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))||!*dir)return false;
        const WCHAR* dirs[]={L"\\fdSnap",L"\\runtime",L"\\" FDSNAP_VERSION_TEXT};
        for(auto suffix:dirs){
            if(FAILED(StringCchCatW(dir,kMax,suffix)))return false;
            if(!CreateDirectoryW(dir,nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
            DWORD attr=GetFileAttributesW(dir);
            if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        }
        auto name=wcsrchr(part,L'\\');
        if(FAILED(StringCchPrintfW(path,kMax,L"%s\\%s",dir,name?name+1:part)))return false;
        if(matches(data,id))return true;
        WCHAR tmp[kMax];
        if(FAILED(StringCchPrintfW(tmp,kMax,L"%s.%lu.%lu.tmp",path,GetCurrentProcessId(),GetCurrentThreadId())))return false;
        HANDLE file=CreateFileW(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)return matches(data,id);
        DWORD count=0;
        bool ok=WriteFile(file,data.bytes,data.size,&count,nullptr)&&count==data.size;
        CloseHandle(file);
        if(!ok||!MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING))DeleteFileW(tmp);
        return matches(data,id);
    }
};
}
