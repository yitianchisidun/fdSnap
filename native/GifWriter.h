#pragma once
#include <emmintrin.h>
// Streaming GIF89a. The previous indexed image lets static regions stay off disk.
struct GifWriter {
    HANDLE file=INVALID_HANDLE_VALUE;
    BYTE* indices=nullptr;
    BYTE out[32768],block[255];
    int used=0,bytes=0,w=0,h=0,bitCount=0;
    unsigned bits=0;
    HRESULT status=S_OK;
    struct Slot {int key,code;} table[8192];
    ~GifWriter(){if(indices)HeapFree(GetProcessHeap(),0,indices);if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    void flush(){
        if(!used)return;
        DWORD n=0;
        if(SUCCEEDED(status)&&(!WriteFile(file,out,used,&n,nullptr)||n!=DWORD(used)))status=STG_E_WRITEFAULT;
        used=0;
    }
    void put(unsigned v){out[used++]=BYTE(v);if(used==sizeof(out))flush();}
    void word(unsigned n){put(n);put(n>>8);}
    void chunk(){
        if(!bytes)return;
        put(bytes);for(int i=0;i<bytes;i++)put(block[i]);bytes=0;
    }
    void code(int v,int n){
        bits|=unsigned(v)<<bitCount;bitCount+=n;
        while(bitCount>=8){block[bytes++]=BYTE(bits);bits>>=8;bitCount-=8;if(bytes==255)chunk();}
    }
    HRESULT open(const WCHAR* path,int width,int height){
        w=width;h=height;
        indices=(BYTE*)HeapAlloc(GetProcessHeap(),0,size_t(w)*h);
        if(!indices)return E_OUTOFMEMORY;
        file=CreateFileW(path,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)return HRESULT_FROM_WIN32(GetLastError());
        for(const char* c="GIF89a";*c;c++)put(*c);
        word(w);word(h);put(247);word(0);
        for(int i=0;i<216;i++){put(i/36*51);put(i/6%6*51);put(i%6*51);}
        for(int i=0;i<40;i++)for(int j=0;j<3;j++)put((i*255+19)/39);
        put(33);put(255);put(11);
        for(const char* c="NETSCAPE2.0";*c;c++)put(*c);
        put(3);put(1);word(0);put(0);
        return status;
    }
    static BYTE palette(const BYTE* src){
        int blue=src[0],g=src[1],red=src[2];
        int dr=red-g,db=blue-g;
        return BYTE(dr*dr+db*db<285?216+((red+2*g+blue)*39+510)/1020:
                    ((red+25)/51*36+(g+25)/51*6+(blue+25)/51));
    }
    HRESULT frame(const BYTE* dib,int delay,bool initial,int pixelBytes){
        const int pitch=(w*pixelBytes+3)&~3;
        int l=w,t=h,r=-1,b=-1;
        for(int y=0;y<h;y++){
            const BYTE* src=dib+(h-y-1)*pitch;
            BYTE* dst=indices+y*w;
            // Flat documents often repeat an entire scanline. Reuse the
            // exact palette row while keeping the minimal changed bounds.
            if(y&&VideoPixels::sameRows(src,src+pitch,w*pixelBytes)){
                auto above=dst-w;
                if(initial||memcmp(dst,above,w)){
                    int first=0,last=w-1;
                    if(!initial){
                        while(dst[first]==above[first])first++;
                        while(dst[last]==above[last])last--;
                    }
                    if(first<l)l=first;if(last>r)r=last;
                    if(y<t)t=y;b=y;
                    CopyMemory(dst+first,above+first,last-first+1);
                }
                continue;
            }
            for(int x=0;x<w;){
                // Quantize repeated pixels once. Fall back to the exact same
                // per-pixel path for a non-uniform group or partial row.
                int count=w-x<8?w-x:8;
                if(count==8){
                    // Compare 24-bit triples without reading past the row.
                    auto a=_mm_loadu_si128((const __m128i*)src);
                    auto second=pixelBytes==4?_mm_loadu_si128((const __m128i*)(src+16)):
                                _mm_loadu_si128((const __m128i*)(src+8));
                    if(pixelBytes==3){
                        a=VideoPixels::unpack(a);
                        second=VideoPixels::unpack(_mm_srli_si128(second,4));
                        a=_mm_and_si128(a,_mm_set1_epi32(0xffffff));
                        second=_mm_and_si128(second,_mm_set1_epi32(0xffffff));
                    }
                    auto v=_mm_shuffle_epi32(a,0);
                    auto equal=_mm_and_si128(_mm_cmpeq_epi8(a,v),_mm_cmpeq_epi8(second,v));
                    if(_mm_movemask_epi8(equal)==65535){
                        uint64_t run=uint64_t(palette(src))*0x0101010101010101ULL;
                        uint64_t prior=0;
                        if(!initial)CopyMemory(&prior,dst+x,8);
                        if(initial||prior!=run){
                            if(initial){l=0;r=w-1;}
                            else for(int i=0;i<8;i++)if(dst[x+i]!=BYTE(run)){
                                if(x+i<l)l=x+i;if(x+i>r)r=x+i;
                            }
                            CopyMemory(dst+x,&run,8);
                            if(y<t)t=y;if(y>b)b=y;
                        }
                        x+=8;src+=8*pixelBytes;continue;
                    }
                }
                for(int i=0;i<count;i++,x++,src+=pixelBytes){
                    BYTE index=palette(src);
                    if(!initial&&dst[x]==index)continue;
                    dst[x]=index;
                    if(x<l)l=x;if(x>r)r=x;if(y<t)t=y;if(y>b)b=y;
                }
            }
        }
        if(l>r)l=r=t=b=0;
        put(33);put(249);put(4);put(4);word(delay);word(0);
        put(44);word(l);word(t);word(r-l+1);word(b-t+1);put(0);
        put(8);bits=0;bitCount=0;
        int width=9,next=258,prefix=-1;
        FillMemory(table,sizeof(table),255);code(256,width);
        for(int y=t;y<=b;y++)for(int x=l;x<=r;x++){
            int pixel=indices[y*w+x];
            if(prefix<0){prefix=pixel;continue;}
            int key=prefix*256+pixel;
            unsigned at=(unsigned(key)*2654435769u)>>19;
            while(table[at].key!=-1&&table[at].key!=key)at=(at+1)&8191;
            if(table[at].key==key){prefix=table[at].code;continue;}
            code(prefix,width);
            if(next<4096){
                if(next==(1<<width))width++;
                table[at]={key,next++};
            }else{
                code(256,width);FillMemory(table,sizeof(table),255);next=258;width=9;
            }
            prefix=pixel;
        }
        code(prefix,width);
        if(next==(1<<width)&&width<12)width++;
        code(257,width);
        if(bitCount)code(0,8-bitCount);
        chunk();put(0);return status;
    }
    HRESULT finish(){
        put(59);flush();if(!CloseHandle(file))status=STG_E_WRITEFAULT;
        file=INVALID_HANDLE_VALUE;return status;
    }
};
