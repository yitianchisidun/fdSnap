#pragma once
#include <cderr.h>
#include "../native/VideoPixels.h"
bool checkVideoPixels(){
    // Compare packed SSE2 and tail pixels to an independent floating-point
    // reference. Use non-uniform alpha bytes and a bottom-up DIB.
    BYTE rgb[46*12*4],output[46*12*3/2+8];
    DWORD seed=314159;
    for(auto& value:rgb){seed=1664525*seed+1013904223;value=BYTE(seed>>24);}
    for(int hd=0;hd<2;hd++)for(int w=32;w<=46;w+=2){
        // Alternate identical pairs with one different pixel. Exercise
        // the first and last byte of each row, including non-SIMD widths.
        for(int y=0;y<12;y+=2){
            if(y)CopyMemory(rgb+y*w*4,rgb+(y-2)*w*4,2*w*4);
            if(y==4)rgb[(y+1)*w*4-2]^=0xff;
            if(y==8)rgb[(y+1)*w*4]^=0xff;
        }
        double kr=hd?.2126:.299,kb=hd?.0722:.114;
        FillMemory(output,sizeof output,0xa5);
        VideoPixels::convert(output,rgb,w,12,hd?VideoPixels::hd:VideoPixels::sd);
        BYTE packed[46*12*4],check[sizeof output];
        FillMemory(packed,sizeof packed,0x7e);FillMemory(check,sizeof check,0xa5);
        int pitch=(3*w+3)&~3;
        for(int y=0;y<12;y++)for(int x=0;x<w;x++)
            CopyMemory(packed+y*pitch+x*3,rgb+4*(y*w+x),3);
        VideoPixels::convert<3>(check,packed,w,12,hd?VideoPixels::hd:VideoPixels::sd);
        if(memcmp(check,output,sizeof output))return false;
        BYTE mapped[64*18];
        for(int channels=3;channels<=4;channels++){
            FillMemory(mapped,sizeof mapped,0x5e);
            auto& matrix=hd?VideoPixels::hd:VideoPixels::sd;
            if(channels==3)VideoPixels::convert<3,true>(mapped,packed,w,12,matrix,64);
            else VideoPixels::convert<4,true>(mapped,rgb,w,12,matrix,64);
            BYTE planes[64*18];
            FillMemory(planes,sizeof planes,0x5e);
            if(channels==3)VideoPixels::convert<3,true,true>(planes,packed,w,12,matrix,64);
            else VideoPixels::convert<4,true,true>(planes,rgb,w,12,matrix,64);
            if(w%16==0){
                alignas(16) BYTE inplace[46*12*4];
                CopyMemory(inplace,channels==3?packed:rgb,w*channels*12);
                if(channels==3)VideoPixels::convert<3,true,true,true>(inplace,inplace,w,12,matrix);
                else VideoPixels::convert<4,true,true,true>(inplace,inplace,w,12,matrix);
                for(int y=0;y<12;y++)if(memcmp(inplace+y*w,planes+y*64,w))return false;
                for(int y=0;y<12;y++)if(memcmp(inplace+12*w+y*w/2,planes+12*64+y*32,w/2))return false;
            }
            for(int y=0;y<12;y++)if(memcmp(planes+y*64,mapped+y*64,64))return false;
            for(int y=0;y<6;y++)for(int x=0;x<64;x++)
                if(planes[12*64+(x%2)*6*32+y*32+x/2]!=mapped[(12+y)*64+x])return false;
            for(int y=0;y<18;y++){
                if(memcmp(mapped+y*64,output+y*w,w))return false;
                for(int i=w;i<64;i++)if(mapped[y*64+i]!=0x5e)return false;
            }
        }
        for(int y=0;y<12;y+=2)for(int x=0;x<w;x+=2){
            double u=128,v=128;
            for(int i=0;i<4;i++){
                int col=x+(i&1),row=y+i/2;
                auto p=rgb+4*((11-row)*w+col);
                double luma=kr*p[2]+(1-kr-kb)*p[1]+kb*p[0];
                if(fabs(output[row*w+col]-(16+219*luma/255))>.53)return false;
                u+=28*(p[0]-luma)/(255*(1-kb));
                v+=28*(p[2]-luma)/(255*(1-kr));
            }
            auto uv=output+w*12+w*(y/2)+x;
            if(fabs(uv[0]-u)>.53||fabs(uv[1]-v)>.53)return false;
        }
        for(size_t i=w*18;i<sizeof output;i++)if(output[i]!=0xa5)return false;
    }
    return true;
}
// Deterministic capture fixtures. These paths do not read the desktop, clipboard, or preferences.
int featureChecks(){
    if(!checkVideoPixels())return 911;
    // Include the exact last selectable pixel and negative desktop origins.
    // Dragging in either direction must keep the leading and trailing glyph.
    {
        auto old=words;auto prior=region;bool wasChanged=changed;
        auto sample=makeWords();
        if(!sample||!sample->items.reserve(0)){discardWords(sample);return 968;}
        words=sample;changed=false;region={-411,72,-311,102};
        sample->count=1;
        auto& word=sample->items[0];word.r={0,0,100,30};word.n=6;
        StringCchCopyW(word.text,257,L"边缘1234");
        int left=wordAt({-411,72}),right=wordAt({-312,101});
        WCHAR result[8]{};
        bool ok=left==0&&right==5&&wordAt({-412,72})<0&&wordAt({-311,101})<0&&
            TextRange::extract(words,left,right,result)==6&&!lstrcmpW(result,word.text)&&
            TextRange::extract(words,right,left,result)==6&&!lstrcmpW(result,word.text);
        words=old;region=prior;changed=wasChanged;discardWords(sample);
        if(!ok)return 969;
    }
    // Sweep both ways through uneven OCR boxes, including whitespace
    // and punctuation. A different row or a gutter stays separate.
    {
        auto page=makeWords();
        if(!page||!page->items.reserve(4)){discardWords(page);return 975;}
        page->count=5;
        RECT boxes[]={{0,1,24,15},{29,4,61,14},{62,8,64,12},{69,0,94,16},{124,1,140,13}};
        const WCHAR* tokens[]={L"One",L"test",L":",L"确认",L"OK"};
        for(int i=0;i<5;i++){
            auto& token=page->items[i];token.r=boxes[i];token.n=lstrlenW(tokens[i]);
            StringCchCopyW(token.text,257,tokens[i]);
        }
        bool ok=true;
        for(int direction=-1;direction<=1;direction+=2){
            int anchor=direction==1?0:93,first=TextRange::locate(page,{anchor,9},false);
            int previous=first;
            for(int x=anchor;x>=0&&x<94;x+=direction){
                int last=TextRange::locate(page,{x,9},true),spans=0;
                if((last-previous)*direction<0)ok=false;
                TextRange::highlights(*page,first,last,[&](RECT r){
                    spans++;
                    if(r.left>lo(anchor,x)+5||r.right<=hi(anchor,x)-5)ok=false;
                });
                if(spans!=1)ok=false;
                previous=last;
            }
            WCHAR actual[32]{};
            if(!TextRange::extract(page,first,previous,actual)||lstrcmpW(actual,L"One test: 确认"))ok=false;
        }
        int spans=0;
        TextRange::highlights(*page,0,TextRange::tail(*page),[&](RECT){spans++;});
        if(spans!=2)ok=false;
        page->items[3].line=1;
        spans=0;
        TextRange::highlights(*page,0,3*TextRange::stride,[&](RECT){spans++;});
        discardWords(page);
        if(!ok||spans!=2)return 976;
    }
    {
        WCHAR path[kMax+1];
        for(auto& c:path)c=L'x';
        path[kMax]=0;
        if(fitsSaveFolder(path)||fitsSaveFolder(L"")||!fitsSaveFolder(L"C:\\Images"))return 956;
    }
    {
        Words* words=makeWords();
        if(!words||!words->items.reserve(0))return 920;
        words->count=1;
        auto& token=words->items[0];token.r={0,0,77,12};token.n=7;
        StringCchCopyW(token.text,257,L"选择一段文字，");
        int last=TextRange::locate(words,{67,6},false);
        int mark=TextRange::locate(words,{76,6},false);
        WCHAR piece[4]{};
        bool ok=last==5&&mark==6&&TextRange::extract(words,last,4,piece)==2&&!lstrcmpW(piece,L"文字");
        discardWords(words);if(!ok)return 921;
    }
    {
        Words* words=makeWords();
        if(!words||!words->items.reserve(0))return 922;
        words->count=1;
        auto& token=words->items[0];token.r={7,5,17,16};token.n=10;
        StringCchCopyW(token.text,257,L"WW.1234≤x²");
        for(int i=0;i<token.n;i++){
            RECT mark=TextRange::bounds(*words,0,i,i);
            if(wid(mark)!=1||TextRange::locate(words,{mark.left,9},false)!=i){
                discardWords(words);return 923;
            }
        }
        WCHAR piece[12]{};
        int from=TextRange::locate(words,{16,10},false),to=TextRange::locate(words,{9,10},false);
        bool ok=TextRange::extract(words,from,to,piece)==8&&!lstrcmpW(piece,L".1234≤x²");
        discardWords(words);if(!ok)return 924;
    }
    {
        Words* words=makeWords();
        if(!words||!words->items.reserve(0))return 925;
        words->count=1;
        auto& token=words->items[0];token.r={0,0,55,16};token.n=6;
        StringCchCopyW(token.text,257,L"36.50。");
        bool ok=TextRange::locate(words,{43,8},false)==4&&TextRange::locate(words,{53,8},false)==5;
        discardWords(words);if(!ok)return 926;
    }
    {
        Words* words=makeWords();
        if(!words||!words->items.reserve(0))return 927;
        words->count=1;
        auto& token=words->items[0];token.r={0,0,58,16};token.n=6;
        StringCchCopyW(token.text,257,L"0OolI1");
        WCHAR out[12]{};
        bool ok=TextRange::extract(words,5,0,out)==6&&!lstrcmpW(out,L"0OolI1");
        discardWords(words);if(!ok)return 928;
    }
    testing=true;glass=true;snap=false;
    GetModuleFileNameW(nullptr,root,kMax);wcsrchr(root,L'\\')[1]=0;loadIcons(true);
    WCHAR dest[kMax]{},exePath[kMax]{};
    GetModuleFileNameW(nullptr,exePath,kMax);
    if(!resolveSaveFolder(root,dest)||resolveSaveFolder(exePath,dest)||resolveSaveFolder(L"",dest))return 610;
    auto dump=[](Surface& img,LPCWSTR name){
        SaveTask t{};borrowCrop(t,img,img.bounds());StringCchCopyW(t.path,kMax,name);
        GdiFlush();return writePng(&t);
    };
    {
        RECT work{-1920,0,0,1080},src{-1770,64,-410,952},hit{};
        auto box=MoviePreview::place(src,work,244,180,10);
        if(IsRectEmpty(&box)||IntersectRect(&hit,&box,&src))return 824;
        MONITORINFO mi{sizeof mi};mi.rcMonitor=mi.rcWork={0,0,1440,900};
        movie.area={0,0,640,360};movie.quality=1;
        Surface photo;if(!photo.create(640,360))return 825;
        for(int y=0;y<360;y++)for(int x=0;x<640;x++){
            float v=140.f+.16f*x+52.f*sinf(x*.009f);
            U c=blend(0x96d7ed,0xf9cfa1,limit((360-y)*256/225,0,256));
            if((x-472)*(x-472)+(y-228)*(y-228)<1800)c=0xfff4d5;
            if(360-y>v)c=blend(0x406081,0x91b6c4,x*256/640);
            if(360-y>267-43*sinf(x*.013f+1.f))c=blend(0x1c374b,0x487887,x*256/640);
            photo.pixels[y*640+x]=c;
        }
        auto pump=[](){
            MSG m;while(PeekMessageW(&m,MoviePreview::view,MoviePreview::ready,MoviePreview::held,PM_REMOVE))DispatchMessageW(&m);
        };
        int scales[]={96,120,144,168,192};for(int scale:scales){
            movie.gif=scale==144;
            MoviePreview::open(mi,scale);
            HWND view=MoviePreview::view;
            if(!view||MoviePreview::pauseOnly||!movie.preview)return 826;
            auto pic=MoviePreview::picture;
            auto& panel=MoviePreview::face;
            int edges[]={pic.top*panel.w+pic.left,pic.top*panel.w+pic.right-1,
                (pic.bottom-1)*panel.w+pic.left,(pic.bottom-1)*panel.w+pic.right-1};
            U shell[4];for(int k=0;k<4;k++)shell[k]=panel.pixels[edges[k]];
            movie.preview((BYTE*)photo.pixels,640,360,9,4);
            movie.preview((BYTE*)photo.pixels,640,360,10,4);pump();
            if(MoviePreview::thumb.busy||MoviePreview::lastSecond!=9)return 827;
            movie.preview((BYTE*)photo.pixels,640,360,61,4);pump();
            if(MoviePreview::lastSecond!=61||!FloatingPanel::present(view,MoviePreview::face))return 828;
            if((panel.pixels[pic.top*panel.w+pic.left+MoviePreview::px(12)]>>24)!=255||panel.pixels[0]!=0)return 829;
            for(int k=0;k<4;k++)if(panel.pixels[edges[k]]!=shell[k])return 971;
            auto& corners=MoviePreview::pictureCorners;
            bool partial=false;
            for(int k=0;k<corners.count;k++){
                auto& patch=corners.patches[k];
                if(patch.weight<15||patch.weight>240)continue;
                auto at=edges[0]+patch.y*panel.w+patch.x;
                U color=panel.pixels[at];
                movie.preview((BYTE*)photo.pixels,640,360,61,4);pump();
                if(panel.pixels[at]!=color||color==patch.shell[0])return 972;
                partial=true;break;
            }
            if(!partial)return 973;
            POINT p{MoviePreview::px(153),MoviePreview::px(157)};
            SendMessageW(view,WM_MOUSEMOVE,0,MAKELPARAM(p.x,p.y));
            if(MoviePreview::hot!=1||MoviePreview::hit({MoviePreview::px(206),p.y})!=2)return 830;
            MoviePreview::toggle();if(!movie.paused)return 831;
            if(scale==144&&!dump(panel,L"fdSnap-live-paused.png"))return 832;
            MoviePreview::toggle();if(movie.paused)return 833;
            if(scale==96&&!dump(panel,L"fdSnap-live-running.png"))return 834;
            MoviePreview::hide();MoviePreview::close();if(movie.preview||panel.dc||MoviePreview::stripBase.dc)return 835;
        }
        movie.area=mi.rcMonitor;MoviePreview::open(mi,96);
        if(!MoviePreview::pauseOnly||IsWindowVisible(MoviePreview::view))return 836;
        MoviePreview::close();
        for(int format=0;format<=1;format++){
            movie.gif=format!=0;
            mi.rcMonitor=mi.rcWork=movie.area={-640,0,0,360};
            MoviePreview::open(mi,192);
            if(!MoviePreview::view||!movie.preview||!MoviePreview::pauseOnly||
               MoviePreview::face.h>360||MoviePreview::face.w>640)return 1127;
            MoviePreview::close();
        }
        movie.gif=false;photo.clear();
        ExportStatus::begin(L"正在保存 MP4");
        if(!ExportStatus::panel)return 837;
        ExportStatus::paint(2500);
        if(!dump(ExportStatus::face,L"fdSnap-draining.png"))return 838;
        InterlockedExchange(&ExportStatus::percent,68);
        ExportStatus::paint(4000);
        if(!dump(ExportStatus::face,L"fdSnap-export.png"))return 839;
        ExportStatus::close();if(ExportStatus::panel||ExportStatus::face.dc)return 840;
        WCHAR temp[MAX_PATH],a[MAX_PATH],b[MAX_PATH];
        if(!GetTempPathW(MAX_PATH,temp)||!GetTempFileNameW(temp,L"fds",0,a)||!GetTempFileNameW(temp,L"fds",0,b))return 841;
        HANDLE file=CreateFileW(a,GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);DWORD n;
        if(file==INVALID_HANDLE_VALUE||!WriteFile(file,"fdSnap",6,&n,nullptr)||n!=6)return 842;
        CloseHandle(file);
        HANDLE lock=CreateFileW(b,GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        if(lock==INVALID_HANDLE_VALUE||!MovieExport::copyAcross(a,b)||!exists(a)||!exists(b))return 843;
        CloseHandle(lock);
        if(MovieExport::copyAcross(a,b)||exists(a)||!exists(b)||ExportStatus::percent!=99)return 844;
        if(MovieExport::move(b,a)||exists(b))return 845;
        file=CreateFileW(a,GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        char bytes[6];if(file==INVALID_HANDLE_VALUE||!ReadFile(file,bytes,6,&n,nullptr)||n!=6||memcmp(bytes,"fdSnap",6))return 846;
        CloseHandle(file);
        // The file picker is allowed to mutate its output even on cancel.
        // The old target must survive both cancellation and dialog failure.
        StringCchCopyW(MovieExport::destination,kMax,a);
        for(int i=0;i<4;i++){
            if(!GetTempFileNameW(temp,L"fds",0,b))return 875;
            StringCchCopyW(movie.path,kMax,b);movie.gif=bool(i&1);
            MovieExport::Staged staged(movie.path);
            if(staged.error)return 876;
            pendingExports++;MovieExport::choosing=true;
            MovieExport::afterPicker(staged,false,i<2?0:FNERR_INVALIDFILENAME);
            if(MovieExport::choosing||pendingExports||!exists(a)||exists(b)!=(i>=2))return 877;
            if(i>=2)DeleteFileW(b);
        }
        DeleteFileW(a);
    }
    // Desktop-size inputs, including a fixed title bar, footer and single
    // pixel rules. Compare every decoded pixel across both joins.
    {
        constexpr int w=1920,h=1080,step=297;
        Surface scene;
        if(!scene.create(w,h))return 1120;
        auto value=[](int x,int y,int total)->U{
            if(y<76)return 0xfff5f6f8;
            if(y>=total-48)return 0xff19202d;
            if(x==13||x==w-2||y%103==4)return 0xff080808;
            U key=U(y)*2654435761u+U(x/19)*7919u;
            return 0xff000000u|((key^(key>>11))&0xffffff);
        };
        for(int page=0;page<3;page++){
            for(int y=0;y<h;y++)for(int x=0;x<w;x++)
                scene.pixels[y*w+x]=value(x,y<76?y:y+page*step,h+page*step);
            auto& data=Stitch::buffer;
            if(!page){if(!data.begin(scene,false))return 1121;}
            else{
                auto match=data.locate(data.data+(data.h-h)*w,scene.pixels);
                if(match.distance!=step||!data.append(scene.pixels,match))return 1122;
            }
        }
        SaveTask png{};Stitch::borrowScroll(png);png.replace=true;
        StringCchCopyW(png.path,kMax,L"fdSnap-full-scroll.png");
        if(!writePng(&png))return 1123;
        scene.clear();Stitch::buffer.clear();
        Bitmap result(png.path);
        if(result.GetWidth()!=w||result.GetHeight()!=h+2*step)return 1124;
        Rect rect(0,0,w,h+2*step);BitmapData data{};
        if(result.LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&data)!=Ok)return 1125;
        bool match=true;
        for(int y=0;y<rect.Height;y++){
            auto row=(U*)((BYTE*)data.Scan0+data.Stride*y);
            for(int x=0;x<w;x++)if(row[x]!=value(x,y,rect.Height))match=false;
        }
        result.UnlockBits(&data);
        if(!match)return 1126;
    }
    for(int axis=0;axis<2;axis++){
        const int w=240,h=320;
        Surface current,flat,transposed;
        if(!current.create(axis?h:w,axis?w:h)||!transposed.create(w,h))return 121;
        auto pixel=[](int x,int y)->U{
            U seed=unsigned(y)*7919u+unsigned(x/7)*419u;
            if(y<22||y>=298)return 0xffe8ecf1;
            return 0xff000000u|(((seed>>3)*2246822519u)&0xffffffu);
        };
        auto set=[&](int offset){
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                U px=pixel(x,y);
                if(y>=22&&y<298){
                    unsigned seed=unsigned(y+offset)*7919u+unsigned(x/7)*419u;
                    px=0xff000000u|(((seed>>3)*2246822519u)&0xffffffu);
                }
                current.pixels[axis?x*h+y:y*w+x]=transposed.pixels[y*w+x]=px;
            }
        };
        auto& buf=Stitch::buffer;set(0);
        if(!buf.begin(current,axis))return 122;
        int at=0;
        if(buf.locate(buf.data,transposed.pixels).distance)return 123;
        Surface old;if(!old.take(transposed,transposed.bounds()))return 124;
        GdiFlush();
        int shifts[]={63,89,121,70};
        for(int delta:shifts){
            at+=delta;set(at);auto j=buf.locate(old.pixels,transposed.pixels);
            if(j.distance!=delta||!buf.append(transposed.pixels,j))return 125;
            CopyMemory(old.pixels,transposed.pixels,w*h*4);
        }
        if(!buf.flatten(flat,axis)||buf.h!=h+at)return 126;
        for(int y=0;y<buf.h;y++)for(int x=0;x<w;x++){
            unsigned seed=unsigned(y)*7919u+unsigned(x/7)*419u;
            U px=y<22||y>=buf.h-22?0xffe8ecf1:0xff000000u|(((seed>>3)*2246822519u)&0xffffffu);
            if(flat.pixels[axis?x*buf.h+y:y*w+x]!=px)return 127;
        }
        Surface reversed;
        if(!buf.flatten(reversed,axis,true))return 160;
        for(int y=0;y<buf.h;y++)for(int x=0;x<w;x++){
            int v=buf.h-1-y;
            if(flat.pixels[axis?x*buf.h+y:y*w+x]!=reversed.pixels[axis?x*buf.h+v:v*w+x])return 161;
        }
        for(int back=0;back<=1;back++){
            Stitch::horizontal=axis;Stitch::reverse=back;
            auto& expectedView=back?reversed:flat;
            auto a=expectedView.bounds();
            Surface mini;if(!mini.create(expectedView.w,expectedView.h))return 817;
            Stitch::expanded=true;Stitch::previewPixels(mini,a);Stitch::expanded=false;
            for(int i=0;i<expectedView.w*expectedView.h;i++)
                if((mini.pixels[i]&0xffffff)!=(expectedView.pixels[i]&0xffffff))return 818;
            U paper=0xff14243b;
            for(int i=0;i<mini.w*mini.h;i++)mini.pixels[i]=paper;
            Stitch::expanded=true;Stitch::framedPreview(mini,a,8);Stitch::expanded=false;
            int middle=(mini.h/2)*mini.w+mini.w/2;
            if(mini.pixels[0]!=paper||mini.pixels[mini.w*mini.h-1]!=paper||
               (mini.pixels[middle]&0xffffff)!=(expectedView.pixels[middle]&0xffffff))return 974;
            mini.clear();
            if(!axis&&!back){
                Surface bar;if(!bar.create(Stitch::panelWidth,Stitch::panelHeight))return 847;
                Stitch::paint(bar.dc);if(!dump(bar,L"fdSnap-scroll-live.png"))return 848;
                bar.clear();
            }
            SaveTask task{};Stitch::borrowScroll(task);task.replace=true;
            StringCchPrintfW(task.path,kMax,L"fdSnap-scroll-%d-%d.png",axis,back);
            if(!writePng(&task))return 819;
            Bitmap saved(task.path);
            if(saved.GetWidth()!=UINT(expectedView.w)||saved.GetHeight()!=UINT(expectedView.h))return 820;
            for(int y=0;y<expectedView.h;y+=13)for(int x=0;x<expectedView.w;x+=7){
                Color color;
                if(saved.GetPixel(x,y,&color)!=Ok||color.GetValue()!=expectedView.pixels[y*expectedView.w+x])return 821;
            }
            Stitch::monitor={-1920,0,0,1080};Stitch::source={-1420,70,-160,860};Stitch::stripBox={-1100,875,-494,933};
            RECT preview=Stitch::overviewBox();
            if(!Stitch::outsideSource(preview)||IsRectEmpty(&preview))return 822;
            Stitch::expanded=true;preview=Stitch::overviewBox();Stitch::expanded=false;
            RECT overlap{};
            if(IsRectEmpty(&preview)||IntersectRect(&overlap,&preview,&Stitch::stripBox))return 823;
        }
        reversed.clear();
        Stitch::horizontal=axis;Stitch::reverse=true;
        if(!Stitch::turned.create(w,h))return 162;
        auto flipped=Stitch::rowsOf(current);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(flipped[y*w+x]!=transposed.pixels[(h-1-y)*w+x])return 163;
        Stitch::turned.clear();Stitch::reverse=Stitch::horizontal=false;
        set(at-70);
        if(!buf.rollback(transposed.pixels)||buf.h!=h+at-70||buf.rollback(transposed.pixels))return 164;
        auto again=buf.locate(transposed.pixels,old.pixels);
        if(again.distance!=70||!buf.append(old.pixels,again))return 165;
        for(int y=0;y<buf.h;y++)for(int x=0;x<w;x++)
            if(flat.pixels[axis?x*buf.h+y:y*w+x]!=buf.data[y*w+x])return 166;
        set(1800);
        if(buf.locate(old.pixels,transposed.pixels).distance)return 128;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            old.pixels[y*w+x]=pixel(x,40+y%16);
            transposed.pixels[y*w+x]=pixel(x,40+(y+4)%16);
        }
        if(buf.locate(old.pixels,transposed.pixels).distance)return 129;
        // A hover effect on a stationary list must not append a repeated
        // section. The only matching displacement would be 173 rows.
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            U c=pixel(x,40+y%173);
            old.pixels[y*w+x]=c;
            transposed.pixels[y*w+x]=(x>=90&&x<105&&y>=23&&y<124)?(c^0xffffff):c;
        }
        if(buf.locate(old.pixels,transposed.pixels).distance||
           buf.locate(transposed.pixels,old.pixels).distance)return 1128;
        // Text rows with uniform backgrounds, varying glyphs, spaces and a fixed header.
        auto writePage=[](Surface& s,int delta){
            PatBlt(s.dc,0,0,s.w,s.h,WHITENESS);SetBkMode(s.dc,TRANSPARENT);
            for(int row=0;row<25;row++){
                WCHAR msg[68];
                StringCchPrintfW(msg,68,L"%03d  %08x  %08x",row,UINT(row)*2246822519u,UINT(row+7)*19349663u);
                TextOutW(s.dc,7,20+row*23-delta,msg,lstrlenW(msg));
            }
            PatBlt(s.dc,0,0,s.w,20,WHITENESS);
            TextOutW(s.dc,7,2,L"fdSnap",6);GdiFlush();
        };
        writePage(old,0);writePage(transposed,92);
        if(buf.locate(old.pixels,transposed.pixels).distance!=92)return 167;
        buf.clear();current.clear();transposed.clear();old.clear();flat.clear();
    }
    screen=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance,nullptr);
    if(!screen||!frame.create(930,690)||!base.create(930,690))return 130;
    for(int y=0;y<frame.h;y++)for(int x=0;x<frame.w;x++)
        frame.pixels[y*frame.w+x]=blend(0xb2cbe4,0xfdf9f4,limit((y+x/4)*256/620,0,256));
    selected=true;region={74,56,856,414};tool=ShapeTool;lens();
    if(!strip.dc||!showPanel())return 131;
    if(panelControl({pane.left+154,pane.top+23})!=92||panelControl({pane.left+92,pane.top+137})!=101)return 132;
    hidePanel();
    auto mouse=[](UINT msg,int x,int y){captureProc(screen,msg,0,MAKELPARAM(x,y));};
    int bx=bar.left+5+buttonWidth/2,by=bar.top+buttonWidth/2;
    mouse(WM_LBUTTONDOWN,bx,by);mouse(WM_MOUSEMOVE,bx+buttonWidth,by);
    if(fabsf(heldAt-1)>.1f)return 151;
    mouse(WM_LBUTTONUP,bx+buttonWidth,by);
    if(tool!=ShapeTool)return 152;
    hidePanel();
    for(int i=0;i<Marks::Types;i++){
        Marks::type=i;Marks::ink=i%4;
        int x=120+i%5*145,y=100+i/5*152;
        mouse(WM_LBUTTONDOWN,x,y+68);mouse(WM_MOUSEMOVE,x+58,y+31);mouse(WM_LBUTTONUP,x+88,y);
        if(dragKind||!history.dc||!changed)return 133;
    }
    if(Marks::sequence!=2)return 134;
    Surface expected;
    if(!expected.take(frame,region))return 135;
    GdiFlush();
    for(int i=0;i<10;i++)if(!Marks::step(false))return 136;
    if(history.dc||Marks::sequence!=1)return 137;
    for(int i=0;i<10;i++)if(!Marks::step(true))return 138;
    for(int i=0;i<expected.h;i++)for(int j=0;j<expected.w;j++)
        if((expected.pixels[i*expected.w+j]&0xffffff)!=(frame.pixels[(i+region.top)*frame.w+region.left+j]&0xffffff))return 139;
    expected.clear();
    Marks::type=Marks::Arrow;Marks::ink=1;tool=ShapeTool;lens();
    if(!showPanel())return 140;
    Surface scene;if(!scene.create(frame.w,frame.h))return 141;
    present(scene.dc,frame.bounds());
    if(!dump(scene,L"fdSnap-shapes.png"))return 142;
    scene.clear();hidePanel();
    tool=Mask;style=0;diam=32;
    mouse(WM_LBUTTONDOWN,130,115);mouse(WM_LBUTTONUP,255,115);
    imageEdit.turns=1;imageEdit.radius=9;
    if(!Pins::selection()||Pins::count!=1)return 143;
    HWND w=Pins::windows[0];
    auto pin=(Pins::Pin*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!pin||pin->image.w!=hgt(region)||pin->image.h!=wid(region)||pin->text||pin->image.pixels[0])return 144;
    int k=(200-region.left)*pin->image.w+(region.bottom-1-115);
    if(pin->image.pixels[k]!=0xff24262a)return 145;
    if(Pins::dockAxis(-1915,300,-1920,0,10)!=-1910||Pins::dockAxis(-308,300,-1920,0,10)!=-310||
       Pins::dockAxis(-730,300,-1920,0,10)!=-730)return 453;
    RECT initial{};GetWindowRect(w,&initial);
    POINT at{initial.left+wid(initial)/3,initial.top+hgt(initial)/3};
    auto spin=[&](int delta){SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),MAKELPARAM(at.x,at.y));};
    double beforeZoom=pin->zoom;
    spin(30);if(pin->zoom<=beforeZoom||pin->zoom>=beforeZoom*1.12)return 454;
    spin(-30);
    for(int cycle=0;cycle<12;cycle++){spin(120);spin(-120);}
    RECT after{};GetWindowRect(w,&after);
    if(!EqualRect(&initial,&after)||fabs(pin->zoom-beforeZoom)>.0001||pin->image.pixels[k]!=0xff24262a)return 455;
    // Test the pointer near the far edge where independent rounding of
    // the window size and the pointer offset used to drift by a pixel.
    POINT edge{initial.right-2,initial.bottom-3};
    double sx=(edge.x-initial.left+.5)/wid(initial),sy=(edge.y-initial.top+.5)/hgt(initial);
    for(int step=0;step<60;step++){
        pin->resize(edge,step<30?1.013:1./1.013);
        GetWindowRect(w,&after);
        if(fabs(edge.x+.5-after.left-sx*wid(after))>.50001||
           fabs(edge.y+.5-after.top-sy*hgt(after))>.50001)return 891;
    }
    if(!EqualRect(&initial,&after))return 892;
    replayClock=1;
    spin(120);
    if(!pin->zooming||pin->goal<=beforeZoom)return 786;
    pin->advance(pin->clock+16);
    if(pin->zoom<=beforeZoom||pin->zoom>=pin->goal)return 787;
    spin(120);pin->advance(pin->clock+48);
    if(fabs(pin->goal-beforeZoom*1.12*1.12)>.00001)return 788;
    spin(-240);
    if(pin->speed>0)return 893;
    for(int i=0;i<22&&pin->zooming;i++)pin->advance(pin->clock+16);
    GetWindowRect(w,&after);
    if(pin->zooming||fabs(pin->zoom-beforeZoom)>.000001||!EqualRect(&initial,&after))return 789;
    spin(120);pin->resetView(at);replayClock=0;
    if(pin->zooming||pin->zoom!=1)return 790;
    // Exercise actual key routing without depending on physical modifier state.
    using namespace Keys;
    UINT oldKeys[]={items[PinZoomIn].value,items[PinZoomOut].value,items[PinReset].value};
    items[PinZoomIn].value=VK_F6;items[PinZoomOut].value=VK_F7;items[PinReset].value=VK_F8;
    auto keyZoom=[&](UINT vk){SendMessageW(w,WM_KEYDOWN,vk,0);};
    for(int cycle=0;cycle<12;cycle++){
        keyZoom(VK_F6);if(pin->zoom<=beforeZoom)return 611;
        SendMessageW(w,WM_KEYDOWN,VK_F6,1LL<<30);
        keyZoom(VK_F7);keyZoom(VK_F7);
    }
    GetWindowRect(w,&after);
    if(!EqualRect(&initial,&after)||fabs(pin->zoom-beforeZoom)>.0001)return 612;
    pin->selecting=true;keyZoom(VK_F6);pin->selecting=false;
    if(fabs(pin->zoom-beforeZoom)>.0001)return 613;
    double oldZoom=pin->zoom;
    SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(170,175));
    if(pin->zoom<=oldZoom)return 146;
    SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,-WHEEL_DELTA),MAKELPARAM(170,175));
    if(pin->opacity>=255)return 147;
    double current=pin->zoom;
    SendMessageW(w,WM_KEYDOWN,'R',0);
    if(pin->zoom>=current||!pin->savedZoom)return 153;
    SendMessageW(w,WM_KEYDOWN,'R',0);
    if(pin->zoom!=current)return 154;
    keyZoom('R');
    MONITORINFO work{sizeof work};
    if(!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&work))return 632;
    SetWindowPos(w,nullptr,work.rcWork.left,work.rcWork.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    keyZoom(VK_F8);
    GetWindowRect(w,&after);
    if(after.left<work.rcWork.left||after.top<work.rcWork.top)return 633;
    if(pin->opacity!=255||pin->zoom!=1||pin->savedZoom||pin->image.pixels[k]!=0xff24262a)return 614;
    items[PinZoomIn].value=oldKeys[0];items[PinZoomOut].value=oldKeys[1];items[PinReset].value=oldKeys[2];
    Pins::passthrough(w,true);
    if(!(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT))return 157;
    Pins::recall();
    if(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT)return 158;
    pin->transform(1,false,false);pin->transform(3,false,false);
    pin->transform(0,true,false);pin->transform(0,true,false);
    if(pin->image.pixels[k]!=0xff24262a||pin->image.pixels[0])return 159;
    pin->modeChange(2);pin->resize({0,0},1,true);
    U prior=pin->image.pixels[44*pin->image.w+44];
    if(!pin->beginLine({6,6}))return 168;
    pin->extend({110,110});pin->drawing=false;
    if(pin->image.pixels[44*pin->image.w+44]!=0xff24262a||pin->image.pixels[0])return 169;
    pin->undoLine(false);
    if(pin->image.pixels[44*pin->image.w+44]!=prior)return 170;
    pin->undoLine(true);
    if(pin->image.pixels[44*pin->image.w+44]!=0xff24262a)return 171;
    SendMessageW(w,WM_KEYDOWN,VK_ESCAPE,0);
    if(pin->mode||!IsWindow(w))return 172;
    // Exercise real pin coordinates at three scales. A repeated event or
    // release must not darken edges, or fill transparent rounded corners.
    pin->modeChange(1);
    int savedThickness=thickness;thickness=4;
    for(int scale=2;scale<=4;scale++){
        pin->resize({0,0},scale*.5,true);
        RECT size{};GetClientRect(w,&size);
        if(wid(size)!=int(pin->image.w*scale*.5+.5))return 1110;
        Surface priorInk;
        if(!priorInk.take(pin->image,pin->image.bounds()))return 1111;
        int bytes=pin->image.w*pin->image.h*4;
        for(int pass=0;pass<2;pass++){
            SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(0,0));
            for(int i=1;i<=85*scale/2;i++){
                LPARAM pos=MAKELPARAM(i,i*7/9);
                SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,pos);
                if(pass)SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,pos);
            }
            SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(85*scale/2,85*scale/2*7/9));
            GdiFlush();
            if(pin->drawing||pin->pen||pin->image.pixels[0]||
               !memcmp(priorInk.pixels,pin->image.pixels,bytes))return 1112;
            for(int i=0;i<bytes/4;i++)
                if((priorInk.pixels[i]^pin->image.pixels[i])&0xff000000)return 1113;
            if(pass){if(memcmp(expected.pixels,pin->image.pixels,bytes))return 1114;}
            else if(!expected.take(pin->image,pin->image.bounds()))return 1115;
            GdiFlush();pin->undoLine(false);
            if(memcmp(priorInk.pixels,pin->image.pixels,bytes))return 1116;
        }
        priorInk.clear();expected.clear();
    }
    thickness=savedThickness;pin->resize({0,0},1,true);pin->modeChange(1);
    bool priorText=automaticText;automaticText=true;
    auto result=makeWords();if(!result||!result->items.reserve(0))return 502;
    pin->readId=-72;Pins::readFailed(-71);if(pin->readId!=-72)return 503;
    Pins::readFailed(-72);if(pin->readId)return 504;
    result->id=pin->readId=-73;pin->forget();
    if(Pins::receive(result)||pin->text)return 505;
    result->id=pin->readId=-74;
    if(!Pins::receive(result)||pin->text!=result||pin->readId)return 506;
    SendMessageW(w,WM_KEYDOWN,VK_ESCAPE,0);
    Surface note;Words* originalText=nullptr;
    constexpr WCHAR noteText[]=L"fdSnap 2026  Windows 11\n\n中英文  https://example.com/?a=1\r\n"
        L"Automatic wrapping must preserve the original text,  multiple spaces and punctuation exactly.\r\n";
    int len=lstrlenW(noteText);
    automaticText=false;
    if(!Pins::textSurface(note,noteText,len,144,originalText)||!originalText||!originalText->verbatim||
       originalText->count<4||!dump(note,L"fdSnap-note.png"))return 791;
    WCHAR exactText[512]{};int tail=TextRange::tail(*originalText);
    if(TextRange::extract(originalText,tail,0)!=len||TextRange::extract(originalText,tail,0,exactText)!=len||
       lstrcmpW(exactText,noteText))return 792;
    for(int i=0;i<6;i++){
        auto rc=TextRange::bounds(*originalText,0,i,i);
        if(TextRange::locate(originalText,{(rc.left+rc.right)/2,rc.top+2},false)!=i)return 793;
    }
    if(!Pins::create(note,{96,96},0,false,originalText,false))return 794;
    auto notePin=(Pins::Pin*)GetWindowLongPtrW(Pins::windows[0],GWLP_USERDATA);
    if(!notePin||!notePin->text)return 795;
    if(notePin->readable()||notePin->find({20,20},true)>=0)return 941;
    automaticText=true;Pins::refreshText();
    if(!notePin->readable()||notePin->text!=originalText||notePin->readId)return 942;
    RECT beforeDrag{},afterDrag{};
    HWND noteWindow=notePin->window;
    GetWindowRect(noteWindow,&beforeDrag);
    RECT startBox=notePin->text->items[0].r;
    int startY=(startBox.top+startBox.bottom)/2;
    SendMessageW(noteWindow,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(startBox.left-4,startY));
    if(!notePin->selecting||notePin->moving)return 815;
    for(int dx=1;dx<=110;dx+=3)SendMessageW(noteWindow,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(startBox.left+dx,startY));
    SendMessageW(noteWindow,WM_LBUTTONUP,0,MAKELPARAM(startBox.left+110,startY));
    GetWindowRect(noteWindow,&afterDrag);
    if(!EqualRect(&beforeDrag,&afterDrag)||notePin->start!=0||notePin->end<=0)return 816;
    HMENU textActions=Pins::contextMenu(notePin);
    bool hasActions=GetMenuState(textActions,15,MF_BYCOMMAND)!=UINT(-1)&&
                    GetMenuState(textActions,16,MF_BYCOMMAND)!=UINT(-1)&&
                    GetMenuState(textActions,17,MF_BYCOMMAND)!=UINT(-1);
    DestroyMenu(textActions);
    if(!hasActions)return 943;
    automaticText=false;Pins::refreshText();
    if(notePin->start>=0||notePin->end>=0||notePin->canJoin()||notePin->readable())return 944;
    automaticText=true;Pins::refreshText();
    if(notePin->text!=originalText||TextRange::extract(notePin->text,0,tail,exactText)!=len||
       lstrcmpW(exactText,noteText))return 945;
    Surface enlarged;
    if(!enlarged.create(notePin->image.w*2,notePin->image.h*2)||
       !Pins::renderNote(enlarged.dc,enlarged.bounds(),notePin->text,2)||
       !dump(enlarged,L"fdSnap-note-2x.png"))return 796;
    enlarged.clear();
    if(!notePin->beginLine({20,20})||notePin->text)return 797;
    Pins::refreshText();
    if(notePin->text||notePin->readable())return 946;
    DestroyWindow(notePin->window);
    automaticText=priorText;
    Surface sample;
    if(!Pins::swatch(sample,L"#3AF",4))return 178;
    GdiFlush();if((sample.pixels[0]&0xffffff)!=0x33aaff)return 179;
    sample.clear();
    if(Pins::swatch(sample,L"#xeefff",7)||!Pins::swatch(sample,L"#ff3355",7))return 155;
    GdiFlush();if((sample.pixels[0]&0xffffff)!=0xff3355)return 156;
    sample.clear();
    if(Pins::count||Pins::pixels||IsWindow(w))return 148;
    for(int i=0;i<75;i++)if(!Marks::commit(0,Marks::items[0]))return 149;
    if(Marks::older.n!=Marks::undoDepth)return 150;
    closeCapture();DestroyWindow(screen);screen=nullptr;
    return 0;
}
