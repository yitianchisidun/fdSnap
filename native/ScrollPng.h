#pragma once
// Stream the stitched rows. Horizontal captures are stored transposed;
// convert in small tiles instead of allocating a second full-size DIB.
namespace ScrollPng {
template<class T> struct Com {
    T* p=nullptr;
    ~Com(){if(p)p->Release();}
    T* operator->(){return p;}
};
struct Chunk {
    BYTE* data=nullptr;
    ~Chunk(){if(data)HeapFree(GetProcessHeap(),0,data);}
};
bool encode(SaveTask& task,LPCWSTR temp){
    Com<IWICImagingFactory> factory;
    Com<IWICStream> file;
    Com<IWICBitmapEncoder> encoder;
    Com<IWICBitmapFrameEncode> frame;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                               IID_IWICImagingFactory,(void**)&factory.p))||
       FAILED(factory->CreateStream(&file.p))||
       FAILED(file->InitializeFromFilename(temp,GENERIC_WRITE))||
       FAILED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder.p))||
       FAILED(encoder->Initialize(file.p,WICBitmapEncoderNoCache))||
       FAILED(encoder->CreateNewFrame(&frame.p,nullptr))||FAILED(frame->Initialize(nullptr)))return false;
    const auto& src=task.pixels;
    const bool sideways=task.options.turns==1;
    const int width=sideways?src.h:src.w,height=sideways?src.w:src.h;
    WICPixelFormatGUID format=GUID_WICPixelFormat24bppBGR;
    if(FAILED(frame->SetSize(width,height))||FAILED(frame->SetPixelFormat(&format))||
       !IsEqualGUID(format,GUID_WICPixelFormat24bppBGR))return false;
    int pitch=3*width,rows=lo(64,hi(1,524288/pitch));
    Chunk chunk;
    chunk.data=(BYTE*)HeapAlloc(GetProcessHeap(),0,pitch*rows);
    if(!chunk.data)return false;
    for(int y=0;y<height;y+=rows){
        int n=lo(rows,height-y);
        if(sideways){
            for(int x=0;x<width;x++){
                auto srcRow=src.pixels+(task.options.mirrorX?x:width-1-x)*src.w+y;
                for(int k=0;k<n;k++)CopyMemory(chunk.data+k*pitch+3*x,srcRow+k,3);
            }
        }else{
            for(int k=0;k<n;k++){
                auto srcRow=src.pixels+(y+k)*(task.stride/4);
                for(int x=0;x<width;x++)CopyMemory(chunk.data+k*pitch+3*x,srcRow+x,3);
            }
        }
        if(FAILED(frame->WritePixels(n,pitch,n*pitch,chunk.data)))return false;
        if(task.progress)InterlockedExchange(task.progress,MulDiv(y+n,98,height));
    }
    return SUCCEEDED(frame->Commit())&&SUCCEEDED(encoder->Commit());
}
bool save(SaveTask& task){
    WCHAR temp[kMax];
    if(FAILED(StringCchPrintfW(temp,kMax,L"%s.%lu.%llu.tmp",task.path,GetCurrentProcessId(),GetTickCount64())))return false;
    HANDLE file=CreateFileW(temp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    CloseHandle(file);
    HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    bool ok=(SUCCEEDED(init)||init==RPC_E_CHANGED_MODE)&&encode(task,temp);
    if(SUCCEEDED(init))CoUninitialize();
    if(ok&&MoveFileExW(temp,task.path,MOVEFILE_WRITE_THROUGH|(task.replace?MOVEFILE_REPLACE_EXISTING:0)))return true;
    DeleteFileW(temp);
    return false;
}
}
