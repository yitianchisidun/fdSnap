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
