param([string]$Zig='zig.exe')
$ErrorActionPreference='Stop'
$compiler=(Get-Command $Zig -ErrorAction Stop).Source
$out=Join-Path (Split-Path -Parent $PSScriptRoot) 'dist'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$file=Join-Path $out 'fdSnap-Recover-x64.exe'
& $compiler cc -mcpu=baseline -std=c++20 -Os -s -fno-exceptions -fno-rtti -municode '-Wl,--subsystem,windows' "$PSScriptRoot\Recover.cpp" -o $file -lshell32 -luser32
if($LASTEXITCODE){throw 'Recovery build failed'}
$p=Start-Process -FilePath $file -ArgumentList '--self-test' -WindowStyle Hidden -PassThru -Wait
if($p.ExitCode){throw "Recovery check failed: $($p.ExitCode)"}
Get-FileHash -LiteralPath $file | Format-List
