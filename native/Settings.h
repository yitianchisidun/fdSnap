#pragma once
// All dimensions here are UI DIPs. Text is rasterized in the target DIB at the monitor DPI.
namespace Pref {
constexpr int W=796,H=510;
const WCHAR* names[]={L"通用",L"截图",L"标注",L"录屏",L"保存",L"快捷键",L"版本与更新"};
const WCHAR* files[]={L"prefs",L"screen",L"pen",L"record",L"folder",L"keys",L"fdSnap"};
Bitmap* glyph[7]{};
int page=0,over=-1,pressed=-1,focus=-1,count=0,dpi=96;
bool autoStart=false,keyboard=false;

bool switchState(int id){return id==20?autoStart:id==21?glass:id==23?snap:id==24?softDim:id==25?automaticText:ask;}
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
        if(a.source&&a.count==n&&a.cx==x&&a.cy==y&&a.w==w&&a.h==h&&a.kind==kind){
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
        a.count=n;a.cx=x;a.cy=y;a.w=w;a.h=h;a.kind=kind;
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
        if(!load){scaledGlyph[i].clear();delete glyph[i];glyph[i]=nullptr;}
        else if(!glyph[i]){
            WCHAR path[kMax];StringCchPrintfW(path,kMax,L"%sassets\\%s.png",root,files[i]);glyph[i]=Bitmap::FromFile(path);
        }
    }
}


RECT box(int x,int y,int w,int h){return {px(x),px(y),px(x+w),px(y+h)};}
int hit(POINT p){for(int i=0;i<count;i++)if(PtInRect(&hits[i].box,p))return hits[i].id;return -1;}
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
    int em=px(size),len=lstrlenW(title);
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
    float x=709+18*v;
    // A single continuous rail stays visible through the moving lens.
    float tint=Liquid::smooth((v-.15f)/.70f);
    roundBox(dc,692,center-11,52,23,12,Liquid::mix(0xccced2,0x303238,tint));
    if(frosted){
        float width=30+h*(18+2.5f*fabsf(bias)),height=18+14*h;
        lensCache.draw(id-20,dc,x*k,(center+.45f)*k,width*k,height*k,height*k*.5f,k,Liquid::Thumb,h,bias,2*Liquid::unit(v)-1);
    }else roundBox(dc,int(x-15+.5f),center-9,30,18,9,0xffffff);
}
void chord(WCHAR* out,UINT mods=keyMods,UINT code=keyCode){
    StringCchPrintfW(out,80,L"%s%s%s%c",mods&MOD_CONTROL?L"Ctrl + ":L"",mods&MOD_ALT?L"Alt + ":L"",mods&MOD_SHIFT?L"Shift + ":L"",code);
}
}
bool listening=false;
int bindingTarget=0;
void drawPrefs(HDC dc){
    using namespace Pref;
    Liquid::Flow refraction;
    bool animatedFrame=dc==canvas.dc&&partial&&frosted==glassAllowed()&&!keyboard;
    // An expose event can reuse a settled private DIB with no re-rasterization.
    static bool settled=false;
    bool stable=dc==canvas.dc&&!slide.active&&gesture.id<0&&!keyboard;
    if(stable&&settled&&animatedFrame)return;
    settled=stable;
    bool rail=animatedFrame&&(tabId(gesture.id)||slide.active)&&(!slide.active||arriving.dc);
    bool segmentOnly=animatedFrame&&segStart(gesture.id)>=0&&!slide.active&&page==3;
    bool compact=rail||segmentOnly;
    if(animatedFrame&&toggleId(gesture.id)&&!slide.active){
        for(int i=0;i<count;i++)if(hits[i].id==gesture.id){
            RECT a=motionArea();
            restorePaper(dc,a);
            toggleFace(dc,gesture.id,MulDiv(hits[i].box.top,96,dpi)-1);
            return;
        }
    }
    if(!compact)count=0;
    const auto now=clockMs();
    const float k=dpi/96.f;
    auto target=[&](int id,int x,int y,int w,int h){if(!compact)hits[count++]={box(x,y,w,h),id};};
    auto icon=[&](int i,int x,int y,int n){
        if(!glyph[i])return;
        if(dc==canvas.dc&&scaledGlyph[i].draw(i,px(x),px(y),px(n)))return;
        Graphics g(dc);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.DrawImage(glyph[i],px(x),px(y),px(n),px(n));
    };
    auto button=[&](int id,LPCWSTR title,int x,int y,int w,int h,bool main=false){
        target(id,x,y,w,h);
        bool live=gesture.id==id;
        float p=live?gesture.force(now):0;
        float shift=live?gesture.displacement*p:0;
        int dx=int(roundf(shift)),z=int(p*1.7f);
        int r=lo(h/2,main?19:14);
        if(frosted){
            if(!main)roundBox(dc,x+dx,y,w,h,r,over==id?0xc9d2df:0xd8dfea,0,215);
            refraction.follow((x+shift+w*.5f)*k,(y+h*.5f)*k,(w+4*p)*k,(h+4*p)*k,k,p,shift*.26f);
            lensCache.draw(main?7:id==22?8:9,dc,(x+shift+w*.5f)*k,(y+h*.5f)*k,(w+4*p)*k,(h+4*p)*k,
                         (r+2*p)*k,k,main?Liquid::Primary:Liquid::Key,p,live?tanhf((gesture.contact-x-w*.5f)/float(w)*2.f+shift*.35f):0.f);
        }else{
            U fill=main?(over==id?0x46484e:0x292a30):over==id?0xe6e7eb:0xedeef0;
            roundBox(dc,x+z+dx,y+z,w-2*z,h-2*z,r-z,fill);
        }
        label(dc,title,x+dx,y,w,h,14,main?0xffffff:0x27292e,main,DT_CENTER);
    };
    auto segment=[&](int id,int y,LPCWSTR name,int n,const WCHAR** options,int chosen,int width){
        if(!segmentOnly)label(dc,name,235,y,145,68);
        int x=741-n*width;
        roundBox(dc,x-3,y+15,n*width+6,38,19,frosted?0xd8dfe9:0xe6e7eb);
        bool live=segStart(gesture.id)==id;
        float v=live?gesture.value(now):float(chosen);
        float pressure=live?gesture.force(now):0;
        if(frosted){
            float span=(width+pressure*(width*.26f+4*fabsf(gesture.lean)))*k,height=(32+pressure*11)*k;
            refraction.follow((x+width*(v+.5f))*k,(y+34)*k,span,height,k,pressure,gesture.lean);
            lensCache.draw(id==40?10:11,dc,(x+width*(v+.5f))*k,(y+34)*k,span,height,height*.5f,k,
                         Liquid::Segment,pressure,gesture.lean);
        }else roundBox(dc,x+int(roundf(v*width)),y+18,width,32,15,0xffffff);
        for(int i=0;i<n;i++){
            int l=x+i*width;
            target(id+i,l,y+15,width,38);
            bool on=i==int(roundf(v));
            // Keep label origins stationary. The moving surface handles the optical displacement.
            label(dc,options[i],l,y,width,68,14,on?0x202126:0x52545d,on,DT_CENTER);
        }
    };
    if(segmentOnly){
        RECT a=motionArea();
        restorePaper(dc,a);
        const WCHAR* rates[]={L"15",L"24",L"30",L"60"};const WCHAR* levels[]={L"720p",L"1080p",L"原尺寸"};
        if(segStart(gesture.id)==40)segment(40,119,L"",4,rates,rate,62);
        else segment(44,187,L"",3,levels,quality,83);
        textCache.draw(dc,a);refraction.apply(dc);return;
    }
    RECT navArea=box(0,65,198,326);
    if(rail){
        if(frosted)BitBlt(dc,0,navArea.top,wid(navArea),hgt(navArea),backdrop.dc,0,navArea.top,SRCCOPY);
        else{SetDCBrushColor(dc,RGB(237,238,241));FillRect(dc,&navArea,(HBRUSH)GetStockObject(DC_BRUSH));}
    }else if(!drawBackdrop(dc)){
        Graphics g(dc);g.Clear(Color(255,250,250,251));
        SolidBrush flat(Color(255,237,238,241));g.FillRectangle(&flat,0,0,px(198),px(H));
    }
    if(!rail){icon(6,26,24,32);label(dc,L"fdSnap",69,20,112,40,19,0x22242a,true);}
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
        float left=99*k-w*.5f,top=(cy-h*.5f)*k,d=h*k;
        GraphicsPath pill;pill.AddArc(left,top,d,d,90.f,180.f);
        pill.AddArc(left+w-d,top,d,d,270.f,180.f);pill.CloseFigure();
        SolidBrush shade(Color(10,31,45,62));
        g.TranslateTransform(0.f,1.45f*k);g.FillPath(&shade,&pill);g.ResetTransform();
        SolidBrush body(Color(int(177-72*lensForce),255,255,255));g.FillPath(&body,&pill);
        if(lensForce>.015f){
            LinearGradientBrush rim(PointF(left,top),PointF(left+w,top+d),
                Color(int(203*lensForce),255,255,255),Color(int(96*lensForce),255,255,255));
            Pen edge(&rim,k*.95f);g.DrawPath(&edge,&pill);
        }
    }else roundBox(dc,18,int(cy-18),162,36,16,0xffffff);
    for(int i=0;i<7;i++){
        int y=79+i*44;
        target(10+i,13,y,166,39);
        if(over==10+i&&fabsf(nav-i)>.85f&&!gesture.down)roundBox(dc,18,y+2,162,35,17,0x465269,0,14);
        if(i<6)icon(i,32,y+10,18);
        else{
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen ink(Color(48,54,65),1.5f*dpi/96.f);
            ink.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawEllipse(&ink,px(34),px(y+12),px(15),px(15));
            g.DrawLine(&ink,px(41),px(y+19),px(41),px(y+23));
            g.DrawLine(&ink,px(41),px(y+16),px(41)+1,px(y+16));
        }
        label(dc,names[i],64,y,114,39,15,0x26282f,fabsf(nav-i)<.49f);
    }
    if(rail){textCache.draw(dc,navArea);refraction.apply(dc);transition(dc,now);return;}
    button(100,L"开始截图",23,403,152,38,true);
    target(101,23,451,152,37);
    label(dc,L"退出程序",23,451,152,37,14,over==101?0x222731:0x626b79,false,DT_CENTER);
    label(dc,names[page],233,23,306,38,23,0x202126,true);
    WCHAR key[80];chord(key);
    auto title=[&](LPCWSTR name,int y){label(dc,name,235,y,500,22,14,0x62646b,true);};
    auto group=[&](int y,int rows){

        for(int i=1;i<rows;i++){
            auto r=box(234,y+68*i,512,1);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        }
    };
    SetDCBrushColor(dc,frosted?RGB(232,232,235):RGB(235,236,238));
    auto row=[&](int y,LPCWSTR first,LPCWSTR second){
        label(dc,first,235,y+10,350,24,16,0x202126);
        label(dc,second,235,y+34,355,23,13,0x666973);
    };
    auto toggle=[&](int id,int y,bool value){
        target(id,231,y+1,526,66);
        toggleFace(dc,id,y);
    };
    auto note=[&](LPCWSTR msg,int y){label(dc,msg,228,y,540,24,13,0x525e70);};
    if(page==0){
        title(L"启动与外观",88);group(119,2);
        row(119,L"登录时启动",L"随 Windows 启动并驻留在系统托盘");toggle(20,119,autoStart);
        row(187,L"液态玻璃",L"用于设置、截图工具栏和二级菜单");toggle(21,187,glass);
        title(L"快速操作",287);group(318,2);
        row(318,L"截图快捷键",hot?L"在任意窗口唤起截图":L"热键已被其他应用占用");button(51,key,625,336,119,32);
        row(386,L"默认保存目录",folder);button(22,L"更改…",659,404,85,32);
    }else if(page==1){
        title(L"选区",88);group(119,2);
        row(119,L"自动吸附窗口和控件",L"移动预选，单击确认，Tab 切换范围，拖动自由框选");toggle(23,119,snap);
        row(187,L"调暗选区外画面",L"开始时全屏调暗，移动鼠标只点亮候选区域");toggle(24,187,softDim);
        title(L"文字",287);group(318,1);
        row(318,L"直接选择文字",L"逐字拖选后 Ctrl + C，Shift + C 复制全部文字");toggle(25,318,automaticText);
        note(L"识别在本地完成。添加遮盖后会清除已识别的文字。",400);
    }else if(page==2){
        title(L"默认笔触",88);group(119,4);
        auto adjust=[&](int id,int y,LPCWSTR name,int v){
            int code=60+(id-30)/2;
            bool live=gesture.id==code;
            float at=live?gesture.value(now):current(code),power=live?gesture.force(now):0;
            if(live)v=brushReading(code,at);
            target(code,391,y+14,176,40);
            int mid=y+34,end=408+int(roundf(143*at));
            roundBox(dc,408,mid-2,143,4,2,0xc5cdd8);
            if(end-408>3)roundBox(dc,408,mid-2,end-408,4,2,0x404753);
            if(frosted){
                float width=(22+12*power)*k,height=(15+10*power)*k;
                Liquid::lens(dc,end*k,mid*k,width,height,height*.5f,k,Liquid::Thumb,power,gesture.lean);
                refraction.follow(end*k,mid*k,width,height,k,power,gesture.lean);
            }else roundBox(dc,end-9,mid-9,18,18,9,0xffffff,0xb1b9c3);
            label(dc,name,235,y,158,68);WCHAR txt[24];StringCchPrintfW(txt,24,L"%d px",v);
            label(dc,txt,613,y,88,68,15,0x262b35,false,DT_CENTER);
            button(id,L"−",576,y+16,36,36);button(id+1,L"+",706,y+16,36,36);
        };
        adjust(30,119,L"画笔线宽",thickness);adjust(32,187,L"文字大小",txtSize);
        adjust(34,255,L"马赛克笔刷直径",diam);adjust(36,323,L"像素颗粒大小",grain);
        note(L"按 G 选择图形和颜色，按住 Shift 绘制正方形或圆。",407);
    }else if(page==3){
        const WCHAR* rates[]={L"15",L"24",L"30",L"60"};const WCHAR* levels[]={L"720p",L"1080p",L"原尺寸"};
        title(L"视频",88);group(119,2);segment(40,119,L"帧率  (fps)",4,rates,rate,62);segment(44,187,L"清晰度",3,levels,quality,83);
        note(L"录制前可选 MP4 或 GIF。GIF 最高 30 fps，原尺寸上限为 4K。",267);
        title(L"录制控制",310);group(341,2);
        row(341,L"暂停或继续",L"录制时可右击托盘图标");label(dc,L"Alt + Shift + R",568,341,171,68,14,0x505966,false,DT_RIGHT);
        row(409,L"停止并保存",L"也可单击托盘图标停止，录制无声");label(dc,L"Alt + R",568,409,171,68,14,0x505966,false,DT_RIGHT);
    }else if(page==4){
        title(L"图片与视频",88);group(119,2);
        row(119,L"每次保存时询问位置",L"关闭后直接写入默认目录");toggle(26,119,ask);
        row(187,L"默认保存目录",folder);button(22,L"更改…",645,204,97,34);
        note(L"支持 PNG、MP4 和 GIF。自动保存不会覆盖同名文件。",273);
    }else if(page==6){
        title(L"软件更新",88);group(119,2);
        row(119,L"当前版本",L"Windows x64   ·   预览版");
        label(dc,L"" FDSNAP_VERSION_TEXT,595,119,143,68,16,0x303641,true,DT_RIGHT);
        row(187,L"本地升级",L"选择 .fdsnap 更新包，验证签名和版本");
        button(102,L"选择更新包…",607,204,135,34);
        title(L"安装位置",287);
        label(dc,testing?L"D:\\Apps\\fdSnap":root,228,317,520,32,15,0x303641);
        note(L"也可直接运行新版 EXE 安装包，沿用当前目录和偏好设置。",376);
    }else{
        title(L"全局快捷键",81);group(109,3);
        row(109,L"开始截图",L"使用 Ctrl 或 Alt 搭配数字或字母");
        button(50,listening&&!bindingTarget?L"按下组合键…":key,563,126,178,34,listening&&!bindingTarget);
        for(int i=0;i<2;i++){
            auto& b=bindings[i];WCHAR out[80]=L"未设置";
            if(b.key)chord(out,b.mods,b.key);
            int y=177+68*i;bool active=listening&&bindingTarget==i+1;
            row(y,i?L"显示或隐藏全部贴图":L"贴出剪贴板内容",
                b.key&&!b.active?L"此组合键不可用，请重新设置":i?L"仅保留当前打开的贴图":L"支持图片、文本和十六进制颜色");
            button(52+i,active?L"按键或 Delete 清除":out,563,y+17,178,34,active);
        }
        title(L"截图时",328);
        label(dc,L"图形 G      画笔 B      遮盖 M      文字 T      移动 V",235,361,510,30,14);
        label(dc,L"长截图 L      贴图 Ctrl + T      图片调整 I      公式 F      录屏 R",235,399,510,30,14);
        label(dc,L"撤销 Ctrl + Z      重做 Ctrl + Y      保存 Ctrl + S      复制 Ctrl + C",235,437,515,30,14);
    }
    // The controls share the content header. Only its empty space is draggable.
    for(int i=0;i<2;i++){
        int id=110+i,x=696+i*42;
        target(id,x,20,36,36);
        if(over==id||pressed==id)roundBox(dc,x,20,36,36,12,pressed==id?0xd5dbe4:0xe8ebf1);
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen line(Color(49,55,66),1.45f*dpi/96.f);
        line.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        if(!i)g.DrawLine(&line,px(x+12),px(38),px(x+24),px(38));
        else{
            g.DrawLine(&line,px(x+13),px(33),px(x+23),px(43));
            g.DrawLine(&line,px(x+23),px(33),px(x+13),px(43));
        }
    }
    textCache.draw(dc,box(0,0,W,H));refraction.apply(dc);
    if(slide.active&&departing.dc)arriving.take(canvas,{px(205),px(14),px(782),px(492)});
    transition(dc,now);
    if(keyboard&&focus>=0&&focus<count){auto r=hits[focus].box;InflateRect(&r,2,2);DrawFocusRect(dc,&r);}
}

void useSetting(int action){
    using namespace Pref;
    listening=false;partial=false;
    if(action==51)action=15;
    if(action==110){ShowWindow(prefs,SW_MINIMIZE);return;}
    if(action==111){ShowWindow(prefs,SW_HIDE);return;}
    if(action==102){Update::launch();return;}
    if(action>=10&&action<=16){changePage(action-10);}
    else if(action==100){ShowWindow(prefs,SW_HIDE);DwmFlush();PostMessageW(host,WM_COMMAND,kStart,0);}
    else if(action==101)PostMessageW(host,WM_CLOSE,0,0);
    else if(action==50||action==52||action==53){bindingTarget=action==50?0:action-51;listening=true;}
    else {
        if(action==20){
            if(!startup(!autoStart)){say(prefs,L"无法修改登录启动，请检查是否存在其他版本的快捷方式。");return;}
            autoStart=!autoStart;
        }
        if(brushTrack(action))brushValue(action)=brushReading(action,gesture.at);
        if(action==21)glass=!glass;
        if(action==22)chooseFolder();
        if(action==23)snap=!snap;
        if(action==24)softDim=!softDim;
        if(action==25){automaticText=!automaticText;Pins::refreshText();}
        if(action==26)ask=!ask;
        int sign=action%2?1:-1;
        if(action==30||action==31)thickness=limit(thickness+sign,1,16);
        if(action==32||action==33)txtSize=limit(txtSize+sign,12,96);
        if(action==34||action==35)diam=limit(diam+sign*2,6,160);
        if(action==36||action==37)grain=limit(grain+sign,4,48);
        if(action>=40&&action<=43)rate=action-40;
        if(action>=44&&action<=46)quality=action-44;
        if(!remember())say(prefs,L"偏好未能写入，本次仍然有效。");
    }
    InvalidateRect(prefs,nullptr,FALSE);
}
void resizeSettings(HWND w,int requested,int x,int y){
    using namespace Pref;
    MONITORINFO m{sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m);
    dpi=hi(72,lo(requested,lo(MulDiv(wid(m.rcWork)-36,96,W),MulDiv(hgt(m.rcWork)-72,96,H))));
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
    SetWindowPos(w,nullptr,limit(x,m.rcWork.left,m.rcWork.right-width),limit(y,m.rcWork.top,m.rcWork.bottom-height),width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    InvalidateRect(w,nullptr,FALSE);
}
HWND createPreferences(LPCWSTR cls){
    return CreateWindowExW(WS_EX_APPWINDOW,cls,L"fdSnap 设置",WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX,0,0,Pref::W,Pref::H,nullptr,nullptr,instance,nullptr);
}
void showSettings(){
    if(IsWindowVisible(screen)||recording)return;
    if(!prefs){
        prefs=createPreferences(L"fdPrefs");
        if(!prefs)return;
        auto query=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
        HDC dc=GetDC(prefs);int dpi=query?query(prefs):GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(prefs,dc);
        resizeSettings(prefs,dpi,CW_USEDEFAULT,0);
    }
    Pref::endMotion();Pref::resources(true);Pref::autoStart=exists(startLink);
    Pref::pressed=Pref::over=-1;listening=false;
    ShowWindow(prefs,SW_RESTORE);SetForegroundWindow(prefs);SetFocus(prefs);
    InvalidateRect(prefs,nullptr,FALSE);
}
LRESULT CALLBACK prefProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    using namespace Pref;
    POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    if(m==WM_NCCALCSIZE)return 0;
    if(m==WM_NCHITTEST){
        ScreenToClient(w,&pt);
        return (pt.y>=0&&pt.y<px(72)&&hit(pt)<0)?HTCAPTION:HTCLIENT;
    }
    if(m==WM_NCLBUTTONDBLCLK&&wp==HTCAPTION)return 0;
    if(m==WM_ERASEBKGND)return TRUE;
    if(m==WM_SHOWWINDOW&&!wp){typeLayer.release();resources(false);listening=false;}
    if(m==WM_DPICHANGED){textCache.clear();lensCache.clear();endMotion();canvas.clear();auto r=(RECT*)lp;resizeSettings(w,HIWORD(wp),r->left,r->top);return 0;}
    if(m==WM_TIMER&&wp==motionTimer){
        tick(clockMs());refreshMotion(w);return 0;
    }
    if(m==WM_SIZE&&wp==SIZE_MINIMIZED){endMotion();canvas.clear();return 0;}
    if(m==WM_PAINT){
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);
        if(wid(r)>0&&hgt(r)>0&&((canvas.dc&&canvas.w==wid(r)&&canvas.h==hgt(r))||canvas.create(wid(r),hgt(r)))){
            drawPrefs(canvas.dc);partial=true;
            auto a=ps.rcPaint;
            BitBlt(dc,a.left,a.top,wid(a),hgt(a),canvas.dc,a.left,a.top,SRCCOPY);
        }
        EndPaint(w,&ps);return 0;
    }
    if(m==WM_SETTINGCHANGE||m==WM_THEMECHANGED||m==WM_DWMCOLORIZATIONCOLORCHANGED){
        partial=false;InvalidateRect(w,nullptr,FALSE);
    }
    if(m==WM_CLOSE){ShowWindow(w,SW_HIDE);return 0;}
    if(m==WM_MOUSEMOVE){
        if(pressed>=0){
            track(pt);
            refreshMotion(w);return 0;
        }
        int id=hit(pt);SetCursor(LoadCursorW(nullptr,id>=0?IDC_HAND:IDC_ARROW));
        TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,w,0};TrackMouseEvent(&leave);
        if(over!=id){over=id;partial=false;InvalidateRect(w,nullptr,FALSE);}return 0;
    }
    if(m==WM_MOUSELEAVE){partial=false;over=-1;InvalidateRect(w,nullptr,FALSE);return 0;}
    if(m==WM_LBUTTONDOWN){
        keyboard=false;partial=false;pressed=hit(pt);
        if(pressed>=0){
            startGesture(pressed,pt);
            if(!simulated){SetCapture(w);SetFocus(w);}
            InvalidateRect(w,nullptr,FALSE);
        }
        return 0;
    }
    if(m==WM_LBUTTONUP&&pressed>=0){
        int a=pressed,next=hit(pt);track(pt);
        int action=next==a?a:-1;
        if(brushTrack(a))action=a;
        else if(toggleId(a)&&gesture.dragged&&gesture.anchor>=681){
            action=(gesture.at>=.5f)!=switchState(a)?a:-1;
        }else if(segStart(a)>=0&&segStart(next)==segStart(a))action=next;
        else if(tabId(a)&&gesture.dragged){
            action=pt.x>=0&&pt.x<px(198)&&pt.y>=px(68)&&pt.y<px(392)?
                   10+int(roundf(gesture.at)):10+page;
        }
        pressed=-1;
        if(!simulated)ReleaseCapture();
        partial=false;
        if(action>=0)useSetting(action);
        if(gesture.id>=0)releaseGesture();
        over=next;InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if((m==WM_CAPTURECHANGED&&pressed>=0)||m==WM_KILLFOCUS){
        partial=false;pressed=-1;gesture={};listening=false;InvalidateRect(w,nullptr,FALSE);
    }
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){
        partial=false;
        if(pressed>=0){if(wp==VK_ESCAPE){pressed=-1;releaseGesture();if(!simulated)ReleaseCapture();InvalidateRect(w,nullptr,FALSE);}return 0;}
        if(wp==VK_ESCAPE){if(listening){listening=false;InvalidateRect(w,nullptr,FALSE);}else ShowWindow(w,SW_HIDE);return 0;}
        if(listening&&bindingTarget&&(wp==VK_DELETE||wp==VK_BACK)){
            bindPin(bindings[bindingTarget-1],0,0);listening=false;
            if(!remember())say(w,L"快捷键未能保存。");
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(listening&&((wp>='A'&&wp<='Z')||(wp>='0'&&wp<='9'))){
            UINT mods=(GetKeyState(VK_CONTROL)<0?MOD_CONTROL:0)|(GetKeyState(VK_MENU)<0?MOD_ALT:0)|(GetKeyState(VK_SHIFT)<0?MOD_SHIFT:0);
            if(!(mods&(MOD_ALT|MOD_CONTROL))||(wp=='R'&&(mods&~MOD_SHIFT)==MOD_ALT)){
                say(w,L"请使用 Ctrl 或 Alt 搭配数字或字母。Alt + R 与 Alt + Shift + R 留给录制。");return 0;
            }
            listening=false;
            if(bindingTarget){
                if(!bindPin(bindings[bindingTarget-1],mods,(UINT)wp))say(w,L"组合键已被占用，保留原来的设置。");
                else if(!remember())say(w,L"快捷键未能保存。");
            }else if(keyMods!=mods||keyCode!=wp||!hot){
                UINT next=keyId==1?4:1;
                if(!RegisterHotKey(host,next,mods|MOD_NOREPEAT,(UINT)wp)){say(w,L"组合键已被占用，保留原来的设置。");return 0;}
                if(hot)UnregisterHotKey(host,keyId);
                hot=true;keyId=next;keyMods=mods;keyCode=(UINT)wp;
                if(!remember())say(w,L"本次有效，但未能保存。");
            }
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(keyboard&&focus>=0&&focus<count&&brushTrack(hits[focus].id)&&(wp==VK_LEFT||wp==VK_RIGHT)){
            int id=hits[focus].id;
            useSetting(30+(id-60)*2+(wp==VK_RIGHT));return 0;
        }
        if(wp==VK_TAB&&count){keyboard=true;focus=(focus+(GetKeyState(VK_SHIFT)<0?-1:1)+count)%count;InvalidateRect(w,nullptr,FALSE);return 0;}
        if(wp==VK_UP||wp==VK_DOWN){keyboard=true;useSetting(10+(page+(wp==VK_UP?6:1))%7);return 0;}
        if((wp==VK_SPACE||wp==VK_RETURN)&&focus>=0&&focus<count){if(!brushTrack(hits[focus].id))useSetting(hits[focus].id);return 0;}
    }
    return DefWindowProcW(w,m,wp,lp);
}
int settingsSample(){
    using namespace Pref;testing=true;hot=true;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    StringCchCopyW(folder,kMax,L"图片\\fdSnap");resources(true);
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
    int scales[]={96,120,144,192};
    glass=true;
    for(int i=0;i<7;i++){
        page=i;SaveTask row{};
        if(!row.pixels.create(px(W),px(H)))return 63;
        drawPrefs(row.pixels.dc);GdiFlush();
        StringCchPrintfW(row.path,kMax,L"fdSnap-page-%d.png",i);
        if(!writePng(&row))return 68;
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
        if(!typeLayer.verified)return 64;
        if(!frosted)return 78;
        if(luminance(shot.pixels.pixels[px(141)*px(W)+px(585)])<155)return 79;
        if(hit({px(710),px(212)})!=21)return 65;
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
