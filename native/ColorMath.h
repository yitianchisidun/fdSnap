#pragma once
namespace Ink {
constexpr U defaults[]={0xe34d39,0x2474d9,0x278458,0xf2a413,0x202125,0xffffff};
U wells[6]={defaults[0],defaults[1],defaults[2],defaults[3],defaults[4],defaults[5]};
constexpr U maskDefaults[]={0x24262a,0xf7f7f5,0x4e637e,0xa6bbce,0x121212,0xffffff};
U covers[6]={maskDefaults[0],maskDefaults[1],maskDefaults[2],maskDefaults[3],maskDefaults[4],maskDefaults[5]};
int maskIndex=0;
bool covering=false,appearance=false;
U solid(){return style==3?maskDefaults[1]:style==0?maskDefaults[0]:covers[maskIndex];}
void read(LPCWSTR file){
    maskIndex=limit(GetPrivateProfileIntW(L"colors",L"cover",0,file),0,5);
    for(int i=0;i<6;i++){
        WCHAR name[]={L'c',WCHAR('0'+i),0};
        UINT value=GetPrivateProfileIntW(L"colors",name,defaults[i],file);
        wells[i]=value<=0xffffff?value:defaults[i];
        name[0]=L'm';value=GetPrivateProfileIntW(L"colors",name,maskDefaults[i],file);
        covers[i]=value<=0xffffff?value:maskDefaults[i];
    }
}
bool write(WCHAR* dst,size_t n){
    WCHAR block[256];
    return SUCCEEDED(StringCchPrintfW(block,256,L"[colors]\r\nc0=%u\r\nc1=%u\r\nc2=%u\r\nc3=%u\r\nc4=%u\r\nc5=%u\r\ncover=%d\r\nm0=%u\r\nm1=%u\r\nm2=%u\r\nm3=%u\r\nm4=%u\r\nm5=%u\r\n",
        wells[0],wells[1],wells[2],wells[3],wells[4],wells[5],maskIndex,
        covers[0],covers[1],covers[2],covers[3],covers[4],covers[5]))&&SUCCEEDED(StringCchCatW(dst,n,block));
}
U rgb(float h,float s,float v){
    float t=h*6;
    auto channel=[&](float offset){
        float p=t+offset;if(p>=6)p-=6;
        float a=fminf(1,fmaxf(0,fabsf(p-3)-1));
        return U(v*(1-s*(1-a))*255+.5f);
    };
    return channel(0)<<16|channel(4)<<8|channel(2);
}
struct HSV {
    float h=0,s=0,v=1;
    void set(U value){
        int r=(value>>16)&255,g=(value>>8)&255,b=value&255;
        int top=hi(r,hi(g,b)),delta=top-lo(r,lo(g,b));
        v=top/255.f;s=top?float(delta)/top:0;
        if(!delta)return;
        h=(top==r?float(g-b)/delta:top==g?2+float(b-r)/delta:4+float(r-g)/delta)/6.f;
        if(h<0)h+=1;
    }
    U color()const{return rgb(h,s,v);}
};
bool parse(const WCHAR* text,U& color){
    if(*text=='#')text++;
    int n=lstrlenW(text);if(n!=3&&n!=6)return false;
    U result=0;
    for(int i=0;i<n;i++){
        int c=text[i];
        if(c>='a'&&c<='f')c-=32;
        if(c>='0'&&c<='9')c-='0';
        else if(c>='A'&&c<='F')c=c-'A'+10;
        else return false;
        result=n==3?(result<<8)|(c*17):(result<<4)|c;
    }
    color=result;return true;
}
// The clipboard can hold a non-terminated allocation. Inspect a bounded
// string only and leave the active swatch intact on any syntax error.
bool parseClipboard(LPCWSTR src,size_t capacity,U& color){
    if(!src)return false;
    size_t n=0;
    while(n<capacity&&n<64&&src[n])++n;
    if(n==capacity||n>=64)return false;
    auto space=[](WCHAR c){return c==' '||c=='\t'||c=='\n'||c=='\r';};
    while(n&&space(src[n-1]))--n;
    while(n&&space(*src)){++src;--n;}
    if(n<=7){
        WCHAR hexText[8]{};
        CopyMemory(hexText,src,n*sizeof(WCHAR));
        return parse(hexText,color);
    }
    if(CompareStringOrdinal(src,4,L"rgb(",4,TRUE)!=CSTR_EQUAL)return false;
    auto p=src+4,end=src+n;
    auto skip=[&](){while(p<end&&space(*p))++p;};
    U result=0;
    for(int i=0;i<3;i++){
        skip();
        int value=0,digits=0;
        while(p<end&&*p>='0'&&*p<='9'){
            if(++digits>3)return false;
            value=value*10+(*p++-'0');
        }
        if(!digits||value>255)return false;
        result=(result<<8)|value;
        skip();
        if(p==end||*p++!=(i==2?')':','))return false;
    }
    if(p!=end)return false;
    color=result;return true;
}
HWND dialog=nullptr,owner=nullptr;
U draft[6]{};
int index=0;
bool picking=false;
POINT sampleAt{};
int active(bool mask=false){
    if(owner&&!appearance&&mask==covering)return index;
    if(!mask)return markInk;
    if(style==4)return maskIndex;
    if(style==0||style==3)for(int i=0;i<6;i++)if(covers[i]==solid())return i;
    return -1;
}
int checkedWell(bool mask);
U atWell(int i,bool mask=false){return owner&&!appearance&&mask==covering?draft[i]:mask?covers[i]:wells[i];}
U current(bool mask=false){
    int i=active(mask);
    return i<0?solid():atWell(i,mask);
}
bool darkText(U value){
    auto channel=[](int v){float n=v/255.f;return n<.04045f?n/12.92f:powf((n+.055f)/1.055f,2.4f);};
    return .2126f*channel(value>>16)+.7152f*channel(value>>8&255)+.0722f*channel(value&255)>.179f;
}
void show(HWND parent,POINT anchor,bool sample=false,bool mask=false,bool theme=false);
void dismiss(bool apply);
void rainbow(HDC dc,int x,int y,int radius,bool mask=false);
}
namespace Marks {inline auto& palette=Ink::wells;}
