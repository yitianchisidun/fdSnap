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
void resources(bool load){
    if(!load){textCache.clear();backdrop.clear();endMotion();canvas.clear();}
    for(int i=0;i<7;i++){
        if(!load){delete glyph[i];glyph[i]=nullptr;}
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
    typeLayer.add(box(x,y,w,h),title,px(size),ink,bold,align);
}
void toggleFace(HDC dc,int id,int y){
    float k=dpi/96.f;
    auto now=clockMs();
    bool live=gesture.id==id;
    float h=live?gesture.force(now):0;
    float v=live?gesture.value(now):float(switchState(id));
    float bias=live?gesture.lean*h:0;
    int center=y+34;
    float x=708+20*v;
    float boundary=692+52*Liquid::unit(v);
    boundary+=(x-boundary)*Liquid::smooth(h);
    roundBox(dc,692,center-12,52,24,12,0xd9dade);
    if(boundary>692){
        if(h<.02f||!frosted){
            roundBox(dc,692,center-12,52,24,12,Liquid::mix(0xd9dade,0x303238,v));
        }else{
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            float left=692*k,right=fmaxf(716.f,boundary+7*h)*k,top=(center-12)*k;
            float d=24*k;
            GraphicsPath ink;ink.AddArc(left,top,d,d,90,180);
            ink.AddArc(right-d,top,d,d,270,180);ink.CloseFigure();
            U tone=Liquid::mix(0xd9dade,0x303238,Liquid::unit(v+h*.70f));
            SolidBrush fill(Color(0xff000000u|tone));g.FillPath(&fill,&ink);
        }
    }
    if(frosted){
        float width=28+h*(11+3*fabsf(bias)),height=20+13*h;
        Liquid::lens(dc,x*k,center*k,width*k,height*k,height*k*.5f,k,Liquid::Thumb,h,bias);
    }else roundBox(dc,int(x-14+.5f),center-10,28,20,10,0xffffff);
}
void chord(WCHAR* out){
    StringCchPrintfW(out,80,L"%s%s%s%c",keyMods&MOD_CONTROL?L"Ctrl + ":L"",keyMods&MOD_ALT?L"Alt + ":L"",keyMods&MOD_SHIFT?L"Shift + ":L"",keyCode);
}
}
bool listening=false;
void drawPrefs(HDC dc){
    using namespace Pref;
    bool animatedFrame=dc==canvas.dc&&partial&&frosted==glassAllowed()&&!keyboard;
    bool rail=animatedFrame&&(tabId(gesture.id)||slide.active)&&(!slide.active||arriving.dc);
    bool segmentOnly=animatedFrame&&segStart(gesture.id)>=0&&!slide.active&&page==3;
    bool compact=rail||segmentOnly;
    if(animatedFrame&&toggleId(gesture.id)&&!slide.active){
        for(int i=0;i<count;i++)if(hits[i].id==gesture.id){
            RECT a=motionArea();
            SetDCBrushColor(dc,frosted?RGB(252,252,253):RGB(250,250,251));
            FillRect(dc,&a,(HBRUSH)GetStockObject(DC_BRUSH));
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
            if(!main)roundBox(dc,x+dx,y,w,h,r,over==id?0xe6e7e9:0xedeef0);
            Liquid::lens(dc,(x+shift+w*.5f)*k,(y+h*.5f)*k,(w+4*p)*k,(h+4*p)*k,
                         (r+2*p)*k,k,main?Liquid::Primary:Liquid::Key,p,live?tanhf((gesture.anchor-x-w*.5f)/float(w)*2.f+shift*.35f):0.f);
        }else{
            U fill=main?(over==id?0x46484e:0x292a30):over==id?0xe6e7eb:0xedeef0;
            roundBox(dc,x+z+dx,y+z,w-2*z,h-2*z,r-z,fill);
        }
        label(dc,title,x+dx,y,w,h,14,main?0xffffff:0x27292e,main,DT_CENTER);
    };
    auto segment=[&](int id,int y,LPCWSTR name,int n,const WCHAR** options,int chosen,int width){
        if(!segmentOnly)label(dc,name,235,y,145,68);
        int x=741-n*width;
        roundBox(dc,x-3,y+15,n*width+6,38,19,0xe9eaee);
        bool live=segStart(gesture.id)==id;
        float v=live?gesture.value(now):float(chosen);
        float pressure=live?gesture.force(now):0;
        if(frosted){
            float span=(width+pressure*6)*k,height=(32+pressure*10)*k;
            Liquid::lens(dc,(x+width*(v+.5f))*k,(y+34)*k,span,height,height*.5f,k,
                         Liquid::Segment,pressure,gesture.lean);
        }else roundBox(dc,x+int(roundf(v*width)),y+18,width,32,15,0xffffff);
        for(int i=0;i<n;i++){
            int l=x+i*width;
            target(id+i,l,y+15,width,38);
            bool on=fabsf(v-i)<.5f;
            label(dc,options[i],l,y,width,68,14,on?0x202126:0x52545d,on,DT_CENTER);
        }
    };
    if(segmentOnly){
        RECT a=motionArea();
        SetDCBrushColor(dc,frosted?RGB(252,252,253):RGB(250,250,251));
        FillRect(dc,&a,(HBRUSH)GetStockObject(DC_BRUSH));
        const WCHAR* rates[]={L"15",L"24",L"30",L"60"};const WCHAR* levels[]={L"720p",L"1080p",L"原尺寸"};
        if(segStart(gesture.id)==40)segment(40,119,L"",4,rates,rate,62);
        else segment(44,187,L"",3,levels,quality,83);
        textCache.draw(dc,a);return;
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
        float h=36+pressure*4+travel*6;
        Liquid::lens(dc,99*k,cy*k,(162+pressure*6)*k,h*k,h*.5f*k,k,Liquid::Selection,pressure,gesture.lean);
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
    if(rail){textCache.draw(dc,navArea);transition(dc,now);return;}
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
        row(318,L"直接选择文字",L"自动使用本机识别语言，拖选文字后按 Ctrl + C");toggle(25,318,automaticText);
        note(L"识别在本地完成。添加遮盖后会清除已识别的文字。",400);
    }else if(page==2){
        title(L"默认笔触",88);group(119,4);
        auto adjust=[&](int id,int y,LPCWSTR name,int v){
            label(dc,name,235,y,230,68);WCHAR txt[24];StringCchPrintfW(txt,24,L"%d px",v);
            label(dc,txt,613,y,88,68,15,0x262b35,false,DT_CENTER);
            button(id,L"−",576,y+16,36,36);button(id+1,L"+",706,y+16,36,36);
        };
        adjust(30,119,L"画笔线宽",thickness);adjust(32,187,L"文字大小",txtSize);
        adjust(34,255,L"马赛克笔刷直径",diam);adjust(36,323,L"像素颗粒大小",grain);
        note(L"也可以在截图时拖动工具滑块，调整后会自动记住。",407);
    }else if(page==3){
        const WCHAR* rates[]={L"15",L"24",L"30",L"60"};const WCHAR* levels[]={L"720p",L"1080p",L"原尺寸"};
        title(L"视频",88);group(119,2);segment(40,119,L"帧率  (fps)",4,rates,rate,62);segment(44,187,L"清晰度",3,levels,quality,83);
        note(L"保持选区比例，不放大小画面。原尺寸上限为 4K。",267);
        title(L"录制控制",310);group(341,2);
        row(341,L"暂停或继续",L"录制时可右击托盘图标");label(dc,L"Alt + Shift + R",568,341,171,68,14,0x505966,false,DT_RIGHT);
        row(409,L"停止并保存",L"输出无声 MP4，也可单击托盘图标停止");label(dc,L"Alt + R",568,409,171,68,14,0x505966,false,DT_RIGHT);
    }else if(page==4){
        title(L"图片与视频",88);group(119,2);
        row(119,L"每次保存时询问位置",L"关闭后直接写入默认目录");toggle(26,119,ask);
        row(187,L"默认保存目录",folder);button(22,L"更改…",645,204,97,34);
        note(L"截图保存为 PNG，视频保存为 MP4。自动保存不会覆盖已有文件。",273);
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
        title(L"全局快捷键",88);group(119,1);
        row(119,L"开始截图",L"可用 Ctrl 或 Alt 搭配字母，可添加 Shift");
        button(50,listening?L"按下组合键…":key,586,136,156,34,listening);
        title(L"截图时",220);group(251,3);
        row(251,L"画笔、遮盖、文字",L"选中工具后可直接调整参数");label(dc,L"B    M    T",588,251,152,68,15,0x434b58,false,DT_RIGHT);
        row(319,L"移动、图片调整、公式、录屏",L"Ctrl + A 预选当前屏，再按一次预选全部屏");label(dc,L"V    I    F    R",588,319,152,68,15,0x434b58,false,DT_RIGHT);
        row(387,L"保存、复制",L"选中文字时优先复制文本");label(dc,L"Ctrl + S    Ctrl + C",564,387,176,68,14,0x434b58,false,DT_RIGHT);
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
    textCache.draw(dc,box(0,0,W,H));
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
    else if(action==50)listening=true;
    else {
        if(action==20){
            if(!startup(!autoStart)){say(prefs,L"无法修改登录启动，请检查是否存在其他版本的快捷方式。");return;}
            autoStart=!autoStart;
        }
        if(action==21)glass=!glass;
        if(action==22)chooseFolder();
        if(action==23)snap=!snap;
        if(action==24)softDim=!softDim;
        if(action==25)automaticText=!automaticText;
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
    if(m==WM_DPICHANGED){textCache.clear();endMotion();canvas.clear();auto r=(RECT*)lp;resizeSettings(w,HIWORD(wp),r->left,r->top);return 0;}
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
    if(m==WM_CLOSE){ShowWindow(w,SW_HIDE);return 0;}
    if(m==WM_MOUSEMOVE){
        if(pressed>=0){
            track(pt);
            refreshMotion(w);return 0;
        }
        int id=hit(pt);SetCursor(LoadCursorW(nullptr,id>=0?IDC_HAND:IDC_ARROW));
        TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,w,0};TrackMouseEvent(&leave);
        if(over!=id){over=id;if(!tabId(id)&&gesture.id>=0)partial=false;InvalidateRect(w,nullptr,FALSE);}return 0;
    }
    if(m==WM_MOUSELEAVE){over=-1;InvalidateRect(w,nullptr,FALSE);return 0;}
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
        if(toggleId(a)&&gesture.dragged&&gesture.anchor>=681){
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
        if(listening&&wp>='A'&&wp<='Z'){
            UINT mods=(GetKeyState(VK_CONTROL)<0?MOD_CONTROL:0)|(GetKeyState(VK_MENU)<0?MOD_ALT:0)|(GetKeyState(VK_SHIFT)<0?MOD_SHIFT:0);
            if(!(mods&(MOD_ALT|MOD_CONTROL))||(wp=='R'&&(mods&~MOD_SHIFT)==MOD_ALT)){
                say(w,L"请使用 Ctrl 或 Alt 加字母。Alt + R 与 Alt + Shift + R 留给录制。");return 0;
            }
            listening=false;
            if(keyMods!=mods||keyCode!=wp||!hot){
                UINT next=keyId==1?4:1;
                if(!RegisterHotKey(host,next,mods|MOD_NOREPEAT,(UINT)wp)){say(w,L"组合键已被占用，保留原来的设置。");return 0;}
                if(hot)UnregisterHotKey(host,keyId);
                hot=true;keyId=next;keyMods=mods;keyCode=(UINT)wp;
                if(!remember())say(w,L"本次有效，但未能保存。");
            }
            InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(wp==VK_TAB&&count){keyboard=true;focus=(focus+(GetKeyState(VK_SHIFT)<0?-1:1)+count)%count;InvalidateRect(w,nullptr,FALSE);return 0;}
        if(wp==VK_UP||wp==VK_DOWN){keyboard=true;useSetting(10+(page+(wp==VK_UP?6:1))%7);return 0;}
        if((wp==VK_SPACE||wp==VK_RETURN)&&focus>=0&&focus<count){useSetting(hits[focus].id);return 0;}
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
    page=0;glass=true;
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
