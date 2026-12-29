#if LINE_KERNEL
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;

// Windows adapter. Only the bundled, build-verified model may be passed to
// the fixed graph. No selected pixels are persisted. Model memory is owned
// by the assembly stream for the duration of the synchronous call.
internal sealed class LineKernel:IDisposable {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true,SetLastError=true)]
    static extern IntPtr LoadLibraryExW(string name,IntPtr file,uint flags);
    [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)]
    static extern IntPtr GetProcAddress(IntPtr library,string name);
    [DllImport("kernel32.dll")]
    static extern bool FreeLibrary(IntPtr library);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    delegate int Infer(IntPtr model,int length,[In] float[] plane,int count,[Out] int[] ids,[Out] float[] scores,int capacity);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    delegate int Metadata(out int offset);
    IntPtr module;
    FileStream locked;
    UnmanagedMemoryStream weights;
    Infer predict;
    internal string[] Alphabet;
    const int MaxSteps=384;
    readonly int[] ids=new int[MaxSteps];
    readonly float[] scores=new float[MaxSteps];

    static string Materialize(string root,out byte[] expected){
        expected=null;
        if(string.IsNullOrEmpty(root)||!Path.IsPathRooted(root)||root.StartsWith(@"\\",StringComparison.Ordinal))return null;
        foreach(string part in new[]{"fdSnap","runtime","ocr"}){
            root=Path.Combine(root,part);
            if((Directory.CreateDirectory(root).Attributes&FileAttributes.ReparsePoint)!=0)return null;
        }
        using(var stream=typeof(LineKernel).Assembly.GetManifestResourceStream("fdSnap.LineKernel")){
            if(stream==null||stream.Length<1||stream.Length>1024*1024)return null;
            using(var r=new BinaryReader(stream))expected=r.ReadBytes((int)stream.Length);
        }
        string name;
        using(var hash=SHA256.Create())name=BitConverter.ToString(hash.ComputeHash(expected)).Replace("-","");
        string path=Path.Combine(root,name+".dll");
        if(!File.Exists(path)){
            string temp=Path.Combine(root,Guid.NewGuid().ToString("N")+".tmp");
            bool owned=false;
            try{
                using(var f=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    owned=true;f.Write(expected,0,expected.Length);
                }
                try{File.Move(temp,path);owned=false;}
                catch(IOException){if(!File.Exists(path))throw;}
            }finally{if(owned)File.Delete(temp);}
        }
        return path;
    }
    bool Start(string root){
        weights=typeof(LineKernel).Assembly.GetManifestResourceStream("fdSnap.Lines") as UnmanagedMemoryStream;
        if(weights==null||weights.Length!=10852826)return false;
        byte[] expected;
        string path=Materialize(root,out expected);
        if(path==null||(File.GetAttributes(path)&(FileAttributes.Directory|FileAttributes.ReparsePoint))!=0)return false;
        locked=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,16384);
        if(locked.Length!=expected.Length)return false;
        byte[] chunk=new byte[8192];
        for(int offset=0;offset<expected.Length;){
            int len=locked.Read(chunk,0,Math.Min(chunk.Length,expected.Length-offset));
            if(len<=0)return false;
            for(int i=0;i<len;i++)if(chunk[i]!=expected[offset+i])return false;
            offset+=len;
        }
        // Full path, read lock retained until unload. Resolve imports only
        // from the system directory, never from a screenshot's folder.
        module=LoadLibraryExW(path,IntPtr.Zero,0x800);
        if(module==IntPtr.Zero)return false;
        IntPtr entry=GetProcAddress(module,"fdLine"),meta=GetProcAddress(module,"fdAlphabet");
        if(entry==IntPtr.Zero||meta==IntPtr.Zero)return false;
        predict=(Infer)Marshal.GetDelegateForFunctionPointer(entry,typeof(Infer));
        var info=(Metadata)Marshal.GetDelegateForFunctionPointer(meta,typeof(Metadata));
        int start,length=info(out start);
        if(length<=0||start<0||start+(long)length>weights.Length)return false;
        byte[] chars=new byte[length];
        weights.Position=start;
        if(weights.Read(chars,0,length)!=length)return false;
        weights.Position=0;
        Alphabet=new UTF8Encoding(false,true).GetString(chars).TrimEnd('\n','\r').Split('\n');
        return Alphabet.Length==6623;
    }
    internal static LineKernel TryOpen(string root=null){
        var engine=new LineKernel();
        bool ok=false;
        try{
            ok=engine.Start(root??Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData));
            return ok?engine:null;
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(NotSupportedException){}
        catch(ArgumentException){}catch(ExternalException){}catch(BadImageFormatException){}
        catch(System.Security.SecurityException){}catch(CryptographicException){}
        finally{if(!ok)engine.Dispose();}
        return null;
    }
    internal unsafe bool Evaluate(float[] plane,out int count,out int[] labels,out float[] values){
        labels=ids;values=scores;
        count=predict((IntPtr)weights.PositionPointer,(int)weights.Length,plane,plane.Length,ids,scores,MaxSteps);
        GC.KeepAlive(weights);
        return count>0&&count<=MaxSteps;
    }
    public void Dispose(){
        if(module!=IntPtr.Zero){FreeLibrary(module);module=IntPtr.Zero;}
        if(locked!=null)locked.Dispose();
        if(weights!=null)weights.Dispose();
    }
}
#endif
