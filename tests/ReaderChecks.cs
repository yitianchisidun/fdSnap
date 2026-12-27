using System;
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
    static void Main(string[] args){
        CheckLayout();
        if(args.Length==1&&args[0]=="--samples")
            foreach(int size in new[]{13,17})foreach(bool cols in new[]{false,true})
                for(int scale=1;scale<=2;scale++)Sample(size,cols,scale);
    }
}
