param(
    [string]$Exe=(Join-Path (Split-Path -Parent $PSScriptRoot) 'fdSnap.exe'),
    [string]$Baseline,
    [ValidateRange(1,100)][int]$Runs=5
)
# Use isolated build directories so an unrelated running app cannot get
# included. Sample both working sets in the same polling interval. Shared
# pages may be counted twice. Summing historical peaks would overstate it.
$ErrorActionPreference='Stop'
function Measure-ReaderCycle([string]$File,[int]$Index,[string]$Variant){
    $path=(Resolve-Path -LiteralPath $File).Path
    $reader=(Resolve-Path -LiteralPath (Join-Path (Split-Path -Parent $path) 'fdSnap.TextReader.exe')).Path
    $watch=[Diagnostics.Stopwatch]::StartNew()
    $p=Start-Process -FilePath $path -ArgumentList '--check-reader-cycle' -PassThru -WindowStyle Hidden
    try{
        $null=$p.Handle
        $main=$child=$peak=0L
        while(!$p.WaitForExit(10)){
            if($watch.ElapsedMilliseconds -gt 45000){
                $p.Kill()
                throw 'Reader lifecycle check timed out'
            }
            $p.Refresh()
            try{
                $ws=$p.WorkingSet64
                $main=[Math]::Max($main,$p.PeakWorkingSet64)
            }catch [InvalidOperationException]{continue}
            $other=0L
            foreach($task in [Diagnostics.Process]::GetProcessesByName('fdSnap.TextReader')){
                try{
                    if($task.MainModule.FileName -ne $reader){continue}
                    $other+=$task.WorkingSet64
                    $child=[Math]::Max($child,$task.PeakWorkingSet64)
                }catch [InvalidOperationException]{}catch [ComponentModel.Win32Exception]{}finally{$task.Dispose()}
            }
            $peak=[Math]::Max($peak,[long]($ws+$other))
        }
        if($p.ExitCode -ne 0){throw "Reader lifecycle check failed ($($p.ExitCode))"}
        if(!$child){throw 'Did not observe a matching worker. Use the built EXE and its matching reader.'}
        [pscustomobject]@{
            Version=$Variant
            Run=$Index
            MainMiB=[Math]::Round($main/1MB,1)
            ReaderMiB=[Math]::Round($child/1MB,1)
            CombinedMiB=[Math]::Round($peak/1MB,1)
            CycleMs=$watch.ElapsedMilliseconds
        }
    }finally{$p.Dispose()}
}
foreach($i in 1..$Runs){
    if($Baseline -and $i%2 -eq 0){Measure-ReaderCycle $Baseline $i 'base'}
    Measure-ReaderCycle $Exe $i 'new'
    if($Baseline -and $i%2 -eq 1){Measure-ReaderCycle $Baseline $i 'base'}
}
