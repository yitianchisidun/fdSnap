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

// The isolated reader works offline. Only verified model weights may be
// cached on disk. The frozen selection and predictions stay in memory.
internal static partial class LocalLines {
    internal const int InkThreshold=38;
    internal static int Gray(byte[] data,int i){
        int p=i*4;
        return (data[p]*29+data[p+1]*150+data[p+2]*77+128)>>8;
    }
    internal sealed class Band {
        internal int x,y,r,b,background;
        internal string raw;
        internal int[] centers;
        internal bool outline,checkOnly,local;
        internal byte[] patch;
        internal int stride,dx,dy;
        internal int dividerX=-1,iconX=-1;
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
    internal static List<Band> Bands(byte[] input,int w,int h,int bg,int left=0,int end=-1,int first=0){
        if(end<0)end=w;
        List<Band> bands=new List<Band>();
        int[] xs=new int[w];
        int top=-1;
        for(int y=first;y<=h;y++){
            int count=0;
            if(y<h){
                for(int x=left;x<end;x++)if(Math.Abs(Gray(input,y*w+x)-bg)>InkThreshold){xs[x]++;count++;}
            }
            if(count>0){
                if(top<0)top=y;
                continue;
            }
            if(top<0)continue;
            int height=y-top;
            if(height>=6&&height<=80){
                int start=-1,right=0;
                for(int x=left;x<=end;x++){
                    if(start>=0&&(x==end||x-right>Math.Max(16,2*height)||
                        (xs[x]>0&&x-right>=Math.Max(7,height*2/3)&&NewColumn(input,w,top,right,x)))){
                        if(right-start>=4)bands.Add(new Band{x=start,y=top,r=right,b=y});
                        if(bands.Count>12)return null;
                        start=-1;
                    }
                    if(x<end&&xs[x]>0){if(start<0)start=x;right=x+1;}
                }
            }
            Array.Clear(xs,0,w);top=-1;
        }
        return bands;
    }
    // For outlined labels, ink is enclosed by a contrasting halo. Remove
    // only pixels connected to the outside, preserving counters and dots.
    static void ClearOutside(byte[] data,int w,int h,int bg,int pad){
        var queue=new int[data.Length*5];int head=0,tail=0;
        for(int k=0;k<data.Length;k++){
            if(k>=(pad+1)*w&&k<data.Length-(pad+1)*w&&k%w>pad&&k%w<w-pad-1)continue;
            queue[tail++]=k;
        }
        while(head<tail){
            int k=queue[head++];
            if(Math.Abs(data[k]-bg)<60)continue;
            data[k]=(byte)bg;
            if(k>=w)queue[tail++]=k-w;
            if(k<data.Length-w)queue[tail++]=k+w;
            if(k%w!=0)queue[tail++]=k-1;
            if(k%w!=w-1)queue[tail++]=k+1;
        }
    }
    // A tight plain crop and outlined text can both contain a large peak at
    // white or black. Only clear the outside of an enclosed high-contrast rim.
    static Band Outline(byte[] input,int w,int h,int x,int y,int r,int b){
        if(b-y>30||r-x<12||r-x>640||b-y<5)return null;
        int light=0,dark=0,minimum=255,maximum=0;
        for(int j=y;j<b;j++)for(int i=x;i<r;i++){
            int shade=Gray(input,w*j+i);
            if(shade>=235)light++;else if(shade<=20)dark++;
            minimum=Math.Min(minimum,shade);maximum=Math.Max(maximum,shade);
        }
        int bg=light>=dark?255:0,area=(b-y)*(r-x);
        if(Math.Max(light,dark)*5<area||maximum-minimum<100)return null;
        int l=r,t=b,last=x,end=y;
        int outer=0,inside=0;
        for(int j=y;j<b;j++)for(int i=x;i<r;i++){
            if(Math.Abs(Gray(input,w*j+i)-bg)>20)continue;
            l=Math.Min(l,i);t=Math.Min(t,j);last=Math.Max(last,i+1);end=Math.Max(end,j+1);
        }
        if(last-l<12||end-t<7||last-l<2*(end-t))return null;
        for(int j=t;j<end;j++)for(int i=l;i<last;i++){
            if(Math.Abs(Gray(input,w*j+i)-bg)>36)continue;
            if(j==t||j==end-1)outer++;else inside++;
        }
        if(outer<last-l||inside*5<(end-t-2)*(last-l)||inside*4>3*(end-t-2)*(last-l))return null;
        if(t==0&&end==h&&l==0&&last==w&&outer*10>19*(last-l))return null;
        return new Band{x=Math.Max(0,l-1),y=t,r=Math.Min(w,last+1),b=end,background=bg,outline=true};
    }
    static bool Overlaps(Band a,Band b){
        return a.x<b.r&&b.x<a.r&&a.y<b.b&&b.y<a.b;
    }
    static void AddLabels(List<Band> bands,byte[] input,int w,int h,List<Row> original){
        if(h<=30&&w<=640&&bands.Count<=1){
            var tight=Outline(input,w,h,0,0,w,h);
            if(tight!=null&&(tight.Width>=w-4&&tight.Height>=h-4)){
                bands.Clear();bands.Add(tight);return;
            }
        }
        foreach(var row in original){
            if(row.b-row.y>24||row.r-row.x>630||bands.Any(a=>row.words.Any(t=>Inside(a,t))))continue;
            var label=Outline(input,w,h,Math.Max(0,row.x-4),Math.Max(0,row.y-2),
                Math.Min(w,row.r+4),Math.Min(h,row.b+2));
            if(label!=null&&!bands.Any(a=>Overlaps(a,label)))bands.Add(label);
        }
    }
    static int Axis(int i,int extent,int size){
        return Math.Min((extent-1)*256,Math.Max(0,((2*i+1)*extent*128)/size-128));
    }
    // Read only the frozen pixels supplied by the caller. Margin outside
    // an individual line is filled with its background, never another row.
    static float[] Normalize(byte[] input,int w,Band line,int bg){
        int width=line.Size,pad=line.Padding,stride=width*48;
        int cw=line.Width+2*pad,ch=line.Height+2*pad;
        float[] result=new float[stride];
        byte[] crop=new byte[cw*ch];
        for(int i=0;i<crop.Length;i++)crop[i]=(byte)bg;
        for(int y=0;y<line.Height;y++)for(int x=0;x<line.Width;x++)
            crop[(y+pad)*cw+x+pad]=(byte)Gray(input,(line.y+y)*w+line.x+x);
        if(line.outline)ClearOutside(crop,cw,ch,bg,pad);
        else Untint(crop,cw,input,w,line,bg);
        for(int y=0;y<48;y++){
            int fy=Axis(y,ch,48),a=(fy>>8)*cw,b=Math.Min(ch-1,(fy>>8)+1)*cw,dy=fy&255;
            for(int x=0;x<width;x++){
                int fx=Axis(x,cw,width),u=fx>>8,v=Math.Min(cw-1,u+1),dx=fx&255;
                int l=crop[a+u]*(256-dx)+crop[a+v]*dx,r=crop[b+u]*(256-dx)+crop[b+v]*dx;
                int pixel=(l*(256-dy)+r*dy+32768)>>16;
                if(bg<100)pixel=255-pixel;
                float value=pixel/127.5f-1f;
                int k=y*width+x;
                result[k]=value;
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
                bool ideographs=Han(prev)&&Han(ch);
                bool assignment=(prev==':'||prev=='：')&&i>2&&raw[i-2]=='"'&&raw[0]=='"';
                if((mixed||words||pipe||ideographs||assignment)&&!Char.IsWhiteSpace(prev)&&!Char.IsWhiteSpace(ch)){
                    int gap=0,best=0;
                    for(int x=Math.Max(centers[i-1],0);x<Math.Min(centers[i],band.Width);x++){
                        int y=band.y;
                        while(y<band.b&&Math.Abs(Gray(input,y*w+band.x+x)-bg)<=InkThreshold)y++;
                        if(y==band.b){gap++;if(gap>best)best=gap;}else gap=0;
                    }
                    bool numeric=Char.IsDigit(prev)&&Char.IsDigit(ch);
                    int minimum=Math.Max(3,(band.Height*(assignment?59:mixed?30:pipe?40:ideographs?60:numeric?54:39)+50)/100);
                    // A gap between decimal fields can be smaller than half
                    // a cap height. Require both a whitespace gutter and
                    // separate decimal points on the two sides of the cut.
                    if(numeric&&raw.LastIndexOf('.',i-1)>=0&&raw.IndexOf('.',i)>=0&&
                       centers[i]-centers[i-1]>=band.Height*.9)
                        minimum=Math.Max(3,(band.Height*43+50)/100);
                    if(best>=minimum)text.Append(' ');
                }
                if(ch=='：'&&Char.IsDigit(prev)&&i+1<raw.Length&&Char.IsDigit(raw[i+1])&&
                    centers[i+1]-centers[i-1]<band.Height*1.25)ch=':';
            }
            text.Append(ch);
        }
        return (text.Length>256?raw:text.ToString()).Trim();
    }
    sealed class LineEngine:IDisposable {
#if LINE_KERNEL
        LineKernel kernel;
#endif
        LearningModel model;
        LearningModelSession session;
        string[] alphabet;
        readonly int[] ids=new int[384];
        readonly float[] maxima=new float[384];
        bool Ready(){
            if(session!=null)return true;
            model=Load();
            if(model==null)return false;
            alphabet=model.Metadata["character"].TrimEnd('\n','\r').Split('\n');
            if(alphabet.Length!=6623)return false;
            session=Session(model);
            return true;
        }
#if LINE_KERNEL
        internal bool Native { get{return kernel!=null;} }
        internal bool StartNative(){
            kernel=LineKernel.TryOpen();
            if(kernel==null)return false;
            alphabet=kernel.Alphabet;
            return true;
        }
#endif
        internal bool Start(){
#if LINE_KERNEL
            if(StartNative())return true;
#endif
            return Ready();
        }
        int SystemScores(float[] plane,int width){
            if(!Ready())return 0;
            var binding=new LearningModelBinding(session);
            var color=new float[3*plane.Length];
            for(int i=0;i<3;i++)Array.Copy(plane,0,color,i*plane.Length,plane.Length);
            using(var tensor=TensorFloat.CreateFromArray(new long[]{1,3,48,width},color)){
                binding.Bind("x",tensor);
                var result=session.Evaluate(binding,"");
                using(var scores=(TensorFloat)result.Outputs["softmax_11.tmp_0"]){
                    int classes=alphabet.Length+2;
                    if(scores.Shape.Count!=3||scores.Shape[2]!=classes||scores.Shape[0]!=1||
                       scores.Shape[1]<1||scores.Shape[1]>ids.Length)return 0;
                    int steps=(int)scores.Shape[1],length=classes*steps;
                    IntPtr data=BufferOf(scores,length);
                    float[] values=data==IntPtr.Zero?scores.GetAsVectorView().ToArray():new float[classes];
                    if(data==IntPtr.Zero&&values.Length!=length)return 0;
                    for(int i=0;i<steps;i++){
                        int start=i*classes;
                        if(data!=IntPtr.Zero){
                            Marshal.Copy(IntPtr.Add(data,4*start),values,0,classes);
                            start=0;
                        }
                        int best=0;
                        for(int j=1;j<classes;j++)if(values[start+j]>values[start+best])best=j;
                        ids[i]=best;maxima[i]=values[start+best];
                    }
                    GC.KeepAlive(scores);
                    return steps;
                }
            }
        }
        internal string Predict(byte[] input,int w,Band line,int bg,bool nativeOnly=false){
            if(line.Size<12||line.Size>3072)return null;
            float[] plane=Normalize(input,w,line,bg);
            int count=0;
            int[] labels=ids;
            float[] scores=maxima;
#if LINE_KERNEL
            if(kernel!=null&&!kernel.Evaluate(plane,out count,out labels,out scores)){
                kernel.Dispose();kernel=null;
                count=0;
            }
#endif
            if(count==0){
                if(nativeOnly)return null;
                count=SystemScores(plane,line.Size);
                labels=ids;scores=maxima;
            }
            var text=new StringBuilder();
            int[] centers=new int[256];
            int last=-1,chars=0;double total=0;
            for(int i=0;i<count;i++){
                int best=labels[i];
                if(best<0||best>alphabet.Length+1||!(scores[i]>=0&&scores[i]<=1))return null;
                if(best!=0&&best!=last){
                    string symbol=best==alphabet.Length+1?" ":alphabet[best-1];
                    if(text.Length+symbol.Length>256)return null;
                    int center=(int)((i+.5)*(line.Width+line.Padding*2)/count-line.Padding);
                    for(int j=0;j<symbol.Length;j++)centers[text.Length+j]=center;
                    text.Append(symbol);
                    chars++;total+=scores[i];
                }
                last=best;
            }
            if(chars<1||total/chars<.88)return null;
            line.raw=text.ToString();line.centers=centers;
            return RestoreSpaces(input,w,line,bg,line.raw,centers);
        }
        public void Dispose(){
#if LINE_KERNEL
            if(kernel!=null)kernel.Dispose();
#endif
            if(session!=null)session.Dispose();
            if(model!=null)model.Dispose();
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
    // Recheck a slashed zero inside a long quoted identifier without
    // changing the character itself or weakening the foreign script guard.
    static bool CodeLookalike(Row row,Token token){
        return token.text.All(c=>c<128||c=='Ø'||c=='ø')&&row.words.Exists(t=>t.text.Contains("\""))&&
            row.words.Sum(t=>t.text.Count(c=>c<128&&Char.IsLetterOrDigit(c)))>=12&&
            row.words.Sum(t=>t.text.Count(c=>Char.IsDigit(c)))>=6;
    }
    static bool CanCheckSymbols(string text){
        foreach(char ch in text){
            if(ch<=127||ch=='ø'||ch=='Ø'||!Char.IsLetter(ch)||(ch>=0x4e00&&ch<=0x9fff))continue;
            if(ch<0x370||ch>0x3ff)return false;
        }
        return true;
    }
    // Large desktops stay in the system Gray8 surface. Read only the
    // highest-priority detected rows, with one shared inference budget.
    static int Priority(Row row){
        int score=0;
        foreach(var token in row.words)foreach(char ch in token.text){
            if(Char.IsDigit(ch))score=Math.Max(score,2);
            if(Char.IsSymbol(ch)||ch=='.'||ch=='/')score=3;
        }
        return score*32-Math.Min(31,row.b-row.y)+Math.Min(24,Fragmentation(row))*6;
    }
    [MethodImpl(MethodImplOptions.NoInlining)]
    internal static List<Row> Focus(int w,int h,List<Row> original,Func<int,int,int,int,byte[]> crop,
            byte[] image=null,Action<int,byte[]> scan=null){
        var bands=FieldReader.Find(w,h,image,scan,crop);
        int samples=AcceptFields(bands,original),pixels=0;
        var candidates=original.Where(row=>row.b-row.y<=30&&row.r-row.x>=12&&row.r-row.x<=900
            &&row.words.All(t=>CanCheckSymbols(t.text))).OrderByDescending(Priority).Take(24);
        foreach(var row in candidates){
            bool expand=row.words.Count>=3||row.words.Exists(t=>t.text.Length>=10);
            int margin=expand?Math.Min(96,(row.b-row.y)*7):5;
            int x=Math.Max(0,row.x-margin),y=Math.Max(0,row.y-3);
            int width=Math.Min(w,row.r+margin)-x,height=Math.Min(h,row.b+4)-y;
            if(height<7||width<8)continue;
            pixels+=width*height;
            if(pixels>180000)break;
            var patch=crop(x,y,width,height);
            if(expand){
                var stripe=Stripe(patch,width,height,row,x,y);
                if(stripe.Count==1){
                    var fit=stripe[0];
                    fit.dx=x;fit.dy=y;fit.patch=patch;fit.stride=width;
                    if(fit.Size>=12&&fit.Size<=3072&&samples+fit.Size<=5900&&
                       fit.x+x<=row.x+5&&fit.r+x>=row.r-5&&!bands.Exists(a=>FieldReader.Intersect(a,fit))){
                        int cost=AcceptFields(stripe,original);
                        if(cost>0){
                            samples+=cost;bands.Add(fit);
                            if(bands.Count>=10)break;
                            continue;
                        }
                    }
                }
            }
            int[] hist=new int[256];
            int peak=0;
            for(int i=0;i<width*height;i++){
                int gray=Gray(patch,i);
                if(++hist[gray]>hist[peak])peak=gray;
            }
            Band line=Outline(patch,width,height,0,0,width,height);
            if(line==null){
                if(hist[peak]*5<width*height)continue;
                var local=Bands(patch,width,height,peak);
                if(local==null||local.Count!=1)continue;
                line=local[0];line.background=peak;
            }
            if(line.Size>3072||line.Size<12||samples+line.Size>5900||
               line.x+x>row.x+5||line.r+x<row.r-5||line.y+y>row.y+6||line.b+y<row.b-6)continue;
            line.old.AddRange(row.words);
            line.checkOnly=row.words.Any(t=>!Supported(t.text)&&!CodeLookalike(row,t));
            line.dx=x;line.dy=y;line.patch=patch;line.stride=width;
            if(bands.Exists(a=>FieldReader.Intersect(a,line)))continue;
            bands.Add(line);samples+=line.Size;
            if(bands.Count>=10)break;
        }
        if(image==null)Neighbours(bands,original,w,h,crop,ref samples);
        return bands.Count==0?original:Run(null,w,original,bands);
    }
    // Separate locally uniform panels from gutters, photos and other panels.
    // A broken row must never veto recovery of an unrelated line.
    static List<Band> Panels(byte[] input,int w,int h){
        var found=new List<Band>();
        int[] hist=new int[32];
        int top=0,bg=-1;
        for(int y=0;y<=h;y++){
            int peak=0,shade=-1;
            if(y<h){
                Array.Clear(hist,0,hist.Length);
                for(int x=0;x<w;x++){
                    int bin=Gray(input,y*w+x)>>3;
                    if(++hist[bin]>hist[peak])peak=bin;
                }
                if(hist[peak]*100>=w*36)shade=peak*8+4;
            }
            if(y<h&&shade>=0&&bg>=0&&Math.Abs(shade-bg)<=16)continue;
            if(bg>=0&&y-top>=6){
                int left=0,right=w;
                while(left<right&&Math.Abs(Gray(input,top*w+left)-bg)>24)left++;
                while(right>left&&Math.Abs(Gray(input,top*w+right-1)-bg)>24)right--;
                if(right-left>=8){
                    var group=Bands(input,w,y,bg,left,right,top);
                    if(group!=null)foreach(var line in group){
                        if(line.Width<line.Height/2||line.Size>3072)continue;
                        line.background=bg;
                        found.Add(line);
                        if(found.Count>=24)return found;
                    }
                }
            }
            top=y;bg=shade;
        }
        return found;
    }
    static bool Inside(Band a,Token token,int dx=0,int dy=0){
        int x=(token.x+token.r)/2-dx,y=(token.y+token.b)/2-dy;
        return x>=a.x-3&&x<a.r+3&&y>=a.y-3&&y<a.b+3;
    }
    static int AcceptFields(List<Band> fields,List<Row> original){
        int samples=0;
        for(int i=0;i<fields.Count;){
            var line=fields[i];
            bool valid=samples+line.Size<=5900;
            foreach(var row in original)foreach(var word in row.words){
                int x=(word.x+word.r)/2-line.dx,y=(word.y+word.b)/2-line.dy;
                if(line.dividerX>=0&&word.x==line.dx+line.dividerX&&word.r-word.x<=2&&
                   word.b-word.y<=4&&y>=line.y-1&&y<=line.y+2&&word.text.Length==1&&
                   Char.IsPunctuation(word.text[0])){
                    line.old.Add(word);
                    continue;
                }
                if(x<line.x-3||x>=line.r+3||y<line.y-3||y>=line.b+3)continue;
                // First-pass boxes can include a border or a leading
                // gutter. Require most of the token to be in this field.
                int outside=Math.Max(0,line.x+line.dx-word.x)+Math.Max(0,word.r-line.r-line.dx);
                if((!Supported(word.text)&&!CodeLookalike(row,word))||outside>Math.Max(6,line.Height)||outside*5>(word.r-word.x)*2)valid=false;
                line.old.Add(word);
            }
            if(!valid){fields.RemoveAt(i);continue;}
            samples+=line.Size;i++;
        }
        return samples;
    }
    static List<Row> Recover(byte[] input,int w,int h,List<Row> original,List<Band> bands,bool project=true){
        if(bands==null||bands.Count==0)bands=Panels(input,w,h);
        if(project)Reconcile(bands,input,w,h,original);
        AddLabels(bands,input,w,h,original);
        var accepted=FieldReader.Find(w,h,input,null,null,bands);
        accepted.RemoveAll(field=>bands.Exists(b=>FieldReader.Intersect(field,b)&&
            (b.local&&(field.Height>b.Height+4||field.Width*3<b.Width*2&&field.Height<=b.Height+2)||h<=32&&b.Width>=w-4&&b.Height>=h-4&&
             !b.outline&&Math.Abs(b.x-field.dx-field.x)<=2&&Math.Abs(b.Width-field.Width)<=3&&
             Math.Abs(b.background-Gray(input,0))<8&&b.background>=218)));
        int samples=AcceptFields(accepted,original);
        int budget=bands.Exists(b=>b.iconX>=0)?7600:5900;
        foreach(var line in bands){
            if(accepted.Exists(a=>a.patch!=null&&FieldReader.Intersect(a,line)))continue;
            if(line.Size<12||line.Size>3072||line.Size+samples>budget)continue;
            bool valid=true;
            foreach(var row in original)foreach(var token in row.words){
                if(line.iconX>=0&&Math.Abs(token.x-line.iconX)<=2&&token.y<line.b&&token.b>line.y){
                    line.old.Add(token);
                    continue;
                }
                if(!Inside(line,token))continue;
                if(!CanCheckSymbols(token.text))valid=false;
                if(!Supported(token.text)&&!CodeLookalike(row,token))line.checkOnly=true;
                if(token.x<line.x-6||token.r>line.r+6)valid=false;
                line.old.Add(token);
            }
            if(!valid)continue;
            samples+=line.Size;
            accepted.Add(line);
            if(accepted.Count>=28)break;
        }
        if(accepted.Count==0)return original;
        var output=Run(input,w,original,accepted);
        if(output!=original&&accepted.Exists(a=>a.local)){
            for(int i=output.Count-1;i>=0;i--){
                if(!output[i].words.Exists(t=>TileIcon(t,input,w,accepted)))continue;
                var kept=new Row();
                foreach(var t in output[i].words)if(!TileIcon(t,input,w,accepted))kept.Add(t);
                if(kept.words.Count==0)output.RemoveAt(i);else output[i]=kept;
            }
        }
        return output;
    }
    // Anchor word boxes to CTC peaks and the actual gap in the source.
    // Keep punctuation inside its field, including signs and decimal points.
    static void Emit(Row row,Band line,string text,byte[] input,int w){
        int start=0,left=line.x,raw=0,previous=line.x;
        for(int i=0;i<text.Length;i++){
            if(Char.IsWhiteSpace(text[i]))continue;
            while(raw<line.raw.Length&&Char.IsWhiteSpace(line.raw[raw]))raw++;
            int center=raw<line.raw.Length?line.x+line.centers[raw++]:line.r;
            center=Math.Min(line.r-1,Math.Max(left,center));
            if(i>0&&(Char.IsWhiteSpace(text[i-1])||
               (Han(text[i-1])&&LatinDigit(text[i]))||(LatinDigit(text[i-1])&&Han(text[i])))){
                int mid=(previous+center+1)/2,end=mid,next=mid,run=0;
                for(int x=previous;x<center;x++){
                    int y=line.y;
                    while(y<line.b&&Math.Abs(Gray(input,y*w+x)-line.background)<=InkThreshold)y++;
                    if(y==line.b)run++;else run=0;
                    if(run>next-end){end=x+1-run;next=x+1;}
                }
                if(end>left&&next<line.r){
                    row.Add(new Token(left,line.y,end,line.b,text.Substring(start,i-start).TrimEnd()));
                    start=i;left=next;
                }
            }
            previous=center;
        }
        row.Add(new Token(left,line.y,line.r,line.b,text.Substring(start)));
    }
    [MethodImpl(MethodImplOptions.NoInlining)]
    internal static List<Row> Read(byte[] input,int w,int h,List<Row> original){
        // Drop empty edge detections before assigning fields. Rebuild row
        // bounds when removing a token so neighbouring boxes stay valid.
        List<Row> filtered=null;
        for(int i=0;i<original.Count;i++){
            var row=original[i];
            if(row.words.Exists(t=>FieldReader.BlankEdge(input,w,h,t))){
                if(filtered==null)filtered=original.GetRange(0,i);
                var kept=new Row();
                foreach(var token in row.words)if(!FieldReader.BlankEdge(input,w,h,token))kept.Add(token);
                if(kept.words.Count!=0)filtered.Add(kept);
            }else if(filtered!=null)filtered.Add(row);
        }
        var rows=Lines(input,w,h,filtered??original);
        var printed=new PrintedSymbols();
        if(rows.Count==0&&w>=7&&w<=32&&Math.Abs(w-h)<=3){
            var box=new Token(0,0,w,h,"?");
            string match=printed.Enclosed(input,w,h,box);
            if(match!=null){
                box.text=match;
                var row=new Row();row.Add(box);return new List<Row>{row};
            }
        }
        foreach(var row in rows)foreach(var token in row.words){
            try{token.text=printed.Enclosed(input,w,h,token)??token.text;}
            catch(ExternalException){}catch(ArgumentException){}
        }
        return rows;
    }
    static List<Row> Lines(byte[] input,int w,int h,List<Row> original){
        if(w*h>TextReader.LinePixelLimit||w<8||h<7)return original;
        if(original.Count>48)return Focus(w,h,original,(x,y,width,height)=>{
            var patch=new byte[width*height*4];
            for(int j=0;j<height;j++)System.Buffer.BlockCopy(input,((y+j)*w+x)*4,patch,j*width*4,width*4);
            return patch;
        },input);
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
                if(h>36||w<h/2)return Recover(input,w,h,original,null);
                int peak=0;
                for(int i=1;i<256;i++)if(hist[i]>hist[peak])peak=i;
                if(w<=36&&h<=28){
                    // For a single anti-aliased glyph the most frequent
                    // shade may be an intermediate edge, not the paper.
                    int end=hist[255]>=hist[0]?255:0;
                    int required=Math.Max(4,(w*h+24)/25);
                    if(hist[end]>=required)peak=end;
                    if(hist[peak]<required||paper<w*h*.16)return original;
                }else if(hist[peak]<w*h*.12||paper<w*h*.16)return Recover(input,w,h,original,null);
                bg=peak;
            }
        }
        var bands=Bands(input,w,h,bg);
        // On a subdued page the anti-aliased fringe vanishes below the
        // projection threshold. Keep the contrast-aware field detector in
        // charge instead of treating the thinner boxes as complete lines.
        int minimum=0,maximum=255;
        while(hist[minimum]==0)minimum++;
        while(hist[maximum]==0)maximum--;
        bool project=maximum-minimum>InkThreshold*3;
        if(project&&bands!=null)Columns(input,w,h,bg,bands);
        if(bands!=null)foreach(var band in bands){
            // One antialiased stem above the centre can bias the entire row.
            // Use the median of the adjacent background strip.
            int offset=Math.Max(0,band.y-1)*w+band.x;
            int[] edge=new int[9];
            for(int i=0;i<edge.Length;i++)edge[i]=Gray(input,offset+(2*i+1)*band.Width/18);
            Array.Sort(edge);
            band.background=Math.Abs(edge[4]-bg)<=32?edge[4]:bg;
        }
        return Recover(input,w,h,original,bands,project);
    }
    // For an inconsistent inline pair, compare the outside span against
    // neighbouring ideographs. Never fill in a missing bracket or guess
    // when the pair's width is ambiguous.
    static string InlinePair(string value,Band band){
        if(band.raw==null||band.centers==null||band.raw.Length<6)return value;
        string s=band.raw;
        int left=s.IndexOfAny(new[]{'(','（'}),right=s.IndexOfAny(new[]{')','）'});
        if(left<=0||right<=left+1||right+1>=s.Length||
           (s[left]=='(')==(s[right]==')')||!Han(s[left-1])||!Han(s[right+1]))return value;
        for(int i=left+1;i<right;i++)if(!Han(s[i]))return value;
        var advances=new List<int>();
        for(int i=Math.Max(1,left-4);i<Math.Min(s.Length,right+6);i++){
            if(!Han(s[i-1])||!Han(s[i]))continue;
            int width=band.centers[i]-band.centers[i-1];
            if(width>band.Height*.6&&width<band.Height*1.5)advances.Add(width);
        }
        if(advances.Count<3)return value;
        advances.Sort();
        double em=advances[advances.Count/2];
        double widthInEms=(band.centers[right+1]-band.centers[left-1])/em-(right-left);
        int pos=value.IndexOf(s.Substring(left,right-left+1),StringComparison.Ordinal);
        if(pos<0)return value;
        bool narrow=widthInEms>=.4&&widthInEms<=1.22,wide=widthInEms>=1.8&&widthInEms<=2.2;
        if(!narrow&&!wide)return value;
        var result=value.ToCharArray();
        result[pos]=narrow?'(':'（';result[pos+right-left]=narrow?')':'）';
        return new string(result);
    }
    internal static string Delimiters(string value,Band band){
        if((value.Contains("（")&&value.Contains(")"))||(value.Contains("(")&&value.Contains("）")))
            return InlinePair(value,band);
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
    // Only the stock ONNX weights can be materialized. Never persist pixels,
    // recognized content, font samples or predictions. The digest must match
    // the build-time check in line-options.ps1.
    const string WeightHash="81F1D266B266B64F31462A62A975F611FA1D1C9332C24344F8E50CFE39CEF188";
    static bool PlainFolder(string path){
        var folder=Directory.CreateDirectory(path);
        return (folder.Attributes&FileAttributes.ReparsePoint)==0;
    }
    static bool Verified(Stream file){
        if(file.Length!=10852826)return false;
        using(var hash=System.Security.Cryptography.SHA256.Create())
            return BitConverter.ToString(hash.ComputeHash(file)).Replace("-","")==WeightHash;
    }
    static LearningModel FromFile(string path){
        if((File.GetAttributes(path)&(FileAttributes.Directory|FileAttributes.ReparsePoint))!=0)return null;
        using(var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,65536,FileOptions.SequentialScan)){
            if(!Verified(file))return null;
            return LearningModel.LoadFromFilePath(path);
        }
    }
    internal static LearningModel Cached(string basePath){
        if(String.IsNullOrEmpty(basePath)||!Path.IsPathRooted(basePath)||basePath.StartsWith(@"\\",StringComparison.Ordinal))return null;
        string folder=basePath;
        foreach(string part in new[]{"fdSnap","runtime","models"}){
            folder=Path.Combine(folder,part);
            if(!PlainFolder(folder))return null;
        }
        string target=Path.Combine(folder,WeightHash+".onnx");
        if(File.Exists(target))return FromFile(target);
        string temp=Path.Combine(folder,Guid.NewGuid().ToString("N")+".tmp");
        bool owned=false;
        try{
            using(var source=typeof(LocalLines).Assembly.GetManifestResourceStream("fdSnap.Lines")){
                if(source==null)return null;
                using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None,65536)){
                    owned=true;
                    source.CopyTo(output,65536);
                }
            }
            try{File.Move(temp,target);owned=false;}
            catch(IOException){if(!File.Exists(target))throw;}
            return FromFile(target);
        }finally{
            if(owned)File.Delete(temp);
        }
    }
    internal static LearningModel Load(string directory=null){
        try{
            var model=Cached(directory??Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData));
            if(model!=null)return model;
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(COMException){}
        catch(System.Security.SecurityException){}catch(System.Security.Cryptography.CryptographicException){}
        catch(ArgumentException){}catch(NotSupportedException){}catch(MissingMethodException){}
        return Embedded();
    }
    static LearningModel Embedded(){
        using(var source=typeof(LocalLines).Assembly.GetManifestResourceStream("fdSnap.Lines"))
        using(var stream=new InMemoryRandomAccessStream()){
            if(source==null)return null;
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
            return LearningModel.LoadFromStream(RandomAccessStreamReference.CreateFromStream(stream));
        }
    }
    [MethodImpl(MethodImplOptions.NoInlining)]
    static LearningModelSession Open(LearningModel model,LearningModelDevice device){
        var options=new LearningModelSessionOptions{CloseModelOnSessionCreation=true};
        return new LearningModelSession(model,device,options);
    }
    static LearningModelSession Session(LearningModel model){
        var device=new LearningModelDevice(LearningModelDeviceKind.Cpu);
        try{return Open(model,device);}
        catch(TypeLoadException){}catch(MissingMethodException){}catch(COMException){}
        return new LearningModelSession(model,device);
    }
    // A label and a short code can have different fonts and baselines.
    // Split only at a visible gutter, and only if the entire second
    // field independently matches a mixed alphanumeric identifier.
    static string CheckSuffix(PrintedSymbols printed,LineEngine session,
            byte[] data,int stride,Band line,string value){
        int h=line.Height;
        if(line.outline||h<7||h>32||line.Width<h*3||line.Width>360)return null;
        var hint=value??string.Concat(line.old.Select(t=>t.text));
        if(hint.Length>32||hint.Length<3||
           (!hint.Any(Char.IsDigit)&&hint.IndexOfAny(new[]{'O','I','Ø','l'})<0)||
           (!hint.Any(Han)&&!(hint.Length<=16&&hint.Any(Char.IsDigit)&&hint.IndexOf(' ')>=0)))return null;
        int end=line.x,best=Math.Max(3,(h*3+9)/10),left=0,right=0;
        for(int x=line.x;x<line.r;x++){
            int y=line.y;
            while(y<line.b&&Math.Abs(Gray(data,y*stride+x)-line.background)<38)y++;
            if(y==line.b)continue;
            if(x-end>=best&&end-line.x>=h&&line.r-x>=h*2){
                best=x-end;left=end;right=x;
            }
            end=x+1;
        }
        if(right==0)return null;
        var suffix=new Band{x=right,r=line.r,y=line.b,b=line.y,background=line.background};
        for(int x=right;x<line.r;x++)for(int y=line.y;y<line.b;y++)
            if(Math.Abs(Gray(data,y*stride+x)-line.background)>=40){
                suffix.y=Math.Min(y,suffix.y);suffix.b=Math.Max(y+1,suffix.b);
            }
        if(suffix.Height<7)return null;
        var code=printed.Verify(data,stride,suffix,null,false);
        if(code==null||code.Length<3||(!code.Any(Char.IsDigit)&&code.IndexOf('-')<0)||!code.Any(Char.IsLetter)||
           code.Any(c=>!(Char.IsLetterOrDigit(c)||"-_.".IndexOf(c)>=0)))return null;
        var prefix=new Band{x=line.x,r=left,y=line.y,b=line.b,background=line.background};
        int split=0;
        if(line.raw!=null)while(split<line.raw.Length&&line.centers[split]<(left+right)/2-line.x)split++;
        string label=null;
        if(split>0&&line.raw!=null&&line.raw.Length-split<=code.Length+1&&
            line.raw.Take(split).All(c=>Han(c)||Char.IsLetterOrDigit(c)||c==' ')){
            label=line.raw.Substring(0,split).TrimEnd();
            prefix.raw=label;prefix.centers=line.centers;
        }
        if(string.IsNullOrEmpty(label)){
            if(prefix.Size<12||prefix.Size>800)return null;
            label=session.Predict(data,stride,prefix,prefix.background);
        }
        if(string.IsNullOrEmpty(label)||prefix.raw.Length+code.Length>254)return null;
        var centers=new int[256];
        Array.Copy(prefix.centers,centers,prefix.raw.Length);
        for(int i=0;i<code.Length;i++)centers[prefix.raw.Length+i]=right-line.x+suffix.centers[i];
        line.raw=prefix.raw+code;line.centers=centers;
        return label+" "+code;
    }
    // A leading enclosed mark can be merged with a number or dropped by
    // the line recognizer. Require a clear gap and an independently verified
    // mark. Never infer a missing mark from the following content.
    static string LeadingMark(PrintedSymbols marks,byte[] data,int w,Band line,string value){
        if(String.IsNullOrEmpty(value)||line.raw==null||line.outline||line.Height>32||line.Height<7||
           value.Length>80||line.raw.Length==0||line.raw.Length>=255)return value;
        int i=0;
        while(i<line.raw.Length&&Char.IsWhiteSpace(line.raw[i]))i++;
        if(i==line.raw.Length)return value;
        if("0Oo?@©®".IndexOf(value[0])<0&&line.centers[i]<line.Height)return value;
        int first=-1,right=0,top=line.b,bottom=line.y;
        for(int x=line.x;x<line.r;x++){
            bool ink=false;
            for(int y=line.y;y<line.b;y++)if(Math.Abs(Gray(data,y*w+x)-line.background)>=48){
                if(first<0)first=x;
                top=Math.Min(top,y);bottom=Math.Max(bottom,y+1);right=x+1;ink=true;
            }
            if(right-first>32)return value;
            if(!ink&&first>=0)break;
        }
        if(first<0||right>=line.r-2||right-first<7||Math.Abs(right-first-bottom+top)>2)return value;
        bool missing=line.centers[i]>=right-line.x+1;
        if(!missing&&"0Oo?@©®".IndexOf(value[0])<0)return value;
        var mark=marks.Enclosed(data,w,data.Length/(4*w),new Token(first,top,right,bottom,"?"));
        if(mark!="©"&&mark!="®")return value;
        if(!missing)return mark+value.Substring(1);
        if(value.StartsWith(mark,StringComparison.Ordinal))return value;
        Array.Copy(line.centers,0,line.centers,1,line.raw.Length);
        line.raw=mark+line.raw;line.centers[0]=(first+right)/2-line.x;
        return mark+" "+value;
    }
    static void ConfirmNumbers(PrintedSymbols printed,byte[] input,int w,List<Band> bands,string[] values){
        try{
            if(bands.Count==1){
                values[0]=printed.CheckDigits(input,w,bands[0]);
                if(values[0]!=null)return;
            }
            printed.Calibrate(input,w,bands);
            for(int i=0;i<bands.Count;i++)values[i]=printed.ConfirmNumber(input,w,bands[i]);
        }catch(ExternalException){}catch(ArgumentException){}
    }
    // Each lane owns its scores and native context. Only independent
    // short lines can overlap. A failed auxiliary kernel is retried on
    // the caller thread, which alone may use the system fallback.
    static void PredictRows(LineEngine primary,byte[] input,int w,List<Band> bands,string[] results){
        Action<int,LineEngine,bool> infer=(i,engine,nativeOnly)=>{
            var b=bands[i];
            if(!b.checkOnly&&results[i]==null)
                results[i]=engine.Predict(b.patch??input,b.patch==null?w:b.stride,b,b.background,nativeOnly);
        };
#if LINE_KERNEL
        if(primary.Native&&Environment.ProcessorCount>=4&&bands.Count>=6&&
           bands.Where((b,i)=>!b.checkOnly&&results[i]==null).Sum(b=>b.Size)>=2200){
            var work=new List<int>();
            int total=0;
            for(int i=0;i<bands.Count;i++){
                var b=bands[i];
                if(results[i]!=null||b.checkOnly)continue;
                if(total>=0&&b.Size<=416){work.Add(i);total-=b.Size;}
                else total+=b.Size;
            }
            if(work.Count>0)using(var other=new LineEngine()){
                if(other.StartNative()){
                    int done=0;
                    var second=System.Threading.Tasks.Task.Factory.StartNew(()=>{
                        foreach(int i in work){
                            infer(i,other,true);
                            if(!other.Native)break;
                            done++;
                        }
                    });
                    try{
                        for(int i=0;i<bands.Count;i++)if(!work.Contains(i))infer(i,primary,false);
                    }finally{second.Wait();}
                    for(int i=done;i<work.Count;i++)infer(work[i],primary,false);
                    return;
                }
            }
        }
#endif
        for(int i=0;i<bands.Count;i++)infer(i,primary,false);
    }
    static List<Row> Run(byte[] input,int w,List<Row> original,List<Band> bands){
        var printed=new PrintedSymbols();
        var predictions=new string[bands.Count];
        // On mixed pages create the model before rasterizing typefaces.
        // On a numeric selection, the two readers can agree without it.
        bool prepareFirst=bands.TrueForAll(PrintedSymbols.NumericCandidate);
        if(prepareFirst)ConfirmNumbers(printed,input,w,bands,predictions);
        bool needModel=!prepareFirst||Array.IndexOf(predictions,null)>=0;
        using(var session=needModel?new LineEngine():null){
            if(needModel&&!session.Start())return original;
            var rows=new List<Row>();
            var replaced=new HashSet<Token>();
            // Keep the native logical order when a page includes RTL text.
            bool bidi=TextReader.Bidirectional(original);
            var order=bidi?new Dictionary<Row,int>():null;
            var marks=new PrintedSymbols();
            if(!prepareFirst)ConfirmNumbers(printed,input,w,bands,predictions);
            var confirmed=new bool[bands.Count];
            for(int i=0;i<bands.Count;i++)confirmed[i]=predictions[i]!=null;
            if(needModel)PredictRows(session,input,w,bands,predictions);
            for(int i=0;i<bands.Count;i++){
                var line=bands[i];
                if(line.checkOnly)continue;
                byte[] data=line.patch??input;
                int stride=line.patch==null?w:line.stride;
                if(line.patch==null)printed.Observe(data,stride,line,predictions[i]);
            }
            for(int iBand=0;iBand<bands.Count;iBand++){
                var line=bands[iBand];
                byte[] data=line.patch??input;
                int stride=line.patch==null?w:line.stride;
                string value=predictions[iBand];
                string verified=null;
                if(!confirmed[iBand])try{
                    string hint=value??string.Concat(line.old.Select(t=>t.text));
                    bool label=hint.Length>=2&&Han(hint[0])&&Han(hint[1]);
                    if(!label)verified=printed.Verify(data,stride,line,value);
                    if(verified==null)verified=CheckSuffix(printed,session,data,stride,line,value);
                    if(verified==null&&label)verified=printed.Verify(data,stride,line,value);
                }
                catch(ExternalException){}catch(ArgumentException){}
                if(verified!=null)value=verified;
                else if(!confirmed[iBand]){
                    value=printed.Adjust(data,stride,line,value);
                    try{value=LeadingMark(marks,data,stride,line,value);}
                    catch(ExternalException){}catch(ArgumentException){}
                }
                var row=new Row();
                int oldLength=0;foreach(var token in line.old)oldLength+=token.text.Length;
                if(String.IsNullOrEmpty(value)||value.Length<oldLength*.72||line.old.Any(replaced.Contains))continue;
                value=CheckIdentifier(data,stride,line,value,bands);
                Emit(row,line,CodePunctuation(Delimiters(value,line),line),data,stride);
                row=DetachedMarks(row,data,stride,line.background);
                if(line.patch!=null){
                    var placed=new Row();
                    foreach(var token in row.words)
                        placed.Add(new Token(token.x+line.dx,token.y+line.dy,token.r+line.dx,token.b+line.dy,token.text));
                    row=placed;
                }
                foreach(var token in line.old)replaced.Add(token);
                if(bidi)order[row]=line.old.Count==0?original.Count:original.FindIndex(r=>r.words.Contains(line.old[0]));
                rows.Add(row);
            }
            if(rows.Count==0)return original;
            for(int i=0;i<original.Count;i++){
                var rest=new Row();
                foreach(var token in original[i].words)if(!replaced.Contains(token))rest.Add(token);
                if(rest.words.Count==0)continue;
                if(bidi)order[rest]=i;
                rows.Add(rest);
            }
            if(bidi)return rows.OrderBy(row=>order[row]).ToList();
            return Order(rows);
        }
    }
}
#endif
