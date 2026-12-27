#pragma once
// Accent colors only affect UI. Never route an image, a mark or a cover through this palette.
U blend(U,U,int);
namespace Theme {
constexpr U graphite=0x292a30;
constexpr U defaults[]={0x216cd2,0x128577,0x8756cc,0xc37a21,0x465ed4,0x227eae};
constexpr LPCWSTR names[]={L"海蓝",L"松绿",L"藤紫",L"琥珀",L"靛青",L"湖蓝"};
constexpr int count=ARRAYSIZE(defaults);
U colors[count]={defaults[0],defaults[1],defaults[2],defaults[3],defaults[4],defaults[5]};
int slot=-1;
struct Tone {
    U source=graphite,primary=graphite,ink=graphite,pale=0xffffff;
    bool enabled=false;
};
Tone tone;
float light(U rgb){
    auto linear=[](U v){float f=(v&255)/255.f;return f<=.04045f?f/12.92f:powf((f+.055f)/1.055f,2.4f);};
    return .2126f*linear(rgb>>16)+.7152f*linear(rgb>>8)+.0722f*linear(rgb);
}
Tone make(U rgb){
    // Keep the exact swatch. Derive accessible variants once when the selection changes.
    auto shade=[&](U target,float bound){
        auto ok=[&](U c){return target?light(c)>=bound:light(c)<=bound;};
        if(ok(rgb))return rgb;
        int l=0,h=256;
        while(l+1<h){int m=(l+h)/2;if(ok(blend(rgb,target,m)))h=m;else l=m;}
        return blend(rgb,target,h);
    };
    return {rgb,shade(0,.129f),shade(0,.079f),shade(0xffffff,.68f),true};
}
void select(int index){
    slot=index>=0&&index<count?index:-1;
    tone=slot<0?Tone{}:make(colors[slot]);
}
U primary(U base){return tone.enabled?tone.primary:base;}
U ink(U base,bool dark=false){return !tone.enabled?base:dark?tone.pale:tone.ink;}
U tint(U base,int weight,bool dark=false){
    return tone.enabled?blend(base,dark?tone.pale:tone.primary,weight):base;
}
COLORREF brush(U c){return RGB(c>>16,(c>>8)&255,c&255);}
Color paint(U c,int alpha=255){return Color((U(alpha)<<24)|c);}
Color textSelection(){return paint(primary(0x7285a4),90);}
// Keep the selection on the committed swatch. The moving lens is drawn
// before this glyph and never carries a duplicate swatch or dark ring.
void check(Graphics& g,U color,float x,float y,float scale){
    Pen pen(paint(light(color)>.179f?0x13151a:0xffffff),2*scale);
    pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);pen.SetLineJoin(LineJoinRound);
    PointF path[]={{x-4.5f*scale,y},{x-scale,y+3.1f*scale},{x+5*scale,y-3.3f*scale}};
    g.DrawLines(&pen,path,3);
}
void read(LPCWSTR file){
    for(int i=0;i<count;i++){
        WCHAR key[]={L'a',WCHAR('0'+i),0};
        UINT v=GetPrivateProfileIntW(L"appearance",key,defaults[i],file);
        colors[i]=v<=0xffffff?v:defaults[i];
    }
    select(int(GetPrivateProfileIntW(L"appearance",L"accent",-1,file)));
}
bool write(WCHAR* dst,size_t n){
    WCHAR line[48];
    if(FAILED(StringCchPrintfW(line,48,L"[appearance]\r\naccent=%d\r\n",slot))||
       FAILED(StringCchCatW(dst,n,line)))return false;
    for(int i=0;i<count;i++){
        if(FAILED(StringCchPrintfW(line,48,L"a%d=%u\r\n",i,colors[i]))||
           FAILED(StringCchCatW(dst,n,line)))return false;
    }
    return true;
}
}
