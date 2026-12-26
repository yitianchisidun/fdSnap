param([string]$Setup,[string]$Out,[switch]$Init)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$private="$root\.local\release.dpapi"
$public="$root\native\ReleaseKey.h"
Add-Type -AssemblyName System.Security
$scope=[Security.Cryptography.DataProtectionScope]::CurrentUser
$format=[Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob
$publicFormat=[Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob
function Get-KeyHeader([Security.Cryptography.CngKey]$Key){
    $blob=$Key.Export($publicFormat)
    return "#pragma once"+"`n"+"static const unsigned char releaseKey[]={"+($blob -join ',')+"};"+"`n"
}
if($Init){
    if((Test-Path $private) -or (Test-Path $public)){throw 'Refusing to replace existing signing key'}
    $options=[Security.Cryptography.CngKeyCreationParameters]::new()
    $options.ExportPolicy=[Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
    $key=[Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256,$null,$options)
    $bytes=$key.Export($format)
    try {
        $sealed=[Security.Cryptography.ProtectedData]::Protect($bytes,$null,$scope)
        New-Item -ItemType Directory -Path "$root\.local" -Force | Out-Null
        [IO.File]::WriteAllBytes($private,$sealed)
        [IO.File]::WriteAllText($public,(Get-KeyHeader $key))
    } finally {[Array]::Clear($bytes,0,$bytes.Length);$key.Dispose()}
    return
}
$setupPath=(Resolve-Path -LiteralPath $Setup).Path
$info=[Diagnostics.FileVersionInfo]::GetVersionInfo($setupPath)
if($info.FileDescription.Trim() -ne 'fdSnap 安装与升级'){throw 'Not an fdSnap setup package'}
$bytes=[Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($private),$null,$scope)
try{$key=[Security.Cryptography.CngKey]::Import($bytes,$format)}finally{[Array]::Clear($bytes,0,$bytes.Length)}
if((Get-KeyHeader $key).Trim() -ne [IO.File]::ReadAllText($public).Trim()){throw 'Wrong update key'}
$signer=[Security.Cryptography.ECDsaCng]::new($key)
try{
    $payload=[IO.File]::ReadAllBytes($setupPath)
    $signature=$signer.SignData($payload,[Security.Cryptography.HashAlgorithmName]::SHA256)
    if($signature.Length -ne 64 -or !$signer.VerifyData($payload,$signature,[Security.Cryptography.HashAlgorithmName]::SHA256)){throw 'Signature failed'}
    [IO.File]::WriteAllBytes($Out,([byte[]]($signature+$payload)))
}finally{$signer.Dispose();$key.Dispose()}
