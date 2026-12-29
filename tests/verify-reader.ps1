param([switch]$Samples,[switch]$Coverage,[switch]$Confusables,[switch]$Strict,[switch]$Stress,[switch]$NewMath)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe=Join-Path ([IO.Path]::GetTempPath()) ('fdSnap-reader-'+[Guid]::NewGuid().ToString('N')+'.exe')
$fx="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
$wm="$env:windir\System32\WinMetadata"
$argsList=@("/nologo","/optimize+","/target:exe","/platform:x64","/out:$exe")
foreach($r in @('System.Runtime','System.Runtime.WindowsRuntime','System.Runtime.InteropServices.WindowsRuntime','System.ObjectModel','System.Collections')){$argsList+="/reference:$fx\$r.dll"}
foreach($r in @('Media','Foundation','Graphics','Globalization','Storage')){$argsList+="/reference:$wm\Windows.$r.winmd"}
. "$root\native\line-options.ps1"
$argsList+=@(Get-FdLineArguments $root)
try{
    & "$fx\csc.exe" @argsList /codepage:65001 /reference:System.Drawing.dll /main:ReaderChecks "$root\native\TextReader.cs" "$PSScriptRoot\ReaderChecks.cs"
    if($LASTEXITCODE){throw "Reader checks failed to build."}
    if($NewMath){& $exe --new-math}elseif($Strict){& $exe --strict}elseif($Stress){& $exe --stress}elseif($Confusables){& $exe --confusables}elseif($Coverage){& $exe --coverage}elseif($Samples){& $exe --samples}else{& $exe}
    if($LASTEXITCODE){throw "Reader checks failed."}
}finally{
    if(Test-Path -LiteralPath $exe){Remove-Item -LiteralPath $exe}
}
