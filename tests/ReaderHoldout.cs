// Generate synthetic holdouts after building the reader. Only pixel bytes
// cross the process boundary. Score the same page against both workers.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;
using Media=System.Windows.Media;

internal static class ReaderHoldout {
    const int Pitch=40;
    static int W=690,H=246;
    static readonly string[] engines={"GDI","WPF","GDI+"};
    static readonly string[] kinds={"Prose","Values","Codes","Technical","Signs","Mixed"};
    static readonly HashSet<string> corpus=new HashSet<string>();
    static string Pick(Random r,string list){var a=list.Split('|');return a[r.Next(a.Length)];}
    static string RandomChars(Random r,string set,int len){
        var a=new char[len];
        for(int i=0;i<len;i++)a[i]=set[r.Next(set.Length)];
        return new string(a);
    }
    static string Phrase(Random r,int kind){
        const string digits="0123456789",letters="abcdefghijklmnopqrstuvwxyz";
        string name=RandomChars(r,letters,r.Next(4,9));
        string suffix=RandomChars(r,digits,3);
        string code=RandomChars(r,"O0oI1l",3)+"-"+RandomChars(r,"YkBjQHSTUZ98730oIl",5);
        switch(kind){
        case 0:return Pick(r,"沿线|上游|城区|港区|南侧|基地|入口|桥下|露台|北侧")+
            Pick(r,"设备|水位|流量|记录|图像|任务|通道|线路|风速")+
            Pick(r,"已完成校验|正在刷新|需要确认|暂无变化|等待同步|已经恢复|已归档");
        case 1:return r.Next(-179,180)+"."+RandomChars(r,digits,6)+" "+r.Next(-89,90)+"."+RandomChars(r,digits,6);
        case 2:return code;
        case 3:
            switch(r.Next(3)){
            case 0:return "https://"+name+".org/"+suffix+"?k="+r.Next(30);
            case 1:return name+"_"+suffix+"@"+RandomChars(r,letters,5)+".net";
            default:return "if ("+name+"["+r.Next(20)+"] >= "+suffix+") return;";
            }
        case 4:return Pick(r,"© |® |α + β = |x² ≤ |ΔT = |±")+suffix+Pick(r," ms| km|%| °C| (Hz)");
        default:return Pick(r,"表格|位置|距离|文件|批次|设备|单号|节点|航点")+" "+name+" "+code;
        }
    }
    // New document families, vocabularies and fonts. Do not reuse Phrase or
    // make the expected text available to the recognition process.
    static readonly string[] domains={"receipt","log","laboratory"};
    static readonly string[] faces={"Georgia|Times New Roman","Consolas|Lucida Console","Cambria|Trebuchet MS"};
    static string DocumentLine(Random r,int round,int kind){
        string num=RandomChars(r,"0123456789",4);
        string id=RandomChars(r,"ABOQIlot01952",7);
        string cents=r.Next(100).ToString("00");
        if(round==0){
            switch(kind){
            case 0:return Pick(r,"折扣后应付|收银员已核实|本次消费积分|会员卡余额")+r.Next(10,990)+"元";
            case 1:return "CNY "+r.Next(1,90)+","+num.Substring(1)+"."+cents;
            case 2:return "INV/"+num+"/"+id;
            case 3:return "2025-"+r.Next(1,13).ToString("00")+"-"+r.Next(1,29).ToString("00")+"  "+r.Next(10,22)+":"+r.Next(60).ToString("00");
            case 4:return r.Next(2,19)+" × "+num+"."+cents+"  (含税)";
            default:return "凭证 "+id+" 尾号 "+num;
            }
        }
        if(round==1){
            switch(kind){
            case 0:return Pick(r,"队列超时，重试|存档完成，共|丢失连接，等待|同步失败，跳过")+r.Next(1,999)+"次";
            case 1:return r.Next(10,224)+"."+r.Next(256)+"."+r.Next(256)+"."+r.Next(1,255)+":"+num;
            case 2:return "job_"+id+"."+num;
            case 3:return "/var/cache/"+RandomChars(r,"abcdefghijklmnopqrstuvwxyz",5)+"/"+num+".log";
            case 4:return "retry="+r.Next(1,30)+"; t<"+num+"ms";
            default:return "[WARN] "+id+" 被拒绝";
            }
        }
        switch(kind){
        case 0:return Pick(r,"反应持续时间|样本冷藏时间为|重复测量间隔|载荷保持时间")+num+Pick(r," 分钟| 秒| 小时");
        case 1:return "-"+num[0]+"."+num.Substring(1)+"E-"+r.Next(1,10).ToString("00");
        case 2:return "Lot "+id+"-"+num;
        case 3:return "pH("+r.Next(1,99)+") = "+r.Next(2,11)+"."+cents;
        case 4:return "R = "+num+" ± "+r.Next(1,21)+" kΩ";
        default:return "试样 "+id+" 质量 "+num+" g";
        }
    }
    // Do not add these fonts to the reader's template list or use this
    // batch for tuning. A changed reader needs another independent suite.
    static readonly string[] extraFaces={"Candara|Corbel","Constantia|Palatino Linotype","Bahnschrift|Century Gothic"};
    static string ExtraLine(Random r,int round,int kind){
        string n=RandomChars(r,"0123456789",4);
        string id=RandomChars(r,"oIO1l0CD79R",8);
        string clock=r.Next(10,24)+":"+r.Next(60).ToString("00");
        switch(kind){
        case 0:return Pick(r,"行程提前至|闸口开放时间|轮渡出发时间|下班车预计到达")+clock;
        case 1:return (round==0?"+":"-")+r.Next(10,90)+"."+n+RandomChars(r,"0123456789",2);
        case 2:return Pick(r,"Q/|B/|a/")+id.Substring(0,4)+"."+id.Substring(4);
        case 3:return Pick(r,"build|stage|deploy")+" --id="+n+"_"+r.Next(99);
        case 4:return Pick(r,"U ≤ |V ≥ |p ≈ ")+n[0]+"."+n.Substring(1)+" "+Pick(r,"μV|mA|hPa");
        default:return Pick(r,"提单|船名|航班|货柜")+" "+id+" / "+n;
        }
    }
    static string NumericLine(Random random,int kind){
        string digits=RandomChars(random,"0123456789",8);
        switch(kind){
        case 0:return digits;
        case 1:return digits.Insert(3,".");
        case 2:return "-"+digits.Insert(2,".");
        case 3:return digits.Insert(5,".")+" "+RandomChars(random,"0123456789",6).Insert(1,".");
        case 4:return "00"+digits.Insert(6,".");
        default:return digits.Insert(2,":").Insert(5,":").Insert(8,".");
        }
    }
    static byte[] Paint(int engine,string[] lines,string face,int px,int shade,int fg){
        byte[] bytes=new byte[W*H*4];
        if(engine==1){
            var visual=new Media.DrawingVisual();
            var type=new Media.Typeface(face);
            Media.TextOptions.SetTextRenderingMode(visual,Media.TextRenderingMode.Grayscale);
            using(var dc=visual.RenderOpen()){
                dc.DrawRectangle(Brush(shade),null,new System.Windows.Rect(0,0,W,H));
                for(int i=0;i<lines.Length;i++){
                    var text=new Media.FormattedText(lines[i],CultureInfo.GetCultureInfo("zh-CN"),
                        System.Windows.FlowDirection.LeftToRight,type,px,Brush(fg),1);
                    if(text.Width>W-36)throw new Exception("clipped test string");
                    dc.DrawText(text,new System.Windows.Point(15.35,8+i*Pitch+.35));
                }
            }
            var image=new Media.Imaging.RenderTargetBitmap(W,H,96,96,Media.PixelFormats.Pbgra32);
            image.Render(visual);image.CopyPixels(bytes,W*4,0);
        }else using(var bmp=new Bitmap(W,H,PixelFormat.Format32bppArgb)){
            var paper=Color.FromArgb(shade,shade,shade);
            var ink=Color.FromArgb(fg,fg,fg);
            using(var g=Graphics.FromImage(bmp))
            using(var font=new Font(face,px,FontStyle.Regular,GraphicsUnit.Pixel))
            using(var brush=new SolidBrush(ink)){
                g.Clear(paper);
                g.TextRenderingHint=engine==0?System.Drawing.Text.TextRenderingHint.ClearTypeGridFit:
                    System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
                for(int i=0;i<lines.Length;i++){
                    if(g.MeasureString(lines[i],font).Width>W-36)throw new Exception("clipped test string");
                    if(engine==0)TextRenderer.DrawText(g,lines[i],font,new Point(15,8+i*Pitch),ink,paper,
                        TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding|TextFormatFlags.SingleLine);
                    else g.DrawString(lines[i],font,brush,15,8+i*Pitch,StringFormat.GenericTypographic);
                }
            }
            var scan=bmp.LockBits(new Rectangle(0,0,W,H),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            Marshal.Copy(scan.Scan0,bytes,0,bytes.Length);bmp.UnlockBits(scan);
        }
        return bytes;
    }
    static Media.Brush Brush(int gray){
        byte c=(byte)gray;
        return new Media.SolidColorBrush(Media.Color.FromRgb(c,c,c));
    }
    static int Distance(string a,string b){
        int[] d=new int[b.Length+1];
        for(int j=0;j<=b.Length;j++)d[j]=j;
        for(int i=1;i<=a.Length;i++){
            int old=d[0];d[0]=i;
            for(int j=1;j<=b.Length;j++){
                int tmp=d[j];d[j]=Math.Min(Math.Min(d[j-1]+1,d[j]+1),old+(a[i-1]==b[j-1]?0:1));old=tmp;
            }
        }
        return d[b.Length];
    }
    sealed class Score{
        public int edits,units,exact,lines,missing;
        public void Add(string orig,string actual){
            string a=orig.Replace(" ",""),b=actual.Replace(" ","");
            edits+=Distance(a,b);units+=a.Length;lines++;
            if(a==b)exact++;
            if(b.Length==0)missing++;
        }
        public bool Pass(){return units>0&&edits*100<=units&&missing==0;}
        public override string ToString(){
            return String.Format("edits={0}/{1} 1-CER={2:P2} exact={3}/{4} missing={5}",
                edits,units,1-edits/(double)units,exact,lines,missing);
        }
    }
    sealed class Trial {
        public readonly string file;
        public Score total=new Score();
        public Score[] type=new Score[kinds.Length],backend=new Score[3];
        public List<int> times=new List<int>();
        public long peak;
        public long cpuTicks;
        public int below50;
        public int disorder,won,lost;
        public Trial(string path){
            file=Path.GetFullPath(path);
            for(int i=0;i<type.Length;i++)type[i]=new Score();
            for(int i=0;i<backend.Length;i++)backend[i]=new Score();
        }
        public string[] Read(byte[] bytes){
            string[] rows=new string[kinds.Length];
            for(int i=0;i<rows.Length;i++)rows[i]="";
            var info=new ProcessStartInfo(file);
            info.CreateNoWindow=true;info.UseShellExecute=false;
            info.RedirectStandardInput=info.RedirectStandardOutput=true;
            int last=-1;
            bool reordered=false;
            var watch=Stopwatch.StartNew();
            using(var p=Process.Start(info)){
                var output=new MemoryStream();
                var read=p.StandardOutput.BaseStream.CopyToAsync(output);
                var write=System.Threading.Tasks.Task.Run(()=>{
                    using(var w=new BinaryWriter(p.StandardInput.BaseStream)){
                        w.Write(W);w.Write(H);w.Write(bytes);
                    }
                });
                long high=0;
                while(!p.WaitForExit(15)){
                    if(watch.ElapsedMilliseconds>=15000){p.Kill();throw new Exception("Worker timeout");}
                    try{p.Refresh();high=Math.Max(high,p.PeakWorkingSet64);}catch(InvalidOperationException){}
                }
                write.Wait();read.Wait();
                if(p.ExitCode!=0)throw new Exception("Reader exit "+p.ExitCode);
                times.Add((int)watch.ElapsedMilliseconds);
                peak=Math.Max(peak,high);
                if(high>0&&high<=50*1048576L)below50++;
                cpuTicks+=p.TotalProcessorTime.Ticks;
                output.Position=0;
                using(var r=new BinaryReader(output)){
                    while(output.Position<output.Length){
                        int x=r.ReadInt32(),y=r.ReadInt32(),w=r.ReadInt32(),h=r.ReadInt32();
                        int row=r.ReadInt32(),n=r.ReadInt32();
                        if(x<0||y<0||w<=0||h<=0||x+w>W||y+h>H||row<0||n<1||n>256)
                            throw new Exception("Invalid token");
                        int line=Math.Min(rows.Length-1,(y+h/2)/Pitch);
                        if(line<last)reordered=true;last=line;
                        var raw=r.ReadBytes(n*2);
                        if(raw.Length!=n*2)throw new Exception("Truncated token");
                        rows[line]+=Encoding.Unicode.GetString(raw);
                    }
                }
            }
            if(reordered)disorder++;
            return rows;
        }
        public void Report(string label){
            times.Sort();
            Console.WriteLine("{0} {1} reordered={2} recovered={3} lost={4} n={5} p50={6}ms p95={7}ms peak={8:F1}MiB",
                label,total,disorder,won,lost,times.Count,times[times.Count/2],
                times[(int)Math.Ceiling(times.Count*.95)-1],peak/1048576.0);
            Console.WriteLine("{0} CPU mean={1:F1}ms per process, <=50MiB={2}/{3}",label,
                TimeSpan.FromTicks(cpuTicks).TotalMilliseconds/times.Count,below50,times.Count);
            for(int j=0;j<backend.Length;j++)Console.WriteLine("{0} {1} {2}",label,engines[j],backend[j]);
            for(int j=0;j<type.Length;j++)Console.WriteLine("{0} {1} {2}",label,kinds[j],type[j]);
        }
    }
    [STAThread]
    static int Main(string[] args){
        CultureInfo.CurrentCulture=CultureInfo.InvariantCulture;
        var reader=new Trial(args[0]);var old=args.Length>2&&args[2]!="-"?new Trial(args[2]):null;
        bool repeat=Array.IndexOf(args,"repeat",3)>=0;
        bool cross=Array.IndexOf(args,"documents",3)>=0;
        bool numeric=Array.IndexOf(args,"numeric",3)>=0;
        bool extra=Array.IndexOf(args,"fresh",3)>=0;
        if(extra)Console.WriteLine("Uncalibrated typefaces and new templates");
        bool single=Array.IndexOf(args,"single",3)>=0;
        if(single){numeric=true;W=336;H=46;}
        if(numeric){
            if(cross)throw new ArgumentException("Use one suite at a time");
            string[] columns={"Digits","Decimal","Negative","Pairs","ZeroPrefix","Clock"};
            columns.CopyTo(kinds,0);
            Console.WriteLine("Numeric fields validation");
        }
        if(cross)Console.WriteLine("Cross-domain validation");
        int unstable=0;
        int seed=Int32.Parse(args[1]);
        bool pass=true;
        for(int round=0;round<3;round++){
            int key=unchecked(seed+104729*round);
            var random=new Random(key);
            if(cross)Console.WriteLine("Domain "+domains[round]);
            var score=new Score();
            for(int engine=0;engine<3;engine++)for(int page=0;page<3;page++){
                int px=13+page*4+random.Next(3);
                int bg=page==1?34:page==2?213:250,fg=page==1?240:page==2?91:18;
                var lines=new string[single?1:kinds.Length];
                int start=single?(round*9+engine*3+page)%kinds.Length:random.Next(lines.Length);
                for(int i=0;i<lines.Length;i++)
                    do{
                        int kind=(i+start)%kinds.Length;
                        lines[i]=extra?ExtraLine(random,round,kind):numeric?NumericLine(random,kind):cross?DocumentLine(random,round,kind):Phrase(random,kind);
                    }while(!corpus.Add(lines[i]));
                string face=Pick(random,extra?extraFaces[round]:cross?faces[round]:"Microsoft YaHei UI|Segoe UI|Arial|Calibri|Tahoma|Verdana");
                if(cross||extra){
                    using(var font=new Font(face,px,FontStyle.Regular,GraphicsUnit.Pixel))
                        if(!String.Equals(font.Name,face,StringComparison.OrdinalIgnoreCase))
                            throw new Exception("Missing font "+face);
                }
                var frame=Paint(engine,lines,face,px,bg,fg);
                string[] prior=null,now;
                if(old!=null&&(round+page+engine)%2==0)prior=old.Read(frame);
                now=reader.Read(frame);
                if(old!=null&&prior==null)prior=old.Read(frame);
                if(repeat){
                    var replay=reader.Read(frame);
                    for(int i=0;i<lines.Length;i++)if(replay[i]!=now[i])unstable++;
                }
                for(int i=0;i<lines.Length;i++){
                    int k=(i+start)%kinds.Length;
                    score.Add(lines[i],now[i]);
                    reader.total.Add(lines[i],now[i]);reader.type[k].Add(lines[i],now[i]);reader.backend[engine].Add(lines[i],now[i]);
                    if(old==null)continue;
                    old.total.Add(lines[i],prior[i]);old.type[k].Add(lines[i],prior[i]);old.backend[engine].Add(lines[i],prior[i]);
                    bool a=lines[i].Replace(" ","")==prior[i].Replace(" ","");
                    bool b=lines[i].Replace(" ","")==now[i].Replace(" ","");
                    if(a&&!b)reader.lost++;
                    if(!a&&b)reader.won++;
                }
            }
            Console.WriteLine("Round {0} seed={1} {2}",round+1,key,score);
            pass&=score.Pass();
        }
        reader.Report("current");if(old!=null)old.Report("base");
        foreach(var group in reader.type)pass&=group.Pass();
        foreach(var group in reader.backend)pass&=group.Pass();
        if(repeat)Console.WriteLine("Repeat drift {0}/{1} rows",unstable,reader.total.lines);
        return pass&&reader.lost==0&&reader.disorder==0&&unstable==0?0:1;
    }
}
