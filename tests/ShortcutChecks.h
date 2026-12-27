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
    for(int i=0;i<Keys::Count;i++){
        auto& item=Keys::items[i];
        if(!Keys::valid(i,item.value)||Keys::duplicate(i,item.value)!=Keys::None)return 303;
        if(i>Keys::Pause&&!Keys::gesture(i)&&Keys::match(item.context,item.value)!=i)return 304;
    }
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
        if(!remember())return 322;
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
