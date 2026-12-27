#pragma once
// Only the decorative tools need source pixels. Each stroke samples the
// immutable undo frame, never an earlier tile or the unedited desktop.
struct BrushMask {
    static constexpr int side=64,slots=24,maxRadius=24;
    struct Tile {int left,top;U data[side*side];};
    Tile* cache=nullptr;
    U* work=nullptr;
    int mode=0,size=0,cursor=0,used=0;
    size_t bytes=0;
    BrushMask()=default;
    BrushMask(const BrushMask&)=delete;
    BrushMask& operator=(const BrushMask&)=delete;
    ~BrushMask(){clear();}
    void clear(){
        if(cache){SecureZeroMemory(cache,bytes);HeapFree(GetProcessHeap(),0,cache);}
        cache=nullptr;work=nullptr;bytes=0;used=cursor=mode=0;
    }
    void begin(int styleId,int grainSize){
        clear();
        if(styleId!=1&&styleId!=2)return;
        size=limit(grainSize,4,2*maxRadius);
        int extent=side+6*(size/2);
        bytes=sizeof(Tile)*slots+(styleId==2?2*extent*extent*sizeof(U):0);
        cache=(Tile*)HeapAlloc(GetProcessHeap(),0,bytes);
        if(!cache){bytes=0;return;} // Allocation failure still draws an opaque cover.
        mode=styleId;work=(U*)(cache+slots);
    }
    void pixelate(Tile& t,const Surface& src,int right,int bottom){
        // Keep the mosaic grid anchored to the selection even for grains
        // that do not divide the tile size.
        for(int top=t.top/size*size;top<bottom;top+=size){
            for(int left=t.left/size*size;left<right;left+=size){
                int x1=lo(src.w,left+size),y1=lo(src.h,top+size);
                int r=0,g=0,b=0,n=(x1-left)*(y1-top);
                for(int y=top;y<y1;y++)for(int x=left;x<x1;x++){
                    U c=src.pixels[y*src.w+x];r+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;
                }
                U c=((r/n)<<16)|((g/n)<<8)|(b/n);
                for(int y=hi(t.top,top);y<lo(bottom,y1);y++)
                    for(int x=hi(t.left,left);x<lo(right,x1);x++)t.data[(y-t.top)*side+x-t.left]=c;
            }
        }
    }
    void blur(Tile& t,const Surface& src,int right,int bottom){
        // Three passes per axis need exactly three radii of surrounding
        // pixels. Clamp only at real image boundaries, not at tile seams.
        int r=size/2,padding=3*r;
        int x0=hi(0,t.left-padding),y0=hi(0,t.top-padding);
        int w=lo(src.w,right+padding)-x0,h=lo(src.h,bottom+padding)-y0;
        U* other=work+w*h;
        for(int pass=0;pass<6;pass++){
            bool vertical=pass&1;
            int rows=vertical?w:h,cols=vertical?h:w;
            const U* in=!pass?src.pixels+y0*src.w+x0:vertical?work:other;
            U* out=vertical?other:work;
            int readPitch=pass?w:src.w;
            int si=vertical?readPitch:1,di=vertical?w:1;
            for(int row=0;row<rows;row++){
                auto start=in+row*(vertical?1:readPitch);
                auto dest=out+row*(vertical?1:w);
                int red=0,green=0,blue=0,n=2*r+1;
                auto add=[&](int pos,int sign){
                    U c=start[limit(pos,0,cols-1)*si];
                    red+=int((c>>16)&255)*sign;green+=int((c>>8)&255)*sign;blue+=int(c&255)*sign;
                };
                for(int i=-r;i<=r;i++)add(i,1);
                for(int i=0;i<cols;i++){
                    dest[i*di]=((red/n)<<16)|((green/n)<<8)|(blue/n);
                    add(i-r,-1);add(i+r+1,1);
                }
            }
        }
        for(int y=t.top;y<bottom;y++)
            CopyMemory(t.data+(y-t.top)*side,other+(y-y0)*w+t.left-x0,(right-t.left)*sizeof(U));
    }
    const Tile& tile(const Surface& src,int x,int y){
        for(int i=0;i<used;i++)if(cache[i].left==x&&cache[i].top==y)return cache[i];
        Tile& t=cache[cursor];cursor=(cursor+1)%slots;used=lo(slots,used+1);
        t.left=x;t.top=y;
        int right=lo(src.w,x+side),bottom=lo(src.h,y+side);
        if(mode==1)pixelate(t,src,right,bottom);else blur(t,src,right,bottom);
        return t;
    }
} edit;
