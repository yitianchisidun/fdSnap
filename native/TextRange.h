#pragma once
// Locations consist of an OCR token and the UTF-16 start of the selected
// grapheme. No extra recognizer requests are made when moving the cursor.
namespace TextRange {
constexpr int stride=256;
int index(int location){return location/stride;}
int offset(int location){return location%stride;}
unsigned scalar(const Word& w,int& i){
    unsigned c=w.text[i++];
    if(c>=0xd800&&c<=0xdbff&&i<w.n&&w.text[i]>=0xdc00&&w.text[i]<=0xdfff)
        c=0x10000+((c-0xd800)<<10)+(w.text[i++]-0xdc00);
    return c;
}
bool combining(unsigned c){
    if((c>=0x300&&c<=0x36f)||(c>=0xfe00&&c<=0xfe0f)||(c>=0x1f3fb&&c<=0x1f3ff)||
       (c>=0xe0100&&c<=0xe01ef)||(c>=0xe0020&&c<=0xe007f))return true;
    if(c<0x300||c>0xffff||(c>=0x4e00&&c<=0x9fff))return false;
    WCHAR v=WCHAR(c);WORD kind=0;
    return GetStringTypeW(CT_CTYPE3,&v,1,&kind)&&(kind&(C3_NONSPACING|C3_VOWELMARK|C3_DIACRITIC));
}
int next(const Word& w,int i){
    if(i>=w.n)return w.n;
    unsigned c=scalar(w,i);bool flag=c>=0x1f1e6&&c<=0x1f1ff;
    while(i<w.n){
        int j=i;unsigned b=scalar(w,j);
        if(b==0x200d&&j<w.n){scalar(w,j);i=j;continue;}
        if(combining(b)){i=j;continue;}
        if(flag&&b>=0x1f1e6&&b<=0x1f1ff)i=j;
        break;
    }
    return i;
}
int prev(const Word& w,int i){
    int n=0;
    for(int k=0;k<i;k=next(w,k))n=k;
    return n;
}
int tail(const Words& text){
    if(!text.count)return -1;
    auto& w=text.items[text.count-1];return (text.count-1)*stride+prev(w,w.n);
}
int step(const Words& text,int at,int delta){
    int id=index(at),i=offset(at);
    auto& w=text.items[id];
    if(delta>0){
        int j=next(w,i);
        if(j<w.n)return id*stride+j;
        return id+1<text.count?(id+1)*stride:at;
    }
    if(i)return id*stride+prev(w,i);
    if(!id)return at;
    return (id-1)*stride+prev(text.items[id-1],text.items[id-1].n);
}
bool wide(unsigned c){
    return (c>=0x2e80&&c<=0xa4cf)||(c>=0xac00&&c<=0xd7af)||(c>=0xff01&&c<=0xff60)||c>0xffff;
}
// Cache two endpoint layouts per image. Interior words need only their boxes.
GlyphMap& layout(Words& text,int id){
    for(auto& a:text.maps)if(a.token==id+1)return a;
    auto& m=text.maps[text.turn++%2];m={};m.token=id+1;
    auto& w=text.items[id];
    int widths[256]{};SIZE extent{};
    bool measured=false;
    if(!text.advances&&w.n>1){
        HDC context=CreateCompatibleDC(nullptr);
        if(context){
            HFONT face=CreateFontW(-40,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Segoe UI");
            auto prior=face?SelectObject(context,face):nullptr;
            measured=GetTextExtentExPointW(context,w.text,w.n,INT_MAX,nullptr,widths,&extent)!=0;
            if(prior)SelectObject(context,prior);
            if(face)DeleteObject(face);
            DeleteDC(context);
        }
    }
    int total=0;
    for(int i=0;i<w.n;){
        int j=next(w,i),cursor=i;
        unsigned c=scalar(w,cursor);
        if(!i)m.rtl=(c>=0x590&&c<=0x8ff)||(c>=0xfb1d&&c<=0xfefc);
        int advance=measured?widths[j-1]-(i?widths[i-1]:0):22;
        if(wide(c))advance=40;
        // OCR boxes follow visible ink, excluding the trailing side
        // bearing of a full-width stop. Keep that mark selectable without
        // taking the right half of a preceding ideograph or digit.
        if(!text.advances&&i&&j==w.n&&wcschr(L"，。、：；",w.text[i]))
            advance=14;
        m.starts[m.count]=i;
        m.cuts[m.count++]=total;
        total+=text.advances?hi(1,text.advances[w.source+i]):limit(advance,7,72);i=j;
    }
    m.starts[m.count]=w.n;m.cuts[m.count]=total;
    // Rounding can otherwise leave a period, accent or narrow letter
    // without a single hit position on a tightly cropped word.
    int width=wid(w.r);
    for(int k=1;k<m.count;k++){
        int cut=MulDiv(m.cuts[k],width,hi(1,total));
        m.cuts[k]=width>=m.count?limit(cut,m.cuts[k-1]+1,width-(m.count-k)):cut;
    }
    m.cuts[m.count]=width;
    return m;
}
int locate(Words* text,POINT p,bool nearest){
    if(!text||text->formula||!text->count)return -1;
    int id=-1;double best=1e30;
    for(int i=0;i<text->count;i++){
        auto a=text->items[i].r;
        // The side bearings and the whitespace between tokens are part
        // of the line. A drag starting here must not carry the whole pin.
        int reach=limit(hgt(a)/3,3,9);
        if(!nearest&&(p.y<a.top-2||p.y>=a.bottom+2||p.x<a.left-reach||p.x>=a.right+reach))continue;
        if(p.y>=a.top&&p.y<a.bottom&&p.x>=a.left&&p.x<a.right){id=i;break;}
        int dx=p.x-limit(p.x,a.left,a.right-1),dy=p.y-limit(p.y,a.top,a.bottom-1);
        // Prefer continuing along the current line to jumping to a longer adjacent one.
        double d=double(dx)*dx+double(dy)*dy*(nearest?64:16);
        if(d<best){best=d;id=i;}
    }
    if(id<0)return -1;
    auto& w=text->items[id];if(w.n==1)return id*stride;
    auto& m=layout(*text,id);
    int x=m.rtl?w.r.right-1-p.x:p.x-w.r.left;
    int at=0;while(at+1<m.count&&m.cuts[at+1]<=x)at++;
    return id*stride+m.starts[at];
}
RECT bounds(Words& text,int id,int from,int to){
    int a=lo(from,to),b=hi(from,to);
    RECT r=text.items[id].r;
    if((id!=index(a)&&id!=index(b))||text.items[id].n<2)return r;
    auto& m=layout(text,id);int left=0,right=m.count;
    if(id==index(a))while(left+1<right&&m.starts[left+1]<=offset(a))left++;
    if(id==index(b))while(right>left+1&&m.starts[right-1]>offset(b))right--;
    int x=m.rtl?r.right-m.cuts[right]:r.left+m.cuts[left];
    int y=m.rtl?r.right-m.cuts[left]:r.left+m.cuts[right];
    r.left=lo(x,r.right-1);r.right=hi(r.left+1,y);return r;
}
// A recognition token is not a painted selection. Join the selected
// pieces of one baseline, including ordinary word spaces. Never bridge a
// column gutter or paint across unrelated lines. Clip endpoints first.
template<class Draw>
void highlights(Words& text,int from,int to,Draw draw){
    if(from<0||to<0)return;
    int first=index(lo(from,to)),last=index(hi(from,to));
    if(last>=text.count)return;
    RECT span=bounds(text,first,from,to);
    for(int id=first+1;id<=last;id++){
        RECT r=bounds(text,id,from,to);
        int height=hi(hgt(span),hgt(r));
        int overlap=lo(span.bottom,r.bottom)-hi(span.top,r.top);
        int gap=hi(r.left-span.right,span.left-r.right);
        if(text.items[id].line==text.items[id-1].line&&gap<=hi(4,height)&&
           overlap*2>=lo(hgt(span),hgt(r))){
            span={lo(span.left,r.left),lo(span.top,r.top),hi(span.right,r.right),hi(span.bottom,r.bottom)};
        }else{
            draw(span);
            span=r;
        }
    }
    draw(span);
}
bool separator(const Word& a,const Word& b){
    WCHAR prev=a.text[a.n-1],cur=b.text[0];
    if(prev<=32||cur<=32||wcschr(L".,;:!?%)]}，。！？、：；）】》",cur)||wcschr(L"([{（【《",prev))return false;
    int gap=hi(b.r.left-a.r.right,a.r.left-b.r.right);
    int height=hi(1,hi(hgt(a.r),hgt(b.r)));
    if(wide(prev)||wide(cur)){
        if(wcschr(L"，。！？、：；）】》",prev))return false;
        return gap>=hi(3,height/4);
    }
    // The recognizer may split a single word, number or URL into fragments.
    // Avoid guessing the spelling. Only join boxes that are close enough.
    if(wcschr(L"-/'@_.:=?&+#",prev)||wcschr(L"-/'@_=?&+#",cur))
        return gap>hi(3,height/3);
    if((prev>='0'&&prev<='9')&&(cur>='0'&&cur<='9')&&(a.n==1||b.n==1))
        return gap>hi(3,height/3);
    if(prev<128&&cur<128&&gap<=hi(1,height/7))return false;
    return true;
}
// Operate only on the already-selected UTF-16 range. Keep literal hyphens,
// spelling, and whitespace inside a line. Clear the unused clipboard tail.
int flatten(WCHAR* s,int n){
    int w=0;
    for(int i=0;i<n;){
        WCHAR ch=s[i++];
        if(ch!='\r'&&ch!='\n'&&ch!=0x2028&&ch!=0x2029){s[w++]=ch;continue;}
        while(w&&(s[w-1]==' '||s[w-1]=='\t'))--w;
        while(i<n&&wcschr(L" \t\r\n\u2028\u2029",s[i]))++i;
        if(!w||i==n)continue;
        WCHAR prev=s[w-1],cur=s[i];
        if(!wide(prev)&&!wide(cur)&&!wcschr(L"-/([{（【《",prev)&&
           !wcschr(L".,;:!?%)]}，。！？、：；）】》",cur))s[w++]=L' ';
    }
    SecureZeroMemory(s+w,(n-w+1)*sizeof(WCHAR));return w;
}
// Measure and copy use the same ranges. A newline or space belongs only
// between two included words, never at either end of a partial selection.
int extract(const Words* text,int start,int end,WCHAR* dst=nullptr){
    if(!text||start<0||end<0)return 0;
    int a=lo(start,end),b=hi(start,end),count=0;
    if(index(b)>=text->count)return 0;
    if(text->literal){
        auto& left=text->items[index(a)];auto& right=text->items[index(b)];
        int from=left.source+offset(a),to=right.source+next(right,offset(b));
        if(a==0&&b==tail(*text)){from=0;to=text->length;}
        if(from<0||from>=to||to>text->length)return 0;
        if(dst){CopyMemory(dst,text->literal+from,(to-from)*sizeof(WCHAR));dst[to-from]=0;}
        return to-from;
    }
    for(int id=index(a);id<=index(b);id++){
        const auto& w=text->items[id];
        if(id>index(a)){
            auto& previous=text->items[id-1];
            if(previous.line!=w.line){
                int lines=text->verbatim?limit(w.line-previous.line,1,8192):1;
                for(int i=0;i<lines;i++){
                    if(dst){dst[count]=L'\r';dst[count+1]=L'\n';}count+=2;
                }
            }else if(!text->verbatim&&!text->formula&&separator(previous,w)){
                if(dst)dst[count]=L' ';count++;
            }
        }
        int first=id==index(a)?offset(a):0,last=id==index(b)?next(w,offset(b)):w.n;
        if(first>=last)return 0;
        if(dst)CopyMemory(dst+count,w.text+first,(last-first)*sizeof(WCHAR));
        count+=last-first;
    }
    if(dst)dst[count]=0;
    return count;
}
}
