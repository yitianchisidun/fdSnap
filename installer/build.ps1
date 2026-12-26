param(
    [Parameter(Mandatory=$true)][string]$Compiler,
    [Parameter(Mandatory=$true)][string]$Translation,
    [Parameter(Mandatory=$true)][string]$Out
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$version=[Diagnostics.FileVersionInfo]::GetVersionInfo("$root\fdSnap.exe").ProductVersion
$script=[IO.File]::ReadAllText("$PSScriptRoot\fdSnap.iss")
if(!$version -or !$script.Contains('#define AppVersion "'+$version+'"')){throw 'App and setup versions must match'}
& "$PSScriptRoot\build-exe.ps1" -Compiler $Compiler -Translation $Translation -Out $Out
$dir=(Resolve-Path -LiteralPath $Out).Path
$setup="$dir\fdSnap-$version-setup-x64.exe"
& "$PSScriptRoot\sign-update.ps1" -Setup $setup -Out "$dir\update-test.fdsnap"
$p=Start-Process -FilePath "$root\fdSnap.exe" -ArgumentList '--update-test' -WindowStyle Hidden -WorkingDirectory $dir -PassThru -Wait
if($p.ExitCode){throw "Update verification failed ($($p.ExitCode))"}
Move-Item -LiteralPath "$dir\update-test.fdsnap" -Destination "$dir\fdSnap-$version-x64.fdsnap" -Force
Get-FileHash -LiteralPath $setup,"$dir\fdSnap-$version-x64.fdsnap" | Select-Object -ExpandProperty Hash
