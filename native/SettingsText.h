#pragma once
// Cache grayscale coverage only. Glass never touches the glyph shapes.
// Pack misses into one narrow DWrite atlas with integer-pixel origins.
struct TextCache {
    struct Glyph {
        TypeLayer::Run key{};
        BYTE* coverage=nullptr;
        RECT ink{};
        unsigned stamp=0;
        bool matches(const TypeLayer::Run& b)const{
            return coverage&&b.bold==key.bold&&b.size==key.size&&b.align==key.align&&
                wid(b.bounds)==wid(key.bounds)&&hgt(b.bounds)==hgt(key.bounds)&&
                wcscmp(b.text,key.text)==0;
        }
        void clear(){
            if(coverage){HeapFree(GetProcessHeap(),0,coverage);coverage=nullptr;}
            SecureZeroMemory(&key,sizeof key);stamp=0;
        }
    } glyphs[96];
    unsigned epoch=0;
    void clear(){for(auto& a:glyphs)a.clear();}
    void draw(HDC dc,RECT zone){
        auto& layer=typeLayer;
        int count=layer.used;
        DIBSECTION img{};
        if(!count)return;
        if(GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(img),&img)!=sizeof(img)||
           !img.dsBm.bmBits||img.dsBm.bmBitsPixel!=32){layer.flush(dc,zone);return;}
        int pitch=img.dsBm.bmWidthBytes/4;
        auto pixels=(U*)img.dsBm.bmBits;
        struct Slot {Glyph* entry;RECT box;U ink;int row,col;};
        Slot slots[TypeLayer::maxRuns]{};
        int w=0,h=0;
        ++epoch;
        for(int i=0;i<count;i++){
            auto& a=layer.runs[i];RECT box=a.bounds;int n=wid(box),m=hgt(box);
            if(n<1||m<1||n>4096||m>512){layer.flush(dc,zone);return;}
            Glyph* selected=nullptr;Glyph* oldest=glyphs;
            for(auto& item:glyphs){
                if(item.matches(a)){selected=&item;break;}
                if(item.stamp<oldest->stamp)oldest=&item;
            }
            int row=-1;
            if(!selected){
                selected=oldest;selected->clear();selected->key=a;
                row=0;h=1;w=hi(w,n);
            }
            selected->stamp=epoch;slots[i]={selected,box,a.color,row};
        }
        if(h){
            // Pack short labels next to one another. A large full-width row for
            // every two-character option used to dominate cold page changes.
            int order[TypeLayer::maxRuns]{},missing=0;
            for(int i=0;i<count;i++)if(slots[i].row>=0){
                int j=missing++;
                while(j&&hgt(slots[order[j-1]].box)<hgt(slots[i].box)){order[j]=order[j-1];--j;}
                order[j]=i;
            }
            int cursor=0,line=0;h=0;
            for(int i=0;i<missing;i++){
                auto& slot=slots[order[i]];
                int width=wid(slot.box);
                if(cursor+width>w){cursor=0;h+=line;line=0;}
                slot.col=cursor;slot.row=h;
                cursor+=width;line=hi(line,hgt(slot.box));
            }
            h+=line;
            auto fallback=[&](){
                layer.used=0;
                for(int i=0;i<count;i++){
                    auto& b=slots[i];auto& a=b.entry->key;
                    layer.add(b.box,a.text,a.size,b.ink,a.bold,a.align);
                }
                clear();layer.flush(dc,zone);
            };
            // Keep D2D's backing target and the DIB small even at 300% DPI.
            // Split only between atlas rows, preserving integer glyph origins.
            for(int begin=0;begin<missing;){
                int top=slots[order[begin]].row,end=begin+1;
                while(end<missing){
                    const auto& next=slots[order[end]];
                    if(next.row!=slots[order[end-1]].row&&
                       (next.row-top+hgt(next.box))*w>150000)break;
                    ++end;
                }
                int bottom=end==missing?h:slots[order[end]].row;
                Surface raster;
                if(!raster.create(w,bottom-top)){fallback();return;}
                layer.used=0;
                for(int q=begin;q<end;q++){
                    int i=order[q];
                    auto& s=slots[i];auto& a=s.entry->key;
                    layer.add({s.col,s.row-top,s.col+wid(s.box),s.row-top+hgt(s.box)},a.text,a.size,0,a.bold,a.align);
                }
                layer.flush(raster.dc,raster.bounds(),true);GdiFlush();
                for(int q=begin;q<end;q++){
                    int i=order[q];
                    auto& s=slots[i];int width=wid(s.box),height=hgt(s.box);
                    auto& dst=s.entry->coverage;
                    // Crop transparent label margins once rather than scanning them
                    // every frame of navigation and segment motion.
                    RECT ink{width,height,0,0};
                    for(int y=0;y<height;y++){
                        auto line=raster.pixels+(s.row-top+y)*w+s.col;
                        int x=0;while(x<width&&(line[x]&255)==255)++x;
                        if(x==width)continue;
                        ink.left=lo(ink.left,x);ink.top=lo(ink.top,y);ink.bottom=y+1;
                        x=width;while(x>ink.right&&(line[x-1]&255)==255)--x;
                        ink.right=x;
                    }
                    if(IsRectEmpty(&ink))ink={};
                    s.entry->ink=ink;
                    dst=(BYTE*)HeapAlloc(GetProcessHeap(),0,hi(1,wid(ink)*hgt(ink)));
                    if(!dst){raster.clear();fallback();return;}
                    for(int y=ink.top;y<ink.bottom;y++)for(int x=ink.left;x<ink.right;x++)
                        dst[(y-ink.top)*wid(ink)+x-ink.left]=255-(raster.pixels[(s.row-top+y)*w+s.col+x]&255);
                }
                raster.clear();
                begin=end;
            }
        }
        layer.used=0;GdiFlush();
        RECT bounds{0,0,img.dsBm.bmWidth,img.dsBm.bmHeight};
        for(int i=0;i<count;i++){
            auto& s=slots[i];RECT clip;
            RECT ink=s.entry->ink;OffsetRect(&ink,s.box.left,s.box.top);
            if(!IntersectRect(&clip,&bounds,&ink))continue;
            for(int y=clip.top;y<clip.bottom;y++){
                auto alpha=s.entry->coverage+(y-ink.top)*wid(ink);
                auto dst=pixels+y*pitch;
                for(int x=clip.left;x<clip.right;x++){
                    int a=alpha[x-ink.left];
                    if(a)dst[x]=a==255?s.ink:blend(dst[x],s.ink,a);
                }
            }
        }
    }
} textCache;
