#pragma once
// All dimensions here are UI DIPs. Text is rasterized in the target DIB at the monitor DPI.
namespace Pref {
constexpr int W=796,H=510;
const WCHAR* names[]={L"通用",L"截图",L"标注",L"录屏",L"保存",L"快捷键",L"版本与更新"};
constexpr int iconIds[]={Bundle::Prefs,Bundle::Screen,Bundle::Pen,Bundle::Record,Bundle::Folder,Bundle::Keys,Bundle::Logo};
Bundle::Png sources[ARRAYSIZE(iconIds)];
Bitmap* glyph[7]{};
int page=0,over=-1,pressed=-1,focus=-1,count=0,dpi=96;
bool autoStart=false,keyboard=false,navHover=false;

bool switchState(int id){return id==20?autoStart:id==21?glass:id==23?autoUpdates:id==24?softDim:id==25?automaticText:id==27?lowMemoryVideo:ask;}
struct Hit{RECT box;int id;} hits[60];
int px(int a){return MulDiv(a,dpi,96);}
#include "SettingsGlass.h"
#include "SettingsMotion.h"
#include "SettingsText.h"
// Cache only static settings controls. Validate every source pixel before reuse.
// Do not cache any pixels from the capture overlay.
struct LensCache {
    struct Tile {
        float cx,cy,w,h;
        int count;
        Liquid::Kind kind;
        U accent;
        U* source;
    } tiles[12]{};
    void clear(){
        for(auto& t:tiles)if(t.source){HeapFree(GetProcessHeap(),0,t.source);t={};}
    }
    void draw(int id,HDC dc,float x,float y,float w,float h,float radius,float k,Liquid::Kind kind,float force,float lean,float offset=0){
        auto paint=[&](){return Liquid::lens(dc,x,y,w,h,radius,k,kind,force,lean,offset);};
        if(dc!=canvas.dc||force>0||id<0||id>=12){paint();return;}
        int pad=kind==Liquid::Thumb?7:5;
        int l=hi(0,int(x-w*.5f-pad*k)),r=lo(canvas.w,int(x+w*.5f+pad*k+1));
        int t=hi(0,int(y-h*.5f-pad*k)),b=lo(canvas.h,int(y+h*.5f+pad*k+1));
        int width=r-l,n=width*(b-t);
        if(width<2||b-t<2||n>60000){paint();return;}
        auto& a=tiles[id];GdiFlush();
        auto row=[&](int j){return canvas.pixels+(t+j)*canvas.w+l;};
        int rows=b-t;
        // Even identical background pixels can produce a different colored lens.
        U accent=Theme::tone.enabled?Theme::tone.source:0x1000000;
        if(a.source&&a.accent==accent&&a.count==n&&a.cx==x&&a.cy==y&&a.w==w&&a.h==h&&a.kind==kind){
            bool same=true;
            for(int j=0;j<rows&&same;j++)same=memcmp(row(j),a.source+width*j,width*4)==0;
            if(same){
                for(int j=0;j<rows;j++)CopyMemory(row(j),a.source+n+width*j,width*4);
                return;
            }
        }
        if(!a.source||a.count!=n){
            if(a.source)HeapFree(GetProcessHeap(),0,a.source);
            a.source=(U*)HeapAlloc(GetProcessHeap(),0,n*8);
            if(!a.source){paint();return;}
        }
        a.count=n;a.cx=x;a.cy=y;a.w=w;a.h=h;a.kind=kind;a.accent=accent;
        for(int j=0;j<rows;j++)CopyMemory(a.source+width*j,row(j),width*4);
        if(!paint()){HeapFree(GetProcessHeap(),0,a.source);a={};return;}
        for(int j=0;j<rows;j++)CopyMemory(a.source+n+width*j,row(j),width*4);
    }
} lensCache;
struct GlyphImage {
    U* rgba=nullptr;
    int width=0;
    void clear(){if(rgba)HeapFree(GetProcessHeap(),0,rgba);rgba=nullptr;width=0;}
    bool draw(int i,int x,int y,int n){
        if(n<1||x<0||y<0||x+n>canvas.w||y+n>canvas.h)return false;
        if(n!=width){
            clear();
            rgba=(U*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,n*n*4);
            if(!rgba)return false;
            Bitmap image(n,n,n*4,PixelFormat32bppARGB,(BYTE*)rgba);
            Graphics g(&image);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(PixelOffsetModeHalf);
            if(g.DrawImage(glyph[i],0,0,n,n)!=Ok){return false;}
            width=n;
        }
        GdiFlush();
        for(int v=0;v<n;v++){
            U* out=canvas.pixels+(y+v)*canvas.w+x;
            for(int u=0;u<n;u++){
                U color=rgba[v*n+u];int a=color>>24;
                if(a)out[u]=a==255?color:blend(out[u],color,a);
            }
        }
        return true;
    }
} scaledGlyph[7];
void resources(bool load){
    if(!load){textCache.clear();lensCache.clear();backdrop.clear();endMotion();canvas.clear();}
    for(int i=0;i<7;i++){
        if(!load){scaledGlyph[i].clear();sources[i].clear(glyph[i]);}
        else sources[i].load(iconIds[i],glyph[i]);
    }
}


RECT box(int x,int y,int w,int h){return {px(x),px(y),px(x+w),px(y+h)};}
namespace Find {int indexAt(POINT p);}
int hit(POINT p){
    int item=Find::indexAt(p);if(item>=0)return item;
    // Match the frame on screen, even if another timer tick is pending.
    if(paintedShift){
        RECT body=pageBody();
        if(PtInRect(&body,p))p.y-=paintedShift;
    }
    for(int i=0;i<count;i++)if(PtInRect(&hits[i].box,p))return hits[i].id;
    return -1;
}
void roundBox(HDC dc,int x,int y,int w,int h,int radius,U bg,U border=0,int alpha=255){
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    int l=px(x),t=px(y),r=px(x+w)-1,b=px(y+h)-1,d=px(radius*2)-1;
    GraphicsPath path;path.AddArc(l,t,d,d,180,90);path.AddArc(r-d,t,d,d,270,90);
    path.AddArc(r-d,b-d,d,d,0,90);path.AddArc(l,b-d,d,d,90,90);path.CloseFigure();
    SolidBrush fill(Color((U(alpha)<<24)|bg));g.FillPath(&fill,&path);
    if(border){Pen edge(Color(0xff000000|border),1.f);g.DrawPath(&edge,&path);}
}
void label(HDC dc,LPCWSTR title,int x,int y,int w,int h,int size=15,U ink=0x262a32,bool bold=false,UINT align=DT_LEFT){
    RECT r=box(x,y,w,h);
    // Keep the alignment origin and center on exactly the same device pixels.
    // Paths and user input retain their full layout bounds.
    // Keep secondary labels legible at 96 DPI without fractional layout.
    int em=px(size==13&&dpi<=108?14:size),len=lstrlenW(title);
    if(len>0&&len<=24&&title!=folder&&title!=root){
        int cut=hi(0,(hgt(r)-2*em-2)/2);
        r.top+=cut;r.bottom-=cut;
        int empty=hi(0,wid(r)-len*(em+em/3)-6);
        if(align==DT_LEFT)r.right-=empty;
        else if(align==DT_CENTER){r.left+=empty/2;r.right-=empty/2;}
        else if(align==DT_RIGHT)r.left+=empty;
    }
    typeLayer.add(r,title,em,ink,bold,align);
}
void toggleFace(HDC dc,int id,int y){
    float k=dpi/96.f;
    auto now=clockMs();
    bool live=gesture.id==id;
    float h=live?gesture.force(now):0;
    float v=live?gesture.value(now):float(switchState(id));
    float bias=live?gesture.lean*h:0;
    int center=y+34;
    float x=708.5f+17*v;
    // A single continuous rail stays visible through the moving lens.
    float tint=Liquid::smooth((v-.15f)/.70f);
    roundBox(dc,694,center-10,46,21,10,Liquid::mix(0xd3d3d7,Theme::primary(0x303036),tint));
    if(frosted){
        float width=25+h*(18+2.5f*fabsf(bias)),height=16+14*h;
        lensCache.draw(id-20,dc,x*k,(center+.45f)*k,width*k,height*k,height*k*.5f,k,Liquid::Thumb,h,bias,2*Liquid::unit(v)-1);
    }else roundBox(dc,int(x-12.5f+.5f),center-8,25,17,8,0xffffff);
}
constexpr int swatchFirst=70,swatchLast=swatchFirst+Theme::count;
constexpr int swatchX=405,swatchY=289,swatchStep=37;
bool swatch(int id){return id>=swatchFirst&&id<=swatchLast;}
struct PreviewTone {
    Theme::Tone saved=Theme::tone;
    int choice=Theme::slot;
    const U* colors=Theme::colors;
    explicit PreviewTone(bool preview){
        if(!preview)return;
        if(Ink::appearance){choice=Ink::index;colors=Ink::draft;}
        else if(gesture.down&&swatch(pressed)&&swatch(over))choice=over-swatchFirst-1;
        else return;
        if(choice<0)Theme::tone={};
        else if(!saved.enabled||saved.source!=colors[choice])Theme::tone=Theme::make(colors[choice]);
    }
    ~PreviewTone(){Theme::tone=saved;}
};
constexpr int keyRows=Keys::rowsPerPage;
int keyCount(){
    int n=0;for(auto& b:Keys::items)if(b.tab==Keys::tab)n++;
    return n;
}
void stopListening(){
    listening=false;Keys::hint[0]=0;Keys::error=false;Keys::heldMods=0;
}
void acceptKey(UINT vk,UINT mods){
    if(!listening||(!Keys::gesture(Keys::target)&&Keys::modifier(vk)))return;
    if(Keys::gesture(Keys::target))mods=0;
    if(vk==VK_ESCAPE&&!mods)stopListening();
    else{
        UINT value=Keys::chord(vk,mods|Keys::heldMods);
        if((vk==VK_DELETE||vk==VK_BACK)&&!(mods|Keys::heldMods))value=0;
        if(Keys::assign(Keys::target,value))listening=false;
    }
    partial=false;InvalidateRect(prefs,nullptr,FALSE);
}
Keys::WheelSteps keyWheel;
void scrollKeys(int step){
    int last=(keyCount()-1)/keyRows;
    Keys::offset=limit(Keys::offset+step,0,last);
    stopListening();keyboard=false;over=-1;partial=false;
    InvalidateRect(prefs,nullptr,FALSE);
}
#include "SettingsSearch.h"
}
void drawPrefs(HDC dc){
    using namespace Pref;
    Liquid::Flow refraction;
    bool refreshNav=navHover;navHover=false;
    bool animatedFrame=!Find::active&&dc==canvas.dc&&partial&&frosted==glassAllowed()&&!keyboard;
    // An expose event can reuse a settled private DIB with no re-rasterization.
    static bool settled=false;
    bool stable=dc==canvas.dc&&!slide.active&&gesture.id<0&&!keyboard;
    // The picker is an owned popup. It can update these two swatches while
    // keyboard focus and every other preference in the cached DIB stay unchanged.
    if(stable&&settled&&animatedFrame&&!refreshNav){
        if(page==2){
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            for(int i=0;i<2;i++){
                float r=px(12)*.42f;
                SolidBrush fill(Color(0xff000000u|Ink::current(i!=0)));
                g.FillEllipse(&fill,px(403+181*i)-r,px(425)-r,r*2,r*2);
            }
        }
        return;
    }
    settled=stable;
    bool rail=animatedFrame&&(tabId(gesture.id)||slide.active||refreshNav)&&(!slide.active||arriving.dc);
    bool segmentOnly=animatedFrame&&segStart(gesture.id)>=0&&!slide.active&&page==3;
    bool tabsOnly=animatedFrame&&!slide.active&&page==5&&segStart(gesture.id)==200;
    bool compact=rail||segmentOnly||tabsOnly;
    if(animatedFrame&&toggleId(gesture.id)&&!slide.active){
        for(int i=0;i<count;i++)if(hits[i].id==gesture.id){
            RECT a=motionArea();
            fillSolid(dc,a,groupColor);
            toggleFace(dc,gesture.id,MulDiv(hits[i].box.top,96,dpi)-1);
            return;
        }
    }
    if(!compact)count=0;
    const auto now=clockMs();
    const float k=dpi/96.f;
    PreviewTone preview(page==0);
    auto target=[&](int id,int x,int y,int w,int h){if(!compact)hits[count++]={box(x,y,w,h),id};};
    auto icon=[&](int i,int x,int y,int n){
        if(!glyph[i])return;
        if(dc==canvas.dc&&scaledGlyph[i].draw(i,px(x),px(y),px(n)))return;
        Graphics g(dc);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.DrawImage(glyph[i],px(x),px(y),px(n),px(n));
    };
    auto button=[&](int id,LPCWSTR title,int x,int y,int w,int h,bool main=false){
        if(id==52||id==53)target(id,x-39,y-4,w+39,h+8);
        else target(id,x,y,w,h);
        bool live=gesture.id==id;
        float p=live?gesture.force(now):0;
        float shift=live?gesture.displacement*p:0;
        int dx=int(roundf(shift)),z=int(p*1.7f);
        int r=lo(h/2,main?17:9);
        if(frosted){
            if(!main)roundBox(dc,x+dx,y,w,h,r,over==id?0xd8d9df:0xe2e3e8,0,212);
            refraction.follow((x+shift+w*.5f)*k,(y+h*.5f)*k,(w+4*p)*k,(h+4*p)*k,k,p,shift*.26f);
            lensCache.draw(main?7:id==22?8:9,dc,(x+shift+w*.5f)*k,(y+h*.5f)*k,(w+4*p)*k,(h+4*p)*k,
                         (r+2*p)*k,k,main?Liquid::Primary:Liquid::Key,p,live?tanhf((gesture.contact-x-w*.5f)/float(w)*2.f+shift*.35f):0.f);
        }else{
            U fill=main?(over==id?Theme::tint(0x46484e,202):Theme::primary(0x292a30)):over==id?0xdcdce1:0xe7e7eb;
            roundBox(dc,x+z+dx,y+z,w-2*z,h-2*z,r-z,fill);
        }
        label(dc,title,x+dx,y,w,h,(main||w<40)?15:14,main?0xffffff:0x27292e,main,DT_CENTER);
    };
    auto hoverLens=[&](int id,int x,int y,int w,int h,int radius){
        if(over!=id&&pressed!=id)return;
        float p=pressed==id?1.f:0.f;
        MenuStyle::highlight(dc,(x+w*.5f)*k,(y+h*.5f)*k,(w-2*p)*k,(h-2*p)*k,
                             radius*k,k,frosted,false,p,gesture.id==id?gesture.lean:0.f);
    };
    auto shortcutTabs=[&](){
        roundBox(dc,220,75,546,36,18,0xeeeeF1);
        bool slidingTabs=segStart(gesture.id)==200;
        float index=slidingTabs?gesture.value(now):float(Keys::tab);
        float lift=slidingTabs?gesture.force(now):0;
        float left=223+90*index;
        if(frosted){
            float flow=slidingTabs?gesture.flow(now):0;
            float cx=(left+45)*k,cy=93*k,w=(90+(9+9*fabsf(flow))*lift)*k,h=(30+8*lift)*k;
            Liquid::lens(dc,cx,cy,w,h,h*.5f,k,Liquid::Segment,lift,flow);
            refraction.follow(cx,cy,w,h,k,lift,flow);
        }else roundBox(dc,int(left+.5f),78,90,30,15,0xffffff);
        for(int i=0;i<6;i++){
            int x=223+90*i;
            bool active=Keys::tab==i;
            target(200+i,x,75,90,36);
            if(!active&&!slidingTabs)hoverLens(200+i,x,78,90,30,15);
            label(dc,Keys::groups[i],x,74,90,36,14,active?Theme::ink(0x19191e):0x54545c,active,DT_CENTER);
        }
    };
    if(tabsOnly){
        RECT a=motionArea();
        fillSolid(dc,a,paperColor);
        shortcutTabs();textCache.draw(dc,a);refraction.apply(dc,true);return;
    }
    auto segment=[&](int id,int y,LPCWSTR name,int n,const WCHAR** options,int chosen,int width){
        if(!segmentOnly&&*name)label(dc,name,237,y,145,68);
        int x=741-n*width;
        roundBox(dc,x-3,y+18,n*width+6,32,16,0xe4e4e9);
        bool live=segStart(gesture.id)==id;
        float v=live?gesture.value(now):float(chosen);
        float pressure=live?gesture.force(now):0;
        if(frosted){
            float flow=live?gesture.flow(now):0;
            float span=(width+pressure*(width*.16f+10*fabsf(flow)))*k,height=(27+pressure*10)*k;
            refraction.follow((x+width*(v+.5f))*k,(y+34)*k,span,height,k,pressure,flow);
            lensCache.draw(id==40?10:11,dc,(x+width*(v+.5f))*k,(y+34)*k,span,height,height*.5f,k,
                         Liquid::Segment,pressure,flow);
        }else roundBox(dc,x+int(roundf(v*width)),y+21,width,26,13,0xffffff);
        for(int i=0;i<n;i++){
            int l=x+i*width;
            target(id+i,l,y+15,width,38);
            bool on=i==chosen;
            // Keep label origins stationary. The moving surface handles the optical displacement.
            label(dc,options[i],l,y,width,68,14,on?Theme::ink(0x1e1e22):0x414146,on,DT_CENTER);
        }
    };
    if(segmentOnly){
        RECT a=motionArea();
        fillSolid(dc,a,groupColor);
        const WCHAR* rates[]={L"15",L"24",L"30",L"60"};const WCHAR* levels[]={L"720p",L"1080p",L"原尺寸"};
        if(segStart(gesture.id)==40)segment(40,119,L"",4,rates,rate,62);
        else segment(44,187,L"",3,levels,quality,83);
        textCache.draw(dc,a);refraction.apply(dc,true);return;
    }
    RECT navArea=box(0,76,198,315);
    if(rail){
        if(frosted)BitBlt(dc,0,navArea.top,wid(navArea),hgt(navArea),backdrop.dc,0,navArea.top,SRCCOPY);
        else{SetDCBrushColor(dc,RGB(242,242,245));FillRect(dc,&navArea,(HBRUSH)GetStockObject(DC_BRUSH));}
    }else if(!drawBackdrop(dc)){
        Graphics g(dc);g.Clear(Color(255,255,255,255));
        SolidBrush flat(Color(255,242,242,245));g.FillRectangle(&flat,0,0,px(198),px(H));
    }
    if(!rail){
        icon(6,24,14,22);label(dc,L"fdSnap",54,9,113,31,17,0x22242a,true);
        Find::draw(dc,now);
    }
    Liquid::Flow navLens{};
    if(!Find::active){
        float nav=navPosition(now);
        float pressure=tabId(gesture.id)?gesture.force(now):0;
        float travel=slide.active?sinf(slide.phase(now)*3.141593f):0;
        float cy=98.5f+nav*44;
        if(frosted){
            float h=36+pressure*6+travel*7;
            float lensForce=Liquid::unit(pressure+travel*.86f);
            refraction.follow(99*k,cy*k,(162+pressure*6)*k,h*k,k,lensForce,0,
                slide.active?(page>slide.previous?travel:-travel):gesture.lean);
            // The navigation rail is already diffused. Draw the thin shell once,
            // then pass its background, icon and label through the same moving lens.
            float w=(162+pressure*6)*k;
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            float left=99*k-w*.5f,top=(cy-h*.5f)*k,d=(22+14*lensForce)*k;
            float right=left+w,bottom=top+h*k;
            GraphicsPath pill;
            pill.AddArc(left,top,d,d,180.f,90.f);pill.AddArc(right-d,top,d,d,270.f,90.f);
            pill.AddArc(right-d,bottom-d,d,d,0.f,90.f);pill.AddArc(left,bottom-d,d,d,90.f,90.f);pill.CloseFigure();
            SolidBrush shade(Color(7,31,36,46));
            g.TranslateTransform(0.f,1.45f*k);g.FillPath(&shade,&pill);g.ResetTransform();
            SolidBrush body(Theme::paint(Theme::tint(0x444447,105),int(23+6*lensForce)));g.FillPath(&body,&pill);
            {
                LinearGradientBrush rim(PointF(left,top),PointF(left+w,top+d),
                    Color(int(118+96*lensForce),255,255,255),Color(int(46+56*lensForce),255,255,255));
                Pen edge(&rim,k*.95f);g.DrawPath(&edge,&pill);
            }
        }else roundBox(dc,18,int(cy-18),162,36,10,MenuStyle::selection());
        // Only the traveling selector bends ink. At rest all glyphs remain on their native grid.
        navLens=refraction;refraction={};
        for(int i=0;i<7;i++){
            int y=79+i*44;
            target(10+i,13,y,166,39);
            if(over==10+i&&fabsf(nav-i)>.85f&&!gesture.down)
                MenuStyle::focusLight(dc,99*k,(y+19.5f)*k,162*k,35*k,11*k,false,frosted);
            if(i<6)icon(i,32,y+10,18);
            else{
                Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
                Pen ink(Color(48,54,65),1.5f*dpi/96.f);
                ink.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
                g.DrawEllipse(&ink,px(34),px(y+12),px(15),px(15));
                g.DrawLine(&ink,px(41),px(y+19),px(41),px(y+23));
                g.DrawLine(&ink,px(41),px(y+16),px(41)+1,px(y+16));
            }
            if(i==6&&page!=6&&Online::unread()){
                Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
                SolidBrush dot(Color(252,63,65));
                g.FillEllipse(&dot,158.f*k,(y+16.f)*k,7.f*k,7.f*k);
            }
            label(dc,names[i],62,y-1,114,39,15,page==i?Theme::ink(0x202126):0x202126,page==i);
        }
    }
    if(rail){textCache.draw(dc,navArea);navLens.apply(dc,true);transition(dc,now,true);return;}
    button(100,L"开始截图",24,405,150,34,true);
    target(101,23,451,152,37);
    hoverLens(101,23,451,152,33,13);
    label(dc,L"退出程序",23,449,152,37,13,over==101?Theme::ink(MenuStyle::ink):mutedInk,false,DT_CENTER);
    label(dc,names[page],222,19,306,38,20,0x1b1b1f,true);
    Keys::Label key(Keys::Start);
    auto title=[&](LPCWSTR name,int y){label(dc,name,223,y-2,500,22,14,0x29292d,true);};
    auto group=[&](int y,int rows){
        roundBox(dc,220,y,546,68*rows,14,groupColor);
        for(int i=1;i<rows;i++){
            auto r=box(237,y+68*i,510,1);
            r.bottom=r.top+1;
            fillSolid(dc,r,0xe3e3e7);
        }
    };
    auto row=[&](int y,LPCWSTR first,LPCWSTR second){
        label(dc,first,237,y+10,350,24,15,0x1e1e21);
        label(dc,second,237,y+33,355,22,13,mutedInk);
    };
    auto toggle=[&](int id,int y){
        target(id,224,y+1,534,66);
        toggleFace(dc,id,y);
    };
    auto note=[&](LPCWSTR msg,int y){label(dc,msg,224,y,540,24,13,mutedInk);};
    auto adjust=[&](int id,int y,LPCWSTR name,int v){
        int code=60+(id-30)/2;
        bool live=gesture.id==code;
        float at=live?gesture.value(now):current(code),power=live?gesture.force(now):0;
        if(live)v=brushReading(code,at);
        target(code,391,y+14,176,40);
        int mid=y+34,end=408+int(roundf(143*at));
        roundBox(dc,408,mid-2,143,4,2,0xd3d3da);
        if(end-408>3)roundBox(dc,408,mid-2,end-408,4,2,Theme::primary(0x37373d));
        if(frosted){
            float width=(22+12*power)*k,height=(15+10*power)*k;
            Liquid::lens(dc,end*k,mid*k,width,height,height*.5f,k,Liquid::Thumb,power,gesture.lean);
            refraction.follow(end*k,mid*k,width,height,k,power,gesture.lean);
        }else roundBox(dc,end-9,mid-9,18,18,9,0xffffff,0xb1b9c3);
        label(dc,name,237,y,158,68);WCHAR txt[24];StringCchPrintfW(txt,24,code==64?L"%d 秒":L"%d px",v);
        label(dc,txt,613,y,88,68,15,0x262b35,false,DT_CENTER);
        button(id,L"−",580,y+19,32,30);button(id+1,L"+",706,y+19,32,30);
    };
    if(page==0){
        title(L"启动与外观",88);group(119,3);
        row(119,L"登录时启动 fdSnap",L"启动后在系统托盘中运行");toggle(20,119);
        row(187,L"液态玻璃",GlassHealth::fallback?L"渲染过慢或资源不足，已自动关闭":L"让侧栏、工具栏和菜单呈现半透明效果");toggle(21,187);
        WCHAR custom[32];
        int choice=preview.choice;
        LPCWSTR name=L"石墨 · 默认";
        if(choice>=0){
            name=Theme::names[choice];
            if(preview.colors[choice]!=Theme::defaults[choice]){
                StringCchPrintfW(custom,32,L"自定 · #%06X",preview.colors[choice]);name=custom;
            }
        }
        row(255,L"颜色风格",name);
        for(int i=0;i<=Theme::count;i++){
            int id=swatchFirst+i,x=swatchX+i*swatchStep;
            target(id,x-18,swatchY-19,swatchStep,38);
            U color=i?preview.colors[i-1]:Theme::graphite;
            float press=swatch(gesture.id)&&(gesture.down?over==id:gesture.id==id)?gesture.force(now):0;
            float radius=(11.5f+(over==id?1.f:0.f)+press*1.5f)*k;
            float cx=float(px(x)),cy=float(px(swatchY));
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            SolidBrush fill(Theme::paint(color));
            g.FillEllipse(&fill,cx-radius,cy-radius,2*radius,2*radius);
            Pen edge(Color(40,23,24,31),k);
            g.DrawEllipse(&edge,cx-radius,cy-radius,2*radius,2*radius);
        }
        if(frosted&&swatch(gesture.id)){
            float press=gesture.force(now);
            float x=Liquid::greater(swatchX,Liquid::lesser(swatchX+Theme::count*swatchStep,gesture.contact));
            float target=swatchX+(Theme::slot+1)*swatchStep;
            if(!gesture.down)x=target+(x-target)*press;
            if(press>.01f)Liquid::lens(dc,x*k,swatchY*k,(32+9*press)*k,33*k,16.5f*k,k,Liquid::Clear,press,gesture.lean);
        }
        {
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            U color=Theme::slot<0?Theme::graphite:preview.colors[Theme::slot];
            Theme::check(g,color,float(px(swatchX+(Theme::slot+1)*swatchStep)),float(px(swatchY)),k);
        }
        button(54,L"自定…",660,273,84,32);
        title(L"常用设置",342);
        roundBox(dc,220,371,546,110,14,groupColor);
        auto divider=box(237,426,510,1);divider.bottom=divider.top+1;fillSolid(dc,divider,0xe3e3e7);
        label(dc,L"截图快捷键",237,371,140,55);
        if(Keys::items[Keys::Start].value&&!hot)label(dc,L"已被占用",383,371,145,55,13,0xb53027);
        button(51,key.text,563,383,178,32);
        label(dc,L"默认保存位置",237,426,116,55);
        label(dc,folder,366,426,275,55,13,mutedInk,false,DT_RIGHT);
        button(22,L"更改…",659,438,85,32);
    }else if(page==1){
        title(L"选区",88);group(119,3);
        WCHAR desc[232];
        row(119,L"调暗选区外的画面",L"自动预选窗口、控件、段落或文字行");toggle(24,119);
        row(187,L"直接选择文字",L"识别完成后，拖选文字即可复制");toggle(25,187);
        adjust(38,255,L"延时截图",delaySeconds);
        StringCchPrintfW(desc,232,L"%s  开始或取消倒计时，也可单击托盘图标取消",Keys::Label(Keys::DelayShot).text);
        label(dc,desc,224,338,390,32,13,mutedInk);
        button(106,L"开始倒计时",619,337,135,34);
        title(L"选区操作",387);
        StringCchPrintfW(desc,232,L"滚轮切换段落和单行     %s  切换吸附     %s  上次选区",Keys::Label(Keys::Snap).text,Keys::Label(Keys::Recall).text);
        note(desc,414);
        StringCchPrintfW(desc,232,L"复制所选  %s     复制为单行  %s     复制全部  %s",Keys::Label(Keys::Copy).text,Keys::Label(Keys::Single).text,Keys::Label(Keys::Text).text);
        note(desc,440);
        note(L"文字仅在本机识别。添加遮盖后，已识别的文字会被清除。",466);
    }else if(page==2){
        title(L"笔画和文字",88);group(119,5);
        adjust(30,119,L"画笔线宽",thickness);adjust(32,187,L"文字大小",txtSize);
        adjust(34,255,L"马赛克笔刷大小",diam);adjust(36,323,L"马赛克粒度",grain);
        label(dc,L"常用颜色",237,391,147,68);
        for(int i=0;i<2;i++){
            int l=386+181*i;
            Ink::rainbow(dc,px(l+17),px(425),px(12),i!=0);
            button(52+i,i?L"遮盖颜色…":L"标注颜色…",l+39,409,130,32);
        }
        WCHAR help[136];
        if(Keys::items[Keys::Constrain].value){
            StringCchPrintfW(help,136,L"选择矩形或椭圆后，按住 %s 可绘制正方形或圆。",Keys::Label(Keys::Constrain).text);
            note(help,465);
        }
    }else if(page==3){
        const WCHAR* rates[]={L"15",L"24",L"30",L"60"};const WCHAR* levels[]={L"720p",L"1080p",L"原尺寸"};
        title(L"视频",88);group(119,3);segment(40,119,L"帧率 (fps)",4,rates,rate,62);segment(44,187,L"清晰度",3,levels,quality,83);
        row(255,L"优先节省内存",L"视频使用 CPU 编码，文件可能更大。也适用于 GIF");toggle(27,255);
        title(L"录制快捷键",336);group(365,2);
        row(365,L"暂停或继续",L"录制时可右击托盘图标");
        button(56,Keys::Label(Keys::Pause).text,563,383,178,32);
        row(433,L"停止并保存",L"也可单击托盘图标停止。仅录制画面");
        button(57,Keys::Label(Keys::Stop).text,563,451,178,32);
    }else if(page==4){
        title(L"图片和视频",88);group(119,2);
        row(119,L"每次保存时询问位置",L"关闭后将自动保存到默认位置");toggle(26,119);
        label(dc,L"默认保存位置",237,197,280,24,15,0x1e1e21);
        label(dc,folder,237,220,286,22,13,mutedInk);
        button(55,L"打开目录",538,204,97,34);button(22,L"更改…",645,204,97,34);
        note(L"支持 PNG、MP4 和 GIF。自动保存不会覆盖同名文件。",273);
    }else if(page==6){
        title(L"软件更新",88);group(119,4);
        row(119,L"当前版本",L"Windows x64   ·   预览版");
        label(dc,L"" FDSNAP_VERSION_TEXT,595,119,143,68,16,0x303641,true,DT_RIGHT);
        row(187,L"自动检查更新",Online::automaticStatus());toggle(23,187);
        WCHAR status[144];Online::status(status);
        row(255,L"在线更新",status);button(Online::buttonId(),Online::button(),607,272,135,34);
        row(323,L"本地更新",L"选择 .fdsnap 更新包，验证签名和版本");
        button(102,L"选择更新包…",607,340,135,34);
        button(104,L"查看发布记录",224,409,135,34);
        if(Online::offer()&&!Online::running())button(105,L"跳过此版本",607,409,135,34);
        label(dc,L"安装位置",224,454,75,30,13,mutedInk);
        label(dc,testing?L"D:\\Apps\\fdSnap":root,302,454,455,30,13,mutedInk);
    }else{
        shortcutTabs();
        int n=keyCount(),firstRow=keyRows*Keys::offset,rows=lo(n-firstRow,keyRows);
        int lastPage=(n-1)/keyRows;
        roundBox(dc,220,124,546,rows*40,14,groupColor);
        for(int i=0,index=0;i<Keys::Count;i++){
            auto& b=Keys::items[i];if(b.tab!=Keys::tab)continue;
            int r=index++-firstRow;if(r<0||r>=rows)continue;
            int y=124+40*r;
            if(r){RECT line=box(237,y,512,1);line.bottom=line.top+1;fillSolid(dc,line,0xe2e2e6);}
            bool active=listening&&Keys::target==i;
            bool blocked=Keys::duplicate(i,b.value)>=0||(i<Keys::Stop&&b.value&&!Keys::globals[i].active&&!testing);
            label(dc,b.title,237,y,218,40,14,0x1d1d22);
            if(blocked)label(dc,L"冲突",430,y,57,40,13,0xb53027,true,DT_RIGHT);
            if(b.initial!=b.value){
                target(400+i,493,y+2,62,36);
                hoverLens(400+i,495,y+5,58,30,10);
                label(dc,L"还原",493,y,62,40,13,over==400+i?0x16161a:mutedInk,false,DT_CENTER);
            }
            Keys::Label key(i);
            button(300+i,active?L"按下快捷键…":key.text,563,y+6,178,28,active);
        }
        if(listening){
            const WCHAR* names[]={L"Ctrl",L"Alt",L"Shift",Keys::gesture(Keys::target)?L"空格":L"Esc",L"清除",L"取消"};
            const UINT bits[]={MOD_CONTROL,MOD_ALT,MOD_SHIFT};
            for(int i=0;i<6;i++)button(220+i,names[i],221+92*i,416,83,30,i<3&&(Keys::heldMods&bits[i]));
        }else if(lastPage>0){
            WCHAR status[56];StringCchPrintfW(status,56,L"第 %d / %d 页",Keys::offset+1,lastPage+1);
            label(dc,status,225,412,180,34,13,mutedInk);
            if(Keys::offset>0)button(211,L"上一页",569,415,92,29);
            if(Keys::offset<lastPage)button(212,L"下一页",671,415,92,29);
        }
        LPCWSTR guide=listening&&Keys::gesture(Keys::target)?L"选择一个按住时使用的键，再配合鼠标操作。按 Esc 取消。":listening?L"直接按下组合键，或先点修饰键再按主键。按 Esc 取消。":
            Keys::tab==0?L"点击右侧按键更改。全局快捷键可用 Ctrl、Alt 组合键或功能键。":
            L"点击右侧按键更改。按 Delete 清除，滚动鼠标滚轮翻页。";
        label(dc,Keys::hint[0]?Keys::hint:guide,224,453,542,34,13,Keys::error?0xb53027:mutedInk);
    }
    // The controls share the content header. Only its empty space is draggable.
    for(int i=0;i<2;i++){
        int id=110+i,x=696+i*42;
        target(id,x,20,36,36);
        hoverLens(id,x,20,36,36,12);
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen line(Color(49,55,66),1.45f*dpi/96.f);
        line.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        if(!i)g.DrawLine(&line,px(x+12),px(38),px(x+24),px(38));
        else{
            g.DrawLine(&line,px(x+13),px(33),px(x+23),px(43));
            g.DrawLine(&line,px(x+23),px(33),px(x+13),px(43));
        }
    }
    target(Find::field,17,43,164,32);
    if(Find::destination>=0){
        for(int i=0;i<count;i++)if(hits[i].id==Find::destination){focus=i;break;}
        Find::destination=-1;
    }
    bool movingSelection=segStart(gesture.id)>=0;
    if(!movingSelection)refraction.apply(dc);
    // Bend the moving search surface before compositing the small result
    // labels. Keep glyphs on their native pixel grid on both paint paths.
    if(Find::active)Find::movingLens.apply(dc);
    textCache.draw(dc,box(0,0,W,H));
    navLens.apply(dc,true);
    if(movingSelection)refraction.apply(dc,true);
    transition(dc,now);
    if(keyboard&&focus>=0&&focus<count){
        auto rect=hits[focus].box;
        if(rect.left>=px(205)&&rect.top>=px(63))OffsetRect(&rect,0,paintedShift);
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        float x=rect.left+k,y=rect.top+k,w=wid(rect)-2*k,h=hgt(rect)-2*k;
        float d=Liquid::lesser(18*k,Liquid::lesser(w,h));
        GraphicsPath path;
        path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);path.CloseFigure();
        Pen glow(Theme::paint(Theme::ink(0x595f73),36),4.f*k);
        g.DrawPath(&glow,&path);
        Pen edge(Theme::paint(Theme::ink(0x555c69),163),1.3f*k);
        g.DrawPath(&edge,&path);
    }
}

namespace Pref {
bool segmentFrame(int id){
    return partial&&!keyboard&&!Find::active&&!slide.active&&!arrival.active&&page==3&&
           id>=40&&id<=46&&(gesture.id<0||segStart(gesture.id)==segStart(id))&&
           (over<0||(over>=40&&over<=46));
}
void disableGlass(bool slow){
    GlassHealth::request(false);GlassHealth::fallback=slow;
    frosted=backdropFailed=false;
    endMotion();backdrop.clear();lensCache.clear();
    if(prefs){
        if(GetCapture()==prefs)ReleaseCapture();
        InvalidateRect(prefs,nullptr,FALSE);
    }
    if(!rememberSoon())say(prefs,L"偏好未能写入，本次仍然有效。");
}
constexpr UINT_PTR displayTimer=0x4f13;
bool resizing=false;
}
void useSetting(int action){
    using namespace Pref;
    partial=segmentFrame(action)&&segStart(gesture.id)==segStart(action);
    if(action>=220&&action<=225&&listening){
        const UINT bits[]={MOD_CONTROL,MOD_ALT,MOD_SHIFT};
        if(action<=223&&Keys::gesture(Keys::target)){
            const UINT hold[]={VK_CONTROL,VK_MENU,VK_SHIFT,VK_SPACE};
            if(Keys::assign(Keys::target,hold[action-220]))listening=false;
        }
        else if(action<=222){Keys::heldMods^=bits[action-220];Keys::hint[0]=0;Keys::error=false;}
        else if(action==225)stopListening();
        else if(Keys::assign(Keys::target,action==223?Keys::chord(VK_ESCAPE,Keys::heldMods):0))listening=false;
        InvalidateRect(prefs,nullptr,FALSE);return;
    }
    stopListening();
    if(action==Find::field){Find::open();return;}
    if(action==Find::clear){Find::reset();return;}
    if(action>=Find::result){Find::choose(action-Find::result);return;}
    keyWheel={};Find::visited(action);
    if(action==51||action==56||action==57){
        Find::choose(Find::base+(action==51?Keys::Start:action==56?Keys::Pause:Keys::Stop));
        return;
    }
    if(action>=200&&action<=205){Keys::tab=action-200;Keys::offset=0;keyboard=false;}
    else if(action==211||action==212){scrollKeys(action==211?-1:1);return;}
    else if(action>=300&&action<300+Keys::Count){Keys::target=action-300;listening=true;}
    else if(action>=400&&action<400+Keys::Count){int id=action-400;Keys::assign(id,Keys::items[id].initial);}
    if(action>=200){InvalidateRect(prefs,nullptr,FALSE);return;}
    if(action==54){
        endMotion();
        POINT at{px(702),px(swatchY)};ClientToScreen(prefs,&at);
        Ink::show(prefs,at,false,false,true);return;
    }
    if(action==52||action==53){POINT at{px(action==52?490:670),px(428)};ClientToScreen(prefs,&at);Ink::show(prefs,at,false,action==53);return;}
    if(action==55){openSaveFolder(prefs);return;}
    if(action==110){ShowWindow(prefs,SW_MINIMIZE);return;}
    if(action==111){ShowWindow(prefs,SW_HIDE);return;}
    if(action==102){if(!Online::running()&&!Online::installing)Update::launch();else say(prefs,L"请先结束在线更新。");return;}
    if(action==103||(action>=107&&action<=109)){if(action==Online::buttonId())Online::action();return;}
    if(action==104){
        if(!testing&&INT_PTR(ShellExecuteW(prefs,L"open",L"https://github.com/yitianchisidun/fdSnap/releases",nullptr,nullptr,SW_SHOWNORMAL))<=32)
            say(prefs,L"无法打开发布页，请检查默认浏览器。");
        return;
    }
    if(action==105){Online::skip();return;}
    if(action==106){if(host&&!testing)PostMessageW(host,WM_COMMAND,kDelay,0);return;}
    if(action>=10&&action<=16){changePage(action-10);}
    else if(action==100)PostMessageW(host,WM_COMMAND,kStart,0);
    else if(action==101)PostMessageW(host,WM_CLOSE,0,0);
    else {
        if(action==20){
            if(!startup(!autoStart)){say(prefs,L"无法修改登录启动，请检查是否存在其他版本的快捷方式。");return;}
            autoStart=!autoStart;
        }
        if(brushTrack(action))brushValue(action)=brushReading(action,gesture.at);
        if(swatch(action))Theme::select(action-swatchFirst-1);
        if(action==21){
            GlassHealth::request(!glass);
            if(glass)GlassHealth::arm();
        }
        if(action==22&&!chooseFolder())return;
        if(action==23)Online::toggle();
        if(action==24)softDim=!softDim;
        if(action==25){automaticText=!automaticText;Pins::refreshText();}
        if(action==26)ask=!ask;
        if(action==27)lowMemoryVideo=!lowMemoryVideo;
        int sign=action%2?1:-1;
        if(action==30||action==31)thickness=limit(thickness+sign,1,16);
        if(action==32||action==33)txtSize=limit(txtSize+sign,12,96);
        if(action==34||action==35)diam=limit(diam+sign*2,6,160);
        if(action==36||action==37)grain=limit(grain+sign,4,48);
        if(action==38||action==39)delaySeconds=limit(delaySeconds+sign,1,60);
        if(action>=40&&action<=43)rate=action-40;
        if(action>=44&&action<=46)quality=action-44;
        if(!rememberSoon())say(prefs,L"偏好未能写入，本次仍然有效。");
    }
    if(partial&&segStart(action)>=0)refreshMotion(prefs);
    else InvalidateRect(prefs,nullptr,FALSE);
}
POINT constrainSettings(POINT p,RECT work,int width,int height){
    return {limit(p.x,work.left,work.right-width),limit(p.y,work.top,work.bottom-height)};
}
int settingsDpi(int requested,RECT work){
    return limit(requested,72,hi(72,lo(384,lo(MulDiv(wid(work)-36,96,Pref::W),MulDiv(hgt(work)-72,96,Pref::H)))));
}
void resizeSettings(HWND w,int requested,int x,int y,const RECT* suggested=nullptr){
    using namespace Pref;
    if(resizing)return;
    MONITORINFO m{sizeof(m)};
    HMONITOR target=suggested?MonitorFromRect(suggested,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST);
    if(!GetMonitorInfoW(target,&m))return;
    resizing=true;
    dpi=settingsDpi(requested,m.rcWork);
    RECT a=box(0,0,W,H);
    int width=wid(a),height=hgt(a);
    if(x==CW_USEDEFAULT){x=m.rcWork.left+(wid(m.rcWork)-width)/2;y=m.rcWork.top+(hgt(m.rcWork)-height)/2;}
    COLORREF noBorder=0xfffffffe;
    DwmSetWindowAttribute(w,34,&noBorder,sizeof noBorder);
    DWORD curved=2;
    bool nativeCorners=SUCCEEDED(DwmSetWindowAttribute(w,33,&curved,sizeof curved));
    if(!nativeCorners){
        HRGN shape=CreateRoundRectRgn(0,0,width+1,height+1,px(22),px(22));
        if(shape&&!SetWindowRgn(w,shape,FALSE))DeleteObject(shape);
    }
    POINT pos=constrainSettings({x,y},m.rcWork,width,height);
    SetWindowPos(w,nullptr,pos.x,pos.y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    resizing=false;
    InvalidateRect(w,nullptr,FALSE);
}
HWND createPreferences(LPCWSTR cls){
    return CreateWindowExW(WS_EX_APPWINDOW,cls,L"fdSnap 设置",WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,0,0,Pref::W,Pref::H,nullptr,nullptr,instance,nullptr);
}
namespace Pref {
// Opening uses a temporary source for the opacity change. Tab transitions
// only retain a narrow strip at the clipped edge.
void stepArrival(ULONGLONG now){
    if(!arrival.active)return;
    float t=float(now-arrival.start)/Arrival::duration;
    float p=Arrival::progress(t);
    int shift=int(roundf(px(12)*(1-p)));
    int opacity=255-int(roundf(34*(1-p)));
    if(t<1&&shift==arrival.shift&&opacity==arrival.opacity)return;
    RECT body=pageBody();
    if(shift!=arrival.shift||opacity!=arrival.opacity){
        fillSolid(canvas.dc,body,paperColor);
        int h=hgt(body)-shift;
        BLENDFUNCTION mix{AC_SRC_OVER,0,BYTE(opacity),0};
        if(opacity==255||!GdiAlphaBlend(canvas.dc,body.left,body.top+shift,wid(body),h,
                                       arriving.dc,0,0,wid(body),h,mix))
            BitBlt(canvas.dc,body.left,body.top+shift,wid(body),h,arriving.dc,0,0,SRCCOPY);
        paintedShift=arrival.shift=shift;arrival.opacity=opacity;
        InvalidateRect(prefs,&body,FALSE);
    }
    // Only the brand mark scales. Text stays on its native pixel grid.
    if(glyph[6]){
        RECT a=box(20,11,30,31);
        if(frosted&&backdrop.dc)BitBlt(canvas.dc,a.left,a.top,wid(a),hgt(a),backdrop.dc,a.left,a.top,SRCCOPY);
        else fillSolid(canvas.dc,a,0xf2f2f5);
        float scale=.8f+.20f*p+.048f*sinf(3.14159f*Liquid::unit(t));
        int n=(!shift&&opacity==255)?px(22):int(roundf(px(22)*scale));
        int x=px(24)+(px(22)-n)/2,y=px(14)+(px(22)-n)/2+shift/4;
        if(n!=px(22)||!scaledGlyph[6].draw(6,x,y,n)){
            Graphics g(canvas.dc);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);g.DrawImage(glyph[6],x,y,n,n);
        }
        InvalidateRect(prefs,&a,FALSE);
    }
    if(t>=1||(!shift&&opacity==255)){
        stopClock();arrival={};arriving.clear();paintedShift=0;
    }
}
void beginArrival(){
    arrival.pending=false;
    RECT a=pageBody();
    if(!animated()||gesture.id>=0||slide.active||keyboard||
       canvas.w<a.right||canvas.h<a.bottom)return;
    if(!arriving.create(wid(a),hgt(a))||
       !BitBlt(arriving.dc,0,0,wid(a),hgt(a),canvas.dc,a.left,a.top,SRCCOPY)){
        arriving.clear();return;
    }
    schedule();
    if(!ticking&&!simulated){arriving.clear();return;}
    arrival.active=true;arrival.start=clockMs();
    stepArrival(arrival.start);
}
void interruptArrival(){
    if(!arrival.active&&!arrival.pending)return;
    endMotion();InvalidateRect(prefs,nullptr,FALSE);
}
}
void showSettings(bool launch=false){
    Delay::cancel();
    if(Notice::attached){SetForegroundWindow(Notice::attached);return;}
    static bool firstPresentation=true;
    if(IsWindowVisible(screen)||recording)return;
    if(glass&&MenuStyle::available())GlassHealth::arm();
    if(!prefs){
        prefs=createPreferences(L"fdPrefs");
        if(!prefs)return;
        auto query=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
        HDC dc=GetDC(prefs);int dpi=query?query(prefs):GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(prefs,dc);
        resizeSettings(prefs,dpi,CW_USEDEFAULT,0);
    }
    Pref::Find::close();Pref::endMotion();Pref::resources(true);Pref::autoStart=exists(startLink);
    Pref::pressed=Pref::over=Pref::focus=-1;Pref::keyboard=false;Pref::stopListening();
    Pref::arrival.pending=launch&&firstPresentation&&!IsWindowVisible(prefs)&&motion()&&!MenuStyle::needsSystemUI();
    firstPresentation=false;
    ShowWindow(prefs,SW_RESTORE);SetForegroundWindow(prefs);SetFocus(prefs);
    RedrawWindow(prefs,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
}
LRESULT CALLBACK prefProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_CREATE)Keys::commandWindow(w);
    using namespace Pref;
    POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(m==WM_NCCALCSIZE)return 0;
    if(m==WM_WINDOWPOSCHANGED&&lp){
        auto flags=((WINDOWPOS*)lp)->flags;
        if((flags&(SWP_NOMOVE|SWP_NOSIZE))!=(SWP_NOMOVE|SWP_NOSIZE))Notice::follow(w);
    }
    if(m==WM_NCHITTEST){
        ScreenToClient(w,&pt);
        return (pt.y>=0&&pt.y<px(72)&&hit(pt)<0)?HTCAPTION:HTCLIENT;
    }
    if(m==WM_NCLBUTTONDBLCLK&&wp==HTCAPTION)return 0;
    if(m==WM_ERASEBKGND)return TRUE;
    if((m==WM_SHOWWINDOW&&wp)||(m==WM_ACTIVATE&&LOWORD(wp)!=WA_INACTIVE)){
        // A minimized HWND may have lost both the compositor surface and
        // the private DIB. Never treat the first exposure as a partial update.
        if(!canvas.dc||!IsWindowVisible(w))partial=false;
        if(!glyph[0])resources(true);
        InvalidateRect(w,nullptr,FALSE);
    }
    if(m==WM_CTLCOLOREDIT&&Find::edit&&(HWND)lp==Find::edit){
        auto dc=(HDC)wp;
        SetTextColor(dc,RGB(34,36,42));SetBkColor(dc,RGB(250,250,250));SetDCBrushColor(dc,RGB(250,250,250));
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    if(m==WM_COMMAND&&Find::active&&(HWND)lp==Find::edit&&HIWORD(wp)==EN_CHANGE){
        GetWindowTextW(Find::edit,Find::query,ARRAYSIZE(Find::query));
        Find::filter();Find::refresh();return 0;
    }
    if(m==WM_TIMER&&wp==Find::timer){
        if(!Find::moving(clockMs()))KillTimer(w,Find::timer);
        Find::refresh();return 0;
    }
    if(m==WM_SETFOCUS&&page==6&&!testing&&Online::unread())InvalidateRect(w,nullptr,FALSE);
    if(m==WM_SETFOCUS&&Find::active&&Find::edit){SetFocus(Find::edit);return 0;}
    if(m==WM_DESTROY&&w==prefs){endMotion();Find::teardown();}
    if(m==WM_SHOWWINDOW&&!wp){keyWheel={};Find::teardown();typeLayer.release();resources(false);listening=false;}
    if(m==WM_DISPLAYCHANGE){
        frames.monitor=nullptr;
        // Virtual outputs can disappear without a DPI change. Collapse
        // notifications until the work areas and the new topology settle.
        if(!SetTimer(w,displayTimer,140,nullptr))PostMessageW(w,WM_TIMER,displayTimer,0);
        return 0;
    }
    if(m==WM_TIMER&&wp==displayTimer){
        KillTimer(w,displayTimer);
        if(!resizing&&!IsIconic(w)){
            RECT bounds{};
            if(GetWindowRect(w,&bounds)){
                if(GetCapture()==w)ReleaseCapture();
                endMotion();textCache.clear();lensCache.clear();backdrop.clear();canvas.clear();
                frosted=false;count=0;over=-1;
                auto query=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
                resizeSettings(w,query?query(w):dpi,bounds.left,bounds.top,&bounds);
                Find::position();
            }
        }
        return 0;
    }
    if(m==WM_DPICHANGED){
        if(resizing||!lp)return 0;
        if(GetCapture()==w)ReleaseCapture();
        textCache.clear();lensCache.clear();endMotion();backdrop.clear();canvas.clear();
        count=0;over=-1;frosted=false;
        auto r=(RECT*)lp;resizeSettings(w,HIWORD(wp),r->left,r->top,r);Find::position();return 0;
    }
    if(m==WM_TIMER&&wp==motionTimer){
        if(arrival.active){stepArrival(clockMs());return 0;}
        if(!ticking)return 0;
        tick(clockMs());refreshMotion(w);return 0;
    }
    if(m==WM_SIZE){
        if(wp==SIZE_MINIMIZED){
            endMotion();canvas.clear();backdrop.clear();lensCache.clear();textCache.clear();
            typeLayer.release();return 0;
        }
        partial=false;InvalidateRect(w,nullptr,FALSE);
        if(wp==SIZE_RESTORED&&IsWindowVisible(w)&&!resizing)UpdateWindow(w);
        return 0;
    }
    if(m==WM_PAINT){
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);
        if(IsIconic(w)||wid(r)<1||hgt(r)<1){EndPaint(w,&ps);return 0;}
        bool measured=glassAllowed();
        auto before=measured?clockMs():0;
        bool ready=false;
        bool reuse=canvas.dc&&canvas.w==wid(r)&&canvas.h==hgt(r);
        if(!reuse){
            if(arrival.active||slide.active)endMotion();
            partial=false;navHover=false;
        }
        if(reuse||canvas.create(wid(r),hgt(r))){
            RECT rail=box(8,40,180,357);
            bool searchOnly=reuse&&partial&&Find::active&&!arrival.active&&ps.rcPaint.left>=rail.left&&ps.rcPaint.right<=rail.right&&
                            ps.rcPaint.top>=rail.top&&ps.rcPaint.bottom<=rail.bottom&&glassAllowed()==frosted;
            if(searchOnly){
                if(frosted)BitBlt(canvas.dc,rail.left,rail.top,wid(rail),hgt(rail),backdrop.dc,rail.left,rail.top,SRCCOPY);
                else fillSolid(canvas.dc,rail,0xf2f2f5);
                Find::draw(canvas.dc,clockMs());Find::movingLens.apply(canvas.dc);
                textCache.draw(canvas.dc,rail);
            }else if(!arrival.active){
                drawPrefs(canvas.dc);partial=true;
                if(arrival.pending)beginArrival();
            }
            auto a=ps.rcPaint;
            ready=BitBlt(dc,a.left,a.top,wid(a),hgt(a),canvas.dc,a.left,a.top,SRCCOPY)!=FALSE;
        }
        if(!ready){
            // The application suppresses background erasure. Paint the client
            // directly if a display switch or allocation failure lost its DIB.
            partial=false;drawPrefs(dc);
        }
        if(Notice::attached&&w==prefs)Notice::shade(dc,r,Notice::card,dpi);
        EndPaint(w,&ps);
        if(ready&&page==6&&!testing&&GetForegroundWindow()==w&&!IsIconic(w)&&IsWindowVisible(w))Online::viewed();
        if(measured&&glass){
            if(!ready||backdropFailed||GlassHealth::slow(clockMs()-before))disableGlass(true);
            else if(frosted){
                if(GlassHealth::pending){
                    GlassHealth::pending=false;
                    if(!rememberSoon())say(prefs,L"偏好未能写入，本次仍然有效。");
                }
                if(GlassHealth::armed&&!SetTimer(host,GlassHealth::timer,900,nullptr))GlassHealth::settle();
            }
        }
        return 0;
    }
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN||m==WM_MOUSEWHEEL||m==WM_NCLBUTTONDOWN||
       m==WM_SETTINGCHANGE||m==WM_THEMECHANGED||m==WM_DWMCOLORIZATIONCOLORCHANGED)interruptArrival();
    if(m==WM_SETTINGCHANGE||m==WM_THEMECHANGED||m==WM_DWMCOLORIZATIONCOLORCHANGED){
        partial=false;InvalidateRect(w,nullptr,FALSE);
    }
    if(m==WM_CLOSE){ShowWindow(w,SW_HIDE);return 0;}
    if(m==WM_MOUSEWHEEL&&Find::active){Find::wheel(GET_WHEEL_DELTA_WPARAM(wp));return 0;}
    if(m==WM_MOUSEWHEEL&&page==5&&!listening&&pressed<0){
        int pages=keyWheel.consume(GET_WHEEL_DELTA_WPARAM(wp));
        if(pages)scrollKeys(pages);
        return 0;
    }
    if(m==WM_MOUSEMOVE){
        if(pressed>=0){
            track(pt);
            if(swatch(pressed)){over=hit(pt);partial=false;}
            refreshMotion(w);return 0;
        }
        int id=hit(pt);SetCursor(LoadCursorW(nullptr,id>=0?IDC_HAND:IDC_ARROW));
        TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,w,0};TrackMouseEvent(&leave);
        if(arrival.active){
            if(over!=id&&id>=0&&clockMs()-arrival.start>65)interruptArrival();
            else return 0;
        }
        if(over!=id){
            bool searchOnly=Find::active&&Find::inRail(over)&&Find::inRail(id);
            navHover=partial&&!keyboard&&!Find::active&&(gesture.id<0||tabId(gesture.id))&&
                tabId(id)&&(over<0||tabId(over));
            bool noHover=segmentFrame(id)&&over>=40&&over<=46;
            over=id;
            if(noHover)return 0;
            if(navHover){
                RECT zone=box(0,76,198,315);
                InvalidateRect(w,slide.active?nullptr:&zone,FALSE);
            }else if(searchOnly)Find::refresh();
            else{partial=false;InvalidateRect(w,nullptr,FALSE);}
        }
        return 0;
    }
    if(m==WM_MOUSELEAVE){partial=false;over=-1;InvalidateRect(w,nullptr,FALSE);return 0;}
    if(m==WM_LBUTTONDOWN){
        int targetId=hit(pt);
        if(Find::active&&targetId<Find::result&&targetId!=Find::clear&&targetId!=Find::field){
            Find::close();if(pt.x<px(198)&&pt.y<px(397))return 0;
        }
        bool interrupted=arrival.active&&paintedShift!=0;
        interruptArrival();
        partial=segmentFrame(targetId)||(partial&&!keyboard&&!Find::active&&tabId(targetId)&&
                (gesture.id<0||tabId(gesture.id))&&(over<0||tabId(over)));
        keyboard=false;pressed=targetId;
        if(pressed>=0){
            over=pressed;startGesture(pressed,pt);
            gesture.caughtOpening=interrupted;gesture.pressPoint=pt;
            if(!simulated){SetCapture(w);if(!Find::active)SetFocus(w);}
            if(partial&&segStart(targetId)>=0)refreshMotion(w);
            else InvalidateRect(w,nullptr,FALSE);
        }
        return 0;
    }
    if(m==WM_LBUTTONUP&&pressed>=0){
        int a=pressed,next=hit(pt);track(pt);
        // A press near the moving bottom of a row must not activate the
        // neighbour when settling removes the visual offset on mouse-up.
        if(gesture.caughtOpening&&abs(pt.x-gesture.pressPoint.x)<px(4)&&
           abs(pt.y-gesture.pressPoint.y)<px(4))next=a;
        int action=next==a?a:-1;
        if(swatch(a)&&swatch(next))action=next;
        else if(brushTrack(a))action=a;
        else if(toggleId(a)&&gesture.dragged&&gesture.anchor>=681){
            action=(gesture.at>=.5f)!=switchState(a)?a:-1;
        }else if(segStart(a)>=0&&segStart(next)==segStart(a))action=next;
        else if(tabId(a)&&gesture.dragged){
            action=pt.x>=0&&pt.x<px(198)&&pt.y>=px(68)&&pt.y<px(392)?
                   10+int(roundf(gesture.at)):10+page;
        }
        pressed=-1;
        if(!simulated)ReleaseCapture();
        partial=segmentFrame(action);
        if(action>=0)useSetting(action);
        if(gesture.id>=0)releaseGesture();
        over=next;
        if(partial&&gesture.id>=0)refreshMotion(w);else InvalidateRect(w,nullptr,FALSE);
        return 0;
    }
    if(((m==WM_CAPTURECHANGED||m==WM_CANCELMODE)&&pressed>=0)||m==WM_KILLFOCUS){
        partial=false;pressed=-1;gesture={};listening=false;InvalidateRect(w,nullptr,FALSE);
        if(m==WM_CANCELMODE&&!simulated&&GetCapture()==w)ReleaseCapture();
    }
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){
        partial=false;
        if(pressed>=0){if(wp==VK_ESCAPE){pressed=-1;releaseGesture();if(!simulated)ReleaseCapture();InvalidateRect(w,nullptr,FALSE);}return 0;}
        if(listening){
            if(!(lp&(1LL<<30)))acceptKey(UINT(wp),Keys::mods());
            return 0;
        }
        if(Keys::event(Keys::Settings,wp)==Keys::Search){interruptArrival();Find::open();return 0;}
        if(wp==VK_ESCAPE){if(Find::active)Find::close();else ShowWindow(w,SW_HIDE);return 0;}
        if(page==5&&(wp==VK_PRIOR||wp==VK_NEXT)){keyWheel={};scrollKeys(wp==VK_PRIOR?-1:1);return 0;}
        if(keyboard&&focus>=0&&focus<count&&segStart(hits[focus].id)>=0&&
           (wp==VK_LEFT||wp==VK_RIGHT||wp==VK_HOME||wp==VK_END)){
            int first=segStart(hits[focus].id),n=first==40?4:first==44?3:6;
            int old=hits[focus].id-first;
            int next=wp==VK_HOME?0:wp==VK_END?n-1:limit(old+(wp==VK_RIGHT?1:-1),0,n-1);
            if(old==next)return 0;
            focus+=next-old;
            startGesture(first+next,{hits[focus].box.left,hits[focus].box.top});
            useSetting(first+next);keyboard=true;releaseGesture();
            return 0;
        }
        if(keyboard&&focus>=0&&focus<count&&swatch(hits[focus].id)&&(wp==VK_LEFT||wp==VK_RIGHT)){
            int next=focus+(wp==VK_LEFT?-1:1);
            if(next>=0&&next<count&&swatch(hits[next].id)){focus=next;useSetting(hits[focus].id);}
            return 0;
        }
        if(keyboard&&focus>=0&&focus<count&&brushTrack(hits[focus].id)&&(wp==VK_LEFT||wp==VK_RIGHT)){
            int id=hits[focus].id;
            useSetting(30+(id-60)*2+(wp==VK_RIGHT));return 0;
        }
        if(wp==VK_TAB&&count){
            bool back=GetKeyState(VK_SHIFT)<0;
            if(focus<0||focus>=count)focus=back?count-1:0;
            else focus=(focus+(back?-1:1)+count)%count;
            keyboard=true;InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(wp==VK_UP||wp==VK_DOWN){keyboard=true;useSetting(10+(page+(wp==VK_UP?6:1))%7);return 0;}
        if(wp==VK_SPACE||wp==VK_RETURN){
            if(keyboard&&focus>=0&&focus<count&&!(lp&(1LL<<30))&&!brushTrack(hits[focus].id))
                useSetting(hits[focus].id);
            return 0;
        }
    }
    return DefWindowProcW(w,m,wp,lp);
}
int settingsSample(){
    using namespace Pref;testing=true;hot=true;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    StringCchCopyW(folder,kMax,L"图片\\fdSnap");resources(true);
    for(auto item:glyph)if(!item||!item->GetWidth()||!item->GetHeight())return 424;
    for(int i=0;i<7;i++){
        page=i;SaveTask result{};
        if(!result.pixels.create(px(W),px(H)))return 60;
        drawPrefs(result.pixels.dc);GdiFlush();
        if(hit({px(40),px(98+i*44)})!=10+i)return 61;
        StringCchPrintfW(result.path,kMax,L"fdSnap-settings-%d.png",i);
        if(!writePng(&result))return 62;result.pixels.clear();
    }
    if(glass)return 67;
    WNDCLASSW spec{};spec.lpfnWndProc=prefProc;spec.lpszClassName=L"fdSnapTestWindow";spec.hInstance=instance;
    if(!RegisterClassW(&spec))return 81;
    HWND hidden=createPreferences(spec.lpszClassName);
    if(!hidden||IsWindowVisible(hidden)||(GetWindowLongW(hidden,GWL_STYLE)&WS_CAPTION))return 82;
    auto zone=[&](int x,int y){
        POINT p{px(x),px(y)};ClientToScreen(hidden,&p);
        return SendMessageW(hidden,WM_NCHITTEST,0,MAKELPARAM(p.x,p.y));
    };
    RECT left{-1920,0,0,1080},main{0,0,1920,1040};
    POINT p=constrainSettings({-1400,132},left,W,H);
    if(p.x!=-1400||p.y!=132||settingsDpi(96,left)!=96)return 831;
    p=constrainSettings(p,main,W,H);
    if(p.x!=0||p.y!=132||settingsDpi(96,main)!=96||settingsDpi(192,main)!=182)return 832;
    if(GlassHealth::slow(5)||GlassHealth::slow(60)||GlassHealth::slow(58)||
       GlassHealth::slow(20)||GlassHealth::slow(70)||GlassHealth::slow(80)||
       !GlassHealth::slow(60)||GlassHealth::slow(1)||!GlassHealth::slow(240))return 833;
    GlassHealth::request(true);
    if(!PreferenceIO::snapshot()||!wcsstr(PreferenceIO::buf,L"glassOptIn=0"))return 834;
    GlassHealth::pending=false;
    if(!PreferenceIO::snapshot()||!wcsstr(PreferenceIO::buf,L"glassOptIn=1"))return 835;
    disableGlass(true);
    if(glass||!GlassHealth::fallback||frosted||backdrop.dc||ticking)return 836;
    GlassHealth::request(false);
    int scales[]={96,120,144,192};
    glass=true;
    for(int i=0;i<7;i++){
        page=i;SaveTask row{};
        if(!row.pixels.create(px(W),px(H)))return 63;
        drawPrefs(row.pixels.dc);GdiFlush();
        StringCchPrintfW(row.path,kMax,L"fdSnap-page-%d.png",i);
        if(i==1&&(hit({px(490),px(289)})!=64||hit({px(722),px(289)})!=39||hit({px(681),px(352)})!=106))return 758;
        if(i==6&&(hit({px(702),px(219)})!=23||hit({px(674),px(288)})!=103||hit({px(674),px(357)})!=102))return 759;
        if(i==4&&(hit({px(586),px(221)})!=55||hit({px(694),px(221)})!=22))return 634;
        if(!writePng(&row))return 68;
        if(i==6){
            Online::offered=FDSNAP_VERSION_WORD+65536;Online::state=Online::Available;
            StringCchCopyW(Online::lastCheck,ARRAYSIZE(Online::lastCheck),L"上次自动检查  08/16 14:35  ·  发现新版本");
            drawPrefs(row.pixels.dc);GdiFlush();
            if(hit({px(675),px(289)})!=109||hit({px(675),px(427)})!=105)return 764;
            StringCchCopyW(row.path,kMax,L"fdSnap-update-sample.png");
            if(!writePng(&row))return 68;
            page=0;drawPrefs(row.pixels.dc);GdiFlush();
            StringCchCopyW(row.path,kMax,L"fdSnap-update-nav.png");
            if(!writePng(&row))return 68;
            page=6;Online::state=Online::Idle;Online::offered=0;Online::lastCheck[0]=0;
        }
        row.pixels.clear();
    }
    page=0;
    for(int scale:scales){
        dpi=scale;SaveTask shot{};
        if(!shot.pixels.create(px(W),px(H)))return 63;
        drawPrefs(shot.pixels.dc);GdiFlush();
        SetWindowPos(hidden,nullptr,30,30,px(W),px(H),SWP_NOACTIVATE|SWP_NOZORDER);
        RECT window,client;GetWindowRect(hidden,&window);GetClientRect(hidden,&client);
        if(wid(window)!=wid(client)||hgt(window)!=hgt(client)||zone(714,38)!=HTCLIENT||
           zone(756,38)!=HTCLIENT||zone(330,38)!=HTCAPTION||zone(75,105)!=HTCLIENT)return 83;
        if(!typeLayer.verified||!typeLayer.local)return 64;
        if(!frosted)return 78;
        if(luminance(shot.pixels.pixels[px(141)*px(W)+px(585)])<155)return 79;
        if(hit({px(710),px(212)})!=21)return 65;
        for(int id=swatchFirst;id<=swatchLast;id++)
            if(hit({px(swatchX+(id-swatchFirst)*swatchStep),px(swatchY)})!=id)return 479;
        if(hit({px(702),px(swatchY)})!=54||hit({px(702),px(453)})!=22)return 480;
        if(luminance(shot.pixels.pixels[px(221)*px(W)+px(728)])<232||
           luminance(shot.pixels.pixels[px(422)*px(W)+px(45)])>105)return 84;
        if(hit({px(714),px(38)})!=110||hit({px(756),px(38)})!=111||hit({px(390),px(38)})!=-1)return 80;
        StringCchPrintfW(shot.path,kMax,L"fdSnap-settings-glass-%d.png",MulDiv(dpi,100,96));
        if(!writePng(&shot))return 68;
        shot.pixels.clear();
    }
    DestroyWindow(hidden);UnregisterClassW(spec.lpszClassName,instance);
    dpi=96;glass=false;
    SaveTask off{};if(!off.pixels.create(W,H))return 69;
    drawPrefs(off.pixels.dc);GdiFlush();
    bool disabled=!frosted&&!backdrop.dc&&luminance(off.pixels.pixels[141*W+585])>230;
    off.pixels.clear();resources(false);return disabled?0:70;
}
