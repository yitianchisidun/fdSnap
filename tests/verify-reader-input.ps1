# Exercise the release worker through its real binary protocol. No user data.
$ErrorActionPreference='Stop'
$file=Join-Path (Split-Path -Parent $PSScriptRoot) 'fdSnap.TextReader.exe'
function Test-ReaderRejection([string]$Mode,[int]$Width,[int]$Height,[int]$Bytes,[int]$Expected){
    $config=[Diagnostics.ProcessStartInfo]::new($file,$Mode)
    $config.UseShellExecute=$false
    $config.CreateNoWindow=$true
    $config.RedirectStandardInput=$config.RedirectStandardOutput=$true
    $worker=[Diagnostics.Process]::Start($config)
    try{
        $writer=[IO.BinaryWriter]::new($worker.StandardInput.BaseStream)
        $writer.Write($Width)
        if($Bytes -ge 0){
            $writer.Write($Height)
            if($Bytes){$writer.Write([byte[]]::new($Bytes))}
        }
        $writer.Close()
        if(!$worker.WaitForExit(8000)){
            $worker.Kill()
            throw "Reader timeout on malformed input $Mode $Width x $Height"
        }
        if($worker.ExitCode -ne $Expected -or $worker.StandardOutput.BaseStream.ReadByte() -ne -1){
            throw "Reader returned data or unexpected status $($worker.ExitCode) on $Mode $Width x $Height"
        }
    }finally{$worker.Dispose()}
}
Test-ReaderRejection '' 320 0 -1 4
Test-ReaderRejection '' 0 30 0 2
Test-ReaderRejection '' -1 200 0 2
Test-ReaderRejection '' 2147483647 2147483647 0 2
Test-ReaderRejection '' 41 29 4755 4
Test-ReaderRejection '' 1920 1080 27 4
Test-ReaderRejection '--invalid' 60 90 0 2
Test-ReaderRejection '--gray' 1200 1000 0 2
Test-ReaderRejection '--gray' 1920 1080 19 4
Test-ReaderRejection '--formula' 4096 4096 0 2
Test-ReaderRejection '--formula' 91 12 17 4
Test-ReaderRejection '--formula' 30 32 3840 3
"PASS reader protocol, 12 invalid or empty inputs, bounded exit with no output"
