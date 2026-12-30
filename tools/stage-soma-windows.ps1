param([Parameter(Mandatory)][string]$Windows)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dest=Join-Path (Resolve-Path -LiteralPath $Windows).Path 'SOMA'
if(!(Test-Path -LiteralPath "$Windows\Rushyard\Binaries\Win64\Rushyard.exe")){throw 'Stage the Win64 game first.'}
foreach($dir in 'tools\field','art\Field\Controller','Training\releases\tackle-01'){
    New-Item -ItemType Directory -Path "$dest\$dir" -Force | Out-Null
}
$workerFiles=@('windows_worker.py','cuda_check.py','contact.py','field.py','accelerated.py','prepare-graphs.py','single.py','triple.py','air_read.py','defender.py','equipment.py','landing.py','flight.py','recovery.py','rise.py','rise_track.py','recover_step.py','recover_step.cpp','fast_scan.py','scan.cpp','requirements-windows.txt')
foreach($file in $workerFiles){
    Copy-Item -LiteralPath "$root\tools\field\$file" -Destination "$dest\tools\field"
}
Get-ChildItem -LiteralPath "$root\art\Field\Controller" -File | Copy-Item -Destination "$dest\art\Field\Controller"
foreach($file in 'art\Field\stance.npy','Training\releases\tackle-01\wrap.npz'){
    Copy-Item -LiteralPath "$root\$file" -Destination "$dest\$file"
}
if((Get-FileHash "$root\art\Field\Controller\unified_pipeline.onnx").Hash -ne (Get-FileHash "$dest\art\Field\Controller\unified_pipeline.onnx").Hash){ throw 'Model copy mismatch.' }
Copy-Item -LiteralPath "$root\tools\field\requirements-win64.lock" -Destination "$dest\requirements-win64.lock"
Copy-Item -LiteralPath "$root\tools\field\START-HERE-WINDOWS.txt" -Destination "$Windows\START-HERE.txt"
