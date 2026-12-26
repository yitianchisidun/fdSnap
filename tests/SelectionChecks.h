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
    RECT found=target({1030,284});
    if(!EqualRect(&found,&tile))return 123;
    captureProc(screen,WM_KEYDOWN,VK_TAB,0);
    if(!windowsOnly||target({1030,284}).left!=700)return 124;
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
    loadIcons(true);paint();
    SaveTask sample{};borrowCrop(sample,out.pixels,displays[1].area);
    StringCchCopyW(sample.path,kMax,L"fdSnap-selection.png");if(!writePng(&sample))return 106;
    command(Adjust,{});opening=1;
    if(!panel.dc||pane.top<bar.bottom)return 126;
    click(pane.left+140,pane.top+25);paint();
    StringCchCopyW(sample.path,kMax,L"fdSnap-adjust.png");if(!writePng(&sample))return 125;
    if(same(785,97)||!same(895,140))return 127;
    adjustImage(85);hidePanel();
    mouse(WM_LBUTTONDOWN,784,96);mouse(WM_LBUTTONUP,766,70);
    if(!selected||region.top!=70||region.left!=766)return 107;
    captureProc(screen,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),MAKELPARAM(180,86));
    if(wid(region)>=650||hgt(region)>=346)return 108;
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
    HWND child=CreateWindowW(L"BUTTON",L"",WS_CHILD|WS_VISIBLE,36,40,90,32,parent,nullptr,instance,nullptr);
    RECT box{};if(!parent||!child||!GetWindowRect(child,&box))return 128;
    OffsetRect(&box,-originX,-originY);
    RECT picked=elementAt(parent,{box.left+6,box.top+6},frame.bounds());
    DestroyWindow(parent);
    if(!EqualRect(&picked,&box))return 129;
    closeCapture();DestroyWindow(screen);out.pixels.clear();return 0;
}
