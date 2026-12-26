#pragma once
// Only the glass body changes size. Labels are composed at their native
// pixel locations after the surface settles, never rescaled or cut in half.
struct MenuReveal {
    Surface before;
    RECT clip{};
    int opacity=256;
    bool draw(HDC dc,int cx){
        float t=opening;
        float travel=Liquid::smooth(t/.79f);
        const bool below=pane.top>=bar.bottom;
        int width=wid(pane),height=hgt(pane);
        if(t<.79f){
            float rx=23+(width*.5f-23)*travel,ry=13+(height*.5f-13)*travel;
            float mid=cx+((pane.left+pane.right)*.5f-cx)*travel;
            float y=(below?pane.top:pane.bottom)+(below?1:-1)*(ry-6*(1-travel));
            float sx=rx*2/width,sy=ry*2/height;
            Graphics g(dc);
            g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            Bitmap bitmap(panel.w,panel.h,panel.w*4,PixelFormat32bppARGB,(BYTE*)panel.pixels);
            ColorMatrix mat={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,Liquid::smooth(t/.54f),0},{0,0,0,0,1}}};
            ImageAttributes attr;attr.SetColorMatrix(&mat);
            RectF dst(mid-rx-fringe*sx,y-ry-fringe*sy,panel.w*sx,panel.h*sy);
            g.DrawImage(&bitmap,dst,0.f,0.f,float(panel.w),float(panel.h),UnitPixel,&attr);
        }else{
            Graphics g(dc);drawGlass(g,panel,pane.left,pane.top);
        }
        if(t<.665f)return false;
        if(t>=.978f||dc!=base.dc)return true;
        opacity=int(256*Liquid::smooth((t-.665f)/.313f));
        RECT bounds=base.bounds(),dirty{};GetClipBox(dc,&dirty);
        if(IntersectRect(&clip,&bounds,&pane)&&IntersectRect(&clip,&clip,&dirty))
            before.take(base,clip);
        return true;
    }
    void finish(){
        if(!before.dc)return;
        GdiFlush();
        for(int y=0;y<before.h;y++){
            auto dst=base.pixels+(clip.top+y)*base.w+clip.left;
            auto src=before.pixels+y*before.w;
            for(int x=0;x<before.w;x++)dst[x]=blend(src[x],dst[x],opacity);
        }
        before.clear();
    }
};
void menuSpace(Graphics& g){
    g.TranslateTransform(float(pane.left),float(pane.top));
    g.ScaleTransform(toolDpi/96.f,toolDpi/96.f);
}
void menuLabel(RECT rect,LPCWSTR title,int size,U ink,bool bold=false,UINT align=DT_LEFT){
    RECT physical{pane.left+toolPx(rect.left),pane.top+toolPx(rect.top),
                  pane.left+toolPx(rect.right),pane.top+toolPx(rect.bottom)};
    typeLayer.add(physical,title,toolPx(size),ink,bold,align);
}
void shapeSymbol(HDC dc,int id,int x,int y,bool dark){
    Graphics g(dc);menuSpace(g);g.SetSmoothingMode(SmoothingModeAntiAlias);g.TranslateTransform(float(x),float(y));
    Color color=dark?Color(245,245,247):Color(40,41,46);
    Pen p(color,1.4f);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);p.SetLineJoin(LineJoinRound);
    switch(id){
    case Marks::Box:g.DrawRectangle(&p,-6,-5,12,10);break;
    case Marks::Oval:g.DrawEllipse(&p,-7,-5,14,10);break;
    case Marks::Arrow:g.DrawLine(&p,-5,5,5,-5);g.DrawLine(&p,-2,-5,5,-5);g.DrawLine(&p,5,-5,5,2);break;
    case Marks::Line:g.DrawLine(&p,-5,5,5,-5);break;
    case Marks::Number:g.DrawEllipse(&p,-7,-7,14,14);g.DrawLine(&p,-2,-1,0,-3);g.DrawLine(&p,0,-3,0,3);break;
    case Marks::Triangle:{Point v[]={{0,-6},{7,5},{-7,5}};g.DrawPolygon(&p,v,3);break;}
    case Marks::Diamond:{Point v[]={{0,-7},{7,0},{0,7},{-7,0}};g.DrawPolygon(&p,v,4);break;}
    case Marks::Highlight:{
        Point v[]={{-5,1},{2,-6},{6,-2},{-1,5},{-5,5}};g.DrawPolygon(&p,v,5);
        g.DrawLine(&p,-6,7,6,7);break;
    }
    case Marks::Spotlight:{
        SolidBrush b(color);g.FillEllipse(&b,-2,-2,4,4);g.DrawEllipse(&p,-6,-6,12,12);break;
    }
    case Marks::Magnifier:
        g.DrawEllipse(&p,-7,-7,11,11);g.DrawLine(&p,3,3,7,7);
        g.DrawLine(&p,-3,-1,1,-1);g.DrawLine(&p,-1,-3,-1,1);break;
    }
}
