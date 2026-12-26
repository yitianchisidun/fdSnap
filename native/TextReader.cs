using System;
using System.IO;
using System.Text;
using System.Runtime.InteropServices.WindowsRuntime;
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
    static OcrResult Recognize(SoftwareBitmap image){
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
                while(op.Status==Windows.Foundation.AsyncStatus.Started)System.Threading.Thread.Sleep(8);
                var result=op.GetResults();
                double score=Score(result,Group(engines[i].LanguageTag));
                if(best==null||best.Lines.Count==0||score>top+Math.Max(.5,Math.Abs(top)*.06)){
                    best=result;top=score;
                }
            }catch(Exception){continue;}
        }
        return best;
    }
    static int Main() {
        try {
            using (var input = new BinaryReader(Console.OpenStandardInput()))
            using (var output = new BinaryWriter(Console.OpenStandardOutput(), Encoding.Unicode)) {
                int w=input.ReadInt32(), h=input.ReadInt32();
                if(w<1||h<1||w>OcrEngine.MaxImageDimension||h>OcrEngine.MaxImageDimension||w*(long)h>24000000) return 2;
                byte[] pixels=input.ReadBytes(checked(w*h*4));
                if(pixels.Length!=w*h*4)return 4;
                using(var writer=new Windows.Storage.Streams.DataWriter()){
                writer.WriteBytes(pixels);
                using(var image=SoftwareBitmap.CreateCopyFromBuffer(writer.DetachBuffer(),BitmapPixelFormat.Bgra8,w,h,BitmapAlphaMode.Ignore)){
                    var result=Recognize(image);if(result==null)return 3;
                    int row=0;
                    foreach(var line in result.Lines) {
                        foreach(var word in line.Words){
                            var b=word.BoundingRect;
                            if(word.Text.Length==0 || word.Text.Length>256)continue;
                            output.Write((int)b.X);output.Write((int)b.Y);
                            output.Write((int)Math.Ceiling(b.Width));output.Write((int)Math.Ceiling(b.Height));
                            output.Write(row);output.Write(word.Text.Length);
                            output.Write(Encoding.Unicode.GetBytes(word.Text));
                        }
                        row++;
                    }
                }
            }
            }
            return 0;
        } catch(Exception){return 5;}
    }
}
