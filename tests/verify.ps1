param([switch]$Formula,[switch]$Benchmark,[switch]$Video)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe=Join-Path $root 'fdSnap.exe'
function Invoke-SnapCheck([string]$Mode,[string]$Directory){
    $p=Start-Process -FilePath $exe -WorkingDirectory $Directory -ArgumentList $Mode -WindowStyle Hidden -PassThru
    $null=$p.Handle
    if(!$p.WaitForExit(180000)){$p.Kill();throw "Timeout $Mode"}
    if($null -eq $p.ExitCode){throw "No exit code from $Mode"}
    if($Mode -like '--bench-*'){
        if($p.ExitCode -lt 10){throw "Benchmark failed $Mode"}
        return $p.ExitCode
    }
    if($p.ExitCode){throw "Failed $Mode ($($p.ExitCode))"}
    Write-Output "PASS $Mode"
}
Invoke-SnapCheck '--self-test' $PSScriptRoot
& "$PSScriptRoot\verify-reader.ps1"
if($Formula -or (Test-Path -LiteralPath "$root\optional\lines\lines.onnx")){
    & "$PSScriptRoot\verify-reader-input.ps1"
}
Invoke-SnapCheck '--check-text' $PSScriptRoot
if($Formula -or (Test-Path -LiteralPath "$root\optional\lines\lines.onnx")){
    Invoke-SnapCheck '--check-math' $PSScriptRoot
    Invoke-SnapCheck '--check-fields' $PSScriptRoot
    Invoke-SnapCheck '--check-reader-cycle' $PSScriptRoot
}
$out=Join-Path ([IO.Path]::GetTempPath()) ('fdSnap-glass-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $out | Out-Null
Invoke-SnapCheck '--glass-sample' $out
Invoke-SnapCheck '--menu-sample' $out
Invoke-SnapCheck '--video-sample' $out
Invoke-SnapCheck '--settings-sample' $out
if(!(Test-Path -LiteralPath "$out\fdSnap-settings-6.png" -PathType Leaf)){
    throw 'Settings sample did not run. Check command-line argument handling.'
}
Invoke-SnapCheck '--border-sample' $out
Invoke-SnapCheck '--selection-test' $out
Invoke-SnapCheck '--snap-test' $out
Invoke-SnapCheck '--delivery-test' $out
Invoke-SnapCheck '--motion-test' $out
Invoke-SnapCheck '--features-test' $out
Invoke-SnapCheck '--shortcut-test' $out
Invoke-SnapCheck '--editor-test' $out
Invoke-SnapCheck '--surfaces-test' $out
Invoke-SnapCheck '--brush-test' $out
if($Video){
    $probe=(Get-Command ffprobe.exe -ErrorAction Stop).Source
    $decode=(Get-Command ffmpeg.exe -ErrorAction Stop).Source
    Invoke-SnapCheck '--test-gif' $out
    $gif=Join-Path $out 'synthetic-4.gif'
    if(!(Test-Path -LiteralPath $gif -PathType Leaf)){throw 'GIF recording did not produce a file.'}
    $meta=(& $probe -v error -count_frames -show_entries stream=width,height,nb_read_frames,duration -of json $gif | ConvertFrom-Json).streams[0]
    if($LASTEXITCODE -or $meta.nb_read_frames -ne 48 -or $meta.width -ne 530 -or $meta.height -ne 314 -or [Math]::Abs([double]$meta.duration-2) -gt .02){throw 'GIF frame count, size or timing'}
    & $decode -v error -xerror -i $gif -f null -
    if($LASTEXITCODE){throw 'GIF decode'}
    Write-Output "PASS GIF 530x314, 48 frames, 2 seconds and decode"
    Invoke-SnapCheck '--test-compact-gif' $out
    if((Get-FileHash $gif).Hash -ne (Get-FileHash "$out\synthetic-7.gif").Hash){throw 'GIF packed pixel mismatch'}
    $cases=@(
        @('--test-720',1,1280,720,60,120),
        @('--test-native',2,956,662,24,48),
        @('--test-60s',3,1920,1080,30,1800),
        @('--test-compact-odd',6,956,662,30,60),
        @('--test-cpu',10,640,360,30,60),
        @('--test-cpu-odd',11,956,662,24,48),
        @('--test-compact-fast',8,1920,1080,60,120),
        @('--test-compact-4k',9,3840,2160,60,30),
        @('--test-compact',5,1920,1080,30,1800)
    )
    foreach($case in $cases){
        Invoke-SnapCheck $case[0] $out
        $file=Join-Path $out ("synthetic-"+$case[1]+".mp4")
        $stream=(& $probe -v error -show_streams -select_streams v:0 -of json $file|ConvertFrom-Json).streams[0]
        if($stream.codec_name -ne 'h264' -or $stream.width -ne $case[2] -or $stream.height -ne $case[3] -or $stream.r_frame_rate -ne "$($case[4])/1" -or [int]$stream.nb_frames -ne $case[5]){throw "Wrong metadata: $file"}
        if($case[1] -in 5,6,8,9 -and $stream.profile -notlike '*Baseline*'){throw 'Unexpected fallback codec'}
        if($case[1] -eq 9 -and $stream.level -lt 52){throw 'Incorrect 4K60 AVC level'}
        $pts=@(& $probe -v error -select_streams v:0 -show_entries frame=best_effort_timestamp -of csv=p=0 $file | Where-Object {$_ -match '^[0-9]+'} | ForEach-Object {[int64]($_.Split(',')[0])})
        if($pts.Count -ne $case[5]){throw "Incorrect sample count"}
        for($i=1;$i -lt $pts.Count;$i++){if($pts[$i] -le $pts[$i-1]){throw "Non-monotonic PTS"}}
        & $decode -v error -xerror -i $file -f null -
        if($LASTEXITCODE){throw "Failed decode"}
        if($case[1] -in 2,6,11){
            $raw=Join-Path $out ('odd-size-'+$case[1]+'.gray')
            & $decode -v error -xerror -i $file -frames:v 1 -pix_fmt gray -f rawvideo $raw
            if($LASTEXITCODE){throw 'Decode odd-size chart'}
            $gray=[IO.File]::ReadAllBytes($raw)
            if($gray.Length -ne 956*662){throw 'Wrong chart size'}
            foreach($i in 12..540){
                $expected=255*($i%2)
                if([Math]::Abs($gray[380*956+$i]-$expected) -gt 55 -or
                   [Math]::Abs($gray[$i*956+571]-$expected) -gt 55){throw "Lost 1px line $i"}
            }
            if($gray[30*956+955] -gt 55 -or $gray[661*956+30] -gt 55){throw 'Wrong padding'}
            Write-Output "PASS native 955x661, 1px vertical and horizontal strokes and edge padding"
        }
        Write-Output "PASS H.264 $($stream.width)x$($stream.height) $($stream.r_frame_rate) fps, $($pts.Count) frames, timestamps and decode"
    }
}
# Check distribution by copying just the EXE. Compare full rendered frames,
# so a missing glyph cannot pass merely because drawing returned success.
$single=New-Item -ItemType Directory -Path (Join-Path $out 'standalone')
$exe=Join-Path $single.FullName 'fdSnap-standalone.exe'
Copy-Item -LiteralPath "$root\fdSnap.exe" -Destination $exe
Invoke-SnapCheck '--selection-test' $single.FullName
Invoke-SnapCheck '--settings-sample' $single.FullName
Invoke-SnapCheck '--check-text' $PSScriptRoot
if($Formula -or (Test-Path -LiteralPath "$root\optional\lines\lines.onnx")){
    Invoke-SnapCheck '--check-math' $PSScriptRoot
    Invoke-SnapCheck '--check-fields' $PSScriptRoot
    Invoke-SnapCheck '--check-reader-cycle' $PSScriptRoot
}
foreach($frame in 'selection','snap-window','snap-panel','snap-element','settings-0','settings-1'){
    $file="fdSnap-$frame.png"
    if((Get-FileHash -LiteralPath "$out\$file").Hash -ne (Get-FileHash -LiteralPath "$single\$file").Hash){
        throw "Standalone rendering differs for $file"
    }
}
if($Video){
    Invoke-SnapCheck '--test-720' $single.FullName
    & $decode -v error -xerror -i "$single\synthetic-1.mp4" -f null -
    if($LASTEXITCODE){throw 'Standalone video decode'}
}
$exe=Join-Path $root 'fdSnap.exe'
Write-Output "PASS standalone EXE, matching toolbar, snap and preferences frames"
Write-Output "Synthetic samples in $out"
if($Benchmark){
    $png=@(1..20 | ForEach-Object {Invoke-SnapCheck '--bench-png' $out}) | Sort-Object
    Write-Output "PNG 1080p median $(($png[9]+$png[10])/2) us, P95 $($png[18]) us"
    $runs=@(1..20 | ForEach-Object {Invoke-SnapCheck '--bench-glass' $out}) | Sort-Object
    Write-Output "400 rebuilds / batch, 20 batches. Median batch mean $(($runs[9]+$runs[10])/2) us, P95 batch mean $($runs[18]) us"
}
