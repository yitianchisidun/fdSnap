#pragma once
// Deterministic capture fixtures. These paths do not read the desktop, clipboard, or preferences.
int featureChecks(){
    testing=true;glass=true;snap=false;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;loadIcons(true);
    WCHAR dest[kMax]{},exePath[kMax]{};
    GetModuleFileNameW(nullptr,exePath,kMax);
    if(!resolveSaveFolder(root,dest)||resolveSaveFolder(exePath,dest)||resolveSaveFolder(L"",dest))return 610;
    auto dump=[](Surface& img,LPCWSTR name){
        SaveTask t{};borrowCrop(t,img,img.bounds());StringCchCopyW(t.path,kMax,name);
        GdiFlush();return writePng(&t);
    };
    for(int axis=0;axis<2;axis++){
        const int w=240,h=320;
        Surface current,flat,transposed;
        if(!current.create(axis?h:w,axis?w:h)||!transposed.create(w,h))return 121;
        auto pixel=[](int x,int y)->U{
            U seed=unsigned(y)*7919u+unsigned(x/7)*419u;
            if(y<22||y>=298)return 0xffe8ecf1;
            return 0xff000000u|(((seed>>3)*2246822519u)&0xffffffu);
        };
        auto set=[&](int offset){
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                U px=pixel(x,y);
                if(y>=22&&y<298){
                    unsigned seed=unsigned(y+offset)*7919u+unsigned(x/7)*419u;
                    px=0xff000000u|(((seed>>3)*2246822519u)&0xffffffu);
                }
                current.pixels[axis?x*h+y:y*w+x]=transposed.pixels[y*w+x]=px;
            }
        };
        auto& buf=Stitch::buffer;set(0);
        if(!buf.begin(current,axis))return 122;
        int at=0;
        if(buf.locate(buf.data,transposed.pixels).distance)return 123;
        Surface old;if(!old.take(transposed,transposed.bounds()))return 124;
        GdiFlush();
        int shifts[]={63,89,121,70};
        for(int delta:shifts){
            at+=delta;set(at);auto j=buf.locate(old.pixels,transposed.pixels);
            if(j.distance!=delta||!buf.append(transposed.pixels,j))return 125;
            CopyMemory(old.pixels,transposed.pixels,w*h*4);
        }
        if(!buf.flatten(flat,axis)||buf.h!=h+at)return 126;
        for(int y=0;y<buf.h;y++)for(int x=0;x<w;x++){
            unsigned seed=unsigned(y)*7919u+unsigned(x/7)*419u;
            U px=y<22||y>=buf.h-22?0xffe8ecf1:0xff000000u|(((seed>>3)*2246822519u)&0xffffffu);
            if(flat.pixels[axis?x*buf.h+y:y*w+x]!=px)return 127;
        }
        Surface reversed;
        if(!buf.flatten(reversed,axis,true))return 160;
        for(int y=0;y<buf.h;y++)for(int x=0;x<w;x++){
            int v=buf.h-1-y;
            if(flat.pixels[axis?x*buf.h+y:y*w+x]!=reversed.pixels[axis?x*buf.h+v:v*w+x])return 161;
        }
        for(int back=0;back<=1;back++){
            Stitch::horizontal=axis;Stitch::reverse=back;
            auto& expectedView=back?reversed:flat;
            auto a=expectedView.bounds();
            Surface mini;if(!mini.create(expectedView.w,expectedView.h))return 817;
            Stitch::expanded=true;Stitch::previewPixels(mini,a);Stitch::expanded=false;
            for(int i=0;i<expectedView.w*expectedView.h;i++)
                if((mini.pixels[i]&0xffffff)!=(expectedView.pixels[i]&0xffffff))return 818;
            mini.clear();
            SaveTask task{};Stitch::borrowScroll(task);task.replace=true;
            StringCchPrintfW(task.path,kMax,L"fdSnap-scroll-%d-%d.png",axis,back);
            if(!writePng(&task))return 819;
            Bitmap saved(task.path);
            if(saved.GetWidth()!=UINT(expectedView.w)||saved.GetHeight()!=UINT(expectedView.h))return 820;
            for(int y=0;y<expectedView.h;y+=13)for(int x=0;x<expectedView.w;x+=7){
                Color color;
                if(saved.GetPixel(x,y,&color)!=Ok||color.GetValue()!=expectedView.pixels[y*expectedView.w+x])return 821;
            }
            Stitch::monitor={-1920,0,0,1080};Stitch::source={-1420,70,-160,860};Stitch::stripBox={-1100,875,-494,933};
            RECT preview=Stitch::overviewBox();
            if(!Stitch::outsideSource(preview)||IsRectEmpty(&preview))return 822;
            Stitch::expanded=true;preview=Stitch::overviewBox();Stitch::expanded=false;
            RECT overlap{};
            if(IsRectEmpty(&preview)||IntersectRect(&overlap,&preview,&Stitch::stripBox))return 823;
        }
        reversed.clear();
        Stitch::horizontal=axis;Stitch::reverse=true;
        if(!Stitch::turned.create(w,h))return 162;
        auto flipped=Stitch::rowsOf(current);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(flipped[y*w+x]!=transposed.pixels[(h-1-y)*w+x])return 163;
        Stitch::turned.clear();Stitch::reverse=Stitch::horizontal=false;
        set(at-70);
        if(!buf.rollback(transposed.pixels)||buf.h!=h+at-70||buf.rollback(transposed.pixels))return 164;
        auto again=buf.locate(transposed.pixels,old.pixels);
        if(again.distance!=70||!buf.append(old.pixels,again))return 165;
        for(int y=0;y<buf.h;y++)for(int x=0;x<w;x++)
            if(flat.pixels[axis?x*buf.h+y:y*w+x]!=buf.data[y*w+x])return 166;
        set(1800);
        if(buf.locate(old.pixels,transposed.pixels).distance)return 128;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            old.pixels[y*w+x]=pixel(x,40+y%16);
            transposed.pixels[y*w+x]=pixel(x,40+(y+4)%16);
        }
        if(buf.locate(old.pixels,transposed.pixels).distance)return 129;
        // Text rows with uniform backgrounds, varying glyphs, spaces and a fixed header.
        auto writePage=[](Surface& s,int delta){
            PatBlt(s.dc,0,0,s.w,s.h,WHITENESS);SetBkMode(s.dc,TRANSPARENT);
            for(int row=0;row<25;row++){
                WCHAR msg[68];
                StringCchPrintfW(msg,68,L"%03d  %08x  %08x",row,UINT(row)*2246822519u,UINT(row+7)*19349663u);
                TextOutW(s.dc,7,20+row*23-delta,msg,lstrlenW(msg));
            }
            PatBlt(s.dc,0,0,s.w,20,WHITENESS);
            TextOutW(s.dc,7,2,L"fdSnap",6);GdiFlush();
        };
        writePage(old,0);writePage(transposed,92);
        if(buf.locate(old.pixels,transposed.pixels).distance!=92)return 167;
        buf.clear();current.clear();transposed.clear();old.clear();flat.clear();
    }
    screen=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    if(!screen||!frame.create(930,690)||!base.create(930,690))return 130;
    for(int y=0;y<frame.h;y++)for(int x=0;x<frame.w;x++)
        frame.pixels[y*frame.w+x]=blend(0xb2cbe4,0xfdf9f4,limit((y+x/4)*256/620,0,256));
    selected=true;region={74,56,856,414};tool=ShapeTool;lens();
    if(!strip.dc||!showPanel())return 131;
    if(panelControl({pane.left+154,pane.top+23})!=92||panelControl({pane.left+92,pane.top+137})!=101)return 132;
    hidePanel();
    auto mouse=[](UINT msg,int x,int y){captureProc(screen,msg,0,MAKELPARAM(x,y));};
    int bx=bar.left+5+buttonWidth/2,by=bar.top+buttonWidth/2;
    mouse(WM_LBUTTONDOWN,bx,by);mouse(WM_MOUSEMOVE,bx+buttonWidth,by);
    if(fabsf(heldAt-1)>.1f)return 151;
    mouse(WM_LBUTTONUP,bx+buttonWidth,by);
    if(tool!=ShapeTool)return 152;
    hidePanel();
    for(int i=0;i<Marks::Types;i++){
        Marks::type=i;Marks::ink=i%4;
        int x=120+i%5*145,y=100+i/5*152;
        mouse(WM_LBUTTONDOWN,x,y+68);mouse(WM_MOUSEMOVE,x+58,y+31);mouse(WM_LBUTTONUP,x+88,y);
        if(dragKind||!history.dc||!changed)return 133;
    }
    if(Marks::sequence!=2)return 134;
    Surface expected;
    if(!expected.take(frame,region))return 135;
    GdiFlush();
    for(int i=0;i<10;i++)if(!Marks::step(false))return 136;
    if(history.dc||Marks::sequence!=1)return 137;
    for(int i=0;i<10;i++)if(!Marks::step(true))return 138;
    for(int i=0;i<expected.h;i++)for(int j=0;j<expected.w;j++)
        if((expected.pixels[i*expected.w+j]&0xffffff)!=(frame.pixels[(i+region.top)*frame.w+region.left+j]&0xffffff))return 139;
    expected.clear();
    Marks::type=Marks::Arrow;Marks::ink=1;tool=ShapeTool;lens();
    if(!showPanel())return 140;
    Surface scene;if(!scene.create(frame.w,frame.h))return 141;
    present(scene.dc,frame.bounds());
    if(!dump(scene,L"fdSnap-shapes.png"))return 142;
    scene.clear();hidePanel();
    tool=Mask;style=0;diam=32;
    mouse(WM_LBUTTONDOWN,130,115);mouse(WM_LBUTTONUP,255,115);
    imageEdit.turns=1;imageEdit.radius=9;
    if(!Pins::selection()||Pins::count!=1)return 143;
    HWND w=Pins::windows[0];
    auto pin=(Pins::Pin*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!pin||pin->image.w!=hgt(region)||pin->image.h!=wid(region)||pin->text||pin->image.pixels[0])return 144;
    int k=(200-region.left)*pin->image.w+(region.bottom-1-115);
    if(pin->image.pixels[k]!=0xff24262a)return 145;
    if(Pins::dockAxis(-1915,300,-1920,0,10)!=-1910||Pins::dockAxis(-308,300,-1920,0,10)!=-310||
       Pins::dockAxis(-730,300,-1920,0,10)!=-730)return 453;
    RECT initial{};GetWindowRect(w,&initial);
    POINT at{initial.left+wid(initial)/3,initial.top+hgt(initial)/3};
    auto spin=[&](int delta){SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),MAKELPARAM(at.x,at.y));};
    double beforeZoom=pin->zoom;
    spin(30);if(pin->zoom<=beforeZoom||pin->zoom>=beforeZoom*1.12)return 454;
    spin(-30);
    for(int cycle=0;cycle<12;cycle++){spin(120);spin(-120);}
    RECT after{};GetWindowRect(w,&after);
    if(!EqualRect(&initial,&after)||fabs(pin->zoom-beforeZoom)>.0001||pin->image.pixels[k]!=0xff24262a)return 455;
    replayClock=1;
    spin(120);
    if(!pin->zooming||pin->goal<=beforeZoom)return 786;
    pin->advance(pin->clock+16);
    if(pin->zoom<=beforeZoom||pin->zoom>=pin->goal)return 787;
    spin(120);pin->advance(pin->clock+48);
    if(fabs(pin->goal-beforeZoom*1.12*1.12)>.00001)return 788;
    spin(-240);
    for(int i=0;i<22&&pin->zooming;i++)pin->advance(pin->clock+16);
    GetWindowRect(w,&after);
    if(pin->zooming||fabs(pin->zoom-beforeZoom)>.000001||!EqualRect(&initial,&after))return 789;
    spin(120);pin->resetView(at);replayClock=0;
    if(pin->zooming||pin->zoom!=1)return 790;
    // Exercise actual key routing without depending on physical modifier state.
    using namespace Keys;
    UINT oldKeys[]={items[PinZoomIn].value,items[PinZoomOut].value,items[PinReset].value};
    items[PinZoomIn].value=VK_F6;items[PinZoomOut].value=VK_F7;items[PinReset].value=VK_F8;
    auto keyZoom=[&](UINT vk){SendMessageW(w,WM_KEYDOWN,vk,0);};
    for(int cycle=0;cycle<12;cycle++){
        keyZoom(VK_F6);if(pin->zoom<=beforeZoom)return 611;
        SendMessageW(w,WM_KEYDOWN,VK_F6,1LL<<30);
        keyZoom(VK_F7);keyZoom(VK_F7);
    }
    GetWindowRect(w,&after);
    if(!EqualRect(&initial,&after)||fabs(pin->zoom-beforeZoom)>.0001)return 612;
    pin->selecting=true;keyZoom(VK_F6);pin->selecting=false;
    if(fabs(pin->zoom-beforeZoom)>.0001)return 613;
    double oldZoom=pin->zoom;
    SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(170,175));
    if(pin->zoom<=oldZoom)return 146;
    SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,-WHEEL_DELTA),MAKELPARAM(170,175));
    if(pin->opacity>=255)return 147;
    double current=pin->zoom;
    SendMessageW(w,WM_KEYDOWN,'R',0);
    if(pin->zoom>=current||!pin->savedZoom)return 153;
    SendMessageW(w,WM_KEYDOWN,'R',0);
    if(pin->zoom!=current)return 154;
    keyZoom('R');
    MONITORINFO work{sizeof work};
    if(!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&work))return 632;
    SetWindowPos(w,nullptr,work.rcWork.left,work.rcWork.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    keyZoom(VK_F8);
    GetWindowRect(w,&after);
    if(after.left<work.rcWork.left||after.top<work.rcWork.top)return 633;
    if(pin->opacity!=255||pin->zoom!=1||pin->savedZoom||pin->image.pixels[k]!=0xff24262a)return 614;
    items[PinZoomIn].value=oldKeys[0];items[PinZoomOut].value=oldKeys[1];items[PinReset].value=oldKeys[2];
    Pins::passthrough(w,true);
    if(!(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT))return 157;
    Pins::recall();
    if(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT)return 158;
    pin->transform(1,false,false);pin->transform(3,false,false);
    pin->transform(0,true,false);pin->transform(0,true,false);
    if(pin->image.pixels[k]!=0xff24262a||pin->image.pixels[0])return 159;
    pin->modeChange(2);pin->resize({0,0},1,true);
    U prior=pin->image.pixels[44*pin->image.w+44];
    if(!pin->beginLine({6,6}))return 168;
    pin->extend({110,110});pin->drawing=false;
    if(pin->image.pixels[44*pin->image.w+44]!=0xff24262a||pin->image.pixels[0])return 169;
    pin->undoLine(false);
    if(pin->image.pixels[44*pin->image.w+44]!=prior)return 170;
    pin->undoLine(true);
    if(pin->image.pixels[44*pin->image.w+44]!=0xff24262a)return 171;
    SendMessageW(w,WM_KEYDOWN,VK_ESCAPE,0);
    if(pin->mode||!IsWindow(w))return 172;
    bool priorText=automaticText;automaticText=true;
    auto result=makeWords();if(!result||!result->items.reserve(0))return 502;
    pin->readId=-72;Pins::readFailed(-71);if(pin->readId!=-72)return 503;
    Pins::readFailed(-72);if(pin->readId)return 504;
    result->id=pin->readId=-73;pin->forget();
    if(Pins::receive(result)||pin->text)return 505;
    result->id=pin->readId=-74;
    if(!Pins::receive(result)||pin->text!=result||pin->readId)return 506;
    SendMessageW(w,WM_KEYDOWN,VK_ESCAPE,0);
    Surface note;Words* originalText=nullptr;
    constexpr WCHAR noteText[]=L"fdSnap 2026  Windows 11\n\n中英文  https://example.com/?a=1\r\n"
        L"Automatic wrapping must preserve the original text,  multiple spaces and punctuation exactly.\r\n";
    int len=lstrlenW(noteText);
    if(!Pins::textSurface(note,noteText,len,144,originalText)||!originalText||!originalText->verbatim||
       originalText->count<4||!dump(note,L"fdSnap-note.png"))return 791;
    WCHAR exactText[512]{};int tail=TextRange::tail(*originalText);
    if(TextRange::extract(originalText,tail,0)!=len||TextRange::extract(originalText,tail,0,exactText)!=len||
       lstrcmpW(exactText,noteText))return 792;
    for(int i=0;i<6;i++){
        auto rc=TextRange::bounds(*originalText,0,i,i);
        if(TextRange::locate(originalText,{(rc.left+rc.right)/2,rc.top+2},false)!=i)return 793;
    }
    if(!Pins::create(note,{96,96},0,false,originalText,false))return 794;
    auto notePin=(Pins::Pin*)GetWindowLongPtrW(Pins::windows[0],GWLP_USERDATA);
    if(!notePin||!notePin->text)return 795;
    RECT beforeDrag{},afterDrag{};
    HWND noteWindow=notePin->window;
    GetWindowRect(noteWindow,&beforeDrag);
    RECT startBox=notePin->text->items[0].r;
    int startY=(startBox.top+startBox.bottom)/2;
    SendMessageW(noteWindow,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(startBox.left-4,startY));
    if(!notePin->selecting||notePin->moving)return 815;
    for(int dx=1;dx<=110;dx+=3)SendMessageW(noteWindow,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(startBox.left+dx,startY));
    SendMessageW(noteWindow,WM_LBUTTONUP,0,MAKELPARAM(startBox.left+110,startY));
    GetWindowRect(noteWindow,&afterDrag);
    if(!EqualRect(&beforeDrag,&afterDrag)||notePin->start!=0||notePin->end<=0)return 816;
    Surface enlarged;
    if(!enlarged.create(notePin->image.w*2,notePin->image.h*2)||
       !Pins::renderNote(enlarged.dc,enlarged.bounds(),notePin->text,2)||
       !dump(enlarged,L"fdSnap-note-2x.png"))return 796;
    enlarged.clear();
    if(!notePin->beginLine({20,20})||notePin->text)return 797;
    DestroyWindow(notePin->window);
    automaticText=priorText;
    Surface sample;
    if(!Pins::swatch(sample,L"#3AF",4))return 178;
    GdiFlush();if((sample.pixels[0]&0xffffff)!=0x33aaff)return 179;
    sample.clear();
    if(Pins::swatch(sample,L"#xeefff",7)||!Pins::swatch(sample,L"#ff3355",7))return 155;
    GdiFlush();if((sample.pixels[0]&0xffffff)!=0xff3355)return 156;
    sample.clear();
    if(Pins::count||Pins::pixels||IsWindow(w))return 148;
    for(int i=0;i<35;i++)if(!Marks::begin())return 149;
    if(Marks::older.n>15)return 150;
    closeCapture();DestroyWindow(screen);screen=nullptr;
    return 0;
}
