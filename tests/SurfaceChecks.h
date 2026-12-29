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
    if(!movie){
        Surface table;
        if(!table.create(400,124))return 867;
        Pref::fillSolid(table.dc,{0,0,400,62},0xf3f4f5);
        Pref::fillSolid(table.dc,{0,62,400,124},0x292a30);
        int sizes[]={16,20,24,32,40};
        for(int i=0;i<5;i++){
            int n=sizes[i],x=40+80*i-n/2;
            auto base=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,n,n,LR_DEFAULTCOLOR);
            auto icon=TrayIcon::compose(base,n);if(!icon)return 868;
            for(int j=0;j<2;j++){
                int y=j*62+31-n/2;
                if(!DrawIconEx(table.dc,x,y,icon,n,n,0,nullptr,DI_NORMAL))return 869;
                GdiFlush();
                U pixel=table.pixels[(y+n/5)*table.w+x+4*n/5];
                if(((pixel>>16)&255)<225||((pixel>>8)&255)>95||(pixel&255)>95)return 870;
            }
            DestroyIcon(icon);DestroyIcon(base);
        }
        if(!shot(table,L"fdSnap-update-badge.png"))return 871;
        table.clear();
    }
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
    for(int y=0;y<h;y+=7)for(int x=0;x<w;x+=5)
        if(sampleCell(x,y)!=average(x-2,y-2,x+2,y+2,frame))return 568;
    constexpr U papers[]={0u,0x676768u,0xf7f7f7u,0xffffffu};
    for(U paper:papers){
        TextSnap::Probe probe{frame.bounds(),96,paper};
        for(int x=0;x<w-3;x+=11){
            TextSnap::Probe::Counts found{};
            probe.columns(found,x,0,h);
            for(int i=0;i<4;i++){
                int marks=0,runs=0;bool last=false;
                for(int y=0;y<h;y++){
                    bool hit=probe.ink(x+i,y);marks+=hit;runs+=hit&&!last;last=hit;
                }
                if(marks!=found.marks[i]||runs!=found.runs[i])return 569;
            }
        }
    }
    GdiFlush();
    // Cross a page boundary and the old 4096-token cap, then invalidate
    // the result without depending on an installed OCR language.
    Words* large=makeWords();
    if(!large||large->items.reserve(-1)||large->items.reserve(WordPages::limit))return 562;
    for(int i=0;i<WordPages::limit;i++){
        if(!large->items.reserve(i))return 563;
        Word& token=large->items[i];token.text[0]=L'x';token.n=1;token.line=0;
        token.r={i,0,i+1,10};large->count++;
    }
    if(large->items[15].r.left!=15||large->items[16].r.left!=16||
       TextRange::tail(*large)!=4095*TextRange::stride||TextRange::extract(large,15*TextRange::stride,16*TextRange::stride)<2)return 564;
    discardWords(large);if(large)return 565;
    words=makeWords();
    if(!words||!words->items.reserve(0))return 182;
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
    add(L"Wi",{10,300,26,317},3);
    add(L"ndows",{27,300,70,317},3);
    add(L"1",{76,300,83,317},3);
    add(L"1",{87,300,94,317},3);
    add(L"https://example.com/?a=",{10,328,195,345},4);
    add(L"1",{198,328,205,345},4);
    add(L"other column",{500,306,600,323},5);
    if(!equals(9*256,4*256,L"Windows 11\r\nhttps://example.com/?a=1")||
       TextRange::index(TextRange::locate(words,{94,320},true))!=7)return 785;
    Pins::Pin p{};p.text=words;p.zoom=2.5;
    if(p.find({int((48+28*5+12)*2.5),235},false)!=5)return 185;
    if(TextRange::step(*words,13,1)!=256||TextRange::step(*words,256,-1)!=13)return 186;
    lens();
    RECT stableBox=sizeBox(),stableRegion=region,stableBar=bar;
    Surface still;
    if(!still.create(frame.w,frame.h)||IsRectEmpty(&stableBox))return 811;
    present(still.dc,frame.bounds());
    mouse(WM_LBUTTONDOWN,106+28*8+12,166);
    RECT pressedBox=sizeBox();
    if(dragKind!=4||!EqualRect(&pressedBox,&stableBox))return 812;
    mouse(WM_MOUSEMOVE,106+28*4+12,166);
    present(out.dc,frame.bounds());GdiFlush();
    for(int y=0;y<frame.h;y++)for(int x=0;x<frame.w;x++){
        if(x>=region.left+12&&x<region.right-12&&y>=region.top+12&&y<region.bottom-12)continue;
        if(still.pixels[y*frame.w+x]!=out.pixels[y*frame.w+x])return 813;
    }
    still.clear();
    mouse(WM_LBUTTONUP,106+28*4+12,166);
    RECT releasedBox=sizeBox();
    if(!EqualRect(&stableBox,&releasedBox)||!EqualRect(&stableRegion,&region)||!EqualRect(&stableBar,&bar))return 814;
    if(!equals(first,last,L"其中几个字"))return 187;
    HMENU selectionActions=textCommands();
    if(!selectionActions||GetMenuItemCount(selectionActions)!=4)return 947;
    DestroyMenu(selectionActions);
    changed=true;
    if(textCommands())return 948;
    changed=false;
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
    // A short click, mid-flight reversal and cancellation in the live panel.
    replayClock=9000;int priorTool=tool,priorRate=rate;bool priorGif=gifMode;
    tool=Record;gifMode=false;rate=0;lens();
    if(!showPanel())return 635;
    opening=1;
    auto pressRate=[&](int column,UINT msg){mouse(msg,pane.left+toolPx(106+65*column),pane.top+toolPx(25));};
    pressRate(3,WM_LBUTTONDOWN);replayClock+=32;animateStep();pressRate(3,WM_LBUTTONUP);
    replayClock+=40;animateStep();
    float midway=panelMotion.index(replayClock);
    if(rate!=3||midway<.5f||midway>1.85f||panelMotion.track!=70)return 636;
    pressRate(0,WM_LBUTTONDOWN);
    if(fabsf(panelMotion.index(replayClock)-midway)>.001f)return 637;
    mouse(WM_LBUTTONUP,pane.left-20,pane.top-20);replayClock+=500;animateStep();
    if(rate!=3||panelMotion.track||panelMotion.choice)return 638;
    rate=priorRate;gifMode=priorGif;replayClock=0;hidePanel();
    // A cancelled preview must restore the value, even if capture was
    // lost to a different window instead of an explicit Escape.
    int oldStyle=style;style=1;
    for(int cmd=61;cmd<=65;cmd++){
        tool=cmd<=62?Mask:cmd==63?PenTool:cmd==64?TextTool:Adjust;
        lens();if(!showPanel())return 940;
        opening=1;
        int prior=sliderValue(cmd),y=pane.top+toolPx(cmd==61?63:cmd==62?100:25);
        mouse(WM_LBUTTONDOWN,pane.left+toolPx(80),y);
        if(sliding!=cmd)return 941;
        int x=pane.left+toolPx(sliderValue(cmd)==prior?269:80);
        mouse(WM_MOUSEMOVE,x,y);
        if(sliderValue(cmd)==prior)return 942;
        if(cmd==62||cmd==65){
            if(GetCapture()==screen)ReleaseCapture();
            captureProc(screen,WM_CAPTURECHANGED,0,0);
        }else captureProc(screen,WM_KEYDOWN,VK_ESCAPE,0);
        if(sliding||hotChoice||panelMotion.choice||sliderValue(cmd)!=prior||!panel.dc)return 943;
        hidePanel();
    }
    style=oldStyle;tool=priorTool;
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
        if(shade)return 849;
        // Measure the moving highlight relative to the neutral sheet on
        // this row. A fixed dark-theme threshold counts the entire sheet.
        int floorLight=255;
        for(int i=26;i<622;i++)floorLight=lo(floorLight,luminance(lighting.pixels[(fringe+1)*lighting.w+fringe+i]));
        int count=0;double center=0;
        for(int i=26;i<622;i++){
            U c=lighting.pixels[(fringe+1)*lighting.w+fringe+i];
            int saturation=abs(int(c&255)-int(c>>16&255));
            if(j<2&&saturation>6)return 276;
            if(j<2?luminance(c)>floorLight+6:saturation>12){center+=i;count++;}
        }
        if(count<10)return 277+j;
        if(j<2&&(j%2?center/count<345:center/count>305))return 273;
        BitBlt(atlas.dc,0,j*84,680,84,frame.dc,48,33,SRCCOPY);
        {Graphics g(atlas.dc);drawGlass(g,lighting,16,84*j+17);}
        GdiFlush();
    }
    if(!shot(atlas,L"fdSnap-light.png"))return 274;
    atlas.clear();barMoving=false;panLift=0;
    // A broad mid-tone must remain distinguishable from charcoal through
    // glass. Check the body, well away from contrast-dependent dispersion.
    int darkLight=luminance(MenuStyle::frost(0x181818,false,false));
    int midLight=luminance(MenuStyle::frost(0x999999,false,false));
    if(darkLight<199||midLight<darkLight+12||midLight>235)return 850;
    // High-chroma backgrounds should not dye a sheet, even if it extends
    // far past the only blue edge of a small image.
    auto spread=[](U px){
        int r=px>>16&255,g=px>>8&255,b=px&255;
        return hi(r,hi(g,b))-lo(r,lo(g,b));
    };
    const U colors[]={0x007aff,0x165dff,0x00c8ff,0xff2255,0x12eb58,0xc454fe};
    for(U color:colors){
        canvas(color,color);material(lighting,track,shade,false);
        if(!lighting.dc)return 639;
        for(int y=5;y<45;y++)for(int x=30;x<610;x++)
            if(spread(lighting.pixels[(fringe+y)*lighting.w+fringe+x])>13)return 640;
        if(!atlas.create(212,295))return 641;
        bool dim=false;
        if(!Popup::backdrop(atlas,true,dim,&frame,{0,0,212,105},{0,0},96))return 642;
        if(spread(atlas.pixels[60*atlas.w+50])>13||spread(atlas.pixels[220*atlas.w+50])>4)return 643;
        atlas.clear();
    }
    if(!atlas.create(680,3*84))return 644;
    for(int j=0;j<3;j++){
        canvas(0xf5f5f5,0xf5f5f5);
        int right=128+j*240;
        for(int y=20;y<135;y++)for(int x=20;x<right;x++)frame.pixels[y*w+x]=0x007aff;
        material(lighting,track,shade,false);
        BitBlt(atlas.dc,0,j*84,680,84,frame.dc,48,33,SRCCOPY);
        {Graphics g(atlas.dc);drawGlass(g,lighting,16,84*j+17);}
        GdiFlush();
    }
    if(!shot(atlas,L"fdSnap-local-color.png"))return 645;
    atlas.clear();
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
    int scalesForMenus[]={96,120,144,192};
    RECT scrollArea{-2560,-60,0,1380},captureArea{-2110,18,-740,912},controlArea{},overlap{};
    for(int scale:scalesForMenus){
        if(!Stitch::placePanel(scrollArea,captureArea,scale,controlArea)||Stitch::panelDpi!=scale||
           IntersectRect(&overlap,&captureArea,&controlArea))return 548;
        for(int i=0;i<8;i++)
            if(Stitch::indexAt(Stitch::localPoint({Stitch::px(173+i*57),Stitch::px(29)}))!=i)return 549;
        if(!atlas.create(Stitch::px(606),Stitch::px(58)))return 550;
        Stitch::buffer.w=860;Stitch::buffer.h=2420;Stitch::buffer.n=2;
        Stitch::hoverIndex=4;Stitch::paint(atlas.dc);
        if(scale==144&&!shot(atlas,L"fdSnap-scroll-150.png"))return 551;
        atlas.clear();
    }
    if(!Stitch::placePanel(scrollArea,{-2560,-60,0,1316},192,controlArea)||Stitch::panelDpi!=96)return 552;
    // Filling the display must not require a gap or resize the capture.
    for(int scale:scalesForMenus){
        RECT screens[]={scrollArea,{0,0,1920,1080},{-1080,-1920,0,0},{0,0,540,960}};
        for(auto desktop:screens)for(int margin=0;margin<=1;margin++){
            RECT selection=desktop;InflateRect(&selection,-margin,-margin);
            if(!Stitch::placePanel(desktop,selection,scale,controlArea)||
               !IntersectRect(&overlap,&desktop,&controlArea)||!EqualRect(&overlap,&controlArea)||
               wid(controlArea)!=Stitch::px(Stitch::panelWidth)||hgt(controlArea)!=Stitch::px(Stitch::panelHeight))return 553;
            for(int i=0;i<8;i++)
                if(Stitch::indexAt(Stitch::localPoint({Stitch::px(173+i*57),Stitch::px(29)}))!=i)return 554;
        }
    }
    Stitch::stop();
    if(!atlas.create(606,58))return 206;
    Stitch::buffer.w=860;Stitch::buffer.h=2420;Stitch::buffer.n=2;
    Stitch::hoverIndex=4;Stitch::paint(atlas.dc);
    if(!shot(atlas,L"fdSnap-scroll.png"))return 207;
    atlas.clear();Stitch::stop();
    // Exercise the actual builders, including keyboard-only traversal and
    // separator hit testing. Save the same premultiplied surface used on screen.
    int menuFailure=209;
    auto fail=[&](int code){menuFailure=code;return false;};
    Surface lineup;
    int col=0,offset=0;
    const int slot=MenuStyle::bodyWidth+18;
    Popup::Sheet traySize;
    HMENU layoutMenu=trayMenu();
    bool sized=traySize.layout(layoutMenu,96);DestroyMenu(layoutMenu);
    if(!sized||traySize.width<slot)return 545;
    auto menuTest=[&](HMENU menu,LPCWSTR file,bool optical,int focus,int scale=96,bool tray=false){
        Popup::Sheet s;s.glassy=optical;
        bool ok=s.layout(menu,scale);DestroyMenu(menu);
        if(!ok||s.height<s.px(40))return fail(530);
        RECT work={-1720,-220,0,1000};
        if(!s.place({-1,999},work)||s.pos.x<work.left||s.pos.x+s.width>0||s.pos.y+s.height>1000)return fail(531);
        if(s.hit({0,0})!=-1)return fail(532);
        for(int i=0;i<s.count;i++){
            auto& row=s.rows[i];int center=(row.top+row.bottom)/2;
            if(s.hit({s.width/2,center})!=(row.id?i:-1))return fail(533);
            if(row.bottom-row.top!=s.px(row.id?MenuStyle::row:MenuStyle::gap))return fail(534);
            if(!row.id)continue;
            if(i&&row.top!=s.rows[i-1].bottom)return fail(534);
            s.key(VK_DOWN);if(s.hot!=i)return fail(535);
        }
        s.key(VK_DOWN);if(s.hot!=0)return fail(536);
        s.wheel(-30);s.wheel(-60);if(s.hot!=0)return fail(827);
        s.wheel(120);if(s.hot!=s.count-1)return fail(828);
        s.wheel(-360);int multi=s.hot;
        s.hot=s.count-1;for(int j=0;j<3;j++)s.key(VK_DOWN);
        if(s.hot!=multi)return fail(829);
        s.key(VK_END);if(s.hot!=s.count-1)return fail(537);
        s.key(VK_HOME);s.key(VK_RETURN);if(!s.done||s.result!=s.rows[0].id)return fail(538);
        s.done=false;s.result=0;s.key(VK_ESCAPE);if(!s.done||s.result)return fail(539);
        s.hot=focus;
        RECT below{s.pos.x,s.pos.y,s.pos.x+frame.w,s.pos.y+frame.h};
        if(!s.prepare(tray?nullptr:&frame,below))return fail(540);
        if(!optical&&(s.night||s.plate.pixels[s.inset*s.width+s.inset]!=MenuStyle::solid))return fail(554);
        s.draw();
        if(s.face.pixels[0]||s.face.pixels[s.height*s.width-1])return fail(541);
        auto clearOutside=[&](){
            if(!tray)return true;
            float radius=MenuStyle::radius*s.dpi/96.f;
            for(int y=0;y<s.height;y++)for(int x=0;x<s.width;x++){
                float u=Liquid::positive(s.pad+radius-lo(x,s.width-1-x)-.5f);
                float v=Liquid::positive(s.pad+radius-lo(y,s.height-1-y)-.5f);
                if(u*u+v*v>=(radius+.5f)*(radius+.5f)&&s.face.pixels[y*s.width+x])return false;
            }
            return true;
        };
        if(!clearOutside())return fail(909);
        if(tray&&!recording){
            bool found=false;
            for(int i=0;i<s.count;i++)found|=s.rows[i].id==kOpenFolder;
            if(!found)return fail(619);
            int sample=(s.inset+s.px(8))*s.width+s.inset+s.px(10);
            U base=s.plate.pixels[sample];
            if(abs(int(base&255)-int((base>>16)&255))>3)return fail(620);
            auto alpha=s.face.pixels[sample]>>24;
            if(optical?(alpha>=250||alpha<=195):alpha!=255)return fail(621);
            if(optical){
                s.diffused=true;s.rendered=false;s.draw();
                if(!clearOutside()||(s.face.pixels[sample]>>24)>=alpha)return fail(622);
                s.diffused=false;s.rendered=false;s.draw();
            }
        }
        if(scale==96&&optical&&(tray||s.count>=10)){
            // Compare the local redraw to a full redraw, including both
            // rounded ends, dividers and a reversal during a jump.
            Surface check;if(!check.create(s.width,s.height))return fail(566);
            int sequence[]={s.count-1,0,focus,-1,focus};
            for(int next:sequence){
                s.hot=next;s.from=s.center(focus);s.began=100;replayClock=152;
                s.draw();CopyMemory(check.pixels,s.face.pixels,size_t(s.width)*s.height*4);
                s.rendered=false;s.draw();
                if(memcmp(check.pixels,s.face.pixels,size_t(s.width)*s.height*4))return fail(567);
            }
            check.clear();s.began=replayClock=0;s.draw();
        }
        // A normal selection must never inherit the filled primary button.
        // Sample the clear space inside the row between the check and label.
        int probe=int(s.center(focus))*s.width+s.pad+s.px(24);
        if((tray&&s.night)||(!s.night&&luminance(s.face.pixels[probe])<150))return fail(557);
        if(optical){
            U rest=s.face.pixels[probe];
            s.pressed=focus;s.draw();
            if(!clearOutside()||s.face.pixels[probe]==rest||(!s.night&&luminance(s.face.pixels[probe])<150))return fail(560);
            s.pressed=-1;s.draw();
            if(s.face.pixels[probe]!=rest)return fail(561);
        }
        if(!atlas.create(s.width,s.height))return fail(542);
        for(int i=0;i<s.width*s.height;i++){
            U v=s.face.pixels[i];int alpha=v>>24;
            atlas.pixels[i]=(v&0xffffff)+blend(0xd5dce6,0,alpha+(alpha==255));
        }
        if(lineup.dc){
            int space=col==2?traySize.width:slot;
            if((!offset&&atlas.w!=space)||atlas.w>space||atlas.h+offset>lineup.h)return fail(543+col);
            BitBlt(lineup.dc,col*slot,offset,atlas.w,atlas.h,atlas.dc,0,0,SRCCOPY);
            GdiFlush();
        }
        if(tray&&optical&&file&&!lstrcmpW(file,L"fdSnap-tray-settings.png")){
            Surface pair;
            if(!pair.create(s.width*2,s.height))return fail(912);
            for(int mode=0;mode<2;mode++){
                U behind=mode?0x17191e:0xffffff;
                for(int y=0;y<s.height;y++)for(int x=0;x<s.width;x++){
                    U p=s.face.pixels[y*s.width+x],opacity=p>>24;
                    pair.pixels[y*pair.w+mode*s.width+x]=(p&0xffffff)+blend(behind,0,opacity+(opacity==255));
                }
            }
            if(!shot(pair,L"fdSnap-tray-edges.png"))return fail(913);
            pair.clear();
        }
        ok=!file||shot(atlas,file);
        atlas.clear();return ok;
    };
    Pins::Pin samplePin{};samplePin.mode=1;samplePin.start=0;
    {
        auto text=makeWords();if(!text)return 957;
        text->count=1;
        Pins::Pin note{};note.text=text;note.start=note.end=0;
        HMENU selectedMenu=Pins::contextMenu(&note);
        Popup::Sheet compact;
        RECT work{-1200,-350,0,400};
        bool fits=compact.arrange(selectedMenu,192,{-5,395},work);
        DestroyMenu(selectedMenu);
        if(!fits||compact.height>750||compact.pos.y<work.top||compact.pos.x+compact.width>work.right||
           compact.dpi>=192||compact.dpi<154)return 958;
        for(int i=0;i<compact.count;i++){
            auto& row=compact.rows[i];
            if(row.id&&(row.bottom-row.top<compact.px(22)||
               compact.hit({compact.width/2,(row.top+row.bottom)/2})!=i))return 959;
        }
        if(!menuTest(Pins::contextMenu(&note),L"fdSnap-selection-menu.png",true,2))return menuFailure;
        discardWords(note.text);
    }
    Theme::select(0);
    if(!menuTest(Pins::contextMenu(&samplePin),L"fdSnap-popup.png",true,4))return menuFailure;
    // Compare the same menus at the same scale and with the same accent.
    for(int mode=0;mode<=1;mode++){
        if(!lineup.create(slot*2+traySize.width,hi(446,traySize.height+158)))return 546;
        for(int i=0;i<lineup.w*lineup.h;i++)lineup.pixels[i]=0xd5dce6;
        col=0;offset=0;
        if(!menuTest(Pins::contextMenu(&samplePin),nullptr,mode,1))return menuFailure;
        col=1;tool=Mask;
        if(!menuTest(toolCommands(),nullptr,mode,1))return menuFailure;
        col=2;
        if(!menuTest(trayMenu(),nullptr,mode,1,96,true))return menuFailure;
        recording=true;offset=traySize.height+4;
        bool captured=menuTest(trayMenu(),nullptr,mode,1,96,true);
        recording=false;
        if(!captured)return menuFailure;
        if(!shot(lineup,mode?L"fdSnap-menu-glass.png":L"fdSnap-menu-solid.png"))return 547;
        lineup.clear();
    }
    samplePin.mode=0;
    if(!menuTest(Pins::contextMenu(&samplePin),L"fdSnap-pin-flat.png",false,1))return 214;
    if(!menuTest(trayMenu(),L"fdSnap-theme-tray.png",true,0,96,true))return 481;
    Theme::select(-1);
    if(!menuTest(trayMenu(),L"fdSnap-menu-graphite.png",true,0,96,true))return menuFailure;
    if(!menuTest(trayMenu(),L"fdSnap-tray.png",false,0,96,true))return 452;
    HMENU setupMenu=trayMenu();
    int setup=-1;
    for(int i=0;i<GetMenuItemCount(setupMenu);i++)if(GetMenuItemID(setupMenu,i)==kSetup)setup=i;
    DestroyMenu(setupMenu);
    if(setup<0||!menuTest(trayMenu(),L"fdSnap-tray-settings.png",true,setup,96,true)||
       !menuTest(trayMenu(),L"fdSnap-tray-settings-solid.png",false,setup,96,true))return 910;
    {
        Popup::Sheet compact;
        HMENU actions=Pins::contextMenu(&samplePin);
        bool ok=compact.layout(actions,192);DestroyMenu(actions);
        if(!ok||!compact.place({-920,-100},{-1200,-350,0,400})||compact.height>750)return 555;
        canvas(0x101624,0x202335);
        RECT edge{compact.pos.x-24,compact.pos.y-30,compact.pos.x+62,compact.pos.y+112};
        compact.glassy=true;
        if(!compact.prepare(&frame,edge)||!compact.night)return 556;
        compact.hot=1;compact.draw();
        int probe=int(compact.center(1))*compact.width+compact.pad+compact.px(24);
        if(luminance(compact.face.pixels[probe])<=luminance(compact.plate.pixels[probe]))return 558;
        compact.began=100;compact.from=compact.center(0);
        if(compact.position(155,1)<=compact.from||compact.position(155,1)>=compact.center(1)||
           compact.position(210,1)<=compact.position(155,1)||compact.position(210,1)>=compact.center(1)||
           compact.position(100+Popup::Sheet::travelMs,1)!=compact.center(1))return 559;
        if(!menuTest(Pins::contextMenu(&samplePin),L"fdSnap-menu-dark.png",true,1))return menuFailure;
        canvas(0x121725,0xa8ddee);
    }
    for(int scale:scalesForMenus){
        if(!menuTest(trayMenu(),nullptr,false,setup,scale,true)||
           !menuTest(trayMenu(),nullptr,true,setup,scale,true)||
           !menuTest(Pins::contextMenu(&samplePin),nullptr,true,1,scale))return 450;
    }
    // Compare actual premultiplied command pixels against the body before
    // compositing. In particular no partially covered corner may turn white.
    tool=Mask;
    for(int scale:scalesForMenus)for(int clear=0;clear<2;clear++){
        Popup::Sheet probe;
        HMENU commands=toolCommands();
        bool ok=probe.layout(commands,scale);DestroyMenu(commands);
        if(!ok)return 646;
        probe.glassy=clear!=0;canvas(0x181818,0x181818);
        // Fit the complete test surface at 200% too. Sampling beyond the
        // owner is a separate test with an intentionally different backdrop.
        if(!probe.prepare(&frame,{0,0,probe.width,probe.height}))return 647;
        probe.draw();
        int r=probe.px(MenuStyle::radius),pad=probe.pad;
        U flat=probe.plate.pixels[probe.width/2+(pad+probe.px(8))*probe.width];
        for(int corner=0;corner<4;corner++){
            int partial=0;
            for(int y=0;y<r;y++)for(int x=0;x<r;x++){
                int ix=corner&1?probe.width-1-pad-x:pad+x;
                int iy=corner&2?probe.height-1-pad-y:pad+y;
                U c=probe.face.pixels[iy*probe.width+ix],alpha=c>>24;
                if((c&255)>alpha||(c>>8&255)>alpha||(c>>16&255)>alpha)return 648;
                if(alpha>48&&alpha<255){
                    partial++;
                    if(luminance(c)*255>(luminance(flat)+3)*int(alpha))return 649;
                }
            }
            if(!partial)return 650;
        }
        if(scale==144&&clear){
            if(!atlas.create(probe.width,probe.height))return 651;
            for(int i=0;i<atlas.w*atlas.h;i++){
                U c=probe.face.pixels[i],a=c>>24;
                atlas.pixels[i]=(c&0xffffff)+blend(0x181818,0,a+(a==255));
            }
            if(!shot(atlas,L"fdSnap-menu-corners.png"))return 652;
            atlas.clear();
        }
    }
    canvas(0x121725,0xa8ddee);
    recording=true;
    bool recordMenuOK=menuTest(trayMenu(),L"fdSnap-record-menu.png",true,1,96,true);
    recording=false;
    if(!recordMenuOK)return 451;
    for(int t=ShapeTool;t<=TextTool;t++){
        tool=t;
        if(!menuTest(toolCommands(),t==Mask?L"fdSnap-mask-menu.png":nullptr,true,0))return 216;
    }
    tool=Mask;
    // Real controls and WM_DRAWITEM in a hidden modeless instance. No installer or user interaction.
    const int modalDpi[]={96,120,144,182,192,288};
    for(int dpi:modalDpi){
        RECT area{-1920,0,0,1040},parent{-1400,20,-420,990};
        int cw=MulDiv(348,dpi,96),ch=MulDiv(158,dpi,96);
        auto box=Notice::centered(area,parent,cw,ch);
        if(abs(box.left+box.right-parent.left-parent.right)>1||
           abs(box.top+box.bottom-parent.top-parent.bottom)>1)return 894;
        box=Notice::centered(area,{-2140,930,-1740,1200},cw,ch);
        if(box.left!=area.left||box.bottom!=area.bottom)return 895;
        // Compare small precomposited tiles with a full shaded backing
        // at all four corners, including a fitted, non-integral scale.
        Surface sheet,behind;
        RECT pane{23,29,23+cw,29+ch};
        if(!sheet.create(cw,ch)||!behind.create(cw+50,ch+62))return 903;
        for(int y=0;y<behind.h;y++)for(int x=0;x<behind.w;x++)
            behind.pixels[y*behind.w+x]=((x/5+y/3)&1)?0x16213c:0x9c5c46;
        constexpr U paper=0xf7f8fa;
        for(int i=0;i<cw*ch;i++)sheet.pixels[i]=paper;
        auto edge=Notice::smoothCorners(sheet,behind,pane,dpi);
        if(!edge)return 904;
        Notice::shade(behind.dc,behind.bounds(),pane,dpi);GdiFlush();
        float radius=MenuStyle::radius*dpi/96.f;
        for(int side=0;side<4;side++){
            int mixed=0;
            for(int y=0;y<=radius+1;y++)for(int x=0;x<=radius+1;x++){
                int u=side&1?cw-1-x:x,v=side&2?ch-1-y:y;
                int weight=Notice::coverage(x,y,radius);
                if(!!PtInRegion(edge,u,v)!=(weight>0))return 905;
                if(!weight)continue;
                U baseColor=behind.pixels[(pane.top+v)*behind.w+pane.left+u];
                U expected=blend(baseColor,paper,weight);
                U actual=sheet.pixels[v*cw+u];
                for(int shift=0;shift<24;shift+=8)
                    if(abs(int((actual>>shift)&255)-int((expected>>shift)&255))>2)return 906;
                if(weight<256&&actual!=baseColor&&actual!=paper)mixed++;
            }
            if(mixed<int(radius))return 907;
        }
        DeleteObject(edge);sheet.clear();behind.clear();
    }
    for(int k=0;k<4;k++){
        if(k>=2){
            RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
            Pref::dpi=k==2?96:120;Pref::page=6;Pref::partial=false;glass=k==3;
            Online::offered=FDSNAP_VERSION_WORD+65536;Online::state=Online::Available;
            Pref::resources(true);
            int cx=Pref::px(Pref::W),cy=Pref::px(Pref::H);
            prefs=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
                L"STATIC",L"",WS_POPUP,area.left+12,area.top+16,cx,cy,nullptr,nullptr,instance,nullptr);
            if(!prefs||!SetLayeredWindowAttributes(prefs,0,0,LWA_ALPHA)||!Pref::canvas.create(cx,cy))return 896;
            ShowWindow(prefs,SW_SHOWNOACTIVATE);
            drawPrefs(Pref::canvas.dc);GdiFlush();
        }
        WCHAR title[96];Update::installTitle(title,FDSNAP_VERSION_WORD+(k>=2?65536:0));
        Notice::State dialog{k?title:L"fdSnap",
            k?Update::installHint:L"剪贴板正忙，请重试。",k?Update::installAction:nullptr,k==1||k==3,k!=0};
        alignas(4) Notice::Template layout{};layout.dlg.style=WS_POPUP|WS_CLIPCHILDREN|DS_NOIDLEMSG;
        HWND win=CreateDialogIndirectParamW(instance,&layout.dlg,prefs,Notice::handle,(LPARAM)&dialog);
        if(!win||!dialog.description||!dialog.yes||(k!=0)!=!!dialog.no||IsWindowVisible(win))return 217;
        if(LOWORD(SendMessageW(win,DM_GETDEFID,0,0))!=(k?IDCANCEL:IDOK))return 218;
        if(GetNextDlgTabItem(win,nullptr,FALSE)!=(k?dialog.no:dialog.yes))return 225;
        if(k>=2){
            if(Notice::attached!=win||Pref::dpi!=dialog.dpi)return 897;
            RECT owner{},box{};GetWindowRect(prefs,&owner);
            for(int n=0;n<2;n++){
                GetWindowRect(win,&box);
                if(abs(owner.left+owner.right-box.left-box.right)>1||
                   abs(owner.top+owner.bottom-box.top-box.bottom)>1)return 898;
                if(n)break;
                OffsetRect(&owner,33,21);
                SetWindowPos(prefs,nullptr,owner.left,owner.top,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
                SendMessageW(win,Notice::reflow,0,0);
            }
        }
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
            if(child==dialog.description)continue;
            // Keyboard focus must follow the pressed shape. The strip outside
            // the button must stay exactly as it was without keyboard focus.
            Surface neutral;
            if(!neutral.take(atlas,rect))return 226;
            auto state=[&](UINT flags){
                di.itemState=flags;
                SetViewportOrgEx(atlas.dc,rect.left,rect.top,nullptr);
                SendMessageW(win,WM_DRAWITEM,di.CtlID,(LPARAM)&di);
                SetViewportOrgEx(atlas.dc,0,0,nullptr);GdiFlush();
            };
            UINT states[]={0,ODS_SELECTED};
            for(UINT flags:states){
                state(flags);
                Surface plain;
                if(!plain.take(atlas,rect))return 226;
                state(flags|ODS_FOCUS);
                int inset=dialog.px(flags?5:3),changed=0;
                for(int y=0;y<plain.h;y++)for(int x=0;x<plain.w;x++){
                    U diff=plain.pixels[y*plain.w+x]^atlas.pixels[(y+rect.top)*atlas.w+rect.left+x];
                    if(!(diff&0xffffff))continue;
                    if(abs(x-plain.w/2)>dialog.px(13)||y<plain.h-inset-dialog.px(6)||y>=plain.h-inset)return 227;
                    changed++;
                }
                if(changed<20)return 228;
                if(!flags&&child==dialog.no&&k==3&&!shot(atlas,L"fdSnap-cancel-focused.png"))return 229;
                if(child==dialog.yes&&!k&&!shot(atlas,flags?L"fdSnap-pressed.png":L"fdSnap-focused.png"))return 229;
                plain.clear();
            }
            state(ODS_FOCUS|ODS_NOFOCUSRECT);
            for(int y=0;y<neutral.h;y++)
                if(memcmp(neutral.pixels+y*neutral.w,atlas.pixels+(y+rect.top)*atlas.w+rect.left,neutral.w*4))return 230;
            neutral.clear();
        }
        if(k<2&&!shot(atlas,k?L"fdSnap-confirm.png":L"fdSnap-notice.png"))return 223;
        if(k>=2){
            Surface page;RECT box=Notice::card;
            if(!page.take(Pref::canvas,Pref::canvas.bounds()))return 899;
            Notice::shade(page.dc,page.bounds(),box,Pref::dpi);
            auto mask=CreateRectRgn(0,0,0,0);
            if(!mask||GetWindowRgn(win,mask)==ERROR)return 900;
            float radius=MenuStyle::radius*Pref::dpi/96.f;
            for(int y=0;y<radius;y++)for(int x=0;x<radius;x++)
                if(!!PtInRegion(mask,x,y)!=(Notice::coverage(x,y,radius)>0))return 908;
            OffsetRgn(mask,box.left,box.top);SelectClipRgn(page.dc,mask);
            BitBlt(page.dc,box.left,box.top,atlas.w,atlas.h,atlas.dc,0,0,SRCCOPY);
            SelectClipRgn(page.dc,nullptr);DeleteObject(mask);
            if(!shot(page,k==2?L"fdSnap-update-solid.png":L"fdSnap-update-glass.png"))return 901;
            page.clear();
        }
        DestroyWindow(win);atlas.clear();
        if(k>=2){
            if(Notice::attached)return 902;
            DestroyWindow(prefs);prefs=nullptr;Pref::resources(false);
            Pref::dpi=96;Pref::page=0;Online::offered=0;Online::state=Online::Idle;glass=true;
        }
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
            // Sweep physical pixels through every seam (including fractional DPI).
            auto continuous=[&](int group,int left,int right,int y){
                for(int dx=toolPx(left);dx<toolPx(right);dx++){
                    int cmd=panelControl({pane.left+dx,pane.top+toolPx(y)});
                    if(choiceGroup(cmd)!=group)return false;
                }
                return true;
            };
            if(t==Mask&&!continuous(10,10,336,26))return 935;
            if(t==Adjust&&!continuous(81,10,336,61))return 936;
            if(t==ShapeTool&&(!continuous(90,10,336,24)||!continuous(90,10,336,44)||
                             !continuous(90,10,336,60)||!continuous(100,24,269,136)))return 937;
            if((t==TextTool||t==PenTool)&&!continuous(100,24,269,63))return 938;
            if(t==Record&&(!continuous(70,76,331,25)||!continuous(74,76,331,70)||
                          !continuous(78,186,332,113)))return 939;
            if(t==Record&&(option(238,153)!=77||option(300,27)!=73))return 239;
            if(t==Record){
                int stored=rate;rate=3;gifMode=true;
                if(!continuous(70,76,331,25)||option(302,26)!=72||option(107,26)!=70)return 289;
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
    // Inspect live selector travel on dark and light content at 200%.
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
