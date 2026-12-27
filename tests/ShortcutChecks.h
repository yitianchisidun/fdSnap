#pragma once
// Exercise real settings event routing and local INI round trips. Only test
// hotkeys with three modifiers are registered, using a message-only window.
int shortcutChecks(){
    using namespace Pref;
    testing=simulated=hot=glass=true;dpi=120;page=5;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    resources(true);
    WNDCLASSW spec{};spec.lpfnWndProc=prefProc;spec.lpszClassName=L"fdSnapKeyCheck";spec.hInstance=instance;
    if(!RegisterClassW(&spec))return 301;
    prefs=createPreferences(spec.lpszClassName);
    if(!prefs||!canvas.create(px(W),px(H)))return 302;
    auto paint=[](){partial=false;drawPrefs(canvas.dc);GdiFlush();};
    auto shot=[&](LPCWSTR name){
        paint();SaveTask file{};borrowCrop(file,canvas,canvas.bounds());
        StringCchCopyW(file.path,kMax,name);return writePng(&file);
    };
    auto click=[&](int x,int y){
        paint();LPARAM point=MAKELPARAM(px(x),px(y));
        SendMessageW(prefs,WM_LBUTTONDOWN,0,point);
        SendMessageW(prefs,WM_LBUTTONUP,0,point);
        sampleClock+=345;tick(sampleClock);paint();
    };
    sampleClock=200;
    auto search=[&](LPCWSTR text){
        if(!Find::active)click(67,58);
        if(!Find::active||!Find::edit||!SetWindowTextW(Find::edit,text))return false;
        paint();return !lstrcmpW(text,Find::query);
    };
    auto enter=[&](){
        SendMessageW(Find::edit,WM_KEYDOWN,VK_RETURN,0);
        sampleClock+=345;tick(sampleClock);paint();
    };
    if(!search(L"打码")||Find::total<2||!shot(L"fdSnap-search.png"))return 790;
    SendMessageW(Find::edit,WM_KEYDOWN,VK_DOWN,0);
    if(Find::cursor!=1)return 791;
    sampleClock+=74;
    float halfway=Find::selector.sample(sampleClock);
    if(halfway<=0||halfway>=1)return 808;
    Find::move(-1);
    if(fabsf(Find::selector.sample(sampleClock)-halfway)>.001f)return 809;
    Find::move(1);sampleClock+=365;
    if(Find::moving(sampleClock))return 810;
    enter();
    if(page!=2||Find::active||!keyboard||focus<0||hits[focus].id!=62||diam!=48)return 792;
    if(!search(L"倒计时")||!Find::total)return 793;
    click(163,58);
    if(!Find::active||*Find::query||Find::ids[0]>=Find::base||Find::settings[Find::ids[0]].control!=62)return 794;
    if(!search(L"ＯＣＲ")||Find::total!=1)return 795;
    bool startText=automaticText;
    click(80,129);if(Find::active||page!=1||hits[focus].id!=25||automaticText!=startText)return 796;
    if(!search(L"Ctrl + Shift + C")||Find::total!=2||!shot(L"fdSnap-search-keys.png"))return 797;
    enter();
    if(page!=5||hits[focus].id!=300+Keys::Single||listening)return 798;
    if(!search(L"未匹配的设置项")||Find::total||!shot(L"fdSnap-search-empty.png"))return 799;
    SendMessageW(Find::edit,WM_KEYDOWN,VK_ESCAPE,0);
    if(!Find::active||*Find::query)return 800;
    SendMessageW(Find::edit,WM_KEYDOWN,VK_ESCAPE,0);
    if(Find::active)return 801;
    if(!search(L"更新")||Find::total<3)return 802;
    enter();
    if(page!=6||Online::running()||!autoUpdates)return 803;
    if(!search(L"低内存")||Find::total!=1)return 916;
    enter();
    if(page!=3||hits[focus].id!=27||lowMemoryVideo)return 917;
    click(708,289);
    if(!lowMemoryVideo||!PreferenceIO::snapshot()||!wcsstr(PreferenceIO::buf,L"lowMemoryVideo=1")||
       !shot(L"fdSnap-compact-on.png"))return 918;
    click(708,289);if(lowMemoryVideo)return 919;
    // A hidden keyboard focus must not toggle anything on Return or Space.
    SendMessageW(prefs,WM_KEYDOWN,VK_RETURN,0);
    if(lowMemoryVideo)return 949;
    for(int i=0;i<2;i++){
        click(651,399+68*i);
        if(page!=5||!keyboard||listening||focus<0||hits[focus].id!=300+(i?Keys::Stop:Keys::Pause))return 950;
        if(!i&&!shot(L"fdSnap-pause-key.png"))return 951;
        if(!search(L"低内存"))return 952;
        enter();
    }
    SendMessageW(prefs,WM_KEYDOWN,VK_SPACE,1LL<<30);
    if(lowMemoryVideo)return 953;
    if(!search(L"马赛克 粒度")||!Find::total)return 804;
    enter();
    if(page!=2||hits[focus].id!=63)return 805;
    if(!search(L"延时截屏")||Find::total<1||Find::ids[0]!=0)return 811;
    if(!search(L"截图 延时")||Find::total<2)return 812;
    int matches[Find::capacity],found=Find::total;
    CopyMemory(matches,Find::ids,found*sizeof(int));
    if(!search(L"截屏 延时")||Find::total!=found||memcmp(matches,Find::ids,found*sizeof(int)))return 813;
    if(!search(L"快捷键")||Find::total<Keys::Count)return 806;
    auto wheel=[](HWND to,int delta){SendMessageW(to,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),0);};
    wheel(prefs,-30);wheel(Find::edit,-30);wheel(prefs,-30);
    if(Find::cursor)return 814;
    wheel(Find::edit,-30);if(Find::cursor!=1)return 815;
    wheel(prefs,-360);if(Find::cursor!=4)return 816;
    wheel(Find::edit,240);if(Find::cursor!=2)return 817;
    wheel(Find::edit,-90);
    if(!search(L"截图")||!search(L"快捷键"))return 818;
    wheel(prefs,-30);if(Find::cursor)return 819;
    auto tracked=[](int action,int control){
        Find::used=0;Find::visited(action);
        return Find::used==1&&Find::history[0]<Find::base&&Find::settings[Find::history[0]].control==control;
    };
    for(int i=30;i<40;i++)if(!tracked(i,60+(i-30)/2))return 820;
    for(int i=40;i<=46;i++)if(!tracked(i,i<44?40:44))return 821;
    if(!tracked(swatchLast,54)||!tracked(109,103)||!tracked(205,200))return 822;
    Find::used=0;
    Find::move(Find::total);paint();
    if(Find::first!=Find::total-Find::visible)return 807;
    Find::close();endMotion();keyboard=false;Keys::tab=Keys::offset=0;
    page=1;paint();
    LPARAM a=MAKELPARAM(px(414),px(289)),b=MAKELPARAM(px(558),px(289));
    SendMessageW(prefs,WM_LBUTTONDOWN,0,a);
    SendMessageW(prefs,WM_MOUSEMOVE,MK_LBUTTON,b);
    SendMessageW(prefs,WM_LBUTTONUP,0,b);
    sampleClock+=345;tick(sampleClock);paint();
    if(delaySeconds!=60)return 778;
    click(596,289);if(delaySeconds!=59)return 779;
    click(721,289);if(delaySeconds!=60)return 780;
    click(399,289);if(delaySeconds!=1)return 781;
    delaySeconds=3;page=6;paint();
    click(714,219);if(autoUpdates)return 782;
    click(714,219);if(!autoUpdates)return 783;
    Online::offered=FDSNAP_VERSION_WORD+65536;Online::state=Online::Available;
    click(670,426);
    if(Online::offer()||skipped!=FDSNAP_VERSION_WORD+65536)return 784;
    skipped=0;page=5;paint();
    for(int i=0;i<Keys::Count;i++){
        auto& item=Keys::items[i];
        if(!Keys::valid(i,item.value)||Keys::duplicate(i,item.value)!=Keys::None)return 303;
        if(i>Keys::Pause&&!Keys::gesture(i)&&Keys::match(item.context,item.value)!=i)return 304;
    }
    click(358,93);
    wheel(prefs,-90);if(Keys::offset)return 823;
    wheel(prefs,-30);if(Keys::offset!=1)return 824;
    wheel(prefs,-60);wheel(prefs,120);if(Keys::offset)return 825;
    wheel(prefs,-90);click(448,93);wheel(prefs,-30);
    if(Keys::offset)return 826;
    for(int group=0;group<6;group++){
        click(268+90*group,93);
        if(Keys::tab!=group||Keys::offset)return 305;
        int row=0;
        for(int i=0;i<Keys::Count;i++)if(Keys::items[i].tab==group){
            if(row==keyRows){SendMessageW(prefs,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);paint();row=0;}
            if(hit({px(618),px(144+40*row)})!=300+i)return 306;
            row++;
        }
    }
    click(448,93);click(633,224);
    if(!listening||Keys::target!=Keys::Pen)return 307;
    acceptKey('M',0);
    if(!listening||!Keys::error||Keys::items[Keys::Pen].value!='B'||!wcsstr(Keys::hint,L"遮盖"))return 308;
    if(!shot(L"fdSnap-key-conflict.png"))return 309;
    click(255,428);acceptKey('J',0);
    UINT custom=Keys::chord('J',MOD_CONTROL);
    if(listening||Keys::items[Keys::Pen].value!=custom||Keys::match(Keys::Edit,custom)!=Keys::Pen||
        Keys::match(Keys::Pinned,'B')!=Keys::PinPen||Keys::match(Keys::Edit,'B')!=Keys::None)return 310;
    if(!shot(L"fdSnap-keys.png"))return 311;
    click(516,224);if(Keys::items[Keys::Pen].value!='B')return 312;
    click(634,224);acceptKey(VK_DELETE,0);if(Keys::items[Keys::Pen].value)return 313;
    click(516,224);if(Keys::items[Keys::Pen].value!='B')return 314;
    if(Keys::assign(Keys::PinCopy,Keys::items[Keys::Start].value)||Keys::assign(Keys::Stop,Keys::items[Keys::Pause].value))return 315;
    if(Keys::assign(Keys::Start,'A')||Keys::assign(Keys::Finish,'H'))return 316;
    if(Keys::match(Keys::Video,VK_RETURN)!=Keys::Begin||Keys::match(Keys::Edit,VK_RETURN)!=Keys::Confirm)return 317;
    if(!Keys::assign(Keys::Shapes,'J')||!Keys::assign(Keys::PinPen,'J'))return 318;
    if(Keys::match(Keys::Edit,'J')!=Keys::Shapes||Keys::match(Keys::Pinned,'J')!=Keys::PinPen)return 319;
    if(Keys::match(Keys::Pinned,Keys::chord(VK_OEM_PLUS,MOD_CONTROL))!=Keys::PinZoomIn||
       Keys::match(Keys::Pinned,Keys::chord(VK_OEM_MINUS,MOD_CONTROL))!=Keys::PinZoomOut||
       Keys::match(Keys::Pinned,Keys::chord('0',MOD_CONTROL))!=Keys::PinReset||
       Keys::assign(Keys::PinReset,Keys::items[Keys::PinZoomIn].value))return 615;
    const UINT reservedPaste[]={Keys::chord('V',MOD_CONTROL),Keys::chord('V',MOD_CONTROL|MOD_SHIFT),Keys::chord(VK_INSERT,MOD_SHIFT)};
    for(UINT key:reservedPaste){
        if(Keys::valid(Keys::Paste,key)||Keys::valid(Keys::Start,key)||Keys::assign(Keys::Paste,key))return 781;
    }
    int fineRow=0;
    for(int i=0;i<Keys::FineZoom;i++)if(Keys::items[i].tab==3)fineRow++;
    click(538,93);scrollKeys(fineRow/keyRows);click(633,144+40*(fineRow%keyRows));
    if(!listening||Keys::target!=Keys::FineZoom)return 331;
    click(255,428);
    if(!Keys::error||!listening||Keys::items[Keys::FineZoom].value!=VK_MENU)return 332;
    if(!shot(L"fdSnap-mouse-keys.png"))return 333;
    acceptKey(VK_SHIFT,MOD_SHIFT);
    if(listening||!Keys::down(Keys::FineZoom,MK_SHIFT)||Keys::items[Keys::FineZoom].value!=VK_SHIFT)return 334;
    if(Keys::assign(Keys::PinCarry,VK_SHIFT)||Keys::assign(Keys::Move,VK_SPACE)||
       Keys::assign(Keys::Bypass,'B')||!Keys::assign(Keys::Bypass,VK_CONTROL))return 335;
    resources(false);DestroyWindow(prefs);prefs=nullptr;UnregisterClassW(spec.lpszClassName,instance);
    WCHAR directory[MAX_PATH]{};
    if(!GetTempPathW(MAX_PATH,directory)||!GetTempFileNameW(directory,L"fds",0,cfg))return 320;
    host=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    if(!host){DeleteFileW(cfg);return 321;}
    testing=false;
    int result=[](){
        Ink::wells[3]=0x4683be;Ink::covers[1]=0x6a219f;Ink::maskIndex=1;
        skipped=FDSNAP_VERSION_WORD+65536;autoUpdates=false;delaySeconds=57;
        if(!remember())return 322;
        if(!WritePrivateProfileStringW(L"shortcuts",L"Paste",L"598",cfg))return 782;
        Keys::read(cfg);if(Keys::items[Keys::Paste].value)return 783;
        WritePrivateProfileStringW(L"shortcuts",L"Paste",nullptr,cfg);
        WritePrivateProfileStringW(L"ui",L"pasteKey",L"86",cfg);
        WritePrivateProfileStringW(L"ui",L"pasteMods",L"2",cfg);
        Keys::read(cfg);if(Keys::items[Keys::Paste].value)return 784;
        WCHAR recorded[32]{};
        GetPrivateProfileStringW(L"ui",L"skipped",L"",recorded,32,cfg);
        if(_wcstoui64(recorded,nullptr,10)!=skipped||GetPrivateProfileIntW(L"ui",L"autoUpdates",1,cfg)||
           GetPrivateProfileIntW(L"ui",L"delaySeconds",0,cfg)!=57)return 772;
        Ink::wells[3]=Ink::covers[1]=0;Ink::maskIndex=0;Ink::read(cfg);
        if(Ink::wells[3]!=0x4683be||Ink::covers[1]!=0x6a219f||Ink::maskIndex!=1)return 340;
        Keys::items[Keys::Shapes].value='G';Keys::read(cfg);
        if(Keys::items[Keys::Shapes].value!='J'||Keys::items[Keys::PinPen].value!='J')return 323;
        if(Keys::items[Keys::FineZoom].value!=VK_SHIFT||Keys::items[Keys::Bypass].value!=VK_CONTROL)return 336;
        if(!WritePrivateProfileStringW(L"shortcuts",nullptr,nullptr,cfg)||
           !WritePrivateProfileStringW(L"ui",L"key",L"74",cfg)||
           !WritePrivateProfileStringW(L"ui",L"mods",L"6",cfg))return 337;
        Keys::read(cfg);
        if(Keys::items[Keys::Start].value!=Keys::chord('J',6)||Keys::items[Keys::Bypass].value!=VK_MENU)return 338;
        if(!WritePrivateProfileStringW(L"shortcuts",L"PinCopy",L"560",cfg))return 616;
        Keys::read(cfg);
        if(Keys::items[Keys::PinReset].value||Keys::match(Keys::Pinned,Keys::chord('0',MOD_CONTROL))!=Keys::PinCopy)return 617;
        if(!WritePrivateProfileStringW(L"shortcuts",L"PinCopy",nullptr,cfg))return 618;
        Keys::read(cfg);
        if(!WritePrivateProfileStringW(L"shortcuts",L"Snap",L"594",cfg))return 715;
        Keys::read(cfg);
        if(Keys::items[Keys::Recall].value||Keys::match(Keys::Before,Keys::chord('R',MOD_CONTROL))!=Keys::Snap)return 716;
        if(!WritePrivateProfileStringW(L"shortcuts",L"Snap",nullptr,cfg))return 717;
        Keys::read(cfg);
        if(Keys::match(Keys::Before,Keys::chord('R',MOD_CONTROL))!=Keys::Recall)return 718;
        if(!WritePrivateProfileStringW(L"shortcuts",L"Start",L"1348",cfg))return 773;
        Keys::read(cfg);
        if(Keys::items[Keys::DelayShot].value||Keys::items[Keys::Start].value!=Keys::chord('D',5))return 774;
        if(!WritePrivateProfileStringW(L"shortcuts",L"Start",nullptr,cfg))return 775;
        Keys::read(cfg);
        UINT busy=Keys::chord(VK_F23,7),first=Keys::chord(VK_F22,7),second=Keys::chord(VK_F21,7);
        if(!Keys::bind(1041,busy))return 324;
        if(Keys::assign(Keys::Start,busy)||!Keys::error)return 325;
        if(!Keys::assign(Keys::Start,first))return 326;
        int previous=Keys::globals[0].id;
        HANDLE lock=CreateFileW(cfg,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(lock==INVALID_HANDLE_VALUE)return 327;
        bool accepted=Keys::assign(Keys::Start,second);CloseHandle(lock);
        if(accepted||!Keys::error||Keys::globals[0].id!=previous||Keys::items[Keys::Start].value!=first)return 328;
        if(!Keys::bind(1042,second))return 329;
        UnregisterHotKey(host,1042);
        if(!Keys::assign(Keys::Start,second)||!Keys::bind(1043,first))return 330;
        UnregisterHotKey(host,1043);
        return 0;
    }();
    UnregisterHotKey(host,1041);Keys::stop();DestroyWindow(host);host=nullptr;
    DeleteFileW(cfg);testing=true;return result;
}
