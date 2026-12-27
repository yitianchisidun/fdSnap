#pragma once
// Local projections on the frozen, unshaded DIB. No OCR, window messages or
// allocations in the pointer path. Reject textured backgrounds and filled shapes.
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
namespace TextSnap {
struct Probe {
    RECT clip;
    int dpi;
    U bg=0;
    int budget=900000;
    int threshold=30;
    int px(int n)const{return MulDiv(n,dpi,96);}
    bool paper(POINT p){
        // Sample a neighborhood so a pointer on the stroke still finds the paper.
        U samples[17*13];
        for(int pass=0;pass<2;pass++){
            int step=px(2)*(pass+1),winner=0,n=0,agree=0;
            for(int y=p.y-6*step;y<=p.y+6*step;y+=step)for(int x=p.x-8*step;x<=p.x+8*step;x+=step){
                if(x<clip.left||x>=clip.right||y<clip.top||y>=clip.bottom)continue;
                U c=frame.pixels[y*frame.w+x]&0xffffff;
                samples[n++]=c;
                if(!winner)bg=c;
                winner+=((bg^c)&0xf8f8f8)?-1:1;
            }
            for(int i=0;i<n;i++)if(!different(samples[i]))agree++;
            if(n<30||agree*10<n*3)return false;
            if(agree*10>=n*6)return true;
            // Large headings can fill the small sample. Vote once more
            // with wider margins before abandoning the text candidate.
        }
        return false;
    }
    bool different(U c)const{
        return abs(int(c&255)-int(bg&255))>threshold||
               abs(int((c>>8)&255)-int((bg>>8)&255))>threshold||
               abs(int((c>>16)&255)-int(bg>>16))>threshold;
    }
    bool ink(int x,int y)const{return different(frame.pixels[y*frame.w+x]);}
    bool row(int y,int left,int right){
        if(y<clip.top||y>=clip.bottom||budget<=0)return false;
        budget-=right-left;
        int hits=0;
        for(int x=left;x<right;x++)if(ink(x,y)&&++hits>=2)return true;
        return false;
    }
    // Scan four adjacent columns in the same cache line. Compare unsigned
    // R/G/B differences independently, ignoring the DIB's reserved byte.
    struct Counts {int marks[4],runs[4];};
    void columns(Counts& result,int x,int top,int bottom)const{
#if defined(__SSE2__) || defined(_M_X64)
        auto zero=_mm_setzero_si128(),paper=_mm_set1_epi32(int(bg));
        auto limits=_mm_set1_epi32(int(0xff000000u+threshold*0x10101));
        auto marks=zero,runs=zero,lastBlank=_mm_set1_epi32(-1);
        for(int j=top;j<bottom;j++){
            auto v=_mm_loadu_si128((const __m128i*)(frame.pixels+j*frame.w+x));
            auto diff=_mm_or_si128(_mm_subs_epu8(v,paper),_mm_subs_epu8(paper,v));
            auto blank=_mm_cmpeq_epi32(_mm_subs_epu8(diff,limits),zero);
            marks=_mm_sub_epi32(marks,blank);
            runs=_mm_sub_epi32(runs,_mm_andnot_si128(blank,lastBlank));
            lastBlank=blank;
        }
        _mm_storeu_si128((__m128i*)result.marks,_mm_sub_epi32(_mm_set1_epi32(bottom-top),marks));
        _mm_storeu_si128((__m128i*)result.runs,runs);
#else
        for(int i=0;i<4;i++){
            result.marks[i]=result.runs[i]=0;bool previous=false;
            for(int j=top;j<bottom;j++){
                bool dot=ink(x+i,j);
                result.marks[i]+=dot;result.runs[i]+=dot&&!previous;previous=dot;
            }
        }
#endif
    }
    // Start on a nonempty scanline. Project down columns, allowing word spaces,
    // stopping before rules, panel edges and the gutter into the next column.
    bool line(int x,int y,int l,int r,RECT& out){
        int top=y,bottom=y+1,maxH=px(56);
        while(top>clip.top&&y-top<maxH&&row(top-1,l,r))--top;
        while(bottom<clip.bottom&&bottom-top<=maxH&&row(bottom,l,r))++bottom;
        int h=bottom-top;
        if(h<6||h>maxH||budget<=0)return false;
        int gap=hi(px(6),h*4/5),left=clip.right,right=clip.left;
        int total=0,edges=0,occupied=0;
        // Locate a seed column even when x is in a blank after an indent.
        int start=-1,distance=0x7fffffff;
        for(int i=l;i<r;i++)if(ink(i,y)&&abs(i-x)<distance){distance=abs(i-x);start=i;}
        if(start<0)return false;
        for(int dir=-1;dir<=1;dir+=2){
            int blanks=0,baseX=-4;Counts counts{};
            for(int i=dir<0?start:start+1;i>=clip.left&&i<clip.right;i+=dir){
                if((budget-=h)<=0)return false;
                if(i<baseX||i>=baseX+4){
                    baseX=limit(dir<0?i-3:i,clip.left,clip.right-4);
                    columns(counts,baseX,top,bottom);
                }
                int marks=counts.marks[i-baseX],changes=counts.runs[i-baseX];
                // Latin stems and CJK strokes can continue a pixel or two
                // above and below a shorter seed. A column divider extends
                // well past the local glyphs on both sides.
                if(marks==h){
                    int reach=hi(3,h/3);
                    if(top-reach>=clip.top&&bottom+reach<=clip.bottom){
                        int j=1;
                        while(j<=reach&&ink(i,top-j)&&ink(i,bottom+j-1))++j;
                        if(j>reach)break;
                    }
                }
                if(!marks){if(++blanks>gap)break;continue;}
                blanks=0;total+=marks;edges+=changes;occupied++;
                if(dir<0)left=i;
                right=hi(right,i+1);
            }
        }
        int w=right-left;
        if(left>start||w<hi(13,h*3/2)||occupied<w/4||total*100<w*h*4||
           total*10>w*h*7||edges<w/2||budget<=0)return false;
        // Recover accents and descenders not represented in the narrow seed.
        for(int j=0;j<=h/4&&top>clip.top&&row(top-1,left,right);j++)--top;
        for(int j=0;j<=h/4&&bottom<clip.bottom&&row(bottom,left,right);j++)++bottom;
        out={left,top,right,bottom};
        return budget>0;
    }
    bool neighbor(RECT cur,int dir,int typical,RECT& next){
        int span=hi(typical,px(10));
        int l=cur.left,r=lo(clip.right,l+span*5);
        int start=dir<0?cur.top-1:cur.bottom;
        for(int gap=0;gap<=span;gap++){
            int y=start+gap*dir;
            if(y<clip.top||y>=clip.bottom||budget<=0)return false;
            if(!row(y,l,r))continue;
            if(!gap||!line(l+typical,y,l,r,next))return false;
            int h=hgt(next);
            if(h*10<typical*6||h*10>typical*15||abs(next.left-cur.left)>span*5/2)return false;
            return dir<0?next.bottom<cur.top:next.top>cur.bottom;
        }
        return false;
    }
    bool find(POINT p,RECT& block,RECT& single){
        if(!frame.pixels||wid(clip)<20||hgt(clip)<9||!PtInRect(&clip,p)||!paper(p))return false;
        int l=hi(clip.left,p.x-px(24)),r=lo(clip.right,p.x+px(25));
        int seed=-1;
        for(int k=0;k<=px(9);k++){
            if(row(p.y-k,l,r)){seed=p.y-k;break;}
            if(k&&row(p.y+k,l,r)){seed=p.y+k;break;}
        }
        RECT center{};
        if(seed<0||!line(p.x,seed,l,r,center))return false;
        int h=hgt(center),pad=limit(h/4,2,px(6));
        if(p.x<center.left-pad||p.x>=center.right+pad)return false;
        RECT group=center;
        for(int dir=-1;dir<=1;dir+=2){
            RECT last=center,other{};
            for(int i=0;i<24&&neighbor(last,dir,h,other);i++){
                if(abs(other.left-center.left)>h*5/2)break;
                UnionRect(&group,&group,&other);
                last=other;
            }
        }
        auto expand=[&](RECT v){
            InflateRect(&v,pad+1,pad);IntersectRect(&v,&clip,&v);return v;
        };
        block=expand(group);single=expand(center);
        if(!PtInRect(&block,p))return false;
        if(!PtInRect(&single,p))single={};
        return true;
    }
};
void append(SnapPath& path,POINT p,RECT host){
    RECT area{},bounds=frame.bounds(),block{},single{};
    if(!IntersectRect(&area,&host,&bounds)||!PtInRect(&area,p))return;
    Probe probe{area,borderDpi};
    if(!probe.find(p,block,single)){
        // Faint document ink is a fallback. On a compact control a slow
        // colour ramp must not turn into a second paragraph.
        if((hgt(area)<=probe.px(52)&&wid(area)<=probe.px(380))||probe.budget<450000)return;
        probe.threshold=16;
        if(!probe.find(p,block,single))return;
    }
    auto add=[&](RECT box,int& index){
        int n=path.count;path.add(box);
        if(path.count>n)index=n;
    };
    if(IsRectEmpty(&single)||!EqualRect(&block,&single))add(block,path.paragraph);
    if(!IsRectEmpty(&single))add(single,path.line);
    // A button or compact labeled control remains the default, but the inner
    // text is reachable by wheel. Document text prefers a complete paragraph.
    if(path.paragraph<0&&path.line>0&&wid(host)<=probe.px(380)){
        bool centered=abs(single.top+single.bottom-host.top-host.bottom)<=probe.px(16);
        bool padded=single.left-host.left>=probe.px(8)&&host.right-single.right>=probe.px(8);
        if(hgt(host)<=probe.px(50)||(padded&&centered&&hgt(host)<=probe.px(86)))path.compact=true;
    }
}
}
