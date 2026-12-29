#if LOCAL_LINES
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Runtime.InteropServices;
using System.Text;

// One isolated printed expression per invocation. No model, network, Python,
// file, clipboard or screen access. The source stays in the reader process.
internal sealed class MathReader {
    const int Side=18;
    const string Alphabet="0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"+
        "+-=()[]/<>×÷±≤≥≠≈∞πΔΣαβγθλμσωφ";
    struct Box {
        internal int x,y,r,b;
        internal int Width{get{return r-x;}}
        internal int Height{get{return b-y;}}
        internal Box(int x,int y,int r,int b){this.x=x;this.y=y;this.r=r;this.b=b;}
    }
    sealed class Shape {
        internal byte[] cells;
        internal double ratio;
        internal int holes;
        internal char symbol;
    }
    readonly List<Shape> alphabet=new List<Shape>();
    readonly int stride;
    readonly byte[] ink;
    int pieces,work;
    readonly byte[] source;
    List<TextReader.Row> hints;
    // Pay for a system second opinion only when two outlines are close.
    char Corroborate(Box a,char best,char other){
        if(source.Length>4*640000)return best;
        if(hints==null){
            hints=new List<TextReader.Row>();
            try{
                int h=ink.Length/stride;
                int scale=TextReader.SampleScale(source,stride,h);
                using(var image=TextReader.Image(source,stride,h,scale)){
                    var result=TextReader.Recognize(image);
                    if(result!=null)hints=TextReader.Rows(result,scale,stride,h);
                }
            }catch(Exception){return best;}
        }
        int cx=(a.x+a.r)/2,cy=(a.y+a.b)/2;
        foreach(var row in hints)foreach(var token in row.words){
            if(cx<token.x||cy<token.y||cx>=token.r||cy>=token.b||token.text.Length!=1)continue;
            if(token.text[0]==other)return other;
        }
        return best;
    }
    MathReader(byte[] input,int w,int h){
        source=input;stride=w;ink=new byte[w*h];
        int min=255,max=0;
        long sum=0;
        for(int i=0;i<ink.Length;i++){
            int p=i*4;
            int value=(input[p]*29+input[p+1]*150+input[p+2]*77+128)>>8;
            min=Math.Min(min,value);max=Math.Max(max,value);sum+=value;
            ink[i]=(byte)value;
        }
        if(max-min<28)throw new FormatException();
        bool dark=sum*2<(long)(max+min)*ink.Length;
        for(int i=0;i<ink.Length;i++){
            int value=(dark?ink[i]-min:max-ink[i])*255/(max-min);
            ink[i]=(byte)(value<84?0:value);
        }
    }
    static Box Tight(byte[] data,int w,Box area){
        var rect=new Box(area.r,area.b,area.x,area.y);
        for(int y=area.y;y<area.b;y++)for(int x=area.x;x<area.r;x++){
            if(data[w*y+x]==0)continue;
            rect.x=Math.Min(rect.x,x);rect.y=Math.Min(rect.y,y);
            rect.r=Math.Max(rect.r,x+1);rect.b=Math.Max(rect.b,y+1);
        }
        return rect;
    }
    Box Crop(int x,int y,int r,int b){
        if(r<=x||b<=y)return new Box();
        work+= (r-x)*(b-y);
        if(work>18000000)throw new FormatException();
        return Tight(ink,stride,new Box(x,y,r,b));
    }
    // Area averages retain the shape of a diagonal when sampling a thin stroke.
    readonly int[] sums=new int[Side*Side];
    readonly byte[] cells=new byte[Side*Side];
    byte[] gray,scan;
    Shape Describe(byte[] data,int w,Box a,char ch){
        Array.Clear(sums,0,sums.Length);
        for(int y=0;y<a.Height;y++)for(int x=0;x<a.Width;x++){
            int p=data[(a.y+y)*w+a.x+x];if(p==0)continue;
            for(int j=y*Side/a.Height;j<Side&&j*a.Height<(y+1)*Side;j++){
                int dh=Math.Min((j+1)*a.Height,(y+1)*Side)-Math.Max(j*a.Height,y*Side);
                for(int i=x*Side/a.Width;i<Side&&i*a.Width<(x+1)*Side;i++){
                    int dw=Math.Min((i+1)*a.Width,(x+1)*Side)-Math.Max(i*a.Width,x*Side);
                    sums[j*Side+i]+=dh*dw*p;
                }
            }
        }
        for(int i=0;i<cells.Length;i++)cells[i]=(byte)(sums[i]/(a.Width*a.Height));
        // Weight nearby ink rather than requiring antialiased edge pixels
        // to land on exactly the same cell at different font sizes.
        var filtered=new byte[cells.Length];
        for(int y=0;y<Side;y++)for(int x=0;x<Side;x++){
            int total=0;
            for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
                int u=x+dx,v=y+dy;
                if(u>=0&&u<Side&&v>=0&&v<Side)
                    total+=cells[v*Side+u]*(dx==0?2:1)*(dy==0?2:1);
            }
            filtered[y*Side+x]=(byte)((total+8)/16);
        }
        // Count enclosed counters before smoothing. Reuse the scratch
        // cells for the flood fill and ignore isolated antialiasing dots.
        int holes=0;
        for(int start=0;start<cells.Length;start++){
            if(cells[start]>=100)continue;
            bool exterior=false;
            int tail=1;sums[0]=start;cells[start]=255;
            for(int pos=0;pos<tail;pos++){
                int i=sums[pos],x=i%Side;
                if(x==0||x+1==Side||i<Side||i>=cells.Length-Side)exterior=true;
                for(int d=0;d<4;d++){
                    if((d==0&&x==0)||(d==1&&x+1==Side))continue;
                    int near=i+(d==0?-1:d==1?1:d==2?-Side:Side);
                    if(near<0||near>=cells.Length||cells[near]>=100)continue;
                    cells[near]=255;sums[tail++]=near;
                }
            }
            if(!exterior&&tail>=4)holes++;
        }
        return new Shape{symbol=ch,cells=filtered,holes=holes,ratio=a.Width/(double)a.Height};
    }
    void Face(string face,FontStyle style,int size=32,string letters=Alphabet){
        int cell=12+size*5/4,cols=12,w=cell*cols;
        int h=cell*((letters.Length+cols-1)/cols);
        using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
            using(var g=Graphics.FromImage(bmp))
            using(var font=new Font(face,size,style,GraphicsUnit.Pixel))
            using(var fmt=new StringFormat(StringFormat.GenericTypographic)){
                // Give every template an explicit anchor. An inherited centre
                // alignment at the left inset clips wide glyphs into neighbours.
                fmt.Alignment=StringAlignment.Center;
                fmt.LineAlignment=StringAlignment.Near;
                g.Clear(Color.White);g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
                for(int i=0;i<letters.Length;i++)
                    g.DrawString(letters[i].ToString(),font,Brushes.Black,(i%cols)*cell+cell/2,(i/cols)*cell+1,fmt);
            }
            // Only one row of the atlas participates in matching at a time.
            if(gray==null||gray.Length<w*cell)gray=new byte[w*cell];
            if(scan==null||scan.Length<4*w)scan=new byte[4*w];
            var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            try{
                for(int first=0;first<letters.Length;first+=cols){
                    for(int j=0;j<cell;j++){
                        int row=(first/cols)*cell+j;
                        Marshal.Copy(IntPtr.Add(bits.Scan0,bits.Stride*row),scan,0,4*w);
                        for(int x=0;x<w;x++)gray[j*w+x]=(byte)(scan[4*x]<172?255-scan[4*x]:0);
                    }
                    for(int i=first;i<Math.Min(first+cols,letters.Length);i++){
                        int x=(i-first)*cell;
                        var a=Tight(gray,w,new Box(x,0,x+cell,cell));
                        if(a.Width>0&&a.Height>0)alphabet.Add(Describe(gray,w,a,letters[i]));
                    }
                }
            }finally{bmp.UnlockBits(bits);}
        }
    }
    static string Latex(char ch){
        switch(ch){
        case '×':return @"\times ";case '÷':return @"\div ";case '±':return @"\pm ";
        case '≤':return @"\le ";case '≥':return @"\ge ";case '≠':return @"\ne ";
        case '≈':return @"\approx ";case '∞':return @"\infty ";case 'π':return @"\pi ";
        case 'Δ':return @"\Delta ";case 'Σ':return @"\Sigma ";case 'α':return @"\alpha ";
        case 'β':return @"\beta ";case 'γ':return @"\gamma ";case 'θ':return @"\theta ";
        case 'λ':return @"\lambda ";case 'μ':return @"\mu ";case 'σ':return @"\sigma ";
        case 'ω':return @"\omega ";case 'φ':return @"\phi ";
        default:return ch.ToString();
        }
    }
    readonly HashSet<int> sizes=new HashSet<int>();
    // Hinting can close counters at one size and open them at the next.
    // Use the measured cap height, including competing letters, rather
    // than assuming that a numerator or denominator is numeric.
    void MatchSize(int height){
        if(height<10||height>32||sizes.Count>=3||!sizes.Add(height))return;
        foreach(string face in new[]{"Arial","Segoe UI","Calibri","Georgia","Cambria","Times New Roman"}){
            int center=(int)Math.Round(height*(face=="Calibri"?1.56:face=="Times New Roman"?1.52:1.42));
            for(int size=center-2;size<=center+2;size++)
                Face(face,FontStyle.Regular,size,"0123456789BlLIOoSDZGqbsagθ]");
        }
    }
    string Glyph(Box a,int height){
        if(a.Width>=3*a.Height&&a.Width>=5){
            // A wide block (including noise) is not automatically a minus.
            if(a.Height*3>height||!Solid(a,(a.y+a.b)/2))throw new FormatException();
            return "-";
        }
        if(a.Height<=height/4&&a.Width<=height/4)return ".";
        if(a.Height<4||a.Width>2*a.Height||++pieces>96)throw new FormatException();
        if(alphabet.Count==0){
            Face("Times New Roman",FontStyle.Italic);
            Face("Cambria",FontStyle.Italic);
            Face("Georgia",FontStyle.Italic);
            Face("Palatino Linotype",FontStyle.Italic);
            Face("Cambria Math",FontStyle.Regular);
            Face("Arial",FontStyle.Regular);
            Face("Times New Roman",FontStyle.Regular);
            Face("Segoe UI",FontStyle.Regular);
            Face("Calibri",FontStyle.Regular);
            Face("Cambria",FontStyle.Regular);
            Face("Georgia",FontStyle.Regular);
        }
        MatchSize(a.Height);
        double cost;
        char candidate=Match(a,out cost);
        // A one-pixel antialiased bridge can merge two glyphs. Split only
        // if a weak vertical seam separates two strong, full-height matches.
        if(cost>.36&&a.Height>=10&&a.Height<=48&&a.Width>a.Height&&a.Width<=2*a.Height){
            int seam=0,min=int.MaxValue;
            for(int x=a.x+a.Width/3;x<=a.r-a.Width/3;x++){
                int strength=0;
                for(int y=a.y;y<a.b;y++)
                    strength+=Math.Min(ink[y*stride+x-1],ink[y*stride+x]);
                if(strength==0||strength>185)continue;
                int score=strength+Math.Abs(a.r+a.x-2*x)*4;
                if(score<min){min=score;seam=x;}
            }
            if(seam!=0){
                var left=Crop(a.x,a.y,seam,a.b);
                var right=Crop(seam,a.y,a.r,a.b);
                if(left.Height>=a.Height*.9&&right.Height>=a.Height*.9&&left.Width>2&&right.Width>2){
                    double ca,cb;
                    char l=Match(left,out ca),r=Match(right,out cb);
                    if(ca<.23&&cb<.23&&ca+cb<cost-.05&&Char.IsLetterOrDigit(l)&&Char.IsLetterOrDigit(r)){
                        if(++pieces>96)throw new FormatException();
                        return Latex(l)+Latex(r);
                    }
                }
            }
        }
        if(candidate=='\0')throw new FormatException();
        return Latex(candidate);
    }
    char Match(Box a,out double best){
        var target=Describe(ink,stride,a,'?');
        best=.54;
        double latinA=1,alpha=1;char candidate='\0';
        foreach(var g in alphabet){
            double ratio=Math.Abs(Math.Log(target.ratio/g.ratio));
            if(ratio>.63)continue;
            int diff=0,weight=0;
            for(int i=0;i<target.cells.Length;i++){
                int v=target.cells[i],u=g.cells[i];
                diff+=Math.Abs(v-u);weight+=Math.Max(v,u);
            }
            double cost=diff/(double)Math.Max(1,weight)+.22*ratio+.13*Math.Abs(target.holes-g.holes);
            if(g.symbol=='a')latinA=Math.Min(latinA,cost);
            if(g.symbol=='α')alpha=Math.Min(alpha,cost);
            if(cost<best){best=cost;candidate=g.symbol;}
        }
        if((candidate=='α'||candidate=='a')&&best>.3&&Math.Abs(latinA-alpha)<.12)
            candidate=Corroborate(a,candidate,candidate=='a'?'α':'a');
        return candidate;
    }
    // Structural bars have separate ink above and below, or a radical
    // descending from the left of the roof. An equals sign fails both tests.
    bool Structure(Box a,int depth,out string expression){
        expression=null;
        var bars=new List<Box>();
        for(int y=a.y;y<a.b;y++){
            int start=-1;
            for(int x=a.x;x<=a.r;x++){
                if(x<a.r&&ink[y*stride+x]!=0){if(start<0)start=x;continue;}
                if(start<0)continue;
                if(x-start>=8){
                    if(bars.Count>=160)throw new FormatException();
                    bars.Add(new Box(start,y,x,y+1));
                }
                start=-1;
            }
        }
        bars.Sort((l,r)=>r.Width.CompareTo(l.Width));
        foreach(var bar in bars){
            if(bar.Width<a.Height/5)continue;
            int top=bar.y,end=bar.b;
            while(top>a.y&&Solid(bar,top-1))top--;
            while(end<a.b&&Solid(bar,end))end++;
            if(end-top>Math.Max(3,bar.Width/7))continue;
            int gap=Math.Max(1,(end-top)/2);
            if(end+gap>=a.b)continue;
            var low=Crop(bar.x,end+gap,bar.r,a.b);
            if(low.Height<4||low.Width<1||low.Width>bar.Width-1)continue;
            if(top-a.y<Math.Max(3,a.Height/6)&&bar.x>a.x+3){
                int hook=bar.x;
                while(hook>a.x&&Column(a,hook-1))hook--;
                if(hook==bar.x)continue;
                var stem=Crop(hook,a.y,bar.x+1,a.b);
                int skip=bar.x+1;
                while(skip<bar.r&&Column(new Box(bar.x,end,bar.r,a.b),skip))skip++;
                var inside=Crop(skip,end,bar.r,a.b);
                if(inside.Height>=4&&stem.Height>=inside.Height&&stem.Width>=4&&
                   stem.Width<=stem.Height&&stem.b>=inside.b-2){
                    expression=Part(Crop(a.x,a.y,hook,a.b),depth)+@"\sqrt{"+Part(inside,depth)+"}"+
                        Part(Crop(bar.r,a.y,a.r,a.b),depth);
                    return true;
                }
            }
            if(top-gap<=a.y)continue;
            var high=Crop(bar.x,a.y,bar.r,top-gap);
            if(high.Height<4||high.Width<1||high.Width>=bar.Width)continue;
            if(Math.Abs(high.x+high.r-bar.x-bar.r)>bar.Width/2||
               Math.Abs(low.x+low.r-bar.x-bar.r)>bar.Width/2)continue;
            if(Count(bar,top-1)>0||Count(bar,end)>0)continue;
            expression=Part(Crop(a.x,a.y,bar.x,a.b),depth)+@"\frac{"+Part(high,depth)+"}{"+
                Part(low,depth)+"}"+Part(Crop(bar.r,a.y,a.r,a.b),depth);
            return true;
        }
        return false;
    }
    int Count(Box a,int y){
        int n=0;
        for(int x=a.x;x<a.r;x++)if(ink[y*stride+x]!=0)n++;
        return n;
    }
    bool Solid(Box a,int y){return Count(a,y)*5>=a.Width*4;}
    bool Column(Box a,int x){
        for(int y=a.y;y<a.b;y++)if(ink[y*stride+x]!=0)return true;
        return false;
    }
    string Part(Box a,int depth){
        if(a.Width<=0||a.Height<=0)return "";
        if(depth>7||a.Height>900)throw new FormatException();
        string expression;
        if(Structure(a,depth+1,out expression))return expression;
        var letters=new List<Box>();
        int start=-1,height=0;
        for(int x=a.x;x<=a.r;x++){
            if(x<a.r&&Column(a,x)){if(start<0)start=x;continue;}
            if(start<0)continue;
            var glyph=Crop(start,a.y,x,a.b);
            height=Math.Max(height,glyph.Height);
            letters.Add(glyph);start=-1;
            if(letters.Count>96)throw new FormatException();
        }
        var output=new StringBuilder();
        char script='\0';
        Box anchor=new Box();
        foreach(var g in letters){
            char next='\0';
            if(output.Length>0&&g.Height*10<=anchor.Height*9&&g.Height>=4){
                if(g.b<=anchor.b-anchor.Height*.33&&g.y<anchor.y)next='^';
                else if(g.y>=anchor.b-anchor.Height*.45&&g.b>anchor.b+1)next='_';
            }
            if(next=='\0')anchor=g;
            if(next!=script){
                if(script!='\0')output.Append('}');
                if(next!='\0')output.Append(next).Append('{');
                script=next;
            }
            output.Append(Glyph(g,height));
        }
        if(script!='\0')output.Append('}');
        return output.ToString().TrimEnd();
    }
    internal static string Read(byte[] input,int w,int h){
        try{
            if(w<4||h<5||w>4096||h>4096||w*h>3000000||input.Length!=4*w*h)return null;
            var reader=new MathReader(input,w,h);
            var box=reader.Crop(0,0,w,h);
            if(box.Height<5||box.Width<3)return null;
            string value=reader.Part(box,0);
            return value.Length==0||value.Length>2048?null:value;
        }catch(FormatException){return null;}
    }
}
#endif
