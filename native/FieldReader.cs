#if LOCAL_LINES
using System;
using System.Collections.Generic;
using Band=LocalLines.Band;

// Find ink on a locally flat fill even when it occupies only a small part
// of a white window or the system recognizer returned no word boxes.
internal static class FieldReader {
    sealed class Seed {
        internal int x,y,r,b,blue,green,red,hits;
        internal bool Colored { get{return Math.Max(blue,Math.Max(red,green))-Math.Min(blue,Math.Min(red,green))>40;} }
        internal int Distance(int u,int v,int z){
            return Math.Max(Math.Abs(u-blue),Math.Max(Math.Abs(v-green),Math.Abs(z-red)));
        }
    }
    // Keep the original raster and subpixel template matching once
    // neutral strokes have enough contrast for the normal ink detector.
    const int Tile=32,Step=3,WeakContrast=LocalLines.InkThreshold*3/2;
    // Sample a single row at a time. Large selections already have a
    // luminance plane. Never reconstruct an entire BGRA desktop for this.
    static List<Seed> Scan(byte[] image,int w,int h,Action<int,byte[]> read){
        var seeds=new List<Seed>();
        byte[] row=new byte[w];
        int[] freq=new int[256];
        for(int y=0;y<h;y+=Step){
            if(image==null)read(y,row);
            else for(int j=0;j<w;j++)row[j]=(byte)LocalLines.Gray(image,y*w+j);
            for(int x=0;x<w;x+=Tile){
                int end=Math.Min(w,x+Tile),at=x,peak=0,changes=0;
                int prev=row[x];
                for(int j=x;j<end;j++){
                    int v=row[j];
                    if(++freq[v]>peak){peak=freq[v];at=j;}
                    if(Math.Abs(v-prev)>=8)changes++;
                    prev=v;
                }
                for(int j=x;j<end;j++)freq[row[j]]=0;
                int shade=row[at];
                if(peak*3<end-x||peak==end-x&&(image==null||shade<5||shade>250))continue;
                int k=(y*w+at)*4;
                int blue=image==null?shade:image[k],green=image==null?shade:image[k+1],red=image==null?shade:image[k+2];
                bool color=Math.Max(blue,Math.Max(red,green))-Math.Min(blue,Math.Min(red,green))>40;
                if(!color&&changes<3)continue;
                int ink=0,flat=0,crossings=0,extent=0;
                bool last=false;
                for(int j=x;j<end;j++){
                    int p=(y*w+j)*4;
                    int d=image==null?Math.Abs(row[j]-shade):Math.Max(Math.Abs(image[p]-blue),
                        Math.Max(Math.Abs(image[p+1]-green),Math.Abs(image[p+2]-red)));
                    if(d<=5)flat++;
                    if(d>=20){ink++;extent=Math.Max(extent,d);}
                    if(last!=(d>=20))crossings++;
                    last=d>=20;
                }
                if(crossings<3||ink<2||flat*3<end-x||extent<24)continue;
                // Skip regular high-contrast pages and antialiased shadows.
                if(!color&&extent>WeakContrast)continue;
                Seed seed=null;
                for(int i=seeds.Count-1;i>=0;i--){
                    var area=seeds[i];
                    if(y-area.b>Step*2||y-area.y>48||x>area.r+Tile||end<area.x-Tile||
                       Math.Max(end,area.r)-Math.Min(x,area.x)>1024||area.Distance(blue,green,red)>8)continue;
                    seed=area;break;
                }
                if(seed==null){
                    if(seeds.Count>=48)continue;
                    seed=new Seed{x=x,r=end,y=y,blue=blue,green=green,red=red};
                    seeds.Add(seed);
                }
                if(seed.b!=y||seed.hits==0)seed.hits++;
                seed.b=y;seed.x=Math.Min(seed.x,x);seed.r=Math.Max(seed.r,end);
            }
        }
        // Prefer the region with the most evidence when two traces merge.
        seeds.Sort((a,b)=>((b.r-b.x)*b.hits).CompareTo((a.r-a.x)*a.hits));
        return seeds;
    }

    // Measure coverage against the local paper colour. A red background and
    // dark ink can have almost equal luminance. Keep the strongest channel
    // difference and scale antialiasing continuously, without binarizing.
    static List<Band> Read(Seed s,byte[] patch,int w,int h,int dx,int dy){
        int[] hist=new int[256],cols=new int[w];
        int rows=0,total=0;
        for(int y=0;y<h;y++){
            int flat=0,baseAt=y*w;
            for(int x=0;x<w;x++){
                int k=(baseAt+x)*4;
                int d=s.Distance(patch[k],patch[k+1],patch[k+2]);
                if(d<=6)flat++;
                patch[k]=(byte)d;
            }
            bool valid=flat*4>=w;
            if(valid)rows++;
            for(int x=0;x<w;x++){
                int k=(baseAt+x)*4;
                if(!valid){patch[k]=0;continue;}
                int v=patch[k];
                if(v>=10)cols[x]++;
                if(v>=18){hist[v]++;total++;}
            }
        }
        if(rows<6||total<16)return null;
        // Vertical rules span all rows of the fill, including the blank
        // margins. Preserve full-height strokes in a tightly cropped line.
        for(int a=0,b;a<w;a=b){
            b=a+1;
            if(cols[a]<rows-1)continue;
            while(b<w&&cols[b]>=rows-1)b++;
            if(rows==h&&s.y-dy<=Step&&dy+h-s.b<=Step){
                // A wide solid slab outside the panel or an isolated
                // rule between gutters isn't a stem, even in a tight crop.
                bool slab=b-a>=Math.Max(5,rows/3);
                bool rule=a>=5&&b+5<=w;
                for(int i=1;i<=5&&rule;i++)rule=cols[a-i]==0&&cols[b+i-1]==0;
                if(!slab&&!rule)continue;
            }
            for(int x=a;x<b;x++){
                for(int y=0;y<h;y++){
                    int k=4*(y*w+x);
                    if(patch[k]>=18){hist[patch[k]]--;total--;}
                    patch[k]=0;
                }
                cols[x]=0;
            }
        }
        if(total<16)return null;
        int peak=255,seen=0;
        while(peak>=24&&(seen+=hist[peak])<Math.Max(4,total/10))peak--;
        if(peak<24||!s.Colored&&peak>WeakContrast)return null;
        for(int k=0;k<patch.Length;k+=4){
            int d=patch[k],v=255-Math.Min(255,(Math.Max(0,d-4)*255+(peak-4)/2)/(peak-4));
            patch[k]=patch[k+1]=patch[k+2]=(byte)v;
        }
        var lines=LocalLines.Bands(patch,w,h,255);
        if(lines==null)return null;
        var found=new List<Band>();
        foreach(var line in lines){
            if(line.Height>42||line.Width<line.Height||line.Size>2400||
               line.y+dy>s.b+Step||line.b+dy<s.y)continue;
            // A faint single pixel stranded across a gap is often the
            // clipped edge of another cell. Don't stretch selection over it.
            if(line.Width>line.Height*3&&cols[line.x]<=2&&cols[line.x+1]==0){
                int x=line.x+1;
                while(x<line.r&&cols[x]==0)x++;
                if(x-line.x>=Math.Max(5,line.Height/3)&&x<line.r)line.x=x;
            }
            int transitions=0;
            for(int y=line.y;y<line.b;y++){
                int count=0;
                for(int x=line.x+1;x<line.r;x++)
                    if(Math.Abs(patch[(y*w+x)*4]-patch[(y*w+x-1)*4])>55)count++;
                if(count>=3)transitions++;
            }
            if(transitions<3)continue;
            line.patch=patch;line.stride=w;line.dx=dx;line.dy=dy;line.background=255;
            found.Add(line);
        }
        return found;
    }
    internal static List<Band> Find(int w,int h,byte[] image,Action<int,byte[]> read,Func<int,int,int,int,byte[]> crop){
        var found=new List<Band>();
        if(w<10||h<7)return found;
        int pixels=0;
        foreach(var s in Scan(image,w,h,read)){
            if(s.hits<2)continue;
            int left=Math.Max(0,s.x-Tile),right=Math.Min(w,s.r+Tile);
            int top=Math.Max(0,s.y-7),bottom=Math.Min(h,s.b+8);
            int width=right-left,height=bottom-top;
            if(pixels+width*height>120000)continue;
            pixels+=width*height;
            byte[] patch;
            if(image==null)patch=crop(left,top,width,height);
            else{
                patch=new byte[width*height*4];
                for(int j=0;j<height;j++)Buffer.BlockCopy(image,4*((top+j)*w+left),patch,j*width*4,width*4);
            }
            var group=Read(s,patch,width,height,left,top);
            if(group==null)continue;
            foreach(var line in group){
                if(found.Exists(a=>Intersect(a,line)))continue;
                found.Add(line);
                if(found.Count>=8)return found;
            }
        }
        return found;
    }
    // A system word may be projected into blank padding when the crop
    // ends next to a table rule. Only discard a small edge box if the
    // original pixels, including a two-pixel margin, are exactly uniform.
    internal static bool BlankEdge(byte[] pixels,int w,int h,TextReader.Token word){
        if(word.text.Length>2||word.x>0&&word.r<w&&word.y>0&&word.b<h)return false;
        int left=Math.Max(0,word.x-2),right=Math.Min(w,word.r+2);
        int top=Math.Max(0,word.y-2),bottom=Math.Min(h,word.b+2);
        if(right<=left||bottom<=top||(right-left)*(bottom-top)>2048)return false;
        int start=(top*w+left)*4;
        for(int y=top;y<bottom;y++)for(int x=left;x<right;x++){
            int p=(y*w+x)*4;
            if(pixels[p]!=pixels[start]||pixels[p+1]!=pixels[start+1]||pixels[p+2]!=pixels[start+2])return false;
        }
        return true;
    }
    internal static bool Intersect(Band a,Band b){
        return a.x+a.dx<b.r+b.dx&&b.x+b.dx<a.r+a.dx&&a.y+a.dy<b.b+b.dy&&b.y+b.dy<a.b+a.dy;
    }
}
#endif
