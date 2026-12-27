#pragma once
// The system dialog manager keeps keyboard routing and modal ownership.
// Native child controls expose the message and action names to assistive tools.
namespace Pref {extern Surface canvas;extern int dpi;}
namespace Notice {
constexpr UINT reflow=WM_APP+0x54;
HWND attached=nullptr;
RECT card{};
bool waiting=false;
void follow(HWND w){
    if(w==prefs&&attached&&!waiting)waiting=PostMessageW(attached,reflow,0,0)!=FALSE;
}
RECT centered(RECT work,RECT anchor,int width,int height){
    const int x=limit(anchor.left+(wid(anchor)-width)/2,work.left,work.right-width);
    const int y=limit(anchor.top+(hgt(anchor)-height)/2,work.top,work.bottom-height);
    return {x,y,x+width,y+height};
}
// Draw only on the owner's front DC. Keep its cached pixels free of
// dimming, including after overlapping invalidations or a DPI change.
void shade(HDC dc,RECT page,RECT box,int dpi){
    Graphics g(dc);
    SolidBrush dim(Color(34,17,20,27));g.FillRectangle(&dim,0,0,wid(page),hgt(page));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    float k=dpi/96.f;
    for(int i=6;i>=1;i--){
        float spread=k*(i*1.8f-1),d=2*(k*MenuStyle::radius+spread);
        float l=box.left-spread,t=box.top-spread+3*k;
        float r=box.right+spread,b=box.bottom+spread+3*k;
        GraphicsPath path;
        path.AddArc(l,t,d,d,180,90);path.AddArc(r-d,t,d,d,270,90);
        path.AddArc(r-d,b-d,d,d,0,90);path.AddArc(l,b-d,d,d,90,90);path.CloseFigure();
        SolidBrush soft(Color(2+(6-i)*2,14,16,22));g.FillPath(&soft,&path);
    }
}
// A window region can reject pixels but cannot express partial coverage.
// Supersample only the narrow boundary and precompose those pixels against
// the very same dimmed page and shadow the owner draws. Never rescale text.
int coverage(int x,int y,float radius){
    float dx=radius-x,dy=radius-y,rr=radius*radius;
    if(dx<=0||dy<=0||dx*dx+dy*dy<=rr)return 256;
    if(dx>=1&&dy>=1&&(dx-1)*(dx-1)+(dy-1)*(dy-1)>=rr)return 0;
    int hits=0;
    for(int j=0;j<16;j++){
        float v=dy-(j+.5f)/16;
        for(int i=0;i<16;i++){
            float u=dx-(i+.5f)/16;
            hits+=u*u+v*v<=rr;
        }
    }
    return hits;
}
HRGN smoothCorners(Surface& face,Surface& page,RECT box,int dpi){
    float radius=MenuStyle::radius*dpi/96.f;
    int n=int(ceilf(radius)),w=face.w,h=face.h;
    if(!page.dc||box.left<0||box.top<0||box.right>page.w||box.bottom>page.h||
       wid(box)!=w||hgt(box)!=h||n<1||n*2>=lo(w,h))return nullptr;
    Surface tile;
    if(!tile.create(n,n))return nullptr;
    auto region=CreateRectRgn(0,0,w,h),cut=CreateRectRgn(0,0,0,0);
    bool ok=region&&cut;
    for(int corner=0;corner<4&&ok;corner++){
        bool right=corner&1,bottom=corner&2;
        int left=right?w-n:0,top=bottom?h-n:0;
        if(!BitBlt(tile.dc,0,0,n,n,page.dc,box.left+left,box.top+top,SRCCOPY)){ok=false;break;}
        shade(tile.dc,tile.bounds(),{-left,-top,w-left,h-top},dpi);
        GdiFlush();
        for(int y=0;y<n&&ok;y++){
            int row=bottom?n-1-y:y,skip=0;
            for(int x=0;x<n;x++){
                int weight=coverage(x,y,radius);
                if(weight==256)break;
                if(!weight){skip++;continue;}
                int col=right?n-1-x:x;
                auto& pixel=face.pixels[(row+top)*w+left+col];
                pixel=blend(tile.pixels[row*n+col],pixel,weight);
            }
            if(skip){
                int a=right?w-skip:0,b=top+row;
                ok=SetRectRgn(cut,a,b,a+skip,b+1)&&CombineRgn(region,region,cut,RGN_DIFF)!=ERROR;
            }
        }
    }
    tile.clear();
    if(cut)DeleteObject(cut);
    if(!ok&&region){DeleteObject(region);region=nullptr;}
    return region;
}
struct Template {DLGTEMPLATE dlg{};WORD menu=0,cls=0,caption=0;};
struct State {
    const WCHAR* title;
    const WCHAR* body;
    const WCHAR* action;
    bool clear,update=false,night=false;
    bool layingOut=false;
    int dpi=96;
    Surface face;
    HFONT regular=nullptr;
    HWND yes=nullptr,no=nullptr,description=nullptr;
    ~State(){face.clear();if(regular)DeleteObject(regular);}
    int px(int n)const{return MulDiv(n,dpi,96);}
    bool layout(HWND w){
        HWND owner=GetWindow(w,GW_OWNER);
        RECT parent{};
        bool anchored=owner&&owner==prefs&&IsWindowVisible(owner)&&!IsIconic(owner)&&
                      GetClientRect(owner,&parent)&&!IsRectEmpty(&parent);
        if(anchored)MapWindowPoints(owner,nullptr,(POINT*)&parent,2);
        POINT pt{};GetCursorPos(&pt);
        HMONITOR monitor=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        if(owner&&IsWindowVisible(owner)&&!IsIconic(owner)&&owner!=screen&&owner!=host)
            monitor=MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof info};
        if(!GetMonitorInfoW(monitor,&info))return false;
        RECT area=info.rcWork;
        // Preferences can be fitted to a small work area below the raw
        // monitor DPI. Use its effective scale so both sets of text match.
        dpi=anchored?Pref::dpi:Popup::dpiAt({area.left+1,area.top+1},w);
        HFONT next=CreateFontW(-px(update?14:15),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
        if(!next)return false;
        HFONT priorFont=regular;regular=next;
        HWND priorControls[]={description,yes,no};for(auto control:priorControls)if(control)SendMessageW(control,WM_SETFONT,(WPARAM)regular,FALSE);
        if(priorFont)DeleteObject(priorFont);
        int width=lo(px(update?348:398),wid(area)-px(24)),pad=px(update?21:23),inner=width-pad*2;
        if(inner<px(260))return false;
        HDC dc=GetDC(w);if(!dc)return false;
        auto prior=SelectObject(dc,regular);
        RECT text{0,0,inner,0};
        int lines=DrawTextW(dc,body,-1,&text,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
        SelectObject(dc,prior);ReleaseDC(w,dc);
        if(lines<1||wid(text)>inner)return false;
        int top=px(update?62:55),height=top+hi(px(update?26:32),lines+px(6))+px(update?70:76);
        if(height>hgt(area)-px(16)||!face.create(width,height))return false;
        SetWindowTextW(w,title);
        RECT placement=centered(area,anchored?parent:area,width,height);
        if(!SetWindowPos(w,nullptr,placement.left,placement.top,width,height,SWP_NOZORDER|SWP_NOACTIVATE))return false;
        RECT rect{};
        const Surface* source=nullptr;
        if(clear&&owner&&IsWindowVisible(owner)&&(anchored||GetWindowRect(owner,&parent))&&GetWindowRect(w,&rect)){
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
        RECT local=placement;OffsetRect(&local,-parent.left,-parent.top);
        HRGN corners=anchored?smoothCorners(face,Pref::canvas,local,dpi):nullptr;
        if(!corners)corners=CreateRoundRectRgn(0,0,width+1,height+1,px(2*MenuStyle::radius),px(2*MenuStyle::radius));
        if(corners&&!SetWindowRgn(w,corners,FALSE))DeleteObject(corners);
        int headingLeft=pad;
        if(update){
            int size=px(32);
            auto logo=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_DEFAULTCOLOR);
            if(logo){
                DrawIconEx(face.dc,pad,px(19),logo,size,size,0,nullptr,DI_NORMAL);
                DestroyIcon(logo);headingLeft+=size+px(11);
            }
        }
        typeLayer.add({headingLeft,px(update?17:15),width-pad,px(update?53:46)},title,px(update?18:19),MenuStyle::text(night),true);
        typeLayer.flush(face.dc,face.bounds());
        auto child=[&](HWND& control,LPCWSTR cls,LPCWSTR caption,int id,DWORD style,int left,int y,int cx,int cy){
            if(!control)control=CreateWindowW(cls,caption,WS_CHILD|WS_VISIBLE|style,left,y,cx,cy,w,(HMENU)(INT_PTR)id,instance,nullptr);
            else SetWindowPos(control,nullptr,left,y,cx,cy,SWP_NOZORDER|SWP_NOACTIVATE);
            if(control)SendMessageW(control,WM_SETFONT,(WPARAM)regular,FALSE);
        };
        child(description,L"STATIC",body,100,SS_OWNERDRAW,pad,top,inner,lines+px(6));
        int gap=px(update?6:8),buttonW=update?(inner-gap)/2:px(106),right=width-pad;
        auto button=[&](HWND& target,int id,int edge,LPCWSTR caption){
            child(target,L"BUTTON",caption,id,WS_TABSTOP|BS_OWNERDRAW,edge-buttonW,height-px(update?56:59),buttonW,px(40));
        };
        if(action)button(no,IDCANCEL,right-buttonW-gap,L"取消");
        button(yes,IDOK,right,action?action:L"知道了");
        if(!description||!yes||(action&&!no))return false;
        SendMessageW(w,DM_SETDEFID,action?IDCANCEL:IDOK,0);
        if(anchored){
            attached=w;card=local;
            InvalidateRect(owner,nullptr,FALSE);
        }
        RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
        return true;
    }
    bool prepare(HWND w){
        if(layingOut)return true;
        layingOut=true;bool ok=layout(w);layingOut=false;return ok;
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
            if(!primary&&(down||update)){
                MenuStyle::highlight(tile.dc,tile.w*.5f,tile.h*.5f,tile.w-2*d,tile.h-2*d,16*k,k,clear,night,down?.9f:0.f);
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
        U ink=label&&update?MenuStyle::muted(night):MenuStyle::text(night);
        int size=px(update?14:15);
        if(label&&(wcschr(body,L'\n')||lstrlenW(body)*size>tile.w)){
            if(!typeLayer.paragraph(tile,box,body,size,ink)){
                auto old=SelectObject(tile.dc,regular);SetBkMode(tile.dc,TRANSPARENT);
                SetTextColor(tile.dc,Theme::brush(ink));
                DrawTextW(tile.dc,body,-1,&box,DT_NOPREFIX|DT_WORDBREAK);
                SelectObject(tile.dc,old);
            }
        }else{
            typeLayer.add(box,label?body:primary?(action?action:L"知道了"):L"取消",size,
                          primary?0xffffff:ink,false,label?DT_LEFT:DT_CENTER);
            typeLayer.flush(tile.dc,box);
        }
        if(!label&&(item.itemState&ODS_FOCUS)&&!(item.itemState&ODS_NOFOCUSRECT)){
            Graphics g(tile.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            // Keyboard users get a short mark below the label. A second
            // contour looked like an unpainted seam against the dark fill.
            float k=dpi/96.f,cx=.5f*tile.w,y=tile.h-d-3.3f*k;
            Pen cue(Theme::paint(primary?0xffffff:MenuStyle::text(night),200),1.7f*k);
            cue.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawLine(&cue,cx-10*k,y,cx+10*k,y);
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
            // Opening via a shortcut does not mean the user navigated the
            // dialog with Tab. Honor always-visible system keyboard cues.
            BOOL always=TRUE;
            SystemParametersInfoW(SPI_GETKEYBOARDCUES,0,&always,0);
            SendMessageW(w,WM_CHANGEUISTATE,MAKEWPARAM(always?UIS_CLEAR:UIS_SET,UISF_HIDEFOCUS),0);
            SetFocus(state->no?state->no:state->yes);
        }
        return FALSE;
    }
    if(!state)return FALSE;
    if(message==WM_DESTROY&&w==attached){
        attached=nullptr;waiting=false;
        if(prefs)InvalidateRect(prefs,nullptr,FALSE);
    }
    if(message==reflow||message==WM_DPICHANGED){
        if(state->layingOut)return TRUE;
        waiting=false;
        if(!state->prepare(w))EndDialog(w,IDCANCEL);
        return TRUE;
    }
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
int show(HWND owner,LPCWSTR title,LPCWSTR body,LPCWSTR action=nullptr,bool update=false){
    if(testing)return IDCANCEL;
    if(!MenuStyle::needsSystemUI()){
        State state{title,body,action,glass&&MenuStyle::available(),update};
        alignas(4) Template layout{};layout.dlg.style=WS_POPUP|WS_CLIPCHILDREN|DS_NOIDLEMSG;
        auto result=DialogBoxIndirectParamW(instance,&layout.dlg,owner,handle,(LPARAM)&state);
        if(result==IDOK||result==IDCANCEL)return int(result);
    }
    return MessageBoxW(owner,body,title,MB_ICONINFORMATION|(action?MB_OKCANCEL|MB_DEFBUTTON2:MB_OK));
}
}
void say(HWND w,const WCHAR* body){Notice::show(w,L"fdSnap",body);}
