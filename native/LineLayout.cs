#if LOCAL_LINES
using System;
using System.Collections.Generic;
using System.Linq;
using Row=TextReader.Row;
using Token=TextReader.Token;

// Work in source coordinates. A single vertical projection for a whole
// desktop joins unrelated lines whenever an icon spans their baselines.
internal static partial class LocalLines {
    // A translucent selection wash can end in the middle of a word.
    // Detect repeated, differently tinted paper under the same baseline.
    // Restore contrast only for pixels sharing that tint.
    static void Untint(byte[] crop,int cw,byte[] input,int stride,Band line,int bg){
        if(line.Height>32||line.Width<24||bg<160)return;
        var hist=new int[256];
        int shade=0,baseAt=-1,other=-1,min=255;
        for(int y=line.y;y<line.b;y++)for(int x=line.x;x<line.r;x++){
            int i=y*stride+x,v=Gray(input,i);
            if(v==bg)baseAt=i*4;
            if(v<min)min=v;
            if(bg-v<16||bg-v>64)continue;
            if(++hist[v]>hist[shade]){shade=v;other=i*4;}
        }
        if(baseAt<0||other<0||hist[shade]*8<line.Height*line.Width||min>shade-24||min<bg-145)return;
        int tint=input[other]-input[other+2],paper=input[baseAt]-input[baseAt+2];
        bool mono=paper==0&&tint==0;
        if(mono){
            // Require flat secondary paper across a rectangular run.
            int flat=0;
            for(int y=line.y;y<line.b;y++){
                int run=0;
                for(int x=line.x;x<line.r;x++){
                    run=Gray(input,y*stride+x)==shade?run+1:0;
                    flat=Math.Max(flat,run);
                }
            }
            if(flat<line.Height)return;
        }else if(Math.Abs(tint-paper)<9)return;
        int pad=line.Padding;
        for(int y=line.y;y<line.b;y++)for(int x=line.x;x<line.r;x++){
            int p=4*(y*stride+x),k=(pad+y-line.y)*cw+x-line.x+pad;
            int chroma=input[p]-input[p+2];
            if(mono){
                if(crop[k]>shade)continue;
                int column=0;
                for(int j=line.y;j<line.b;j++)if(Gray(input,j*stride+x)==shade)column++;
                if(column<2)continue;
            }else if(Math.Abs(chroma-tint)>=Math.Abs(chroma-paper))continue;
            crop[k]=(byte)Math.Min(255,Math.Max(0,bg+(crop[k]-shade)*(bg-min)/(shade-min)));
        }
    }
    // In an ASCII key/value expression use ASCII syntax. Do not change
    // content inside string literals or invent missing punctuation.
    static string CodePunctuation(string value,Band line){
        int colon=value.IndexOf('：');
        if(colon>0&&LatinDigit(value[colon-1])&&line.old.Exists(t=>t.text.Contains(":"))&&
            !line.old.Exists(t=>t.text.Contains("：")))value=value.Remove(colon,1).Insert(colon,":");
        if(value.Length<5||value[0]!='"'||value.IndexOf('"',1)<2)return value;
        int end=value.IndexOf('"',1);
        if(end+1>=value.Length||(value[end+1]!=':'&&value[end+1]!='：'))return value;
        for(int j=1;j<end;j++)if(value[j]>127)return value;
        bool quoted=false;
        var chars=value.ToCharArray();
        for(int j=0;j<chars.Length;j++){
            if(chars[j]=='\\'){j++;continue;}
            if(chars[j]=='"')quoted=!quoted;
            if(!quoted&&(chars[j]=='，'||chars[j]=='：'))chars[j]=(char)(chars[j]-0xfee0);
        }
        return new string(chars);
    }
    // Repeated ink is stronger evidence than spelling. Only use a
    // well-formed group layout to locate ambiguity. Require a matching
    // first pass or matching ink in the same layout before replacing.
    static string CheckIdentifier(byte[] data,int stride,Band b,string text,List<Band> peers){
        if(text.Length<36||b.raw==null||b.centers==null||b.raw.Length<36)return text;
        int start=b.raw.IndexOf('-')-8;
        if(start<0||start+36>b.raw.Length)return text;
        const string ambiguous="lIOo";
        for(int i=0;i<36;i++){
            char c=b.raw[start+i];
            if(i==8||i==13||i==18||i==23){if(c!='-')return text;}
            else if(!Uri.IsHexDigit(c)&&ambiguous.IndexOf(c)<0)return text;
        }
        int pos=text.IndexOf(b.raw.Substring(start,36),StringComparison.Ordinal);
        if(pos<0)return text;
        if(text.IndexOfAny(new[]{'l','I','O','o'},pos,36)<0)return text;
        var chars=text.ToCharArray();
        // Independently align the first pass on all four separators.
        // Require agreement on the majority of the remaining characters.
        var prior=String.Concat(b.old.Select(t=>t.text));
        int offset=-1;
        for(int k=0;k+36<=prior.Length;k++){
            int same=0;
            for(int n=0;n<36;n++){
                char c=prior[k+n];
                if(n==8||n==13||n==18||n==23){
                    if("-—–一．".IndexOf(c)<0){same=0;break;}
                }else if(c==chars[pos+n])same++;
            }
            if(same>=23){offset=k;break;}
        }
        int pitch=(b.centers[start+35]-b.centers[start]+17)/35;
        if(pitch<5||pitch>24)return text;
        for(int i=0;i<36;i++){
            int confusion=ambiguous.IndexOf(chars[pos+i]);
            if(confusion<0)continue;
            char digit=confusion<2?'1':'0';
            if(offset>=0&&prior[offset+i]==digit){chars[pos+i]=digit;continue;}
            foreach(var refLine in peers){
                if(refLine.raw==null||refLine.Height!=b.Height||refLine.centers==null||
                   refLine.patch!=b.patch||refLine.background!=b.background)continue;
                if(refLine!=b&&(b.patch!=null||Math.Abs(b.x-refLine.x)>pitch||refLine.raw.Length<36))continue;
                for(int j=1;j<refLine.raw.Length-1;j++){
                    if(refLine.raw[j]!=digit)continue;
                    int first=b.x+b.centers[start+i],second=refLine.x+refLine.centers[j];
                    bool match=false;
                    for(int shift=-2;shift<=2&&!match;shift++){
                        int error=0,ink=0;
                        for(int y=b.y;y<b.b;y++)for(int k=-(pitch/2);k<=pitch/2;k++){
                            int u=first+k,v=second+k+shift;
                            if(u<b.x||v<refLine.x||u>=b.r||v>=refLine.r)continue;
                            int a=Gray(data,y*stride+u),z=Gray(data,(y-b.y+refLine.y)*stride+v);
                            error+=Math.Abs(a-z);ink+=Math.Abs(a-b.background);
                        }
                        match=ink>600&&error*12<ink;
                    }
                    if(match){chars[pos+i]=digit;break;}
                }
                if(chars[pos+i]==digit)break;
            }
        }
        return new string(chars);
    }
    // Some fonts put the underscore several blank rows below the
    // baseline. Recover it from the actual horizontal stroke in a gap,
    // without enlarging the model input or inferring it from spelling.
    internal static Row DetachedMarks(Row row,byte[] data,int w,int bg){
        if(row.words.Count<2||row.b-row.y>32)return row;
        int height=row.b-row.y,h=data.Length/(4*w);
        int bottom=Math.Min(h,row.b+Math.Max(3,height/2));
        if(bottom<=row.b)return row;
        var result=new Row();
        Token prev=null;
        foreach(var t in row.words){
            int gap=prev==null?0:t.x-prev.r;
            if(gap>=Math.Max(4,height/3)&&gap<=height*2&&LatinDigit(prev.text[prev.text.Length-1])&&LatinDigit(t.text[0])){
                int middle=prev.r+gap/2;
                for(int y=row.b;y<bottom;y++){
                    if(Math.Abs(Gray(data,y*w+middle)-bg)<=InkThreshold)continue;
                    int l=middle,r=l+1;
                    while(l>0&&middle-l<=height&&Math.Abs(Gray(data,y*w+l-1)-bg)>InkThreshold)l--;
                    while(r<w&&r-middle<=height&&Math.Abs(Gray(data,y*w+r)-bg)>InkThreshold)r++;
                    if(l<prev.r-2||r>t.x+2||r-l<Math.Max(4,gap-3)||r-l<height*2/5)break;
                    int count=0;
                    for(int j=row.b;j<bottom;j++)for(int x=l;x<r;x++)
                        if(Math.Abs(Gray(data,j*w+x)-bg)>InkThreshold)count++;
                    if(count<=(r-l)*Math.Max(2,height/8)){
                        result.Add(new Token(prev.r,row.y,t.x,y+1,"_"));
                    }
                    break;
                }
            }
            result.Add(t);prev=t;
        }
        return result;
    }
    static bool Aligned(Band line,Row row){
        return Math.Abs(line.y-row.y)<=3&&Math.Abs(line.b-row.b)<=3&&
            line.x<=row.x+3&&line.r>=row.r-3;
    }

    // The first pass is a baseline hint, not a crop. Recover ink on both
    // sides of the hint, ending at a gutter or another control.
    static List<Band> Stripe(byte[] pixels,int w,int h,Row row,int dx=0,int dy=0){
        var lines=new List<Band>();
        int height=row.b-row.y,margin=Math.Min(96,height*7);
        int top=Math.Max(0,row.y-dy-3),bottom=Math.Min(h,row.b-dy+3);
        int l=Math.Max(0,row.x-dx-margin),r=Math.Min(w,row.r-dx+margin);
        int peak=0;
        var hist=new int[256];
        for(int y=top;y<bottom;y++)for(int x=row.x-dx;x<row.r-dx;x++){
            int v=Gray(pixels,y*w+x);
            if(++hist[v]>hist[peak])peak=v;
        }
        if(hist[peak]*5<(row.r-row.x)*(bottom-top))return lines;
        // A highlighted run can occupy most of the detected box. Sample
        // the blank margins as well before choosing the paper colour.
        int paper=0,secondary=-1;
        var edge=new int[256];
        for(int x=row.x-dx;x<row.r-dx;x++){
            int u=Gray(pixels,top*w+x),v=Gray(pixels,(bottom-1)*w+x);
            if(++edge[u]>edge[paper])paper=u;
            if(++edge[v]>edge[paper])paper=v;
        }
        if(edge[paper]>=row.r-row.x&&Math.Abs(paper-peak)<=64&&hist[paper]*6>=(row.r-row.x)*(bottom-top))
            peak=paper;
        if(peak>=160)for(int v=peak-64;v<=peak-16;v++){
            if(hist[v]*8>=(row.r-row.x)*(bottom-top)&&(secondary<0||hist[v]>hist[secondary]))secondary=v;
        }
        bool syntax=row.words.Exists(t=>t.text.Contains("\""))&&
                    (row.r-row.x>=height*12||row.words.Sum(t=>t.text.Count(c=>c=='"'))>=2);
        int gap=Math.Max(9,syntax?height*3/2:height*4/5),start=-1,right=0,first=bottom,last=top;
        for(int x=l;x<=r;x++){
            int a=bottom,b=top,ink=0;
            if(x<r)for(int y=top;y<bottom;y++){
                int tone=Gray(pixels,y*w+x);
                if(Math.Abs(tone-peak)<=InkThreshold||tone==secondary)continue;
                a=Math.Min(a,y);b=y+1;ink++;
            }
            bool rule=ink>=bottom-top-1&&bottom-top>height+2;
            if(start>=0&&(x==r||x-right>=gap||rule)){
                int high=last-first;
                if(high>=6&&high<=height+5&&right-start>=6&&
                   (start>l||l==0)&&(right<r||r==w)&&
                   start+dx<row.r&&right+dx>row.x){
                    var band=new Band{x=start,r=right,y=first,b=last,background=peak,local=true};
                    if(row.words.Exists(t=>Inside(band,t,dx,dy)))lines.Add(band);
                }
                start=-1;first=bottom;last=top;
            }
            if(ink!=0&&!rule){
                if(start<0)start=x;
                first=Math.Min(first,a);last=Math.Max(last,b);right=x+1;
            }
        }
        return lines;
    }

    static int Fragmentation(Row row){
        int score=0;
        foreach(var word in row.words){
            if(word.text.Length==1)score++;
            if(word.text.Any(c=>c=='"'||c=='_'||c=='='))score+=3;
        }
        return score;
    }

    // Search lists often repeat the same round tool glyph before every
    // entry. A single O or Q is not enough evidence. Require an open
    // centre, a lower-right handle, and several vertically aligned copies.
    static bool Ring(byte[] p,int w,int h,int x,int y,int size,int bg){
        if(x<0||y<0||x+size>w||y+size>h)return false;
        int c=size/2;
        int center=Gray(p,(y+c)*w+x+c);
        if(Math.Abs(center-bg)<=56)bg=center;
        int top=0,left=0,right=0,bottom=0,corner=0;
        for(int j=0;j<size;j++){
            if(Math.Abs(Gray(p,(y+j)*w+x+c)-bg)>InkThreshold){
                if(j<size/3)top++;else if(j>=size*2/3)bottom++;else return false;
            }
            if(Math.Abs(Gray(p,(y+c)*w+x+j)-bg)>InkThreshold){
                if(j<size/3)left++;else if(j>=size*2/3)right++;else return false;
            }
        }
        for(int j=size-2;j<size;j++)for(int i=size-2;i<size;i++)
            if(Math.Abs(Gray(p,(y+j)*w+x+i)-bg)>InkThreshold)corner++;
        return corner>=2&&top>0&&left>0&&bottom>0&&right>0&&
               Math.Abs(Gray(p,(y+size-1)*w+x+size-1)-bg)>InkThreshold&&
               Math.Abs(Gray(p,y*w+x)-bg)<16&&Math.Abs(Gray(p,(y+size-1)*w+x)-bg)<16;
    }
    static List<Band> ListEntries(byte[] p,int w,int h,List<Row> original){
        var entries=new List<Band>();
        if(original.Count<3||original.Count>48)return entries;
        var marks=new List<Band>();
        foreach(var row in original)foreach(var t in row.words){
            int height=t.b-t.y;
            if(t.x<2||height<8||height>22||t.r-t.x<height*2/3||t.text.Length==0||
               "O0oQ○〇".IndexOf(t.text[0])<0)continue;
            int bg=Gray(p,((t.y+t.b)/2)*w+t.x-2);
            bool found=false;
            for(int d=height-1;d<=height+1&&!found;d++)for(int j=t.y-1;j<=t.y+1&&!found;j++){
                if(!Ring(p,w,h,t.x,j,d,bg))continue;
                marks.Add(new Band{x=t.x,y=j,b=j+d,r=t.x+d,background=bg});
                found=true;
            }
        }
        if(marks.Count<3)return entries;
        var aligned=new List<Band>();
        foreach(var m in marks.GroupBy(a=>a.x).Select(g=>g.First())){
            if(marks.Count(k=>Math.Abs(k.Height-m.Height)<=1)<3)continue;
            foreach(var row in original){
                if(row.b-row.y>m.Height*2||aligned.Exists(a=>a.x==m.x&&Math.Abs(a.y-row.y)<m.Height))continue;
                for(int y=row.y-2;y<=row.y+4;y++){
                    if(!Ring(p,w,h,m.x,y,m.Height,m.background))continue;
                    aligned.Add(new Band{x=m.x,y=y,b=y+m.Height,r=m.r,background=m.background});
                    break;
                }
            }
        }
        foreach(var m in aligned){
            if(aligned.Count(k=>k.x==m.x)<3)continue;
            int x0=m.r,limit=Math.Min(w,x0+Math.Min(700,36*m.Height));
            foreach(var k in aligned)if(k.x>m.x&&Math.Abs(k.y-m.y)<=3)limit=Math.Min(limit,k.x);
            int top=Math.Max(0,m.y-3),bottom=Math.Min(h,m.b+3),first=bottom,last=top;
            int start=-1,right=x0;
            for(int x=x0;x<limit&&x-right<Math.Max(8,m.Height);x++){
                int count=0,a=bottom,b=top,color=0;
                for(int y=top;y<bottom;y++)if(Math.Abs(Gray(p,y*w+x)-m.background)>InkThreshold){
                    int k=(y*w+x)*4;
                    if(Math.Abs(p[k]-p[k+2])>96)color++;
                    count++;a=Math.Min(a,y);b=y+1;
                }
                if(count==0)continue;
                if(count>=bottom-top-2||count>m.Height&&b-a>=m.Height+4||color>=m.Height&&x-right>=3)break;
                if(start<0)start=x;
                first=Math.Min(first,a);last=Math.Max(last,b);right=x+1;
            }
            if(start>=0&&right-start>=m.Height*2&&last-first>=6&&last-first<=m.Height+5)
                entries.Add(new Band{x=start,r=right,y=first,b=last,background=m.background,local=true,iconX=m.x});
        }
        return entries;
    }
    // A solid colour square may contain a single white character. Its
    // background is the most common colour inside the tile, not the page.
    static void TileLabels(List<Band> entries,byte[] p,int w,int h){
        int n=entries.Count;
        for(int i=0;i<n;i++){
            var line=entries[i];
            int center=(line.y+line.b)/2,end=Math.Min(w,line.r+line.Height*8);
            for(int x=line.r+2;x<end;x++){
                int k=(center*w+x)*4;
                if(Math.Abs(p[k]-p[k+2])<100)continue;
                int shade=Gray(p,center*w+x);
                int t=center,b=center+1,r=x+1;
                while(t>0&&center-t<=line.Height&&Math.Abs(Gray(p,(t-1)*w+x)-shade)<=5)t--;
                while(b<h&&b-center<=line.Height&&Math.Abs(Gray(p,b*w+x)-shade)<=5)b++;
                if(b-t<line.Height||b-t>line.Height*2)continue;
                while(r<w&&r-x<=b-t&&Math.Abs(Gray(p,t*w+r)-shade)<=5)r++;
                if(Math.Abs(r-x-(b-t))>1||r==w)continue;
                var labels=Bands(p,w,b,shade,x,r,t);
                if(labels!=null&&labels.Count==1&&labels[0].Width>=line.Height/2){
                    var badge=labels[0];badge.background=shade;badge.local=true;
                    if(!entries.Exists(a=>Overlaps(a,badge)))entries.Add(badge);
                }
                break;
            }
        }
    }

    // A multicolour app icon sometimes arrives as a digit in the title
    // row. Discard that box only after resolving two neighbouring baselines
    // and verifying a filled square larger than both lines.
    static bool TileIcon(Token t,byte[] p,int w,List<Band> lines){
        int size=t.b-t.y;
        if(t.text.Length!=1||size<24||Math.Abs(size-(t.r-t.x))>2)return false;
        int rows=0;
        foreach(var a in lines)if(a.Height*2<=size&&a.y>=t.y-1&&a.b<=t.b+2&&
            a.x>=t.r&&a.x-t.r<=size)rows++;
        if(rows<2)return false;
        int colored=0;
        for(int y=t.y;y<t.b;y++)for(int x=t.x;x<t.r;x++){
            int k=(y*w+x)*4;
            if(Math.Abs(p[k]-p[k+2])>=100)colored++;
        }
        return colored*2>size*(t.r-t.x);
    }
    // A row of outlined controls produces a single very long bounding
    // box. Match the top and bottom rules and read only their interiors.
    static void Controls(List<Band> bands,byte[] p,int w,int h){
        var set=new List<Band>();
        for(int i=bands.Count-1;i>=0;i--){
            var outer=bands[i];
            if(outer.Height<18||outer.Height>54||outer.Width<outer.Height*3||outer.outline)continue;
            int top=Math.Max(0,outer.y-1),bottom=Math.Min(h-1,outer.b);
            int bg=outer.background;
            set.Clear();
            for(int x=outer.x;x<outer.r;){
                int l=x;
                while(x<outer.r&&Math.Abs(Gray(p,top*w+x)-bg)>75&&
                      Math.Abs(Gray(p,bottom*w+x)-bg)>75)x++;
                if(x-l>outer.Height/2){
                    int inset=outer.Height/6;
                    var inner=Bands(p,w,bottom-inset,bg,l,x,top+inset+1);
                    if(inner!=null&&inner.Count==1&&inner[0].Height<=outer.Height*3/4){
                        inner[0].background=bg;
                        inner[0].local=true;
                        set.Add(inner[0]);
                    }
                }
                x++;
            }
            if(set.Count<2||set.Count>16)continue;
            bands.RemoveAt(i);
            bands.InsertRange(i,set);
        }
    }
    // Reproject across vertical whitespace before using system word
    // hints. A divider or an icon may merge a whole document in the
    // horizontal projection. Separate it even when there are zero hints.
    static void Columns(byte[] input,int w,int h,int bg,List<Band> bands){
        if(w<64||h<30||bands.Count>12)return;
        if(bands.Count>0&&!bands.Exists(a=>a.Height>=26&&a.Width>2*a.Height))return;
        int start=-1,right=0;
        var parts=new List<Band>();
        for(int x=0;x<=w;x++){
            int count=0;
            if(x<w)for(int y=0;y<h;y++)if(Math.Abs(Gray(input,y*w+x)-bg)>InkThreshold){
                count++;
            }
            bool rule=count>=h-1;
            if(start>=0&&(x==w||x-right>=9||rule)){
                if(right-start>=8){
                    var group=Bands(input,w,h,bg,start,right,0);
                    if(group!=null)foreach(var a in group){
                        if(a.Width<a.Height||a.Height>44||a.Size>2400)continue;
                        a.background=bg;a.local=true;parts.Add(a);
                        if(parts.Count>24)return;
                    }
                }
                start=-1;
            }
            if(!rule&&count>0){
                if(start<0)start=x;
                right=x+1;
            }
        }
        if(parts.Count==0)return;
        // Merge adjacent fragments on the same baseline, such as a
        // quoted key and value. Keep the gutter between columns intact.
        parts.Sort((a,b)=>a.x.CompareTo(b.x));
        var lines=new List<Band>();
        foreach(var part in parts){
            var left=lines.FindLast(a=>a.r<=part.x&&part.x-a.r<=Math.Max(18,Math.Max(a.Height,part.Height))&&
                Math.Abs(a.y-part.y)<=3&&Math.Abs(a.b-part.b)<=4);
            if(left==null)lines.Add(part);
            else{
                left.r=part.r;left.y=Math.Min(left.y,part.y);left.b=Math.Max(left.b,part.b);
            }
        }
        if(bands.Count!=0){
            lines.RemoveAll(a=>!bands.Exists(b=>b.Height>=a.Height+6&&Overlaps(a,b)));
            bands.RemoveAll(a=>lines.Exists(b=>Overlaps(a,b)));
        }
        bands.AddRange(lines);
    }
    // A sparse desktop can contain a compact panel whose title is the
    // only box found on pass one. Sample the rows beside its baseline
    // directly from the Gray8 plane, without expanding the whole desktop.
    static void Neighbours(List<Band> bands,List<Row> original,int w,int h,
        Func<int,int,int,int,byte[]> crop,ref int samples){
        if(original.Count==0||original.Count>3||bands.Count>=8)return;
        foreach(var row in original){
            int height=row.b-row.y;
            if(height<8||height>24||row.r-row.x<height*2||row.r-row.x>480)continue;
            int x=Math.Max(0,row.x-5),right=Math.Min(w,x+Math.Min(640,row.r-row.x+height*22));
            int width=right-x;
            foreach(int dir in new[]{-1,1}){
                int y=dir<0?Math.Max(0,row.y-3*height):row.b;
                int bottom=dir<0?row.y:Math.Min(h,row.b+3*height);
                if(bottom-y<8)continue;
                var patch=crop(x,y,width,bottom-y);
                int[] hist=new int[256];int peak=0;
                for(int j=0;j<width*(bottom-y);j++){
                    int v=Gray(patch,j);if(++hist[v]>hist[peak])peak=v;
                }
                if(hist[peak]*3<width*(bottom-y))continue;
                int edge=width;
                for(int col=row.r-x;col<width;col++){
                    int j=0;
                    while(j<bottom-y&&Math.Abs(Gray(patch,j*width+col)-peak)>InkThreshold)j++;
                    if(j==bottom-y||j>height*2){edge=col;break;}
                }
                var parts=Bands(patch,width,bottom-y,peak,0,edge);
                if(parts==null)continue;
                foreach(var b in parts){
                    if(b.Height<height/2||b.Height>height*2||b.Width<b.Height*2||
                       Math.Abs(x+b.x-row.x)>height||b.Size>1400||b.Size+samples>5900||
                       (b.r==edge&&x+edge<w)||b.y==0||b.b==bottom-y)continue;
                    b.dx=x;b.dy=y;b.stride=width;b.patch=patch;b.background=peak;
                    if(bands.Exists(other=>FieldReader.Intersect(other,b))||
                       original.Exists(other=>other.y<b.b+y&&other.b>b.y+y&&other.x<b.r+x&&other.r>b.x+x))continue;
                    bands.Add(b);samples+=b.Size;
                    if(bands.Count>=8)return;
                }
            }
        }
    }
    // A square icon can span two baselines. Actual large text can
    // also sit beside tiny punctuation. Only trim one end token if
    // the rest of the text forms its own much shorter baseline.
    internal static Row BaselineHint(Row source){
        if(source.words.Count<3||source.b-source.y<=24)return source;
        foreach(var icon in source.words){
            int side=icon.b-icon.y;
            if((icon.x!=source.x&&icon.r!=source.r)||side<source.b-source.y-1||
               Math.Abs(icon.r-icon.x-side)>3||icon.text.Length!=1)continue;
            var normal=new Row();
            foreach(var t in source.words)if(t!=icon)normal.Add(t);
            if(3*(normal.b-normal.y)<=2*side)return normal;
        }
        return source;
    }
    static void Reconcile(List<Band> bands,byte[] input,int w,int h,List<Row> original){
        if(original.Count==0||TextReader.Bidirectional(original)||h<=32)return;
        Controls(bands,input,w,h);
        var extra=ListEntries(input,w,h,original);
        TileLabels(extra,input,w,h);
        int pixels=0;
        foreach(var source in original.OrderByDescending(Fragmentation)){
            var row=BaselineHint(source);
            int height=row.b-row.y,width=row.r-row.x;
            if(height<6||height>32||width<12||width>960||
               bands.Exists(line=>Aligned(line,row))||
               row.words.Any(t=>!Supported(t.text)))continue;
            pixels+=(width+Math.Min(192,height*14))*(height+6);
            if(pixels>200000)break;
            foreach(var line in Stripe(input,w,h,row)){
                if(line.Size>3072||extra.Exists(other=>Overlaps(other,line)))continue;
                extra.Add(line);
            }
        }
        // Existing tight lines may be near the end of a busy page.
        // Rank both sources together instead of processing in scan order.
        // Do not let a merged block consume the budget for its own children.
        bands.RemoveAll(b=>extra.Exists(e=>Overlaps(b,e)&&!b.outline));
        bands.InsertRange(0,extra);
        if(bands.Count>10){
            var priorities=new Dictionary<Band,int>();
            foreach(var line in bands){
                int score=0;
                foreach(var row in original){
                    if(row.y>=line.b||row.b<=line.y||row.x>=line.r||row.r<=line.x)continue;
                    score=Math.Max(score,Fragmentation(row));
                }
                priorities[line]=line.iconX>=0?1000:line.local&&score==0?50:score;
            }
            var ordered=bands.OrderByDescending(line=>priorities[line]).ToList();
            bands.Clear();bands.AddRange(ordered);
        }
    }
}
#endif