param([string]$Zig='zig.exe',[string[]]$Cases=@('masks','0','3','1','2','5','text','menu','loop','pins','zoom','hover','optics','solid1','glass1','solid2','glass2'))
$ErrorActionPreference='Stop'
$zigPath=(Get-Command $Zig -ErrorAction Stop).Source
$root=Split-Path -Parent $PSScriptRoot
if(!(Test-Path -LiteralPath "$root\fdSnap.Video.dll")){throw 'Run native/build.ps1 before measuring.'}
$res=Join-Path ([IO.Path]::GetTempPath()) ("fdSnap-measure-"+[Guid]::NewGuid().ToString("N")+".res")
$out=New-Item -ItemType Directory -Path "$root\build" -Force
$exe=Join-Path $out.FullName 'fdSnapPerf.exe'
Push-Location "$root\native"
try{
    & $zigPath rc /fo $res fdSnap.rc
    if($LASTEXITCODE){throw 'Resource compilation failed'}
    & $zigPath cc -mcpu=baseline -std=c++20 -O2 -s -fno-exceptions -fno-rtti ../tests/PerfChecks.cpp $res -o $exe -lwindowscodecs -lgdiplus -ld2d1 -ldwrite -lshell32 -lole32 -luuid -ldwmapi -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lbcrypt -lversion -lwinhttp -lwtsapi32 -lpsapi
    if($LASTEXITCODE){throw 'Benchmark compilation failed'}
    foreach($mode in $Cases){
        & $exe $mode
        if($LASTEXITCODE){throw "Benchmark $mode failed with code $LASTEXITCODE"}
    }
}finally{
    Pop-Location
    if(Test-Path -LiteralPath $res){Remove-Item -LiteralPath $res}
}
