param(
    [Parameter(Mandatory=$true)][string]$Baseline,
    [string]$Candidate=(Join-Path (Split-Path -Parent $PSScriptRoot) 'fdSnap.exe')
)
# Run a known local 0.2.4 or later build, with its matching assets and libraries.
# Timings cover drawPrefs and GdiFlush. CPU and working set are process samples.
$ErrorActionPreference='Stop'
$old=(Resolve-Path -LiteralPath $Baseline).Path
$new=(Resolve-Path -LiteralPath $Candidate).Path
$root=Join-Path ([IO.Path]::GetTempPath()) ('fdSnap-metrics-'+[Guid]::NewGuid().ToString('N'))
$report=foreach($i in 1..8){
    $base=$i%4 -eq 1 -or $i%4 -eq 0
    $path=if($base){$old}else{$new}
    $dir=New-Item -ItemType Directory -Path (Join-Path $root "$i")
    $p=Start-Process -FilePath $path -ArgumentList '--motion-test' -WorkingDirectory $dir.FullName -WindowStyle Hidden -PassThru
    $peak=0;$cpu=0
    try{
        while(!$p.WaitForExit(12)){
            $p.Refresh()
            $peak=[Math]::Max($peak,$p.PeakWorkingSet64)
            $cpu=$p.TotalProcessorTime.TotalMilliseconds
        }
        if($p.ExitCode){throw "Motion test failed ($($p.ExitCode))"}
    }finally{$p.Dispose()}
    $info=Get-Content -LiteralPath (Join-Path $dir.FullName 'motion-times.txt') -Raw
    if($info -notmatch '995x638 315 frames median (\d+) us P95 (\d+) us'){throw 'Unexpected sample sequence'}
    $row=[ordered]@{Trial=$i;Version=(Get-Item -LiteralPath $path).VersionInfo.ProductVersion
        MedianUs=[int]$Matches[1];P95Us=[int]$Matches[2];CPUms=[int]$cpu
        PeakMiB=[math]::Round($peak/1MB,1);FirstUs=$null;HoldP95Us=$null;FirstPageUs=$null;VideoPageUs=$null;BackUs=$null}
    $trace=Join-Path $dir.FullName 'motion-costs.bin'
    if(Test-Path -LiteralPath $trace){
        $bytes=[IO.File]::ReadAllBytes($trace)
        if($bytes.Length -ne 315*8){throw 'Invalid frame timings'}
        $t=@(0..314|ForEach-Object {[BitConverter]::ToInt64($bytes,$_ * 8)})
        $row.FirstUs=$t[0]
        $row.HoldP95Us=@($t[12..63]|Sort-Object)[49]
        $row.FirstPageUs=$t[85];$row.VideoPageUs=$t[182];$row.BackUs=$t[267]
    }
    [pscustomobject]$row
}
$report|Export-Csv -NoTypeInformation -LiteralPath (Join-Path $root 'results.csv')
$report
Write-Verbose "Samples in $root"
