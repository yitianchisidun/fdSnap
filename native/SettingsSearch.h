#pragma once
// Included inside Pref. Search the local command list and the actual settings
// destinations. Never inspect the clipboard, screen or user files.
namespace Find {
constexpr int field=120,clear=121,result=500,visible=6;
constexpr UINT_PTR timer=82;
struct Setting{int tab,control;LPCWSTR name,terms;};
constexpr Setting settings[]={
    {1,64,L"延时截图",L"倒计时 延迟 定时 等待 秒 delay timer"},
    {2,63,L"马赛克粒度",L"大小 像素 模糊 打码 颗粒 mosaic"},
    {0,21,L"液态玻璃",L"透明 玻璃效果 外观 glass"},
    {4,22,L"默认保存位置",L"存储 文件夹 保存目录 路径 自动保存 folder"},
    {6,23,L"自动检查更新",L"升级 提醒 GitHub 通知 release"},
    {1,25,L"直接选择文字",L"文字识别 OCR 选字 提取 复制 取字"},
    {0,20,L"登录时启动",L"开机自启 开机启动 自启动 自动启动 托盘 后台"},
    {0,54,L"颜色风格",L"外观 主题 自定配色 色盘 theme color"},
    {0,51,L"截图快捷键",L"快捷方式 改键 热键 hotkey"},
    {1,24,L"调暗选区外的画面",L"遮罩 亮度 变暗 阴影"},
    {1,106,L"开始倒计时",L"延时截图 延迟 定时"},
    {2,60,L"画笔线宽",L"笔画粗细 涂鸦 线条"},
    {2,61,L"文字大小",L"字体 字号 文本 输入"},
    {2,62,L"马赛克笔刷大小",L"模糊 遮挡 打码 画笔 直径"},
    {2,52,L"标注颜色",L"文字颜色 画笔颜色 调色盘 色彩"},
    {2,53,L"遮盖颜色",L"马赛克 实色 涂抹 隐私 保护 调色盘"},
    {3,40,L"帧率",L"视频录像 fps 60 30 24 15"},
    {3,27,L"优先节省内存",L"低内存编码 软件编码 省内存 录制视频 mp4 gif"},
    {3,44,L"清晰度",L"分辨率 画质 视频录像 1080p 720p 原尺寸"},
    {4,26,L"保存时询问位置",L"手动确认 自动保存 每次 另存为"},
    {4,55,L"打开保存目录",L"文件夹 路径 存储"},
    {6,103,L"在线更新",L"下载 新版本 检查更新 升级 GitHub release"},
    {6,102,L"本地更新",L"离线更新包 安装 验签 fdsnap"},
    {6,104,L"查看发布记录",L"版本 升级 日志 GitHub release"},
    {5,200,L"快捷键",L"改键 冲突 键盘 热键 全局 鼠标"},
};
constexpr int base=ARRAYSIZE(settings),capacity=base+Keys::Count;
HWND edit=nullptr;
WNDPROC nativeEdit=nullptr;
HFONT face=nullptr;
bool active=false,composing=false;
Keys::WheelSteps scroll;
WCHAR query[81]{};
int ids[capacity]{},total=0,first=0,cursor=0,history[3]{},used=0,destination=-1;
Liquid::SegmentTravel shell,selector;
Liquid::Flow movingLens;
void aim(Liquid::SegmentTravel& motion,float to,ULONGLONG now,float duration){
    motion.aim(motion.sample(now),motion.sample(now,true),to,now);
    if(motion.duration>0)motion.duration=animated()?duration:0;
    if(!simulated&&motion.duration>0&&(!prefs||!SetTimer(prefs,timer,16,nullptr)))motion.duration=0;
}
bool moving(ULONGLONG now){return shell.moving(now)||selector.moving(now);}
int indexAt(POINT p){
    if(!active)return -1;
    if(*query&&p.x>=px(151)&&p.x<px(179)&&p.y>=px(44)&&p.y<px(74))return clear;
    for(int i=first;i<lo(first+visible,total);i++){
        auto a=box(16,109+46*(i-first),165,44);
        if(PtInRect(&a,p))return result+ids[i];
    }
    return -1;
}
LPCWSTR title(int id){return id<base?settings[id].name:Keys::items[id-base].title;}
void recent(int id){
    if(id<0||id>=capacity)return;
    int j=0;while(j<used&&history[j]!=id)++j;
    if(j==used&&used<3)++used;
    for(int i=lo(j,2);i>0;--i)history[i]=history[i-1];
    history[0]=id;
}
void visited(int action){
    // Each search destination represents the entire setting, including
    // its stepper, individual segments and any preset swatches.
    if(action>=30&&action<=39)action=60+(action-30)/2;
    else if(segStart(action)>=0)action=segStart(action);
    else if(swatch(action))action=54;
    else if(action>=107&&action<=109)action=103;
    else if(action>=400&&action<400+Keys::Count)action-=100;
    if(action>=300&&action<300+Keys::Count){recent(base+action-300);return;}
    for(int i=0;i<base;i++)if(settings[i].control==action){recent(i);return;}
}
// Match individual words in any order. Ignore whitespace around + and
// letter case in key combinations, e.g. Ctrl + Shift + C.
void fold(WCHAR* s){
    WCHAR* out=s;
    for(;*s;s++){
        WCHAR c=*s;
        if(c>=0xff01&&c<=0xff5e)c-=0xfee0;
        if(c>32&&c!=0x3000)*out++=(c>='A'&&c<='Z')?c+32:c;
    }
    *out=0;
}
void normalize(WCHAR* text){
    fold(text);
    for(auto p=text;*p;p++)if(*p==L'截'&&p[1]==L'屏')p[1]=L'图';
}
void filter(){
    total=first=cursor=0;scroll={};selector={};
    WCHAR needle[81];StringCchCopyW(needle,81,query);normalize(needle);
    if(!*needle){
        for(int i=0;i<used;i++)ids[total++]=history[i];
        for(int i=0;i<base&&total<visible;i++){
            int j=0;while(j<used&&history[j]!=i)j++;
            if(j==used)ids[total++]=i;
        }
        return;
    }
    int score[capacity]{};
    for(int i=0;i<capacity;i++){
        WCHAR line[320],name[96],binding[80]{};
        StringCchCopyW(name,96,title(i));fold(name);
        if(i<base){
            auto& s=settings[i];
            StringCchPrintfW(line,320,L"%s %s %s",s.name,names[s.tab],s.terms);
        }else{
            auto& b=Keys::items[i-base];Keys::describe(b.value,binding,80);fold(binding);
            StringCchPrintfW(line,320,L"%s %s %s 快捷键 热键",b.title,Keys::groups[b.tab],binding);
        }
        fold(line);
        int rank=!lstrcmpW(name,needle)||!lstrcmpW(binding,needle)?0:
                 wcsstr(name,needle)?1:wcsstr(line,needle)?2:3;
        // A chord is one expression. Splitting "Ctrl + Shift + C" would
        // also match the C in "Ctrl" on unrelated Ctrl+Shift bindings.
        if(rank==3&&wcschr(needle,L'+'))continue;
        if(rank==3){
            bool ok=true;
            for(auto p=query;*p;){
                while(*p&&(*p<=32||*p==0x3000))p++;
                auto start=p;while(*p>32&&*p!=0x3000)p++;
                WCHAR part[81];StringCchCopyNW(part,81,start,p-start);normalize(part);
                if(*part&&!wcsstr(line,part)){ok=false;break;}
            }
            if(!ok)continue;
        }
        int j=total++;
        while(j&&score[j-1]>rank){score[j]=score[j-1];ids[j]=ids[j-1];--j;}
        score[j]=rank;ids[j]=i;
    }
}
bool inRail(int id){return id<0||id==field||id==clear||id>=result;}
void refresh(){
    partial=false;
    if(prefs){RECT a=box(8,40,180,357);InvalidateRect(prefs,&a,FALSE);}
}
void move(int delta){
    if(!total)return;
    int before=cursor-first;
    cursor=limit(cursor+delta,0,total-1);
    first=limit(first,hi(0,cursor-visible+1),cursor);
    if(before!=cursor-first)aim(selector,float(cursor-first),clockMs(),278);
    over=-1;refresh();
}
void wheel(int delta){
    // The edit and its parent receive messages for the same results list.
    int rows=scroll.consume(delta);
    if(rows)move(rows);
}
void close(bool restore=true){
    if(!active)return;
    active=composing=false;selector={};
    aim(shell,0,clockMs(),210);
    if(edit){
        if(restore&&GetFocus()==edit)SetFocus(prefs);
        ShowWindow(edit,SW_HIDE);
        SetWindowTextW(edit,L"");SendMessageW(edit,EM_EMPTYUNDOBUFFER,0,0);
    }
    SecureZeroMemory(query,sizeof query);over=-1;partial=false;
    if(prefs)InvalidateRect(prefs,nullptr,FALSE);
}
void choose(int id){
    if(id<0||id>=capacity)return;
    recent(id);close();endMotion();
    int tab=5;
    if(id<base){
        auto& s=settings[id];tab=s.tab;destination=s.control;
        if(destination==103)destination=Online::buttonId();
        if(destination==40)destination+=rate;
        if(destination==44)destination+=quality;
        if(destination==200)destination+=Keys::tab;
    }else{
        int key=id-base,row=0;Keys::tab=Keys::items[key].tab;
        for(int i=0;i<key;i++)if(Keys::items[i].tab==Keys::tab)row++;
        Keys::offset=row/keyRows;destination=300+key;
    }
    changePage(tab);keyboard=true;
    if(prefs)InvalidateRect(prefs,nullptr,FALSE);
}
void reset(){
    SetWindowTextW(edit,L"");SetFocus(edit);filter();refresh();
}
LRESULT CALLBACK input(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_GETDLGCODE)return DLGC_WANTALLKEYS|DLGC_WANTCHARS;
    if(m==WM_IME_STARTCOMPOSITION)composing=true;
    if(m==WM_IME_ENDCOMPOSITION)composing=false;
    if(m==WM_MOUSEWHEEL){wheel(GET_WHEEL_DELTA_WPARAM(wp));return 0;}
    if(!composing&&(m==WM_KEYDOWN||m==WM_SYSKEYDOWN)){
        if(wp==VK_ESCAPE){if(*query)reset();else close();return 0;}
        if(wp==VK_RETURN){if(total)choose(ids[cursor]);return 0;}
        if(wp==VK_TAB){close();keyboard=true;focus=page;return 0;}
        if(wp==VK_DOWN||wp==VK_UP||wp==VK_NEXT||wp==VK_PRIOR){
            move(wp==VK_DOWN?1:wp==VK_UP?-1:wp==VK_NEXT?visible:-visible);return 0;
        }
        if((wp=='A'&&(GetKeyState(VK_CONTROL)&0x8000))||Keys::event(Keys::Settings,wp)==Keys::Search){
            SendMessageW(w,EM_SETSEL,0,-1);return 0;
        }
    }
    if(m==WM_CHAR&&(wp==VK_ESCAPE||wp==VK_RETURN||wp==VK_TAB||wp==1||wp==6))return 0;
    return CallWindowProcW(nativeEdit,w,m,wp,lp);
}
void position(){
    if(!edit)return;
    HFONT f=CreateFontW(-px(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
        ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    SendMessageW(edit,WM_SETFONT,(WPARAM)f,FALSE);
    if(face)DeleteObject(face);face=f;
    HDC dc=GetDC(edit);auto old=SelectObject(dc,f);TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);
    SelectObject(dc,old);ReleaseDC(edit,dc);
    SetWindowPos(edit,HWND_TOP,px(45),px(59)-tm.tmHeight/2,px(106),tm.tmHeight,SWP_NOACTIVATE);
}
void open(){
    if(!prefs)return;
    endMotion();stopListening();keyWheel={};keyboard=false;destination=-1;
    if(!edit){
        edit=CreateWindowExW(0,L"EDIT",nullptr,WS_CHILD|ES_AUTOHSCROLL,0,0,0,0,prefs,(HMENU)902,instance,nullptr);
        if(!edit)return;
        nativeEdit=(WNDPROC)SetWindowLongPtrW(edit,GWLP_WNDPROC,(LONG_PTR)input);
        SendMessageW(edit,EM_SETLIMITTEXT,80,0);
        SendMessageW(edit,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
        SendMessageW(edit,0x1501,TRUE,(LPARAM)L"搜索设置");
        position();
    }
    active=true;over=-1;filter();ShowWindow(edit,SW_SHOWNOACTIVATE);SetFocus(edit);
    SendMessageW(edit,EM_SETSEL,0,-1);
    aim(shell,1,clockMs(),278);
    partial=false;InvalidateRect(prefs,nullptr,FALSE);
}
void teardown(){
    close(false);shell={};selector={};
    if(prefs)KillTimer(prefs,timer);
    if(edit&&IsWindow(edit))DestroyWindow(edit);
    edit=nullptr;
    if(face)DeleteObject(face);face=nullptr;
}
void draw(HDC dc,ULONGLONG now){
    float k=dpi/96.f;
    movingLens={};
    float p=Liquid::unit(shell.sample(now)),speed=Liquid::unit(fabsf(shell.sample(now,true))*95);
    int expand=int(roundf(3*p+speed));
    if(p>.01f){
        roundBox(dc,16-expand,41,166+2*expand,36,18,Theme::tint(0x797d88,155),0,int(42*p));
        roundBox(dc,17-expand,42,164+2*expand,34,17,Theme::tint(0x70747e,140),0,int(115*p));
    }
    U material=Liquid::mix(over==field?0xdedfe4:0xe6e6e9,0xfafafa,p);
    roundBox(dc,19-expand,44,160+2*expand,30,15,material,0,frosted?170:255);
    if(frosted)Liquid::lens(dc,99*k,59*k,(160+2*expand)*k,(30+speed*2)*k,15*k,k,Liquid::Key,.08f*p+.75f*speed,0);
    // Keep the native input and its parent on the same continuous surface.
    // Only the rim bends the background, never the caret or composing text.
    if(active)roundBox(dc,21-expand,46,156+2*expand,26,13,0xfafafa);
    {
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen stroke(Theme::paint(active?Theme::ink(0x3c414a):mutedInk),1.55f*k);
        stroke.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawEllipse(&stroke,28*k,53*k,9*k,9*k);
        g.DrawLine(&stroke,36*k,61*k,40*k,65*k);
        if(active&&*query){
            SolidBrush b(Theme::paint(over==clear?0x5e6066:0x8b8d94));
            g.FillEllipse(&b,154*k,52*k,14*k,14*k);
            Pen white(Color(255,255,255),1.4f*k);
            g.DrawLine(&white,158.5f*k,56.5f*k,163.5f*k,61.5f*k);
            g.DrawLine(&white,163.5f*k,56.5f*k,158.5f*k,61.5f*k);
        }
    }
    if(!active){
        label(dc,L"搜索设置",45,44,79,30,13,mutedInk);
        Keys::Label key(Keys::Search);
        if(Keys::items[Keys::Search].value&&lstrlenW(key.text)<=8)
            label(dc,key.text,113,44,54,30,11,mutedInk,false,DT_RIGHT);
        return;
    }
    if((testing||!edit)&&*query)label(dc,query,45,44,106,30,14,0x22242a);
    WCHAR section[40];
    if(!*query)StringCchCopyW(section,40,used?L"最近与建议":L"建议");
    else if(!total)StringCchCopyW(section,40,L"搜索结果");
    else StringCchPrintfW(section,40,L"搜索结果   %d",total);
    label(dc,section,27,81,145,26,12,mutedInk,true);
    if(!total){
        label(dc,L"未找到相关设置",15,166,168,28,14,0x363840,true,DT_CENTER);
        label(dc,L"试试功能名或快捷键",14,194,170,25,12,mutedInk,false,DT_CENTER);
        return;
    }
    float velocity=tanhf(selector.sample(now,true)*87);
    float force=Liquid::unit(fabsf(velocity)+.7f*speed+(pressed==result+ids[cursor]?.87f:0.f));
    float slot=Liquid::lesser(float(visible-1),Liquid::greater(0,selector.sample(now)));
    float yCurrent=130.5f+46*slot+4*(1-p);
    float width=162-3*force,height=43+4*force;
    roundBox(dc,18,int(roundf(yCurrent-21.5f)),162,43,12,Theme::tint(0xdadbe0,44),0,int(192*p));
    if(frosted){
        MenuStyle::highlight(dc,99*k,yCurrent*k,width*k,height*k,(12+2*force)*k,k,true,false,force,velocity);
        movingLens.follow(99*k,yCurrent*k,width*k,height*k,k,.60f*force,0,velocity);
    }
    for(int i=first;i<lo(first+visible,total);i++){
        int id=ids[i],y=109+46*(i-first);
        bool current=cursor==i;
        if(!current&&over==result+id)
            MenuStyle::focusLight(dc,99*k,(y+21.5f)*k,162*k,43*k,12*k,false,frosted);
        label(dc,title(id),28,y+2,144,21,13,current?Theme::ink(0x24252a):0x26272d,current);
        WCHAR path[122];
        if(id<base)StringCchCopyW(path,122,names[settings[id].tab]);
        else{
            Keys::Label chord(id-base);
            WCHAR* write=chord.text;
            for(auto c=chord.text;*c;c++)if(*c!=' ')*write++=*c;
            *write=0;
            auto group=id-base==Keys::Search?L"设置":Keys::groups[Keys::items[id-base].tab];
            StringCchPrintfW(path,122,L"%s  ·  %s",group,chord.text);
        }
        label(dc,path,28,y+22,144,18,11,mutedInk);
    }
    if(total>visible){
        int length=hi(15,270*visible/total);
        roundBox(dc,182,111+(270-length)*first/(total-visible),3,length,1,mutedInk,0,90);
    }
}
}
