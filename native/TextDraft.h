#pragma once
// A native edit control owns the text store, undo and IME. The parent owns
// every visible pixel and all hit testing, including the floating controls.
namespace Marks {U textColor();}
namespace Draft {
WNDPROC original=nullptr;
IDWriteTextLayout* layout=nullptr;
RECT outline{};
WCHAR text[2048]{};
int size=0,ink=-1,anchor=0;
bool selecting=false,moving=false,composing=false,overflow=false,updating=false;
POINT grab{},caretAt{};
int caretHeight=0;
void placeIME(){
    if(!editor||testing||GetFocus()!=editor)return;
    const auto lib=GetModuleHandleW(L"imm32.dll");
    if(!lib)return;
    auto get=(decltype(&ImmGetContext))GetProcAddress(lib,"ImmGetContext");
    auto release=(decltype(&ImmReleaseContext))GetProcAddress(lib,"ImmReleaseContext");
    auto candidate=(decltype(&ImmSetCandidateWindow))GetProcAddress(lib,"ImmSetCandidateWindow");
    auto compose=(decltype(&ImmSetCompositionWindow))GetProcAddress(lib,"ImmSetCompositionWindow");
    if(!get||!release||!candidate||!compose)return;
    auto ctx=get(editor);if(!ctx)return;
    POINT at=caretAt;MapWindowPoints(screen,editor,&at,1);
    CANDIDATEFORM options{};options.dwStyle=CFS_EXCLUDE;options.ptCurrentPos=at;
    options.rcArea={at.x,at.y,at.x+2,at.y+caretHeight+2};
    COMPOSITIONFORM textPlace{};textPlace.dwStyle=CFS_FORCE_POSITION;textPlace.ptCurrentPos=at;
    compose(ctx,&textPlace);candidate(ctx,&options);
    release(editor,ctx);
}
void invalidate(){
    if(!IsRectEmpty(&outline))redrawPart(outline);
}
void release(){
    if(layout)layout->Release();
    layout=nullptr;
    draftImage.clear();draftRect={};
}
void refreshGlass(RECT old){
    auto refresh=[&](Surface& s,RECT r,bool& dark,bool menu){
        RECT tmp{};
        InflateRect(&r,16,16);
        if(!IntersectRect(&tmp,&r,&old)&&!IntersectRect(&tmp,&r,&draftRect))return;
        InflateRect(&r,-16,-16);
        material(s,r,dark,menu);redrawPart(r);
    };
    if(strip.dc)refresh(strip,bar,night,false);
    if(panel.dc)refresh(panel,pane,panelNight,true);
}
void discard(){
    invalidate();
    RECT old=draftRect;
    HWND w=editor;editor=nullptr;
    if(w)DestroyWindow(w);
    release();SecureZeroMemory(text,sizeof text);outline={};
    size=0;ink=-1;selecting=moving=composing=overflow=false;
    refreshGlass(old);
}
int hit(POINT pt){
    if(!layout)return 0;
    BOOL trailing=FALSE,inside=FALSE;DWRITE_HIT_TEST_METRICS metric{};
    if(FAILED(layout->HitTestPoint(float(pt.x-draftRect.left),float(pt.y-draftRect.top),&trailing,&inside,&metric)))return 0;
    return int(metric.textPosition+(trailing?metric.length:0));
}
void update(bool force=false){
    if(!editor||updating)return;
    invalidate();
    WCHAR input[2048]{};
    GetWindowTextW(editor,input,2048);
    if(!force&&layout&&size==txtSize&&ink==Marks::ink&&!wcscmp(text,input))return;
    updating=true;
    RECT old=draftRect;release();
    StringCchCopyW(text,2048,input);size=txtSize;ink=Marks::ink;
    int pad=hi(4,toolPx(5)),limitW=wid(region),limitH=hgt(region);
    int maxW=lo(limitW,hi(region.right-textPos.x,toolPx(260)));
    IDWriteTextFormat* face=nullptr;
    if(typeLayer.prepare()&&SUCCEEDED(typeLayer.writer->CreateTextFormat(L"Microsoft YaHei UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"zh-CN",&face))){
        typeLayer.writer->CreateTextLayout(text,lstrlenW(text),face,float(maxW),float(limitH),&layout);
        face->Release();
    }
    DWRITE_TEXT_METRICS metrics{};
    bool valid=layout&&SUCCEEDED(layout->GetMetrics(&metrics));
    int width=lo(maxW,hi(toolPx(96),int(ceilf(metrics.widthIncludingTrailingWhitespace))+hi(3,size/4)));
    int height=lo(limitH,hi(size+2,int(ceilf(metrics.height))));
    int x=limit(textPos.x,region.left,region.right-width);
    int y=limit(textPos.y,region.top,region.bottom-height);
    draftRect={x,y,x+width,y+height};
    outline=draftRect;InflateRect(&outline,pad,pad);
    overflow=!valid||metrics.height>limitH+.5f||metrics.width>maxW+.5f;
    if(int64_t(width)*height>8388608||!draftImage.take(frame,draftRect)||
       (*text&&(!valid||!typeLayer.paragraph(draftImage,draftImage.bounds(),text,size,Marks::textColor(),layout)))){
        overflow=true;draftImage.clear();
    }
    GdiFlush();refreshGlass(old);invalidate();updating=false;
}
void draw(HDC dc,RECT dirty){
    RECT clip{};
    if(!editor||!IntersectRect(&clip,&dirty,&outline))return;
    if(draftImage.dc)BitBlt(dc,draftRect.left,draftRect.top,draftImage.w,draftImage.h,draftImage.dc,0,0,SRCCOPY);
    Graphics g(dc);
    int x=draftRect.left,y=draftRect.top;
    Pen white(Color(154,255,255,255),2.f);
    Pen edge(overflow?Color(240,201,53,43):Color(147,55,65,78),1.f);
    edge.SetDashStyle(DashStyleDash);
    Rect box(outline.left,outline.top,wid(outline)-1,hgt(outline)-1);
    g.DrawRectangle(&white,box);g.DrawRectangle(&edge,box);
    if(!layout)return;
    DWORD a=0,b=0;
    SendMessageW(editor,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
    if(a!=b){
        DWRITE_HIT_TEST_METRICS ranges[128]{};UINT32 n=0;
        layout->HitTestTextRange(a,b-a,float(x),float(y),ranges,128,&n);
        SolidBrush tint(Color(69,54,128,245));
        for(unsigned i=0;i<n&&i<128;i++){
            auto& r=ranges[i];if(r.top>=draftRect.bottom)break;
            g.FillRectangle(&tint,r.left,r.top,r.width,Liquid::lesser(r.height,draftRect.bottom-r.top));
        }
    }else{
        FLOAT u=0,v=0;DWRITE_HIT_TEST_METRICS pos{};
        layout->HitTestTextPosition(a,FALSE,&u,&v,&pos);
        int cx=limit(x+int(roundf(u)),x,draftRect.right-1);
        int top=limit(y+int(roundf(v)),y,draftRect.bottom-1);
        int bottom=lo(draftRect.bottom,top+hi(size,int(pos.height)-2));
        Pen caret(Color(255,37,103,210),float(hi(1,toolPx(1))));
        g.DrawLine(&white,cx,top,cx,bottom);g.DrawLine(&caret,cx,top,cx,bottom);
        if(!testing&&GetFocus()==editor){
            bool moved=caretAt.x!=cx||caretAt.y!=top||caretHeight!=bottom-top;
            caretAt={cx,top};caretHeight=bottom-top;
            SetCaretPos(cx-textPos.x,top-textPos.y);
            if(moved)placeIME();
        }
    }
}
bool contains(POINT p){
    if(!editor||IsRectEmpty(&outline))return false;
    // The dashed stroke is centered on the perimeter. Allow near misses on its outside.
    RECT zone=outline;
    int slop=hi(4,toolPx(5));
    InflateRect(&zone,slop,slop);
    return PtInRect(&zone,p);
}
bool start(POINT p){
    if(!contains(p))return false;
    SetFocus(editor);
    if(PtInRect(&draftRect,p)){
        anchor=hit(p);selecting=true;
        SendMessageW(editor,EM_SETSEL,anchor,anchor);
    }else{
        moving=true;grab={p.x-draftRect.left,p.y-draftRect.top};
    }
    SetCapture(screen);invalidate();return true;
}
void track(POINT p,bool up){
    if(moving){
        textPos={limit(p.x-grab.x,region.left,region.right-1),limit(p.y-grab.y,region.top,region.bottom-1)};
        SetWindowPos(editor,nullptr,textPos.x,textPos.y,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);
        update(true);
    }else if(selecting){
        SendMessageW(editor,EM_SETSEL,anchor,hit(p));invalidate();
    }
    if(up){moving=selecting=false;if(GetCapture()==screen)ReleaseCapture();}
}
}
namespace Marks {
U textColor(){
    return typing>=0&&detachedColor&&!Ink::dialog?items[typing].color:Ink::current();
}
bool writeText(){
    int id=typing<0?count:typing;
    if(id>=capacity||Draft::overflow||!draftImage.dc)return false;
    Object o;o.kind=Caption;o.color=textColor();o.size=txtSize;
    o.a={draftRect.left,draftRect.top};o.b={draftRect.right,draftRect.bottom};o.clip=region;
    o.data.ptr=new Payload;
    size_t bytes=(lstrlenW(Draft::text)+1)*sizeof(WCHAR);
    o.data.ptr->text=(WCHAR*)HeapAlloc(GetProcessHeap(),0,bytes);
    if(!o.data.ptr->text)return false;
    CopyMemory(o.data.ptr->text,Draft::text,bytes);
    if(typing>=0&&same(o,items[id])&&!wcscmp(o.data.ptr->text,items[id].data.ptr->text))
        return compose(items[id].damage());
    return commit(id,o);
}
}
bool commitText(bool accept){
    if(!editor)return true;
    if(accept)Draft::update();
    int id=Marks::typing;
    bool ok=true;
    if(accept&&*Draft::text)ok=Marks::writeText();
    else if(id>=0)ok=accept?Marks::commit(id,{}):Marks::compose(Marks::items[id].damage());
    if(!ok){
        if(!testing)say(screen,L"文字超出选区或无法绘制，请减小字号或缩短内容后重试。");
        SetFocus(editor);return false;
    }
    if(id>=0){
        if(!accept){txtSize=Marks::priorFont;markInk=Marks::priorInk;}
        Marks::typing=-1;Marks::detachedColor=false;
    }
    Draft::discard();Marks::refresh();SetFocus(screen);InvalidateRect(screen,nullptr,FALSE);
    return true;
}
LRESULT CALLBACK inputProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_MOUSEWHEEL)return SendMessageW(screen,msg,wp,lp);
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){ValidateRect(w,nullptr);return 0;}
    if(msg==WM_IME_REQUEST&&wp==IMR_QUERYCHARPOSITION&&lp){
        auto position=(IMECHARPOSITION*)lp;
        if(position->dwSize>=sizeof(*position)){
            position->pt=Draft::caretAt;
            ClientToScreen(screen,&position->pt);
            position->cLineHeight=hi(1,Draft::caretHeight);
            position->rcDocument=region;
            MapWindowPoints(screen,nullptr,(POINT*)&position->rcDocument,2);return TRUE;
        }
    }
    if(msg==WM_IME_STARTCOMPOSITION){Draft::composing=true;Draft::placeIME();}
    if(msg==WM_IME_ENDCOMPOSITION)Draft::composing=false;
    if((msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN)&&!Draft::composing){
        int id=Keys::event(Keys::Typing,wp);
        if(barMoving||sliding||held>=0||hotChoice){
            if(id==Keys::CancelText)SendMessageW(screen,WM_CANCELMODE,0,0);
            return 0;
        }
        if(dragKind==2&&(id==Keys::Finish||id==Keys::CancelText))return 0;
        if(id==Keys::Finish||id==Keys::CancelText){commitText(id==Keys::Finish);return 0;}
        if(id==Keys::NewLine||id==Keys::ExtraLine){SendMessageW(w,EM_REPLACESEL,TRUE,(LPARAM)L"\r\n");return 0;}
    }
    // The native multiline EDIT does not consistently implement Select All.
    // Preserve the usual text shortcut without triggering screen selection.
    if(msg==WM_CHAR&&!Draft::composing&&wp==1){
        if(Keys::match(Keys::Typing,Keys::chord('A',MOD_CONTROL))==Keys::None)SendMessageW(w,EM_SETSEL,0,-1);
        return 0;
    }
    if(msg==WM_CHAR&&!Draft::composing&&(wp==VK_RETURN||wp==VK_ESCAPE))return 0;
    LRESULT result=CallWindowProcW(Draft::original,w,msg,wp,lp);
    if(w==editor){
        if(msg==WM_SETFOCUS)HideCaret(w);
        if(msg==WM_IME_STARTCOMPOSITION||msg==WM_IME_COMPOSITION)Draft::placeIME();
        if(msg==WM_KEYDOWN||msg==WM_CHAR||msg==EM_SETSEL||msg==WM_SETFOCUS||
            msg==WM_IME_COMPOSITION||msg==WM_IME_ENDCOMPOSITION||msg==WM_SETTEXT||
            msg==WM_PASTE||msg==WM_CUT||msg==WM_UNDO||msg==EM_REPLACESEL)Draft::update();
    }
    return result;
}
void addText(POINT p){
    textPos=p;
    // Keep native keyboard, text services and Unicode editing. An empty
    // child region leaves the entire drawing surface to the parent.
    editor=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_MULTILINE|ES_WANTRETURN|ES_AUTOVSCROLL|ES_AUTOHSCROLL,
                           p.x,p.y,1,1,screen,nullptr,instance,nullptr);
    HRGN empty=CreateRectRgn(0,0,0,0);
    if(!editor||!empty||!SetWindowRgn(editor,empty,FALSE)){
        if(empty)DeleteObject(empty);
        if(editor)DestroyWindow(editor);editor=nullptr;
        say(screen,L"文字输入框创建失败，请重试。");return;
    }
    SendMessageW(editor,EM_SETLIMITTEXT,2047,0);
    Draft::original=(WNDPROC)SetWindowLongPtrW(editor,GWLP_WNDPROC,(LONG_PTR)inputProc);
    ShowWindow(editor,SW_SHOWNOACTIVATE);SetFocus(editor);Draft::update();
}
namespace Marks {
void reopen(int id,const POINT* at){
    if(id<0||editor||items[id].kind!=Caption)return;
    auto& o=items[id];
    if(!compose(o.damage(),id,{})){warn();return;}
    clearFocus();typing=id;priorFont=txtSize;priorInk=markInk;detachedColor=true;
    txtSize=o.size;
    for(int i=0;i<6;i++)if(palette[i]==o.color){markInk=i;detachedColor=false;break;}
    if(tool!=TextTool){hidePanel();tool=TextTool;}
    if(!panel.dc)showPanel();
    addText(o.a);
    if(!editor){
        compose(o.damage());typing=-1;detachedColor=false;txtSize=priorFont;markInk=priorInk;return;
    }
    SetWindowTextW(editor,o.data.ptr->text);
    Draft::update(true);
    int pos=at?Draft::hit(*at):GetWindowTextLengthW(editor);
    SendMessageW(editor,EM_SETSEL,pos,pos);
    if(panel.dc)avoidPanel(o,false);
    InvalidateRect(screen,nullptr,FALSE);
}
}
