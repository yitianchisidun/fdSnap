#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "Video.h"
#include <mfapi.h>
#include <codecapi.h>
#include <icodecapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <strsafe.h>
#include <dwmapi.h>
#include <stdint.h>
#include "VideoPixels.h"

template<class T> struct Ref {
    T* v=nullptr;
    ~Ref(){clear();}
    void clear(){if(v)v->Release();v=nullptr;}
    T* operator->(){return v;}
};
#define CHECK(x) do {HRESULT hr_=(x);if(FAILED(hr_))return hr_;}while(0)
namespace {
#include "GifWriter.h"
struct Capture {
    HDC src=nullptr,dc=nullptr;
    HBITMAP dib=nullptr;
    HGDIOBJ old=nullptr;
    BYTE* pixels=nullptr;
    int w=0,h=0,bpp=4,pitch=0;
    ~Capture(){release();}
    void release(){
        if(old)SelectObject(dc,old);
        if(dib)DeleteObject(dib);
        if(dc)DeleteDC(dc);
        if(src)ReleaseDC(nullptr,src);
        src=dc=nullptr;old=nullptr;dib=nullptr;pixels=nullptr;
    }
    // A packed DIB has all three source channels but no unused alpha byte.
    // Never feed a packed surface to the system RGB32 fallback.
    bool surface(int bytes){
        BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),w,h,1,WORD(8*bytes),BI_RGB};
        BYTE* bits=nullptr;
        HBITMAP next=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
        if(!next)return false;
        HGDIOBJ prior=SelectObject(dc,next);
        if(!prior||prior==HGDI_ERROR){DeleteObject(next);return false;}
        if(!dib)old=prior;
        else DeleteObject(dib);
        dib=next;pixels=bits;bpp=bytes;pitch=(w*bpp+3)&~3;
        return true;
    }
    bool setup(VideoJob& job){
        videoSize(job.area,job.quality,w,h,job.gif);
        if(w<32||h<32||w>3840||h>3840)return false;
        if(!job.syntheticFrames&&!(src=GetDC(nullptr)))return false;
        dc=CreateCompatibleDC(src);
        if(!dc)return false;
        SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
        return true;
    }
    bool copyFrom(HDC from,const RECT& area,DWORD op){
        int sw=area.right-area.left,sh=area.bottom-area.top;
        if(w<sw||h<sh)
            return StretchBlt(dc,0,0,w,h,from,area.left,area.top,sw,sh,op)&&GdiFlush();
        if(w-sw>1||h-sh>1||!BitBlt(dc,0,0,sw,sh,from,area.left,area.top,op)||!GdiFlush())return false;
        // Even-size padding always repeats an in-bounds pixel.
        if(w>sw)for(int y=h-sh;y<h;y++){
            auto last=pixels+y*pitch+sw*bpp;
            CopyMemory(last,last-bpp,bpp);
        }
        if(h>sh)CopyMemory(pixels,pixels+pitch,pitch);
        return true;
    }
    bool grab(VideoJob& job){
        auto a=job.area;
        int sw=a.right-a.left,sh=a.bottom-a.top;
        if(job.syntheticFrames){
            RECT bounds{0,0,w,h};
            FillRect(dc,&bounds,(HBRUSH)GetStockObject(WHITE_BRUSH));
            RECT marker{(LONG)((job.written*9)%(w-30)),8,0,h/3};
            marker.right=marker.left+28;
            FillRect(dc,&marker,(HBRUSH)GetStockObject(BLACK_BRUSH));
            WCHAR n[64];StringCchPrintfW(n,64,L"fdSnap    %lu    %d fps",job.written,job.fps);
            TextOutW(dc,35,h/2,n,lstrlenW(n));
            if(!job.gif&&(job.quality==2||job.lowMemory)&&((sw|sh)&1)&&sw<=w&&sh<=h){
                // Thin strokes pass through the same sampling path as the desktop.
                // Use a separate synthetic DC, never the user's display.
                HDC chart=CreateCompatibleDC(dc);
                HBITMAP bmp=CreateCompatibleBitmap(dc,sw,sh);
                if(!chart||!bmp){if(chart)DeleteDC(chart);if(bmp)DeleteObject(bmp);return false;}
                auto oldChart=SelectObject(chart,bmp);
                bool ok=BitBlt(chart,0,0,sw,sh,dc,0,0,SRCCOPY)!=FALSE;
                for(int x=4;x<sw;x+=2)PatBlt(chart,x,sh/2+32,1,40,BLACKNESS);
                for(int y=0;y<sh;y+=2)PatBlt(chart,sw/2+80,y,40,1,BLACKNESS);
                PatBlt(chart,sw-1,0,1,sh,BLACKNESS);PatBlt(chart,0,sh-1,sw,1,BLACKNESS);
                ok=ok&&copyFrom(chart,{0,0,sw,sh},SRCCOPY);
                SelectObject(chart,oldChart);DeleteObject(bmp);DeleteDC(chart);
                return ok;
            }
            if(job.gif){
                GdiFlush();unsigned seed=7;
                for(int i=0;i<w*h/4;i++){
                    seed=seed*1664525u+1013904223u;
                    CopyMemory(pixels+(i/w)*pitch+(i%w)*bpp,&seed,bpp);
                }
            }
        }else{
            if(copyFrom(src,a,SRCCOPY|CAPTUREBLT))return true;
            // Retry with the standard layout for incompatible display drivers.
            return bpp==3&&surface(4)&&copyFrom(src,a,SRCCOPY|CAPTUREBLT);
        }
        return GdiFlush()!=FALSE;
    }
};
HRESULT type(IMFMediaType* t,GUID format,int w,int h,int fps){
    CHECK(t->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
    CHECK(t->SetGUID(MF_MT_SUBTYPE,format));
    CHECK(t->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
    CHECK(MFSetAttributeSize(t,MF_MT_FRAME_SIZE,w,h));
    CHECK(MFSetAttributeRatio(t,MF_MT_FRAME_RATE,fps,1));
    return MFSetAttributeRatio(t,MF_MT_PIXEL_ASPECT_RATIO,1,1);
}
int videoBitrate(int w,int h,int fps,int quality){
    int bitrate=int((int64_t)w*h*(fps+30)*(quality==0?65:quality==1?90:196)/1000);
    int floorRate=quality==2?2000000:700000,ceiling=quality==2?120000000:80000000;
    return bitrate<floorRate?floorRate:bitrate>ceiling?ceiling:bitrate;
}
#include "CompactEncoder.h"
// Enabling hardware transforms is a preference. The writer may silently
// select the synchronous system encoder, which otherwise buffers roughly
// one input per logical CPU. Leave asynchronous hardware encoders alone.
void configureEncoder(IMFSinkWriter* writer,DWORD stream,int w,int h,int fps){
    Ref<IMFSinkWriterEx> detail;
    if(FAILED(writer->QueryInterface(IID_IMFSinkWriterEx,(void**)&detail.v)))return;
    for(DWORD i=0;i<8;i++){
        GUID category{};
        Ref<IMFTransform> transform;
        if(FAILED(detail->GetTransformForStream(stream,i,&category,&transform.v)))return;
        if(category!=MFT_CATEGORY_VIDEO_ENCODER)continue;
        Ref<IMFAttributes> attrs;UINT32 async=0;
        if(FAILED(transform->GetAttributes(&attrs.v)))return;
        if(SUCCEEDED(attrs->GetUINT32(MF_TRANSFORM_ASYNC,&async))&&async)return;
        Ref<ICodecAPI> codec;
        if(FAILED(writer->GetServiceForStream(stream,GUID_NULL,IID_ICodecAPI,(void**)&codec.v)))return;
        // Do not change latency after negotiating the media types.
        // Some software encoders then emit slices inconsistent with
        // the MP4 parameter sets, even when WriteSample returns S_OK.
        VARIANT value{};
        const DWORD workers=(int64_t(w)*h*fps<=1280LL*720*30)?3:4;
        if(int64_t(w)*h*fps<=1920LL*1080*60&&GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)>workers){
            constexpr GUID worker={STATIC_CODECAPI_AVEncNumWorkerThreads};
            value.vt=VT_UI4;value.ulVal=workers;
            codec->SetValue(&worker,&value);
        }
        return;
    }
}
HRESULT start(Ref<IMFSinkWriter>& writer,DWORD& stream,const WCHAR* file,int w,int h,int fps,int quality,bool hw,bool high,bool compact,bool lowDelay){
    Ref<IMFAttributes> opts;
    CHECK(MFCreateAttributes(&opts.v,3));
    CHECK(opts->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,hw));
    if(lowDelay)CHECK(opts->SetUINT32(MF_LOW_LATENCY,TRUE));
    CHECK(MFCreateSinkWriterFromURL(file,nullptr,opts.v,&writer.v));
    Ref<IMFMediaType> output,input;
    CHECK(MFCreateMediaType(&output.v));
    CHECK(type(output.v,MFVideoFormat_H264,w,h,fps));
    const bool hd=w>=1280||h>576;
    auto describe=[&](IMFMediaType* t){
        t->SetUINT32(MF_MT_YUV_MATRIX,hd?MFVideoTransferMatrix_BT709:MFVideoTransferMatrix_BT601);
        t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235);
        t->SetUINT32(MF_MT_VIDEO_PRIMARIES,hd?MFVideoPrimaries_BT709:MFVideoPrimaries_SMPTE170M);
        t->SetUINT32(MF_MT_TRANSFER_FUNCTION,MFVideoTransFunc_709);
    };
    if(compact)describe(output.v);
    if(high)CHECK(output->SetUINT32(MF_MT_MPEG2_PROFILE,eAVEncH264VProfile_High));
    // Give small regions and dense text a larger bit budget at native size.
    CHECK(output->SetUINT32(MF_MT_AVG_BITRATE,videoBitrate(w,h,fps,quality)));
    CHECK(writer->AddStream(output.v,&stream));
    CHECK(MFCreateMediaType(&input.v));
    CHECK(type(input.v,compact?MFVideoFormat_NV12:MFVideoFormat_RGB32,w,h,fps));
    if(compact)describe(input.v);
    CHECK(input->SetUINT32(MF_MT_DEFAULT_STRIDE,(UINT32)(compact?w:-4*w)));
    CHECK(writer->SetInputMediaType(stream,input.v,nullptr));
    configureEncoder(writer.v,stream,w,h,fps);
    return writer->BeginWriting();
}
HRESULT write(IMFSinkWriter* writer,DWORD stream,Capture& frame,LONGLONG index,int fps,bool gap,bool compact){
    if(!compact&&frame.bpp!=4)return E_UNEXPECTED;
    const DWORD bytes=compact?frame.w*frame.h*3/2:frame.w*frame.h*4;
    Ref<IMFMediaBuffer> buffer;
    Ref<IMFSample> sample;
    {
        CHECK(MFCreateMemoryBuffer(bytes,&buffer.v));
        BYTE* p=nullptr;CHECK(buffer->Lock(&p,nullptr,nullptr));
        if(compact){
            const auto& matrix=frame.w>=1280||frame.h>576?VideoPixels::hd:VideoPixels::sd;
            if(frame.bpp==3)VideoPixels::convert<3>(p,frame.pixels,frame.w,frame.h,matrix);
            else VideoPixels::convert<4>(p,frame.pixels,frame.w,frame.h,matrix);
        }else CopyMemory(p,frame.pixels,bytes);
        CHECK(buffer->Unlock());CHECK(buffer->SetCurrentLength(bytes));
    }
    CHECK(MFCreateSample(&sample.v));CHECK(sample->AddBuffer(buffer.v));
    LONGLONG t=index*10000000/fps;
    CHECK(sample->SetSampleTime(t));CHECK(sample->SetSampleDuration((index+1)*10000000/fps-t));
    if(gap)CHECK(sample->SetUINT32(MFSampleExtension_Discontinuity,TRUE));
    return writer->WriteSample(stream,sample.v);
}
LONGLONG ticks(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
// A one-shot timer on the capture thread only. Do not change the system
// timer resolution. Stop stays waitable even while the writer is busy.
struct Deadline {
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_MODIFY_STATE|SYNCHRONIZE);
    ~Deadline(){if(timer)CloseHandle(timer);}
    bool wait(HANDLE stop,LONGLONG units){
        LARGE_INTEGER delay;delay.QuadPart=-units;
        if(timer&&SetWaitableTimer(timer,&delay,0,nullptr,nullptr,FALSE)){
            HANDLE events[]={stop,timer};
            return WaitForMultipleObjects(2,events,FALSE,INFINITE)==WAIT_OBJECT_0+1;
        }
        return WaitForSingleObject(stop,DWORD((units+9999)/10000))==WAIT_TIMEOUT;
    }
    LONGLONG cost=0;
    bool room(IMFSinkWriter* sink,DWORD index,DWORD bytes,HANDLE stop,LONGLONG until){
        // Some drivers retain input until another frame arrives. Bound the
        // wait, allow pipelining and leave sink writer throttling enabled.
        while(timer&&ticks()<until){
            MF_SINK_WRITER_STATISTICS s{sizeof s};
            if(FAILED(sink->GetStatistics(index,&s))||s.dwByteCountQueued<bytes)return true;
            if(!wait(stop,12000))return false;
        }
        return true;
    }
};
HRESULT run(VideoJob& job,const WCHAR* file,bool cpu,bool& rejected){
    Capture frame;
    if(!frame.setup(job))return E_INVALIDARG;
    CompactEncoder software;
    Ref<IMFSinkWriter> writer;DWORD stream=0;
    GifWriter gif;
    bool compact=false;
    HRESULT result=E_FAIL;
    if(job.gif)result=gif.open(file,frame.w,frame.h);
    else if(!cpu&&CompactEncoder::supports(job,frame.w,frame.h)){
        result=software.open(writer,stream,file,frame,job);
        compact=SUCCEEDED(result);
        if(!compact){writer.clear();software.close();}
    }
    if(!job.gif&&FAILED(result)){
        auto open=[&](bool hw,bool high,bool nv12,bool lowDelay){
            writer.clear();stream=0;compact=nv12;
            return start(writer,stream,file,frame.w,frame.h,job.fps,job.quality,hw,high,nv12,lowDelay);
        };
        for(int attempt=cpu?1:0;attempt<2&&FAILED(result);attempt++){
            const bool hw=attempt==0;
            for(int mode=0;mode<2&&FAILED(result);mode++){ /* NV12, then RGB32 */
                if(!mode)result=open(hw,job.quality==2,true,true);
                if(FAILED(result))result=open(hw,job.quality==2,mode==0,false);
                if(job.quality==2&&FAILED(result))result=open(hw,false,mode==0,false);
            }
        }
    }
    if(FAILED(result))return result;
    const bool packed=(job.gif||compact)&&(job.lowMemory||frame.w*frame.h>=1600*900);
    if(!(packed&&frame.surface(3))&&!frame.surface(4))return E_OUTOFMEMORY;
    Deadline pacing;
    const DWORD bytes=compact?frame.w*frame.h*3/2:frame.w*frame.h*4;
    if(!job.syntheticFrames)DwmFlush();
    LARGE_INTEGER freq{};QueryPerformanceFrequency(&freq);
    LONGLONG begin=ticks(),next=0,centis=0,nextPreview=0;
    while(WaitForSingleObject(job.stop,0)==WAIT_TIMEOUT){
        if(job.syntheticFrames&&job.written>=job.syntheticFrames)break;
        if(InterlockedCompareExchange(&job.paused,0,0)){
            LONGLONG before=ticks();
            if(InterlockedCompareExchange(&job.paused,2,1)==1&&job.preview)job.preview(nullptr,0,0,0,0);
            while(InterlockedCompareExchange(&job.paused,0,0)&&WaitForSingleObject(job.stop,35)==WAIT_TIMEOUT){}
            begin+=ticks()-before;
            continue;
        }
        LONGLONG due=next;
        if(!job.syntheticFrames){
            LONGLONG elapsed=ticks()-begin;
            LONGLONG left=next*freq.QuadPart/job.fps-elapsed;
            if(left>0){
                if(!pacing.wait(job.stop,(left*10000000+freq.QuadPart-1)/freq.QuadPart))break;
                continue;
            }
            due=elapsed*job.fps/freq.QuadPart;
            if(due<next)due=next;
        }
        if(!frame.grab(job)){result=E_FAIL;break;}
        if(job.gif){
            LONGLONG end=((due+1)*100+job.fps/2)/job.fps;
            int delay=int(end-centis);
            if(delay>65535)delay=65535;
            result=gif.frame(frame.pixels,delay<2?2:delay,!job.written,frame.bpp);
            centis=end;
        }else{
            // The next frame's scheduled start is a hard limit for queue
            // waiting. Reserve twice the recent conversion/write cost, with
            // fast attack and gradual decay when the driver slows down.
            if(job.written){
                const LONGLONG interval=freq.QuadPart/job.fps;
                const LONGLONG reserve=pacing.cost*2>interval/5?pacing.cost*2:interval/5;
                const LONGLONG limit=begin+(due+1)*freq.QuadPart/job.fps-reserve;
                const LONGLONG cap=ticks()+freq.QuadPart/16;
                if(!pacing.room(writer.v,stream,bytes,job.stop,limit<cap?limit:cap))break;
                if(InterlockedCompareExchange(&job.paused,0,0))continue;
            }
            LONGLONG started=ticks();
            if(software.started){
                // The encoder may consume the DIB in place. The preview
                // callback finishes reading the original pixels first.
                if(job.preview&&due>=nextPreview){
                    job.preview(frame.pixels,frame.w,frame.h,int(due/job.fps),frame.bpp);
                    nextPreview=due+(job.fps+9)/10;
                }
                result=software.submit(writer.v,stream,frame,due,due!=next);
            }else result=write(writer.v,stream,frame,due,job.fps,due!=next,compact);
            if(FAILED(result)&&!job.written&&result!=STG_E_MEDIUMFULL&&
               result!=HRESULT_FROM_WIN32(ERROR_DISK_FULL))rejected=true;
            LONGLONG elapsed=ticks()-started;
            pacing.cost=elapsed>pacing.cost?elapsed:(pacing.cost*3+elapsed)/4;
        }
        if(FAILED(result))break;
        if(job.preview&&due>=nextPreview){
            job.preview(frame.pixels,frame.w,frame.h,int(due/job.fps),frame.bpp);
            nextPreview=due+(job.fps+9)/10;
        }
        job.missed+=(DWORD)(due-next);job.written++;next=due+1;
    }
    frame.release();software.close();
    if((!rejected||cpu)&&job.finalizing)job.finalizing();
    LONGLONG finish=ticks();
    HRESULT closed=job.gif?gif.finish():writer->Finalize();
    writer.clear();
    job.finishMs=(DWORD)((ticks()-finish)*1000/freq.QuadPart);
    if(!job.written)return FAILED(result)?result:E_ABORT;
    return FAILED(closed)?closed:FAILED(result)?S_FALSE:S_OK;
}
}
extern "C" __declspec(dllexport) HRESULT WINAPI RecordVideo(VideoJob* job){
    if(!job||job->fps<1||job->fps>60)return E_INVALIDARG;
    WCHAR tmp[1152];
    CHECK(StringCchPrintfW(tmp,1152,L"%s.%lu.%llu.partial.%s",job->path,GetCurrentProcessId(),GetTickCount64(),job->gif?L"gif":L"mp4"));
    // The streaming GIF writer does not use COM or the media pipeline.
    if(!job->gif)CHECK(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    HRESULT result=job->gif?S_OK:MFStartup(MF_VERSION,MFSTARTUP_LITE);
    if(SUCCEEDED(result)){
        HANDLE file=CreateFileW(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)result=HRESULT_FROM_WIN32(GetLastError());
        else{
            CloseHandle(file);
            bool rejected=false;
            result=run(*job,tmp,job->syntheticFrames&&job->cpuTest,rejected);
            // A codec can accept the format but reject its first sample.
            // Reopen once, after releasing the old writer. Never splice
            // two encoders into a file or replace an accepted recording.
            if(rejected&&!job->written&&!(job->syntheticFrames&&job->cpuTest)&&WaitForSingleObject(job->stop,0)==WAIT_TIMEOUT){
                rejected=false;
                result=run(*job,tmp,true,rejected);
            }
            if(SUCCEEDED(result)){
                if(!MoveFileExW(tmp,job->path,MOVEFILE_WRITE_THROUGH|(job->replace?MOVEFILE_REPLACE_EXISTING:0)))
                    result=HRESULT_FROM_WIN32(GetLastError());
            }else if(!job->written)DeleteFileW(tmp);
        }
        if(!job->gif)MFShutdown();
    }
    if(!job->gif)CoUninitialize();
    return result;
}
