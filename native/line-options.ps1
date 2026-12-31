# Shared by the native build and the isolated recognition tests.
function Get-FdLineArguments([string]$Root){
    $model=Join-Path $Root 'optional\lines\lines.onnx'
    if(!(Test-Path -LiteralPath $model)){return}
    if((Get-FileHash -LiteralPath $model).Hash -ne '81F1D266B266B64F31462A62A975F611FA1D1C9332C24344F8E50CFE39CEF188'){
        throw 'Unexpected line model. Rebuild it from the pinned source.'
    }
    $core=Join-Path $Root 'fdSnap.LineCore.dll'
    if(Test-Path -LiteralPath $core){
        '/unsafe+'
        '/define:LINE_KERNEL'
        "/resource:$core,fdSnap.LineKernel"
        "$Root\native\LineKernel.cs"
    }
    '/define:LOCAL_LINES'
    "/reference:$env:windir\System32\WinMetadata\Windows.AI.winmd"
    "/resource:$model,fdSnap.Lines"
    "/resource:$Root\THIRD_PARTY_NOTICES.txt,fdSnap.Notices"
    '/reference:System.Drawing.dll'
    "$Root\native\FieldReader.cs"
    "$Root\native\PrintedSymbols.cs"
    "$Root\native\MathReader.cs"
    "$Root\native\LineLayout.cs"
    "$Root\native\LocalLines.cs"
}
