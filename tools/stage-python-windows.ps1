param([Parameter(Mandatory)][string]$Windows,[Parameter(Mandatory)][string]$Python)
$ErrorActionPreference='Stop'
$homeDir=Split-Path (Resolve-Path -LiteralPath $Python).Path
$dest=Join-Path (Resolve-Path -LiteralPath $Windows).Path 'SOMA\runtime'
if(!(Test-Path "$homeDir\python312.dll")){throw 'Package from the Windows x64 Python 3.12 installation.'}
if(!(Test-Path "$Windows\Rushyard\Binaries\Win64\Rushyard.exe")){throw 'Stage the Win64 game first.'}
New-Item -ItemType Directory -Force -Path "$dest\Lib\site-packages","$dest\DLLs" | Out-Null
foreach($file in 'python.exe','python3.dll','python312.dll','LICENSE.txt','vcruntime140.dll','vcruntime140_1.dll'){
    Copy-Item -LiteralPath "$homeDir\$file" -Destination "$dest\$file"
}
foreach($folder in 'Lib','DLLs'){
    & robocopy.exe "$homeDir\$folder" "$dest\$folder" /E /XJ /R:1 /W:1 /NFL /NDL /NJH /NJS /XD site-packages __pycache__ test idlelib tkinter turtledemo ensurepip /XF *.pdb *.pyc
    if($LASTEXITCODE -gt 7){throw "Python copy failed for $folder"}
}
& "$dest\python.exe" -I -B -c "import sys,struct,ctypes,ssl,multiprocessing;assert sys.version_info[:2]==(3,12) and struct.calcsize('P')==8;print(sys.prefix)"
if($LASTEXITCODE -ne 0){throw 'Bundled Python check failed'}
