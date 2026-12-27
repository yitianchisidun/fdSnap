#pragma once
// The system dialog manager keeps keyboard routing and modal ownership.
// Native child controls expose the message and action names to assistive tools.
namespace Pref {extern Surface canvas;}
namespace Notice {
struct Template {DLGTEMPLATE dlg{};WORD menu=0,cls=0,caption=0;};
struct State {
    const WCHAR* title;
    const WCHAR* body;
    const WCHAR* action;
    bool clear,night=false;
    int dpi=96;
    Surface face;
    HFONT regular=nullptr;
    HWND yes=nullptr,no=nullptr,description=nullptr;
    ~State(){face.clear();if(regular)DeleteObject(regular);}
    int px(int n)const{return MulDiv(n,dpi,96);}
    bool prepare(HWND w){
        HWND owner=GetWindow(w,GW_OWNER);
        POINT pt{};GetCursorPos(&pt);
        HMONITOR monitor=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        if(owner&&IsWindowVisible(owner)&&owner!=screen&&owner!=host)
            monitor=MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof info};
        if(!GetMonitorInfoW(monitor,&info))return false;
        RECT area=info.rcWork;
        auto lib=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto read=lib?(DpiReader)GetProcAddress(lib,"GetDpiForMonitor"):nullptr;
        UINT dx=96,dy=96;
        if(read&&SUCCEEDED(read(monitor,0,&dx,&dy)))dpi=limit(dx,96,384);
        if(lib)FreeLibrary(lib);
        regular=CreateFontW(-px(15),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
        if(!regular)return false;
        int width=lo(px(398),wid(area)-px(24)),pad=px(23),inner=width-pad*2;
        if(inner<px(260))return false;
        HDC dc=GetDC(w);if(!dc)return false;
        auto prior=SelectObject(dc,regular);
        RECT text{0,0,inner,0};
        int lines=DrawTextW(dc,body,-1,&text,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
        SelectObject(dc,prior);ReleaseDC(w,dc);
        if(lines<1||wid(text)>inner)return false;
        int top=px(55),height=top+hi(px(32),lines+px(6))+px(76);
        if(height>hgt(area)-px(16)||!face.create(width,height))return false;
        SetWindowTextW(w,title);
        SetWindowPos(w,nullptr,area.left+(wid(area)-width)/2,area.top+(hgt(area)-height)/2,
                     width,height,SWP_NOZORDER|SWP_NOACTIVATE);
        HRGN corners=CreateRoundRectRgn(0,0,width+1,height+1,px(2*MenuStyle::radius),px(2*MenuStyle::radius));
        if(corners&&!SetWindowRgn(w,corners,FALSE))DeleteObject(corners);
        RECT rect{},parent{};
        const Surface* source=nullptr;
        if(clear&&owner&&IsWindowVisible(owner)&&GetWindowRect(owner,&parent)&&GetWindowRect(w,&rect)){
            if(owner==prefs)source=&Pref::canvas;
            if(owner==screen)source=&frame;
            for(int i=0;i<Pins::count;i++)if(owner==Pins::windows[i]){
                auto pin=(Pins::Pin*)GetWindowLongPtrW(owner,GWLP_USERDATA);
                if(pin)source=&pin->image;
            }
        }
        if(!Popup::backdrop(face,clear,night,source,parent,{rect.left,rect.top},dpi)){
            night=false;Popup::background(face,0,height,clear);
        }
        typeLayer.add({pad,px(15),width-pad,px(46)},title,px(19),MenuStyle::text(night),true);
        typeLayer.flush(face.dc,face.bounds());
        description=CreateWindowW(L"STATIC",body,WS_CHILD|WS_VISIBLE|SS_OWNERDRAW,pad,top,inner,lines+px(6),
                                  w,(HMENU)100,instance,nullptr);
        auto button=[&](int id,int right,LPCWSTR caption){
            return CreateWindowW(L"BUTTON",caption,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
                right-px(106),height-px(59),px(106),px(40),w,(HMENU)(INT_PTR)id,instance,nullptr);
        };
        if(action)no=button(IDCANCEL,width-pad-px(114),L"取消");
        yes=button(IDOK,width-pad,action?action:L"知道了");
        if(!description||!yes||(action&&!no))return false;
        HWND children[]={description,yes,no};for(HWND control:children)if(control)SendMessageW(control,WM_SETFONT,(WPARAM)regular,FALSE);
        SendMessageW(w,DM_SETDEFID,action?IDCANCEL:IDOK,0);
        return true;
    }
    void draw(DRAWITEMSTRUCT& item){
        RECT rr{};GetWindowRect(item.hwndItem,&rr);MapWindowPoints(nullptr,GetParent(item.hwndItem),(POINT*)&rr,2);
        Surface tile;
        if(!tile.take(face,rr))return;
        RECT box=tile.bounds();
        bool primary=item.CtlID==IDOK,down=(item.itemState&ODS_SELECTED)!=0;
        bool label=item.hwndItem==description;
        int d=px(down?5:3);
        if(!label){
            float k=dpi/96.f;
            if(!primary&&down){
                MenuStyle::highlight(tile.dc,tile.w*.5f,tile.h*.5f,tile.w-2*d,tile.h-2*d,16*k,k,clear,night,.9f);
            }else if(!clear||!Liquid::lens(tile.dc,tile.w*.5f,tile.h*.5f,tile.w-2*d,tile.h-2*d,16*k,k,
                                    primary?Liquid::Primary:night?Liquid::Dark:Liquid::Key,down?1.f:0.f)){
                Graphics g(tile.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
                SolidBrush b(primary?Theme::paint(Theme::primary(0x272d37)):Theme::paint(MenuStyle::selection()));
                GraphicsPath p;int h=tile.h-2*d;
                p.AddArc(d,d,h,h,90,180);p.AddArc(tile.w-d-h,d,h,h,-90,180);p.CloseFigure();
                g.FillPath(&b,&p);
            }
        }
        if(primary&&clear&&down){
            Liquid::Flow flow;flow.follow(tile.w*.5f,tile.h*.5f,tile.w-px(10),tile.h-px(10),dpi/96.f,.64f);
            flow.apply(tile.dc);
        }
        U ink=MenuStyle::text(night);
        if(label&&lstrlenW(body)*px(16)>tile.w){
            if(!typeLayer.paragraph(tile,box,body,px(15),ink)){
                auto old=SelectObject(tile.dc,regular);SetBkMode(tile.dc,TRANSPARENT);
                SetTextColor(tile.dc,Theme::brush(ink));
                DrawTextW(tile.dc,body,-1,&box,DT_NOPREFIX|DT_WORDBREAK);
                SelectObject(tile.dc,old);
            }
        }else{
            typeLayer.add(box,label?body:primary?(action?action:L"知道了"):L"取消",px(15),
                          primary?0xffffff:ink,false,label?DT_LEFT:DT_CENTER);
            typeLayer.flush(tile.dc,box);
        }
        if(!label&&(item.itemState&ODS_FOCUS)&&!(item.itemState&ODS_NOFOCUSRECT)){
            Graphics g(tile.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            // Keep keyboard focus inside the pill at every DPI and pressure.
            // A fixed outer stroke leaves a light moat when the button shrinks.
            float k=dpi/96.f,inset=d+2.8f*k,r=tile.h-2*inset;
            Pen ring(Theme::paint(primary?0xffffff:MenuStyle::text(night),primary?136:155),1.4f*k);
            GraphicsPath path;
            path.AddArc(inset,inset,r,r,90,180);path.AddArc(tile.w-inset-r,inset,r,r,-90,180);path.CloseFigure();
            g.DrawPath(&ring,&path);
        }
        BitBlt(item.hDC,0,0,tile.w,tile.h,tile.dc,0,0,SRCCOPY);tile.clear();
    }
};
INT_PTR CALLBACK handle(HWND w,UINT message,WPARAM wp,LPARAM lp){
    auto state=(State*)GetWindowLongPtrW(w,DWLP_USER);
    if(message==WM_INITDIALOG){
        state=(State*)lp;SetWindowLongPtrW(w,DWLP_USER,lp);
        if(!state->prepare(w)){EndDialog(w,-1);return TRUE;}
        if(!testing){
            SendMessageW(w,WM_CHANGEUISTATE,MAKEWPARAM(UIS_INITIALIZE,0),0);
            SetFocus(state->no?state->no:state->yes);
        }
        return FALSE;
    }
    if(!state)return FALSE;
    if(message==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){
        EndDialog(w,LOWORD(wp));return TRUE;
    }
    if(message==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
    if(message==WM_ERASEBKGND)return TRUE;
    if(message==WM_DRAWITEM&&lp){
        state->draw(*(DRAWITEMSTRUCT*)lp);SetWindowLongPtrW(w,DWLP_MSGRESULT,TRUE);return TRUE;
    }
    if(message==WM_PAINT||message==WM_PRINTCLIENT){
        PAINTSTRUCT ps{};auto dc=message==WM_PAINT?BeginPaint(w,&ps):(HDC)wp;
        auto& face=state->face;BitBlt(dc,0,0,face.w,face.h,face.dc,0,0,SRCCOPY);
        if(message==WM_PAINT)EndPaint(w,&ps);
        return TRUE;
    }
    return FALSE;
}
int show(HWND owner,LPCWSTR title,LPCWSTR body,LPCWSTR action=nullptr){
    if(testing)return IDCANCEL;
    if(!MenuStyle::needsSystemUI()){
        State state{title,body,action,glass&&MenuStyle::available()};
        alignas(4) Template layout{};layout.dlg.style=WS_POPUP|WS_CLIPCHILDREN|DS_NOIDLEMSG;
        auto result=DialogBoxIndirectParamW(instance,&layout.dlg,owner,handle,(LPARAM)&state);
        if(result==IDOK||result==IDCANCEL)return int(result);
    }
    return MessageBoxW(owner,body,title,MB_ICONINFORMATION|(action?MB_OKCANCEL|MB_DEFBUTTON2:MB_OK));
}
}
void say(HWND w,const WCHAR* body){Notice::show(w,L"fdSnap",body);}
