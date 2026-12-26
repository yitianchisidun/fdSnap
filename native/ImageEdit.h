#pragma once
int radiusLimit(){return lo(256,lo(wid(region),hgt(region))/2);}
void adjustImage(int cmd){
    if(cmd==81||cmd==82){
        imageEdit.turns=(imageEdit.turns+(cmd==81?3:1))%4;
        bool x=imageEdit.mirrorX;imageEdit.mirrorX=imageEdit.mirrorY;imageEdit.mirrorY=x;
    }else if(cmd==83)imageEdit.mirrorX=!imageEdit.mirrorX;
    else if(cmd==84)imageEdit.mirrorY=!imageEdit.mirrorY;
    else if(cmd==85)imageEdit={};
    queueText();InvalidateRect(screen,&region,FALSE);
}
// Integer mapping preserves source pixels exactly. Mirror in output coordinates.
void transformPixels(const U* src,int pitch,int sw,int sh,ImageOptions o,U* dst){
    int w=o.turns%2?sh:sw,h=o.turns%2?sw:sh;
    int r=lo(o.radius,lo(w,h)/2);
    for(int y=0;y<h;y++){
        int v=o.mirrorY?h-1-y:y;
        int dy=r-lo(y,h-1-y);
        for(int x=0;x<w;x++){
            int u=o.mirrorX?w-1-x:x;
            int sx=u,sy=v;
            if(o.turns==1){sx=v;sy=sh-u-1;}
            if(o.turns==2){sx=sw-u-1;sy=sh-v-1;}
            if(o.turns==3){sx=sw-v-1;sy=u;}
            int a=255,dx=r-lo(x,w-1-x);
            if(dy>0&&dx>0){
                float d=sqrtf((dx-.5f)*(dx-.5f)+(dy-.5f)*(dy-.5f));
                a=limit(int((r+.5f-d)*255+.5f),0,255);
            }
            *dst++=a?((src[sy*pitch+sx]&0xffffff)|(U(a)<<24)):0;
        }
    }
}
bool copyTransformed(){
    int sw=wid(region),sh=hgt(region),w=imageEdit.turns%2?sh:sw,h=imageEdit.turns%2?sw:sh;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(BITMAPV5HEADER)+size_t(w)*h*4);
    if(!mem)return false;
    auto bi=(BITMAPV5HEADER*)GlobalLock(mem);
    if(!bi){GlobalFree(mem);return false;}
    bi->bV5Size=sizeof(*bi);bi->bV5Width=w;bi->bV5Height=-h;bi->bV5Planes=1;
    bi->bV5BitCount=32;bi->bV5Compression=BI_BITFIELDS;bi->bV5SizeImage=w*h*4;
    bi->bV5RedMask=0xff0000;bi->bV5GreenMask=0xff00;bi->bV5BlueMask=0xff;
    bi->bV5AlphaMask=0xff000000;bi->bV5CSType=LCS_sRGB;bi->bV5Intent=LCS_GM_IMAGES;
    GdiFlush();
    transformPixels(frame.pixels+region.top*frame.w+region.left,frame.w,sw,sh,imageEdit,(U*)(bi+1));
    GlobalUnlock(mem);
    bool ok=false;
    if(OpenClipboard(screen)){if(EmptyClipboard())ok=SetClipboardData(CF_DIBV5,mem)!=nullptr;CloseClipboard();}
    if(!ok)GlobalFree(mem);return ok;
}
void previewImage(Graphics& g){
    int sw=wid(region),sh=hgt(region);
    int w=imageEdit.turns%2?sh:sw,h=imageEdit.turns%2?sw:sh;
    float scale=(int64_t(sw)*h<int64_t(sh)*w)?float(sw)/w:float(sh)/h;
    float dw=w*scale,dh=h*scale;
    float x0=region.left+(sw-dw)/2,y0=region.top+(sh-dh)/2;
    auto state=g.Save();
    SolidBrush mat(Color(255,228,232,238));
    bool remap=imageEdit.turns||imageEdit.mirrorX||imageEdit.mirrorY;
    if(remap)g.FillRectangle(&mat,(int)region.left,(int)region.top,sw,sh);
    float d=2*lo(imageEdit.radius,radiusLimit())*scale;
    GraphicsPath clip;
    if(d>0){
        clip.AddArc(x0,y0,d,d,180,90);clip.AddArc(x0+dw-d,y0,d,d,270,90);
        clip.AddArc(x0+dw-d,y0+dh-d,d,d,0,90);clip.AddArc(x0,y0+dh-d,d,d,90,90);
        clip.CloseFigure();
        clip.AddRectangle(RectF(x0-1,y0-1,dw+2,dh+2));
    }
    auto finish=[&](){
        if(d>0){
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            g.SetClip(Rect(region.left,region.top,sw,sh),CombineModeIntersect);
            g.FillPath(&mat,&clip);
        }
        g.Restore(state);
    };
    if(!remap){finish();return;}
    PointF corners[3];
    for(int i=0;i<3;i++){
        int x=i==1,y=i==2;
        for(int j=0;j<imageEdit.turns;j++){int old=x;x=1-y;y=old;}
        corners[i]=PointF(x0+(x^imageEdit.mirrorX)*dw,y0+(y^imageEdit.mirrorY)*dh);
    }
    Bitmap src(sw,sh,frame.w*4,PixelFormat32bppRGB,(BYTE*)(frame.pixels+region.top*frame.w+region.left));
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetInterpolationMode(scale==1?InterpolationModeNearestNeighbor:InterpolationModeBilinear);
    ImageAttributes attrs;attrs.SetWrapMode(WrapModeTileFlipXY);
    g.DrawImage(&src,corners,3,0.f,0.f,float(sw),float(sh),UnitPixel,&attrs);
    finish();
}
