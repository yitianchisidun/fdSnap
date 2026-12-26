param(
    [Parameter(Mandatory=$true)][string]$Compiler,
    [Parameter(Mandatory=$true)][string]$Translation,
    [Parameter(Mandatory=$true)][string]$Out,
    [switch]$Probe
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$compilerPath=(Resolve-Path -LiteralPath $Compiler).Path
$isl=(Resolve-Path -LiteralPath $Translation).Path
if((Get-FileHash $compilerPath).Hash -ne '0A8757031B33777E4C9CBFFEE40F11A5062B36D25CBE144C1DB73B6102B80AD7'){throw 'Expected Inno Setup ISCC 6.7.3'}
if((Get-FileHash $isl).Hash -ne 'E0B0B350E2245F3C5E65586DFE43D574F6E7F06F2261149ABA284954B3FC9A8D'){throw 'Unexpected translation'}
$target=(New-Item -ItemType Directory -Path $Out -Force).FullName
$dir=(New-Item -ItemType Directory -Path (Join-Path $target ('iss-'+[guid]::NewGuid().ToString('N')))).FullName
$assets=@('fdSnap.png','fdSnap.ico','fdSans.ttf','fdSans-SemiBold.ttf','Lucide-LICENSE.txt','NotoSansSC-OFL.txt','back.png','move.png','type.png','undo.png','pen.png','mask.png','record.png','save.png','copy.png','screen.png','keys.png','folder.png','prefs.png')
$files=@('fdSnap.exe','fdSnap.TextReader.exe','fdSnap.Video.dll','THIRD_PARTY_NOTICES.txt')+@($assets | ForEach-Object {"assets\$_"})
$script=[IO.File]::ReadAllText("$PSScriptRoot\fdSnap.iss").Replace('..\assets\fdSnap.ico',"$root\assets\fdSnap.ico")
Copy-Item -LiteralPath "$PSScriptRoot\legacy-files.iss" -Destination $dir
$payload=foreach($file in $files){
    if(!(Test-Path -LiteralPath "$root\$file" -PathType Leaf)){throw "Missing $file"}
    $dest=if($file.StartsWith('assets\')){'{app}\assets'}else{'{app}'}
    'Source: "'+$root+'\'+$file+'"; DestDir: "'+$dest+'"; Flags: ignoreversion'
}
$checks=foreach($file in $files){"if Result='' then Result:=CheckFile(AddBackslash(Dir)+'$file');"}
$sha=foreach($file in $files){
    $name=Split-Path -Leaf $file
    $digest=(Get-FileHash -LiteralPath "$root\$file").Hash
    "ExtractTemporaryFile('$name');"
    "if Uppercase(GetSHA256OfFile(ExpandConstant('{tmp}\$name'))) <> '$digest' then Abort;"
}
$utf8Bom=[Text.UTF8Encoding]::new($true)
[IO.File]::WriteAllLines("$dir\checksums.iss",[string[]]$sha,$utf8Bom)
[IO.File]::WriteAllLines("$dir\preflight.iss",[string[]]$checks,$utf8Bom)
[IO.File]::WriteAllLines("$dir\payload.iss",[string[]]$payload,$utf8Bom)
[IO.File]::WriteAllText("$dir\fdSnap.iss",$script,$utf8Bom)
$argsList=@('/Q',"/DTranslation=$isl","/O$target")
if($Probe){$argsList+='/DProbe=1'}
& $compilerPath @argsList "$dir\fdSnap.iss"
if($LASTEXITCODE){throw "ISCC failed: $LASTEXITCODE"}
