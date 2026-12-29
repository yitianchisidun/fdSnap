param(
    [string]$Reader=(Join-Path (Split-Path -Parent $PSScriptRoot) 'fdSnap.TextReader.exe'),
    [string]$Baseline,
    [switch]$Repeat,
    [switch]$CrossDomain,
    [switch]$Numeric,
    [switch]$FreshFonts,
    [switch]$SingleField,
    [int]$Seed=(Get-Random -Minimum 0 -Maximum 2000000000)
)
$ErrorActionPreference='Stop'
$fx="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
$exe=Join-Path ([IO.Path]::GetTempPath()) ('fdSnap-blind-'+[Guid]::NewGuid().ToString('N')+'.exe')
try{
    $inputs=@((Resolve-Path -LiteralPath $Reader).Path,$Seed)
    if($Baseline){$inputs+=(Resolve-Path -LiteralPath $Baseline).Path}else{$inputs+='-'}
    if($Repeat){$inputs+='repeat'}
    if($SingleField){$Numeric=$true;$inputs+='single'}
    if(($CrossDomain -and $Numeric) -or ($FreshFonts -and ($Numeric -or $CrossDomain))){throw 'Select a single holdout suite'}
    if($CrossDomain){$inputs+='documents'}
    if($Numeric){$inputs+='numeric'}
    if($FreshFonts){$inputs+='fresh'}
    "Reader hash $((Get-FileHash -LiteralPath $Reader).Hash) seed $Seed"
    & "$fx\csc.exe" /nologo /optimize+ /codepage:65001 /platform:x64 "/out:$exe" /reference:System.Drawing.dll /reference:System.Windows.Forms.dll "/reference:$fx\WPF\PresentationCore.dll" "/reference:$fx\WPF\WindowsBase.dll" "/reference:$fx\WPF\PresentationFramework.dll" /reference:System.Xaml.dll "$PSScriptRoot\ReaderHoldout.cs"
    if($LASTEXITCODE){throw 'Holdout harness compilation failed'}
    & $exe @inputs
    if($LASTEXITCODE){throw 'Holdout failed. Check individual groups, dropped or reordered rows, and regressions.'}
}finally{
    if(Test-Path -LiteralPath $exe){Remove-Item -LiteralPath $exe}
}
