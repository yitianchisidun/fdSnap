#pragma once
// Software encoding is explicitly opt-in. Keep this adapter separate from
// the system codec. Only startup may fall back to a different bitstream.
#define H264E_MAX_THREADS 6
#define H264E_SVC_API 0
#include "codec/minih264e.h"
#include <malloc.h>

struct CompactEncoder {
    H264E_persist_t* encoder=nullptr;
    H264E_scratch_t* scratch=nullptr;
    H264E_run_param_t options{};
    H264E_io_yuv_t io{};
    BYTE* converted=nullptr;
    unsigned w=0,h=0,stride=0;
    bool started=false;
    int fps=0;
    unsigned count=0;
    struct Worker {
        PTP_WORK work=nullptr;
        void (*fn)(void*)=nullptr;
        void* arg=nullptr;
        static void CALLBACK launch(PTP_CALLBACK_INSTANCE,void* ctx,PTP_WORK){
            auto& w=*static_cast<Worker*>(ctx);w.fn(w.arg);
        }
        ~Worker(){if(work)CloseThreadpoolWork(work);}
    } threads[H264E_MAX_THREADS-1];
    static void parallel(void* ctx,void (*fn)(void*),void* args[],int count){
        auto items=static_cast<Worker*>(ctx);
        for(int i=0;i<count-1;i++){
            items[i].fn=fn;items[i].arg=args[i];
            SubmitThreadpoolWork(items[i].work);
        }
        fn(args[count-1]);
        for(int i=0;i<count-1;i++)WaitForThreadpoolWorkCallbacks(items[i].work,FALSE);
    }
    int workers(int w,int h,int fps){
        unsigned n=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
        int count=1;
        // Keep small jobs single-threaded. The caller encodes the last
        // slice itself and joins all tasks before handing off the sample.
        int wanted=w*h*fps>=3840*2160*30?6:w*h*fps>1920*1080*30?4:1;
        while(count<wanted&&count+1<n&&h>=16*(count+1)){
            auto& worker=threads[count-1];
            worker.work=CreateThreadpoolWork(Worker::launch,&worker,nullptr);
            if(!worker.work)break;
            ++count;
        }
        return count==1?0:count;
    }
    static bool supports(const VideoJob& job,int w,int h){
        return job.lowMemory&&!job.gif&&w>=32&&h>=32&&w<=3840&&h<=3840&&(w<=2160||h<=2160)&&!((w|h)&1);
    }
    void close(){
        _aligned_free(encoder);_aligned_free(scratch);_aligned_free(converted);
        encoder=nullptr;scratch=nullptr;converted=nullptr;
    }
    ~CompactEncoder(){close();}
    HRESULT open(Ref<IMFSinkWriter>& sink,DWORD& stream,const WCHAR* file,const Capture& frame,const VideoJob& job){
        w=frame.w;h=frame.h;fps=job.fps;stride=(w+15)&~15u;
        const DWORD area=stride*h;
        const int bitrate=videoBitrate(w,h,fps,job.quality);
        H264E_create_param_t cfg{};
        cfg.max_threads=workers(w,h,fps);
        cfg.run_func_in_thread=parallel;cfg.token=threads;
        cfg.width=w;cfg.height=h;cfg.gop=fps*2;cfg.const_input_flag=((w|h)&15u)?1:0;
        cfg.fine_rate_control_flag=1;cfg.vbv_size_bytes=bitrate/8;
        int persistent=0,workspace=0;
        if(H264E_sizeof(&cfg,&persistent,&workspace)||persistent<=0||workspace<=0)return E_FAIL;
        encoder=(H264E_persist_t*)_aligned_malloc(persistent,64);
        scratch=(H264E_scratch_t*)_aligned_malloc(workspace,64);
        if(!encoder||!scratch)return E_OUTOFMEMORY;
        if(stride!=w){
            converted=(BYTE*)_aligned_malloc(area*3/2,64);
            if(!converted)return E_OUTOFMEMORY;
            ZeroMemory(converted,area*3/2);
        }
        if(H264E_init(encoder,&cfg))return E_FAIL;
        options.encode_speed=5;options.qp_min=10;options.qp_max=22;
        options.desired_frame_bytes=bitrate/(8*fps);
        io.stride[0]=stride;io.stride[1]=io.stride[2]=stride/2;
        Ref<IMFMediaType> video;
        CHECK(MFCreateMediaType(&video.v));
        CHECK(type(video.v,MFVideoFormat_H264,w,h,fps));
        CHECK(video->SetUINT32(MF_MT_MPEG2_PROFILE,eAVEncH264VProfile_Base));
        CHECK(video->SetUINT32(MF_MT_AVG_BITRATE,bitrate));
        CHECK(MFCreateSinkWriterFromURL(file,nullptr,nullptr,&sink.v));
        CHECK(sink->AddStream(video.v,&stream));
        CHECK(sink->SetInputMediaType(stream,video.v,nullptr));
        CHECK(sink->BeginWriting());
        started=true;
        return S_OK;
    }
    HRESULT submit(IMFSinkWriter* sink,DWORD stream,const Capture& frame,LONGLONG index,bool gap){
        const auto& matrix=w>=1280||h>576?VideoPixels::hd:VideoPixels::sd;
        BYTE* data=converted?converted:frame.pixels;
        if(!converted){
            if(frame.bpp==3)VideoPixels::convert<3,true,true,true>(data,data,w,h,matrix);
            else VideoPixels::convert<4,true,true,true>(data,data,w,h,matrix);
        }else if(frame.bpp==3)VideoPixels::convert<3,true,true>(data,frame.pixels,w,h,matrix,stride);
        else VideoPixels::convert<4,true,true>(data,frame.pixels,w,h,matrix,stride);
        io.yuv[0]=data;io.yuv[1]=data+stride*h;io.yuv[2]=io.yuv[1]+stride*h/4;
        BYTE* packet=nullptr;int length=0;
        bool key=gap||count%(2*fps)==0;
        ++count;
        options.frame_type=key?H264E_FRAME_TYPE_KEY:H264E_FRAME_TYPE_P;
        if(H264E_encode(encoder,scratch,&options,&io,&packet,&length)||!packet||length<1)return E_FAIL;
        // The encoder chooses an SPS level by picture size and VBV only.
        // Also account for the macroblocks per second at 60 Hz (Annex A).
        if(key){
            int s=length>=8&&packet[0]==0&&packet[1]==0&&packet[2]==0&&packet[3]==1?4:3;
            if(length<s+4||packet[0]||packet[1]||packet[s-1]!=1||(packet[s]&31)!=7)return E_FAIL;
            const unsigned rate=((w+15)/16)*((h+15)/16)*fps;
            const unsigned minLevel=rate>983040?52:rate>589824?51:rate>522240?50:rate>245760?42:rate>216000?40:rate>108000?32:rate>40500?31:30;
            if(packet[s+3]<minLevel)packet[s+3]=BYTE(minLevel);
        }
        Ref<IMFMediaBuffer> buffer;
        CHECK(MFCreateMemoryBuffer(length,&buffer.v));
        BYTE* dst=nullptr;
        CHECK(buffer->Lock(&dst,nullptr,nullptr));CopyMemory(dst,packet,length);
        CHECK(buffer->Unlock());CHECK(buffer->SetCurrentLength(length));
        Ref<IMFSample> sample;
        CHECK(MFCreateSample(&sample.v));CHECK(sample->AddBuffer(buffer.v));
        LONGLONG t=index*10000000/fps;
        CHECK(sample->SetSampleTime(t));CHECK(sample->SetSampleDuration((index+1)*10000000/fps-t));
        if(key)CHECK(sample->SetUINT32(MFSampleExtension_CleanPoint,TRUE));
        if(gap)CHECK(sample->SetUINT32(MFSampleExtension_Discontinuity,TRUE));
        return sink->WriteSample(stream,sample.v);
    }
};
