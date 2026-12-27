#pragma once
// Geometry is specified in DIP, then painted into an actual capture DIB.
// Check the automatic target, not just membership of the wheel history.
int snapChecks(){
    testing=true;automaticText=false;selected=false;snap=true;
    if(!frame.create(1600,1100))return 751;
    HANDLE file=CreateFileW(L"snap-matrix.txt",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return 752;
    int total=0,failed=0;
    auto log=[&](const char* s){DWORD n;WriteFile(file,s,lstrlenA(s),&n,nullptr);};
    int factors[]={96,120,144,192};
    int levels[]={0,1};
    LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
    for(int dpi:factors)for(int dark:levels){
        auto px=[&](int v){return MulDiv(v,dpi,96);};
        auto box=[&](int x,int y,int w,int h){return RECT{px(x),px(y),px(x+w),px(y+h)};};
        auto scale=[](int shade){return U(shade*0x10101);};
        int paper=dark?30:247,sign=dark?1:-1;
        RECT app=box(0,0,800,550);
        displays[0]={app,dpi};displayCount=1;borderDpi=dpi;
        owners[0]=nullptr;targets[0]=app;numTargets=1;originX=originY=0;
        SetDCBrushColor(frame.dc,scale(paper));FillRect(frame.dc,&app,(HBRUSH)GetStockObject(DC_BRUSH));GdiFlush();
        auto surface=[&](RECT a,int radius,int contrast,int slope=0,bool outline=false){
            int r=px(radius);
            for(int y=a.top;y<a.bottom;y++)for(int x=a.left;x<a.right;x++){
                int dx=hi(0,r-lo(x-a.left,a.right-x-1)),dy=hi(0,r-lo(y-a.top,a.bottom-y-1));
                if(dx*dx+dy*dy>r*r)continue;
                int shade=contrast+slope*(y-a.top)/hgt(a);
                if(outline&&x>a.left&&y>a.top&&x<a.right-1&&y<a.bottom-1&&dx*dx+dy*dy<(r-1)*(r-1))shade=0;
                frame.pixels[y*frame.w+x]=scale(paper+sign*shade);
            }
        };
        RECT pill=box(38,32,160,38),gradient=box(240,32,168,38),faint=box(452,32,150,38);
        RECT outline=box(38,102,300,42),card=box(402,95,348,160),inside=box(480,140,180,44);
        surface(pill,19,46);surface(gradient,10,18,32);surface(faint,8,5);
        surface(outline,12,62,0,true);surface(card,18,20);surface(inside,17,67,20);
        auto label=[&](RECT b,LPCWSTR str,int contrast=185){
            typeLayer.add(b,str,px(16),scale(paper+sign*contrast),false,DT_CENTER);
        };
        label(pill,L"保存为图片");label(gradient,L"复制内容");label(faint,L"选择区域");
        label(outline,L"筛选文件名");label(inside,L"打开目录");
        for(int row=0;row<3;row++){
            typeLayer.add(box(45,201+row*25,320,25),L"文件预览 2026  项目进度",px(16),scale(paper+sign*22));
            typeLayer.add(box(45,322+row*26,240,26),L"Review 应用设置",px(16),scale(paper+sign*155));
            typeLayer.add(box(310,322+row*26,220,26),L"第二栏的内容",px(16),scale(paper+sign*155));
        }
        RECT divider=box(298,305,1,126);surface(divider,0,125);
        for(int y=px(340);y<px(456);y++)for(int x=px(545);x<px(769);x++)
            frame.pixels[y*frame.w+x]=scale(40+((x*113+y*79)%175));
        typeLayer.flush(frame.dc,app);GdiFlush();
        auto check=[&](const char* name,int x,int y,RECT want,bool para=false){
            POINT p{px(x),px(y)};beginSelection(p);borderDpi=dpi;
            RECT found=target(p);
            auto& path=pathUnderMouse;
            int eps=px(3);
            bool ok=para?(path.paragraph>=0&&path.at==path.paragraph&&
                abs(found.left-want.left)<=px(9)&&found.right<=want.right&&
                found.right-want.left>px(86)&&abs(found.top-want.top)<=px(9)&&abs(found.bottom-want.bottom)<=px(9)):
                (abs(found.left-want.left)<=eps&&abs(found.right-want.right)<=eps&&
                 abs(found.top-want.top)<=eps&&abs(found.bottom-want.bottom)<=eps);
            ok=ok&&PtInRect(&found,p)&&!words&&!selected;
            total++;if(!ok)failed++;
            char s[220];StringCchPrintfA(s,220,"%s dpi=%d dark=%d %s rect=%ld,%ld,%ld,%ld levels=%d at=%d\n",
                name,dpi,dark,ok?"ok":"FAIL",found.left,found.top,found.right,found.bottom,path.count,path.at);
            log(s);
            if(!ok)for(int j=0;j<path.count;j++){RECT v=path.level[j];StringCchPrintfA(s,220,"  level%d=%ld,%ld,%ld,%ld\n",j,v.left,v.top,v.right,v.bottom);log(s);}
        };
        check("pill-center",118,51,pill);check("pill-left",51,51,pill);
        check("gradient",324,51,gradient);check("gradient-pad",259,43,gradient);
        check("faint",527,51,faint);check("outline",188,123,outline);
        check("nested",570,162,inside);check("card",687,131,card);
        check("faint-type",115,239,box(45,201,280,75),true);
        check("columns",100,362,box(45,322,220,78),true);
        check("column-right",350,360,box(310,322,200,78),true);
        check("empty",250,494,app);check("texture",607,407,app);check("gutter",298,352,app);
        LARGE_INTEGER t,stop;QueryPerformanceCounter(&t);
        for(int i=0;i<480;i++){
            POINT p{px((i*37+40)%790),px((i*137+31)%545)};
            beginSelection(p);borderDpi=dpi;target(p);
        }
        QueryPerformanceCounter(&stop);
        char stat[128];StringCchPrintfA(stat,128,"us_per_probe=%lld dpi=%d dark=%d\n",(stop.QuadPart-t.QuadPart)*1000000/hz.QuadPart/480,dpi,dark);
        log(stat);
        // Feed the native settings renderer back into the same pixel path.
        // There are no child HWNDs here, including in glass mode.
        Pref::dpi=dpi;glass=dark!=0;hot=true;Pref::page=0;
        Pref::resources(true);drawPrefs(frame.dc);GdiFlush();
        targets[0]=box(0,0,Pref::W,Pref::H);
        check("ui-primary",98,422,box(24,405,150,34));
        check("ui-key",650,398,box(563,383,178,32));
        check("ui-folder",697,454,box(659,438,85,32));
        check("ui-custom",694,289,box(660,273,84,32));
        Pref::resources(false);
    }
    char summary[80];StringCchPrintfA(summary,80,"hits=%d total=%d failures=%d\n",total-failed,total,failed);log(summary);
    CloseHandle(file);frame.clear();return failed?753:0;
}
