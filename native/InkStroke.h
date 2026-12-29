#pragma once
// Screen coordinates refer to pixel centers. Use the same path for the live
// pen, replay at a new size and drawing on a zoomed pin.
namespace PenStroke {
struct Point { double x,y; };
inline Point at(POINT p){return {double(p.x),double(p.y)};}
struct Painter {
    Surface& image;
    RECT clip;
    U rgb;
    double radius,offset;
    bool pin;
    int alpha;
    // Round caps of successive segments overlap. Blend their maximum coverage
    // against the pixel before the first touch, never against another cap.
    // The local footprint spans the widest 16px pen without a canvas-sized
    // mask. Tags disambiguate recycled slots. Fully covered pixels need none.
    struct Edge { U tag,source; };
    Edge edges[32*32]{};
    bool started=false;
    Point raw{},guide{},tip{};
    Painter(Surface& dst,RECT area,int width,U ink,bool pinned=false,int opacity=255):
        image(dst),rgb(ink&0xffffff),radius(width*.5),offset((width&1)?0:.5),pin(pinned),alpha(opacity){
        RECT bounds=dst.bounds();IntersectRect(&clip,&area,&bounds);GdiFlush();
    }
    ~Painter(){SecureZeroMemory(edges,sizeof(edges));}
    void cover(int x,int y,int coverage){
        U index=U(y)*image.w+x;
        U& out=image.pixels[index];
        U a=out&0xff000000;
        if(pin&&!a)return;
        if(coverage==255&&alpha==255){out=a|rgb;return;}
        if(!coverage||(out&0xffffff)==rgb)return;
        U bg=out;
        // A highlighter is one translucent segment, never a chain of dabs.
        if(alpha==255){
            Edge& e=edges[(y&31)*32+(x&31)];
            if(e.tag==index+1){
                if((e.source>>24)>=U(coverage))return;
                bg=e.source;
            }
            e={index+1,(bg&0xffffff)|(U(coverage)<<24)};
        }
        U t=(coverage*alpha+127)/255;
        auto channel=[&](int shift){
            return (((bg>>shift&255)*(255-t)+(rgb>>shift&255)*t+127)/255)<<shift;
        };
        out=a|channel(16)|channel(8)|channel(0);
    }
    RECT segment(Point p,Point q){
        double dx=q.x-p.x,dy=q.y-p.y,len=dx*dx+dy*dy;
        double inv=len>0?1./len:0,outer=radius+.5,inner=radius-.5;
        double cx=p.x+offset,cy=p.y+offset;
        RECT box{LONG(floor(fmin(cx,cx+dx)-outer)),LONG(floor(fmin(cy,cy+dy)-outer)),
                 LONG(ceil(fmax(cx,cx+dx)+outer))+1,LONG(ceil(fmax(cy,cy+dy)+outer))+1};
        RECT area{};
        if(!IntersectRect(&area,&clip,&box))return {};
        // On a long diagonal, visit just the strip crossing each scanline.
        double slope=dy?dx/dy:0,span=outer*(1+fabs(slope));
        for(int y=area.top;y<area.bottom;y++){
            int left=area.left,right=area.right;
            double v=y-cy;
            if(dy){
                double mid=cx+v*slope;
                if(mid+span<left||mid-span>=right)continue;
                left=int(fmax(left,mid-span));right=int(fmin(right,mid+span+1));
            }
            for(int x=left;x<right;x++){
                double u=x-cx,t=(u*dx+v*dy)*inv;
                t=t<0?0:t>1?1:t;
                double ex=u-dx*t,ey=v-dy*t,d2=ex*ex+ey*ey;
                if(d2>=outer*outer)continue;
                cover(x,y,d2<=inner*inner?255:int((outer-sqrt(d2))*255+.5));
            }
        }
        return area;
    }
    static Point follow(Point from,Point to){
        // Two short stages soften integer steps but never leave the visible
        // end more than 3px behind the cursor, even across a dropped event.
        double x=to.x-from.x,y=to.y-from.y,d2=x*x+y*y;
        double lag=d2>6.25?1.5/sqrt(d2):.6;
        return {to.x-x*lag,to.y-y*lag};
    }
    RECT add(Point p,bool last=false){
        if(!started){
            started=true;raw=guide=tip=p;
            return segment(p,p);
        }
        RECT dirty{};
        if(p.x!=raw.x||p.y!=raw.y){
            double x=p.x-raw.x,y=p.y-raw.y;
            double forward=x*(raw.x-tip.x)+y*(raw.y-tip.y);
            // Keep intentional hooks and corners in handwriting.
            if(forward<0||(forward==0&&x*x+y*y>4&&(tip.x!=raw.x||tip.y!=raw.y))){
                dirty=segment(tip,raw);guide=tip=raw;
            }
            guide=follow(guide,p);
            Point next=follow(tip,guide);
            RECT span=segment(tip,next);UnionRect(&dirty,&dirty,&span);
            tip=next;raw=p;
        }
        if(last&&(tip.x!=raw.x||tip.y!=raw.y)){
            RECT end=segment(tip,raw);UnionRect(&dirty,&dirty,&end);tip=raw;
        }
        return dirty;
    }
};
}
