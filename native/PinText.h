#pragma once
namespace Pins {
// At rest draw glyphs at the new resolution without resampling the card.
// This layout is only valid until the first image edit or text invalidation.
bool renderNote(HDC dc,RECT bounds,Words* source,double zoom){
    if(!source||!source->note||int64_t(wid(bounds))*hgt(bounds)>4194304||
       !typeLayer.prepare()||FAILED(typeLayer.target->BindDC(dc,&bounds)))return false;
    auto color=[](U c)->D2D1_COLOR_F{return {float((c>>16)&255)/255,float((c>>8)&255)/255,float(c&255)/255,1};};
    auto t=typeLayer.target;
    auto paper=color(source->paper);
    float pad=zoom>0?float(round(source->pad*zoom)/zoom):float(source->pad);
    D2D1_MATRIX_3X2_F prior,scale{float(zoom),0,0,float(zoom),0,0};
    t->GetTransform(&prior);
    t->BeginDraw();t->Clear(&paper);t->SetTransform(&scale);
    typeLayer.brush->SetColor(color(source->ink));
    t->DrawTextLayout({pad,pad},source->note,typeLayer.brush,D2D1_DRAW_TEXT_OPTIONS_NONE);
    t->SetTransform(&prior);
    return SUCCEEDED(t->EndDraw());
}
// Render and hit-test the same layout. A visual wrap never inserts a
// character into the copied string. Explicit blank lines stay intact.
Words* mapText(IDWriteTextLayout* layout,LPCWSTR s,int length,int pad){
    DWRITE_TEXT_METRICS box{};
    if(FAILED(layout->GetMetrics(&box))||!box.lineCount||box.lineCount>UINT(length+1))return nullptr;
    auto rows=(DWRITE_LINE_METRICS*)HeapAlloc(GetProcessHeap(),0,box.lineCount*sizeof(DWRITE_LINE_METRICS));
    if(!rows)return nullptr;
    UINT lines=0;
    auto out=makeWords();
    bool ok=out&&SUCCEEDED(layout->GetLineMetrics(rows,box.lineCount,&lines));
    if(ok){
        out->verbatim=true;
        out->advances=(UINT16*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,length*sizeof(UINT16));
        out->literal=(WCHAR*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(length+1)*sizeof(WCHAR));
        out->length=length;
        ok=out->advances&&out->literal;
        if(ok)CopyMemory(out->literal,s,length*sizeof(WCHAR));
    }
    int offset=0,line=0;
    for(UINT i=0;ok&&i<lines;i++){
        auto& row=rows[i];
        int stop=offset+int(row.length-row.newlineLength);
        if(stop>length||offset>stop){ok=false;break;}
        while(offset<stop){
            if(!out->items.reserve(out->count)){ok=false;break;}
            Word& w=out->items[out->count++];
            w.line=line;w.source=offset;
            int end=lo(stop,offset+256);
            if(end<stop&&s[end-1]>=0xd800&&s[end-1]<=0xdbff)--end;
            w.n=end-offset;CopyMemory(w.text,s+offset,w.n*sizeof(WCHAR));
            float left=1e9f,right=0;
            for(int j=offset;j<end;j++){
                DWRITE_HIT_TEST_METRICS cell{};float x,y;
                if(FAILED(layout->HitTestTextPosition(j,FALSE,&x,&y,&cell))){ok=false;break;}
                left=fminf(left,cell.left);right=fmaxf(right,cell.left+cell.width);
                out->advances[j]=UINT16(limit(int(cell.width*64+.5f),0,65535));
                w.r.top=pad+LONG(floorf(cell.top));w.r.bottom=pad+LONG(ceilf(cell.top+cell.height));
            }
            if(!ok)break;
            w.r.left=pad+LONG(floorf(left));w.r.right=hi(w.r.left+1,pad+LONG(ceilf(right)));
            offset=end;
        }
        offset+=row.newlineLength;
        if(row.newlineLength)line++;
    }
    HeapFree(GetProcessHeap(),0,rows);
    if(!ok||offset!=length||!out->count)discardWords(out);
    return out;
}
bool textSurface(Surface& img,LPCWSTR s,int n,int dpi,Words*& known){
    if(!s||n<1||n>8192||!typeLayer.prepare())return false;
    int size=MulDiv(16,dpi,96),pad=MulDiv(14,dpi,96);
    IDWriteTextFormat* face=nullptr;
    if(FAILED(typeLayer.writer->CreateTextFormat(L"Microsoft YaHei UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"zh-CN",&face)))return false;
    face->SetWordWrapping(DWRITE_WORD_WRAPPING_EMERGENCY_BREAK);
    IDWriteTextLayout* layout=nullptr;
    HRESULT hr=typeLayer.writer->CreateTextLayout(s,n,face,float(MulDiv(560,dpi,96)),16000.f,&layout);
    face->Release();
    if(FAILED(hr))return false;
    DWRITE_TEXT_METRICS box{};
    bool ok=SUCCEEDED(layout->GetMetrics(&box));
    int width=hi(size,int(ceilf(box.widthIncludingTrailingWhitespace))+2);
    int height=hi(size,int(ceilf(box.height))+2);
    ok=ok&&height+2*pad<=16000&&int64_t(width)*height<=8388608&&img.create(width+2*pad,height+2*pad);
    if(ok){
        U paper=Theme::tint(0xfafaf9,5);
        for(int i=0;i<img.w*img.h;i++)img.pixels[i]=paper;
        ok=typeLayer.paragraph(img,{pad,pad,pad+width,pad+height},s,size,Theme::ink(0x262931),layout);
        // This is also the source layout for crisp zoom. Toggling OCR must
        // never replace an existing note's original characters with guesses.
        if(ok)known=mapText(layout,s,n,pad);
        if(known){
            known->note=layout;layout->AddRef();known->pad=pad;
            known->paper=paper;known->ink=Theme::ink(0x262931);
        }
        if(!ok)img.clear();
    }
    layout->Release();
    return ok;
}
}
