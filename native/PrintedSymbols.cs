#if LOCAL_LINES
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Runtime.InteropServices;
using System.Text;

// Recheck short printed expressions against installed raster fonts. An
// operator supplies the baseline. Every glyph, including punctuation, must
// agree with that same font, size and baseline before we accept the line.
internal sealed class PrintedSymbols {
    const string Operators="=+<>≤≥÷×±≠≈";
    const string Symbols="©®0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"+
        "()[]{}|/\\^_.,:;!?%&*#@$~-‘’'\"°√∞∫∑∏∇µ∂∈∉⊂⊆∪∩→⇒↔−·"+
        "²³¹⁰⁴⁵⁶⁷⁸⁹₀₁₂₃₄₅₆₇₈₉⁺⁻⁼₊₋₌"+
        "αβγδεζηθικλμνξοπρςστυφχψωΓΔΘΛΞΠΣΦΨΩ";
    // A few matching printed digits establish a candidate font for this image.
    // Never use the page vote itself to substitute text. Require a local fit.
    const string Landmarks="23456789ae0Oo1";
    sealed class Sample {
        internal Strip strip;
        internal int x,top,width,height;
    }
    List<Glyph> pageGlyphs;
    string pageFace;
    int pageSize;
    bool pageDark,screen;
    [DllImport("gdi32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern bool ExtTextOutW(IntPtr dc,int x,int y,uint flags,IntPtr rect,string text,uint n,int[] dx);
    [DllImport("gdi32.dll")]
    static extern IntPtr SelectObject(IntPtr dc,IntPtr obj);
    [DllImport("gdi32.dll")]
    static extern bool DeleteObject(IntPtr obj);
    [DllImport("gdi32.dll")]
    static extern uint SetBkColor(IntPtr dc,uint color);
    [DllImport("gdi32.dll")]
    static extern int SetBkMode(IntPtr dc,int mode);
    [DllImport("gdi32.dll")]
    static extern uint SetTextColor(IntPtr dc,uint rgb);
    [DllImport("gdi32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern IntPtr CreateFontW(int height,int width,int angle,int orientation,int weight,uint italic,uint underline,
        uint strikeout,uint charset,uint output,uint clip,uint quality,uint pitch,string face);
    static void PaintRow(Graphics g,Font font,int cell,int y,string text,bool dark,bool native){
        if(native){
            IntPtr handle=CreateFontW(-(int)font.Size,0,0,0,400,0,0,0,1,0,0,5,0,font.Name);
            if(handle==IntPtr.Zero)return;
            try{
                var dc=g.GetHdc();
                try{
                    var saved=SelectObject(dc,handle);
                    if(saved==IntPtr.Zero)return;
                    var mode=SetBkMode(dc,2);
                    var paper=SetBkColor(dc,dark?0u:0xffffffu);
                    var color=SetTextColor(dc,dark?0xffffffu:0u);
                    try{
                        int[] advances=new int[text.Length];
                        for(int j=0;j<text.Length;j++)advances[j]=cell;
                        ExtTextOutW(dc,6,y,0,IntPtr.Zero,text,(uint)text.Length,advances);
                    }finally{SetBkColor(dc,paper);SetTextColor(dc,color);SetBkMode(dc,mode);SelectObject(dc,saved);}
                }finally{g.ReleaseHdc(dc);}
            }finally{DeleteObject(handle);}
        }else{
            using(var fmt=StringFormat.GenericTypographic){
                fmt.SetTabStops(0,new[]{(float)cell});
                var row=new StringBuilder();
                foreach(char ch in text){if(row.Length>0)row.Append('\t');row.Append(ch);}
                g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
                g.DrawString(row.ToString(),font,dark?Brushes.White:Brushes.Black,6,y,fmt);
            }
        }
    }
    // Only the current row of templates needs a backing surface. Reuse its
    // storage for every size, including the fractional-advance variants.
    byte[] RowBuffer(int w,int cell){
        int bytes=w*cell*4;
        if(scratch==null||scratch.Length<bytes)scratch=new byte[Math.Max(Columns*60*60*4,bytes)];
        return scratch;
    }
    static void ReadRow(Graphics g,byte[] row,int w,int cell,bool dark,string text,int start,int end,List<Glyph> glyphs){
        g.Flush(System.Drawing.Drawing2D.FlushIntention.Sync);
        for(int i=start;i<end;i++){
            var glyph=Crop(row,w,cell*(i-start),cell,dark,text[i]);
            if(glyph!=null)glyphs.Add(glyph);
        }
    }
    List<Glyph> Atlas(string face,int size,bool native,bool dark,string text){
        int cell=12+size*3/2,cols=Math.Min(text.Length,Columns),w=cell*cols;
        var glyphs=new List<Glyph>(text.Length);
        var row=RowBuffer(w,cell);
        var pin=GCHandle.Alloc(row,GCHandleType.Pinned);
        try{
            using(var bmp=new Bitmap(w,cell,w*4,PixelFormat.Format32bppArgb,pin.AddrOfPinnedObject()))
            using(var g=Graphics.FromImage(bmp))
            using(var font=new Font(face,size,FontStyle.Regular,GraphicsUnit.Pixel)){
                for(int i=0;i<text.Length;i+=cols){
                    int end=Math.Min(i+cols,text.Length);
                    g.Clear(dark?Color.Black:Color.White);
                    PaintRow(g,font,cell,2,text.Substring(i,end-i),dark,native);
                    ReadRow(g,row,w,cell,dark,text,i,end,glyphs);
                }
            }
        }finally{pin.Free();}
        return glyphs;
    }
    internal void Calibrate(byte[] input,int w,List<LocalLines.Band> lines){
        if(lines.Count<2&&(lines.Count==0||!NumericCandidate(lines[0])))return;
        var samples=new List<Sample>();
        int[] hist=new int[27];
        int total=0,colored=0,dark=0;
        foreach(var line in lines){
            if(line.patch!=null||line.outline||line.Height<7||line.Height>32||line.Width>540)continue;
            var s=new Strip(input,w,line);
            if(s.contrast<110||s.Continuous())continue;
            for(int x=s.Next(0);x<s.w&&samples.Count<120;){
                int end=s.End(x),top=s.h,last=0;
                for(int i=x;i<end;i++){top=Math.Min(top,s.top[i]);last=Math.Max(last,s.bottom[i]);}
                int height=last-top,width=end-x;
                if(height>=7&&height<hist.Length&&width>=height*.36&&width<=height*.81){
                    hist[height]++;
                    if(line.background<110)dark++;
                    samples.Add(new Sample{strip=s,x=x,top=top,width=width,height=height});
                    for(int j=top;j<last;j++)for(int i=x;i<end;i++){
                        int p=((line.y+j)*w+i+line.x)*4;
                        if(Math.Abs(input[p]-input[p+2])>16)colored++;
                        total++;
                    }
                }
                x=s.Next(end);
            }
        }
        if(samples.Count<6)return;
        int mode=7;
        for(int h=8;h<hist.Length;h++)if(hist[h]>=hist[mode])mode=h;
        if(hist[mode]<4)return;
        pageDark=dark*2>samples.Count;
        bool sub=colored*60>total;
        int best=35;
        foreach(string face in Families){
            int center=(int)Math.Round(mode*1.38);
            for(int n=0;n<7;n++){
                int size=center+(n%2==0?n/2:-(n+1)/2);
                if(size<9||size>32)continue;
                var stock=Atlas(face,size,sub,pageDark,Landmarks);
                int score=0,hits=0;
                foreach(var g in stock){
                    int closest=13;
                    foreach(var p in samples){
                        if(p.width!=g.width||p.height!=g.height)continue;
                        int e=p.strip.Error(p.x,p.top-g.top,g);
                        if(e<closest)closest=e;
                        if(e==0)break;
                    }
                    if(closest<=10){score+=14-closest;hits++;}
                }
                if(hits>=3&&score>best){
                    pageFace=face;pageSize=size;screen=sub;best=score;
                }
                if(best>=89)break;
            }
            if(best>=89)break;
        }
        if(pageFace!=null)pageGlyphs=screen?Atlas(pageFace,pageSize,true,pageDark,Operators+Symbols):
            Render(pageFace,pageSize,false,pageDark,true);
    }
    internal static bool NumericCandidate(LocalLines.Band line){
        if(line.outline||line.patch!=null||line.checkOnly||line.Width>500||
           line.Height<7||line.Height>30||line.old.Count==0)return false;
        int digits=0;
        foreach(var t in line.old)foreach(char c in t.text){
            if(c>='0'&&c<='9')digits++;
            else if(" .,:+-·，。－−一：．".IndexOf(c)<0)return false;
        }
        return digits>=6;
    }
    static string FieldHint(LocalLines.Band line){
        var expected=new StringBuilder();
        foreach(var t in line.old)foreach(char c in t.text){
            if(c==' ')continue;
            // Only the independent raster match can authorize these
            // punctuation variants. Never translate a digit or a letter.
            expected.Append("·。．".IndexOf(c)>=0?'.':"－−一".IndexOf(c)>=0?'-':
                c=='：'?':':c=='，'?',':c);
        }
        return expected.ToString();
    }
    // An independent contour vote can confirm a numeric OS result even
    // when the drawing backend positions strokes between device pixels.
    // Never use this path to invent or replace a digit.
    sealed class DigitMask {
        internal int digit;
        internal double width;
        internal byte[] grid=new byte[96];
        internal DigitMask(byte[] src,int stride,int x,int y,int w,int h,int label){
            digit=label;width=(double)w/h;
            // Area average in fixed point. Preserve holes in 6, 8 and 9.
            int[] cells=new int[96];
            for(int j=0;j<h;j++)for(int i=0;i<w;i++){
                int v=src[(y+j)*stride+x+i];
                if(v==0)continue;
                for(int r=j*12/h;r*h<(j+1)*12;r++){
                    int dy=Math.Min((r+1)*h,(j+1)*12)-Math.Max(r*h,j*12);
                    for(int c=i*8/w;c*w<(i+1)*8;c++){
                        int dx=Math.Min((c+1)*w,(i+1)*8)-Math.Max(c*w,i*8);
                        cells[r*8+c]+=v*dx*dy;
                    }
                }
            }
            for(int i=0;i<96;i++)grid[i]=(byte)(cells[i]/(w*h));
        }
        internal double Distance(DigitMask other){
            int energy=0,error=0;
            for(int i=0;i<96;i++){
                int a=grid[i],b=other.grid[i];
                energy+=a*a+b*b;error+=(a-b)*(a-b);
            }
            return error/(double)Math.Max(1,energy)+.12*Math.Abs(width-other.width);
        }
    }
    List<DigitMask> numericMasks;
    internal string CheckDigits(byte[] input,int stride,LocalLines.Band line){
        if(!NumericCandidate(line))return null;
        var expected=FieldHint(line);
        if(expected.Length>32||expected.IndexOfAny(new[]{':',',','+'})>=0)return null;
        var strip=new Strip(input,stride,line);
        if(strip.contrast<90)return null;
        if(numericMasks==null){
            numericMasks=new List<DigitMask>();
            foreach(var face in Families){
                foreach(var g in Atlas(face,19,false,false,"0123456789"))
                    numericMasks.Add(new DigitMask(g.ink,g.width,0,0,g.width,g.height,g.symbol-'0'));
            }
        }
        foreach(int threshold in new[]{84,116,146}){
            var parts=Split(strip,threshold);
            if(parts==null||parts.Count!=expected.Length)continue;
            var centers=new int[expected.Length];
            int valid=0;
            for(int i=0;i<parts.Count;i++){
                var p=parts[i];
                int top=strip.h,end=0;
                for(int x=p.left;x<p.right;x++)for(int j=0;j<strip.h;j++){
                    if(strip.ink[j*strip.w+x]<64)continue;
                    top=Math.Min(top,j);end=Math.Max(end,j+1);
                }
                int h=end-top,w=p.right-p.left;
                if(h<1)break;
                char c=expected[i];
                centers[i]=(p.left+p.right)/2;
                if(c=='.'){
                    if(top<strip.h*.60||h>strip.h*.35||w>strip.h*.35)break;
                }else if(c=='-'){
                    if(h>strip.h*.25||w<h*1.7||top<strip.h*.22||end>strip.h*.84)break;
                }else if(c>='0'&&c<='9'){
                    if(h<strip.h*.82||h<7||w>h*.98||w<2)break;
                    var sample=new DigitMask(strip.ink,strip.w,p.left,top,w,h,-1);
                    double best=1,next=1;
                    foreach(var mask in numericMasks){
                        double d=sample.Distance(mask);
                        if(mask.digit==c-'0')best=Math.Min(best,d);
                        else next=Math.Min(next,d);
                    }
                    if(best>.18||best+.018>=next)break;
                }else break;
                valid++;
            }
            if(valid!=parts.Count)continue;
            line.raw=expected;line.centers=centers;
            return LocalLines.RestoreSpaces(input,stride,line,line.background,expected,centers);
        }
        return null;
    }
    internal string ConfirmNumber(byte[] input,int stride,LocalLines.Band line){
        if(pageGlyphs==null||!NumericCandidate(line)||pageDark!=(line.background<110))return null;
        var field=new LocalLines.Band{x=line.x,r=line.r,y=line.y,b=line.b,background=line.background};
        var s=new Strip(input,stride,line);
        var text=Match(s,field,"",false,true);
        if(text==null||text.Length>48)return null;
        if(text.Replace(" ","")!=FieldHint(line))return null;
        line.raw=field.raw;line.centers=field.centers;
        return LocalLines.RestoreSpaces(input,stride,line,line.background,text,line.centers);
    }
    string Match(Strip s,LocalLines.Band line,string hint,bool equation,bool numeric=false){
        if(pageGlyphs==null||line.Height>pageSize*1.5||line.Height<pageSize*.45)return null;
        int x=s.Next(0),end=s.End(x),top=s.h;
        if(x>=s.w)return null;
        for(int i=x;i<end;i++)top=Math.Min(top,s.top[i]);
        var tried=new HashSet<int>();
        foreach(var g in pageGlyphs){
            int origin=top-g.top;
            if(tried.Contains(origin)||s.Error(x,origin,g)>11)continue;
            tried.Add(origin);
            string text;int cost;
            if(Decode(s,origin,pageGlyphs,line,out text,out cost,equation,hint,numeric))return text;
        }
        return null;
    }
    const int Columns=16;
    static readonly char[] OperatorChars=Operators.ToCharArray();
    static readonly char[] AmbiguousChars=Lookalikes.ToCharArray();
    static readonly char[] Digits="23456789".ToCharArray();
    byte[] scratch;
    sealed class Glyph {
        internal char symbol;
        internal int width,top,height;
        internal byte[] ink;
    }
    static readonly string[] Families={"Segoe UI","Arial","Microsoft YaHei UI","Consolas","Calibri","Times New Roman","Cambria Math","Tahoma","Verdana"};
    readonly Dictionary<string,List<Glyph>> cache=new Dictionary<string,List<Glyph>>();
    // Work limits are deterministic. Scheduling delays must not decide
    // which words are corrected on repeated reads of the same screenshot.
    int atlases,lineLimit=120,pixelsLeft=14000000;
    // The small landmark atlas avoids rendering an entire alphabet for
    // every size. It holds only stock glyphs, never the captured image.
    List<Glyph> Render(string face,int size,bool subpixel,bool dark,bool full,bool compact=false,bool rings=false){
        string key=face+size+subpixel+dark+full+compact+rings;
        List<Glyph> glyphs;
        if(cache.TryGetValue(key,out glyphs))return glyphs;
        if(atlases>=lineLimit)return null;
        string alphabet=rings?"0Oo@©®":compact?"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-._@©®":
            full?Operators+Symbols:Operators+Lookalikes;
        // ClearType positions successive characters on fractional pixels.
        // Sample several advances when the source has subpixel colour.
        int normal=alphabet.Length;
        string phases=full?"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZol-@©®":Lookalikes;
        if(subpixel&&!compact)for(int i=0;i<6;i++)alphabet+=phases;
        int cell=Math.Min(54,12+size*3/2);
        int w=cell*Columns,h=cell*((alphabet.Length+Columns-1)/Columns);
        if(w*h>pixelsLeft)return null;
        pixelsLeft-=w*h;
        var row=RowBuffer(w,cell);
        glyphs=new List<Glyph>();
        var pin=GCHandle.Alloc(row,GCHandleType.Pinned);
        try{
            using(var bmp=new Bitmap(w,cell,w*4,PixelFormat.Format32bppArgb,pin.AddrOfPinnedObject()))
            using(var g=Graphics.FromImage(bmp))
            using(var fmt=StringFormat.GenericTypographic)
            using(var font=new Font(face,size,FontStyle.Regular,GraphicsUnit.Pixel)){
                g.TextRenderingHint=subpixel?TextRenderingHint.ClearTypeGridFit:TextRenderingHint.AntiAliasGridFit;
                fmt.FormatFlags|=StringFormatFlags.MeasureTrailingSpaces;
                float advance=g.MeasureString(" ",font,PointF.Empty,fmt).Width;
                for(int start=0;start<alphabet.Length;start+=Columns){
                    int end=Math.Min(start+Columns,alphabet.Length);
                    g.Clear(dark?Color.Black:Color.White);
                    for(int i=start;i<end;i++){
                        int blanks=i<normal?0:1+(i-normal)/phases.Length;
                        g.DrawString(new string(' ',blanks)+alphabet[i],font,dark?Brushes.White:Brushes.Black,
                            cell*(i-start)+6-(int)Math.Round(blanks*advance),2,fmt);
                    }
                    ReadRow(g,row,w,cell,dark,alphabet,start,end,glyphs);
                }
            }
        }finally{pin.Free();}
        cache[key]=glyphs;atlases++;
        return glyphs;
    }
    static Glyph Crop(byte[] pixels,int w,int pos,int cell,bool dark,char symbol){
        int left=cell,right=0,top=cell,end=0;
        for(int j=0;j<cell;j++)for(int k=0;k<cell;k++){
            int p=(pos+j*w+k)*4;
            int v=(pixels[p]*29+pixels[p+1]*150+pixels[p+2]*77+128)>>8;
            v=dark?v:255-v;
            pixels[p]=(byte)v;
            if(v<50)continue;
            left=Math.Min(left,k);right=Math.Max(right,k+1);
            top=Math.Min(top,j);end=Math.Max(end,j+1);
        }
        if(right<=left||end<=top)return null;
        byte[] ink=new byte[(right-left)*(end-top)];
        for(int j=top;j<end;j++)for(int k=left;k<right;k++)
            ink[(j-top)*(right-left)+k-left]=pixels[(pos+j*w+k)*4];
        return new Glyph{width=right-left,top=top,height=end-top,symbol=symbol,ink=ink};
    }

    sealed class Strip {
        internal int w,h,contrast;
        internal int[] top,bottom;
        internal byte[] ink;
        internal Strip(byte[] input,int stride,LocalLines.Band line){
            w=line.Width;h=line.Height;
            top=new int[w];bottom=new int[w];ink=new byte[w*h];
            int amplitude=1;
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                int v=Math.Abs(LocalLines.Gray(input,(line.y+y)*stride+line.x+x)-line.background);
                amplitude=Math.Max(amplitude,v);
                ink[y*w+x]=(byte)v;
            }
            contrast=amplitude;
            for(int x=0;x<w;x++){
                top[x]=h;
                for(int y=0;y<h;y++){
                    int v=ink[y*w+x]*255/amplitude;
                    ink[y*w+x]=(byte)v;
                    if(v>=50){top[x]=Math.Min(top[x],y);bottom[x]=y+1;}
                }
            }
        }
        // A fixed grey grid cannot reproduce a continuously resampled
        // outline. Avoid generating hundreds of unmatchable templates.
        internal bool Continuous(){
            var seen=new bool[256];
            int count=0;
            foreach(byte v in ink)if(!seen[v]){
                seen[v]=true;
                if(++count>48)return true;
            }
            return false;
        }
        internal int Next(int x){while(x<w&&bottom[x]==0)x++;return x;}
        internal int End(int x){while(x<w&&bottom[x]!=0)x++;return x;}
        internal int Error(int x,int origin,Glyph g,int shift=0,int shared=0){
            int y=origin+g.top;
            int width=g.width+(shift>0?1:0);
            if(y<0||y+g.height>h||x+width>w)return int.MaxValue;
            int first=h,last=0;
            for(int k=shared;k<width;k++){
                first=Math.Min(first,top[x+k]);last=Math.Max(last,bottom[x+k]);
            }
            if(first!=y||last!=y+g.height)return int.MaxValue;
            int error=0,weight=0;
            for(int j=0;j<g.height;j++)for(int k=shared;k<width;k++){
                int v=ink[(j+y)*w+x+k],p=j*g.width+k;
                int u=k==g.width?0:g.ink[p];
                if(shift!=0)u=(u*(4-shift)+(k==0?0:g.ink[p-1])*shift)/4;
                error+=Math.Abs(v-u);weight+=Math.Max(v,u);
            }
            return error*100/Math.Max(1,weight);
        }
    }
    static bool Decode(Strip s,int origin,List<Glyph> glyphs,LocalLines.Band line,out string result,out int cost,bool equation,string hint,bool numeric=false){
        cost=int.MaxValue;
        result=null;
        int[] centers=new int[256];var text=new StringBuilder();
        int x=s.Next(0),end=x,total=0,operators=0;
        char uncertain='\0';
        var confirmed=new HashSet<char>();
        while(x<s.w){
            int error=29,advance=0;
            Glyph best=null;
            foreach(var g in glyphs){
                // A printed glyph may start between device pixels. Also
                // allow a one-pixel baseline shift for fallback super/subscripts.
                bool small=(g.symbol>=0x2070&&g.symbol<=0x209f)||"¹²³".IndexOf(g.symbol)>=0;
                for(int dy=small?-1:0;dy<=(small?1:0);dy++)for(int shift=0;shift<=3;shift++){
                    int diff=s.Error(x,origin+dy,g,shift);
                    int width=g.width+(shift>0?1:0);
                    if(diff<error||(diff==error&&best!=null&&width>advance)){
                        best=g;error=diff;advance=width;
                    }
                }
            }
            // Serif glyphs in proportional fonts can share an ink column.
            if(error>8&&x==end&&x>0&&text.Length>0){
                foreach(var g in glyphs){
                    if(g.width<3)continue;
                    int diff=s.Error(x-1,origin,g);
                    if(diff<Math.Min(error,9)){best=g;error=diff;advance=g.width-1;}
                }
            }
            if(!equation&&error>8&&x+1<s.w){
                int ink=0;
                for(int y=0;y<s.h;y++)ink+=s.ink[y*s.w+x];
                foreach(var g in glyphs){
                    if(g.width<3)continue;
                    if(ink<=s.h*85){
                        int right=s.Error(x+1,origin,g);
                        if(right<Math.Min(error,6)){best=g;error=right;advance=g.width+1;}
                    }
                    if(x==end&&x>0&&g.width>=5){
                        // A hooked stem can overhang the following letter.
                        int maxOverlap=Math.Min(2,g.width/4);
                        for(int d=1;d<=maxOverlap&&d<=x;d++){
                            int left=s.Error(x-d,origin,g,0,d);
                            if(left<Math.Min(error,6)){best=g;error=left;advance=g.width-d;}
                        }
                    }
                }
            }
            if(best==null||text.Length>=254)return false;
            // Hinting can change a repeated glyph between pixel phases.
            // Permit at most one weaker match, corroborated elsewhere.
            if(error>16){
                if(uncertain!='\0')return false;
                uncertain=best.symbol;
            }else if(error<=5)confirmed.Add(best.symbol);
            total+=error;
            if(x-end>=Math.Max(4,s.h*2/5)&&
                (equation||hint.IndexOf(' ')>=0||x-end>=s.h*2/3||
                 (text.Length>0&&Char.IsDigit(best.symbol)&&Char.IsDigit(text[text.Length-1])&&
                  x-end>=(s.h*43+50)/100)))text.Append(' ');
            centers[text.Length]=x+best.width/2;
            text.Append(best.symbol);
            if(Operators.IndexOf(best.symbol)>=0)operators++;
            end=x+advance;x=s.Next(end);
        }
        if(equation&&(operators==0||text.Length<3||total>text.Length*8))return false;
        if(numeric&&(total>text.Length*2||uncertain!='\0'))return false;
        if(!numeric&&!equation&&(text.Length<2||total>text.Length*6||text.ToString().IndexOfAny(AmbiguousChars)<0))return false;
        cost=total;
        if(uncertain!='\0'&&!confirmed.Contains(uncertain))return false;
        line.raw=result=text.ToString();
        line.centers=centers;
        return true;
    }

    // Blur and subpixel offsets change the apparent width of a thin stem.
    // Align the ink centroids before comparing the sampled glyphs. Accept
    // only complete runs with a common font, scale and baseline.
    sealed class Shape {
        internal int left,right,w,h,top;
        internal double cx,cy,weight,sx,sy;
        internal byte[] pixels;
        internal char symbol;
        internal Shape(byte[] p,int stride,int first,int last,int rows,int offset,char c){
            left=first;right=last;
            if(c==' '&&last-first<=3){
                if(first>0)first--;if(last<stride)last++;
            }
            w=last-first;h=rows;top=offset;symbol=c;
            pixels=new byte[w*h];
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                int v=p[y*stride+first+x];
                if(v<24)continue;
                pixels[y*w+x]=(byte)v;weight+=v;cx+=v*x;cy+=v*y;
                sx+=v*x*x;sy+=v*y*y;
            }
            double den=Math.Max(1,weight);
            cx/=den;cy/=den;
            sx=Math.Sqrt(Math.Max(.01,sx/den-cx*cx));
            sy=Math.Sqrt(Math.Max(.01,sy/den-cy*cy));
        }
        int At(int x,int y){return x>=0&&y>=0&&x<w&&y<h?pixels[y*w+x]:0;}
        internal double Cost(Shape model,double scale,int baseline){
            if(Math.Abs(model.cy+model.top-baseline-cy)>1.05||Math.Abs(model.sy-sy)>.8||
               Math.Abs(model.sx*scale-sx)>.78||Math.Abs(w-model.w*scale)>2.5)return 1;
            double ratio=model.weight*scale/weight;
            if(ratio<.52||ratio>1.85)return 1;
            double sum=0,energy=0;
            for(int y=0;y<h;y++){
                double py=y-cy+model.cy;
                int a=(int)Math.Floor(py);
                double dy=py-a;
                for(int x=-1;x<=w;x++){
                    double px=(x-cx)/scale+model.cx;
                    int b=(int)Math.Floor(px);
                    double dx=px-b;
                    double value=(model.At(b,a)*(1-dx)+model.At(b+1,a)*dx)*(1-dy)
                        +(model.At(b,a+1)*(1-dx)+model.At(b+1,a+1)*dx)*dy;
                    int actual=At(x,y);
                    sum+=(actual-value)*(actual-value);
                    energy+=actual*actual+value*value;
                }
            }
            return sum/Math.Max(1,energy)+.10*Math.Abs(ratio-1)+
                .055*Math.Abs(model.cy+model.top-baseline-cy)+.06*Math.Abs(model.sy-sy);
        }
    }
    readonly Dictionary<string,List<Shape>> patterns=new Dictionary<string,List<Shape>>();
    static List<Shape> Split(Strip strip,int threshold){
        var parts=new List<Shape>();
        int start=-1;
        for(int x=0;x<=strip.w;x++){
            int peak=0;
            if(x<strip.w)for(int y=0;y<strip.h;y++)peak=Math.Max(peak,strip.ink[y*strip.w+x]);
            // A faint vertical stem may be spread across two columns,
            // neither of which alone meets the normal peak threshold.
            bool stem=false;
            if(peak>=77&&peak<threshold&&start<0){
                int mass=0,near=0;
                for(int y=0;y<strip.h;y++){
                    mass+=strip.ink[y*strip.w+x];
                    if(x+1<strip.w)near=Math.Max(near,strip.ink[y*strip.w+x+1]);
                }
                stem=mass>strip.h*66&&near<threshold;
            }
            if(peak>=threshold||stem){if(start<0)start=x;continue;}
            if(start<0)continue;
            if(x-start>strip.h*1.42||parts.Count>=32)return null;
            parts.Add(new Shape(strip.ink,strip.w,start,x,strip.h,0,' '));
            start=-1;
        }
        return parts.Count>=3?parts:null;
    }
    string preferredFace;
    int preferredSize;
    string Resampled(Strip s,LocalLines.Band line,bool sub,bool dark){
        if(s.h<7||s.h>24||s.w>220)return null;
        double best=.117;
        string output=null;
        int[] centers=null;
        var parts=Split(s,123);
        var finer=s.h<=13?Split(s,146):null;
        if(finer!=null&&(parts==null||finer.Count>parts.Count))parts=finer;
        if(parts==null||parts.Count>20)return null;
        for(int index=-1;index<Families.Length;index++){
            string family=index<0?preferredFace:Families[index];
            if(family==null)continue;
            int center=(int)Math.Round(s.h*1.36);
            for(int n=0;n<(index<0?1:5);n++){
                int size=index<0?preferredSize:center+(n%2==0?n/2:-(n+1)/2);
                if(size<8||size>32)continue;
                string key=family+size+sub+dark;
                List<Shape> shapes;
                if(!patterns.TryGetValue(key,out shapes)){
                    var glyphs=Render(family,size,sub,dark,false,true);
                    if(glyphs==null)break;
                    shapes=new List<Shape>();
                    foreach(var g in glyphs)shapes.Add(new Shape(g.ink,g.width,0,g.width,g.height,g.top,g.symbol));
                    patterns.Add(key,shapes);
                }
                int top=100;
                foreach(var model in shapes)if(Math.Abs(model.h-s.h)<=1)top=Math.Min(top,model.top);
                if(top==100)continue;
                var decoded=new StringBuilder(48);
                var locations=new int[48];
                for(int origin=top-2;origin<=top+1;origin++)for(int step=7;step<=11;step++){
                    double scale=step*.1,total=0;
                    decoded.Length=0;
                    int prev=0;
                    foreach(var item in parts){
                        double cost=.235;
                        char found='\0';
                        foreach(var model in shapes){
                            double diff=item.Cost(model,scale,origin);
                            if(diff<cost){found=model.symbol;cost=diff;}
                        }
                        if(found=='\0'||(total+=cost)>best*parts.Count)break;
                        if(item.left-prev>Math.Max(2,s.h*scale*.43))decoded.Append(' ');
                        locations[decoded.Length]=(item.left+item.right)/2;
                        decoded.Append(found);prev=item.right;
                    }
                    if(prev==parts[parts.Count-1].right&&total<best*parts.Count){
                        best=total/parts.Count;output=decoded.ToString();centers=(int[])locations.Clone();
                        preferredFace=family;preferredSize=size;
                    }
                }
                if(best<.069||atlases>=120||pixelsLeft<=0)break;
            }
            if(best<.076||atlases>=120||pixelsLeft<=0)break;
        }
        if(output==null||output.IndexOfAny(AmbiguousChars)<0)return null;
        // Compare stems with the cap line of other letters in actual pixels.
        // Rendering at a neighbouring font size can make I and l identical.
        double cap=0;int capitals=0,k=0;
        foreach(char c in output){
            if(c==' ')continue;
            if("0ODQH".IndexOf(c)>=0){cap+=parts[k].cy;capitals++;}
            k++;
        }
        if(capitals!=0){
            cap/=capitals;
            List<Shape> stock;
            if(!patterns.TryGetValue(preferredFace+preferredSize+sub+dark,out stock))return null;
            var upper=stock.Find(m=>m.symbol=='I');
            var lower=stock.Find(m=>m.symbol=='l');
            var chars=output.ToCharArray();k=0;
            double mass=0,limit=0;
            for(int j=0;j<chars.Length;j++){
                if(chars[j]==' ')continue;
                var part=parts[k++];
                if(chars[j]!='I'&&chars[j]!='l')continue;
                double raise=cap-part.cy;
                // A downsampled ascender can contribute just a fraction of
                // a pixel. Check both its height and the vertical ink spread.
                if(raise>.28||raise>0&&part.sy>Math.Sqrt((s.h*s.h-1)/12.0))chars[j]='l';
                else if(raise<.14&&lower!=null&&upper!=null&&lower.h>upper.h)chars[j]='I';
                if(lower!=null&&upper!=null&&lower.h==upper.h&&
                   Math.Abs(lower.weight/upper.weight-1)<.1&&Math.Abs(raise)<.14){
                    if(mass==0)mass=limit=part.weight;
                    mass=Math.Min(mass,part.weight);limit=Math.Max(limit,part.weight);
                }
            }
            // In some fonts the two stems differ only in thickness. Require
            // two distinct weights in the same run before resolving the tie.
            if(mass>0&&limit>mass*1.035&&limit<mass*1.28&&lower.weight!=upper.weight){
                k=0;
                for(int j=0;j<chars.Length;j++){
                    if(chars[j]==' ')continue;
                    var part=parts[k++];
                    if((chars[j]=='I'||chars[j]=='l')&&Math.Abs(part.cy-cap)<.14)
                        chars[j]=(part.weight*2>mass+limit)==(lower.weight>upper.weight)?'l':'I';
                }
            }
            output=new string(chars);
        }
        line.raw=output;line.centers=centers;
        return output;
    }
    // Independent of rendering backend. Keep all glyphs outside a known
    // ambiguity set, and require agreement between the number of ink
    // components and transcription before inspecting relative heights.
    // Learn shape, never spelling. Only use intact numerical fields as
    // references and retain at most a few isolated glyphs for this frame.
    sealed class Digit {
        internal Shape ink;
        internal int height,shade;
    }
    readonly List<Digit> digits=new List<Digit>(12);
    internal void Observe(byte[] pixels,int stride,LocalLines.Band line,string value){
        if(line.outline||value==null||digits.Count==12||line.Height<7||line.Height>28||
            value.Length<6||value.Length>32||line.Width>500||value.IndexOfAny(new[]{'0','1'})<0)return;
        int count=0;
        foreach(char c in value){
            if(c>='0'&&c<='9')count++;
            else if(" .,:-+/%".IndexOf(c)<0)return;
        }
        if(count<6)return;
        var s=new Strip(pixels,stride,line);
        if(s.contrast<90)return;
        var raw=value.Replace(" ","");
        foreach(int threshold in new[]{85,123,155}){
            var parts=Split(s,threshold);
            if(parts==null||parts.Count!=raw.Length)continue;
            int start=digits.Count;
            for(int i=0;i<raw.Length&&digits.Count<12;i++){
                var p=parts[i];
                if(raw[i]!='0'&&raw[i]!='1')continue;
                if(p.w<line.Height*.26||p.w>line.Height*.88||p.sy<line.Height*.21)continue;
                p.symbol=raw[i];
                digits.Add(new Digit{ink=p,height=line.Height,shade=line.background});
            }
            if(digits.Count!=start)return;
        }
    }
    char CompareDigit(Shape p,int height,char c,int shade){
        if(digits.Count==0||"0Oo1Il|".IndexOf(c)<0)return c;
        bool round="0Oo".IndexOf(c)>=0;
        foreach(var d in digits){
            if((d.ink.symbol=='0')!=round||height!=d.height||Math.Abs(shade-d.shade)>12)continue;
            if(Math.Abs(d.ink.sx-p.sx)>.3||Math.Abs(d.ink.sy-p.sy)>.24)continue;
            if(p.Cost(d.ink,1,(int)Math.Round(d.ink.cy-p.cy))<.025)
                return d.ink.symbol;
        }
        return c;
    }
    // A bare stem, a cap with two bars and a digit with a left shoulder
    // differ in how far their ink extends from the centre column. Use this
    // only for compact mixed codes, never prose, URLs or a numeric field.
    static char Stem(Strip s,Shape p,int top,int bottom,int cap,int baseline,char c){
        int width=p.right-p.left,h=bottom-top;
        if(h<8||width>h*.80||Math.Abs(bottom-baseline)>1)return c;
        int x0=p.right,x1=p.left;
        for(int x=p.left;x<p.right;x++){
            int hits=0;
            for(int y=top+h/3;y<bottom-h/4;y++)if(s.ink[y*s.w+x]>=95)hits++;
            if(hits>=Math.Max(2,h/4)){x0=Math.Min(x,x0);x1=Math.Max(x,x1);}
        }
        if(x0>x1)return c;
        int tl=0,tr=0,bl=0,br=0;
        for(int y=top;y<bottom;y++)for(int x=p.left;x<p.right;x++){
            if(s.ink[y*s.w+x]<110)continue;
            if(y<top+h/3){tl=Math.Max(tl,x0-x);tr=Math.Max(tr,x-x1);}
            if(y>=bottom-h/4){bl=Math.Max(bl,x0-x);br=Math.Max(br,x-x1);}
        }
        if(tl>=1&&tr>=1&&bl>=1&&br>=1&&Math.Abs(tl-tr)<=1&&Math.Abs(bl-br)<=1&&
           Math.Abs(tl-bl)+Math.Abs(tr-br)<=1&&top>=cap-1)return 'I';
        if(top<cap&&bottom==baseline&&tl<=1&&tr==0&&br<=2)return 'l';
        if(c=='1'&&width<=Math.Max(2,h/5)&&tl+tr+bl+br==0&&top>=cap)return 'I';
        if((c=='l'||c=='I')&&tl>=2&&tr==0&&top>=cap&&
            (br==0&&bl==0||br>0&&bl>0&&Math.Abs(br-bl)<=1)){
            int overhang=0;
            for(int y=top;y<top+h/3;y++)
                if(s.ink[y*s.w+x0-1]>=95)overhang++;
            if(overhang>=2)return '1';
        }
        return c;
    }
    // Restrict decisions to a word with mixed alphanumerics. The bar of
    // an I carries useful local evidence even if a remote glyph was lost.
    string CodeShapes(Strip s,string hint,LocalLines.Band line,int offset){
        if(s.h<8||s.h>32||s.w>510||hint.Length>64||hint.Length<4||line.raw==null)return null;
        int strong=0,ambiguous=0;
        bool letter=false,digit=false;
        foreach(char ch in hint){
            if("0Oo1Il".IndexOf(ch)>=0)ambiguous++;
            if(ch>='A'&&ch<='Z'){letter=true;if(ch!='I'&&ch!='O')strong++;}
            else if(ch>='0'&&ch<='9'){digit=true;if(ch!='0'&&ch!='1')strong++;}
            else if(ch>='a'&&ch<='z'){letter=true;if(ch!='o'&&ch!='l')return null;}
            else if(" -_/:".IndexOf(ch)<0)return null;
        }
        if(!letter||!digit||ambiguous<2||strong<2)return null;
        var capTops=new List<int>();var capEnds=new List<int>();
        List<Shape> best=null;
        int[] match=null;
        int max=0;
        foreach(int threshold in new[]{85,120,155}){
            var parts=Split(s,threshold);
            if(parts==null)continue;
            int raw=0,hits=0;
            int[] map=new int[hint.Length];
            int prev=-1;
            for(int i=0;i<hint.Length;i++){
                map[i]=-1;
                if(hint[i]==' ')continue;
                while(raw<line.raw.Length&&(Char.IsWhiteSpace(line.raw[raw])||line.centers[raw]<offset))raw++;
                if(raw>=line.raw.Length)break;
                int mid=line.centers[raw++]-offset;
                int found=-1,dist=10000;
                for(int j=prev+1;j<parts.Count;j++){
                    Shape p=parts[j];
                    if(mid+1<p.left)break;
                    if(mid>=p.right+1)continue;
                    int d=Math.Abs(mid*2-p.left-p.right);
                    if(d<dist){dist=d;found=j;}
                }
                if(found<0)continue;
                map[i]=prev=found;
                hits++;
            }
            if(hits>max){max=hits;match=map;best=parts;}
        }
        if(best==null||max<4)return null;
        int[] top=new int[hint.Length],end=new int[hint.Length];
        for(int i=0;i<hint.Length;i++){
            if(match[i]<0)continue;
            Shape p=best[match[i]];
            top[i]=s.h;
            for(int x=p.left;x<p.right;x++)for(int y=0;y<s.h;y++)if(s.ink[y*s.w+x]>=100){
                top[i]=Math.Min(top[i],y);end[i]=Math.Max(end[i],y+1);
            }
            if(end[i]-top[i]<7||"0Oo1Il".IndexOf(hint[i])>=0)continue;
            if(!Char.IsLetterOrDigit(hint[i]))continue;
            capTops.Add(top[i]);capEnds.Add(end[i]);
        }
        if(capTops.Count<2)return null;
        capTops.Sort();capEnds.Sort();
        int cap=capTops[capTops.Count/2],baseY=capEnds[capEnds.Count/2],em=baseY-cap;
        if(em<7)return null;
        char[] result=hint.ToCharArray();bool changed=false;
        for(int i=0;i<hint.Length;i++){
            char ch=hint[i];
            if(match[i]<0||"0Oo1Il".IndexOf(ch)<0||Math.Abs(end[i]-baseY)>1)continue;
            int height=end[i]-top[i];
            Shape p=best[match[i]];
            if(height<em*.52||height>em*1.22)continue;
            if(i>0&&i+1<hint.Length&&Char.IsDigit(hint[i-1])&&Char.IsDigit(hint[i+1])&&Char.IsDigit(ch))continue;
            char n=ch;
            if("0Oo".IndexOf(ch)>=0){
                if(height<=em*.84&&top[i]>=cap+2)n='o';
                else if(height>=em*.93&&top[i]<=cap+1){
                    if(p.sx/p.sy<.61)n='0';
                    else if(p.sx/p.sy>.81&&p.sx/p.sy<1.1)n='O';
                }
            }else n=Stem(s,p,top[i],end[i],cap,baseY,ch);
            if(Char.IsLetter(n))n=CompareDigit(p,height,n,line.background);
            if(ch!=n){result[i]=n;changed=true;}
        }
        return changed?new string(result):null;
    }
    string Relative(Strip s,string hint,LocalLines.Band line,int offset){
        if(String.IsNullOrEmpty(hint)||s.w>440||hint.Length>52)return null;
        if(hint.IndexOfAny(AmbiguousChars)<0&&hint.IndexOfAny(OperatorChars)<0)return null;
        var text=hint.ToCharArray();
        var indices=new List<int>();
        for(int i=0;i<text.Length;i++)if(!Char.IsWhiteSpace(text[i]))indices.Add(i);
        if(indices.Count<3)return null;
        List<Shape> parts=null;
        foreach(int threshold in new[]{85,123,155}){
            parts=Split(s,threshold);
            if(parts!=null&&parts.Count==indices.Count)break;
        }
        if(parts==null||parts.Count!=indices.Count)return null;
        int n=parts.Count;
        // A touching pair and a fragmented letter can cancel each other in
        // the component count. Reject shifted correspondences as well.
        int raw=0;
        for(int i=0;i<n;i++){
            while(raw<line.raw.Length&&(Char.IsWhiteSpace(line.raw[raw])||line.centers[raw]<offset))raw++;
            if(raw>=line.raw.Length)return null;
            var p=parts[i];
            int mid=line.centers[raw++]-offset;
            if(mid<p.left-1||mid>p.right+1)return null;
        }
        int[] tops=new int[n],bottoms=new int[n];
        bool numeric=true,op=false;
        var caps=new List<int>();var bases=new List<int>();
        for(int i=0;i<n;i++){
            Shape p=parts[i];int top=s.h,bottom=0;
            for(int y=0;y<s.h;y++)for(int x=p.left;x<p.right;x++){
                if(s.ink[y*s.w+x]<100)continue;
                top=Math.Min(top,y);bottom=Math.Max(bottom,y+1);
            }
            if(bottom<=top)return null;
            tops[i]=top;bottoms[i]=bottom;
            char c=text[indices[i]];
            if(Char.IsLetter(c))numeric=false;
            if(Operators.IndexOf(c)>=0)op=true;
            if(c>='A'&&c<='Z'||c>='0'&&c<='9'||"bdfhklt".IndexOf(c)>=0){
                caps.Add(top);bases.Add(bottom);
            }
        }
        if((numeric&&hint.IndexOf('-')<=0)||caps.Count<2)return null;
        caps.Sort();bases.Sort();
        int cap=caps[(caps.Count-1)/2],baseline=bases[bases.Count/2],em=baseline-cap;
        if(em<7)return null;
        bool changed=false;
        for(int i=0;i<n;i++){
            int k=indices[i];
            char c=text[k],next=c;
            int height=bottoms[i]-tops[i];
            if(op&&i>0&&c>='0'&&c<='9'&&Char.IsLetter(text[indices[i-1]])&&
               height>=3&&height<em*.78&&bottoms[i]<=baseline-em*.26&&tops[i]<tops[i-1])
                next="⁰¹²³⁴⁵⁶⁷⁸⁹"[c-'0'];
            if("0Oo".IndexOf(c)>=0&&Math.Abs(bottoms[i]-baseline)<=1){
                var p=parts[i];
                double aspect=p.sx/p.sy;
                if(tops[i]-cap>=Math.Max(2,em*.16)&&height>=em*.54)next='o';
                else if(!numeric&&c!='o'&&tops[i]<=cap+1&&height>=em*.90){
                    if(aspect<.63)next='0';
                    else if(aspect>.81&&aspect<1.12)next='O';
                }
            }
            if(c=='I'&&tops[i]<cap&&height>em&&bottoms[i]==baseline)next='l';
            if(i>0&&text[indices[i-1]]=='°'&&(c=='℃'||c=='℉'))next=c=='℃'?'C':'F';
            if(!numeric&&Char.IsLetter(c)&&
               !(k>0&&Char.IsLower(hint[k-1]))&&!(k+1<hint.Length&&Char.IsLower(hint[k+1])))
                next=CompareDigit(parts[i],height,next,line.background);
            if(next!=c){text[k]=next;changed=true;}
        }
        return changed?new string(text):null;
    }
    internal string Adjust(byte[] pixels,int stride,LocalLines.Band line,string value){
        if(value==null||line.outline||line.Height>32||line.raw==null)return value;
        // Mixed-script lines use the original CTC centres to isolate Latin
        // runs. Never fit the whole label to a Latin-only character set.
        int from=0;
        while(from<value.Length&&value[from]>=0x4e00&&value[from]<=0x9fff)from++;
        while(from<value.Length&&value[from]==' ')from++;
        if(from+2>=value.Length)return value;
        string hint=value.Substring(from);
        if(hint.IndexOfAny(AmbiguousChars)<0&&hint.IndexOfAny(OperatorChars)<0)return value;
        foreach(char c in hint)if(c>=0x4e00&&c<=0x9fff)return value;
        var run=line;
        if(from>0){
            int count=0;
            for(int i=0;i<from;i++)if(!Char.IsWhiteSpace(value[i]))count++;
            int split=0;
            while(split<line.raw.Length&&count>0)if(!Char.IsWhiteSpace(line.raw[split++]))count--;
            while(split<line.raw.Length&&Char.IsWhiteSpace(line.raw[split]))split++;
            if(split==0||split>=line.raw.Length)return value;
            int x=line.x+(line.centers[split-1]+line.centers[split])/2;
            if(x<=line.x||x+3>=line.r)return value;
            run=new LocalLines.Band{x=x,r=line.r,y=line.y,b=line.b,background=line.background};
        }
        var strip=new Strip(pixels,stride,run);
        string replacement=Relative(strip,hint,line,run.x-line.x);
        string local=CodeShapes(strip,replacement??hint,line,run.x-line.x);
        if(local!=null)replacement=local;
        if(replacement==null||DamagesHost(hint,replacement))return value;
        return value.Substring(0,from)+replacement;
    }
    const string Lookalikes="0Oo1Il|©®@";
    // Verify an entire short identifier, including letters without an OCR box.
    // Thin strokes alone cannot identify a typeface, so use a second glyph.
    string Identifier(Strip s,LocalLines.Band line,bool sub,bool dark,string hint){
        if(s.h<7||s.h>32||s.w>360)return null;
        int best=int.MaxValue;string output=null;int[] centers=null;
        // Probe the calibrated font before spending the bounded atlas
        // budget. A serif at the start may touch the next glyph, so also
        // try the baseline from interior letters.
        for(int index=-1;index<Families.Length;index++)
        for(int size=index<0?pageSize:Math.Max(8,s.h-1);size<=(index<0?pageSize:Math.Min(32,s.h*3/2+3));size++){
            string face=index<0?pageFace:Families[index];
            if(face==null||index<0&&(screen||sub||dark!=pageDark))continue;
            var keys=Render(face,size,sub,dark,false);
            if(keys==null)break;
            var bases=new HashSet<int>();
            int examined=0;
            for(int x=s.Next(0);x<s.w&&examined<8;x=s.Next(s.End(x)),examined++){
                int end=s.End(x),top=s.h;
                for(int i=x;i<end;i++)top=Math.Min(top,s.top[i]);
                if(end-x<s.h/4)continue;
                foreach(var g in keys){
                    if(Lookalikes.IndexOf(g.symbol)<0||g.width>end-x)continue;
                    int origin=top-g.top;
                    if(s.Error(x,origin,g)>10||!bases.Add(origin))continue;
                    var all=Render(face,size,sub,dark,true);
                    if(all==null)break;
                    string value;int cost;
                    if(!Decode(s,origin,all,line,out value,out cost,false,hint)||cost>=best)continue;
                    best=cost;output=value;centers=line.centers;
                    if(best==0)return output;
                }
            }
        }
        if(output!=null){line.raw=output;line.centers=centers;}
        return output;
    }
    // A circled letter has ink inside the ring. Test only isolated,
    // roughly square marks with evidence of an interior stroke.
    int probes;
    internal string Enclosed(byte[] source,int w,int h,TextReader.Token token){
        int x=token.x,y=token.y,r=token.r,b=token.b;
        int width=r-x,height=b-y;
        if(probes>=12||token.text.Length!=1||"0Oo@©®?".IndexOf(token.text[0])<0||
           width<7||height<7||width>32||height>32||Math.Abs(width-height)>3||
           x<0||y<0||r>w||b>h)return null;
        int[] shades=new int[256];
        int peak=0,total=0;
        for(int j=Math.Max(y-1,0);j<Math.Min(h,b+1);j++)for(int i=Math.Max(x-1,0);i<Math.Min(w,r+1);i++){
            if(j>=y&&j<b&&i>=x&&i<r)continue;
            int gray=LocalLines.Gray(source,j*w+i);
            shades[gray]++;total++;
        }
        if(total<width){
            for(int j=y;j<b;j++)for(int i=x;i<r;i++){
                if((j==y||j==b-1)&&(i==x||i==r-1)){
                    shades[LocalLines.Gray(source,j*w+i)]++;total++;
                }
            }
        }
        for(int i=0;i<256;i++){peak+=shades[i];if(2*peak>=total){peak=i;break;}}
        var band=new LocalLines.Band{x=x,y=y,r=r,b=b,background=peak};
        var s=new Strip(source,w,band);
        int inner=0;
        for(int j=height/4;j<height-height/4;j++)for(int i=width/4;i<width-width/4;i++)
            if(s.ink[j*width+i]>105)inner++;
        if(inner<Math.Max(3,width/2))return null;
        int first=s.Next(0),end=width,top=height;
        while(end>first&&s.bottom[end-1]==0)end--;
        for(int i=first;i<end;i++)top=Math.Min(top,s.top[i]);
        int best=100,second=100;char result='\0';
        probes++;
        var observed=new Shape(s.ink,width,first,end,height,0,'?');
        double closest=.14,runner=.20;char fitted='\0';
        foreach(string face in Families)for(int size=Math.Max(8,height-2);size<=Math.Min(32,height*3/2+2);size++){
            var templates=Render(face,size,false,peak<110,false,false,true);
            if(templates==null)break;
            foreach(var g in templates){
                if(Math.Abs(g.width-end+first)>1)continue;
                if(g.width==end-first){
                    int error=s.Error(first,top-g.top,g);
                    if(error<best){
                        if(g.symbol!=result)second=best;
                        best=error;result=g.symbol;
                    }else if(g.symbol!=result)second=Math.Min(second,error);
                }
                var sample=new Shape(g.ink,g.width,0,g.width,g.height,g.top,g.symbol);
                double score=observed.Cost(sample,(end-first)/(double)g.width,g.top-top);
                if(score<closest){
                    if(g.symbol!=fitted)runner=closest;
                    closest=score;fitted=g.symbol;
                }else if(g.symbol!=fitted)runner=Math.Min(runner,score);
            }
        }
        if(closest+.022<runner&&(fitted=='©'||fitted=='®'))return fitted.ToString();
        // On a translucent background the outer edge may be faint. For a
        // copyright sign also require the open right side of the inner C.
        int bottom=0;
        for(int i=first;i<end;i++)bottom=Math.Max(bottom,s.bottom[i]);
        int mid=(top+bottom-1)/2;
        int left=first+(end-first)/4,right=end-1-(end-first)/4;
        bool open=result=='©'&&right>left&&s.ink[mid*width+left]>110&&
            s.ink[mid*width+right]<65&&s.ink[mid*width+(left+right)/2]<70;
        if(best>(open?30:22)||best+5>second||"©®@".IndexOf(result)<0)return null;
        return result.ToString();
    }
    internal string Verify(byte[] input,int w,LocalLines.Band line,string predicted,bool soft=true){
        // Reserve work for later lines when one expression has no match.
        lineLimit=Math.Min(120,atlases+64);
        string raw=line.raw;
        int oldX=line.x,oldR=line.r;
        var oldCenters=line.centers;
        var result=Check(input,w,line,predicted,soft);
        if(result!=null&&predicted!=null){
            // Leave the recognizer's spacing intact on equivalent runs.
            // A letter-only DNS suffix should not acquire digits during
            // shape disambiguation.
            if(result.Replace(" ","")==predicted.Replace(" ","")||DamagesHost(predicted,result)){
                line.x=oldX;line.r=oldR;line.raw=raw;line.centers=oldCenters;
                return predicted;
            }
        }
        return result;
    }
    static bool DamagesHost(string before,string after){
        int at=before.LastIndexOf('@'),uri=before.IndexOf("://",StringComparison.Ordinal);
        int start=uri>=0?uri+3:at>=0?at+1:-1;
        if(start<0||start>=before.Length)return false;
        int end=before.IndexOfAny(new[]{'/','?',':','#',' '},start);
        if(end<0)end=before.Length;
        int dot=before.LastIndexOf('.',end-1);
        if(dot<=start||end-dot<3||end>after.Length||before.Length!=after.Length||after[dot]!='.')return false;
        bool digit=false;
        for(int i=dot+1;i<end;i++){
            if(!Char.IsLetter(before[i]))return false;
            if(Char.IsDigit(after[i]))digit=true;
        }
        return digit;
    }
    string Check(byte[] input,int w,LocalLines.Band line,string predicted,bool allowSoft){
        if(line.outline||line.Height<7||line.Height>32||line.Width>540||line.Width<line.Height*2)return null;
        string hint=predicted??string.Join("",line.old.ConvertAll(t=>t.text));
        bool equation=hint.IndexOfAny(OperatorChars)>=0;
        bool checkId=!equation&&hint.Length<=48&&(hint.Length==0||hint.IndexOfAny(AmbiguousChars)>=0||
            hint.IndexOfAny(Digits)>=0);
        if(!equation&&!checkId){
            if(!allowSoft||hint.Length>12||predicted!=null)return null;
            checkId=true;
        }
        if(checkId){
            int broad=0,letters=0;
            bool identifier=false;
            foreach(char c in hint){
                if(c>=0x4e00&&c<=0x9fff)broad++;
                else if(Char.IsDigit(c)||"©®@_/-".IndexOf(c)>=0)identifier=true;
                else if(Char.IsLetter(c)&&Lookalikes.IndexOf(c)<0)letters++;
            }
            // A Latin-only template cannot verify Chinese prose. Leave
            // full sentences to the line model and reserve the budget for
            // compact codes, mixed strings and mathematical expressions.
            if(predicted!=null){
                int digits=0;bool onlyNumbers=true;
                foreach(char c in hint){
                    if(Char.IsDigit(c))digits++;
                    else if(" .,:+-/%".IndexOf(c)<0){onlyNumbers=false;break;}
                }
                if(onlyNumbers&&digits>=6&&hint.IndexOf('.')>=0)return null;
            }
            if((broad>=3&&(predicted!=null||!identifier))||(!identifier&&letters>7&&hint.IndexOf(' ')>=0))return null;
        }
        int colored=0;
        for(int y=line.y;y<line.b;y++)for(int x=line.x;x<line.r;x++){
            int p=(w*y+x)*4;
            if(Math.Abs(input[p]-input[p+2])>18)colored++;
        }
        var s=new Strip(input,w,line);
        int components=0;
        for(int x=s.Next(0);x<s.w;x=s.Next(s.End(x)))components++;
        bool sub=colored>line.Width/4,dark=line.background<110;
        if(allowSoft&&!equation&&s.contrast>=40&&s.contrast<110&&
            (predicted==null||hint.IndexOfAny(new[]{'(',')','/',';'})<0)){
            // Rechecking a recognized word in a small symbol dictionary can
            // turn a lowercase letter into an isolated capital.
            bool word=false;
            if(predicted!=null)for(int i=1;i<predicted.Length;i++)
                if(Char.IsLower(predicted[i])&&Char.IsLower(predicted[i-1]))word=true;
            if(word)return null;
            // The first pass can clip a faint initial or final stem.
            int left=line.x,right=line.r;
            int reach=Math.Min(6,Math.Max(3,s.h/3));
            for(int n=1;n<=reach;n++)for(int y=line.y;y<line.b;y++){
                int i=line.x-n,j=line.r+n-1;
                if(i>=0&&Math.Abs(LocalLines.Gray(input,y*w+i)-line.background)>s.contrast*.31)left=Math.Min(left,i);
                if(j<w&&Math.Abs(LocalLines.Gray(input,y*w+j)-line.background)>s.contrast*.31)right=Math.Max(right,j+1);
            }
            if(left==line.x&&right==line.r)return Resampled(s,line,sub,dark);
            var expanded=new LocalLines.Band{x=left,y=line.y,r=right,b=line.b,background=line.background};
            string soft=Resampled(new Strip(input,w,expanded),expanded,sub,dark);
            if(soft==null)return null;
            line.raw=expanded.raw;line.centers=expanded.centers;line.x=left;line.r=right;
            return soft;
        }
        if(components<2||components>48||(!sub&&s.contrast>=110&&s.Continuous()))return null;
        if(pageGlyphs!=null&&pageDark==dark){
            string result=Match(s,line,hint,equation);
            if(result!=null)return result;
            if(screen&&sub&&s.h>=pageSize*.5&&s.h<=pageSize*1.12)return null;
        }
        if(checkId){
            string id=Identifier(s,line,sub,dark,hint);
            if(id!=null)return id;
            if(hint.Length!=0)return null;
        }
        foreach(string face in Families)for(int size=Math.Max(8,s.h-2);size<=Math.Min(32,s.h*3/2+2);size++){
            var keys=Render(face,size,sub,dark,false);
            if(keys==null)continue;
            for(int x=s.Next(0);x<s.w;){
                int end=s.End(x),top=s.h;
                for(int i=x;i<end;i++)top=Math.Min(top,s.top[i]);
                foreach(var g in keys){
                    if(Operators.IndexOf(g.symbol)<0)continue;
                    int origin=top-g.top;
                    int width=end-x;
                    if(width==g.width){if(s.Error(x,origin,g)>10)continue;}
                    else if(width!=g.width+1||s.Error(x,origin,g,2)>14)continue;
                    var all=Render(face,size,sub,dark,true);
                    if(all==null)continue;
                    string result;
                    int cost;
                    if(Decode(s,origin,all,line,out result,out cost,true,hint))return result;
                }
                x=s.Next(end);
            }
        }
        return null;
    }
}
#endif
