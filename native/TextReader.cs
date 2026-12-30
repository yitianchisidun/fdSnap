using System;
using System.IO;
using System.Collections.Generic;
using System.Text;
using System.Runtime.InteropServices;
using Windows.Media.Ocr;
using Windows.Graphics.Imaging;
using Windows.Globalization;

// Binary, anonymous pipes only. No images, filenames or recognized text on disk.
internal static class TextReader {
    // Windows exposes language-specific recognizers, but no per-word confidence.
    // Bound the number of probes and keep the system result on a near tie.
    static int Script(char c){
        if(c>=0x3040&&c<=0x30ff)return 2;
        if(c>=0x4e00&&c<=0x9fff)return 1;
        if(c>=0xac00&&c<=0xd7af)return 3;
        if(c>=0x0400&&c<=0x052f)return 4;
        if(c>=0x0600&&c<=0x06ff)return 5;
        if(c>=0x0900&&c<=0x097f)return 6;
        if(c>=0x0370&&c<=0x03ff)return 7;
        if(c>=0x0e00&&c<=0x0e7f)return 8;
        if(c>=0x0590&&c<=0x05ff)return 9;
        return 0;
    }
    static int Group(string tag){
        string t=tag.Split('-')[0].ToLowerInvariant();
        switch(t){
            case "zh":return 1;case "ja":return 2;case "ko":return 3;
            case "ru":case "uk":case "bg":return 4;
            case "ar":case "fa":return 5;case "hi":return 6;
            case "el":return 7;case "th":return 8;case "he":return 9;
        }
        return 0;
    }
    static double Score(OcrResult res,int script){
        double total=0;
        foreach(var line in res.Lines)foreach(var word in line.Words){
            int good=0;double val=0;
            foreach(char c in word.Text){
                if(Char.IsWhiteSpace(c))continue;
                if(Char.IsDigit(c)){val+=1;good++;continue;}
                if(!Char.IsLetter(c)){val-=0.22;continue;}
                int k=Script(c);
                if(k==script||(script==2&&k==1))val+=(k==1||k==2||k==3)?2.1:1.0;
                else val+=k==0?0.86:0.45;
                good++;
            }
            if(good==0)val-=0.4;
            if(good==1&&script==0)val-=0.32;
            total+=val;
        }
        return total;
    }
    internal static OcrResult Recognize(SoftwareBitmap image){
        var engines=new System.Collections.Generic.List<Language>();
        var first=OcrEngine.TryCreateFromUserProfileLanguages();
        if(first!=null)engines.Add(first.RecognizerLanguage);
        foreach(var lang in OcrEngine.AvailableRecognizerLanguages){
            bool repeat=false;foreach(var existing in engines)
                if(Group(existing.LanguageTag)==Group(lang.LanguageTag))repeat=true;
            if(!repeat)engines.Add(lang);
        }
        foreach(var lang in OcrEngine.AvailableRecognizerLanguages){
            bool repeat=false;foreach(var existing in engines)
                if(existing.LanguageTag==lang.LanguageTag)repeat=true;
            if(!repeat)engines.Add(lang);
        }
        OcrResult best=null;double top=-1e6;
        var timer=System.Diagnostics.Stopwatch.StartNew();
        for(int i=0;i<engines.Count&&i<4;i++){
            if(best!=null&&best.Lines.Count>0&&timer.ElapsedMilliseconds>950)break;
            try{
                var model=i==0&&first!=null?first:OcrEngine.TryCreateFromLanguage(engines[i]);
                if(model==null)continue;
                var op=model.RecognizeAsync(image);
                using(var ready=new System.Threading.ManualResetEvent(false)){
                    op.Completed=delegate{ready.Set();};
                    ready.WaitOne();
                }
                var result=op.GetResults();
                double score=Score(result,Group(engines[i].LanguageTag));
                if(best==null||best.Lines.Count==0||score>top+Math.Max(.5,Math.Abs(top)*.06)){
                    best=result;top=score;
                }
            }catch(Exception){continue;}
        }
        return best;
    }
    internal static int SampleScale(byte[] src,int w,int h){
        int cap=(int)OcrEngine.MaxImageDimension;
        if(w*h>640000||2*w>cap||2*h>cap)return 1;
        // Estimate text height from horizontal transitions. Ignore isolated
        // noise, long rules and borders. Never scale a large desktop capture.
        int small=0,regular=0,tall=0,run=0;
        for(int y=0;y<=h;y++){
            int hits=0;
            if(y<h)for(int i=y*w*4+5,end=(y+1)*w*4;i<end;i+=4)
                if(Math.Abs(src[i]-src[i-4])>=28&&++hits>=4)break;
            if(hits>=4){run++;continue;}
            if(run>=6){
                if(run<=13)small++;else if(run<=30)regular++;else tall++;
            }
            run=0;
        }
        if(small+regular==0&&tall>0)return 1;
        if(small>0&&small>=regular+tall&&w*h<=240000&&3*w<=cap&&3*h<=cap)return 3;
        return 2;
    }
    // Only one resampled image goes through the recognition engines.
    // Centered bilinear samples and a slight increase in stroke contrast
    // preserve narrow glyphs. Cap the extra output at 2.56 million pixels.
    internal static byte[] Enlarge(byte[] src,int w,int h,int scale){
        int stride=w*scale,n=scale*2,area=n*n;
        byte[] dst=new byte[stride*h*scale],gray=new byte[w*h];
        long sum=0;
        for(int i=0;i<gray.Length;i++){
            int p=i*4;
            gray[i]=(byte)((src[p]*29+src[p+1]*150+src[p+2]*77+128)>>8);sum+=gray[i];
        }
        int gain=scale==3?120:115;
        var levels=new byte[256];
        for(int i=0;i<256;i++){
            int v=i;
            if(sum>=gray.Length*192L)v=Math.Max(0,255-(255-i)*gain/100);
            else if(sum<=gray.Length*63L)v=Math.Min(255,i*gain/100);
            levels[i]=(byte)v;
        }
        int[] px=new int[stride],qx=new int[stride],wx=new int[stride];
        for(int x=0;x<stride;x++){
            int dx=(x%scale)*2+1-scale;
            px[x]=x/scale;qx[x]=Math.Min(w-1,Math.Max(0,px[x]+Math.Sign(dx)));wx[x]=Math.Abs(dx);
        }
        for(int y=0;y<h*scale;y++){
            int sy=y/scale,dy=(y%scale)*2+1-scale;
            int t=sy*w,b=Math.Min(h-1,Math.Max(0,sy+Math.Sign(dy)))*w;
            dy=Math.Abs(dy);
            for(int x=0;x<stride;x++){
                int p=px[x],q=qx[x],dx=wx[x];
                int a=gray[t+p]*(n-dx)+gray[t+q]*dx,c=gray[b+p]*(n-dx)+gray[b+q]*dx;
                dst[y*stride+x]=levels[(a*(n-dy)+c*dy+area/2)/area];
            }
        }
        return dst;
    }

    internal sealed class Token {
        internal int x,y,r,b;
        internal string text;
        internal Token(int x,int y,int r,int b,string text){
            this.x=x;this.y=y;this.r=r;this.b=b;this.text=text;
        }
    }
    internal sealed class Row {
        internal int x=int.MaxValue,y=int.MaxValue,r,b;
        internal List<Token> words=new List<Token>();
        internal void Add(Token w){
            x=Math.Min(x,w.x);y=Math.Min(y,w.y);r=Math.Max(r,w.r);b=Math.Max(b,w.b);
            words.Add(w);
        }
    }
    // Whitespace shared by several rows is a column gutter. Do not
    // interleave left and right paragraphs when line heights differ.
    static void ReadBlock(List<Row> rows,List<Row> ordered,int depth){
        rows.Sort((a,b)=>a.x!=b.x?a.x.CompareTo(b.x):a.y.CompareTo(b.y));
        if(rows.Count>=4&&depth<6){
            int end=0,split=0,widest=0;
            for(int i=0;i<rows.Count-2;i++){
                end=Math.Max(end,rows[i].r);
                int gap=rows[i+1].x-end;
                if(i>0&&gap>widest&&gap>=2*(rows[i].b-rows[i].y)){
                    widest=gap;split=i+1;
                }
            }
            if(split>0){
                var left=rows.GetRange(0,split);var right=rows.GetRange(split,rows.Count-split);
                int topLeft=int.MaxValue,topRight=int.MaxValue,bottomLeft=0,bottomRight=0;
                foreach(var line in left){topLeft=Math.Min(topLeft,line.y);bottomLeft=Math.Max(bottomLeft,line.b);}
                foreach(var line in right){topRight=Math.Min(topRight,line.y);bottomRight=Math.Max(bottomRight,line.b);}
                if(Math.Min(bottomLeft,bottomRight)>Math.Max(topLeft,topRight)){
                    ReadBlock(left,ordered,depth+1);ReadBlock(right,ordered,depth+1);return;
                }
            }
        }
        rows.Sort((a,b)=>a.y!=b.y?a.y.CompareTo(b.y):a.x.CompareTo(b.x));
        int start=ordered.Count;
        foreach(var line in rows){
            if(ordered.Count>start){
                var prev=ordered[ordered.Count-1];
                int small=Math.Min(prev.b-prev.y,line.b-line.y);
                int gap=Math.Max(line.x-prev.r,prev.x-line.r);
                if(2*(Math.Min(prev.b,line.b)-Math.Max(prev.y,line.y))>=small&&gap>=0&&gap<=small*2){
                    foreach(var word in line.words)prev.Add(word);
                    prev.words.Sort((a,b)=>a.x.CompareTo(b.x));continue;
                }
            }
            ordered.Add(line);
        }
    }
    internal static bool Bidirectional(List<Row> lines){
        foreach(var line in lines)foreach(var word in line.words)foreach(char c in word.text)
            if((c>=0x590&&c<=0x8ff)||(c>=0xfb1d&&c<=0xfeff))return true;
        return false;
    }
    internal static List<Row> Order(List<Row> lines){
        var runs=new List<Row>();
        // Keep the recognizer's logical order in bidirectional text.
        if(Bidirectional(lines))return lines;
        foreach(var line in lines){
            line.words.Sort((a,b)=>a.x.CompareTo(b.x));
            Row run=null;
            foreach(var w in line.words){
                if(run==null||w.x-run.r>Math.Max(12,2*Math.Max(w.b-w.y,run.b-run.y))){
                    run=new Row();runs.Add(run);
                }
                run.Add(w);
            }
        }
        var result=new List<Row>();ReadBlock(runs,result,0);return result;
    }
    // Word boxes are in deskewed coordinates. Rotate around the centre of
    // the original image before matching ink, hit testing or highlighting.
    internal static Token Project(double x,double y,double width,double height,
                                  int w,int h,double cos,double sin,string text){
        double u=x+width*.5-w*.5,v=y+height*.5-h*.5;
        double cx=w*.5+cos*u-sin*v,cy=h*.5+sin*u+cos*v;
        double dx=(Math.Abs(cos)*width+Math.Abs(sin)*height)*.5;
        double dy=(Math.Abs(sin)*width+Math.Abs(cos)*height)*.5;
        int left=Math.Max(0,(int)Math.Floor(cx-dx)),top=Math.Max(0,(int)Math.Floor(cy-dy));
        int right=Math.Min(w,(int)Math.Ceiling(cx+dx)),bottom=Math.Min(h,(int)Math.Ceiling(cy+dy));
        return right>left&&bottom>top?new Token(left,top,right,bottom,text):null;
    }
    internal static List<Row> Rows(OcrResult result,int scale,int w,int h){
        double angle=result.TextAngle.GetValueOrDefault()*Math.PI/180;
        double cos=Math.Cos(angle),sin=Math.Sin(angle);
        var lines=new List<Row>();
        foreach(var line in result.Lines){
            var row=new Row();
            foreach(var word in line.Words){
                var b=word.BoundingRect;
                if(word.Text.Length==0||word.Text.Length>256)continue;
                var mapped=Project(b.X/scale,b.Y/scale,b.Width/scale,b.Height/scale,w,h,cos,sin,word.Text);
                if(mapped!=null)row.Add(mapped);
            }
            if(row.words.Count>0)lines.Add(row);
        }
        if(result.TextAngle.HasValue&&Math.Abs(result.TextAngle.Value)>8)return lines;
        return Order(lines);
    }
#if LOCAL_LINES
    static List<Row> FocusLarge(SoftwareBitmap image,int w,int h,List<Row> rows){
        if(image==null||image.BitmapPixelFormat!=BitmapPixelFormat.Gray8)return rows;
        using(var plane=image.LockBuffer(BitmapBufferAccessMode.Read))
        using(var reference=plane.CreateReference()){
            IntPtr buffer;uint capacity;
            ((IMemoryBufferByteAccess)reference).GetBuffer(out buffer,out capacity);
            var info=plane.GetPlaneDescription(0);
            if(buffer==IntPtr.Zero||info.StartIndex<0||info.Stride<w||
                info.StartIndex+(long)(h-1)*info.Stride+w>capacity)return rows;
            return LocalLines.Focus(w,h,rows,(x,y,width,height)=>{
                var patch=new byte[width*height*4];
                var scan=new byte[width];
                for(int j=0;j<height;j++){
                    Marshal.Copy(IntPtr.Add(buffer,info.StartIndex+(j+y)*info.Stride+x),scan,0,width);
                    for(int i=0;i<width;i++){
                        int p=(j*width+i)*4;
                        patch[p]=patch[p+1]=patch[p+2]=scan[i];
                    }
                }
                return patch;
            },null,(y,row)=>Marshal.Copy(IntPtr.Add(buffer,info.StartIndex+y*info.Stride),row,0,w));
        }
    }
#endif
    internal static List<Row> Finish(byte[] source,int w,int h,OcrResult result,int scale,SoftwareBitmap large=null){
        List<Row> lines=result==null?new List<Row>():Rows(result,scale,w,h);
#if LOCAL_LINES
        if(result!=null&&result.TextAngle.HasValue&&Math.Abs(result.TextAngle.Value)>8)return lines;
        try{return source==null?FocusLarge(large,w,h,lines):LocalLines.Read(source,w,h,lines);}
        catch(Exception){return lines;}
#else
        return lines;
#endif
    }
    [ComImport,Guid("5B0D3235-4DBA-4D44-865E-8F1D0E4FD04D"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMemoryBufferByteAccess {
        void GetBuffer(out IntPtr data,out uint capacity);
    }
    internal const int LinePixelLimit=1200000;
    internal static SoftwareBitmap Image(byte[] source,int w,int h,int scale,BinaryReader stream=null,bool grayInput=false){
        // Small color samples are retained for the line model. Enlarged and
        // streamed samples only need luminance for the system recognizer.
        byte[] data=scale>1?Enlarge(source,w,h,scale):source;
        bool gray=scale>1||stream!=null;
        var format=gray?BitmapPixelFormat.Gray8:BitmapPixelFormat.Bgra8;
        var image=new SoftwareBitmap(format,w*scale,h*scale,BitmapAlphaMode.Ignore);
        try{
            using(var plane=image.LockBuffer(BitmapBufferAccessMode.Write))
            using(var reference=plane.CreateReference()){
                IntPtr buffer;uint capacity;
                ((IMemoryBufferByteAccess)reference).GetBuffer(out buffer,out capacity);
                var info=plane.GetPlaneDescription(0);
                int row=gray?w*scale:w*4,rows=h*scale;
                if(buffer==IntPtr.Zero||info.StartIndex<0||info.Stride<row||
                   info.StartIndex+(long)(rows-1)*info.Stride+row>capacity)throw new InvalidDataException();
                var start=IntPtr.Add(buffer,info.StartIndex);
                if(stream!=null){
                    // Stream luminance without retaining the full BGRA frame.
                    // Targeted line checks read only a few crops from this plane.
                    int channels=grayInput?1:4;
                    int batch=info.Stride==row?Math.Max(1,65536/(channels*row)):1;
                    byte[] chunk=new byte[batch*row*channels];
                    for(int y=0;y<rows;y+=batch){
                        int n=row*Math.Min(rows-y,batch),read=0;
                        while(read<n*channels){
                            int got=stream.Read(chunk,read,n*channels-read);
                            if(got==0)throw new EndOfStreamException();
                            read+=got;
                        }
                        if(!grayInput)for(int i=0;i<n;i++){
                            int p=i*4;
                            chunk[i]=(byte)((chunk[p]*29+chunk[p+1]*150+chunk[p+2]*77+128)>>8);
                        }
                        Marshal.Copy(chunk,0,IntPtr.Add(start,y*info.Stride),n);
                    }
                }else if(info.Stride==row)Marshal.Copy(data,0,start,data.Length);
                else for(int i=0;i<rows;i++)Marshal.Copy(data,i*row,IntPtr.Add(start,i*info.Stride),row);
            }
            return image;
        }catch{image.Dispose();throw;}
    }
    static int Main(string[] args) {
        try {
            using (var input = new BinaryReader(Console.OpenStandardInput()))
            using (var output = new BinaryWriter(Console.OpenStandardOutput(), Encoding.Unicode)) {
                int w=input.ReadInt32(), h=input.ReadInt32();
                if(w<1||h<1||w>OcrEngine.MaxImageDimension||h>OcrEngine.MaxImageDimension||w*(long)h>24000000) return 2;
                bool grayInput=args.Length==1&&args[0]=="--gray"&&w*h>LinePixelLimit;
                if(args.Length!=0&&!grayInput){
#if LOCAL_LINES
                    if(args.Length!=1||args[0]!="--formula"||w*h>3000000)return 2;
                    if(w>4096||h>4096)return 2;
                    var mathPixels=input.ReadBytes(w*h*4);
                    if(mathPixels.Length!=w*h*4)return 4;
                    var latex=MathReader.Read(mathPixels,w,h);
                    if(String.IsNullOrEmpty(latex))return 3;
                    for(int pos=0;pos<latex.Length;pos+=240){
                        string part=latex.Substring(pos,Math.Min(240,latex.Length-pos));
                        output.Write(0);output.Write(0);output.Write(w);output.Write(h);
                        output.Write(0);output.Write(part.Length);output.Write(Encoding.Unicode.GetBytes(part));
                    }
                    return 0;
#else
                    return 3;
#endif
                }
                bool direct=w*h>LinePixelLimit;
                byte[] pixels=direct?null:input.ReadBytes(checked(w*h*4));
                if(!direct&&pixels.Length!=w*h*4)return 4;
                int scale=direct?1:SampleScale(pixels,w,h);
                OcrResult result;
                List<Row> lines;
                using(var image=Image(pixels,w,h,scale,direct?input:null,grayInput)){
                    result=Recognize(image);
                    lines=direct?Finish(null,w,h,result,scale,image):null;
                }
                if(!direct)lines=Finish(pixels,w,h,result,scale);
                if(result==null&&lines.Count==0)return 3;
                int row=0,remaining=4096;
                foreach(var line in lines) {
                    foreach(var word in line.words){
                        // Keep the native word-page limit in sync. Closing a
                        // pipe on an extra record would discard the whole result.
                        if(remaining--==0)return 0;
                        output.Write(word.x);output.Write(word.y);
                        output.Write(word.r-word.x);output.Write(word.b-word.y);
                        output.Write(row);output.Write(word.text.Length);
                        output.Write(Encoding.Unicode.GetBytes(word.text));
                    }
                    row++;
                }
            }
            return 0;
        } catch(EndOfStreamException){return 4;}
        catch(Exception){return 5;}
    }
}
