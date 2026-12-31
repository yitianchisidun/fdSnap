using System;
using IO=System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;
using System.Collections.Generic;
using Row=TextReader.Row;
using Token=TextReader.Token;
using Windows.Graphics.Imaging;

// Synthetic fixtures only. Run with the same local language packs before and after changes.
internal static class ReaderChecks {
    static int Distance(string a,string b){
        int[] d=new int[b.Length+1];
        for(int j=0;j<=b.Length;j++)d[j]=j;
        for(int i=1;i<=a.Length;i++){
            int diagonal=d[0];d[0]=i;
            for(int j=1;j<=b.Length;j++){
                int old=d[j];
                d[j]=Math.Min(Math.Min(d[j]+1,d[j-1]+1),diagonal+(a[i-1]==b[j-1]?0:1));
                diagonal=old;
            }
        }
        return d[b.Length];
    }
    static Row Line(int x,int y,string label){
        var row=new Row();row.Add(new Token(x,y,x+45,y+14,label));return row;
    }
    static void CheckLayout(){
        double tilt=2.3*Math.PI/180;
        var mapped=TextReader.Project(1579,950,80,15,1920,1080,Math.Cos(tilt),Math.Sin(tilt),"125");
        if(mapped==null||mapped.x!=1561||mapped.y!=974||mapped.r!=1642||mapped.b!=993)
            throw new Exception("deskewed word position");
        if(TextReader.Project(-20,1,10,8,100,60,1,0,"offscreen")!=null)
            throw new Exception("clipped word");
        var a=Line(280,35,"d");a.Add(new Token(10,35,55,49,"b"));
        var input=new List<Row>{a,Line(280,8,"c"),Line(10,10,"a")};
        var result=TextReader.Order(input);
        if(result.Count!=4||result[0].words[0].text!="a"||result[1].words[0].text!="b"||
           result[2].words[0].text!="c"||result[3].words[0].text!="d")throw new Exception("column order");
        result=TextReader.Order(new List<Row>{Line(64,7,"B"),Line(10,9,"A")});
        if(result.Count!=1||result[0].words.Count!=2||result[0].words[0].text!="A")throw new Exception("baseline");
        var rtl=Line(180,20,"שלום");rtl.Add(new Token(8,20,45,34,"123"));
        if(TextReader.Order(new List<Row>{rtl})[0].words[0].text!="שלום")throw new Exception("bidi");
#if LOCAL_LINES
        var band=new LocalLines.Band{x=3,y=6,r=57,b=21};
        band.old.Add(new Token(3,6,15,21,"样"));
        band.old.Add(new Token(15,6,26,21,"本"));
        band.old.Add(new Token(27,6,38,21,"量"));
        if(LocalLines.Delimiters("样本量（份）",band)!="样本量(份)")throw new Exception("narrow pair");
        band.r=69;
        if(LocalLines.Delimiters("样本量（份）",band)!="样本量（份）"||
           LocalLines.Delimiters("样本量（份",band)!="样本量（份")throw new Exception("wide or missing pair");
        var paired=new LocalLines.Band{y=0,b=14,raw="货物（单位)类别",centers=new[]{6,20,31,42,56,67,76,90}};
        if(LocalLines.Delimiters(paired.raw,paired)!="货物(单位)类别")throw new Exception("mixed bracket width");
        paired.centers=new[]{6,20,34,48,62,76,90,104};
        if(LocalLines.Delimiters(paired.raw,paired)!="货物（单位）类别")throw new Exception("wide bracket width");
        var grid=LocalLines.Order(new List<Row>{
            Line(5,10,"图书(册)"),Line(66,10,"费用(元)"),Line(6,39,"19"),Line(65,39,"36.50")});
        if(grid.Count!=4||grid[1].words[0].text!="19"||grid[2].words[0].text!="费用(元)"||
           grid[3].words[0].text!="36.50")throw new Exception("label and value order");
        var ink=new byte[28*12*4];
        var line=new LocalLines.Band{x=0,y=0,r=28,b=12};
        int[] centers={5,20};
        if(LocalLines.RestoreSpaces(ink,28,line,255,"第2",centers)!="第2")throw new Exception("false space");
        for(int y=0;y<12;y++)for(int x=11;x<=15;x++)
            for(int k=0;k<4;k++)ink[(28*y+x)*4+k]=255;
        if(LocalLines.RestoreSpaces(ink,28,line,255,"第2",centers)!="第 2"||
           LocalLines.RestoreSpaces(ink,28,line,255,"第2@example.org",centers)!="第2@example.org")
            throw new Exception("visible gap or address");
        Console.WriteLine("PASS narrow and wide parentheses, paired columns, mixed spacing");
#endif
        Console.WriteLine("PASS reading order, fragmented lines and bidi");
    }
    static void Sample(int px,bool columns,int scale){
        const int w=780,h=182;
        var left=columns?new[]{"项目名称","截图编号 12345","请复制这一段文字。","支持快捷键设置"}:
            new[]{"第一行 文字识别与复制测试，截图编号 12345。","第二行 fdSnap 2026 支持 Windows 10 和 11。",
                "第三行 Please copy these words in order.","第四行 https://example.com/test?a=1"};
        var right=new[]{"Release Notes","Window Capture 2026","Keep both columns separate.","Settings and updates"};
        byte[] data=new byte[w*h*4];
        using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
            using(var g=Graphics.FromImage(bmp))
            using(var f=new Font("Microsoft YaHei UI",px,FontStyle.Regular,GraphicsUnit.Pixel)){
                g.Clear(Color.White);g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                for(int i=0;i<left.Length;i++){
                    g.DrawString(left[i],f,Brushes.Black,16,14+38*i);
                    if(columns)g.DrawString(right[i],f,Brushes.Black,399,14+38*i);
                }
            }
            var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            Marshal.Copy(bits.Scan0,data,0,data.Length);
            bmp.UnlockBits(bits);
        }
        var watch=System.Diagnostics.Stopwatch.StartNew();
        if(scale!=1)scale=TextReader.SampleScale(data,w,h);
        using(var img=TextReader.Image(data,w,h,scale)){
            var res=TextReader.Recognize(img);
            if(res==null)throw new Exception("Missing local OCR engine");
            var output=new StringBuilder();
            if(scale==1){
                foreach(var line in res.Lines)foreach(var word in line.Words)output.Append(word.Text);
            }else{
                foreach(var line in TextReader.Finish(data,w,h,res,scale))foreach(var word in line.words){
                    if(word.x<0||word.y<0||word.r>w||word.b>h)throw new Exception("source coordinates");
                    output.Append(word.text);
                }
            }
            string expected=(String.Concat(left)+(columns?String.Concat(right):"")).Replace(" ","");
            int edits=Distance(expected,output.ToString().Replace(" ",""));
            Console.WriteLine("px={0} columns={1} scale={2} edits={3}/{4} ms={5}",
                px,columns,scale,edits,expected.Length,watch.ElapsedMilliseconds);
        }
    }
    // Use synthetic values and multiple inks. The reader never sees a
    // transcription, a hint about the column positions or a font name.
    static void CheckFields(){
#if LOCAL_LINES
        const int w=648,h=182;
        Color[] fills={Color.FromArgb(180,14,12),Color.FromArgb(20,60,184),Color.FromArgb(69,69,69),
            Color.FromArgb(19,117,141)};
        string[] values={"192.0.2.47","203.0.113.8","198.51.100.26","192.0.2.96"};
        for(int test=0;test<fills.Length;test++){
            var pixels=new byte[w*h*4];
            int x=51+test*13,y=73-test*7,split=x+198;
            string right="ref/Unit@"+(3472+test*53)+"!";
            using(var bitmap=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                using(var g=Graphics.FromImage(bitmap))
                using(var f=new Font("Arial",20,FontStyle.Regular,GraphicsUnit.Pixel))
                using(var bg=new SolidBrush(fills[test]))
                using(var ink=new SolidBrush(test==3?Color.White:Color.FromArgb(24,24,24))){
                    g.Clear(Color.White);
                    g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                    g.FillRectangle(Brushes.Gold,x,y-6,442,6);
                    g.FillRectangle(bg,x,y,442,34);
                    g.DrawLine(Pens.Silver,split,y,split,y+33);
                    g.DrawString(values[test],f,ink,x+7,y+4,StringFormat.GenericTypographic);
                    g.DrawString(right,f,ink,split+10,y+4,StringFormat.GenericTypographic);
                }
                var bits=bitmap.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                try{Marshal.Copy(bits.Scan0,pixels,0,pixels.Length);}finally{bitmap.UnlockBits(bits);}
            }
            var rows=LocalLines.Read(pixels,w,h,new List<Row>());
            var words=new List<Token>();foreach(var line in rows)words.AddRange(line.words);
            if(words.Count!=2||words[0].text!=values[test]||words[1].text!=right||
               words[0].x<x+4||words[0].r>=split||words[1].x<=split||words[1].r>x+442||
               words[0].y<y||words[1].b>y+34)
                throw new Exception("field separation or transcription "+test+" "+String.Join("|",words.ConvertAll(t=>t.text)));
            if(test==0){
                const int width=1601,height=765,left=width-w,top=height-h;
                var gray=new byte[width*height];
                for(int i=0;i<gray.Length;i++)gray[i]=255;
                for(int j=0;j<h;j++)for(int i=0;i<w;i++)
                    gray[(top+j)*width+left+i]=(byte)LocalLines.Gray(pixels,j*w+i);
                using(var source=new IO.BinaryReader(new IO.MemoryStream(gray)))
                using(var desktop=TextReader.Image(null,width,height,1,source,true)){
                    var large=TextReader.Finish(null,width,height,null,1,desktop);
                    var actual=new List<Token>();foreach(var line in large)actual.AddRange(line.words);
                    if(actual.Count!=2||actual[0].text!=values[test]||actual[1].text!=right||
                       Math.Abs(actual[0].x-words[0].x-left)>2||Math.Abs(actual[1].b-words[1].b-top)>2)
                        throw new Exception("missing fields on streamed desktop");
                }
                // A faint stain at the very edge of a coloured fill can
                // make the system report an extra punctuation token.
                var stain=(byte[])pixels.Clone();
                int rowY=words[0].y;
                stain[(rowY*w+x)*4+2]-=45;
                stain[((rowY+1)*w+x)*4+2]-=18;
                var marked=new Row();
                marked.Add(new Token(x,rowY-1,x+2,rowY+3,"'"));
                marked.Add(words[0]);
                var checkedRows=LocalLines.Read(stain,w,h,new List<Row>{marked});
                var checkedWords=new List<Token>();
                foreach(var line in checkedRows)checkedWords.AddRange(line.words);
                if(checkedWords.Count!=2||checkedWords[0].text!=values[test]||checkedWords[1].text!=right)
                    throw new Exception("spurious mark on fill boundary");
                var blank=new Token(0,1,14,13,"?");
                if(!FieldReader.BlankEdge(pixels,w,h,blank))throw new Exception("phantom word on empty margin");
                pixels[10*w*4]=0;
                if(FieldReader.BlankEdge(pixels,w,h,blank))throw new Exception("dropped real ink at edge");
            }
            // Re-cut exactly to the real ink, without using the predicted boxes.
            for(int side=0;side<2;side++){
                int start=side==0?x+1:split+1,end=side==0?split:x+442;
                int l=end,r=start,t=y+34,b=y;
                for(int j=y;j<y+34;j++)for(int i=start;i<end;i++){
                    int p=(j*w+i)*4;
                    if(Math.Abs(pixels[p]-fills[test].B)<10&&Math.Abs(pixels[p+1]-fills[test].G)<10&&
                       Math.Abs(pixels[p+2]-fills[test].R)<10)continue;
                    l=Math.Min(l,i);r=Math.Max(r,i+1);t=Math.Min(t,j);b=Math.Max(b,j+1);
                }
                var patch=new byte[4*(r-l)*(b-t)];
                for(int j=t;j<b;j++)Buffer.BlockCopy(pixels,4*(j*w+l),patch,4*(j-t)*(r-l),4*(r-l));
                var tight=LocalLines.Read(patch,r-l,b-t,new List<Row>());
                string expected=side==0?values[test]:right;
                if(tight.Count!=1||tight[0].words.Count!=1||tight[0].words[0].text!=expected||
                   tight[0].x>2||tight[0].r<r-l-2||tight[0].y>2||tight[0].b<b-t-2)
                    throw new Exception("edge field "+test+" / "+side);
            }
        }
        var empty=new byte[w*h*4];
        for(int i=0;i<w*h;i++)empty[i*4+2]=180;
        for(int i=0;i<h;i++)empty[(i*w+w/2)*4+2]=255;
        if(FieldReader.Find(w,h,empty,null,null).Count!=0)throw new Exception("rule classified as text");
        Console.WriteLine("PASS four fills, two columns, punctuation, eight flush-edge fields, streamed desktop and blank margin");
#endif
    }
    // High-contrast instrument readouts over an unrelated textured scene.
    // Simulate a fragmented first pass, including a completely missed field.
    static void SmallFields(){
#if LOCAL_LINES
        const int w=450,h=130;
        var pixels=new byte[w*h*4];
        using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
            using(var graphics=Graphics.FromImage(bmp))
            using(var font=new Font("Microsoft YaHei UI",12,FontStyle.Regular,GraphicsUnit.Pixel)){
                graphics.Clear(Color.FromArgb(35,51,72));
                for(int y=0;y<97;y+=4)for(int x=0;x<w;x+=11)
                    using(var tile=new SolidBrush(Color.FromArgb(30+(x+y)%150,40+(x*7+y)%100,66+(y*5+x)%120)))
                        graphics.FillRectangle(tile,x,y,11,4);
                graphics.FillRectangle(Brushes.White,0,97,w,33);
                graphics.TextRenderingHint=System.Drawing.Text.TextRenderingHint.ClearTypeGridFit;
                graphics.DrawString("经度 108.406593    纬度 27.319084",font,Brushes.Black,72,104,StringFormat.GenericTypographic);
            }
            var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            Marshal.Copy(bits.Scan0,pixels,0,pixels.Length);bmp.UnlockBits(bits);
        }
        var native=new List<Row>{Line(10,10,"KEEP"),Line(72,105,"经度 10B")};
        var result=LocalLines.Read(pixels,w,h,native);
        var all=new List<string>();
        foreach(var row in result)foreach(var token in row.words)all.Add(token.text);
        if(!all.Contains("KEEP")||!all.Contains("108.406593")||!all.Contains("27.319084"))
            throw new Exception("Missed or inseparable decimal fields: "+String.Join("|",all));
        Console.WriteLine("PASS mixed backgrounds, small decimal fields and intact unrelated text");
#endif
    }
#if LOCAL_LINES
    static void NumberCheck(){
        const int w=290,h=44;
        var pixels=new byte[w*h*4];
        using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
            using(var g=Graphics.FromImage(bmp))
            using(var font=new Font("Segoe UI",19,FontStyle.Regular,GraphicsUnit.Pixel)){
                g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                g.Clear(Color.White);
                g.DrawString("02873456",font,Brushes.Black,12,6,StringFormat.GenericTypographic);
            }
            var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            try{Marshal.Copy(bits.Scan0,pixels,0,pixels.Length);}
            finally{bmp.UnlockBits(bits);}
        }
        var box=new LocalLines.Band{x=w,y=h,b=0,r=0,background=255};
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(pixels[4*(y*w+x)]<210){
            box.x=Math.Min(box.x,x);box.y=Math.Min(box.y,y);
            box.r=Math.Max(box.r,x+1);box.b=Math.Max(box.b,y+1);
        }
        var word=new Token(box.x,box.y,box.r,box.b,"02873456");
        box.old.Add(word);
        var recognizer=new PrintedSymbols();
        if(recognizer.CheckDigits(pixels,w,box)!=word.text)throw new Exception("Contour confirmation failed");
        foreach(string guess in new[]{"02873455","0287345","O2873456","0287.3456","-02873456"}){
            word.text=guess;
            if(recognizer.CheckDigits(pixels,w,box)!=null)throw new Exception("Accepted a conflicting field");
        }
        Console.WriteLine("PASS confirmed digits and rejected conflicting, incomplete or nonnumeric hints");
    }
#if LINE_KERNEL
    static void KernelCheck(){
        string root=IO.Path.Combine(IO.Path.GetTempPath(),"fdSnap-kernel-"+Guid.NewGuid().ToString("N"));
        string app=IO.Path.Combine(root,"fdSnap"),runtime=IO.Path.Combine(app,"runtime");
        string dir=IO.Path.Combine(runtime,"ocr"),path=null;
        try{
            using(var kernel=LineKernel.TryOpen(root)){
                if(kernel==null||kernel.Alphabet.Length!=6623)throw new Exception("Missing CPU line kernel");
                path=IO.Directory.GetFiles(dir,"*.dll")[0];
                int n;int[] labels;float[] scores;
                var plane=new float[48*101];
                for(int i=0;i<plane.Length;i++)plane[i]=i%7<3?1:-1;
                if(!kernel.Evaluate(plane,out n,out labels,out scores)||n!=13)throw new Exception("Invalid kernel output length");
                for(int i=0;i<n;i++)if(labels[i]<0||labels[i]>6624||!(scores[i]>0&&scores[i]<=1))
                    throw new Exception("Invalid prediction");
                foreach(int width in new[]{11,3073})if(kernel.Evaluate(new float[48*width],out n,out labels,out scores))
                    throw new Exception("Invalid width accepted");
            }
            using(var file=new IO.FileStream(path,IO.FileMode.Open,IO.FileAccess.ReadWrite,IO.FileShare.None)){
                int first=file.ReadByte();file.Position=0;file.WriteByte((byte)(first^1));
            }
            foreach(string location in new[]{root,path})using(var bad=LineKernel.TryOpen(location)){
                if(bad!=null)throw new Exception("Invalid kernel path accepted");
            }
            Console.WriteLine("PASS CPU inference, odd width, bounds, corrupt library and blocked path");
        }finally{
            if(path!=null)IO.File.Delete(path);
            foreach(var d in new[]{dir,runtime,app,root})if(IO.Directory.Exists(d))IO.Directory.Delete(d);
        }
    }
#endif
    static void CacheCheck(){
        string root=System.IO.Path.Combine(System.IO.Path.GetTempPath(),"fdSnap-cache-"+Guid.NewGuid().ToString("N"));
        string app=System.IO.Path.Combine(root,"fdSnap"),runtime=System.IO.Path.Combine(app,"runtime");
        string dir=System.IO.Path.Combine(runtime,"models");
        string obstacle=System.IO.Path.Combine(root,"occupied");
        string path=null;
        try{
            using(var model=LocalLines.Cached(root)){
                if(model==null||!model.Metadata.ContainsKey("character"))throw new Exception("No cached model");
            }
            var files=System.IO.Directory.GetFiles(dir);
            if(files.Length!=1)throw new Exception("Unexpected model cache contents");
            path=files[0];
            using(var file=new System.IO.FileStream(path,System.IO.FileMode.Open,System.IO.FileAccess.ReadWrite)){
                int first=file.ReadByte();file.Position=0;file.WriteByte((byte)(first^1));
            }
            using(var bad=LocalLines.Cached(root)){
                if(bad!=null)throw new Exception("Corrupt cache was trusted");
            }
            using(var model=LocalLines.Load(root)){
                if(model==null||!model.Metadata.ContainsKey("character"))throw new Exception("Bad cache prevented recognition");
            }
            System.IO.File.WriteAllText(obstacle,"blocked");
            using(var model=LocalLines.Load(obstacle)){
                if(model==null||!model.Metadata.ContainsKey("character"))throw new Exception("No fallback on unwritable path");
            }
            Console.WriteLine("PASS cold, same-size corruption, blocked directory and embedded fallback");
        }finally{
            if(path!=null)System.IO.File.Delete(path);
            System.IO.File.Delete(obstacle);
            foreach(var d in new[]{dir,runtime,app,root})if(System.IO.Directory.Exists(d))System.IO.Directory.Delete(d);
        }
    }
#endif
    static void Compatibility(){
        // Exercise the real second pass with no Windows result. Neither an
        // empty native fallback nor a disabled model can satisfy this check.
        const int width=348,height=58;
        var pixels=new byte[width*height*4];
        using(var image=new Bitmap(width,height,PixelFormat.Format32bppArgb)){
            using(var g=Graphics.FromImage(image))
            using(var font=new Font("Unavailable OCR Fixture Family",21,FontStyle.Regular,GraphicsUnit.Pixel)){
                g.Clear(Color.White);
                g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                g.DrawString("Ticket 582473",font,Brushes.Black,12,10,StringFormat.GenericTypographic);
            }
            var rect=new Rectangle(0,0,width,height);
            var locked=image.LockBits(rect,ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            try{Marshal.Copy(locked.Scan0,pixels,0,pixels.Length);}
            finally{image.UnlockBits(locked);}
        }
        var rows=TextReader.Finish(pixels,width,height,null,1);
#if LOCAL_LINES
        var text=new StringBuilder();
        foreach(var row in rows)foreach(var token in row.words)text.Append(token.text);
        if(text.ToString().Replace(" ","")!="Ticket582473")throw new Exception("Local line inference unavailable");
        Console.WriteLine("PASS actual model, missing font substitution and absent OS recognition result");
        NumberCheck();
        CacheCheck();
#if LINE_KERNEL
        KernelCheck();
#endif
#else
        if(rows.Count!=0)throw new Exception("Unexpected text without either engine");
        using(var image=TextReader.Image(pixels,width,height,1)){
            var result=TextReader.Recognize(image);
            if(result==null||TextReader.Finish(pixels,width,height,result,1).Count==0)
                throw new Exception("System recognition unavailable");
        }
        Console.WriteLine("PASS system-only build and empty-result handling");
#endif
    }
    // Fixed multilingual and punctuation stress set. Count all non-spacing
    // characters including substitutions, insertions and deletions.
    static readonly string[][] Cases={
        new[]{"中文","春雨过后，远处的山清晰可见。","小窗口可随时移动，双击还原。","累计里程(公里)","编号 37，数量 208 台。"},
        new[]{"English","Select text and copy it.","Build 2026.08.17 (x64)","local.user+01@example.org","https://example.org/docs?a=1&b=2"},
        new[]{"Numbers","-73.985656  +40.748433","2025-11-09 12:34:56","0.003750  99.99%  1080.00","1024 × 768  72.5 °C"},
        new[]{"Symbols","a_b = foo(x[3]);","[OK]  #42  50%  A/B","C++  v1.2.3  {x:42}","3 < 5 && 7 > 2"},
        new[]{"Math","x + y = 15","(12 - 3) × 4 = 36","a² + b² = c²","3.14 ≤ x ≤ 6.28","α + β = γ"}
    };
    static readonly string[][] Extra={
        new[]{"Mixed","订单 ID 9042 已完成。","文件夹 (测试) 共有 256 个项目","同步成功，明天上午 9:30 再试。","距离 3.28 km，海拔 -12.5 m"},
        new[]{"Latin","Please check the source text.","Open settings with Alt + S","https://sample.net/a?v=13&k=0","Report_2024-12-08.csv"},
        new[]{"Values","-0.168374  124.700013","24.75%   3,240.80   10001","2026/03/17  07:08:09","192.168.12.101:8080"},
        new[]{"Code","if (n != 0) return n;","arr[2] = {15, 28};","a <= b || c >= d","value += 4 * (x - 1)"},
        new[]{"Algebra","f(x) = x² + 4x + 4","7 × 8 ÷ 2 = 28","2πr = 10π","Δt = t₂ - t₁","15.8 ≥ y > 0"}
    };
    static readonly string[][] Validation={
        new[]{"UI","今天下午有一场团队会议。","正在同步第 13 个文件，请稍候。","记录日期 2026 年 5 月 17 日","请核对发票金额和收件地址。"},
        new[]{"Text","Search messages by date or sender.","A quiet morning by the river.","Notes from the weekly review","Account settings and preferences"},
        new[]{"Readouts","-123.804573 +48.015927","17:42:59  2023-06-21","0.0000321   9.7809   78.3%","1600 × 1200   2.75 GB"},
        new[]{"Operators","2 + 7 = 9","u² + v² = 25","(15 + 6) ÷ 3 = 7","0.25 < t < 3.60"},
        new[]{"Technical","const id = list[15];","user@example.com","docs/notes-2024.txt","SKU: XQ-4857 (rev.3)"}
    };
    static readonly string[][] Confusables={
        new[]{"Codes","0O0o1IlL","I1l0oO","O0o-1Il-0l1","100101001","loOlI10","Model01","login01","IO0-OL1"},
        new[]{"Marks","ID O01l-10oI","hello001","00101.001","© 2026","® 2025","mail@foo.io","0 O o 1 I l","© ® @ 0 O"}
    };
    static readonly string[][] MixedIds={
        new[]{"MixedID","设备 O0l-I1o","编号 IOl-101","型号 A0I-L01","B0o1 已完成","第 101 条记录","Code Il1-O0o","OIL-001","0.00101"}
    };
    static bool strict;
    static void Negative(){
#if LOCAL_LINES
        const int w=177,h=49;
        var bytes=new byte[w*h*4];
        var rng=new Random(49275);
        for(int trial=0;trial<5;trial++){
            for(int i=0;i<w*h;i++){
                byte shade=(byte)(trial==0?255:trial==1?0:trial==2?114+rng.Next(12):
                    trial==3?(i/w==26?0:255):rng.Next(256));
                bytes[4*i]=bytes[4*i+1]=bytes[4*i+2]=shade;
                bytes[4*i+3]=255;
            }
            if(MathReader.Read(bytes,w,h)!=null)throw new Exception("spurious formula "+trial);
            if(trial<3){
                using(var img=TextReader.Image(bytes,w,h,1)){
                    if(TextReader.Finish(bytes,w,h,TextReader.Recognize(img),1).Count!=0)
                        throw new Exception("hallucinated text on blank input");
                }
            }
        }
        if(MathReader.Read(new byte[8],128,128)!=null||MathReader.Read(bytes,2000,2000)!=null)
            throw new Exception("invalid formula dimensions");
        Console.WriteLine("PASS blank, low-contrast noise, line, random noise and malformed formulas");
#else
        throw new Exception("Strict checks require the bundled line reader");
#endif
    }
    // A new seed on each run. Inputs are synthetic and generated at run time.
    static string[][] Unseen(int seed){
        var random=new Random(seed);
        var coords=new string[9];coords[0]="Random decimals";
        for(int i=1;i<coords.Length;i++)
            coords[i]=String.Format(System.Globalization.CultureInfo.InvariantCulture,
                "{0}.{1:D6} {2}.{3:D6}",random.Next(-170,170),random.Next(1000000),
                random.Next(-85,85),random.Next(1000000));
        return new[]{coords};
    }
    static void Coverage(string[][] groups,bool diverse=false,bool degraded=false){
        bool extra=groups!=Cases;
        var sizes=diverse?new[]{13,15,19,24}:groups==Confusables?new[]{12,16,18,22}:groups==Validation?new[]{14,18,20}:extra?new[]{13,18,24}:new[]{12,16,21};
        int total=0,errors=0,exact=0,count=0,regressions=0;
        foreach(var group in groups){
            int units=0,edits=0;
            foreach(int px in sizes){
                const int w=610;
                int h=(group.Length-1)*36+14;
                bool dark=diverse?(px==15||px==24):px==16||px==18;
                var data=new byte[w*h*4];
                using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                    using(var g=Graphics.FromImage(bmp))
                    using(var font=new Font(diverse?(px==13?"Consolas":px==15?"Calibri":px==19?"Times New Roman":"Microsoft YaHei UI"):
                              extra?(px==18?"Arial":"Segoe UI"):"Microsoft YaHei UI",px,FontStyle.Regular,GraphicsUnit.Pixel)){
                        g.Clear(dark?Color.FromArgb(31,33,38):Color.White);
                        g.TextRenderingHint=(diverse?px==13:px==12)?System.Drawing.Text.TextRenderingHint.ClearTypeGridFit:
                            System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                        for(int i=1;i<group.Length;i++)
                            g.DrawString(group[i],font,dark?Brushes.White:Brushes.Black,12,8+36*(i-1),StringFormat.GenericTypographic);
                    }
                    var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                    Marshal.Copy(bits.Scan0,data,0,data.Length);bmp.UnlockBits(bits);
                }
                if(degraded){
                    // Reproduce display resampling and subdued ink, independently
                    // of the application's own preprocessor.
                    using(var temp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                        using(var g=Graphics.FromImage(temp)){
                            g.Clear(Color.FromArgb(126,126,126));
                            g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                            using(var original=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                                var src=original.LockBits(new Rectangle(0,0,w,h),ImageLockMode.WriteOnly,PixelFormat.Format32bppArgb);
                                Marshal.Copy(data,0,src.Scan0,data.Length);original.UnlockBits(src);
                                g.DrawImage(original,.4f,.25f,w*.83f,h);
                            }
                        }
                        var output=temp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                        Marshal.Copy(output.Scan0,data,0,data.Length);temp.UnlockBits(output);
                    }
                    for(int i=0;i<data.Length;i++)if(i%4!=3)data[i]=(byte)(80+data[i]*3/8);
                }
                int scale=TextReader.SampleScale(data,w,h);
                using(var img=TextReader.Image(data,w,h,scale)){
                    var native=TextReader.Recognize(img);
                    var first=new string[group.Length-1];
                    if(native!=null)foreach(var row in TextReader.Rows(native,scale,w,h))foreach(var t in row.words)
                        first[Math.Min(first.Length-1,(t.y+t.b)/72)]+=t.text;
                    var rows=TextReader.Finish(data,w,h,native,scale);
                    var lines=new string[group.Length-1];
                    foreach(var row in rows)foreach(var token in row.words){
                        if(token.x<0||token.y<0||token.r>w||token.b>h||token.x>=token.r||token.b<=token.y)
                            throw new Exception("Out of bounds");
                        lines[Math.Min(lines.Length-1,(token.y+token.b)/72)]+=token.text;
                    }
                    for(int i=0;i<lines.Length;i++){
                        string expected=group[i+1].Replace(" ",""),actual=(lines[i]??"").Replace(" ","");
                        if(expected!=actual&&(first[i]??"").Replace(" ","")==expected)regressions++;
                        units+=expected.Length;
                        edits+=Distance(expected,actual);
                        count++;if(expected==actual)exact++;
                        else Console.WriteLine("  {0}px {1} -> {2}",px,expected,actual);
                    }
                }
            }
            Console.WriteLine("{0} edits={1}/{2}",group[0],edits,units);
            total+=units;errors+=edits;
        }
        if(strict&&(errors*100>total||regressions!=0||count==0))Environment.ExitCode=1;
        Console.WriteLine("Correct lines damaged by refinement={0}",regressions);
        Console.WriteLine("Total edits={0}/{1}, 1-CER={2:P2}, exact lines={3}/{4}",errors,total,1-errors/(double)total,exact,count);
    }
    // Different notification content and fonts from the reproduction.
    // Deliberately omit the last two glyphs from the system baseline.
    static void InterruptedRows(){
#if LOCAL_LINES
        const int w=416,h=82;
        foreach(int size in new[]{14,16}){
            var image=new byte[w*h*4];
            string title="文件传输完成",message="Cloud Drive: 您的文件已保存";
            using(var pic=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                using(var g=Graphics.FromImage(pic))
                using(var font=new Font("Microsoft YaHei UI",size,GraphicsUnit.Pixel)){
                    g.Clear(Color.FromArgb(239,239,241));
                    g.FillRectangle(Brushes.RoyalBlue,9,11,51,51);
                    g.FillRectangle(Brushes.White,19,22,31,20);
                    g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.ClearTypeGridFit;
                    g.DrawString(title,font,Brushes.Black,72,9,StringFormat.GenericTypographic);
                    using(var brush=new SolidBrush(Color.FromArgb(141,141,148)))
                        g.DrawString(message,font,brush,72,38,StringFormat.GenericTypographic);
                    using(var wash=new SolidBrush(Color.FromArgb(78,77,107,146))){
                        g.FillRectangle(wash,72,40,55,size+4);
                        g.FillRectangle(wash,149,40,35,size+4);
                    }
                }
                var bits=pic.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                Marshal.Copy(bits.Scan0,image,0,image.Length);pic.UnlockBits(bits);
            }
            var titleRow=new Row();var body=new Row();
            titleRow.Add(new Token(72,12,72+size*6,13+size,"文件传输完或"));
            body.Add(new Token(72,41,72+size*5,42+size,"Cloud Drive:"));
            body.Add(new Token(75+size*5,41,73+size*10,42+size,"您的文件已"));
            var rows=LocalLines.Read(image,w,h,new List<Row>{titleRow,body});
            var value=new StringBuilder();
            foreach(var row in rows)foreach(var part in row.words)value.Append(part.text);
            if(value.ToString().Replace(" ","")!=(title+message).Replace(" ",""))
                throw new Exception("two baselines "+size+" "+value);
        }
        // A real underscore and a normal space must stay distinct even
        // if a separator lower down crosses the centres of both gaps.
        var raster=new byte[120*24*4];
        var tall=new Row();
        tall.Add(new Token(6,6,32,32,"查"));
        tall.Add(new Token(35,6,61,32,"看"));
        tall.Add(new Token(67,21,73,31,"，"));
        tall.Add(new Token(82,10,116,30,"42"));
        if(LocalLines.BaselineHint(tall)!=tall)throw new Exception("tall glyphs trimmed beside punctuation");
        var tile=new Row();
        tile.Add(new Token(6,6,40,40,"0"));
        tile.Add(new Token(46,8,78,21,"Test"));
        tile.Add(new Token(83,8,111,21,"123"));
        var hint=LocalLines.BaselineHint(tile);
        if(hint.x!=46||hint.words.Count!=2||tile.words.Count!=3)throw new Exception("icon baseline");
        var fragments=new Row();
        fragments.Add(new Token(4,3,28,14,"file"));
        fragments.Add(new Token(36,3,52,14,"42"));
        fragments.Add(new Token(60,3,100,14,"items"));
        for(int y=0;y<24;y++)for(int x=0;x<120;x++){
            if(y==16&&x>=28&&x<36||y==18){
                int i=4*(y*120+x);
                raster[i]=raster[i+1]=raster[i+2]=255;
            }
        }
        var withStroke=LocalLines.DetachedMarks(fragments,raster,120,0);
        if(withStroke.words.Count!=4||withStroke.words[1].text!="_"||
            withStroke.words[1].x!=28||withStroke.words[1].r!=36)
            throw new Exception("detached stroke or false separator");
        Console.WriteLine("PASS mixed text, overlapping icon, partial tint, missing suffix and detached strokes");
#endif
    }
    // Place actual ink against each side and corner. No outside pixels.
    static void Borders(bool divided,int size){
#if LOCAL_LINES
        string[] names=divided?new[]{"今天星期六","612.087","Test328","左侧菜单","图像编辑","Sunset","正在录制","975.62"}:new[]{"位置检查","274.56","File2026","第八行","窗口内容","Desk007","任务结束","528.73"};
        int[] xs={0,1,2,0,2,0,1,2},ys={0,0,0,1,1,2,2,2};
        int checks=0;
        foreach(int w in (divided?new[]{1003,1920}:new[]{702,1601}))
        foreach(int margin in (divided?new[]{0,1,4}:new[]{0,2,12})){
            int h=divided?(w==1003?511:1080):(w==702?311:804);
            bool dark=margin==(divided?1:2);
            byte paper=(byte)(dark?29:255);
            var image=new byte[w*h*4];
            for(int i=0;i<w*h;i++)image[4*i]=image[4*i+1]=image[4*i+2]=paper;
            if(divided)for(int y=0;y<h;y++)for(int x=w/4;x<w/4+4;x++){
                int p=(y*w+x)*4;
                image[p]=image[p+1]=image[p+2]=(byte)(255-paper);
            }
            Rectangle[] boxes=new Rectangle[8];
            for(int i=0;i<names.Length;i++){
                using(var bmp=new Bitmap(220,46,PixelFormat.Format32bppArgb)){
                    using(var g=Graphics.FromImage(bmp))
                    using(var font=new Font("Microsoft YaHei UI",size,GraphicsUnit.Pixel)){
                        g.Clear(Color.FromArgb(paper,paper,paper));
                        g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                        g.DrawString(names[i],font,dark?Brushes.White:Brushes.Black,6,4,StringFormat.GenericTypographic);
                    }
                    int x=220,y=46,r=0,b=0;
                    for(int j=0;j<46;j++)for(int k=0;k<220;k++){
                        if(bmp.GetPixel(k,j).R==paper)continue;
                        x=Math.Min(x,k);r=Math.Max(r,k+1);y=Math.Min(y,j);b=Math.Max(b,j+1);
                    }
                    int dx=xs[i]==0?margin:xs[i]==1?w/2-(r-x)/2:w-margin-(r-x);
                    int dy=ys[i]==0?margin:ys[i]==1?h/2-(b-y)/2:h-margin-(b-y);
                    boxes[i]=new Rectangle(dx,dy,r-x,b-y);
                    for(int j=y;j<b;j++)for(int k=x;k<r;k++){
                        int p=4*((dy+j-y)*w+dx+k-x);
                        image[p]=image[p+1]=image[p+2]=bmp.GetPixel(k,j).R;
                    }
                }
            }
            bool large=w*h>TextReader.LinePixelLimit;
            int scale=large?1:TextReader.SampleScale(image,w,h);
            using(var stream=new IO.BinaryReader(new IO.MemoryStream(image)))
            using(var bitmap=TextReader.Image(large?null:image,w,h,scale,large?stream:null)){
                var result=TextReader.Recognize(bitmap);
                foreach(bool omit in new[]{false,true}){
                    var rows=TextReader.Finish(large?null:image,w,h,omit?null:result,scale,large?bitmap:null);

                    for(int i=0;i<8;i++){
                        var box=boxes[i];
                        var list=new List<Token>();
                        foreach(var line in rows)foreach(var token in line.words)
                            if(box.Contains((token.x+token.r)/2,(token.y+token.b)/2))list.Add(token);
                        list.Sort((a,b)=>a.x.CompareTo(b.x));
                        var text=String.Concat(list.ConvertAll(t=>t.text));
                        if(text!=names[i]||Math.Abs(list[0].x-box.Left)>2||Math.Abs(list[list.Count-1].r-box.Right)>2||
                           list.Exists(t=>t.x<0||t.y<0||t.b>h||t.r>w))
                            throw new Exception(String.Format("Edge text w={0} margin={1} skip={2} pos={3}: {4}",w,margin,omit,i,text));
                        checks++;
                    }
                }
            }
        }
        Console.WriteLine("PASS {0} edge strings including missing first pass, divider={1}, size={2}",checks,divided,size);
#endif
    }
    static void Desktop(){
#if LOCAL_LINES
        const int w=1920,h=1080;
        var pixels=new byte[w*h*4];
        using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
            using(var g=Graphics.FromImage(bmp))
            using(var font=new Font("Segoe UI",16,FontStyle.Regular,GraphicsUnit.Pixel)){
                g.Clear(Color.White);
                g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                g.DrawString("125.370816",font,Brushes.Black,1560,972,StringFormat.GenericTypographic);
            }
            var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            Marshal.Copy(bits.Scan0,pixels,0,pixels.Length);bmp.UnlockBits(bits);
        }
        using(var input=new System.IO.BinaryReader(new System.IO.MemoryStream(pixels)))
        using(var img=TextReader.Image(null,w,h,1,input)){
            var rows=TextReader.Finish(null,w,h,TextReader.Recognize(img),1,img);
            foreach(var row in rows)foreach(var token in row.words)
                if(token.text=="125.370816"&&token.x>=1558&&token.r<1660&&token.y>=971&&token.b<997){
                    Console.WriteLine("PASS streamed desktop and source-relative coordinates");return;
                }
            throw new Exception("desktop field or origin");
        }
#endif
    }
    static void Formula(){
#if LOCAL_LINES
        var expected=new[]{@"\frac{a+b}{c}",@"\frac{12}{34}",@"x^{2}+y",@"x_{1}+2",
            @"\sqrt{x+1}",@"\frac{1}{\frac{2}{3}}",@"x-1=2",@"\frac{x^{2}}{4}",@"\sqrt{\frac{1}{2}}","M+W"};
        for(int k=0;k<expected.Length;k++){
            const int w=228,h=172;
            var pixels=new byte[4*w*h];
            using(var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                using(var g=Graphics.FromImage(bmp))
                using(var large=new Font("Arial",32,FontStyle.Regular,GraphicsUnit.Pixel))
                using(var small=new Font("Arial",19,FontStyle.Regular,GraphicsUnit.Pixel))
                using(var fmt=StringFormat.GenericTypographic){
                    g.Clear(k%2==0?Color.White:Color.FromArgb(32,34,39));
                    var ink=k%2==0?Brushes.Black:Brushes.White;
                    g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                    Action<string,int,int> put=(t,x,y)=>g.DrawString(t,large,ink,x,y,fmt);
                    if(k==0||k==1||k==7){
                        if(k==7){put("x",85,19);g.DrawString("2",small,ink,105,10,fmt);}
                        else put(k==0?"a + b":"12",k==0?51:75,16);
                        g.FillRectangle(ink,42,61,110,2);
                        put(k==0?"c":k==1?"34":"4",k==1?77:84,68);
                    }else if(k==2||k==3){
                        put("x",12,35);
                        g.DrawString(k==2?"2":"1",small,ink,32,k==2?23:54,fmt);
                        put(k==2?"+ y":"+ 2",53,35);
                    }else if(k==4||k==8){
                        int bottom=k==4?75:126;
                        using(var pen=new Pen(ink,2)){
                            g.DrawLines(pen,new[]{new Point(12,60),new Point(20,56),new Point(32,bottom),
                                new Point(49,18),new Point(165,18)});
                        }
                        if(k==4)put("x + 1",60,28);
                        else{put("1",87,26);g.FillRectangle(ink,65,70,80,2);put("2",87,75);}
                    }else if(k==5){
                        put("1",82,5);g.FillRectangle(ink,29,47,130,2);put("2",82,55);
                        g.FillRectangle(ink,50,98,88,2);put("3",82,104);
                    }else put(k==9?"M + W":"x - 1 = 2",12,40);
                }
                var bits=bmp.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                Marshal.Copy(bits.Scan0,pixels,0,pixels.Length);bmp.UnlockBits(bits);
            }
            string result=MathReader.Read(pixels,w,h);
            Console.WriteLine("{0} {1} -> {2}",result==expected[k]?"PASS":"FAIL",expected[k],result);
            if(result!=expected[k])Environment.ExitCode=1;
        }
#endif
    }
    // New values and typography for each invocation. Exact LaTeX strings,
    // including the denominator and both sets of braces, are required.
    static void UnseenMath(int seed){
#if LOCAL_LINES
        const int w=216,h=154;
        int correct=0;
        var random=new Random(seed);
        var seen=new HashSet<int>();
        for(int i=0;i<18;i++){
            int key;
            do{key=random.Next(9900);}while(!seen.Add(key));
            string top=(key/99).ToString(),bottom=(key%99+1).ToString();
            string expected=@"\frac{"+top+"}{"+bottom+"}";
            int size=random.Next(25,41);
            var pixels=new byte[w*h*4];
            using(var image=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                using(var g=Graphics.FromImage(image))
                using(var font=new Font(new[]{"Cambria","Georgia","Times New Roman","Segoe UI","Arial","Calibri"}[i%6],
                    size,FontStyle.Regular,GraphicsUnit.Pixel))
                using(var fmt=new StringFormat(StringFormat.GenericTypographic)){
                    bool dark=(i/3)%2==0;
                    g.Clear(dark?Color.FromArgb(41,41,42):Color.White);
                    var brush=dark?Brushes.White:Brushes.Black;
                    g.TextRenderingHint=i%3==0?System.Drawing.Text.TextRenderingHint.ClearTypeGridFit:
                        System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                    fmt.Alignment=StringAlignment.Center;
                    g.DrawString(top,font,brush,108,13,fmt);
                    g.FillRectangle(brush,49,69,118,random.Next(1,4));
                    g.DrawString(bottom,font,brush,108,84,fmt);
                }
                var bits=image.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                Marshal.Copy(bits.Scan0,pixels,0,pixels.Length);image.UnlockBits(bits);
            }
            string actual=MathReader.Read(pixels,w,h);
            if(actual==expected)correct++;
            else Console.WriteLine("Fraction #{0}, {1}px expected={2} got={3}",i,size,expected,actual??"<empty>");
        }
        Console.WriteLine("Fractions seed={0} exact={1}/18",seed,correct);
        if(correct!=18)Environment.ExitCode=1;
#else
        Environment.ExitCode=1;
#endif
    }
    static void Main(string[] args){
        if(args.Length==1&&args[0]=="--compatibility"){
            try{Compatibility();}catch(Exception ex){Console.WriteLine("FAIL "+ex.Message);Environment.ExitCode=1;}
            return;
        }
        if(args.Length==2&&args[0]=="--new-math"){
            int seed=Int32.Parse(args[1]);
            UnseenMath(seed<0?Environment.TickCount&Int32.MaxValue:seed);return;
        }
        if(args.Length==1&&args[0]=="--strict"){
            strict=true;
            try{
                Negative();CheckLayout();SmallFields();CheckFields();Formula();Desktop();InterruptedRows();
                Borders(false,18);Borders(true,16);Borders(true,17);
                // Replay two formerly failing sets. These are regressions,
                // separate from randomly generated fractions on -NewMath.
                UnseenMath(271841125);UnseenMath(1092173174);
            }
            catch(Exception ex){Console.WriteLine("FAIL "+ex.Message);Environment.ExitCode=1;return;}
            Coverage(Cases);Coverage(Extra);Coverage(Validation);
            Coverage(Confusables);Coverage(Confusables,true);Coverage(MixedIds);Coverage(MixedIds,true);
            int seed=Environment.TickCount&Int32.MaxValue;
            Console.WriteLine("Random decimal seed {0}",seed);
            Coverage(Unseen(seed));
            return;
        }
        if(args.Length==1&&args[0]=="--stress"){
            strict=true;Coverage(Validation,false,true);Coverage(Confusables,false,true);
            return;
        }
        if(args.Length==1&&args[0]=="--math"){Formula();return;}
        if(args.Length==1&&args[0]=="--confusables"){Coverage(Confusables);Coverage(Confusables,true);return;}
        if(args.Length==1&&args[0]=="--coverage"){
            Coverage(Cases);Coverage(Extra);Coverage(Validation);return;
        }
        try{CheckLayout();SmallFields();CheckFields();Formula();}catch(Exception ex){Console.WriteLine("FAIL "+ex.Message);Environment.Exit(1);}
        if(args.Length==1&&args[0]=="--samples"){
            try{Desktop();}catch(Exception ex){Console.WriteLine("FAIL "+ex.Message);Environment.Exit(1);}
            foreach(int size in new[]{13,17})foreach(bool cols in new[]{false,true})
                for(int scale=1;scale<=2;scale++)Sample(size,cols,scale);
        }
    }
}
