#pragma once
// Synthetic desktop only. Never inspect the live desktop or use the clipboard.
int selectionChecks(){
    testing=true;automaticText=false;
    screen=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    SaveTask out{};
    if(!screen||!frame.create(1500,720)||!base.create(1500,720)||!out.pixels.create(1500,720))return 101;
    originX=-700;originY=-120;
    displays[0]={{0,120,700,720},144};displays[1]={{700,0,1500,660},96};displayCount=2;
    for(int y=0;y<720;y++)for(int x=0;x<1500;x++)
        frame.pixels[y*1500+x]=0x7090a0+((x*70/1500)<<16)+(y*70/720);
    RECT tile={784,96,1416,416};
    SetDCBrushColor(frame.dc,RGB(248,249,251));FillRect(frame.dc,&tile,(HBRUSH)GetStockObject(DC_BRUSH));
    typeLayer.add({832,140,1280,192},L"选区调整",28,0x25303d,true);
    typeLayer.add({832,212,1370,256},L"拖动边缘，或在选区内滚动滚轮。",20,0x526379);
    typeLayer.add({832,322,1360,370},L"I   图片调整          Ctrl + S   保存",17,0x34445b);
    typeLayer.flush(frame.dc,frame.bounds());GdiFlush();
    targets[0]=displays[1].area;numTargets=1;
    beginSelection({1030,284});
    if(windowsOnly||explicitScope||!IsRectEmpty(&region))return 425;
    initialPreview(screen,pointerPx);
    if(selected||!EqualRect(&region,&tile))return 426;
    // Before any pointer event, the activation modifier must not disable
    // snapping. Its release may be delivered before or after focus changes.
    const UINT bypasses[]={VK_MENU,VK_CONTROL,VK_SHIFT,VK_SPACE};
    const UINT triggers[]={Keys::chord('A',MOD_ALT),Keys::chord('J',MOD_CONTROL|MOD_SHIFT),
        Keys::chord('D',MOD_SHIFT),Keys::chord(VK_SPACE,MOD_CONTROL)};
    for(int i=0;i<4;i++){
        Keys::items[Keys::Bypass].value=bypasses[i];
        beginSelection({1030,284},triggers[i]);bypassPressed=true;
        initialPreview(screen,pointerPx);
        if(!shortcutHeld||selected||!EqualRect(&region,&tile)||words||workerBusy)return 830;
        captureProc(screen,WM_SYSKEYDOWN,bypasses[i],1LL<<30);
        if(!EqualRect(&region,&tile))return 831;
        captureProc(screen,WM_SYSKEYUP,bypasses[i],0);
        if(shortcutHeld||!EqualRect(&region,&tile))return 832;
        captureProc(screen,WM_KEYDOWN,bypasses[i],0);
        if(!IsRectEmpty(&region))return 833;
        captureProc(screen,WM_KEYUP,bypasses[i],0);
        if(selected||!EqualRect(&region,&tile))return 834;
    }
    Keys::items[Keys::Bypass].value=VK_MENU;
    beginSelection({701,2},Keys::chord('A',MOD_ALT));
    initialPreview(screen,{1030,284});
    if(shortcutHeld||selected||!EqualRect(&region,&tile)||pointerPx.x!=1030)return 835;
    beginSelection({1030,284},Keys::chord('J',MOD_CONTROL));bypassPressed=true;
    initialPreview(screen,pointerPx);
    if(!IsRectEmpty(&region))return 836;
    captureProc(screen,WM_SYSKEYUP,VK_MENU,0);
    if(selected||!EqualRect(&region,&tile))return 837;
    numTargets=0;
    beginSelection({1030,284});initialPreview(screen,pointerPx);
    if(selected||!EqualRect(&region,&tile))return 838;
    beginSelection({90,30});initialPreview(screen,pointerPx);
    if(!IsRectEmpty(&region))return 839;
    numTargets=1;
    beginSelection({1030,284});initialPreview(screen,pointerPx);
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    if(!windowsOnly||!EqualRect(&region,&targets[0]))return 123;
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    if(windowsOnly||!EqualRect(&region,&tile))return 124;
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    auto wheel=[](int amount,POINT p){
        captureProc(screen,WM_MOUSEWHEEL,MAKEWPARAM(0,amount),MAKELPARAM(p.x+originX,p.y+originY));
    };
    wheel(-60,pointerPx);if(!EqualRect(&region,&targets[0]))return 427;
    wheel(-60,pointerPx);if(selected||!EqualRect(&region,&tile))return 428;
    captureProc(screen,WM_MOUSEMOVE,0,MAKELPARAM(1032,284));
    if(!EqualRect(&region,&tile))return 429;
    wheel(120,pointerPx);if(!EqualRect(&region,&targets[0]))return 430;
    captureProc(screen,WM_SYSKEYDOWN,VK_MENU,0);
    if(!IsRectEmpty(&region))return 431;
    captureProc(screen,WM_SYSKEYUP,VK_MENU,0);
    if(!EqualRect(&region,&targets[0]))return 432;
    beginSelection({1030,284});updatePreview(screen,pointerPx);
    if(windowsOnly||!EqualRect(&region,&tile))return 433;

    RECT innerCard={916,262,1190,311};
    SetDCBrushColor(frame.dc,RGB(207,225,246));
    FillRect(frame.dc,&innerCard,(HBRUSH)GetStockObject(DC_BRUSH));GdiFlush();
    auto previewShot=[&](LPCWSTR file){
        present(out.pixels.dc,frame.bounds());GdiFlush();
        SaveTask image{};borrowCrop(image,out.pixels,displays[1].area);
        StringCchCopyW(image.path,kMax,file);return writePng(&image);
    };
    beginSelection({1030,284});updatePreview(screen,pointerPx);
    if(!EqualRect(&region,&innerCard))return 448;
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    if(!previewShot(L"fdSnap-snap-window.png"))return 443;
    wheel(-120,pointerPx);
    if(!EqualRect(&region,&tile)||!previewShot(L"fdSnap-snap-panel.png"))return 444;
    wheel(-120,pointerPx);
    if(!EqualRect(&region,&innerCard)||!previewShot(L"fdSnap-snap-element.png"))return 445;
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    if(!EqualRect(&region,&targets[0])||!windowsOnly)return 446;
    snap=false;beginSelection({1030,284});updatePreview(screen,pointerPx);
    if(!IsRectEmpty(&region))return 447;
    snap=true;
    SetDCBrushColor(frame.dc,RGB(248,249,251));
    FillRect(frame.dc,&innerCard,(HBRUSH)GetStockObject(DC_BRUSH));GdiFlush();
    targets[0]=tile;
    auto mouse=[](UINT msg,int x,int y){captureProc(screen,msg,0,MAKELPARAM(x,y));};
    auto click=[&](int x,int y){mouse(WM_LBUTTONDOWN,x,y);mouse(WM_LBUTTONUP,x,y);};
    auto paint=[&](){present(out.pixels.dc,frame.bounds());GdiFlush();};
    auto same=[&](int x,int y){int i=y*1500+x;return !((out.pixels.pixels[i]^frame.pixels[i])&0xffffff);};
    beginSelection({876,206});mouse(WM_MOUSEMOVE,876,206);paint();
    if(!IsRectEmpty(&region)||same(820,142)||same(320,300)||selected)return 102;
    mouse(WM_MOUSEMOVE,880,206);paint();
    if(selected||!EqualRect(&region,&tile)||!same(820,142)||same(320,300))return 103;
    mouse(WM_LBUTTONDOWN,880,206);if(selected)return 104;
    mouse(WM_LBUTTONUP,880,206);if(!selected||bar.left<700||bar.bottom>600)return 105;
    if(!loadIcons(true))return 434;
    for(int i=0;i<Count;i++)if(iconIds[i]&&(!icons[i]||!icons[i]->GetWidth()||!icons[i]->GetHeight()))return 435;
    paint();
    SaveTask sample{};borrowCrop(sample,out.pixels,displays[1].area);
    StringCchCopyW(sample.path,kMax,L"fdSnap-selection.png");if(!writePng(&sample))return 106;
    // Exercise real grip input, but present only damaged rectangles, just like BeginPaint.
    // Re-render the full frame independently to catch a stale strip of the old badge.
    {
        Surface reference;
        if(!reference.create(frame.w,frame.h))return 500;
        RECT savedRegion=region,savedBar=bar;
        region={990,264,1208,369};lens();
        auto damage=[&](RECT previous,RECT previousPane){
            RECT dirty=previous;
            UnionRect(&dirty,&dirty,&bar);
            if(!IsRectEmpty(&previousPane))UnionRect(&dirty,&dirty,&previousPane);
            if(panel.dc)UnionRect(&dirty,&dirty,&pane);
            InflateRect(&dirty,fringe+2,fringe+2);
            RECT oldBadge{},nextBadge{};
            if(sizeDamage(oldBadge,nextBadge)){
                if(!IsRectEmpty(&oldBadge))UnionRect(&dirty,&dirty,&oldBadge);
                if(!IsRectEmpty(&nextBadge))UnionRect(&dirty,&dirty,&nextBadge);
            }
            present(out.pixels.dc,dirty);GdiFlush();
            present(reference.dc,frame.bounds());GdiFlush();
            // Compare the entire badge lane, including the pixels exposed after a move.
            for(int y=220;y<264;y++)for(int x=954;x<1240;x++){
                int i=y*frame.w+x;
                if((out.pixels.pixels[i]^reference.pixels[i])&0xffffff)return false;
            }
            return true;
        };
        for(int pass=0;pass<2;pass++){
            glass=pass!=0;tool=Move;lens();
            if(pass){tool=PenTool;if(!showPanel())return 501;opening=1;}
            barBefore=bar;
            RECT a{},b{};sizeDamage(a,b);paint();
            int gx=wid(bar)-grip/2;
            mouse(WM_LBUTTONDOWN,bar.left+gx,bar.top+20);
            if(!barMoving)return 502;
            const int ys[]={285,267,249,238,216,195,165,130,103,91,83,126,189,219,253,281,326,365};
            for(int y:ys){
                RECT prior=bar,prev=panel.dc?pane:RECT{};
                mouse(WM_MOUSEMOVE,840+gx,y+20);
                if(!damage(prior,prev))return 503;
                if(!pass&&(y==238||y==326)){
                    SaveTask snapshot{};borrowCrop(snapshot,out.pixels,displays[1].area);
                    StringCchCopyW(snapshot.path,kMax,y==238?L"fdSnap-badge-cross.png":L"fdSnap-badge-clear.png");
                    if(!writePng(&snapshot))return 504;
                }
            }
            RECT prior=bar,prev=panel.dc?pane:RECT{};
            mouse(WM_LBUTTONUP,bar.left+gx,bar.top+20);
            if(barMoving||!damage(prior,prev))return 505;
            hidePanel();manualBar=false;
        }
        reference.clear();glass=false;region=savedRegion;tool=Move;bar=savedBar;
        pointerPx={880,206};lens();paint();
    }
    command(Adjust,{});opening=1;
    if(!panel.dc||pane.top<bar.bottom)return 126;
    click(pane.left+140,pane.top+25);paint();
    StringCchCopyW(sample.path,kMax,L"fdSnap-adjust.png");if(!writePng(&sample))return 125;
    if(same(785,97)||!same(895,140))return 127;
    adjustImage(85);hidePanel();
    // All four transforms share the same drag surface. Crossing a button
    // never applies it, and the two mirrors can be toggled independently.
    for(int pass=0;pass<3;pass++){
        glass=pass!=0;replayClock=pass==2?0:1000;
        imageEdit={};tool=Adjust;lens();
        if(!showPanel())return 924;
        opening=1;
        auto act=[&](UINT msg,int dx,int dy=62){mouse(msg,pane.left+toolPx(dx),pane.top+toolPx(dy));};
        auto tick=[&](int ms){if(replayClock){replayClock+=ms;animateStep();}};
        act(WM_LBUTTONDOWN,49);tick(126);
        act(WM_MOUSEMOVE,131);act(WM_MOUSEMOVE,172);tick(16);
        if(imageEdit.any()||hotChoice!=83)return 925;
        if(replayClock&&(!panelMotion.dragging||fabsf(panelMotion.index(replayClock)-1.5f)>.02f))return 926;
        paint();
        if(pass<2){
            StringCchCopyW(sample.path,kMax,pass?L"fdSnap-flip-drag.png":L"fdSnap-flip-solid.png");
            if(!writePng(&sample))return 927;
        }
        act(WM_MOUSEMOVE,295);act(WM_LBUTTONUP,295);
        if(imageEdit.turns||imageEdit.mirrorX||!imageEdit.mirrorY||hotChoice)return 928;
        tick(450);
        act(WM_LBUTTONDOWN,295);act(WM_MOUSEMOVE,213);act(WM_LBUTTONUP,213);tick(450);
        if(imageEdit.turns||!imageEdit.mirrorX||!imageEdit.mirrorY)return 929;
        act(WM_LBUTTONDOWN,213);act(WM_MOUSEMOVE,49);act(WM_LBUTTONUP,295,99);tick(450);
        if(imageEdit.turns||!imageEdit.mirrorX||!imageEdit.mirrorY)return 930;
        act(WM_LBUTTONDOWN,213);act(WM_MOUSEMOVE,49);
        captureProc(screen,WM_KEYDOWN,VK_ESCAPE,0);act(WM_LBUTTONUP,49);
        if(hotChoice||imageEdit.turns||!panel.dc||!imageEdit.mirrorX||!imageEdit.mirrorY)return 931;
        act(WM_LBUTTONDOWN,295,99);act(WM_LBUTTONUP,295,99);
        if(imageEdit.any())return 932;
        act(WM_LBUTTONDOWN,213);act(WM_MOUSEMOVE,49);act(WM_LBUTTONUP,131);tick(450);
        if(imageEdit.turns!=1||imageEdit.mirrorX||imageEdit.mirrorY||panelMotion.track)return 933;
        act(WM_LBUTTONDOWN,49);act(WM_LBUTTONUP,49);tick(450);
        if(imageEdit.any())return 934;
        hidePanel();replayClock=0;
    }
    glass=false;lens();
    mouse(WM_LBUTTONDOWN,784,96);mouse(WM_LBUTTONUP,766,70);
    if(!selected||region.top!=70||region.left!=766)return 107;
    captureProc(screen,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),MAKELPARAM(180,86));
    if(wid(region)>=650||hgt(region)>=346)return 108;
    // The last successful image is geometry only. Neither hovering another
    // display nor a late preview timer can replace the pending selection.
    lastArea.record();RECT previousArea=region;
    if(!lastArea.fits())return 705;
    originX++;if(lastArea.fits())return 706;originX--;
    displays[0].dpi=120;if(lastArea.fits())return 707;displays[0].dpi=144;
    displays[1].area.bottom--;if(lastArea.fits())return 708;displays[1].area.bottom++;
    displayCount--;if(lastArea.fits())return 709;displayCount++;
    beginSelection({900,250});
    recallArea(screen);mouse(WM_MOUSEMOVE,240,272);
    initialPreview(screen,pointerPx);
    if(selected||fullMode!=recalledRegion||!EqualRect(&region,&previousArea))return 710;
    paint();StringCchCopyW(sample.path,kMax,L"fdSnap-recall.png");if(!writePng(&sample))return 711;
    captureProc(screen,WM_KEYDOWN,VK_ESCAPE,0);
    if(selected||fullMode||!frame.dc||!lastArea.fits())return 712;
    recallArea(screen);click(1020,250);
    if(!selected||!EqualRect(&region,&previousArea))return 713;
    beginSelection({980,264});recallArea(screen);
    mouse(WM_LBUTTONDOWN,800,210);mouse(WM_MOUSEMOVE,1050,330);mouse(WM_LBUTTONUP,1050,330);
    if(!selected||wid(region)!=250||hgt(region)!=120||!EqualRect(&lastArea.rect,&previousArea))return 714;
    lastArea={};
    mouse(WM_MOUSEMOVE,240,272);selectAllCandidate();mouse(WM_MOUSEMOVE,1120,240);
    if(selected||!EqualRect(&region,&displays[0].area))return 109;
    selectAllCandidate();RECT bounds=frame.bounds();
    if(selected||!EqualRect(&region,&bounds))return 110;
    click(250,340);
    if(!selected||!EqualRect(&region,&bounds)||borderDpi!=144||bar.right>700||bar.top<120)return 111;
    selectAllCandidate();mouse(WM_LBUTTONDOWN,522,228);mouse(WM_MOUSEMOVE,1120,470);
    if(selected||wid(region)!=598)return 112;
    mouse(WM_LBUTTONUP,1120,470);
    if(!selected||bar.left<700||borderDpi!=96||region.left+originX!=-178||region.top+originY!=108)return 113;
    command(Adjust,{});
    if(!panel.dc||pane.left<700||pane.bottom>600)return 114;
    click(pane.left+128,pane.top+60);if(imageEdit.turns!=1)return 115;
    click(pane.left+210,pane.top+60);if(!imageEdit.mirrorX)return 116;
    click(pane.left+295,pane.top+60);if(!imageEdit.mirrorY)return 117;
    click(pane.left+196,pane.top+24);if(imageEdit.radius<=0)return 118;
    SaveTask result{};borrowCrop(result,frame,region);result.options=imageEdit;
    StringCchCopyW(result.path,kMax,L"fdSnap-rounded.png");if(!writePng(&result))return 119;
    Bitmap png(result.path);Color corner,center;
    if(png.GetWidth()!=242||png.GetHeight()!=598||png.GetPixel(0,0,&corner)!=Ok||corner.GetValue()!=0||
       png.GetPixel(110,200,&center)!=Ok||center.GetValue()!=(0xff000000|frame.pixels[338*1500+919]))return 120;
    for(int q=0;q<4;q++)for(int f=0;f<4;f++){
        ImageOptions opt{q,0,bool(f&1),bool(f&2)};
        U src[]={1,2,3,99,4,5,6,99},dst[6]{};
        const int expected[]={123456,415263,654321,362514};
        transformPixels(src,4,3,2,opt,dst);
        int value=0,w=q%2?2:3,h=6/w;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)value=value*10+(dst[(opt.mirrorY?h-1-y:y)*w+(opt.mirrorX?w-1-x:x)]&255);
        if(value!=expected[q])return 121;
    }
    click(pane.left+296,pane.top+101);if(imageEdit.any())return 122;
    hidePanel();beginSelection({1100,360});
    HWND parent=CreateWindowW(L"STATIC",L"",WS_CHILD,0,0,300,200,HWND_MESSAGE,nullptr,instance,nullptr);
    HWND paneHost=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE,18,20,250,145,parent,nullptr,instance,nullptr);
    HWND child=CreateWindowW(L"BUTTON",L"",WS_CHILD|WS_VISIBLE,36,40,90,32,paneHost,nullptr,instance,nullptr);
    RECT box{};if(!parent||!child||!GetWindowRect(child,&box))return 128;
    OffsetRect(&box,-originX,-originY);
    RECT picked=elementAt(parent,{box.left+6,box.top+6},frame.bounds());
    if(!EqualRect(&picked,&box))return 129;
    RECT hostBox{},outer{};
    if(!GetWindowRect(paneHost,&hostBox)||!GetWindowRect(parent,&outer))return 436;
    OffsetRect(&hostBox,-originX,-originY);OffsetRect(&outer,-originX,-originY);
    targets[0]=outer;owners[0]=parent;POINT insideChild={box.left+15,box.top+10};
    beginSelection(insideChild);updatePreview(screen,insideChild);
    if(!EqualRect(&region,&box))return 449;
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    if(!EqualRect(&region,&outer))return 437;
    wheel(-120,insideChild);if(!EqualRect(&region,&hostBox))return 438;
    wheel(-120,insideChild);if(!EqualRect(&region,&box))return 439;
    wheel(120,insideChild);if(!EqualRect(&region,&hostBox))return 440;
    // A slight move from the wheel location to the intended click must
    // not drop a deliberate parent choice back onto its child.
    mouse(WM_MOUSEMOVE,insideChild.x+14,insideChild.y);
    if(!EqualRect(&region,&hostBox))return 754;
    click(insideChild.x+14,insideChild.y);if(!selected||!EqualRect(&region,&hostBox))return 441;
    ShowWindow(child,SW_HIDE);
    SetWindowPos(paneHost,nullptr,20,25,254,164,SWP_NOZORDER|SWP_NOACTIVATE);
    beginSelection(insideChild);updatePreview(screen,insideChild);
    if(!EqualRect(&region,&outer))return 456;
    wheel(-120,insideChild);if(EqualRect(&region,&outer))return 457;
    DestroyWindow(parent);owners[0]=nullptr;
    // Text in a document with no child HWNDs. Include a nearby column, a
    // shorter closing line, a blank paragraph break and a mixed-script heading.
    for(int pass=0;pass<4;pass++){
        int dpi=96+int(pass==1?24:pass==2?48:pass==3?96:0);
        displays[1].dpi=dpi;
        auto px=[&](int v){return MulDiv(v,dpi,96);};
        RECT doc=displays[1].area;
        targets[0]=doc;
        bool dark=pass&1;
        SetDCBrushColor(frame.dc,dark?RGB(33,38,45):RGB(247,248,250));
        FillRect(frame.dc,&doc,(HBRUSH)GetStockObject(DC_BRUSH));
        U ink=dark?0xe5e9ef:0x242833;
        int x=752,y=130,step=px(26);
        auto write=[&](int x0,int y0,LPCWSTR title){
            typeLayer.add({x0,y0,x0+px(242),y0+step},title,px(16),ink);
        };
        write(x,y,L"截图前移动鼠标选择文字");
        write(x,y+step,L"Select a line of text");
        write(x,y+step*2,L"单击确认选区");
        write(x,y+step*4,L"这是下一段内容");
        write(x+px(254),y+step,L"另一栏文字");
        typeLayer.flush(frame.dc,doc);GdiFlush();
        POINT probe{x+px(49),y+step+step/2};
        beginSelection(probe);updatePreview(screen,probe);
        auto& path=pathUnderMouse;
        if(pass==0&&!previewShot(L"fdSnap-paragraph.png"))return 506;
        if(selected||words||workerBusy||path.paragraph<0||path.at!=path.paragraph||
           region.left<x-px(10)||region.right>x+px(230)||region.top>y+px(8)||
           region.bottom<y+step*3-px(8)||region.bottom>y+step*3+px(8))return 507+pass;
        RECT group=region;
        wheel(-120,probe);
        if(selected||path.line<0||path.at!=path.line||region.top<y+step-px(6)||
           region.bottom>y+step*2+px(6))return 511+pass;
        if(pass==1&&!previewShot(L"fdSnap-text-line.png"))return 515;
        wheel(-60,probe);
        wheel(120,probe);if(!EqualRect(&region,&group))return 516;
        wheel(120,probe);if(!EqualRect(&region,&doc))return 517;
        wheel(-120,probe);if(!EqualRect(&region,&group))return 518;
        captureProc(screen,WM_SYSKEYDOWN,VK_MENU,0);
        if(!IsRectEmpty(&region))return 519;
        captureProc(screen,WM_SYSKEYUP,VK_MENU,0);
        click(probe.x,probe.y);if(!selected||!EqualRect(&region,&group))return 520;
        beginSelection(probe);updatePreview(screen,probe);
        mouse(WM_LBUTTONDOWN,probe.x,probe.y);
        mouse(WM_MOUSEMOVE,probe.x+93,probe.y+61);mouse(WM_LBUTTONUP,probe.x+93,probe.y+61);
        if(!selected||wid(region)!=93||hgt(region)!=61)return 521;
        POINT lone{x+px(23),y+4*step+step/2};
        beginSelection(lone);updatePreview(screen,lone);
        if(path.line<0||path.at!=path.line||path.paragraph>=0||selected)return 522+pass;
        POINT blank{1380,560};beginSelection(blank);updatePreview(screen,blank);
        if(!EqualRect(&region,&doc))return 526;
    }
    displays[1].dpi=96;
    closeCapture();DestroyWindow(screen);out.pixels.clear();return 0;
}
