#pragma once
// The UI thread batches labels after every material and icon. Bind only the affected surface.
struct TypeLayer {
    ID2D1Factory* factory=nullptr;
    IDWriteFactory* writer=nullptr;
    ID2D1DCRenderTarget* target=nullptr;
    ID2D1SolidColorBrush* brush=nullptr;
    IDWriteRenderingParams* params=nullptr;
    IDWriteTextFormat* formats[2][72]{};
    struct Run {RECT bounds;int size;U color;UINT align;bool bold;WCHAR text[1024];};
    static constexpr int maxRuns=64;
    Run runs[maxRuns]{};
    int used=0;
    bool verified=false;
    // A private collection keeps UI assets out of the user's font list.
    // Resolve fonts from the executable, even when started via the tray or installer.
    IDWriteFontCollection1* local=nullptr;
    void loadFaces(){
        IDWriteFactory3* api=nullptr;
        if(FAILED(writer->QueryInterface(__uuidof(IDWriteFactory3),(void**)&api)))return;
        IDWriteFontSetBuilder* builder=nullptr;
        IDWriteFontSet* set=nullptr;
        bool ok=SUCCEEDED(api->CreateFontSetBuilder(&builder));
        WCHAR path[kMax]{};
        DWORD n=GetModuleFileNameW(nullptr,path,kMax);
        auto leaf=n&&n<kMax?wcsrchr(path,L'\\'):nullptr;
        const WCHAR* files[]={L"\\assets\\fdSans.ttf",L"\\assets\\fdSans-SemiBold.ttf"};
        for(auto name:files){
            if(!ok||!leaf||FAILED(StringCchCopyW(leaf,kMax-(leaf-path),name))){ok=false;break;}
            IDWriteFontFaceReference* ref=nullptr;
            ok=SUCCEEDED(api->CreateFontFaceReference(path,nullptr,0,DWRITE_FONT_SIMULATIONS_NONE,&ref))
                && SUCCEEDED(builder->AddFontFaceReference(ref));
            if(ref)ref->Release();
        }
        if(ok&&SUCCEEDED(builder->CreateFontSet(&set))&&set->GetFontCount()==2){
            if(SUCCEEDED(api->CreateFontCollectionFromFontSet(set,&local))){
                BOOL found=FALSE;UINT32 family=0;
                if(FAILED(local->FindFamilyName(L"fd Sans",&family,&found))||!found){
                    local->Release();local=nullptr;
                }
            }
        }
        if(set)set->Release();
        if(builder)builder->Release();
        api->Release();
    }
    void release(){
        if(brush)brush->Release();brush=nullptr;
        if(target)target->Release();target=nullptr;
        for(auto& list:formats)for(auto& f:list){if(f)f->Release();f=nullptr;}
        if(local)local->Release();local=nullptr;
        if(params)params->Release();params=nullptr;
        if(writer)writer->Release();writer=nullptr;
        if(factory)factory->Release();factory=nullptr;
        used=0;
    }
    bool prepare(){
        if(target&&brush)return true;
        if(!factory&&FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,__uuidof(ID2D1Factory),nullptr,(void**)&factory)))return false;
        if(!writer&&FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)&writer)))return false;
        if(!local)loadFaces();
        if(!params){
            IDWriteFactory2* modern=nullptr;
            if(SUCCEEDED(writer->QueryInterface(__uuidof(IDWriteFactory2),(void**)&modern))){
                IDWriteRenderingParams2* tuned=nullptr;
                if(SUCCEEDED(modern->CreateCustomRenderingParams(1.9f,.4f,.55f,0.f,DWRITE_PIXEL_GEOMETRY_FLAT,
                    DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,DWRITE_GRID_FIT_MODE_ENABLED,&tuned)))params=tuned;
                modern->Release();
            }
            if(!params)writer->CreateCustomRenderingParams(1.9f,.4f,0.f,DWRITE_PIXEL_GEOMETRY_FLAT,
                DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,&params);
        }
        D2D1_RENDER_TARGET_PROPERTIES p{};
        p.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;p.dpiX=p.dpiY=96;
        p.pixelFormat={DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE};
        if(!target&&FAILED(factory->CreateDCRenderTarget(&p,&target)))return false;
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        if(params)target->SetTextRenderingParams(params);
        D2D1_COLOR_F color{0,0,0,1};
        return SUCCEEDED(target->CreateSolidColorBrush(&color,nullptr,&brush));
    }
    // The annotation uses the full system family with multilingual fallback.
    // Rasterize only its ink coverage, so the background is never resampled.
    bool paragraph(Surface& dest,RECT area,LPCWSTR text,int size,U ink,IDWriteTextLayout* cached=nullptr){
        RECT clip{},all=dest.bounds();
        if(!IntersectRect(&clip,&all,&area)||!prepare())return false;
        IDWriteTextFormat* face=nullptr;IDWriteTextLayout* layout=nullptr;
        bool ok=true;
        if(cached){layout=cached;layout->AddRef();}
        else{
        ok=SUCCEEDED(writer->CreateTextFormat(L"Microsoft YaHei UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"zh-CN",&face));
        if(ok)ok=SUCCEEDED(writer->CreateTextLayout(text,lstrlenW(text),face,float(wid(clip)),float(hgt(clip)),&layout));
        if(face)face->Release();
        }
        if(!ok)return false;
        DWRITE_TEXT_METRICS bounds{};Surface mask;
        ok=SUCCEEDED(layout->GetMetrics(&bounds));
        int width=lo(wid(clip),int(ceilf(bounds.left+bounds.widthIncludingTrailingWhitespace))+size);
        int height=lo(hgt(clip),int(ceilf(bounds.height))+size);
        ok=ok&&int64_t(width)*height<=8388608&&mask.create(width,height);
        if(ok){
            RECT tile=mask.bounds();
            ok=SUCCEEDED(target->BindDC(mask.dc,&tile));
        }
        if(ok){
            const D2D1_COLOR_F paper{1,1,1,1},black{0,0,0,1};
            target->BeginDraw();target->Clear(&paper);brush->SetColor(&black);
            target->DrawTextLayout({0,0},layout,brush,D2D1_DRAW_TEXT_OPTIONS_CLIP);
            ok=SUCCEEDED(target->EndDraw());
        }
        layout->Release();
        if(ok){
            GdiFlush();
            for(int j=0;j<height;j++){
                auto dst=dest.pixels+(clip.top+j)*dest.w+clip.left;
                for(int i=0;i<width;i++){
                    int a=255-(mask.pixels[j*width+i]&255);
                    if(a)dst[i]=a==255?ink:blend(dst[i],ink,a);
                }
            }
        }
        mask.clear();return ok;
    }
    void add(RECT bounds,LPCWSTR text,int size,U color,bool bold=false,UINT align=DT_LEFT){
        if(used>=maxRuns)return;
        Run& a=runs[used++];a.bounds=bounds;a.size=limit(size,9,71);
        a.color=color;a.bold=bold;a.align=align;StringCchCopyW(a.text,1024,text);
    }
    void flush(HDC dc,RECT zone,bool whiteAtlas=false){
        if(!used)return;
        bool ok=prepare()&&SUCCEEDED(target->BindDC(dc,&zone));
        ID2D1Bitmap* background=nullptr;
        if(ok&&!whiteAtlas){
            // BindDC doesn't preserve the target pixels. Copy just this clipped UI area.
            GdiFlush();DIBSECTION dib{};
            ok=GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(dib),&dib)==sizeof(dib)&&
               dib.dsBm.bmBits&&dib.dsBm.bmBitsPixel==32&&zone.top>=0&&zone.left>=0&&
               zone.bottom<=dib.dsBm.bmHeight&&zone.right<=dib.dsBm.bmWidth;
            if(ok){
                D2D1_BITMAP_PROPERTIES props={{DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE},96,96};
                BYTE* start=(BYTE*)dib.dsBm.bmBits+zone.top*dib.dsBm.bmWidthBytes+zone.left*4;
                D2D1_SIZE_U size{(UINT32)wid(zone),(UINT32)hgt(zone)};
                ok=SUCCEEDED(target->CreateBitmap(size,start,dib.dsBm.bmWidthBytes,&props,&background));
            }
        }
        if(ok){
            target->BeginDraw();
            if(whiteAtlas){
                const D2D1_COLOR_F paper{1,1,1,1};
                target->Clear(&paper);
            }else target->DrawBitmap(background,nullptr,1.f,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR,nullptr);
            for(int i=0;i<used;i++){
                Run& a=runs[i];auto& f=formats[a.bold][a.size];
                if(!f){
                    if(FAILED(writer->CreateTextFormat(local?L"fd Sans":L"Microsoft YaHei UI",local,a.bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,
                        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,(FLOAT)a.size,L"zh-CN",&f))){ok=false;break;}
                    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};IDWriteInlineObject* dots=nullptr;
                    if(SUCCEEDED(writer->CreateEllipsisTrimmingSign(f,&dots))){f->SetTrimming(&trim,dots);dots->Release();}
                }
                f->SetTextAlignment(a.align==DT_CENTER?DWRITE_TEXT_ALIGNMENT_CENTER:a.align==DT_RIGHT?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);
                D2D1_COLOR_F color{((a.color>>16)&255)/255.f,((a.color>>8)&255)/255.f,(a.color&255)/255.f,1.f};brush->SetColor(&color);
                RECT b=a.bounds;OffsetRect(&b,-zone.left,-zone.top);
                D2D1_RECT_F rect{(FLOAT)b.left,(FLOAT)b.top,(FLOAT)b.right,(FLOAT)b.bottom};
                target->DrawText(a.text,lstrlenW(a.text),f,&rect,brush,D2D1_DRAW_TEXT_OPTIONS_CLIP,DWRITE_MEASURING_MODE_NATURAL);
            }
            if(FAILED(target->EndDraw(nullptr,nullptr)))ok=false;
        }
        if(background)background->Release();
        verified=ok;
        if(!ok){
            if(whiteAtlas)FillRect(dc,&zone,(HBRUSH)GetStockObject(WHITE_BRUSH));
            for(int i=0;i<used;i++){
                auto& a=runs[i];HFONT face=CreateFontW(-a.size,0,0,0,a.bold?FW_BOLD:FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
                auto old=SelectObject(dc,face);SetBkMode(dc,TRANSPARENT);
                SetTextColor(dc,RGB((a.color>>16)&255,(a.color>>8)&255,a.color&255));
                DrawTextW(dc,a.text,-1,&a.bounds,DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|a.align);
                SelectObject(dc,old);DeleteObject(face);
            }
            release();
        }
        used=0;
    }
} typeLayer;
