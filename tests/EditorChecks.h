#pragma once
#ifdef FDSNAP_VISUAL_TEST
// F10 advances a generated document in the live preview HWNDs. The
// fixture never starts a desktop sampler or posts wheel events to other apps.
bool scrollFixture(){
    using namespace Stitch;
    if(expanded)return true;
    if(!control){
        WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=instance;c.lpszClassName=L"fdSnap.Stitch.Test";
        c.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&c);
        monitor={66,48,930,632};source={94,64,534,464};stripBox={108,506,714,564};
        control=CreateWindowExW(WS_EX_APPWINDOW|WS_EX_TOPMOST,c.lpszClassName,L"fdSnap 长截图",WS_POPUP,
            stripBox.left,stripBox.top,panelWidth,panelHeight,nullptr,nullptr,instance,nullptr);
        if(!control||!before.create(440,400))return false;
        paused=blocked=true;
        HRGN round=CreateRoundRectRgn(0,0,panelWidth+1,panelHeight+1,32,32);
        if(round&&!SetWindowRgn(control,round,FALSE))DeleteObject(round);
    }
    if(buffer.n>6)return true;
    int y0=buffer.data?(buffer.n+1)*200:0;
    Surface page;
    if(!page.create(440,400))return false;
    Pref::fillSolid(page.dc,page.bounds(),0xfafafa);
    for(int i=0;i<2;i++){
        int index=y0/200+i,top=i*200;
        U colors[]={0x355072,0x437870,0x946346,0x645285};
        U color=colors[index%4];
        Pref::fillSolid(page.dc,{16,top+16,424,top+82},color);
        WCHAR number[64];StringCchPrintfW(number,64,L"%02d     /     设计记录",index+1);
        typeLayer.add({35,top+22,360,top+76},number,23,0xffffff,true);
        typeLayer.add({23,top+96,412,top+130},L"截图与标注    ·    Windows",20,0x202329);
        typeLayer.add({23,top+136,412,top+166},L"Frame size and motion quality",18,0x525860);
        Pref::fillSolid(page.dc,{23,top+179,202+index*14,top+182},color);
    }
    typeLayer.flush(page.dc,page.bounds());GdiFlush();
    bool ok=!buffer.data?buffer.begin(page,false):
        backup.take(before,before.bounds())&&buffer.append(page.pixels,{200,0});
    if(ok)CopyMemory(before.pixels,page.pixels,440*400*4);
    page.clear();if(!ok)return false;
    ShowWindow(control,SW_SHOW);updateOverview();InvalidateRect(control,nullptr,FALSE);
    return true;
}
#endif
// The same parent window, child EDIT, renderer and input dispatch as a capture.
// Only the document and its recognition boxes are synthetic.
int editorChecks(bool interactive=false,bool demo=false){
    testing=!interactive;glass=selected=hot=true;automaticText=false;snap=false;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    loadIcons(true);
    constexpr int w=864,h=584;
    WNDCLASSW wc{};wc.lpfnWndProc=captureProc;wc.hInstance=instance;wc.lpszClassName=L"fdSnapEditorChecks";
    if(!RegisterClassW(&wc))return 341;
    screen=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"fdSnap · 编辑校验",
        WS_POPUP|WS_CLIPCHILDREN,66,48,w,h,nullptr,nullptr,instance,nullptr);
    if(!screen||!frame.create(w,h)||!base.create(w,h))return 342;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        float t=Liquid::smooth((x*.35f+y-271)/252);
        frame.pixels[y*w+x]=blend(0xfdfdfc,0xaecbe6,int(t*256));
    }
    typeLayer.add({84,62,758,98},L"设计评审    /    研发记录",18,0x435570,true);
    typeLayer.add({84,116,787,168},L"在这里添加文字，检查底下的内容是否可见。",26,0x202d40);
    typeLayer.add({84,186,790,222},L"Review  2026    ·    December",22,0x41597b);
    typeLayer.add({84,270,786,310},L"拖动工具栏穿过这行文字，再修改标注。",24,0x20314b);
    typeLayer.flush(frame.dc,frame.bounds());GdiFlush();
    words=makeWords();
    if(!words||!words->items.reserve(0))return 343;
    words->count=1;auto& word=words->items[0];
    StringCchCopyW(word.text,257,L"在这里添加文字，检查底下的内容是否可见。");
    word.n=lstrlenW(word.text);word.r={42,82,42+26*word.n,134};
    region={42,34,822,360};tool=Move;pointerPx={132,136};lens();
#ifdef FDSNAP_VISUAL_TEST
    if(interactive){
        wc.lpfnWndProc=prefProc;wc.lpszClassName=L"fdPrefs";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&wc))return 344;
        StringCchCopyW(folder,kMax,L"图片\\fdSnap");
        auto preview=[](){
            snap=true;hidePanel();freeText();tool=Move;
            numTargets=1;targets[0]={18,16,846,556};owners[0]=nullptr;
            SetDCBrushColor(frame.dc,RGB(203,215,230));
            FillRect(frame.dc,&targets[0],(HBRUSH)GetStockObject(DC_BRUSH));
            RECT card{112,86,776,436},button{216,173,494,255};
            SetDCBrushColor(frame.dc,RGB(250,250,252));FillRect(frame.dc,&card,(HBRUSH)GetStockObject(DC_BRUSH));
            SetDCBrushColor(frame.dc,RGB(208,226,247));FillRect(frame.dc,&button,(HBRUSH)GetStockObject(DC_BRUSH));
            typeLayer.add({55,30,600,71},L"窗口",21,0x21374e,true);
            typeLayer.add({144,112,503,149},L"文件列表",19,0x414652);
            typeLayer.add({243,189,443,229},L"选择文件",19,0x263b5d);
            typeLayer.add({162,287,683,314},L"悬停预选这一段，滚轮可以切换层级。",17,0x242833);
            typeLayer.add({162,314,683,341},L"Select one line or the entire paragraph.",17,0x242833);
            typeLayer.add({162,341,683,368},L"单击确认，拖动自由框选。",17,0x242833);
            typeLayer.flush(frame.dc,frame.bounds());GdiFlush();
            POINT origin{};ClientToScreen(screen,&origin);originX=origin.x;originY=origin.y;
            // In the isolated editor F7 also simulates completing the last
            // capture. Exercise reuse without touching the system clipboard.
            displays[0]={frame.bounds(),96};displayCount=1;
            lastArea.record();
            POINT pos{};GetCursorPos(&pos);ScreenToClient(screen,&pos);
            beginSelection(pos,Keys::chord(VK_F7,GetKeyState(VK_MENU)<0?MOD_ALT:0));
            RedrawWindow(screen,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
            initialPreview(screen,pos);
        };
        ShowWindow(screen,SW_SHOWNORMAL);SetForegroundWindow(screen);SetFocus(screen);
        MSG msg{};
        while((IsWindowVisible(screen)||IsWindowVisible(prefs)||Pins::count)&&GetMessageW(&msg,nullptr,0,0)>0){
            // Exercise the real Ctrl+V route without reading or writing the
            // user's clipboard. Substitute text only after it reaches an EDIT.
            if(msg.message==WM_CHAR&&msg.wParam==22&&msg.hwnd&&(msg.hwnd==editor||msg.hwnd==Pref::Find::edit)){
                LPCWSTR sample=msg.hwnd==editor?L"fdSnap 2026  Windows 11":L"快捷键";
                SendMessageW(msg.hwnd,EM_REPLACESEL,TRUE,(LPARAM)sample);continue;
            }
            if((msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYDOWN)&&msg.wParam==VK_F10&&!editor){
                if(!scrollFixture())return 840;
                continue;
            }
            // F5 replaces the synthetic word boxes with real worker results.
            if(msg.hwnd==screen&&msg.message==WM_KEYDOWN&&msg.wParam==VK_F5&&!editor&&!workerBusy){
                if(!host)host=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
                if(!host)return 345;
                freeText();hidePanel();tool=Move;automaticText=true;
                region={42,34,822,360};selected=true;
                Pref::fillSolid(frame.dc,region,0xffffff);
                typeLayer.add({86,64,760,100},L"读数记录",23,0x253147,true);
                typeLayer.add({86,124,760,166},L"读数  108.406593     误差  0.0571",24,0x212633);
                typeLayer.add({86,184,760,228},L"输入 25.75，输出 36.50。",23,0x212633);
                typeLayer.add({86,246,760,290},L"x + y = 15",24,0x212633);
                typeLayer.flush(frame.dc,frame.bounds());GdiFlush();
                recognizeLater();
                InvalidateRect(screen,nullptr,FALSE);
                continue;
            }
            if(host&&msg.hwnd==host&&msg.message==Result){
                hostProc(host,msg.message,msg.wParam,msg.lParam);continue;
            }
            if(msg.hwnd==screen&&msg.message==WM_KEYDOWN&&msg.wParam==VK_F6&&!editor){
                POINT at{248,124};ClientToScreen(screen,&at);HMENU m=trayMenu();
                Popup::show(m,TPM_RIGHTBUTTON|TPM_RETURNCMD,at.x,at.y,screen);DestroyMenu(m);continue;
            }
            if(msg.hwnd==screen&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.wParam==VK_F7&&!editor){preview();continue;}
            if(msg.hwnd==screen&&msg.message==WM_KEYDOWN&&msg.wParam==VK_F9&&!editor){
                constexpr WCHAR note[]=L"fdSnap 2026   ·   Windows 11\r\n把这段文字复制到输入框。\r\nSelect a few words, then zoom.";
                Surface img;Words* source=nullptr;
                POINT at{248,118};ClientToScreen(screen,&at);
                automaticText=true;
                if(!Pins::textSurface(img,note,lstrlenW(note),Popup::dpiAt(at,screen),source)||
                   !Pins::create(img,at,0,false,source,false)){img.clear();discardWords(source);}
                automaticText=false;continue;
            }
            if(msg.message==WM_KEYDOWN&&msg.wParam==VK_F8&&!editor){
                ShowWindow(screen,SW_HIDE);showSettings(true);ShowWindow(screen,SW_SHOWNOACTIVATE);continue;
            }
            if(prefs&&msg.hwnd==prefs&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)){
                DispatchMessageW(&msg);continue;
            }
            if(msg.hwnd!=editor||Draft::composing||Keys::event(Keys::Typing,msg.wParam)==Keys::None)
                TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Stitch::stop();if(prefs)DestroyWindow(prefs);
        return 0;
    }
#endif
    Surface out,original;
    if(!out.create(w,h)||!original.take(frame,frame.bounds()))return 345;
    auto shot=[&](LPCWSTR name){
        present(out.dc,out.bounds());GdiFlush();SaveTask t{};borrowCrop(t,out,out.bounds());
        StringCchCopyW(t.path,kMax,name);return writePng(&t);
    };
    auto mouse=[](UINT m,int x,int y){SendMessageW(screen,m,0,MAKELPARAM(x,y));};
    auto click=[&](int x,int y){mouse(WM_LBUTTONDOWN,x,y);mouse(WM_LBUTTONUP,x,y);};
    auto drag=[&](int x,int y,int u,int v){
        mouse(WM_LBUTTONDOWN,x,y);
        mouse(WM_MOUSEMOVE,(x+u)/2,(y+v)/2);
        mouse(WM_MOUSEMOVE,u,v);mouse(WM_LBUTTONUP,u,v);
    };
    auto button=[](int i){return bar.left+toolPx(5)+buttonWidth*i+buttonWidth/2;};
    auto same=[&](){GdiFlush();return !memcmp(frame.pixels,original.pixels,w*h*4);};
    // The color editor works on a draft. Only an explicit commit changes the six saved colors.
    U parsed=0;
    if(!Ink::parse(L"#3aF",parsed)||parsed!=0x33aaff||!Ink::parse(L"AF21e1",parsed)||
       parsed!=0xaf21e1||Ink::parse(L"12",parsed)||Ink::parse(L"#FFFFFX",parsed))return 381;
    for(U col=0;col<=0xffffff;col+=401){
        Ink::HSV hsv;hsv.set(col);if(hsv.color()!=col)return 382;
        for(int mode=0;mode<2;mode++){
            WCHAR formatted[48];Ink::format(col,mode!=0,formatted);
            if(!Ink::parseClipboard(formatted,ARRAYSIZE(formatted),parsed)||parsed!=col)return 930;
        }
    }
    if(!Ink::parseClipboard(L" \t#3aF\r\n",9,parsed)||parsed!=0x33aaff||
       !Ink::parseClipboard(L"RGB( 1, 2,255 )",16,parsed)||parsed!=0x0102ff)return 931;
    LPCWSTR badValues[]={L"0x001122",L"rgb(1,2,3,4)",L"rgb(-1,2,3)",L"rgb(1,256,3)",L"rgb(,1,3)",L"rgb(1,2,3)X"};
    for(auto bad:badValues)
        if(Ink::parseClipboard(bad,lstrlenW(bad)+1,parsed)||parsed!=0x0102ff)return 932;
    if(Ink::parseClipboard(L"#ffffff",7,parsed)||Ink::parseClipboard(nullptr,0,parsed))return 933;
    if(Ink::darkText(0x4e387b)||!Ink::darkText(0xfefef0))return 383;
    Ink::show(screen,{550,250});
    if(!Ink::dialog||!Ink::face.dc||Ink::dim)return 384;
    auto picker=[](UINT m,int x,int y){SendMessageW(Ink::dialog,m,0,MAKELPARAM(Ink::px(x),Ink::px(y)));};
    if(demo){
        HANDLE raw=CreateFileW(L"color.bgra",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(raw==INVALID_HANDLE_VALUE)return 394;
        U lastColor=0;
        for(int i=0;i<150;i++){
            replayClock=1000+i*1000/60;
            auto move=[](float t,int from,int to){return from+int(roundf((to-from)*Liquid::smooth(t)));};
            if(i>=5&&i<=48)picker(i==5?WM_LBUTTONDOWN:i==48?WM_LBUTTONUP:WM_MOUSEMOVE,
                move((i-5)/43.f,21,193),Ink::hueY);
            if(i>=63&&i<=127){
                float p=(i-63)/64.f;
                int x=p<.62f?move(p/.62f,235,69):move((p-.62f)/.38f,69,226);
                int y=p<.45f?move(p/.45f,71,207):move((p-.45f)/.55f,207,103);
                picker(i==63?WM_LBUTTONDOWN:i==127?WM_LBUTTONUP:WM_MOUSEMOVE,x,y);
            }
            Ink::contact.tick(replayClock);
            if(!Ink::render())return 395;
            if(((i>48&&i<63)||i>127)&&lastColor!=Ink::current())return 396;
            lastColor=Ink::current();
            DWORD bytes=Ink::face.w*Ink::face.h*4,n=0;
            if(!WriteFile(raw,Ink::face.pixels,bytes,&n,nullptr)||n!=bytes)return 397;
        }
        CloseHandle(raw);replayClock=0;
        if(Ink::contact.part||Ink::contact.lift||!same())return 398;
    }
    picker(WM_LBUTTONDOWN,160,Ink::hueY);picker(WM_LBUTTONUP,190,Ink::hueY);
    picker(WM_LBUTTONDOWN,134,92);picker(WM_MOUSEMOVE,218,77);
    if(!Ink::render()||Ink::current()==Ink::defaults[0])return 385;
    Ink::roundFrame(false);
    SaveTask paletteFile{};paletteFile.alpha=true;borrowCrop(paletteFile,Ink::face,Ink::face.bounds());
    StringCchCopyW(paletteFile.path,kMax,L"fdSnap-color.png");
    if(!writePng(&paletteFile))return 386;
    picker(WM_LBUTTONUP,218,77);
    picker(WM_LBUTTONDOWN,82,24);picker(WM_MOUSEMOVE,138,24);
    if(Ink::index!=2||Ink::checkedIndex()!=0||Ink::checkedWell(false)!=0||!Ink::render())return 411;
    picker(WM_MOUSEMOVE,178,24);
    // Release in the same well as the last move: there is no color change
    // on mouse-up to invalidate the owner's checkmark automatically.
    tool=PenTool;lens();if(!showPanel())return 507;
    // The test owner is hidden, so the window manager can skip WM_PAINT.
    // Compare the actual rendered row before and after the commit.
    Surface before;
    present(out.dc,frame.bounds());
    if(!before.take(out,pane))return 508;
    picker(WM_LBUTTONUP,178,24);
    if(Ink::index!=3||Ink::checkedIndex()!=3||Ink::checkedWell(false)!=3)return 412;
    present(out.dc,frame.bounds());GdiFlush();
    int pixelsChanged=0;
    for(int y=0;y<before.h;y++)for(int x=0;x<before.w;x++)
        pixelsChanged+=before.pixels[y*before.w+x]!=out.pixels[(y+pane.top)*w+x+pane.left];
    before.clear();if(pixelsChanged<12)return 509;
    hidePanel();tool=Move;lens();
    picker(WM_LBUTTONDOWN,178,24);picker(WM_MOUSEMOVE,242,24);picker(WM_LBUTTONUP,242,48);
    if(Ink::index!=3)return 413;
    Ink::select(0);
    Ink::tabFocus(false);Ink::keyDown(VK_RIGHT);
    if(Ink::focusId!=10||Ink::index!=1)return 934;
    Ink::tabFocus(true);if(Ink::focusId!=8)return 935;
    Ink::tabFocus(true);Ink::tabFocus(true);if(Ink::focusId!=6)return 936;
    Ink::tabFocus(true);Ink::tabFocus(true);Ink::tabFocus(true);Ink::tabFocus(true);
    float hue=Ink::hsv.h;
    Ink::keyDown(VK_RIGHT);
    if(Ink::focusId!=2||Ink::hsv.h<=hue||!Ink::render())return 937;
    Ink::select(0);
    Ink::keyDown('F');Ink::keyDown('3');Ink::dismiss(true);
    if(!Ink::dialog||!Ink::invalid)return 387;
    if(!Ink::render())return 938;
    Ink::roundFrame(false);
    StringCchCopyW(paletteFile.path,kMax,L"fdSnap-color-incomplete.png");
    if(!writePng(&paletteFile))return 939;
    Ink::tabFocus(false);
    if(Ink::focusId!=6)return 940;
    Ink::tabFocus(true);Ink::keyDown('F');Ink::keyDown('3');
    Ink::keyDown('C');
    if(Ink::invalid||Ink::current()!=0xff33cc)return 388;
    Ink::dismiss(false);
    if(Ink::dialog||Ink::current()!=Ink::defaults[0]||!same())return 389;
    if(!PatBlt(frame.dc,0,0,w,h,BLACKNESS))return 418;
    GdiFlush();Ink::show(screen,{550,250});
    if(!Ink::dialog||!Ink::dim||!Ink::render())return 419;
    Ink::roundFrame(false);
    SaveTask darkPicker{};darkPicker.alpha=true;borrowCrop(darkPicker,Ink::face,Ink::face.bounds());
    StringCchCopyW(darkPicker.path,kMax,L"fdSnap-color-dark.png");
    if(!writePng(&darkPicker))return 420;
    Ink::dismiss(false);
    if(!BitBlt(frame.dc,0,0,w,h,original.dc,0,0,SRCCOPY)||!same())return 421;
    glass=false;Ink::show(screen,{550,250});
    if(!Ink::dialog||Ink::optical||!Ink::render())return 409;
    Ink::roundFrame(false);
    SaveTask flatPicker{};flatPicker.alpha=true;borrowCrop(flatPicker,Ink::face,Ink::face.bounds());
    StringCchCopyW(flatPicker.path,kMax,L"fdSnap-color-flat.png");
    if(!writePng(&flatPicker))return 410;
    Ink::dismiss(false);glass=true;
    SendMessageW(screen,WM_KEYDOWN,'C',0);
    if(!Ink::picking||!Ink::dialog)return 390;
    mouse(WM_MOUSEMOVE,126,142);
    SendMessageW(screen,WM_KEYDOWN,VK_RIGHT,0);
    if(Ink::sampleAt.x!=127||!shot(L"fdSnap-eyedropper.png"))return 391;
    WCHAR pos[48];Ink::coords(pos);if(wcscmp(pos,L"85, 108"))return 392;
    U pixel=frame.pixels[142*w+127]&0xffffff;
    {
        bool prior=Ink::optical;
        POINT sample=Ink::sampleAt;
        int count=displayCount;
        Display saved[]={displays[0],displays[1]};
        displays[0]={{0,0,400,h},96};
        displays[1]={{400,40,w,h},192};displayCount=2;
        for(int side=0;side<2;side++){
            Ink::sampleAt={side?401:399,132};
            int scale=0;RECT at=Ink::lensRect(&scale),area=displays[side].area;
            if(scale!=displays[side].dpi||at.left<area.left||at.right>area.right||
               at.top<area.top||at.bottom>area.bottom||PtInRect(&at,Ink::sampleAt))return 960;
            for(int glassy=0;glassy<2;glassy++){
                Ink::optical=glassy!=0;
                present(out.dc,frame.bounds());GdiFlush();
                int cell=(wid(at)-2*MulDiv(6,scale,96))/13;
                int y=at.top+MulDiv(8,scale,96)+6*cell+cell/2;
                int x=at.left+(wid(at)-13*cell)/2+6*cell+cell/2;
                U sampleColor=frame.pixels[Ink::sampleAt.y*w+Ink::sampleAt.x];
                if(((out.pixels[y*w+x]^sampleColor)&0xffffff)||
                   ((out.pixels[at.top*w+at.left]^frame.pixels[at.top*w+at.left])&0xffffff))return 961;
            }
        }
        if(!shot(L"fdSnap-eyedropper-200.png"))return 962;
        Ink::sampleAt=sample;Ink::optical=prior;
        displays[0]=saved[0];displays[1]=saved[1];displayCount=count;
    }
    SendMessageW(screen,WM_KEYDOWN,VK_RETURN,0);Ink::dismiss(true);
    if(Ink::dialog||Ink::loupe.dc||Ink::current()!=pixel||!same())return 393;
    Ink::wells[0]=Ink::defaults[0];
    click(button(Mask),bar.top+20);
    if(!panel.dc||tool!=Mask)return 399;
    click(pane.left+317,pane.top+98);
    if(!Ink::dialog||!Ink::covering)return 400;
    Ink::keyDown('2');Ink::keyDown('5');Ink::keyDown('B');Ink::dismiss(true);
    if(style!=4||Ink::solid()!=0x2255bb||Ink::current()!=Ink::defaults[0])return 401;
    drag(153,139,263,139);GdiFlush();
    for(int y=122;y<=156;y++)for(int x=153;x<=263;x++)if(frame.pixels[y*w+x]!=0x2255bb)return 402;
    if(!shot(L"fdSnap-mask-color.png"))return 403;
    // Hide the covered pixels outside the crop, edit at a different origin,
    // then restore both histories without shifting or revealing the cover.
    RECT full=region;Surface masked,twice;
    if(!masked.take(frame,frame.bounds()))return 881;
    auto identical=[&](const Surface& check){GdiFlush();return !memcmp(frame.pixels,check.pixels,w*h*4);};
    drag(region.left,region.top,300,94);
    if(!changed||region.left!=300||region.top!=94||!panel.dc||words||!identical(masked))return 882;
    command(ShapeTool,{});Marks::type=Marks::Box;
    drag(374,174,528,234);
    if(identical(masked)||!twice.take(frame,frame.bounds()))return 883;
    drag(region.left,region.top,full.left,full.top);
    if(!EqualRect(&region,&full)||!identical(twice)||frame.pixels[139*w+212]!=0x2255bb)return 884;
    command(Move,{});
    drag(394,252,412,257);
    if(region.left!=full.left+18||region.top!=full.top+5||!identical(twice))return 885;
    drag(412,257,394,252);
    if(!EqualRect(&region,&full)||!Marks::step(false)||!identical(masked)||!Marks::step(false)||!same())return 886;
    if(!Marks::step(true)||!identical(masked)||!Marks::step(true)||!identical(twice))return 887;
    if(!Marks::step(false)||!Marks::step(false)||!same())return 888;
    masked.clear();twice.clear();command(Mask,{});opening=1;
    click(pane.left+213,pane.top+25);click(pane.left+317,pane.top+128);
    if(!Ink::dialog||!Ink::covering||style!=1)return 404;
    Ink::dismiss(false);if(style!=1)return 405;
    // Pixelation stays in place through all four edges and all four corners.
    style=0;drag(164,140,364,140);
    if(same()||!masked.take(frame,frame.bounds()))return 899;
    const int grips[]={1,2,4,8,5,6,9,10};
    for(int grip:grips){
        int x=grip&1?full.left:grip&2?full.right:(full.left+full.right)/2;
        int y=grip&4?full.top:grip&8?full.bottom:(full.top+full.bottom)/2;
        int dx=grip&1?-15:grip&2?15:0,dy=grip&4?-14:grip&8?14:0;
        drag(x,y,x+dx,y+dy);
        RECT want={full.left+(grip&1?dx:0),full.top+(grip&4?dy:0),
                   full.right+(grip&2?dx:0),full.bottom+(grip&8?dy:0)};
        if(!EqualRect(&region,&want)||!identical(masked)||!panel.dc)return 900+grip;
        drag(x+dx,y+dy,x,y);
        if(!EqualRect(&region,&full)||!identical(masked))return 911+grip;
    }
    drag(full.left,full.top,0,0);
    if(region.left||region.top||!identical(masked))return 922;
    drag(3,3,full.left+3,full.top+3);
    if(!EqualRect(&region,&full)||!Marks::step(false)||!same())return 923;
    masked.clear();
    // Start a fresh editing session after proving the mask undo restored every pixel.
    Marks::reset();changed=false;style=0;Ink::covers[0]=Ink::maskDefaults[0];
    click(button(TextTool),bar.top+20);click(186,121);
    if(!editor||tool!=TextTool||!panel.dc||changed)return 346;
    HWND initial=editor;
    HRGN visible=CreateRectRgn(0,0,0,0);int status=GetWindowRgn(editor,visible);DeleteObject(visible);
    RECT bounds{};if(!GetClientRect(editor,&bounds)||wid(bounds)>1||hgt(bounds)>1)return 369;
    if(status!=NULLREGION||!draftImage.dc||!shot(L"fdSnap-empty-editor.png"))return 347;
    for(int y=draftRect.top+3;y<draftRect.bottom;y++)for(int x=draftRect.left+5;x<draftRect.right-2;x++)
        if((out.pixels[y*w+x]&0xffffff)!=(frame.pixels[y*w+x]&0xffffff))return 348;
    SetWindowTextW(editor,L"审阅 123");
    if(!same()||!shot(L"fdSnap-editor.png"))return 349;
    click(pane.left+317,pane.top+63);
    if(!Ink::dialog||Ink::covering||editor!=initial||!panel.dc)return 406;
    Ink::keyDown('7');Ink::keyDown('0');Ink::keyDown('B');
    if(Ink::current()!=0x7700bb||!same()||!shot(L"fdSnap-editor-color.png"))return 407;
    Ink::dismiss(false);
    if(Ink::current()!=Ink::defaults[0]||!panel.dc||editor!=initial||!same())return 408;
    drag(pane.left+111,pane.top+26,pane.left+143,pane.top+26);
    click(pane.left+92,pane.top+63);
    if(editor!=initial||!panel.dc||Draft::size!=40||Draft::ink!=1||!same()||Draft::overflow)return 350;
    drag(draftRect.left+2,draftRect.top+7,draftRect.right-3,draftRect.top+7);
    DWORD start=0,end=0;SendMessageW(editor,EM_GETSEL,(WPARAM)&start,(LPARAM)&end);
    if(start!=0||end!=6)return 351;
    SendMessageW(editor,EM_REPLACESEL,TRUE,(LPARAM)L"评审通过");
    if(wcscmp(Draft::text,L"评审通过")||!same())return 352;
    int edge=Draft::outline.left+2;
    drag(edge,130,edge+48,241);
    if(draftRect.left!=234||draftRect.top!=232||!same())return 368;
    if(!shot(L"fdSnap-editor-style.png"))return 353;
    auto from=bar;int handle=bar.right-12;
    drag(handle,bar.top+20,handle-94,249);
    if(!editor||editor!=initial||!manualBar||!panel.dc||bar.top!=229||!same())return 354;
    if(!shot(L"fdSnap-editor-drag.png"))return 355;
    drag(bar.right-12,bar.top+20,handle,from.top+20);
    if(!EqualRect(&from,&bar)||!panel.dc||editor!=initial||!same())return 356;
    SendMessageW(editor,WM_KEYDOWN,VK_RETURN,0);
    if(editor!=initial||!panel.dc)return 370;
    SendMessageW(editor,EM_REPLACESEL,TRUE,(LPARAM)L"第二行");
    if(wcscmp(Draft::text,L"评审通过\r\n第二行")||Draft::overflow)return 371;
    int nearX=draftRect.left+20,nearY=Draft::outline.top-3;
    drag(nearX,nearY,nearX+36,nearY-21);
    if(editor!=initial||draftRect.left!=270||draftRect.top!=211||!same())return 422;
    int outer=Draft::outline.bottom+2;
    drag(nearX+36,outer,nearX,outer+21);
    if(editor!=initial||draftRect.left!=234||draftRect.top!=232||!same())return 423;
    edge=Draft::outline.left+2;
    drag(edge,draftRect.top+10,edge+366,198);
    if(draftRect.left!=600||draftRect.top!=188||!panel.dc||!same())return 372;
    if(!shot(L"fdSnap-multiline.png"))return 373;
    // Live multiline input must remain editable even if it temporarily overflows.
    drag(region.right,region.bottom,704,74);
    if(editor!=initial||!Draft::overflow||region.bottom!=74||!panel.dc||!same())return 889;
    drag(region.right,region.bottom,full.right,full.bottom);
    if(editor!=initial||Draft::overflow||wcscmp(Draft::text,L"评审通过\r\n第二行")||
       !EqualRect(&region,&full)||!same())return 890;
    RECT textArea=draftRect;Surface expected;
    if(!expected.take(draftImage,draftImage.bounds()))return 357;
    if(Keys::match(Keys::Typing,Keys::chord(VK_RETURN,MOD_CONTROL))!=Keys::Finish||
       Keys::match(Keys::Typing,Keys::chord(VK_RETURN,MOD_SHIFT))!=Keys::ExtraLine)return 374;
    if(!Keys::assign(Keys::Finish,VK_F6))return 375;
    SendMessageW(editor,WM_KEYDOWN,VK_F6,0);GdiFlush();
    if(editor||!changed||!panel.dc||same())return 358;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        U want=PtInRect(&textArea,{x,y})?expected.pixels[(y-textArea.top)*expected.w+x-textArea.left]:original.pixels[y*w+x];
        if(frame.pixels[y*w+x]!=want)return 359;
    }
    Surface written;
    if(!written.take(frame,frame.bounds()))return 891;
    drag(region.left,region.top,98,62);
    if(region.left!=98||region.top!=62||!identical(written)||!panel.dc||tool!=TextTool)return 892;
    if(!shot(L"fdSnap-resize-edited.png"))return 893;
    click(button(Undo),bar.top+20);
    if(!panel.dc||!same()||!Marks::step(true)||!identical(written))return 360;
    drag(region.left,region.top,full.left,full.top);
    if(!EqualRect(&region,&full)||!identical(written))return 894;
    written.clear();
    click(236,232);
    if(!editor||!panel.dc)return 361;
    SetWindowTextW(editor,L"撤回本次输入");
    SendMessageW(editor,WM_KEYDOWN,VK_ESCAPE,0);
    if(editor||!panel.dc||!Marks::step(false)||!same())return 362;
    click(818,352);if(!editor)return 363;
    SetWindowTextW(editor,L"边缘");
    if(draftRect.right>region.right||draftRect.bottom>region.bottom)return 364;
    click(button(PenTool),bar.top+20);
    if(editor||!panel.dc||tool!=PenTool||same())return 365;
    drag(button(PenTool),bar.top+20,button(PenTool)-39,145);
    if(bar.top!=125||!panel.dc||tool!=PenTool)return 366;
    RECT moved=bar;drag(510,282,702,312);
    if(!panel.dc||!EqualRect(&moved,&bar))return 367;
    if(!written.take(frame,frame.bounds()))return 895;
    drag(region.right,196,772,196);
    if(region.right!=772||!identical(written))return 896;
    auto roll=[&](int delta){SendMessageW(screen,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),
        MAKELPARAM(originX+512,originY+300));};
    roll(-120);
    if(region.right>=772||region.top<=full.top||!identical(written))return 897;
    int shrunk=wid(region);roll(120);
    if(wid(region)<=shrunk||!identical(written)||!EqualRect(&moved,&bar)||words)return 898;
    written.clear();
    // Retain independent mark geometry, never the visual handles in the export.
    auto fresh=[&](){
        hidePanel();Marks::reset();tool=Move;manualBar=changed=false;
        region=full;selected=true;imageEdit={};borderDpi=96;pointerPx={150,130};
        BitBlt(frame.dc,0,0,w,h,original.dc,0,0,SRCCOPY);GdiFlush();
        lens();thickness=4;markInk=0;Ink::wells[0]=Ink::defaults[0];
    };
    auto shapeTool=[&](int which){
        Marks::clearFocus();hidePanel();tool=ShapeTool;Marks::type=which;
    };
    fresh();shapeTool(Marks::Box);
    drag(121,104,278,203);
    if(Marks::count!=1||Marks::focus!=0||!shot(L"fdSnap-mark-selected.png"))return 1001;
    Surface firstBox;
    if(!firstBox.take(frame,frame.bounds()))return 1002;
    if(!identical(firstBox)||!Marks::focused())return 1003;
    drag(278,203,355,234);
    RECT enlarged{121,104,355,234};
    auto checkBox=[&](int id,RECT want){auto box=Marks::items[id].box();return EqualRect(&box,&want);};
    if(!checkBox(0,enlarged)||!EqualRect(&region,&full)||Marks::count!=1)return 1004;
    mouse(WM_LBUTTONDOWN,121,154);mouse(WM_MOUSEMOVE,255,117);
    if(!shot(L"fdSnap-mark-moving.png"))return 1005;
    SendMessageW(screen,WM_KEYDOWN,VK_ESCAPE,0);
    if(!IsWindow(screen)||dragKind||!checkBox(0,enlarged)||!selected)return 1006;
    drag(121,154,203,172);
    if(!checkBox(0,{203,122,437,252})||Marks::older.n!=3)return 1007;
    if(!shot(L"fdSnap-mark-moved.png"))return 1008;
    if(!Marks::step(false)||!checkBox(0,enlarged)||!Marks::step(false)||!identical(firstBox))return 1009;
    if(!Marks::step(true)||!Marks::step(true))return 1010;
    firstBox.clear();
    shapeTool(Marks::Arrow);drag(467,146,654,200);
    drag(654,200,690,246);
    if(!checkBox(1,{467,146,690,246}))return 1011;
    // Return to the first shape after drawing the second, without disturbing it.
    command(Move,{});drag(203,144,185,138);
    if(Marks::focus!=0||!checkBox(0,{185,116,419,246})||!checkBox(1,{467,146,690,246}))return 1012;
    auto key=[](int id){SendMessageW(screen,WM_KEYDOWN,Keys::items[id].value&255,0);};
    key(Keys::NextMark);if(Marks::focus!=1)return 1013;
    key(Keys::DeleteMark);if(Marks::items[1].exists()||!Marks::items[0].exists())return 1014;
    stepAnnotation(false);
    if(!checkBox(1,{467,146,690,246}))return 1015;
    click(185,143);key(Keys::EditMark);opening=1;
    if(!panel.dc||tool!=ShapeTool||Marks::focus!=0)return 1016;
    RECT selectedBox=Marks::items[0].box(),intersection{};
    if(IntersectRect(&intersection,&pane,&selectedBox))return 1063;
    click(pane.left+76,pane.top+136);
    if(Marks::items[0].color!=Ink::wells[1]||Marks::items[1].color!=Ink::defaults[0])return 1017;
    int steps=Marks::older.n;
    drag(pane.left+119,pane.top+99,pane.left+230,pane.top+99);
    if(Marks::items[0].size<=4||Marks::older.n!=steps+1||!shot(L"fdSnap-mark-style.png"))return 1018;
    stepAnnotation(false);if(Marks::items[0].size!=4)return 1019;
    fresh();
    for(int kind=Marks::Box;kind<Marks::Types;kind++){
        shapeTool(kind);drag(180,126,344,222);
        auto& mark=Marks::items[0];
        if(mark.kind!=kind)return 1020+kind;
        if(kind==Marks::Number)drag(180,126,200,141);
        else drag(344,222,418,251);
        if(kind==Marks::Number?(mark.a.x!=200||mark.a.y!=141):!checkBox(0,{180,126,418,251}))return 1030+kind;
        if(!Marks::step(false)||!Marks::step(false)||!same())return 1040+kind;
        fresh();
    }
    tool=PenTool;drag(142,121,277,177);command(Move,{});
    drag(208,149,220,168);drag(289,196,338,221);
    if(!checkBox(0,{154,140,338,221})||Marks::count!=1)return 1050;
    fresh();tool=Mask;diam=40;style=0;drag(300,166,489,166);
    if(Marks::pick({359,166}).index>=0)return 1051;
    shapeTool(Marks::Oval);drag(243,116,409,264);
    drag(409,264,562,312);
    GdiFlush();if((frame.pixels[166*w+360]&0xffffff)!=Ink::solid())return 1052;
    if(!Marks::step(false)||!Marks::step(false)||!Marks::step(false)||!same())return 1053;
    fresh();tool=Mask;style=1;diam=30;grain=11;drag(173,130,273,142);
    command(Move,{});drag(220,136,245,152);
    if(!checkBox(0,{198,146,298,158})||!Marks::step(false)||!Marks::step(false)||!same())return 1054;
    fresh();tool=TextTool;txtSize=26;
    click(180,113);if(!editor)return 1055;
    SetWindowTextW(editor,L"你好\r\nWindows");
    if(!commitText(true)||Marks::count!=1)return 1056;
    command(Move,{});drag(194,121,282,136);
    if(Marks::focus!=0||Marks::items[0].a.x!=268)return 1057;
    auto corner=Marks::items[0].b;drag(corner.x,corner.y,corner.x+44,corner.y+24);
    if(Marks::items[0].size<=26)return 1058;
    key(Keys::EditMark);
    if(!editor||wcscmp(Draft::text,L"你好\r\nWindows"))return 1059;
    DWORD startPos=0,endPos=0;
    SendMessageW(editor,EM_GETSEL,(WPARAM)&startPos,(LPARAM)&endPos);
    if(startPos!=endPos||endPos!=lstrlenW(Draft::text))return 1075;
    SendMessageW(editor,WM_CHAR,1,0);
    SendMessageW(editor,EM_GETSEL,(WPARAM)&startPos,(LPARAM)&endPos);
    if(startPos||endPos!=lstrlenW(Draft::text))return 1076;
    SendMessageW(editor,EM_REPLACESEL,TRUE,(LPARAM)L"第二次编辑");
    if(!commitText(true)||Marks::count!=1||wcscmp(Marks::items[0].data.ptr->text,L"第二次编辑"))return 1060;
    if(!Marks::step(false)||wcscmp(Marks::items[0].data.ptr->text,L"你好\r\nWindows"))return 1061;
    if(!shot(L"fdSnap-mark-caption.png"))return 1062;
    click(288,141);
    if(!editor||Marks::typing!=0)return 1064;
    SetWindowTextW(editor,L"discard");
    if(!commitText(false)||wcscmp(Marks::items[0].data.ptr->text,L"你好\r\nWindows"))return 1065;
    // A lower layer moving into or out of a lens must update the entire lens.
    fresh();shapeTool(Marks::Box);drag(266,153,288,184);
    shapeTool(Marks::Magnifier);drag(164,102,436,251);
    command(Move,{});key(Keys::NextMark);
    if(Marks::focus!=0)return 1066;
    drag(266,160,106,160);
    if(!checkBox(0,{106,153,128,184})||!written.take(frame,frame.bounds()))return 1067;
    if(!Marks::compose(region)||!identical(written))return 1068;
    written.clear();
    // Edge hits, deletion of the last item and interrupted drags.
    fresh();shapeTool(Marks::Box);drag(121,127,270,212);
    drag(121,127,region.left+1,region.top+1);
    drag(region.left+1,region.top+1,115,135);
    if(!EqualRect(&region,&full)||!checkBox(0,{115,135,270,212}))return 1069;
    mouse(WM_LBUTTONDOWN,270,212);mouse(WM_MOUSEMOVE,386,252);ReleaseCapture();
    if(dragKind||!checkBox(0,{115,135,270,212}))return 1070;
    key(Keys::DeleteMark);
    if(!same()||changed||Marks::count||!Marks::step(false)||!checkBox(0,{115,135,270,212}))return 1071;
    fresh();tool=Mask;style=1;diam=32;grain=12;drag(202,130,401,170);
    style=0;drag(202,130,473,130);
    if(Marks::count!=2||!Marks::items[1].fixed())return 1072;
    command(Move,{});key(Keys::NextMark);
    if(Marks::focus!=0)return 1073;
    drag(299,150,344,198);
    if((frame.pixels[130*w+260]&0xffffff)!=Ink::solid())return 1074;
    // Return to a caption from an empty text box or another active draft.
    fresh();tool=TextTool;txtSize=24;
    click(120,100);if(!editor)return 1080;
    SetWindowTextW(editor,L"第一段 abc");
    click(437,206);
    if(!editor||Marks::count!=1||*Draft::text||Marks::typing!=-1)return 1081;
    click(149,111);
    if(!editor||Marks::typing!=0||wcscmp(Draft::text,L"第一段 abc")||Marks::count!=1)return 1082;
    SendMessageW(editor,WM_CHAR,1,0);
    SendMessageW(editor,EM_REPLACESEL,TRUE,(LPARAM)L"改好第一段");
    click(445,215);
    if(!editor||*Draft::text||wcscmp(Marks::items[0].data.ptr->text,L"改好第一段"))return 1083;
    SetWindowTextW(editor,L"第二段");
    click(152,111);
    if(!editor||Marks::typing!=0||wcscmp(Draft::text,L"改好第一段")||Marks::count!=2)return 1084;
    click(465,230);
    if(!editor||Marks::typing!=1||wcscmp(Draft::text,L"第二段")||Marks::count!=2)return 1085;
    SetWindowTextW(editor,L"临时修改");SendMessageW(editor,WM_KEYDOWN,VK_ESCAPE,0);
    if(editor||wcscmp(Marks::items[1].data.ptr->text,L"第二段")||!Marks::step(false)||Marks::count!=1)return 1086;
    if(!Marks::step(true)||Marks::count!=2)return 1087;
    command(Move,{});
    click(149,111);if(editor||Marks::focus!=0)return 1088;
    click(149,111);
    if(!editor||Marks::typing!=0||wcscmp(Draft::text,L"改好第一段"))return 1089;
    if(!commitText(false))return 1090;
    command(Move,{});click(465,230);
    click(button(TextTool),bar.top+20);
    if(!editor||Marks::typing!=1||wcscmp(Draft::text,L"第二段"))return 1091;
    if(!shot(L"fdSnap-caption-reedit.png")||!commitText(false))return 1092;
    command(Move,{});click(149,111);drag(149,111,199,151);
    if(editor||Marks::count!=2||Marks::items[0].a.x!=170||Marks::items[0].a.y!=140)return 1093;
    click(199,151);if(!editor||Marks::typing!=0)return 1094;
    SendMessageW(editor,WM_CHAR,1,0);SendMessageW(editor,EM_REPLACESEL,TRUE,(LPARAM)L"");
    click(465,230);
    if(!editor||Marks::typing!=1||Marks::items[0].exists()||wcscmp(Draft::text,L"第二段"))return 1095;
    if(!commitText(false)||!Marks::step(false)||!Marks::items[0].exists())return 1096;
    // A fresh empty editor must not swallow a click on a nearby caption.
    fresh();tool=TextTool;
    click(225,106);SetWindowTextW(editor,L"caption");
    click(168,106);
    if(!editor||*Draft::text||!Draft::contains({241,116}))return 1097;
    click(241,116);
    if(!editor||Marks::typing!=0||wcscmp(Draft::text,L"caption")||Marks::count!=1)return 1098;
    if(!commitText(false)||!Marks::step(false)||!same())return 1099;
    // Send physical mouse samples, including stationary moves. Compare the
    // final pixels and the reconstructed edit history, not the UI handles.
    fresh();tool=PenTool;thickness=4;
    Pref::fillSolid(frame.dc,region,0xffffff);
    Pref::fillSolid(frame.dc,{430,54,792,328},0x1e2530);GdiFlush();
    auto trace=[&](int n,auto path){
        POINT p=path(0);mouse(WM_LBUTTONDOWN,p.x,p.y);
        for(int i=1;i<=n;i++){
            p=path(i);mouse(WM_MOUSEMOVE,p.x,p.y);
            if(i%4==0)mouse(WM_MOUSEMOVE,p.x,p.y);
        }
        mouse(WM_LBUTTONUP,p.x,p.y);
    };
    for(int dx=0;dx<=364;dx+=364){
        Ink::wells[0]=dx?0x54d5fc:0x0089af;
        trace(291,[&](int i){return POINT{94+dx+i,86+(i+4)/9};});
        Ink::wells[0]=dx?0xff8678:0xea4937;
        trace(400,[&](int i){
            double t=i*.015708;
            return POINT{dx+181+int(round(83*cos(t))),190+int(round(36*sin(t)-11*cos(t)))};
        });
        thickness=3;Ink::wells[0]=dx?0xffefa1:0x24865a;
        trace(142,[&](int i){return POINT{dx+247+i,194+int(round(27*sin(i*.054)))};});
        shapeTool(Marks::Arrow);Ink::wells[0]=dx?0xffffff:0x202632;
        drag(94+dx,266,242+dx,295);
        shapeTool(Marks::Triangle);drag(292+dx,254,381+dx,303);
        Marks::clearFocus();tool=PenTool;thickness=4;
    }
    GdiFlush();
    SaveTask inkFile{};borrowCrop(inkFile,frame,{68,54,792,328});
    StringCchCopyW(inkFile.path,kMax,L"fdSnap-ink.png");
    if(!writePng(&inkFile))return 1100;
    if(!written.take(frame,frame.bounds())||!Marks::compose(region)||!identical(written))return 1101;
    written.clear();
    // A 4px stroke must not grow a ridge along either edge with denser input.
    for(int x=102;x<376;x++){
        int area=0;
        for(int y=80;y<125;y++)area+=255-((frame.pixels[y*w+x]>>16)&255);
        if(abs(area-4*255)>100)return 1102;
    }
    // Taps, repeated moves and a single long jump must paint exactly
    // the same straight stroke for every supported width, including 1px.
    for(int size=1;size<=16;size++){
        fresh();tool=PenTool;thickness=size;Ink::wells[0]=0x17687e;
        mouse(WM_LBUTTONDOWN,113,167);mouse(WM_LBUTTONUP,395,167);
        if(!written.take(frame,frame.bounds()))return 1103;
        fresh();tool=PenTool;thickness=size;Ink::wells[0]=0x17687e;
        trace(282,[](int i){return POINT{113+i,167};});
        if(!identical(written)||!Marks::step(false)||!same()||!Marks::step(true)||!identical(written))return 1104;
        written.clear();
    }
    fresh();tool=PenTool;thickness=1;Ink::wells[0]=0x121212;click(217,142);
    if((frame.pixels[142*w+217]&0xffffff)!=0x121212||frame.pixels[142*w+218]!=original.pixels[142*w+218])return 1105;
    if(!Marks::step(false)||!same())return 1106;
    // Captions use glyph coverage. Check that dark text on white retains
    // neutral, intermediate edge pixels and solid interiors.
    fresh();Pref::fillSolid(frame.dc,region,0xffffff);GdiFlush();
    RECT line{82,91,512,152};
    if(!typeLayer.paragraph(frame,line,L"手写文字  fdSnap  2026",26,0))return 1107;
    int midtones=0,insideInk=0;
    for(int y=line.top;y<line.bottom;y++)for(int x=line.left;x<line.right;x++){
        U c=frame.pixels[y*w+x]&0xffffff;
        if(c!=(c&255)*0x010101)return 1108;
        if(!c)insideInk++;else if(c!=0xffffff)midtones++;
    }
    if(midtones<60||insideInk<40)return 1109;
    fresh();
    expected.clear();out.clear();original.clear();closeCapture();DestroyWindow(screen);screen=nullptr;
    return 0;
}
