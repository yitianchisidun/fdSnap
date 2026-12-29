#pragma once
// Included in Stitch. Preview and export use the same row coordinates.
// Never sample a second desktop image to construct the preview.
HWND overview=nullptr;
RECT monitor{},stripBox{};
bool expanded=false,resumeAfter=false,writing=false;
int imageWidth(){return horizontal?buffer.h:buffer.w;}
int imageHeight(){return horizontal?buffer.w:buffer.h;}
U sampleAt(int x,int y){
    int row=horizontal?x:y;
    return buffer.data[(reverse?buffer.h-1-row:row)*buffer.w+(horizontal?y:x)];
}
RECT fitPreview(RECT area){
    double ratio=fmin(double(wid(area))/imageWidth(),double(hgt(area))/imageHeight());
    int w=hi(1,int(imageWidth()*ratio+.5)),h=hi(1,int(imageHeight()*ratio+.5));
    int x=area.left+(wid(area)-w)/2,y=area.top+(hgt(area)-h)/2;
    return {x,y,x+w,y+h};
}
bool outsideSource(RECT candidate){
    RECT r;
    return candidate.left>=monitor.left&&candidate.top>=monitor.top&&
        candidate.right<=monitor.right&&candidate.bottom<=monitor.bottom&&
        !IntersectRect(&r,&source,&candidate)&&!IntersectRect(&r,&stripBox,&candidate);
}
RECT overviewBox(){
    int gap=px(10),pad=px(8);
    if(expanded){
        RECT area=monitor;InflateRect(&area,-gap-pad,-gap-pad);
        RECT overlap{};
        if(!IntersectRect(&overlap,&area,&stripBox)){
            RECT box=fitPreview(area);InflateRect(&box,pad,pad);return box;
        }
        int clear=gap+pad;
        RECT spaces[]={{area.left,area.top,area.right,stripBox.top-clear},
            {area.left,stripBox.bottom+clear,area.right,area.bottom},
            {area.left,area.top,stripBox.left-clear,area.bottom},
            {stripBox.right+clear,area.top,area.right,area.bottom}};
        RECT box{};long long best=0;
        for(auto space:spaces){
            if(wid(space)<1||hgt(space)<1)continue;
            RECT candidate=fitPreview(space);
            long long pixels=1LL*wid(candidate)*hgt(candidate);
            if(pixels>best){box=candidate;best=pixels;}
        }
        if(!best)return {};
        InflateRect(&box,pad,pad);return box;
    }
    int maxW=px(horizontal?360:170),maxH=px(horizontal?156:330);
    for(int step=0;step<3;step++){
        RECT area{0,0,lo(maxW,wid(monitor)-2*gap),lo(maxH,hgt(monitor)-2*gap)};
        RECT image=fitPreview(area);
        int w=hi(px(46),wid(image))+2*pad,h=hi(px(46),hgt(image))+2*pad;
        int x=limit((source.left+source.right-w)/2,monitor.left+gap,monitor.right-w-gap);
        int y=limit((source.top+source.bottom-h)/2,monitor.top+gap,monitor.bottom-h-gap);
        POINT candidates[]={{source.right+gap,y},{source.left-gap-w,y},{x,source.top-gap-h},
            {x,source.bottom+gap},{stripBox.right+gap,stripBox.top},{stripBox.left-gap-w,stripBox.top},
            {source.right+gap,source.top},{source.left-gap-w,source.top}};
        for(auto p:candidates){
            RECT box{p.x,p.y,p.x+w,p.y+h};
            if(outsideSource(box))return box;
        }
        maxW=maxW*2/3;maxH=maxH*2/3;
    }
    return {};
}
void previewPixels(Surface& target,RECT area){
    if(!buffer.data||wid(area)<1||hgt(area)<1)return;
    RECT box=fitPreview(area);
    int w=wid(box),h=hgt(box);
    GdiFlush();
    int cols=imageWidth(),rows=imageHeight();
    // Sample four positions inside each footprint when reducing a document.
    // Bound the work by the view size, even for a 60,000-pixel strip.
    for(int y=0;y<h;y++){
        int y0=int((4LL*y+1)*rows/(4*h)),y1=int((4LL*y+3)*rows/(4*h));
        auto dst=target.pixels+(box.top+y)*target.w+box.left;
        for(int x=0;x<w;x++){
            int x0=int((4LL*x+1)*cols/(4*w)),x1=int((4LL*x+3)*cols/(4*w));
            if(x0==x1&&y0==y1)dst[x]=sampleAt(x0,y0);
            else dst[x]=blend(blend(sampleAt(x0,y0),sampleAt(x1,y0),128),
                              blend(sampleAt(x0,y1),sampleAt(x1,y1),128),128);
        }
    }
    if(!buffer.n||expanded||w<4||h<4)return;
    int extent=horizontal?w:h;
    int span=limit(MulDiv(buffer.lastHeight,extent,buffer.h),2,extent);
    RECT view=box;
    if(horizontal){
        if(reverse)view.right=view.left+span;else view.left=view.right-span;
    }else if(reverse)view.bottom=view.top+span;else view.top=view.bottom-span;
    Graphics g(target.dc);
    Pen outline(Theme::paint(Theme::primary(0x4778b7),230),float(hi(1,px(2))));
    g.DrawRectangle(&outline,int(view.left+1),int(view.top+1),hi(1,wid(view)-2),hi(1,hgt(view)-2));
}
void framedPreview(Surface& target,RECT area,int inset){
    if(!buffer.data||wid(area)<1||hgt(area)<1)return;
    FloatingPanel::InsetCorners<32> corners;
    auto box=fitPreview(area);
    corners.remember(target,box,panelDpi,inset,false);
    previewPixels(target,area);
    GdiFlush();corners.apply(target);
}
void toggleOverview();
LRESULT CALLBACK overviewProc(HWND w,UINT msg,WPARAM key,LPARAM lp){
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_LBUTTONUP){toggleOverview();return 0;}
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;HDC out=BeginPaint(w,&ps);
        RECT bounds{};GetClientRect(w,&bounds);
        Surface plate;
        if(buffer.data&&plate.create(wid(bounds),hgt(bounds))){
            bool clear=glass&&Popup::allowed();
            Popup::background(plate,0,plate.h,clear);
            if(clear)Popup::rim(plate,0,panelDpi);
            InflateRect(&bounds,-px(8),-px(8));framedPreview(plate,bounds,8);
            BitBlt(out,0,0,plate.w,plate.h,plate.dc,0,0,SRCCOPY);plate.clear();
        }
        EndPaint(w,&ps);return 0;
    }
    return DefWindowProcW(w,msg,key,lp);
}
void updateOverview(){
    if(!control||!buffer.data||writing)return;
    RECT box=overviewBox();
    if(IsRectEmpty(&box)){
        if(overview)ShowWindow(overview,SW_HIDE);
        InvalidateRect(control,nullptr,FALSE);return;
    }
    if(!overview){
        WNDCLASSW c{};c.hInstance=instance;c.lpszClassName=L"fdSnap.ScrollPreview";
        c.lpfnWndProc=overviewProc;c.hCursor=LoadCursorW(nullptr,IDC_HAND);
        if(!RegisterClassW(&c)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
        overview=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,c.lpszClassName,
            L"长截图预览",WS_POPUP,box.left,box.top,wid(box),hgt(box),control,nullptr,instance,nullptr);
        if(!overview)return;
    }
    RECT old{};GetWindowRect(overview,&old);
    if(!EqualRect(&old,&box)||!IsWindowVisible(overview)){
        SetWindowPos(overview,HWND_TOPMOST,box.left,box.top,wid(box),hgt(box),SWP_NOACTIVATE|SWP_NOCOPYBITS);
        int diameter=px(2*MenuStyle::radius);
        auto shape=CreateRoundRectRgn(0,0,wid(box)+1,hgt(box)+1,diameter,diameter);
        if(shape&&!SetWindowRgn(overview,shape,FALSE))DeleteObject(shape);
        ShowWindow(overview,SW_SHOWNOACTIVATE);
    }
    InvalidateRect(overview,nullptr,FALSE);
}
void closeOverview(){
    if(overview)DestroyWindow(overview);
    overview=nullptr;expanded=resumeAfter=false;
}
