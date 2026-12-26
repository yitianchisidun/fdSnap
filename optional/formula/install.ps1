# Optional offline formula add-on for fdSnap. Installs into this directory only.
$ErrorActionPreference = 'Stop'
$python = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Python\PythonCore\3.12\InstallPath').ExecutablePath
if(!(Test-Path -LiteralPath $python)){throw "Requires Python 3.12 x64 for this Windows user."}
$lib=Join-Path $PSScriptRoot 'lib'
$models=Join-Path $PSScriptRoot 'models'
if(!(Test-Path -LiteralPath $lib)){
    $stage=Join-Path $PSScriptRoot ('staging-'+[Guid]::NewGuid().ToString('N'))
    & $python -I -m pip install --only-binary=:all: --target $stage 'rapid-latex-ocr==0.0.9' 'numpy==1.26.4' 'tokenizers==0.21.4' 'chardet==5.2.0' 'onnxruntime==1.32.0' 'opencv-python==4.11.0.86' 'requests==2.32.5' 'PyYAML==6.0.5' 'pillow==13.0.0'
    if($LASTEXITCODE){throw "Python package installation failed. See $stage"}
    Rename-Item -LiteralPath $stage -NewName 'lib'
}
New-Item -ItemType Directory -Path $models -Force | Out-Null
$files=@{
 'decoder.onnx'='BD695497BF1B22279B7626F5916C79226E1E244C84355F8DA7EDFD2D921D0072'
 'encoder.onnx'='01BF5DC25539CA0CD5B1BD29296EA495977A6BA5F629DC4178277809D26E5E7D'
 'image_resizer.onnx'='E0B075C39700F64D50400F39C8FC186BBB3B5D84D31864008313F376603ACA9D'
 'tokenizer.json'='1DC27B18D6A518D0D5FF3F4BB7BD98521FE80AD39E5B2A246D4109F1BB9D5019'
}
foreach($name in $files.Keys){
    $target=Join-Path $models $name
    if(!(Test-Path -LiteralPath $target)){
        $temp=$target+'.'+[Guid]::NewGuid().ToString('N')
        Invoke-WebRequest -UseBasicParsing -Uri "https://github.com/RapidAI/RapidLaTeXOCR/releases/download/v0.0.0/$name" -OutFile $temp
        if((Get-FileHash -LiteralPath $temp -Algorithm SHA256).Hash -ne $files[$name]){throw "Hash mismatch: $name"}
        Rename-Item -LiteralPath $temp -NewName $name
    }
    if((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $files[$name]){throw "Unexpected file: $name"}
}
Write-Output 'Model checksums verified.'
