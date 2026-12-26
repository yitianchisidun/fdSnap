param([string]$Zig='zig.exe')
$ErrorActionPreference='Stop'
$compiler=(Get-Command $Zig -ErrorAction Stop).Source
$root=Split-Path -Parent $PSScriptRoot
$probe=Join-Path ([IO.Path]::GetTempPath()) ("fdSnap-clock-"+[Guid]::NewGuid().ToString("N")+".exe")
Push-Location -LiteralPath $root
try {
    & $compiler cc -std=c++20 -O2 -s -fno-exceptions -fno-rtti "$PSScriptRoot\LiveMotion.cpp" -o $probe -lgdiplus -ld2d1 -ldwrite -lshell32 -lole32 -luuid -ldwmapi -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lbcrypt -lversion
    if($LASTEXITCODE){throw 'Native timer probe failed to compile.'}
    foreach($iteration in 1..3){
        & $probe
        if($LASTEXITCODE){throw "Native timer check $iteration failed ($LASTEXITCODE)."}
    }
}finally{
    Pop-Location
    if(Test-Path -LiteralPath $probe){Remove-Item -LiteralPath $probe}
}
