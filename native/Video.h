#pragma once
#include <windows.h>
struct VideoJob {
    RECT area;
    int fps,quality;
    HANDLE stop;
    volatile LONG paused;
    bool replace,gif,lowMemory,cpuTest;
    WCHAR path[1024];
    DWORD syntheticFrames;
    DWORD written,missed,finishMs;
    // Borrowed bottom-up pixels are valid only during the callback.
    // Arguments are data, width, height, seconds and bytes per pixel.
    void (WINAPI *preview)(const BYTE*,int,int,int,int);
    void (WINAPI *finalizing)();
};
inline void videoSize(const RECT& a,int quality,int& w,int& h,bool gif=false){
    int x=a.right-a.left,y=a.bottom-a.top;
    int l=quality==0?1280:quality==1?1920:3840;
    int s=quality==0?720:quality==1?1080:2160;
    int maxX=x>=y?l:s,maxY=x>=y?s:l;
    w=x;h=y;
    if(w>maxX){h=MulDiv(y,maxX,x);w=maxX;}
    if(h>maxY){w=MulDiv(x,maxY,y);h=maxY;}
    // Preserve all source pixels when no reduction is requested. Only
    // H.264 needs even dimensions. Copy the final row/column as padding.
    if(!gif){w=(w+1)&~1;h=(h+1)&~1;}
}
typedef HRESULT (WINAPI *RecordProc)(VideoJob*);
