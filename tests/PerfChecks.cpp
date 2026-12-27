// Native Release microbenchmarks. No desktop capture, clipboard or user settings.
#include "../native/fdSnap.cpp"
#include <psapi.h>

namespace Perf {
LARGE_INTEGER freq;
long long now(){
    LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;
}
int micros(long long begin){return int((now()-begin)*1000000/freq.QuadPart);}
void sample(const char* name,int* values,int n){
    for(int i=1;i<n;i++){
        int j=i,value=values[i];
        while(j&&values[j-1]>value){values[j]=values[j-1];j--;}
        values[j]=value;
    }
    printf("%s n=%d median_us=%d p95_us=%d max_us=%d\n",name,n,values[n/2],values[(95*n+99)/100-1],values[n-1]);
}
void usage(const char* name){
    PROCESS_MEMORY_COUNTERS_EX p{};DWORD handles=0;
    HANDLE process=GetCurrentProcess();
    GetProcessMemoryInfo(process,(PROCESS_MEMORY_COUNTERS*)&p,sizeof p);
    GetProcessHandleCount(process,&handles);
    printf("%s work_KiB=%llu peak_work_KiB=%llu private_KiB=%llu peak_commit_KiB=%llu handles=%lu GDI=%lu USER=%lu\n",
        name,p.WorkingSetSize/1024,p.PeakWorkingSetSize/1024,p.PrivateUsage/1024,p.PeakPagefileUsage/1024,
        handles,GetGuiResources(process,0),GetGuiResources(process,1));
}
void pattern(Surface& s){
    U value=711;
    for(int i=0;i<s.w*s.h;i++){
        value=value*1664525u+1013904223u;s.pixels[i]=(value>>8)&0xffffff;
    }
}
U checksum(const Surface& s){
    GdiFlush();U hash=0;
    for(int i=0;i<s.w*s.h;i++)hash=hash*31+s.pixels[i];
    return hash;
}
int masks(int w,int h,int mode){
    if(!frame.create(w,h)||!history.create(w,h))return 1;
    region=frame.bounds();tool=Mask;style=mode;grain=16;diam=48;
    pattern(history);CopyMemory(frame.pixels,history.pixels,size_t(w)*h*4);
    int times[21]{},motionTimes[21]{},totals[21]{};
    for(int i=0;i<21;i++){
        previous={w/3+i*17,h/3+i*7};
        auto before=now(),begin=before;prepareMask();brush(previous);GdiFlush();times[i]=micros(begin);
        begin=now();
        for(int step=0;step<40;step++)brush({previous.x+6,previous.y+(step%3)-1});
        GdiFlush();motionTimes[i]=micros(begin);
        edit.clear();totals[i]=micros(before);
    }
    sample("first-contact",times,21);sample("40-moves",motionTimes,21);sample("stroke",totals,21);
    printf("mask%d-%d checksum=%08x\n",mode,w,checksum(frame));return 0;
}
int masksGolden(){
    if(!frame.create(535,363))return 2;
    region={7,11,526,358};tool=Mask;
    // Baseline output for all five styles. Includes seam crossings, reverse
    // strokes, non-divisor grain sizes and clipping at the selection edges.
    constexpr U expected[]={
        0x2c2f3abb,0x2c2f3abb,0x2c2f3abb,0x2c2f3abb,0xf89a8b7f,
        0xae44c230,0xcce95abf,0xcf0e3642,0xb702cd8e,0x97e506a1,
        0xbae8de74,0xcd50fccd,0xeba101b1,0xb3ab0d0e,0x4ab9e97b,
        0xe153cf39,0xe153cf39,0xe153cf39,0xe153cf39,0x7becfec1,
        0x2c2f3abb,0x2c2f3abb,0x2c2f3abb,0x2c2f3abb,0xf89a8b7f
    };
    int check=0;
    int grains[]={4,11,16,35,48};
    POINT path[]={{7,11},{525,357},{368,171},{210,254},{526,10},{0,371},{2,14}};
    for(style=0;style<=4;style++)for(int size:grains){
        pattern(frame);grain=size;diam=size==48?160:47;
        if(!history.take(frame,region))return 3;
        GdiFlush();previous=path[0];prepareMask();
        for(POINT p:path)brush(p);
        U value=checksum(frame);edit.clear();
        printf("mask %d %d %08x\n",style,size,value);
        if(value!=expected[check++])return 13;
    }
    return 0;
}
int menu(int dpi,bool clear){
    Popup::Sheet sheet;
    Pins::Pin pin{};pin.mode=1;
    HMENU m=Pins::contextMenu(&pin);
    bool ok=sheet.layout(m,dpi);DestroyMenu(m);
    if(!ok)return 4;
    sheet.glassy=clear;
    if(!sheet.prepare(nullptr,{}))return 5;
    int times[240]{};U hash=0;
    for(int i=-12;i<240;i++){
        sheet.hot=(i+12)%sheet.count;
        if(!sheet.rows[sheet.hot].id)sheet.step(1);
        sheet.pressed=(i%5==0)?sheet.hot:-1;
        auto start=now();sheet.draw();GdiFlush();
        if(i>=0)times[i]=micros(start);
        if(i>=0&&i<32)hash=hash*31+checksum(sheet.face);
    }
    printf("menu %d %d checksum=%08x\n",dpi,clear,hash);
    sample("draw",times,240);return 0;
}
int loop(){
    int times[500]{},drags[500]{};
    for(int i=-2;i<500;i++){
        auto start=now();
        if(!frame.create(1920,1080)||!base.create(1920,1080)||!loadIcons(true))return 6;
        PatBlt(frame.dc,0,0,1920,1080,WHITENESS);
        beginSelection({540,310});region={120,100,1720,910};selected=true;
        lens();GdiFlush();
        auto drag=now();
        for(int j=0;j<10;j++){bar.left++;bar.right++;material(strip,bar,night,false);}
        if(i>=0)drags[i]=micros(drag);
        closeCapture();
        if(i>=0)times[i]=micros(start);
        if(i==-1)usage("warm");
    }
    sample("synthetic-lifetime",times,500);sample("10-solid-moves",drags,500);return 0;
}
int pinBatch(int n){
    for(int i=0;i<n;i++){
        Surface image;
        if(!image.create(256,128))return 14;
        words=makeWords();
        if(!words||!words->items.reserve(0))return 15;
        Word& a=words->items[0];a.r={8,8,24,24};a.text[0]=L'X';a.n=1;words->count=1;
        if(!Pins::create(image,{120,120},0,true)||words)return 16;
    }
    if(Pins::count!=n||Pins::pixels!=n*256*128)return 17;
    if(n>1)usage("retained-32-pins");
    Pins::clear();
    return Pins::count||Pins::pixels?18:0;
}
int zoom(){
    Surface src,dst;
    if(!src.create(900,560)||!dst.create(1440,900))return 41;
    for(int i=0;i<src.w*src.h;i++)src.pixels[i]=U(i*2654435761u);
    POINT at{240,160};
    if(!Pins::create(src,at))return 42;
    auto p=(Pins::Pin*)GetWindowLongPtrW(Pins::windows[0],GWLP_USERDATA);
    if(!p)return 43;
    int detail[90],interactive[90];
    for(int pass=0;pass<2;pass++){
        for(int i=-3;i<90;i++){
            p->resize(at,1.05+(i+3)%10*.05,true);
            p->zooming=pass!=0;
            auto start=now();p->paint(dst.dc);GdiFlush();
            if(i>=0)(pass?interactive:detail)[i]=micros(start);
            p->zooming=false;
        }
    }
    sample("pin-detail",detail,90);sample("pin-moving",interactive,90);
    Pins::clear();dst.clear();return 0;
}
int pins(){
    int result=pinBatch(1);if(result)return result;
    usage("warm");result=pinBatch(32);if(result)return result;
    for(int i=0;i<500;i++){result=pinBatch(1);if(result)return result;}
    return 0;
}
int hover(){
    words=makeWords();if(!words)return 19;
    for(int i=0;i<4096;i++){
        if(!words->items.reserve(i))return 20;
        int x=(i%64)*24,y=i/64*24;
        Word& a=words->items[i];a.r={x,y,x+16,y+16};a.text[0]=L'X';a.n=1;words->count++;
    }
    int times[300]{};
    for(int i=0;i<300;i++){
        auto start=now();
        for(int x=0;x<64;x++){
            int y=(x+i)%64;
            if(TextRange::locate(words,{x*24+6,y*24+6},false)!=(y*64+x)*TextRange::stride)return 21;
            if(TextRange::locate(words,{x*24+20,y*24+20},false)!=-1)return 22;
        }
        times[i]=micros(start);
    }
    sample("128-hit-tests",times,300);return 0;
}
// Run in separate processes so peaks, retained surfaces, and glyph caches
// from one appearance cannot inflate measurements for the other.
long long processTime(){
    FILETIME created{},exited{},kernel{},user{};
    if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))return -1;
    auto ticks=[](FILETIME f){return (int64_t(f.dwHighDateTime)<<32)+f.dwLowDateTime;};
    return ticks(kernel)+ticks(user);
}
template<typename Render>
bool compareBatch(const char* label,int n,Render render){
    int times[240]{};
    for(int i=0;i<12;i++)if(!render(i))return false;
    GdiFlush();
    auto cpu=processTime(),clock=now();
    if(cpu<0)return false;
    for(int i=0;i<n;i++){
        auto begin=now();
        if(!render(i))return false;
        GdiFlush();times[i]=micros(begin);
    }
    auto wall=micros(clock),elapsed=int((processTime()-cpu)/10);
    if(wall<=0||elapsed<0)return false;
    sample(label,times,n);
    printf("workload=%s wall_us=%d cpu_us=%d cpu_us_per_frame=%.2f\n",label,wall,elapsed,double(elapsed)/n);
    usage(label);return true;
}
int compare(bool clear,int dpi){
    glass=clear;toolDpi=dpi;int k=dpi/96;
    if(!frame.create(1920,1080)||!base.create(1920,1080)||!loadIcons(true))return 30;
    pattern(frame);GdiFlush();
    region={120,100,1720,910};selected=true;tool=Move;
    barMoving=true;buttonWidth=42*k;grip=toolPx(24);
    panVelocity=.45f;panLift=.34f;
    int span=Count*buttonWidth+toolPx(10)+grip;
    printf("appearance=%d dpi=%d toolbar_width=%d\n",clear,dpi,span);
    if(!compareBatch("toolbar",120,[&](int i){
        int x=90+i,y=80+i;
        bar={x,y,x+span,y+50*k};material(strip,bar,night,false);
        if(!strip.dc||transparent!=clear||(!clear&&barOptics.map))return false;
        BitBlt(base.dc,x-fringe,y-fringe,strip.w,strip.h,frame.dc,x-fringe,y-fringe,SRCCOPY);
        drawToolbar(base.dc);return true;
    }))return 31;
    barMoving=false;
    {
        Popup::Sheet sheet;
        Pins::Pin pin{};pin.mode=1;HMENU menu=Pins::contextMenu(&pin);
        bool ok=sheet.layout(menu,dpi);DestroyMenu(menu);
        sheet.glassy=clear;
        if(!ok||!sheet.prepare(&frame,frame.bounds()))return 32;
        if(!compareBatch("popup",240,[&](int i){
            sheet.hot=i%sheet.count;
            if(!sheet.rows[sheet.hot].id)sheet.step(1);
            sheet.pressed=i%5==0?sheet.hot:-1;sheet.draw();return true;
        }))return 33;
    }
    Ink::dpi=dpi;Ink::optical=clear;
    if(!Ink::plate.create(324*k,400*k)||
       !Popup::backdrop(Ink::plate,clear,Ink::dim,&frame,frame.bounds(),{80,80},dpi))return 34;
    Ink::index=0;Ink::held=2;Ink::hsv.set(0x103dc3);
    Ink::contact.part=2;Ink::contact.lift=1;
    bool ok=compareBatch("picker",120,[&](int i){
        Ink::drag({(30+i*2)*k,281*k});
        if(!Ink::render())return false;
        Ink::roundFrame(true);return true;
    });
    Ink::release();return ok?0:35;
}
// Score the actual reader protocol and selection serializer, including case,
// punctuation, inter-word spaces and CRLF. Never read the desktop or clipboard.
int distance(LPCWSTR a,LPCWSTR b){
    int d[2048]{};int n=lstrlenW(b);
    for(int i=0;i<=n;i++)d[i]=i;
    for(int j=0;a[j];j++){
        int corner=d[0]++;
        for(int i=1;i<=n;i++){
            int previous=d[i];
            d[i]=lo(1+lo(previous,d[i-1]),corner+(a[j]!=b[i-1]));
            corner=previous;
        }
    }
    return d[n];
}
// Read a test image followed by expected UTF-16 ranges on stdin. The probe
// reports counts only; it does not send input or use the clipboard.
int checkRanges(){
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
    int wh[2]{};
    if(GetFileType(input)==FILE_TYPE_CHAR||!exact(input,wh,8)||wh[0]<8||wh[1]<8||
       wh[0]>4096||wh[1]>4096||int64_t(wh[0])*wh[1]>9000000||!frame.create(wh[0],wh[1])||
       !exact(input,frame.pixels,wh[0]*wh[1]*4))return 71;
    host=screen;automaticText=selected=true;region=frame.bounds();
    auto begin=now();recognizeLater();if(!workerBusy)return 72;
    MSG m{};if(GetMessageW(&m,screen,Result,Result)<=0)return 73;
    workerBusy=0;auto out=(Words*)m.lParam;if(!out||!out->count)return 74;
    int n=0,errors=0;
    for(;;){
        int fields[5];
        if(!exact(input,fields,sizeof fields))return 75;
        if(!fields[4])break;
        WCHAR expected[2048]{},value[2048]{};
        if(fields[4]<0||fields[4]>=2048||!exact(input,expected,2*fields[4]))return 76;
        int a=fields[0]<0?0:TextRange::locate(out,{fields[0],fields[1]},false);
        int b=fields[2]<0?TextRange::tail(*out):TextRange::locate(out,{fields[2],fields[3]},false);
        if(TextRange::extract(out,a,b)>=2048)return 77;
        TextRange::extract(out,a,b,value);
        ++n;int d=distance(expected,value);errors+=d;
        if(d)printf("case %d edits %d\n",n,d);
    }
    discardWords(out);printf("ranges=%d edits=%d us=%d\n",n,errors,micros(begin));return !n||errors?78:0;
}
int accuracy(){
    static const WCHAR* lines[][4]={
        {L"本周六上午图书馆暂停开放，请提前归还借阅资料。",L"山谷中的列车缓缓驶入隧道，沿岸灯光倒映在水面上。",L"更换设备后请检查地址簿中的常用联系人。",L"露台上有几盆刚浇过水的薄荷，傍晚记得关窗。"},
        {L"系统日志已归档至 archive-02，保留期限为 14 天。",L"请核对第 7 页中的 IP 地址和版本号 v6.2。",L"连续 18 次运行后，平均耗时从 28ms 降到 16ms。",L"在周三下午 3:45 前提交 PDF 格式的报告。"},
        {L"How far is the station from the river?",L"Change the date and reopen the window.",L"Clouds drift slowly above the mountains.",L"Room 308 is available after lunch."},
        {L"build_7.05 / flag-A: 1,234.50 (80%)",L"https://example.org/a?day=6&mode=2",L"Delta = (x + 3) / 2; x >= -1",L"0009 | O0lI | #FF70A3 | 2027-03-18"},
        {L"À bientôt, déjà vu, été à Paris.",L"明日の会議は午前九時に始まります。",L"Завтра будет дождь.",L"오늘은 날씨가 좋습니다."},
    };
    const char* names[]={"han","mixed","latin","symbols","other"};
    host=screen;automaticText=selected=true;
    int total=0,errors=0;
    for(int group=0;group<ARRAYSIZE(lines);group++){
        int sum=0,edits=0,exactCount=0;
        for(int size=12;size<=18;size+=2){
            if(!frame.create(840,164))return 91;
            WCHAR expected[512]{};
            {
                Graphics g(frame.dc);g.Clear(Color(255,255,255));
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                Font f(L"Microsoft YaHei UI",float(size),FontStyleRegular,UnitPixel);
                SolidBrush ink(Color(20,20,24));
                for(int i=0;i<4;i++){
                    auto s=lines[group][i];
                    if(i)StringCchCatW(expected,512,L"\r\n");
                    StringCchCatW(expected,512,s);
                    if(g.DrawString(s,-1,&f,PointF(16.f,10.f+i*38),&ink)!=Ok)return 92;
                }
            }
            region=frame.bounds();
            auto start=now();recognizeLater();if(!workerBusy)return 93;
            MSG m{};
            if(GetMessageW(&m,screen,Result,Result)<=0)return 94;
            workerBusy=0;auto out=(Words*)m.lParam;
            WCHAR copied[2048]{};
            if(out&&out->count){
                int end=TextRange::tail(*out);
                if(TextRange::extract(out,0,end)>=ARRAYSIZE(copied))return 95;
                TextRange::extract(out,0,end,copied);
            }
            if(out)discardWords(out);
            int diff=distance(expected,copied);
            sum+=lstrlenW(expected);edits+=diff;exactCount+=diff==0;
            printf("%s px=%d edits=%d us=%d\n",names[group],size,diff,micros(start));
        }
        printf("score=%s exact=%d/4 edits=%d chars=%d\n",names[group],exactCount,edits,sum);
        total+=sum;errors+=edits;
    }
    printf("edits=%d total=%d\n",errors,total);return errors>=total?96:0;
}
DWORD WINAPI encodeBenchmark(void* p){return writePng((SaveTask*)p);}
int scrollGrow(){
    Surface source,preview;
    if(!source.create(960,720)||!preview.create(240,180))return 106;
    auto& buffer=Stitch::buffer;
    Stitch::horizontal=Stitch::reverse=false;
    pattern(source);
    if(!buffer.begin(source,false))return 107;
    int append[40]{},paint[40]{};
    for(int i=0;i<40;i++){
        auto start=now();
        if(!buffer.append(source.pixels,{200,320}))return 108;
        append[i]=micros(start);
        start=now();Stitch::previewPixels(preview,preview.bounds());paint[i]=micros(start);
    }
    if(buffer.h!=8720||!buffer.rollback(source.pixels)||buffer.h!=8520||
       buffer.reserve(60001))return 109;
    sample("scroll-append",append,40);sample("scroll-preview",paint,40);
    usage("scroll-peak");buffer.clear();source.clear();preview.clear();return 0;
}
int scroll(bool borrow){
    Surface source;
    if(!source.create(800,3600))return 101;
    pattern(source);
    if(!Stitch::buffer.begin(source,false))return 102;
    source.clear();
    int dispatch[16]{},overall[16]{};
    for(int i=0;i<16;i++){
        SaveTask task{};WCHAR temp[MAX_PATH]{};
        if(!GetTempPathW(MAX_PATH,temp)||!GetTempFileNameW(temp,L"fds",0,task.path))return 103;
        task.replace=true;
        auto start=now();Surface full;
        if(borrow)Stitch::borrowScroll(task);
        else if(!Stitch::buffer.flatten(full,false)||!task.pixels.take(full,full.bounds()))return 104;
        GdiFlush();
        HANDLE thread=CreateThread(nullptr,0,encodeBenchmark,&task,0,nullptr);
        full.clear();dispatch[i]=micros(start);
        DWORD ok=0;
        if(!thread||WaitForSingleObject(thread,INFINITE)!=WAIT_OBJECT_0||!GetExitCodeThread(thread,&ok)||!ok)return 105;
        CloseHandle(thread);task.pixels.clear();overall[i]=micros(start);
        DeleteFileW(task.path);
    }
    sample(borrow?"borrow-dispatch":"copy-dispatch",dispatch,16);
    sample("complete",overall,16);Stitch::buffer.clear();return 0;
}
// Repeatedly open and release the real settings surfaces without touching
// user preferences, global shortcuts, clipboard, or desktop pixels.
int retained(bool optical){
    using namespace Pref;
    simulated=true;sampleClock=1000;prefs=screen;dpi=96;glass=optical;
    auto cycle=[](){
        resources(true);page=0;
        if(!canvas.create(px(W),px(H)))return false;
        drawPrefs(canvas.dc);partial=true;GdiFlush();
        changePage(3);drawPrefs(canvas.dc);partial=true;
        sampleClock+=112;tick(sampleClock);drawPrefs(canvas.dc);
        sampleClock+=300;tick(sampleClock);drawPrefs(canvas.dc);
        TrayIcon::load();auto marked=TrayIcon::get(true);
        if(!marked||marked==normalIcon)return false;
        TrayIcon::release();
        prefProc(prefs,WM_SHOWWINDOW,0,0);
        GdiFlush();
        return !canvas.dc&&!arriving.dc&&!backdrop.dc&&!typeLayer.target&&!ticking;
    };
    DWORD handles=0,gdi=0,user=0;SIZE_T start=0;
    for(int i=-10;i<200;i++){
        if(!cycle())return 120;
        if((i+1)%50)continue;
        PROCESS_MEMORY_COUNTERS_EX p{};DWORD n=0;auto self=GetCurrentProcess();
        if(!GetProcessMemoryInfo(self,(PROCESS_MEMORY_COUNTERS*)&p,sizeof p)||!GetProcessHandleCount(self,&n))return 121;
        DWORD g=GetGuiResources(self,0),u=GetGuiResources(self,1);
        if(i==-1){start=p.PrivateUsage;handles=n;gdi=g;user=u;}
        // The OS heap can commit additional free pages while warming up.
        if(i==99)start=p.PrivateUsage;
        printf("cycles=%d ",i+1);usage("hidden");
        if(g>gdi||u>user||n>handles+4||p.PrivateUsage>start+6*1024*1024)return 122;
    }
    prefs=nullptr;return 0;
}
int rapid(bool optical,int only=0){
    using namespace Pref;
    simulated=true;sampleClock=1000;resources(true);
    prefs=screen;
    int scales[]={96,144,192,288};for(int scaling:scales){
        if(only&&only!=scaling)continue;
        dpi=scaling;endMotion();page=0;glass=false;
        if(!canvas.create(px(W),px(H)))return 82;
        auto paint=[](){drawPrefs(canvas.dc);GdiFlush();partial=true;};
        paint();
        auto click=[&](int id){
            for(int i=0;i<count;i++)if(hits[i].id==id){
                auto r=hits[i].box;auto pos=MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2+((id>=40&&id<=46)?paintedShift:0));
                prefProc(prefs,WM_MOUSEMOVE,0,pos);prefProc(prefs,WM_LBUTTONDOWN,MK_LBUTTON,pos);
                sampleClock+=12;paint();
                prefProc(prefs,WM_LBUTTONUP,0,pos);sampleClock+=16;tick(sampleClock);paint();return true;
            }
            return false;
        };
        auto before=now();
        if(optical&&(!click(21)||!glass||!frosted))return 83;
        printf("dpi=%d glass=%d enable_us=%d\n",dpi,optical,micros(before));
        int times[40]{};
        for(int i=0;i<40;i++){
            auto start=now();
            int next=(i%4)+1;
            if(!click(10+next)||page!=next)return 84;
            times[i]=micros(start);
        }
        sample("two-frames-nav",times,40);usage("nav");
        if(!click(13))return 85;
        sampleClock+=600;tick(sampleClock);paint();
        for(int i=0;i<40;i++){
            auto start=now();
            if(!click(40+i%4)||rate!=i%4)return 86;
            times[i]=micros(start);
        }
        sample("two-frames-rate",times,40);
        usage("rate");resources(false);resources(true);
    }
    resources(false);prefs=nullptr;return 0;
}
int optics(){
    if(!frame.create(1600,900))return 23;
    pattern(frame);glass=true;barMoving=true;
    for(int dpi=96;dpi<=192;dpi+=96){
        int pan[120]{},picker[120]{},k=dpi/96;
        for(int i=-6;i<120;i++){
            int x=90+i,y=80+i;
            panVelocity=.45f;panLift=.34f;
            auto start=now();
            material(strip,{x,y,x+580*k,y+50*k},night,false);
            if(!transparent||!strip.pixels)return 24;
            if(i>=0)pan[i]=micros(start);
        }
        printf("dpi=%d\n",dpi);sample("glass-pan",pan,120);
        Ink::dpi=dpi;Ink::optical=true;
        if(!Ink::plate.create(324*k,400*k)||
           !Popup::backdrop(Ink::plate,true,Ink::dim,&frame,frame.bounds(),{80,80},dpi))return 25;
        Ink::index=0;Ink::held=2;Ink::hsv.set(0x103dc3);
        Ink::contact.part=2;Ink::contact.lift=1;
        for(int i=-6;i<120;i++){
            Ink::drag({(30+i*2)*k,281*k});
            auto start=now();
            if(!Ink::render())return 26;
            Ink::roundFrame(true);
            if(i>=0)picker[i]=micros(start);
        }
        sample("palette-hue",picker,120);Ink::release();
    }
    barMoving=false;return 0;
}
int snapLines(){
    if(!frame.create(1920,1080))return 7;
    PatBlt(frame.dc,0,0,1920,1080,WHITENESS);
    for(int i=0;i<14;i++)typeLayer.add({40,20+28*i,1300,48+28*i},L"性能回归 2026  Sample text for a paragraph with mixed Chinese and English. 截图工具栏",18,0x242831);
    typeLayer.flush(frame.dc,frame.bounds());GdiFlush();
    int times[300]{},found=0;
    for(int i=0;i<300;i++){
        SnapPath path;auto start=now();
        TextSnap::append(path,{75+i%150,33+i%14*28},frame.bounds());
        times[i]=micros(start);found+=path.paragraph>=0;
    }
    printf("paragraphs=%d\n",found);sample("text-probe",times,300);return found<300?8:0;
}
}
int main(int argc,char** argv){
    if(argc!=2)return 9;
    testing=true;automaticText=false;instance=GetModuleHandleW(nullptr);
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;
    ULONG_PTR token;GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 10;
    screen=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    if(!screen)return 11;
    QueryPerformanceFrequency(&Perf::freq);
    int result=0;
    if(!strcmp(argv[1],"masks"))result=Perf::masksGolden();
    else if(!strcmp(argv[1],"ranges"))result=Perf::checkRanges();
    else if(!strcmp(argv[1],"accuracy"))result=Perf::accuracy();
    else if(!strcmp(argv[1],"scroll-grow"))result=Perf::scrollGrow();
    else if(!strcmp(argv[1],"scroll")||!strcmp(argv[1],"scroll-copy"))result=Perf::scroll(!argv[1][6]);
    else if(!strcmp(argv[1],"rapid")||!strcmp(argv[1],"rapid-glass"))result=Perf::rapid(argv[1][5]!=0);
    else if(!strcmp(argv[1],"retained")||!strcmp(argv[1],"retained-glass"))result=Perf::retained(argv[1][8]!=0);
    else if(!strncmp(argv[1],"nav-",4)||!strncmp(argv[1],"lens-",5)){
        bool optical=argv[1][0]=='l';
        int dpi=atoi(argv[1]+(optical?5:4));
        result=dpi==96||dpi==144||dpi==192||dpi==288?Perf::rapid(optical,dpi):12;
    }
    else if(!strcmp(argv[1],"zoom"))result=Perf::zoom();
    else if(!strcmp(argv[1],"pins"))result=Perf::pins();
    else if(!strcmp(argv[1],"solid1")||!strcmp(argv[1],"solid2")||
            !strcmp(argv[1],"glass1")||!strcmp(argv[1],"glass2"))
        result=Perf::compare(argv[1][0]=='g',(argv[1][5]-'0')*96);
    else if(!strcmp(argv[1],"optics"))result=Perf::optics();
    else if(!strcmp(argv[1],"hover"))result=Perf::hover();
    else if(!strcmp(argv[1],"loop"))result=Perf::loop();
    else if(!strcmp(argv[1],"menu")){
        for(int dpi=96;dpi<=192&&!result;dpi+=96)
            for(int i=0;i<2&&!result;i++)result=Perf::menu(dpi,i!=0);
    }else if(!strcmp(argv[1],"text"))result=Perf::snapLines();
    else if(strlen(argv[1])==1&&*argv[1]>='0'&&*argv[1]<='5')
        result=Perf::masks(*argv[1]=='5'?3840:1920,*argv[1]=='5'?2160:1080,*argv[1]=='5'?2:*argv[1]-'0');
    else result=12;
    closeCapture();Perf::usage("end");DestroyWindow(screen);GdiplusShutdown(token);return result;
}
