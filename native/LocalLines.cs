#if LOCAL_LINES
using System;
using System.Collections.Generic;
using System.Text;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Windows.AI.MachineLearning;
using Windows.Storage.Streams;
using Row=TextReader.Row;
using Token=TextReader.Token;

// Optional line recognizer for horizontal screen text. No file or network
// access. This type is only resolved inside the isolated reader process.
internal static class LocalLines {
    static int Gray(byte[] data,int i){
        int p=i*4;
        return (data[p]*29+data[p+1]*150+data[p+2]*77+128)>>8;
    }
    internal sealed class Band {
        internal int x,y,r,b,background;
        internal List<Token> old=new List<Token>();
        internal int Width{get{return r-x;}}
        internal int Height{get{return b-y;}}
        internal int Padding{get{return Math.Max(2,Height/7);}}
        internal int Size{get{return (int)Math.Round((Width+2*Padding)*48.0/(Height+2*Padding));}}
    }
    // For a uniform document background, recover complete lines even when a
    // native detection skips a word. Long gaps remain separate text blocks.
    static bool NewColumn(byte[] data,int w,int y,int left,int right){
        // A short gutter between two tinted cells is significant even when
        // neither cell has a border. Probe the blank scanline above the text.
        if(y<1)return false;
        int a=4*((y-1)*w+Math.Max(0,left-3)),b=4*((y-1)*w+Math.Min(w-1,right+2));
        int color=0;
        for(int c=0;c<3;c++)color+=Math.Abs(data[a+c]-data[b+c]);
        return color>=18;
    }
    static List<Band> Bands(byte[] input,int w,int h,int bg){
        List<Band> bands=new List<Band>();
        int[] xs=new int[w];
        int top=-1;
        for(int y=0;y<=h;y++){
            int count=0;
            if(y<h){
                for(int x=0;x<w;x++)if(Math.Abs(Gray(input,y*w+x)-bg)>38){xs[x]++;count++;}
            }
            if(count>0){
                if(top<0)top=y;
                continue;
            }
            if(top<0)continue;
            int height=y-top;
            if(height>=6&&height<=80){
                int start=-1,right=0;
                for(int x=0;x<=w;x++){
                    if(start>=0&&(x==w||x-right>Math.Max(16,2*height)||
                        (xs[x]>0&&x-right>=Math.Max(7,height*2/3)&&NewColumn(input,w,top,right,x)))){
                        if(right-start>=4)bands.Add(new Band{x=start,y=top,r=right,b=y});
                        if(bands.Count>12)return null;
                        start=-1;
                    }
                    if(x<w&&xs[x]>0){if(start<0)start=x;right=x+1;}
                }
            }
            Array.Clear(xs,0,w);top=-1;
        }
        return bands;
    }
    static int Axis(int i,int extent,int size){
        return Math.Min((extent-1)*256,Math.Max(0,((2*i+1)*extent*128)/size-128));
    }
    // Read only the frozen pixels supplied by the caller. Margin outside
    // an individual line is filled with its background, never another row.
    static float[] Normalize(byte[] input,int w,Band line,int bg){
        int width=line.Size,pad=line.Padding,stride=width*48;
        int cw=line.Width+2*pad,ch=line.Height+2*pad;
        float[] result=new float[3*stride];
        byte[] crop=new byte[cw*ch];
        for(int i=0;i<crop.Length;i++)crop[i]=(byte)bg;
        for(int y=0;y<line.Height;y++)for(int x=0;x<line.Width;x++)
            crop[(y+pad)*cw+x+pad]=(byte)Gray(input,(line.y+y)*w+line.x+x);
        for(int y=0;y<48;y++){
            int fy=Axis(y,ch,48),a=(fy>>8)*cw,b=Math.Min(ch-1,(fy>>8)+1)*cw,dy=fy&255;
            for(int x=0;x<width;x++){
                int fx=Axis(x,cw,width),u=fx>>8,v=Math.Min(cw-1,u+1),dx=fx&255;
                int l=crop[a+u]*(256-dx)+crop[a+v]*dx,r=crop[b+u]*(256-dx)+crop[b+v]*dx;
                int pixel=(l*(256-dy)+r*dy+32768)>>16;
                if(bg<100)pixel=255-pixel;
                float value=pixel/127.5f-1f;
                int k=y*width+x;
                result[k]=result[stride+k]=result[2*stride+k]=value;
            }
        }
        return result;
    }
    [ComImport,Guid("52f547ef-5b03-49b5-82d6-565f1ee0dd49"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface TensorBytes {
        void GetBuffer(out IntPtr data,out uint capacity);
    }
    // A wide text line can contain millions of scores. Reuse a single
    // timestep buffer and keep its owning tensor alive until decoding ends.
    static IntPtr BufferOf(TensorFloat tensor,int length){
        try{
            IntPtr p;uint bytes;
            ((TensorBytes)(object)tensor).GetBuffer(out p,out bytes);
            if(bytes>=length*4L)return p;
        }catch(InvalidCastException){}catch(COMException){}
        return IntPtr.Zero;
    }
    static bool Han(char c){return c>=0x4e00&&c<=0x9fff;}
    static bool LatinDigit(char c){return c<128&&Char.IsLetterOrDigit(c);}
    // Check actual ink between adjacent model peaks. Never add spaces
    // indiscriminately around Latin runs, punctuation, or identifiers.
    internal static string RestoreSpaces(byte[] input,int w,Band band,int bg,string raw,int[] centers){
        if(raw.Length<2||raw.Length>256||raw.Contains("://")||raw.Contains("@"))return raw.Trim();
        var text=new StringBuilder();
        for(int i=0;i<raw.Length;i++){
            char ch=raw[i];
            if(i>0){
                char prev=raw[i-1];
                bool mixed=(Han(prev)&&LatinDigit(ch))||(LatinDigit(prev)&&Han(ch));
                bool words=LatinDigit(prev)&&LatinDigit(ch);
                bool pipe=prev=='|'||ch=='|';
                if((mixed||words||pipe)&&!Char.IsWhiteSpace(prev)&&!Char.IsWhiteSpace(ch)){
                    int gap=0,best=0;
                    for(int x=Math.Max(centers[i-1],0);x<Math.Min(centers[i],band.Width);x++){
                        int y=band.y;
                        while(y<band.b&&Math.Abs(Gray(input,y*w+band.x+x)-bg)<=38)y++;
                        if(y==band.b){gap++;if(gap>best)best=gap;}else gap=0;
                    }
                    int minimum=Math.Max(3,(band.Height*(mixed?30:pipe?40:39)+50)/100);
                    if(best>=minimum)text.Append(' ');
                }
                if(ch=='：'&&Char.IsDigit(prev)&&i+1<raw.Length&&Char.IsDigit(raw[i+1])&&
                    centers[i+1]-centers[i-1]<band.Height*1.25)ch=':';
            }
            text.Append(ch);
        }
        return (text.Length>256?raw:text.ToString()).Trim();
    }
    static string Predict(LearningModelSession session,string[] alphabet,byte[] input,int w,Band line,int bg){
        var binding=new LearningModelBinding(session); // A binding is scoped to this line.
        using(var tensor=TensorFloat.CreateFromArray(new long[]{1,3,48,line.Size},Normalize(input,w,line,bg))){
            binding.Bind("x",tensor);
            var result=session.Evaluate(binding,"");
            using(var scores=(TensorFloat)result.Outputs["softmax_11.tmp_0"]){
                int classes=alphabet.Length+2;
                if(scores.Shape.Count!=3||scores.Shape[2]!=classes)return null;
                if(scores.Shape[0]!=1||scores.Shape[1]<1||scores.Shape[1]>4096)return null;
                int length=classes*(int)scores.Shape[1];
                IntPtr data=BufferOf(scores,length);
                float[] values=data==IntPtr.Zero?scores.GetAsVectorView().ToArray():new float[classes];
                if(data==IntPtr.Zero&&values.Length!=length)return null;
                var text=new StringBuilder();
                int[] centers=new int[256];
                int steps=(int)scores.Shape[1];
                int last=-1,chars=0;double total=0;
                for(int i=0;i<length;i+=classes){
                    int start=i;
                    if(data!=IntPtr.Zero){
                        Marshal.Copy(IntPtr.Add(data,4*i),values,0,classes);
                        start=0;
                    }
                    int best=0;
                    for(int j=1;j<classes;j++)if(values[start+j]>values[start+best])best=j;
                    if(best!=0&&best!=last){
                        string symbol=best==classes-1?" ":alphabet[best-1];
                        if(text.Length+symbol.Length>256||steps<1)return null;
                        int center=(int)((i/classes+.5)*(line.Width+line.Padding*2)/steps-line.Padding);
                        for(int j=0;j<symbol.Length;j++)centers[text.Length+j]=center;
                        text.Append(symbol);
                        chars++;total+=values[start+best];
                    }
                    last=best;
                }
                GC.KeepAlive(scores);
                if(chars<1||total/chars<.88||text.Length>256)return null;
                return RestoreSpaces(input,w,line,bg,text.ToString(),centers);
            }
        }
    }
    // Keep foreign scripts on their native recognizer. Never replace a
    // confident neighboring line when a second pass misses its target.
    static bool Supported(string s){
        foreach(char c in s){
            if(c>=0x4e00&&c<=0x9fff)continue;
            if(c>127&&Char.IsLetter(c))return false;
        }
        return true;
    }
    [MethodImpl(MethodImplOptions.NoInlining)]
    internal static List<Row> Read(byte[] input,int w,int h,List<Row> original){
        if(w*h>TextReader.LinePixelLimit||w<8||h<7||original.Count>48)return original;
        int[] hist=new int[256];
        for(int i=0;i<w*h;i++)hist[Gray(input,i)]++;
        int bg=0;
        for(int i=1;i<256;i++)if(hist[i]>hist[bg])bg=i;
        int paper=0;
        for(int i=Math.Max(0,bg-16);i<=Math.Min(255,bg+16);i++)paper+=hist[i];
        // Wallpaper and gutters can outnumber any single panel shade.
        // Choose the most populated lightness range, then use the local
        // panel's own color for padding each model input.
        if(paper<w*h*.58){
            int count=0;
            for(int i=0;i<256;i++){
                count+=hist[i];if(i>=33)count-=hist[i-33];
                if(i>=32&&count>paper){bg=i-16;paper=count;}
            }
            if(paper<w*h*.58){
                // A tight single line may consist mostly of strokes.
                // Require a real flat background peak, not just a range
                // in an image. Use that peak for the model's own padding.
                if(h>36||w<h/2)return original;
                int peak=0;
                for(int i=1;i<256;i++)if(hist[i]>hist[peak])peak=i;
                if(w<=36&&h<=28){
                    // For a single anti-aliased glyph the most frequent
                    // shade may be an intermediate edge, not the paper.
                    int end=hist[255]>=hist[0]?255:0;
                    int required=Math.Max(4,(w*h+24)/25);
                    if(hist[end]>=required)peak=end;
                    if(hist[peak]<required||paper<w*h*.16)return original;
                }else if(hist[peak]<w*h*.12||paper<w*h*.16)return original;
                bg=peak;
            }
        }
        var bands=Bands(input,w,h,bg);
        if(bands==null||bands.Count==0)return original;
        int samples=0;
        foreach(var band in bands){
            if(band.Size>3072||band.Size<12)return original;
            int paperPixel=Gray(input,Math.Max(0,band.y-1)*w+band.x+band.Width/2);
            band.background=Math.Abs(paperPixel-bg)<=32?paperPixel:bg;
            samples+=band.Size;
        }
        if(samples>5900)return original;
        foreach(var row in original)foreach(var token in row.words){
            if(!Supported(token.text))return original;
            int x=(token.x+token.r)/2,y=(token.y+token.b)/2;
            var target=bands.Find(a=>x>=a.x-3&&x<a.r+3&&y>=a.y-3&&y<a.b+3);
            if(target==null){
                if((token.x<=1||token.r>=w-1)&&token.r-token.x<=3)continue;
                return original;
            }
            target.old.Add(token);
        }
        return Run(input,w,original,bands);
    }
    internal static string Delimiters(string value,Band band){
        // Some models normalize narrow parentheses to full ems. Only correct
        // the width when measured character advances support it; never invent
        // a missing delimiter, word or unit.
        if(value.Length<5||!value.EndsWith("）",StringComparison.Ordinal)||value.IndexOf('（')<2)return value;
        int letters=0;
        foreach(char c in value){
            if(c>=0x4e00&&c<=0x9fff)letters++;
            else if(c!='（'&&c!='）')return value;
        }
        if(letters+2!=value.Length)return value;
        var widths=new List<double>();
        for(int i=1;i<band.old.Count&&i<value.IndexOf('（');i++){
            var a=band.old[i-1];var b=band.old[i];
            if(a.text.Length==1&&b.text.Length==1&&a.text[0]>=0x4e00&&a.text[0]<=0x9fff&&
               b.text[0]>=0x4e00&&b.text[0]<=0x9fff){
                double advance=b.x-a.x;
                // The first pass can miss one Han character. Estimate a
                // double advance only if both visible glyphs support it.
                if(Math.Abs(advance-(a.r-a.x+b.r-b.x))<=3&&advance>band.Height*1.35)
                    advance*=.5;
                if(advance>band.Height*.5&&advance<=band.Height*1.3)widths.Add(advance);
            }
        }
        if(widths.Count<2)return value;
        widths.Sort();double em=(widths[(widths.Count-1)/2]+widths[widths.Count/2])*.5;
        double extra=band.Width/(double)em-letters;
        return extra>.12&&extra<1.12?value.Replace('（','(').Replace('）',')'):value;
    }
    internal static List<Row> Order(List<Row> rows){
        // Keep a row of labels paired with the values directly below them.
        // Only use this path for a complete, consistently aligned grid.
        if(rows.Count<4)return TextReader.Order(rows);
        int n=1;
        while(n<rows.Count&&rows[n].y==rows[0].y)n++;
        if(n<2||rows.Count%(2*n)!=0)return TextReader.Order(rows);
        var ordered=new List<Row>();
        for(int i=0;i<rows.Count;i+=2*n){
            for(int j=0;j<n;j++){
                var key=rows[i+j];var val=rows[i+n+j];
                if(key.y!=rows[i].y||val.y!=rows[i+n].y||val.y<=key.b||
                   Math.Abs(val.x-key.x)>Math.Max(4,(key.b-key.y)/2)||
                   val.y-key.b>3*(key.b-key.y)||!val.words.Any(t=>t.text.Any(Char.IsDigit)))
                    return TextReader.Order(rows);
                ordered.Add(key);ordered.Add(val);
            }
        }
        return ordered;
    }
    static List<Row> Run(byte[] input,int w,List<Row> original,List<Band> bands){
        using(var source=typeof(LocalLines).Assembly.GetManifestResourceStream("fdSnap.Lines"))
        using(var stream=new InMemoryRandomAccessStream()){
            if(source==null)return original;
            stream.Size=(ulong)source.Length;
            using(var writer=new DataWriter(stream)){
                byte[] chunk=new byte[65536];
                int n;
                while((n=source.Read(chunk,0,chunk.Length))>0){
                    if(n!=chunk.Length)Array.Resize(ref chunk,n);
                    writer.WriteBytes(chunk);
                    if(writer.UnstoredBufferLength<1048576&&source.Position<source.Length)continue;
                    // Flush a bounded batch instead of accumulating a second
                    // complete copy of the model in the writer.
                    var save=writer.StoreAsync();
                    while(save.Status==Windows.Foundation.AsyncStatus.Started)System.Threading.Thread.Sleep(1);
                    save.GetResults();
                }
                writer.DetachStream();stream.Seek(0);
            }
            using(var model=LearningModel.LoadFromStream(RandomAccessStreamReference.CreateFromStream(stream)))
            using(var session=new LearningModelSession(model,new LearningModelDevice(LearningModelDeviceKind.Cpu))){
                string[] alphabet=model.Metadata["character"].TrimEnd('\n','\r').Split('\n');
                if(alphabet.Length!=6623)return original;
                var rows=new List<Row>();
                var timer=System.Diagnostics.Stopwatch.StartNew();
                foreach(var line in bands){
                    string value=timer.ElapsedMilliseconds<1700?Predict(session,alphabet,input,w,line,line.background):null;
                    var row=new Row();
                    int oldLength=0;foreach(var token in line.old)oldLength+=token.text.Length;
                    if(!String.IsNullOrEmpty(value)&&value.Length>=oldLength*.72)
                        row.Add(new Token(line.x,line.y,line.r,line.b,Delimiters(value,line)));
                    else foreach(var token in line.old)row.Add(token);
                    if(row.words.Count!=0)rows.Add(row);
                }
                return rows.Count==0?original:Order(rows);
            }
        }
    }
}
#endif
