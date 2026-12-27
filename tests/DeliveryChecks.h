#pragma once
// This network probe is opt-in. It never stages or starts an installer.
int feedLiveCheck(){
    Online::Job feed;Online::run(feed);
    if(!feed.found)return feed.body.size?761:760;
    Online::Job file;file.request=feed.found;Online::run(file);
    if(file.result!=Online::Ready)return file.result==Online::Invalid?763:762;
    return 0;
}
int deliveryChecks(){
    testing=true;
    constexpr char sample[]=
        "<feed xmlns=\"http://www.w3.org/2005/Atom\">"
        "<entry><link href=\"https://github.com/yitianchisidun/fdSnap/releases/tag/v0.3.18\"/>"
        "<content><link href=\"https://github.com/yitianchisidun/fdSnap/releases/tag/v80.0.0\"/></content></entry>"
        "<entry><link href=\"https://example.org/releases/tag/v42.0.0\"/></entry>"
        "<entry><link href=\"https://github.com/yitianchisidun/fdSnap/releases/tag/v0.3.9\"/></entry>"
        "<entry><link href=\"https://github.com/yitianchisidun/fdSnap/releases/tag/v4.3.1x\"/></entry></feed>";
    auto v=Online::latest(sample,sizeof(sample)-1);
    if(v!=0x0000000300120000ULL||Online::latest(sample,sizeof(sample)-3)||Online::latest(sample,0))return 740;
    const char* bad[]={"3.0.1.2","65536.1.0","3.-1.8","01.2.3","4..1","0.2","3.1.0/"};
    for(auto s:bad)if(Online::parse(s,s+strlen(s)))return 741;
    if(!Online::validCDN(L"release-assets.githubusercontent.com")||
       Online::validCDN(L"objects.githubusercontent.com.example.org"))return 742;
    auto higher=FDSNAP_VERSION_WORD+65536;
    if(!Update::acceptable(higher,higher)||Update::acceptable(higher,higher+65536)||
       Update::acceptable(FDSNAP_VERSION_WORD,0)||Update::acceptable(FDSNAP_VERSION_WORD-65536,0))return 743;
    Online::offered=higher;Online::state=Online::Available;
    Online::skip();
    if(skipped!=higher||Online::offer())return 744;
    auto& job=Online::job;
    job.found=higher;job.result=Online::Available;
    Online::resolve(false);
    if(Online::offer())return 765;
    job.manual=true;Online::resolve(false);
    if(!Online::offer()||Online::buttonId()!=109)return 766;
    job.found=0;job.result=Online::Ready;
    if(!job.body.reserve(512))return 767;
    Online::resolve(true);
    if(Online::state!=Online::Available||job.body.data)return 768;
    job.result=Online::FetchError;Online::resolve(false);
    if(!Online::offer()||Online::buttonId()!=109)return 769;
    job.result=Online::CheckError;Online::resolve(false);
    if(Online::offer()||Online::buttonId()!=103)return 770;
    job.manual=false;job.found=higher+65536;job.result=Online::Available;
    Online::resolve(false);
    if(Online::offered!=higher+65536||!Online::offer())return 771;
    if(!Online::unread()||!Online::shouldNotify())return 861;
    job.manual=true;if(Online::shouldNotify())return 911;
    job.manual=false;
    notifiedUpdate=Online::offered;
    if(Online::shouldNotify()||!Online::unread())return 912;
    notifiedUpdate=0;
    Online::toggle();if(autoUpdates||Online::unread()||Online::shouldNotify())return 745;
    Online::toggle();if(!autoUpdates||!Online::unread())return 746;
    Online::viewed();
    if(Online::unread()||Online::shouldNotify()||!Online::offer()||Online::buttonId()!=109)return 862;
    Online::resolve(false);if(Online::unread())return 863;
    notifiedUpdate=job.found;job.found+=65536;Online::resolve(false);if(!Online::unread()||!Online::shouldNotify())return 864;
    Online::skip();if(Online::unread())return 865;
    job.found=FDSNAP_VERSION_WORD;job.result=Online::Current;Online::resolve(false);
    if(Online::unread()||!wcsstr(Online::automaticStatus(),L"已是最新版本"))return 866;
    job.result=Online::CheckError;job.found=0;Online::resolve(false);
    if(!wcsstr(Online::automaticStatus(),L"连接失败"))return 913;
    job.result=Online::Current;Online::resolve(true);
    job.manual=true;Online::resolve(false);
    if(!wcsstr(Online::automaticStatus(),L"连接失败"))return 914;
    Online::toggle();
    if(!wcsstr(Online::automaticStatus(),L"已关闭"))return 915;
    Online::toggle();job.manual=false;
    if(Pref::brushReading(64,0)!=1||Pref::brushReading(64,1)!=60||Pref::brushReading(64,.5f)!=31)return 747;
    Delay::deadline=3000;
    if(Delay::next(2999)!=Delay::Wait||Delay::next(3000)!=Delay::Take||Delay::next(6000)!=Delay::Stop)return 748;
    Delay::menuOpen=true;if(Delay::next(3000)!=Delay::Stop)return 749;
    Delay::menuOpen=false;recording=true;if(Delay::next(2000)!=Delay::Stop)return 750;
    recording=false;
    Delay::toggle();if(Delay::deadline||Delay::next(3000)!=Delay::Stop)return 751;
    for(int i=0;i<3;i++){
        Delay::deadline=3000;
        if(i==0)hostProc(nullptr,WM_DISPLAYCHANGE,0,0);
        if(i==1)hostProc(nullptr,WM_WTSSESSION_CHANGE,WTS_SESSION_LOCK,0);
        if(i==2)hostProc(nullptr,WM_POWERBROADCAST,PBT_APMSUSPEND,0);
        if(Delay::deadline)return 752;
    }
    // Drive a real Windows deadline on a message-only test window. The test
    // guard suppresses notification area changes and desktop access.
    host=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    if(!host)return 776;
    Delay::deadline=GetTickCount64()+1000;
    const auto due=Delay::deadline;
    Delay::tick();
    bool fired=false;
    while(GetTickCount64()<due+1500){
        MSG msg;
        if(PeekMessageW(&msg,host,WM_TIMER,WM_TIMER,PM_REMOVE)&&msg.wParam==Delay::timer){
            fired=Delay::next(GetTickCount64())==Delay::Take;
            Delay::tick();
            if(!Delay::deadline)break;
        }
        MsgWaitForMultipleObjects(0,nullptr,FALSE,100,QS_TIMER);
    }
    bool idle=!Delay::deadline&&!KillTimer(host,Delay::timer);
    DestroyWindow(host);host=nullptr;
    if(!fired||!idle)return 777;
    WCHAR line[]=L"第 1 行\r\n中文 \t\n\n测试\u2028A\r\nB\n, C-\nD\tE\u2029F";
    int n=TextRange::flatten(line,ARRAYSIZE(line)-1);
    if(lstrcmpW(line,L"第 1 行中文测试A B, C-D\tE F"))return 753;
    for(int i=n;i<ARRAYSIZE(line);i++)if(line[i])return 754;
    Words* txt=makeWords();
    if(!txt||!txt->items.reserve(1))return 755;
    txt->count=2;txt->items[0]={{},1,4,L"Xabc"};txt->items[1]={{},2,4,L"defY"};
    WCHAR out[20]{};
    int size=TextRange::extract(txt,TextRange::stride+2,1,out);
    discardWords(txt);
    if(lstrcmpW(out,L"abc\r\ndef")||TextRange::flatten(out,size)!=7||lstrcmpW(out,L"abc def"))return 756;
    if(Keys::match(Keys::Edit,Keys::chord('C',6))!=Keys::Single||
       Keys::match(Keys::Pinned,Keys::chord('C',6))!=Keys::PinSingle||
       Keys::duplicate(Keys::Start,Keys::chord('D',5))!=Keys::DelayShot)return 757;
    return 0;
}
