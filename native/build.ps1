param([string]$Zig='zig.exe')
$ErrorActionPreference='Stop'
# Use a portable x64 instruction set even on builders with vendor-specific SIMD.
$zigPath=(Get-Command $Zig -ErrorAction Stop).Source
$root=Split-Path -Parent $PSScriptRoot
$res=Join-Path ([IO.Path]::GetTempPath()) ("fdSnap-"+[Guid]::NewGuid().ToString("N")+".res")
Push-Location $PSScriptRoot
try {
$fx="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
$wm="$env:windir\System32\WinMetadata"
$argsList=@("/nologo","/optimize+","/target:exe","/platform:x64","/out:$root\fdSnap.TextReader.exe")
foreach($r in @('System.Runtime','System.Runtime.WindowsRuntime','System.Runtime.InteropServices.WindowsRuntime','System.ObjectModel','System.Collections')){$argsList+="/reference:$fx\$r.dll"}
foreach($r in @('Media','Foundation','Graphics','Globalization','Storage')){$argsList+="/reference:$wm\Windows.$r.winmd"}
. "$PSScriptRoot\line-options.ps1"
if(Test-Path -LiteralPath "$root\optional\lines\lines.onnx"){
    & $zigPath cc -mcpu=baseline -O3 -ffp-contract=off -std=c++20 -fno-exceptions -fno-rtti -s -shared reader/LineCore.cpp -o ../fdSnap.LineCore.dll
    if($LASTEXITCODE){throw "Line kernel build failed."}
}
$argsList+=@(Get-FdLineArguments $root)
& "$fx\csc.exe" @argsList "$PSScriptRoot\TextReader.cs"
if($LASTEXITCODE){throw "OCR worker build failed."}
$readerHash=(Get-FileHash -LiteralPath "$root\fdSnap.TextReader.exe" -Algorithm SHA256).Hash
$digest=([regex]::Matches($readerHash,'..') | ForEach-Object {"0x$($_.Value)"}) -join ','
$codec="$res.obj"
& $zigPath cc -mcpu=baseline -std=c11 -O2 -c codec/encoder.c -o $codec
if($LASTEXITCODE){throw "Software encoder build failed."}
& $zigPath cc -mcpu=baseline -std=c++20 -O2 -s -fno-exceptions -fno-rtti -shared Video.cpp $codec -o ../fdSnap.Video.dll -lmfreadwrite -lmfplat -lmfuuid -lole32 -luuid -luser32 -lgdi32 -ldwmapi
if($LASTEXITCODE){throw "Video module build failed."}
& $zigPath rc /fo $res fdSnap.rc
if($LASTEXITCODE){throw "Native build failed."}
& $zigPath cc -mcpu=baseline -std=c++20 -O2 -s -fno-exceptions -fno-rtti -municode '-Wl,--subsystem,windows' "-DFDSNAP_READER_DIGEST=$digest" fdSnap.cpp $res -o ../fdSnap.exe -lwindowscodecs -lgdiplus -ld2d1 -ldwrite -lshell32 -lole32 -luuid -ldwmapi -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lbcrypt -lversion -lwinhttp -lwtsapi32
if($LASTEXITCODE){throw "Native build failed."}
$p=Start-Process -FilePath "$root\fdSnap.exe" -ArgumentList '--self-test' -WindowStyle Hidden -PassThru -Wait
"self-test: $($p.ExitCode)"
if($p.ExitCode){throw "Self-test failed."}
}finally{
    Pop-Location
    if($codec -and (Test-Path -LiteralPath $codec)){Remove-Item -LiteralPath $codec}
    if(Test-Path -LiteralPath $res){Remove-Item -LiteralPath $res}
}
