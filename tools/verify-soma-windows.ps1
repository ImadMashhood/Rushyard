param([Parameter(Mandatory)][string]$Windows)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Windows).Path
$python="$root\SOMA\runtime\python.exe"
foreach($file in 'Rushyard.exe','Rushyard\Binaries\Win64\Rushyard.exe','Rushyard\Binaries\Win64\rushyard-link.exe','SOMA\runtime\python.exe','SOMA\tools\field\windows_worker.py','SOMA\tools\field\recover_step.dll','SOMA\tools\field\scan.dll','SOMA\art\Field\Controller\unified_pipeline.onnx','SOMA\art\Field\Controller\LICENSE.pdf','SOMA\art\Field\Controller\NOTICE.txt','SOMA\Training\releases\tackle-01\wrap.npz'){
    if(!(Test-Path -LiteralPath "$root\$file")){throw "Missing $file"}
}
foreach($dir in @($root,"$root\Rushyard\Binaries\Win64","$root\SOMA\runtime")){
    foreach($dll in 'msvcp140.dll','msvcp140_2.dll','vcruntime140.dll','vcruntime140_1.dll'){
        if(!(Test-Path -LiteralPath "$dir\$dll")){throw "Missing $dll in $dir"}
    }
}
& $python -I -B -c "import numpy,scipy,mujoco,onnxruntime as ort; assert 'CPUExecutionProvider' in ort.get_available_providers()"
if($LASTEXITCODE -ne 0){throw 'Runtime incomplete.'}
$run=Join-Path ([IO.Path]::GetTempPath()) ('Rushyard-CPU-Test-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$log=Join-Path $run 'game.log'
Write-Output "Testing CPU build. See $log"
$proc=Start-Process -FilePath "$root\Rushyard.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList "-unattended -FrontCheck -windowed -ResX=960 -ResY=540 -UserDir=""$run"" -abslog=""$log"""
if(!$proc.WaitForExit(180000)){throw "Startup test timed out. See $log"}
$trace=Get-Content -LiteralPath $log -Raw
$worker=Get-Content -Path "$run\Saved\Logs\SOMA-*.log" -Raw
if($proc.ExitCode -ne 0 -or $trace -notmatch 'SOMA CPU warmup confirmed: [1-9][0-9]* CPU operations' -or $trace -notmatch 'FrontCheck complete failures=0' -or $trace -match 'SOMA transfer failed|SOMA physics worker could not|invalid solver response|SOMA recovery .*failed' -or $worker -notmatch 'SOMA native recovery True' -or $worker -notmatch 'SOMA native scan True'){
    throw "Launch or gameplay check failed. See $log"
}
Write-Output 'SOMA CPU, native scans and menu tests passed.'

