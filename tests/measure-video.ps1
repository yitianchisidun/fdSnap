param(
    [Parameter(Mandatory=$true)][string]$Baseline,
    [Parameter(Mandatory=$true)][string]$Candidate,
    [ValidateRange(1,12)][int]$Repeats=3,
    [ValidateSet('720','native','60s','gif','compact')][string[]]$Cases=@('720','native','60s','gif')
)
# Two fresh processes per pair. Both executables render the same moving
# fixtures with the preview enabled. No desktop pixels, no real-time wait.
$ErrorActionPreference='Stop'
$paths=@((Resolve-Path -LiteralPath $Baseline).Path,(Resolve-Path -LiteralPath $Candidate).Path)
$root=Join-Path ([IO.Path]::GetTempPath()) ('fdSnap-record-'+[Guid]::NewGuid().ToString('N'))
Write-Host "Video samples in $root"
$data=foreach($test in $Cases){
    # Compact changes the encoder, keeping the source and preview identical.
    $scenarios=if($test -eq 'compact'){@(3,5)}else{
        $number=@{'720'=1;'native'=2;'60s'=3;'gif'=4}[$test]
        @($number,$number)
    }
    for($trial=1;$trial -le $Repeats;$trial++){
        foreach($position in 0,1){
            $id=($position+$trial-1)%2
            $dir=New-Item -Type Directory -Path "$root\$test-$trial-$id"
            $scenario=$scenarios[$id]
            $mode=if($test -eq 'compact' -and $id -eq 0){'60s'}else{$test}
            $p=Start-Process -FilePath $paths[$id] -ArgumentList "--test-$mode" -WorkingDirectory $dir.FullName -WindowStyle Hidden -PassThru
            $peak=0L;$commit=0L;$cpu=0
            try{
                $clock=[Diagnostics.Stopwatch]::StartNew()
                while(!$p.WaitForExit(5)){
                    if($clock.Elapsed.TotalSeconds -gt 180){$p.Kill();throw 'Video timeout'}
                    $p.Refresh()
                    $peak=[Math]::Max($peak,$p.PeakWorkingSet64)
                    $commit=[Math]::Max($commit,$p.PrivateMemorySize64)
                    $cpu=$p.TotalProcessorTime.TotalMilliseconds
                }
                $clock.Stop()
                if($p.ExitCode){throw "Recording failed with code $($p.ExitCode) for $test"}
            }finally{$p.Dispose()}
            $ext=if($test -eq 'gif'){'gif'}else{'mp4'}
            $file="$dir\synthetic-$scenario.$ext"
            $info=& ffprobe.exe -v error -of json -select_streams v:0 -show_entries stream=width,height,nb_frames,duration $file | ConvertFrom-Json
            $stream=$info.streams[0]
            $frames=@(120,48,1800,48,1800)[$scenario-1]
            $width=@(1280,956,1920,530,1920)[$scenario-1]
            $height=@(720,662,1080,314,1080)[$scenario-1]
            if($LASTEXITCODE -or [int]$stream.nb_frames -ne $frames -or
               $stream.width -ne $width -or $stream.height -ne $height){throw "Output changed for $test"}
            $row=[pscustomobject]@{Mode=$test;Run=$trial;Build=@('base','new')[$id];PeakMiB=[Math]::Round($peak/1MB,2);PrivateMiB=[Math]::Round($commit/1MB,2);CPUms=[int]$cpu;WallMs=$clock.ElapsedMilliseconds;Frames=$stream.nb_frames;Width=$stream.width;Height=$stream.height;Seconds=$stream.duration;Bytes=(Get-Item -LiteralPath $file).Length}
            Write-Host "$test $trial $id peak=$($row.PeakMiB) private=$($row.PrivateMiB) CPU=$($row.CPUms) wall=$($row.WallMs) bytes=$($row.Bytes)"
            $row
        }
        $pair=@(foreach($id in 0,1){(Get-FileHash -LiteralPath "$root\$test-$trial-$id\fdSnap-live-$($scenarios[$id]).png").Hash})
        if($pair[0] -ne $pair[1]){throw "Preview mismatch for $test"}
        if($test -eq 'gif'){
            $gifs=@(foreach($id in 0,1){(Get-FileHash -LiteralPath "$root\$test-$trial-$id\synthetic-4.gif").Hash})
            if($gifs[0] -ne $gifs[1]){throw 'GIF palette, timing or encoding changed'}
        }
    }
}
$data | Export-Csv -NoTypeInformation -LiteralPath "$root\metrics.csv"
$data | Group-Object Mode,Build | ForEach-Object {
    $n=$_.Count
    $values=[ordered]@{Case=$_.Name;Samples=$n}
    foreach($col in 'PeakMiB','PrivateMiB','CPUms','WallMs'){
        $v=@($_.Group.$col | Sort-Object)
        $values[$col+'Median']=($v[[int][Math]::Floor(($n-1)/2)]+$v[[int][Math]::Floor($n/2)])/2
        $values[$col+'P95']=$v[[int][Math]::Ceiling(.95*$n)-1]
    }
    [pscustomobject]$values
}
