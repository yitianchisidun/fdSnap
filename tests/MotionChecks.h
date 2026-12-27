#pragma once
// Exercise native input handling with a deterministic clock. This path never
// registers hotkeys, writes preferences, reads a user's picture or touches login.
int arrivalChecks(bool movie){
    using namespace Pref;
    Surface settled;
    if(!settled.create(canvas.w,canvas.h))return 720;
    HANDLE stream=INVALID_HANDLE_VALUE;
    if(movie)stream=CreateFileW(L"arrival.bgra",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(movie&&stream==INVALID_HANDLE_VALUE)return 721;
    DWORD bytes=canvas.w*canvas.h*4;
    for(int mode=0;mode<=1;mode++){
        glass=mode!=0;endMotion();page=0;sampleClock=1000;
        drawPrefs(canvas.dc);partial=true;GdiFlush();
        CopyMemory(settled.pixels,canvas.pixels,bytes);
        beginArrival();
        if(!arrival.active||!arriving.dc||paintedShift!=px(12))return 722;
        int last=paintedShift,frames=0;
        for(int i=0;i<30;i++){
            sampleClock=1000+i*1000/60;stepArrival(sampleClock);GdiFlush();
            if(paintedShift>last||paintedShift<0)return 723;
            if(last!=paintedShift)frames++;
            if(hit({px(710),px(221)+paintedShift})!=21)return 724;
            last=paintedShift;
            if(movie){
                DWORD n=0;
                if(!WriteFile(stream,canvas.pixels,bytes,&n,nullptr)||bytes!=n)return 725;
            }
        }
        if(frames<5||arrival.active||arriving.dc||paintedShift||ticking)return 726;
        for(int i=0;i<canvas.w*canvas.h;i++)
            if((settled.pixels[i]^canvas.pixels[i])&0xffffff)return 727;
        beginArrival();
        LPARAM nearBottom=MAKELPARAM(px(710),px(250)+paintedShift);
        SendMessageW(prefs,WM_LBUTTONDOWN,0,nearBottom);
        if(arrival.active||arriving.dc||pressed!=21)return 728;
        SendMessageW(prefs,WM_LBUTTONUP,0,nearBottom);
        if(glass==bool(mode))return 729;
        endMotion();
    }
    glass=true;
    if(movie)CloseHandle(stream);
    endMotion();page=0;over=-1;keyboard=false;sampleClock=0;
    settled.clear();return 0;
}
int motionChecks(bool movie,bool sliders=false,bool launchDemo=false){
    using namespace Pref;
    testing=simulated=hot=glass=true;dpi=120;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    StringCchCopyW(folder,kMax,L"图片\\fdSnap");resources(true);
    WNDCLASSW spec{};spec.lpfnWndProc=prefProc;spec.lpszClassName=L"fdSnapMotionTest";spec.hInstance=instance;
    if(!RegisterClassW(&spec))return 90;
    prefs=createPreferences(spec.lpszClassName);
    if(!prefs||!canvas.create(px(W),px(H)))return 91;
    // A new surface must repaint the complete page, even when the previous
    // exposure was a partial update or a client appeared during a transition.
    if(!SetWindowPos(prefs,nullptr,0,0,px(W),px(H),SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOZORDER))return 742;
    for(int mode=0;mode<2;mode++){
        glass=mode!=0;page=3;
        for(int i=0;i<6;i++){
            if(i%3==0){
                SendMessageW(prefs,WM_SIZE,SIZE_MINIMIZED,0);
                if(canvas.dc||typeLayer.target||ticking)return 743;
                SendMessageW(prefs,WM_SIZE,SIZE_RESTORED,MAKELPARAM(px(W),px(H)));
            }else if(i%3==1){
                SendMessageW(prefs,WM_SHOWWINDOW,FALSE,0);
                if(canvas.dc||glyph[0])return 744;
                SendMessageW(prefs,WM_SHOWWINDOW,TRUE,0);
            }else{
                canvas.clear();partial=true;
                SendMessageW(prefs,WM_ACTIVATE,WA_ACTIVE,0);
            }
            SendMessageW(prefs,WM_PAINT,0,0);GdiFlush();
            if(!canvas.pixels||canvas.w!=px(W)||canvas.h!=px(H)||!glyph[0]||
               hit({px(708),px(153)})!=43||luminance(canvas.pixels[px(48)*canvas.w+px(430)])<215)return 745;
        }
    }
    endMotion();page=0;glass=true;sampleClock=0;
    int arrivalResult=arrivalChecks(launchDemo);
    if(arrivalResult)return arrivalResult;
    if(launchDemo){
        resources(false);DestroyWindow(prefs);UnregisterClassW(spec.lpszClassName,instance);return 0;
    }
    auto mouse=[](UINT message,int x,int y){
        SendMessageW(prefs,message,0,MAKELPARAM(px(x),px(y)));
    };
    auto down=[&](int x,int y){mouse(WM_LBUTTONDOWN,x,y);};
    auto move=[&](int x,int y){mouse(WM_MOUSEMOVE,x,y);};
    auto up=[&](int x,int y){mouse(WM_LBUTTONUP,x,y);};
    auto snapshot=[&](RECT area,LPCWSTR name){
        SaveTask result{};borrowCrop(result,canvas,area);
        StringCchCopyW(result.path,kMax,name);return writePng(&result);
    };
    auto light=[&](int x,int y){return luminance(canvas.pixels[px(y)*canvas.w+px(x)]);};
    if(sliders){
        page=2;drawPrefs(canvas.dc);
        auto matches=[&](int x,U color){
            partial=true;drawPrefs(canvas.dc);GdiFlush();
            return (canvas.pixels[px(425)*canvas.w+px(x)]&0xffffff)==color;
        };
        if(hit({px(403),px(425)})!=52||hit({px(690),px(425)})!=53)return 414;
        for(int i=0;i<2;i++){
            useSetting(52+i);
            if(!Ink::dialog||Ink::covering!=bool(i)||Ink::dim)return 415;
            if(Ink::at({Ink::px(68),Ink::px(370)})>=0)return 954;
            Ink::focusId=5;Ink::tabFocus(false);if(Ink::focusId!=7)return 955;
            Ink::keyDown('3');Ink::keyDown('B');Ink::keyDown('7');
            if(!matches(i?584:403,0x33bb77))return 416;
            Ink::dismiss(false);
            if(!matches(i?584:403,Ink::current(i!=0)))return 417;
        }
        partial=false;
        for(int i=0;i<4;i++){
            int y=153+i*68,id=60+i;
            int initial=brushValue(id);
            if(hit({px(480),px(y)})!=id)return 115;
            down(409,y);move(545,y);sampleClock+=100;
            drawPrefs(canvas.dc);GdiFlush();
            if(brushValue(id)!=initial||gesture.id!=id||gesture.force(sampleClock)<.8f)return 116;
            SendMessageW(prefs,WM_KEYDOWN,VK_ESCAPE,0);up(545,y);
            if(brushValue(id)!=initial)return 117;
            down(420,y);move(560,y);up(560,y);
            if(brushValue(id)!=brushLimit(id,true))return 118;
            down(527,y);move(400,y);up(400,y);
            if(brushValue(id)!=brushLimit(id,false))return 119;
            brushValue(id)=initial;endMotion();
        }
        page=0;partial=false;drawPrefs(canvas.dc);
        auto choose=[&](int i){
            int x=swatchX+swatchStep*(i+1);
            down(x,swatchY);up(x,swatchY);endMotion();over=-1;
        };
        if(Theme::tone.enabled||Theme::slot!=-1)return 460;
        U beforeWells[6],beforeMasks[6];
        CopyMemory(beforeWells,Ink::wells,sizeof beforeWells);
        CopyMemory(beforeMasks,Ink::covers,sizeof beforeMasks);
        for(int i=0;i<Theme::count;i++){
            choose(i);
            if(Theme::slot!=i||!Theme::tone.enabled||Theme::tone.source!=Theme::defaults[i])return 461;
            drawPrefs(canvas.dc);GdiFlush();
        }
        choose(-1);
        down(405,289);move(479,289);sampleClock+=100;
        drawPrefs(canvas.dc);GdiFlush();
        if(Theme::tone.enabled||Theme::slot!=-1)return 462;
        SendMessageW(prefs,WM_KEYDOWN,VK_ESCAPE,0);up(479,289);endMotion();
        if(Theme::slot!=-1)return 463;
        down(405,289);move(479,289);up(479,289);endMotion();
        if(Theme::slot!=1)return 464;
        for(int i=0;i<count;i++)if(hits[i].id==swatchFirst+2)focus=i;
        keyboard=true;SendMessageW(prefs,WM_KEYDOWN,VK_LEFT,0);keyboard=false;over=-1;
        if(Theme::slot!=0)return 465;
        drawPrefs(canvas.dc);GdiFlush();
        auto buttonPixel=[](){return canvas.pixels[px(422)*canvas.w+px(45)]&0xffffff;};
        U blue=buttonPixel();
        if((blue&255)<(blue>>16)+80)return 484;
        if(!snapshot(canvas.bounds(),L"fdSnap-theme-blue.png"))return 466;
        auto edit=[](){
            useSetting(54);
            if(!Ink::dialog||!Ink::appearance)return false;
            Ink::keyDown('F');Ink::keyDown('E');Ink::keyDown('D');
            return !Ink::invalid&&Ink::draft[Ink::index]==0xffeedd;
        };
        if(!edit())return 467;
        drawPrefs(canvas.dc);GdiFlush();
        if(buttonPixel()==blue)return 485;
        Ink::keyDown(VK_ESCAPE);
        drawPrefs(canvas.dc);GdiFlush();
        if(buttonPixel()!=blue)return 486;
        if(Ink::appearance||Theme::colors[0]!=Theme::defaults[0]||Theme::tone.source!=Theme::defaults[0])return 468;
        if(!edit())return 469;
        Ink::keyDown(VK_RETURN);
        if(Ink::appearance||Theme::colors[0]!=0xffeedd||Theme::tone.source!=0xffeedd)return 470;
        if(memcmp(beforeWells,Ink::wells,sizeof beforeWells)||memcmp(beforeMasks,Ink::covers,sizeof beforeMasks))return 471;
        for(int i=0;i<=4095;i++){
            auto a=Theme::make((i%16+((i>>4)%16)*256+(i>>8)*65536)*17u);
            if(Theme::light(a.primary)>.13f||Theme::light(a.ink)>.08f||Theme::light(a.pale)<.68f)return 472;
        }
        WCHAR temp[MAX_PATH],file[MAX_PATH],buf[256]=L"\xfeff";
        if(!GetTempPathW(MAX_PATH,temp)||!GetTempFileNameW(temp,L"fds",0,file))return 473;
        HANDLE h=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);
        DWORD n=0;
        bool saved=h!=INVALID_HANDLE_VALUE&&Theme::write(buf,ARRAYSIZE(buf))&&
            WriteFile(h,buf,lstrlenW(buf)*2,&n,nullptr)&&n==lstrlenW(buf)*2;
        if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);
        Theme::select(-1);Theme::colors[0]=0;Theme::read(file);DeleteFileW(file);
        if(!saved||Theme::slot!=0||Theme::tone.source!=0xffeedd)return 474;
        useSetting(54);
        if(!Ink::dialog)return 475;
        Ink::activate(9);Ink::keyDown(VK_RETURN);
        if(Theme::colors[0]!=Theme::defaults[0])return 476;
        glass=false;choose(2);drawPrefs(canvas.dc);GdiFlush();
        if(!snapshot(canvas.bounds(),L"fdSnap-theme-violet.png"))return 477;
        choose(-1);if(Theme::tone.enabled)return 478;
        resources(false);DestroyWindow(prefs);prefs=nullptr;
        UnregisterClassW(spec.lpszClassName,instance);return 0;
    }
    HANDLE stream=INVALID_HANDLE_VALUE;
    if(movie){
        stream=CreateFileW(L"motion.bgra",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(stream==INVALID_HANDLE_VALUE)return 92;
    }
    Surface slideReference;
    ULONGLONG slideStart=0;
    int64_t times[315]{};
    LARGE_INTEGER hz,begin,end;QueryPerformanceFrequency(&hz);
    for(int f=0;f<315;f++){
        sampleClock=1000+f*1000/60;
        tick(sampleClock);
        if(f==12)down(728,221);
        if(f>=20&&f<=43)move(728-int(17*Liquid::smooth((f-20)/23.f)),221);
        if(f>=44&&f<64)move(711+int(19*Liquid::smooth((f-44)/18.f)),221);
        if(f==64)up(730,221);
        if(f==80)down(84,143);
        if(f==85)up(84,143);
        if(f==107)down(728,153);
        if(f>107&&f<=129)move(728-int(20*Liquid::smooth((f-107)/21.f)),153);
        if(f==130)up(708,153);
        if(f==150)down(83,142);
        if(f>150&&f<=181)move(83,142+int(88*Liquid::smooth((f-150)/31.f)));
        if(f==182)up(83,230);
        if(f==207)down(648,153);
        if(f>207&&f<=242)move(648+int(62*Liquid::smooth((f-207)/35.f)),153);
        if(f==243)up(710,153);
        if(f==263)down(90,99);
        if(f==267)up(90,99);
        QueryPerformanceCounter(&begin);
        drawPrefs(canvas.dc);partial=true;GdiFlush();
        QueryPerformanceCounter(&end);times[f]=(end.QuadPart-begin.QuadPart)*1000000/hz.QuadPart;
        if(!f&&(light(728,221)<242||light(700,221)>95||light(43,420)>95))return 93;

        if(slide.active&&page!=slide.previous){
            if(!arriving.dc)return 570;
            RECT area=pageBody();
            int dy=bodyShift(sampleClock);
            if(paintedShift!=dy)return 573;
            if(dy&&page==1)for(int i=0;i<count;i++)if(hits[i].id==24){
                RECT r=hits[i].box;
                POINT edge{(r.left+r.right)/2,(dy>0?r.bottom-1:r.top)+dy};
                if(hit(edge)!=24)return 574;
            }
            if(arriving.h!=px(8)||arriving.w!=wid(area))return 570;
            // Reconstruct the complete unshifted page once, including the
            // clipped edge. Compare every visible row in all successive frames.
            if(slideStart!=slide.start){
                slideStart=slide.start;
                if(!slideReference.create(wid(area),hgt(area)))return 570;
                for(int j=0;j<hgt(area);j++){
                    int y=j+dy;
                    auto src=y<0?arriving.pixels+j*arriving.w:
                        y>=hgt(area)?arriving.pixels+(j-hgt(area)+arriving.h)*arriving.w:
                        canvas.pixels+(area.top+y)*canvas.w+area.left;
                    CopyMemory(slideReference.pixels+j*arriving.w,src,arriving.w*sizeof(U));
                }
            }
            for(int j=hi(0,-dy);j<hgt(area)-hi(0,dy);j++)
                if(memcmp(slideReference.pixels+j*arriving.w,canvas.pixels+(area.top+j+dy)*canvas.w+area.left,
                          arriving.w*sizeof(U)))return 571;
        }else if(!slide.active&&arriving.dc)return 572;
        if(f==27){
            // The lifted thumb has a bright shoulder above the refracted rail.
            int shoulder=light(722,212),middle=light(722,221);
            if(shoulder-middle<60||shoulder<208)return 111;
        }
        if(f==89&&(!slide.active||navPosition(sampleClock)<=0||navPosition(sampleClock)>=1))return 95;
        if(f==105&&(page!=1||slide.active||!glass))return 96;
        if(f==149&&(softDim||!snap))return 97;
        if(f==202&&page!=3)return 98;
        if(f==261&&rate!=3)return 99;
        if(f==314)slideReference.clear();
        if(f==314&&(page!=0||slide.active||gesture.id!=-1||ticking))return 100;
        if(f==32&&!snapshot(canvas.bounds(),L"fdSnap-drag.png"))return 101;
        if(f==32&&(!gesture.down||abs(light(710,221)-light(727,221))>38))return 94;
        if(f==129&&(light(708,153)<175||light(708,153)+30<light(735,153)))return 113;
        if(f==169&&!snapshot(canvas.bounds(),L"fdSnap-nav.png"))return 102;
        if(f==226&&!snapshot(canvas.bounds(),L"fdSnap-segment.png"))return 103;
        if(movie){
            DWORD n=0,bytes=canvas.w*canvas.h*4;
            if(!WriteFile(stream,canvas.pixels,bytes,&n,nullptr)||bytes!=n)return 104;
        }
    }
    if(movie)CloseHandle(stream);
    HANDLE trace=CreateFileW(L"motion-costs.bin",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(trace!=INVALID_HANDLE_VALUE){DWORD n;WriteFile(trace,times,sizeof(times),&n,nullptr);CloseHandle(trace);}
    for(int i=1;i<315;i++)for(int j=i;j&&times[j-1]>times[j];j--){
        auto v=times[j];times[j]=times[j-1];times[j-1]=v;
    }
    auto perf=CreateFileW(L"motion-times.txt",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(perf!=INVALID_HANDLE_VALUE){
        char msg[160];DWORD n=0;StringCchPrintfA(msg,160,"995x638 315 frames median %lld us P95 %lld us",times[157],times[299]);
        WriteFile(perf,msg,lstrlenA(msg),&n,nullptr);CloseHandle(perf);
    }
    // Interrupted switching, lost capture and cancellation cannot commit a setting.
    down(728,221);move(705,221);SendMessageW(prefs,WM_KEYDOWN,VK_ESCAPE,0);up(705,221);
    if(!glass)return 105;
    useSetting(11);sampleClock+=65;float interrupted=navPosition(sampleClock);
    useSetting(14);if(fabsf(navPosition(sampleClock)-interrupted)>.01f)return 106;
    endMotion();page=0;drawPrefs(canvas.dc);
    down(728,221);move(715,221);up(715,221);sampleClock+=26;
    float residual=gesture.force(sampleClock);
    down(710,221);
    if(fabsf(gesture.force(sampleClock)-residual)>.03f)return 112;
    SendMessageW(prefs,WM_CAPTURECHANGED,0,0);
    glass=true;endMotion();page=3;rate=0;drawPrefs(canvas.dc);
    down(707,153);sampleClock+=48;
    float between=gesture.value(sampleClock);
    if(between<.28f||between>1.18f)return 107;
    float velocity=gesture.travel.sample(sampleClock,true);
    up(707,153);
    if(rate!=3||fabsf(gesture.value(sampleClock)-between)>.01f)return 108;
    down(520,153);
    if(fabsf(gesture.value(sampleClock)-between)>.01f||
       fabsf(gesture.travel.sample(sampleClock,true)-velocity)>.00001f)return 109;
    move(580,153);SendMessageW(prefs,WM_CAPTURECHANGED,0,0);
    if(pressed!=-1||rate!=3)return 110;
    endMotion();page=3;rate=0;quality=0;partial=false;drawPrefs(canvas.dc);
    // Exercise the same timebase for clicks, a reversal, and both keyboard stops.
    HANDLE strip=movie?CreateFileW(L"segments.bgra",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL,nullptr):INVALID_HANDLE_VALUE;
    if(movie&&strip==INVALID_HANDLE_VALUE)return 623;
    auto origin=sampleClock+100;
    for(int f=0;f<144;f++){
        sampleClock=origin+f*1000/60;tick(sampleClock);
        if(f==3)down(709,153);
        if(f==7)up(709,153);
        if(f==34)down(520,153);
        if(f==37)up(520,153);
        if(f==42)down(648,153);
        if(f==45)up(648,153);
        if(f==76)down(697,221);
        if(f==80)up(697,221);
        if(f==111)down(533,221);
        if(f==115)up(533,221);
        drawPrefs(canvas.dc);partial=true;GdiFlush();
        if(f==12&&(gesture.value(sampleClock)<1.4f||gesture.value(sampleClock)>2.86f))return 624;
        if(f==32&&(gesture.id!=-1||rate!=3))return 625;
        if(f==73&&(gesture.id!=-1||rate!=2))return 626;
        if(f==108&&(gesture.id!=-1||quality!=2))return 627;
        if(movie){
            DWORD n=0,bytes=canvas.w*canvas.h*4;
            if(!WriteFile(strip,canvas.pixels,bytes,&n,nullptr)||n!=bytes)return 628;
        }
    }
    if(movie)CloseHandle(strip);
    if(quality!=0||gesture.id!=-1)return 629;
    for(int i=0;i<count;i++)if(hits[i].id==42)focus=i;
    keyboard=true;
    SendMessageW(prefs,WM_KEYDOWN,VK_HOME,0);
    SendMessageW(prefs,WM_KEYDOWN,VK_RIGHT,0);
    if(rate!=1||hits[focus].id!=41)return 630;
    SendMessageW(prefs,WM_KEYDOWN,VK_END,0);
    if(rate!=3||hits[focus].id!=43)return 631;
    keyboard=false;
    // The top of the shortcut strip starts at 75 DIP. A reverse switch
    // must preserve the arc and its hit area even at the largest offset.
    endMotion();page=6;partial=false;drawPrefs(canvas.dc);
    useSetting(15);drawPrefs(canvas.dc);GdiFlush();
    if(!arriving.dc||paintedShift!=-px(8)||pageBody().top>px(74)+paintedShift||
       hit({px(260),px(76)+paintedShift})!=200)return 575;
    endMotion();simulated=false;useSetting(11);
    if(page!=1||slide.active||ticking)return 114;
    endMotion();resources(false);DestroyWindow(prefs);prefs=nullptr;
    UnregisterClassW(spec.lpszClassName,instance);return 0;
}
