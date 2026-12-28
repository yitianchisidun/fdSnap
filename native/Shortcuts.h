#pragma once
bool remember();
bool listening=false;
namespace Keys {
// Discrete UI navigation. Share fractions only within one list, and
// discard the previous direction's fraction as soon as travel reverses.
struct WheelSteps {
    int remainder=0;
    int consume(int delta){
        if((delta<0&&remainder>0)||(delta>0&&remainder<0))remainder=0;
        remainder+=delta;
        int steps=remainder/WHEEL_DELTA;
        remainder%=WHEEL_DELTA;
        return -steps;
    }
};
// Contexts are masks. A shared shortcut is legal only if the commands
// cannot be active at the same time. Stable names are the on-disk keys.
enum Context {Before=1,Edit=2,Video=4,After=Edit|Video,Capture=Before|After,
              Pinned=8,Long=16,Typing=32,During=64|Pinned,Sampling=128,Settings=256,Any=511};
constexpr UINT chord(UINT key,UINT mods=0){return key|(mods<<8);}
#define FDSNAP_COMMANDS(X) \
    X(Start,L"开始截图",0,Any,'A',1) \
    X(Paste,L"贴出剪贴板内容",0,Any,0,0) \
    X(ShowPins,L"显示或隐藏全部贴图",0,Any,0,0) \
    X(DelayShot,L"开始或取消延时截图",0,Any,'D',5) \
    X(Stop,L"录屏时停止并保存",0,During,'R',1) \
    X(Pause,L"录屏时暂停或继续",0,During,'R',5) \
    X(All,L"选择整个屏幕",1,Capture,'A',2) \
    X(Recall,L"预选上次截图区域",1,Before,'R',2) \
    X(Snap,L"切换吸附范围",1,Before,VK_TAB,0) \
    X(Leave,L"返回上一步或退出截图",1,Capture,VK_ESCAPE,0) \
    X(Copy,L"复制所选内容",1,After,'C',2) \
    X(Confirm,L"确认并复制",1,Edit,VK_RETURN,0) \
    X(Single,L"选中文字复制为单行",1,After,'C',6) \
    X(Text,L"复制全部文字",1,After,'C',4) \
    X(Save,L"保存截图",1,After,'S',2) \
    X(Pin,L"贴到屏幕",1,After,'T',2) \
    X(Scroll,L"开始长截图",1,After,'L',0) \
    X(Math,L"识别公式",1,After,'F',0) \
    X(Left,L"向左扩展文字选择",1,After,VK_LEFT,4) \
    X(Right,L"向右扩展文字选择",1,After,VK_RIGHT,4) \
    X(Menu,L"打开工具菜单",1,After,VK_F10,4) \
    X(Apps,L"打开工具菜单（备用）",1,After,VK_APPS,0) \
    X(Move,L"移动选区",2,After,'V',0) \
    X(Shapes,L"图形",2,After,'G',0) \
    X(Pen,L"画笔",2,After,'B',0) \
    X(Mask,L"遮盖",2,After,'M',0) \
    X(Type,L"输入文字",2,After,'T',0) \
    X(Adjust,L"图片调整",2,After,'I',0) \
    X(Undo,L"撤销",2,After,'Z',2) \
    X(Redo,L"重做",2,After,'Y',2) \
    X(Again,L"重做（备用）",2,After,'Z',6) \
    X(NextMark,L"选中下一个标注",2,Edit,VK_TAB,0) \
    X(PrevMark,L"选中上一个标注",2,Edit,VK_TAB,4) \
    X(DeleteMark,L"删除所选标注",2,Edit,VK_DELETE,0) \
    X(EditMark,L"编辑所选标注",2,Edit,VK_F2,0) \
    X(Finish,L"输入时确认文字",2,Typing,VK_RETURN,2) \
    X(CancelText,L"输入时取消",2,Typing,VK_ESCAPE,0) \
    X(NewLine,L"输入时换行",2,Typing,VK_RETURN,0) \
    X(ExtraLine,L"输入时换行（备用）",2,Typing,VK_RETURN,4) \
    X(PinCopy,L"复制图片或选中文字",3,Pinned,'C',2) \
    X(PinSingle,L"选中文字复制为单行",3,Pinned,'C',6) \
    X(PinText,L"复制全部文字",3,Pinned,'C',4) \
    X(PinSave,L"保存贴图",3,Pinned,'S',2) \
    X(PinShrink,L"收起或展开贴图",3,Pinned,'R',0) \
    X(Through,L"鼠标穿透",3,Pinned,'P',0) \
    X(PinLeave,L"退出当前操作或关闭贴图",3,Pinned,VK_ESCAPE,0) \
    X(PinPen,L"画笔",3,Pinned,'B',0) \
    X(PinMask,L"实色遮盖",3,Pinned,'M',0) \
    X(PinUndo,L"撤销",3,Pinned,'Z',2) \
    X(PinRedo,L"重做",3,Pinned,'Y',2) \
    X(CW,L"顺时针旋转",3,Pinned,'E',0) \
    X(CCW,L"逆时针旋转",3,Pinned,'E',4) \
    X(FlipX,L"水平翻转",3,Pinned,'H',0) \
    X(FlipY,L"垂直翻转",3,Pinned,'V',0) \
    X(PinLeft,L"向左扩展文字选择",3,Pinned,VK_LEFT,4) \
    X(PinRight,L"向右扩展文字选择",3,Pinned,VK_RIGHT,4) \
    X(Direction,L"切换滚动方向",4,Long,VK_TAB,0) \
    X(Auto,L"自动滚动",4,Long,'A',0) \
    X(Hold,L"暂停或继续",4,Long,VK_SPACE,0) \
    X(Back,L"撤回上一段",4,Long,'Z',2) \
    X(LongCopy,L"复制长截图",4,Long,'C',0) \
    X(LongConfirm,L"确认并复制",4,Long,VK_RETURN,0) \
    X(LongSave,L"保存长截图",4,Long,'S',0) \
    X(LongPin,L"贴到屏幕",4,Long,'T',0) \
    X(Quit,L"取消长截图",4,Long,VK_ESCAPE,0) \
    X(LongCopy2,L"复制长截图（备用）",4,Long,'C',2) \
    X(LongSave2,L"保存长截图（备用）",4,Long,'S',2) \
    X(LongPin2,L"贴到屏幕（备用）",4,Long,'T',2) \
    X(Record,L"打开或关闭录屏面板",5,After,'R',0) \
    X(Begin,L"确认开始录制",5,Video,VK_RETURN,0) \
    X(RateDown,L"降低帧率",5,Video,VK_LEFT,0) \
    X(RateUp,L"提高帧率",5,Video,VK_RIGHT,0) \
    X(QualityUp,L"提高清晰度",5,Video,VK_UP,0) \
    X(QualityDown,L"降低清晰度",5,Video,VK_DOWN,0) \
    X(Palette,L"打开调色盘",2,After,'K',0) \
    X(PinPalette,L"画笔或遮盖颜色",3,Pinned,'K',0) \
    X(Sample,L"从截图取色",1,Capture,'C',0) \
    X(PickCancel,L"取色时返回",1,Sampling,VK_ESCAPE,0) \
    X(PickAccept,L"取色时选中",1,Sampling,VK_RETURN,0) \
    X(PickHex,L"取色时复制 HEX",1,Sampling,'C',2) \
    X(PickRGB,L"取色时复制 RGB",1,Sampling,'C',4) \
    X(PickPoint,L"取色时复制坐标",1,Sampling,'P',2) \
    X(PickLeft,L"取色时向左微调",1,Sampling,VK_LEFT,0) \
    X(PickRight,L"取色时向右微调",1,Sampling,VK_RIGHT,0) \
    X(PickUp,L"取色时向上微调",1,Sampling,VK_UP,0) \
    X(PickDown,L"取色时向下微调",1,Sampling,VK_DOWN,0) \
    X(PinZoomIn,L"放大贴图",3,Pinned,VK_OEM_PLUS,2) \
    X(PinZoomOut,L"缩小贴图",3,Pinned,VK_OEM_MINUS,2) \
    X(PinReset,L"重置大小和透明度",3,Pinned,'0',2) \
    X(Search,L"搜索设置",0,Settings,'F',2) \
    X(Bypass,L"按住临时关闭吸附",1,Before,VK_MENU,0) \
    X(Carry,L"按住拖动选区，跳过文字",1,After,VK_SPACE,0) \
    X(SelectMore,L"按住单击扩展文字选择",1,After,VK_SHIFT,0) \
    X(BarGrab,L"按住拖动工具栏",1,After,VK_SHIFT,0) \
    X(Constrain,L"按住锁定图形比例",2,After,VK_SHIFT,0) \
    X(PinCarry,L"按住拖动贴图，跳过文字",3,Pinned,VK_SPACE,0) \
    X(PinExtend,L"按住单击扩展文字选择",3,Pinned,VK_SHIFT,0) \
    X(PinCompact,L"按住双击收起或展开",3,Pinned,VK_SHIFT,0) \
    X(FineZoom,L"按住滚轮精细缩放",3,Pinned,VK_MENU,0) \
    X(Opacity,L"按住滚轮调整透明度",3,Pinned,VK_CONTROL,0)
#define KEY_ID(id,title,tab,scope,key,mods) id,
enum Id { FDSNAP_COMMANDS(KEY_ID) Count, None=-1 };
#undef KEY_ID
struct Entry {LPCWSTR name,title;int tab,context;UINT initial,value;};
#define KEY_WIDE(str) L##str
#define KEY_ITEM(id,title,tab,scope,key,mods) {KEY_WIDE(#id),title,tab,scope,chord(key,mods),chord(key,mods)},
Entry items[]={FDSNAP_COMMANDS(KEY_ITEM)};
#undef KEY_ITEM
#undef KEY_WIDE
#undef FDSNAP_COMMANDS
static_assert(sizeof(items)/sizeof(items[0])==Count);
struct Registration {int id=0;bool active=false;} globals[Stop];
constexpr int rowsPerPage=7;
int tab=0,offset=0,target=0;
UINT heldMods=0;
WCHAR hint[160]{};
bool error=false;
const WCHAR* groups[]={L"全局",L"截图",L"标注",L"贴图",L"长截图",L"录屏"};
UINT mods(){
    if(testing)return 0;
    return (GetKeyState(VK_CONTROL)<0?MOD_CONTROL:0)|(GetKeyState(VK_SHIFT)<0?MOD_SHIFT:0)|
        (GetKeyState(VK_MENU)<0?MOD_ALT:0);
}
// A command surface must receive letter keys even with an IME selected.
// Disconnect only this HWND. Never change the system input language or
// detach the independent native EDIT used by annotations.
void commandWindow(HWND w){
    auto library=GetModuleHandleW(L"imm32.dll");
    auto associate=library?(HANDLE(WINAPI*)(HWND,HANDLE))GetProcAddress(library,"ImmAssociateContext"):nullptr;
    if(associate)associate(w,nullptr);
}
bool modifier(UINT vk){
    return vk==VK_SHIFT||vk==VK_MENU||vk==VK_CONTROL||vk==VK_LWIN||vk==VK_RWIN||
        (vk>=VK_LSHIFT&&vk<=VK_RMENU);
}
// A mouse gesture consumes one held key. Keep its domain separate from
// ordinary commands so that Shift+wheel and Shift+click can coexist.
bool gesture(int i){return i>=Bypass&&i<Count;}
int gestureGroup(int i){
    if(i==SelectMore)return Carry;
    if(i==PinExtend)return PinCarry;
    if(i==Opacity)return FineZoom;
    return i;
}
bool down(int i,WPARAM flags=0){
    auto vk=items[i].value;
    if(!vk)return false;
    return (vk==VK_SHIFT&&(flags&MK_SHIFT))||(vk==VK_CONTROL&&(flags&MK_CONTROL))||
        (!testing&&GetKeyState(int(vk))<0);
}
bool pasteChord(UINT value){
    return value==chord('V',MOD_CONTROL)||value==chord('V',MOD_CONTROL|MOD_SHIFT)||
        value==chord(VK_INSERT,MOD_SHIFT);
}
bool valid(int index,UINT value){
    if(pasteChord(value))return false;
    if(!value)return true;
    if(gesture(index))return value==VK_MENU||value==VK_CONTROL||value==VK_SHIFT||value==VK_SPACE;
    UINT key=value&255,m=value>>8;
    if(m>7||!key||modifier(key)||key<=VK_XBUTTON2||key==VK_PACKET||key==VK_PROCESSKEY)return false;
    if((m&MOD_ALT)&&(key==VK_TAB||key==VK_ESCAPE||key==VK_F4||key==VK_SPACE))return false;
    if((m&MOD_CONTROL)&&(key==VK_ESCAPE||(key==VK_DELETE&&(m&MOD_ALT))))return false;
    bool fn=key>=VK_F1&&key<=VK_F24;
    if(index==Search&&!fn&&!(m&(MOD_CONTROL|MOD_ALT)))return false;
    if(index<=Pause&&((!(m&(MOD_CONTROL|MOD_ALT))&&!fn&&key!=VK_SNAPSHOT)||key==VK_F12))return false;
    if(items[index].context==Typing&&key!=VK_RETURN&&key!=VK_ESCAPE&&!fn&&!(m&(MOD_CONTROL|MOD_ALT)))return false;
    return true;
}
int duplicate(int id,UINT value){
    if(value)for(int i=0;i<Count;i++){
        if(gesture(id)&&gesture(i)&&gestureGroup(id)!=gestureGroup(i))continue;
        if(i!=id&&value==items[i].value&&(items[i].context&items[id].context))return i;
    }
    return None;
}
int match(int context,UINT value){
    if(value)for(int i=0;i<Count;i++){
        if(i>Pause&&!gesture(i)&&(items[i].context&context)&&items[i].value==value)return i;
    }
    return None;
}
int event(int context,WPARAM vk){return match(context,chord(UINT(vk),mods()));}
void describe(UINT value,WCHAR* dst,size_t size){
    UINT key=value&255,m=value>>8;
    if(!key){StringCchCopyW(dst,size,L"未设置");return;}
    WCHAR buffer[48]{};
    LPCWSTR keyName=nullptr;
    switch(key){
    case VK_MENU:keyName=L"Alt";break;case VK_SHIFT:keyName=L"Shift";break;
    case VK_CONTROL:keyName=L"Ctrl";break;
    case VK_ESCAPE:keyName=L"Esc";break;case VK_RETURN:keyName=L"Enter";break;
    case VK_TAB:keyName=L"Tab";break;case VK_SPACE:keyName=L"空格";break;
    case VK_LEFT:keyName=L"←";break;case VK_RIGHT:keyName=L"→";break;
    case VK_UP:keyName=L"↑";break;case VK_DOWN:keyName=L"↓";break;
    case VK_APPS:keyName=L"菜单键";break;case VK_SNAPSHOT:keyName=L"PrtSc";break;
    case VK_DELETE:keyName=L"Delete";break;case VK_BACK:keyName=L"Backspace";break;
    default:
        if((key>='0'&&key<='9')||(key>='A'&&key<='Z'))buffer[0]=WCHAR(key);
        else if(key>=VK_F1&&key<=VK_F24)StringCchPrintfW(buffer,48,L"F%u",key-VK_F1+1);
        else{
            UINT sc=MapVirtualKeyW(key,MAPVK_VK_TO_VSC_EX);
            if(!sc||!GetKeyNameTextW(((sc&255)<<16)|(sc>255?1<<24:0),buffer,48))
                StringCchPrintfW(buffer,48,L"VK %02X",key);
        }
        keyName=buffer;
    }
    StringCchPrintfW(dst,size,L"%s%s%s%s",m&MOD_CONTROL?L"Ctrl + ":L"",m&MOD_ALT?L"Alt + ":L"",m&MOD_SHIFT?L"Shift + ":L"",keyName);
}
struct Label{
    WCHAR text[80]{};
    explicit Label(int i){describe(items[i].value,text,80);}
};
void menu(HMENU menu,UINT flags,UINT cmd,LPCWSTR title,int i){
    WCHAR display[150];Label k(i);
    StringCchPrintfW(display,150,L"%s%s%s",title,items[i].value?L"\t":L"",items[i].value?k.text:L"");
    AppendMenuW(menu,flags,cmd,display);
}
void read(LPCWSTR filename){
    for(int i=0;i<Count;i++){
        auto& b=items[i];
        UINT old=b.initial;
        if(i<3){
            const WCHAR* keys[]={L"key",L"pasteKey",L"toggleKey"};
            const WCHAR* modifiers[]={L"mods",L"pasteMods",L"toggleMods"};
            UINT k=GetPrivateProfileIntW(L"ui",keys[i],old&255,filename);
            UINT m=GetPrivateProfileIntW(L"ui",modifiers[i],old>>8,filename);
            old=k?chord(k,m):0;
        }
        UINT v=GetPrivateProfileIntW(L"shortcuts",b.name,old,filename);
        b.value=valid(i,v)?v:b.initial;
    }
    // An older profile can already use one of the new chords. Keep the
    // existing binding, even if it belongs to a global command.
    const int added[]={PinZoomIn,PinZoomOut,PinReset,Recall,DelayShot,Single,PinSingle,Search,NextMark,PrevMark,DeleteMark,EditMark};
    for(int i:added){
        auto& b=items[i];
        if(b.value==b.initial&&duplicate(i,b.value)!=None&&
           GetPrivateProfileIntW(L"shortcuts",b.name,-1,filename)==UINT(-1))b.value=0;
    }
}
bool write(WCHAR* dst,size_t n){
    if(FAILED(StringCchCatW(dst,n,L"[shortcuts]\r\n")))return false;
    for(auto& key:items){
        WCHAR line[80];
        StringCchPrintfW(line,80,L"%s=%u\r\n",key.name,key.value);
        if(FAILED(StringCchCatW(dst,n,line)))return false;
    }
    return true;
}
bool bind(int id,UINT value){
    return value&&!pasteChord(value)&&RegisterHotKey(host,id,(value>>8)|MOD_NOREPEAT,value&255);
}
bool start(){
    bool ok=true;
    for(int i=0;i<Stop;i++){
        auto& g=globals[i];g.id=1000+i;
        if(items[i].value){
            g.active=bind(g.id,items[i].value);ok&=g.active;
        }
    }
    hot=globals[0].active;
    for(int i=0;i<Count;i++){
        if((i<Stop&&items[i].value&&!globals[i].active)||duplicate(i,items[i].value)!=None){
            tab=items[i].tab;
            int row=0;
            for(int j=0;j<i;j++)if(items[j].tab==tab)row++;
            offset=row/rowsPerPage;ok=false;break;
        }
    }
    return ok;
}
void stop(){
    for(auto& g:globals)if(g.active){UnregisterHotKey(host,g.id);g.active=false;}
}
bool fail(LPCWSTR msg){error=true;StringCchCopyW(hint,160,msg);return false;}
bool assign(int i,UINT value){
    if(pasteChord(value))return fail(L"此组合键用于粘贴，请换一个快捷键。");
    if(!valid(i,value))return fail(gesture(i)?L"按住操作可用 Ctrl、Alt、Shift 或空格键。":i<=Pause?L"全局快捷键请用 Ctrl 或 Alt 组合键、功能键或 PrtSc，避开系统保留键。":
        L"此按键会影响文字输入或系统操作，请换一个组合键。");
    int conflict=duplicate(i,value);
    if(conflict!=None){
        auto& other=items[conflict];error=true;
        StringCchPrintfW(hint,160,L"与「%s · %s」冲突，原快捷键已保留。",groups[other.tab],other.title);return false;
    }
    auto& item=items[i];UINT old=item.value;
    auto active=i<Stop?&globals[i]:nullptr;
    if(value==old&&(!active||!value||active->active)){error=false;hint[0]=0;return true;}
    int next=active?(active->id==1000+i?1010+i:1000+i):1020;
    bool probe=value&&(i<=Pause||value>>8||((value&255)>=VK_F1&&(value&255)<=VK_F24));
    if(probe&&!testing&&!bind(next,value))return fail(L"Windows 或其他应用已占用此组合键，原快捷键已保留。");
    if(!active&&probe&&!testing)UnregisterHotKey(host,next);
    item.value=value;
    if(!remember()){
        item.value=old;if(active&&value&&!testing)UnregisterHotKey(host,next);
        return fail(L"快捷键未能保存，已保留原设置。");
    }
    if(active){
        if(active->active&&!testing)UnregisterHotKey(host,active->id);
        *active={next,value!=0};hot=globals[0].active;
    }
    error=false;StringCchPrintfW(hint,160,L"已%s「%s」的快捷键",value?L"更新":L"清除",item.title);
    return true;
}
}
