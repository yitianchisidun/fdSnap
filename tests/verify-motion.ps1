param([string]$Zig='zig.exe')
$ErrorActionPreference='Stop'
$compiler=(Get-Command $Zig -ErrorAction Stop).Source
$root=Split-Path -Parent $PSScriptRoot
$probe=Join-Path ([IO.Path]::GetTempPath()) ("fdSnap-clock-"+[Guid]::NewGuid().ToString("N")+".exe")
Push-Location -LiteralPath $root
try {
    Push-Location -LiteralPath "$root\native"
    try {
        & $compiler rc /fo "$probe.res" fdSnap.rc
        if($LASTEXITCODE){throw 'Build fdSnap before running the timer probe.'}
    }finally{Pop-Location}
    & $compiler cc -mcpu=baseline -std=c++20 -O2 -s -fno-exceptions -fno-rtti "$PSScriptRoot\LiveMotion.cpp" "$probe.res" -o $probe -lwindowscodecs -lgdiplus -ld2d1 -ldwrite -lshell32 -lole32 -luuid -ldwmapi -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lbcrypt -lversion -lwinhttp -lwtsapi32
    if($LASTEXITCODE){throw 'Native timer probe failed to compile.'}
    foreach($iteration in 1..3){
        & $probe
        if($LASTEXITCODE){throw "Native timer check $iteration failed ($LASTEXITCODE)."}
    }
}finally{
    Pop-Location
    if(Test-Path -LiteralPath "$probe.res"){Remove-Item -LiteralPath "$probe.res"}
    if(Test-Path -LiteralPath $probe){Remove-Item -LiteralPath $probe}
}
