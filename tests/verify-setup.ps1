param(
    [Parameter(Mandatory=$true)][string]$Compiler,
    [Parameter(Mandatory=$true)][string]$Translation,
    [Parameter(Mandatory=$true)][string]$LegacyFiles,
    [Parameter(Mandatory=$true)][string]$Work
)
# Use a Dark-extracted File directory, never an installed app directory.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$fixture=(Resolve-Path -LiteralPath $LegacyFiles).Path
$target=New-Item -ItemType Directory -Path (Join-Path $Work ('upgrade-'+[Guid]::NewGuid().ToString('N')))
$dest=$target.FullName
$dir=New-Item -ItemType Directory -Path "$dest\fixture"
New-Item -ItemType Directory -Path "$dir\assets","$dest\future" | Out-Null
Copy-Item -LiteralPath "$env:WINDIR\System32\notepad.exe" -Destination "$dest\future\fdSnap.exe"
$names=@{'fdSnap.exe'='Main';'fdSnap.TextReader.exe'='Reader';'fdSnap.Video.dll'='Video';'THIRD_PARTY_NOTICES.txt'='Notices'}
$hashes=@{}
foreach($line in Get-Content -LiteralPath "$root\installer\legacy-files.iss"){
    if($line -notmatch "StageKnown\(Dir, '([^']+)'"){continue}
    $file=$Matches[1]
    $id=if($names[$file]){$names[$file]}else{'asset_'+(Split-Path -Leaf $file).Replace('-','_').Replace('.','_')}
    Copy-Item -LiteralPath "$fixture\$id" -Destination "$dir\$file"
    $hashes[$file]=(Get-FileHash -LiteralPath "$dir\$file").Hash
}
if($hashes.Count -ne 22){throw 'Incomplete legacy payload'}
& "$root\installer\build-exe.ps1" -Compiler $Compiler -Translation $Translation -Out $dest -Probe
function Invoke-FdSnapProbe([string]$Staged,[string]$Writable){
    $p=Start-Process -FilePath "$dest\fdSnap-probe.exe" -ArgumentList '/VERYSILENT /NORESTART /SUPPRESSMSGBOXES' -WindowStyle Hidden -Wait -PassThru
    if($p.ExitCode -ne 1){throw "Probe did not abort at the validation step: $($p.ExitCode)"}
    $results=Get-Content -LiteralPath "$dest\probe.txt" -Encoding Default
    foreach($expected in @('legacy=1',"writable=$Writable",'mismatch=1','newer=1',"staged=$Staged",'restored=1','verified=22')){
        if($expected -notin $results){throw "Missing $expected. $results"}
    }
    if($results[0] -ne 'previous='){
        $path=$results[0].Substring(9)
        if("wizard=$path" -notin $results){throw 'Wrong default directory'}
        $tasks=($results | Where-Object {$_ -like 'tasks=*'})
        if((('login=1' -in $results) -ne $tasks.Contains('startup')) -or (('desktop=1' -in $results) -ne $tasks.Contains('desktop'))){throw 'Wrong shortcut defaults'}
    }
    foreach($file in $hashes.Keys){
        if((Get-FileHash -LiteralPath "$dir\$file").Hash -ne $hashes[$file]){throw "Restore mismatch $file"}
    }
    if(Get-ChildItem -LiteralPath $dir -Recurse -Filter '*.fdSnap-prev-*'){throw 'Temporary file left behind'}
    "PASS setup dry run, 22 digests, previous location, shortcuts, downgrade check, staged=$Staged"
}
Invoke-FdSnapProbe '22' '1'
$locked=[IO.File]::Open("$dir\assets\undo.png",'Open','Read','Read')
try{Invoke-FdSnapProbe 'blocked' '0'}finally{$locked.Dispose()}
