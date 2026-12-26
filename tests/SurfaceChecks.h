#pragma once
// Render real capture controls over a deterministic document. Never access the
// desktop, user clipboard, installed preferences or an external window.
int surfaceChecks(bool movie){
    testing=true;glass=true;snap=false;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;loadIcons(true);
    screen=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    constexpr int w=864,h=554;
    Surface out,source;
    if(!screen||!out.create(w,h)||!frame.create(w,h)||!base.create(w,h))return 180;
    auto shot=[&](Surface& img,LPCWSTR path){
        GdiFlush();SaveTask t{};borrowCrop(t,img,img.bounds());
        StringCchCopyW(t.path,kMax,path);return writePng(&t);
    };
    auto mouse=[](UINT msg,int x,int y){captureProc(screen,msg,0,MAKELPARAM(x,y));};
    region={58,66,806,268};selected=true;tool=Move;
    auto canvas=[](U a,U b){
        GdiFlush();
        for(int y=0;y<frame.h;y++)for(int x=0;x<frame.w;x++){
            float t=y-.35f*(x-320);
            float v=Liquid::smooth((t-144)/135);
            frame.pixels[y*frame.w+x]=blend(a,b,int(v*256));
        }
    };
    canvas(0xfbfcfe,0xb0cfef);
    typeLayer.add({106,86,764,127},L"设计评审     /     研发记录",19,0x42536d,true);
    typeLayer.add({106,140,773,188},L"拖动选择其中几个字，再复制。",28,0x182334);
    typeLayer.add({106,197,783,237},L"Release 2026    ·    December",23,0x253852);
    typeLayer.flush(frame.dc,frame.bounds());
    if(!source.take(frame,frame.bounds()))return 181;
    GdiFlush();
    words=(Words*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Words));
    if(!words)return 182;
    auto add=[](LPCWSTR s,RECT r,int line){
        Word& v=words->items[words->count++];v.r=r;v.line=line;
        StringCchCopyW(v.text,257,s);v.n=lstrlenW(s);
    };
    add(L"拖动选择其中几个字，再复制。",{48,74,440,122},0);
    add(L"Release",{48,131,133,171},1);
    add(L"2026",{141,131,193,171},1);
    add(L"e\u0301\U0001f469\u200d\U0001f4bbX",{208,131,289,171},2);
    auto equals=[](int a,int b,LPCWSTR target){
        WCHAR s[280]{};int n=TextRange::extract(words,a,b);
        return n>0&&n<280&&TextRange::extract(words,a,b,s)==n&&!lstrcmpW(s,target);
    };
    if(!equals(4,8,L"其中几个字")||!equals(8,4,L"其中几个字")||
       !equals(256+2,256+4,L"lea")||!equals(256+4,512+1,L"ase 20")||
       !equals(512,512,L"2")||!equals(11,258,L"复制。\r\nRel"))return 183;
    if(!equals(768,768,L"e\u0301")||!equals(770,770,L"\U0001f469\u200d\U0001f4bb")||
       TextRange::step(*words,770,1)!=775||TextRange::step(*words,770,-1)!=768)return 184;
    Pins::Pin p{};p.text=words;p.zoom=2.5;
    if(p.find({int((48+28*5+12)*2.5),235},false)!=5)return 185;
    if(TextRange::step(*words,13,1)!=256||TextRange::step(*words,256,-1)!=13)return 186;
    lens();
    mouse(WM_LBUTTONDOWN,106+28*8+12,166);
    mouse(WM_MOUSEMOVE,106+28*4+12,166);
    mouse(WM_LBUTTONUP,106+28*4+12,166);
    if(!equals(first,last,L"其中几个字"))return 187;
    present(out.dc,frame.bounds());
    if(!shot(out,L"fdSnap-letters.png"))return 188;
    first=last=-1;
    // Test magnification on fine strokes and continuity at the rim.
    Surface lines;
    if(!lines.create(192,88))return 189;
    for(int y=0;y<88;y++)for(int x=0;x<192;x++)lines.pixels[y*192+x]=(x%12<4)?0x111111:0xeeeeee;
    Liquid::Flow flow;flow.follow(96,44,148,44,1,1);
    flow.apply(lines.dc);
    int inside=0,dispersed=0;
    for(int y=0;y<88;y++)for(int x=0;x<192;x++){
        U px=lines.pixels[y*192+x]&0xffffff;
        if(px!=(x%12<4?0x111111:0xeeeeee)){
            if(x<22||x>170||y<22||y>66)return 190;
            inside++;if((px&255)!=((px>>16)&255))dispersed++;
        }
    }
    if(inside<200||dispersed<15)return 191;
    // A neutral track without underlying details stays neutral even when
    // pressed. A regular tinted rim would violate this invariant.
    for(int i=0;i<192*88;i++)lines.pixels[i]=0x797979;
    flow.apply(lines.dc,true);
    for(int i=0;i<192*88;i++){
        U c=lines.pixels[i];
        if((c&255)!=((c>>16)&255)||(c&255)!=((c>>8)&255))return 292;
    }
    lines.clear();
    HANDLE stream=INVALID_HANDLE_VALUE;
    if(movie){
        stream=CreateFileW(L"surfaces.bgra",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(stream==INVALID_HANDLE_VALUE)return 192;
    }
    int gripX=bar.right-13,gripY=bar.top+23;
    RECT original=bar;
    mouse(WM_LBUTTONDOWN,gripX,gripY);mouse(WM_MOUSEMOVE,gripX-17,160);
    if(!barMoving||bar.top==original.top)return 193;
    captureProc(screen,WM_KEYDOWN,VK_ESCAPE,0);
    if(barMoving||!EqualRect(&bar,&original))return 194;
    for(int f=0;f<300;f++){
        replayClock=1000+f*1000/60;animateStep();
        if(f==5)mouse(WM_LBUTTONDOWN,gripX,gripY);
        if(f>=6&&f<=67){
            float u=Liquid::smooth((f-6)/30.f)-Liquid::smooth((f-37)/30.f);
            mouse(WM_MOUSEMOVE,gripX-int(76*u),gripY-int(176*u));
        }
        if(f==68)mouse(WM_LBUTTONUP,gripX,gripY);
        if(f==71)mouse(WM_LBUTTONDOWN,bar.left+26,gripY);
        if(f>71&&f<=109)mouse(WM_MOUSEMOVE,bar.left+26+int(126*Liquid::smooth((f-72)/37.f)),gripY);
        if(f==110)mouse(WM_LBUTTONUP,bar.left+152,gripY);
        if(f==111&&(!panel.dc||tool!=Mask||opening<=0||opening>=1))return 195;
        if(f==116&&panelControl({pane.left+140,pane.top+99})!=102)return 235;
        if(f==116)mouse(WM_LBUTTONDOWN,pane.left+49,pane.top+25);
        if(f>116&&f<155)mouse(WM_MOUSEMOVE,pane.left+49+int(164*Liquid::smooth((f-117)/37.f)),pane.top+25);
        if(f==155)mouse(WM_LBUTTONUP,pane.left+213,pane.top+25);
        if(f==156&&(style!=1||panelControl({pane.left+140,pane.top+99})!=62))return 196;
        if(f==161)mouse(WM_LBUTTONDOWN,pane.left+128,pane.top+63);
        if(f>161&&f<=197)mouse(WM_MOUSEMOVE,pane.left+128+int(100*Liquid::smooth((f-162)/35.f)),pane.top+63);
        if(f==198)mouse(WM_LBUTTONUP,pane.left+228,pane.top+63);
        if(f==205){
            if(pane.left!=bar.left||pane.top!=bar.bottom+6)return 226;
            captureProc(screen,WM_KEYDOWN,VK_ESCAPE,0);
            if(!closingAt||panelControl({pane.left+49,pane.top+23}))return 227;
        }
        if(f==209&&(!panel.dc||opening<=0||opening>=1))return 228;
        if(f==215&&(panel.dc||closingAt))return 229;
        if(f==221||f==254)mouse(WM_LBUTTONDOWN,bar.left+68,gripY);
        if(f==224||f==257)mouse(WM_LBUTTONUP,bar.left+68,gripY);
        if(f==248&&(!panel.dc||tool!=ShapeTool||opening!=1))return 230;
        if(f==260&&!closingAt)return 231;
        if(f==262)mouse(WM_LBUTTONDOWN,bar.left+362,gripY);
        if(f==266)mouse(WM_LBUTTONUP,bar.left+362,gripY);
        if(f==286&&(tool!=Record||!panel.dc||pane.left+173!=panelAnchor()||opening!=1))return 232;
        if(f==288)captureProc(screen,WM_KEYDOWN,VK_ESCAPE,0);
        if(f==299&&(panel.dc||tool!=Move||closingAt))return 233;
        if(movie||f==27||f==128||f==178||f==248||f==286||(f>=110&&f<=116)||(f>=205&&f<=215)){
            if(f==248||f==286){
                present(out.dc,frame.bounds());
                if(!shot(out,f==248?L"fdSnap-tools.png":L"fdSnap-recording.png"))return 234;
            }
            present(out.dc,frame.bounds());GdiFlush();
            if(f==27&&!shot(out,L"fdSnap-pan.png"))return 197;
            if(f==128&&!shot(out,L"fdSnap-mask-drag.png"))return 198;
            if(f==178&&!shot(out,L"fdSnap-thumb.png"))return 199;
            if(movie){
                DWORD bytes=w*h*4,n=0;
                if(!WriteFile(stream,out.pixels,bytes,&n,nullptr)||bytes!=n)return 200;
            }
        }
    }
    if(movie)CloseHandle(stream);
    replayClock=0;
    if(memcmp(frame.pixels,source.pixels,w*h*4))return 201;
    source.clear();hidePanel();freeText();
    // Same light, opposite travel. No chromatic cast on uniform gray.
    // Ink should split at the lens edges, nearby colors should reflect.
    Surface atlas;
    if(!atlas.create(680,6*84))return 271;
    RECT track={64,50,712,100};
    Surface lighting,rest;bool shade=false;
    for(int j=0;j<6;j++){
        U bg=j<2?0x282828:0xeeeeee;
        canvas(bg,bg);barBefore=track;
        if(j>=2)for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            if(j<4&&(x+y)%31<7)frame.pixels[y*w+x]=0x171717;
            if(j>=4&&(y<50||y>100))frame.pixels[y*w+x]=blend(0x1676fe,0xff7b46,limit((x-128)/2,0,256));
        }
        barMoving=true;panVelocity=0;panLift=j%2?.95f:-.95f;
        material(lighting,track,shade,false);
        if(!lighting.dc)return 272;
        int count=0;double center=0;
        for(int i=26;i<622;i++){
            U c=lighting.pixels[(fringe+1)*lighting.w+fringe+i];
            int saturation=abs(int(c&255)-int(c>>16&255));
            if(j<2&&saturation>6)return 276;
            if(j<2?luminance(c)>112:saturation>12){center+=i;count++;}
        }
        if(count<10)return 277+j;
        if(j<2&&(j%2?center/count<345:center/count>305))return 273;
        BitBlt(atlas.dc,0,j*84,680,84,frame.dc,48,33,SRCCOPY);
        {Graphics g(atlas.dc);drawGlass(g,lighting,16,84*j+17);}
        GdiFlush();
    }
    if(!shot(atlas,L"fdSnap-light.png"))return 274;
    atlas.clear();barMoving=false;panLift=0;
    canvas(0xdddddd,0xdddddd);
    material(rest,track,shade,false);
    barMoving=true;panVelocity=.78f;material(lighting,track,shade,false);
    barMoving=false;panVelocity=0;material(lighting,track,shade,false);
    if(!rest.dc||!lighting.dc||memcmp(rest.pixels,lighting.pixels,rest.w*rest.h*4))return 275;
    rest.clear();lighting.clear();
    if(!atlas.create(1504,6*222))return 202;
    int tools[]={ShapeTool,Mask,PenTool,TextTool,Record,Adjust};
    for(int j=0;j<4;j++){
        U colors[]={0xffffff,0x111825,0xffc5a1,0xf4f6fa};
        canvas(colors[j],j==2?0x88bbf4:colors[j]);
        if(j==3){
            for(int y=0;y<h;y+=29)
                typeLayer.add({160,y,809,y+28},L"备忘录   2026    截屏支持选择文字、标注和录屏。    Notes",19,0x2a3449);
            typeLayer.flush(frame.dc,frame.bounds());GdiFlush();
        }
        for(int i=0;i<6;i++){
            tool=tools[i];lens();
            if(!showPanel())return 203;
            if((tool==PenTool||tool==TextTool)&&panelControl({pane.left+92,pane.top+63})!=101)return 213;
            BitBlt(out.dc,0,0,w,h,frame.dc,0,0,SRCCOPY);panelControl({},out.dc);
            BitBlt(atlas.dc,j*376,222*i,376,222,out.dc,pane.left-15,pane.top-(222-hgt(pane))/2,SRCCOPY);
            if(j==0&&i==0){
                GdiFlush();auto c=out.pixels[(pane.top+27)*w+pane.left+6];
                if(luminance(c)>246)return 204;
            }
            hidePanel();
        }
    }
    if(!shot(atlas,L"fdSnap-menus.png"))return 205;
    glass=false;tool=Mask;lens();
    if(transparent||!showPanel())return 210;
    Surface opaque;
    if(!opaque.take(panel,panel.bounds()))return 211;
    GdiFlush();canvas(0x121725,0xa8ddee);lens();
    if(!showPanel()||memcmp(panel.pixels,opaque.pixels,panel.w*panel.h*4))return 212;
    hidePanel();opaque.clear();glass=true;
    atlas.clear();
    if(!atlas.create(606,58))return 206;
    Stitch::buffer.w=860;Stitch::buffer.h=2420;Stitch::buffer.n=2;
    Stitch::hoverIndex=4;Stitch::paint(atlas.dc);
    if(!shot(atlas,L"fdSnap-scroll.png"))return 207;
    atlas.clear();Stitch::stop();
    if(!atlas.create(328,170))return 208;
    const WCHAR* titles[]={L"复制图片\tCtrl+C",L"保存图片\tCtrl+S",L"画笔\tB",L"深色遮盖\tM",L"关闭贴图\tEsc"};
    for(int i=0;i<5;i++){
        Popup::Row row{};StringCchCopyW(row.label,112,titles[i]);row.checked=i==2;
        Popup::paint(atlas.dc,{0,34*i,328,34*(i+1)},row,96,i==3,true,i,5);
    }
    if(!shot(atlas,L"fdSnap-popup.png"))return 209;
    Popup::Skin testSkin{};testSkin.count=1;testSkin.clear=true;Popup::active=&testSkin;
    StringCchCopyW(testSkin.rows[0].label,112,titles[0]);
    Popup::measure(testSkin);
    MEASUREITEMSTRUCT measure{};measure.CtlType=ODT_MENU;measure.itemData=Popup::tag;
    if(!captureProc(screen,WM_MEASUREITEM,0,(LPARAM)&measure)||measure.itemHeight!=28||measure.itemWidth<148||measure.itemWidth>210)return 214;
    DRAWITEMSTRUCT item{};item.CtlType=ODT_MENU;item.itemData=Popup::tag;
    item.rcItem={0,0,328,34};item.hDC=atlas.dc;item.itemState=ODS_SELECTED;
    if(!hostProc(screen,WM_DRAWITEM,0,(LPARAM)&item))return 215;
    item.itemData=Popup::tag+1;
    if(Popup::handle(WM_DRAWITEM,(LPARAM)&item))return 216;
    Popup::active=nullptr;
    atlas.clear();
    Popup::Skin traySkin{};traySkin.count=5;
    const WCHAR* entries[]={L"截图\tAlt + A",L"贴出剪贴板内容",L"设置",L"版本与更新",L"退出"};
    for(int i=0;i<5;i++)StringCchCopyW(traySkin.rows[i].label,112,entries[i]);
    const int trayScales[]={192,144,120,96};
    for(int scale:trayScales){
        traySkin.dpi=scale;Popup::measure(traySkin);
        if(traySkin.height!=MulDiv(28,scale,96)||traySkin.width>MulDiv(183,scale,96))return 450;
    }
    if(!atlas.create(traySkin.width,traySkin.height*5))return 451;
    for(int i=0;i<5;i++)Popup::paint(atlas.dc,{0,i*traySkin.height,atlas.w,(i+1)*traySkin.height},traySkin.rows[i],96,i==0,true,i,5);
    if(!shot(atlas,L"fdSnap-tray.png"))return 452;
    Theme::select(0);
    for(int i=0;i<5;i++)Popup::paint(atlas.dc,{0,i*traySkin.height,atlas.w,(i+1)*traySkin.height},traySkin.rows[i],96,i==0,true,i,5);
    if(!shot(atlas,L"fdSnap-theme-tray.png"))return 481;
    Theme::select(-1);
    atlas.clear();
    // Real controls and WM_DRAWITEM in a hidden modeless instance. No installer or user interaction.
    for(int k=0;k<2;k++){
        Notice::State dialog{k?L"更新到 fdSnap 0.3.5？":L"fdSnap",
            k?L"安装前会请你退出应用。现有设置将保留。":L"剪贴板正忙，请重试。",k?L"开始更新":nullptr,k==1};
        alignas(4) Notice::Template layout{};layout.dlg.style=WS_POPUP|WS_CLIPCHILDREN|DS_NOIDLEMSG;
        HWND win=CreateDialogIndirectParamW(instance,&layout.dlg,nullptr,Notice::handle,(LPARAM)&dialog);
        if(!win||!dialog.description||!dialog.yes||(k==1)!=!!dialog.no||IsWindowVisible(win))return 217;
        if(LOWORD(SendMessageW(win,DM_GETDEFID,0,0))!=(k?IDCANCEL:IDOK))return 218;
        if(GetNextDlgTabItem(win,nullptr,FALSE)!=(k?dialog.no:dialog.yes))return 225;
        if(!atlas.create(dialog.face.w,dialog.face.h))return 219;
        SendMessageW(win,WM_PRINTCLIENT,(WPARAM)atlas.dc,PRF_CLIENT);
        HWND children[]={dialog.description,dialog.yes,dialog.no};
        for(auto child:children)if(child){
            RECT rect{};GetWindowRect(child,&rect);MapWindowPoints(nullptr,win,(POINT*)&rect,2);
            if(rect.left<0||rect.top<0||rect.right>atlas.w||rect.bottom>atlas.h)return 220;
            if(child!=dialog.description&&(GetWindowLongW(child,GWL_STYLE)&BS_TYPEMASK)!=BS_OWNERDRAW)return 221;
            DRAWITEMSTRUCT di{};di.hDC=atlas.dc;di.hwndItem=child;di.CtlID=GetDlgCtrlID(child);
            GetClientRect(child,&di.rcItem);SetViewportOrgEx(atlas.dc,rect.left,rect.top,nullptr);
            auto result=SendMessageW(win,WM_DRAWITEM,di.CtlID,(LPARAM)&di);
            SetViewportOrgEx(atlas.dc,0,0,nullptr);if(!result)return 222;
            GdiFlush();int painted=0;
            for(int y=rect.top;y<rect.bottom;y++)for(int x=rect.left;x<rect.right;x++){
                int pos=y*atlas.w+x;
                if((atlas.pixels[pos]^dialog.face.pixels[pos])&0xffffff)painted++;
            }
            if(painted<60)return 224;
        }
        if(!shot(atlas,k?L"fdSnap-confirm.png":L"fdSnap-notice.png"))return 223;
        DestroyWindow(win);atlas.clear();
    }
    // Use a simulated desktop. The 200% toolbar is wider than 1024 pixels.
    // Exercise both vertical placements and check logical hit targets at every scale.
    if(!frame.create(1520,1120)||!out.create(1520,1120))return 236;
    displayCount=1;pointerPx={768,220};
    int scales[]={96,120,144,192};
    for(int dpi:scales){
        displays[0]={frame.bounds(),dpi};
        region={120,40,1400,380};
        for(int y=0;y<frame.h;y++)for(int x=0;x<frame.w;x++){
            float d=Liquid::smooth((y-436+(x-760)*.33f)/float(dpi*1.4));
            frame.pixels[y*frame.w+x]=Liquid::mix(0xf3f2ef,0xaabbcb,d);
        }
        for(int t:tools){
            tool=t;lens();
            if(toolDpi!=dpi||!strip.dc||!showPanel()||pane.top<=bar.bottom||wid(pane)!=toolPx(346))return 237;
            if(buttonAt({panelAnchor(),bar.top+toolPx(25)})!=tool)return 238;
            auto option=[&](int x,int y){return panelControl({pane.left+toolPx(x),pane.top+toolPx(y)});};
            if(t==Record&&(option(238,153)!=77||option(300,27)!=73))return 239;
            if(t==Record){
                int stored=rate;rate=3;gifMode=true;
                if(option(302,26)!=72||option(107,26)!=70)return 289;
                captureProc(screen,WM_KEYDOWN,VK_RIGHT,0);
                if(rate!=3)return 290;
                captureProc(screen,WM_KEYDOWN,VK_LEFT,0);
                if(rate!=1)return 291;
                gifMode=false;rate=stored;
            }
            if(t==Mask&&(option(120,55)!=61||option(208,22)!=11))return 240;
            if(t==ShapeTool&&(option(165,25)!=92||option(268,136)!=105||option(317,136)!=106))return 241;
            if(t==Adjust&&(option(104,62)!=82||option(295,101)!=85))return 242;
            if((t==PenTool||t==TextTool)&&option(92,63)!=101)return 243;
            BitBlt(out.dc,0,0,frame.w,frame.h,frame.dc,0,0,SRCCOPY);
            drawToolbar(out.dc);panelControl({},out.dc);GdiFlush();
            if(!typeLayer.verified||!typeLayer.local)return 244;
            if(t==ShapeTool||t==Record){
                RECT shotBounds{bar.left-18,bar.top-18,bar.right+18,pane.bottom+18};
                WCHAR name[80];
                StringCchPrintfW(name,80,L"fdSnap-%s-%d.png",t==ShapeTool?L"shapes":L"record",MulDiv(dpi,100,96));
                if(!atlas.take(out,shotBounds)||!shot(atlas,name))return 245;
                if(t==ShapeTool&&dpi==120){
                    Theme::select(0);
                    BitBlt(out.dc,0,0,frame.w,frame.h,frame.dc,0,0,SRCCOPY);
                    drawToolbar(out.dc);panelControl({},out.dc);GdiFlush();
                    if(!source.take(out,shotBounds)||!shot(source,L"fdSnap-theme-tools.png"))return 482;
                    if(!memcmp(atlas.pixels,source.pixels,atlas.w*atlas.h*4))return 483;
                    source.clear();Theme::select(-1);
                }
                atlas.clear();
            }
            hidePanel();
        }
        region={120,650,1400,1116};tool=Mask;lens();
        if(!showPanel()||pane.bottom>=bar.top||pane.top<0)return 246;
        hidePanel();
    }
    // Inspect live selector travel in a dark and a light 200% toolbar.
    if(!atlas.create(760,324))return 287;
    region={120,40,1400,380};tool=Mask;
    for(int row=0;row<2;row++){
        U bg=row?0xe6e7eb:0x16181a;
        GdiFlush();
        for(int y=0;y<frame.h;y++)for(int x=0;x<frame.w;x++){
            float glow=Liquid::unit(1-fabsf(x-470.f)/155.f)*Liquid::smooth((y-367)/69.f);
            frame.pixels[y*frame.w+x]=Liquid::mix(bg,row?0x9582b9:0x019e91,glow*.75f);
        }
        lens();
        BitBlt(out.dc,0,0,frame.w,frame.h,frame.dc,0,0,SRCCOPY);
        held=Mask;heldPressure=1;heldAt=2.47f;heldLean=.31f;
        drawToolbar(out.dc);
        BitBlt(atlas.dc,0,row*162,760,162,out.dc,bar.left-24,bar.top-31,SRCCOPY);
    }
    held=-1;heldPressure=heldLean=heldAt=0;
    if(!shot(atlas,L"fdSnap-lens.png"))return 288;
    atlas.clear();displayCount=0;
    // Native-size text must have both opaque strokes and antialiased edges.
    // A neutral source must stay neutral, even when Windows uses subpixel text elsewhere.
    if(!atlas.create(562,250))return 247;
    auto checkInk=[&](int y,int bottom){
        int solid=0,edge=0;
        GdiFlush();
        for(int j=y;j<bottom;j++)for(int i=0;i<atlas.w;i++){
            U c=atlas.pixels[j*atlas.w+i]&0xffffff;int b=c&255;
            if(c!=U(b)*0x010101)return false;
            if(b<65)solid++;
            if(b>65&&b<231)edge++;
        }
        return solid>20&&edge>120;
    };
    RECT paper=atlas.bounds();FillRect(atlas.dc,&paper,(HBRUSH)GetStockObject(WHITE_BRUSH));
    for(int i=0;i<4;i++){
        RECT line{18,40*i,546,40*i+40};
        typeLayer.add(line,L"截图工具栏和二级菜单    Alt + A    1080p",MulDiv(14,scales[i],96),0x202020);
        typeLayer.flush(atlas.dc,line);
        if(!checkInk(line.top,line.bottom))return 248;
    }
    if(!typeLayer.paragraph(atlas,{18,166,480,249},L"文字标注  1234\r\nAa  中文  123",24,0x202020)||
       !checkInk(166,249))return 249;
    if(!shot(atlas,L"fdSnap-type.png"))return 250;
    atlas.clear();
    out.clear();closeCapture();DestroyWindow(screen);screen=nullptr;
    return 0;
}
