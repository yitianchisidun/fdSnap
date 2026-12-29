param([switch]$Samples,[switch]$Coverage,[switch]$Confusables,[switch]$Strict,[switch]$Stress,[switch]$NewMath,[switch]$Compatibility,[int]$MathSeed=-1)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe=Join-Path ([IO.Path]::GetTempPath()) ('fdSnap-reader-'+[Guid]::NewGuid().ToString('N')+'.exe')
$systemExe=[IO.Path]::ChangeExtension($exe,'system.exe')
$legacyExe=[IO.Path]::ChangeExtension($exe,'legacy.exe')
$fx="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
$wm="$env:windir\System32\WinMetadata"
$argsList=@("/nologo","/optimize+","/target:exe","/platform:x64","/out:$exe")
foreach($r in @('System.Runtime','System.Runtime.WindowsRuntime','System.Runtime.InteropServices.WindowsRuntime','System.ObjectModel','System.Collections')){$argsList+="/reference:$fx\$r.dll"}
foreach($r in @('Media','Foundation','Graphics','Globalization','Storage')){$argsList+="/reference:$wm\Windows.$r.winmd"}
. "$root\native\line-options.ps1"
# The loader may still have the last image mapped on process exit.
$systemOnly=$argsList|ForEach-Object{if($_ -eq "/out:$exe"){"/out:$systemExe"}else{$_}}
$resources=@(Get-FdLineArguments $root)
$argsList+=$resources
try{
    & "$fx\csc.exe" @argsList /codepage:65001 /reference:System.Drawing.dll /main:ReaderChecks "$root\native\TextReader.cs" "$PSScriptRoot\ReaderChecks.cs"
    if($LASTEXITCODE){throw "Reader checks failed to build."}
    if($Compatibility){
        if(!$resources.Count){throw 'Need the bundled model to exercise both recognition paths'}
        & $exe --compatibility
        if($LASTEXITCODE){throw 'Bundled model check failed'}
        if($resources -contains '/define:LINE_KERNEL'){
            $legacy=$argsList|ForEach-Object{
                if($_ -eq "/out:$exe"){"/out:$legacyExe"}
                elseif($_ -ne '/define:LINE_KERNEL' -and $_ -ne '/unsafe+' -and $_ -notlike '*,fdSnap.LineKernel' -and $_ -notlike '*LineKernel.cs'){$_}
            }
            & "$fx\csc.exe" @legacy /codepage:65001 /reference:System.Drawing.dll /main:ReaderChecks "$root\native\TextReader.cs" "$PSScriptRoot\ReaderChecks.cs"
            if($LASTEXITCODE){throw 'Fallback build failed'}
            & $legacyExe --compatibility
            if($LASTEXITCODE){throw 'Fallback check failed'}
        }
        & "$fx\csc.exe" @systemOnly /codepage:65001 /reference:System.Drawing.dll /main:ReaderChecks "$root\native\TextReader.cs" "$PSScriptRoot\ReaderChecks.cs"
        if($LASTEXITCODE){throw 'System-only build failed'}
        & $systemExe --compatibility
    }elseif($NewMath){& $exe --new-math $MathSeed}elseif($Strict){& $exe --strict}elseif($Stress){& $exe --stress}elseif($Confusables){& $exe --confusables}elseif($Coverage){& $exe --coverage}elseif($Samples){& $exe --samples}else{& $exe}
    if($LASTEXITCODE){throw "Reader checks failed."}
}finally{
    # On some systems a new executable stays open briefly after exit.
    foreach($file in $exe,$systemExe,$legacyExe){
        for($n=0;$n -lt 6 -and (Test-Path -LiteralPath $file);$n++){
            try{Remove-Item -LiteralPath $file -ErrorAction Stop;break}
            catch [UnauthorizedAccessException],[IO.IOException]{
                if($n -eq 5){throw}
                Start-Sleep -Milliseconds 120
            }
        }
    }
}
