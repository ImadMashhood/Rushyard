param([string]$UE=$env:UE_ROOT, [string]$Python, [string]$Redist)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Set-Location -LiteralPath $root
if (!$UE) {
    foreach ($dir in @("$env:USERPROFILE\Epic Games\UE_5.9","$env:ProgramFiles\Epic Games\UE_5.9","D:\Epic Games\UE_5.9")) {
        if(Test-Path -LiteralPath "$dir\Engine\Build\BatchFiles\RunUAT.bat") { $UE=$dir; break }
    }
}
$uat="$UE\Engine\Build\BatchFiles\RunUAT.bat"
if(!(Test-Path -LiteralPath $uat)){throw 'Set UE_ROOT to the Windows UE_5.9 folder or pass -UE with its path.'}
if (!$Python) {
    if (Get-Command py.exe -ErrorAction SilentlyContinue) {
        $Python=(& py.exe -3.12 -c "import sys;print(sys.executable)")
    }
    if (!$Python) { $Python=(Get-Command python.exe).Source }
}
& $Python -c "import sys,struct,pip; assert sys.version_info[:2]==(3,12) and struct.calcsize('P')==8"
if($LASTEXITCODE){throw 'Requires 64-bit Python 3.12 with pip on the build machine.'}
if (!$Redist) {
    $Redist=Get-ChildItem -Path "$env:VCINSTALLDIR\Redist\MSVC\14.44.*\x64\Microsoft.VC143.CRT" -Directory |
        Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (!$Redist -or !(Test-Path "$Redist\msvcp140.dll")) {throw 'Supply -Redist with the x64 VC143 CRT directory.'}
if(!(Get-Command cargo.exe -ErrorAction SilentlyContinue)){throw 'Install stable Rust with Cargo on the build PC.'}
$project=(Resolve-Path '.\Unreal\Rushyard\Rushyard.uproject').Path
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss'
$archive=Join-Path $root "Builds\Friends-$stamp"
$windows=Join-Path $archive 'Windows'
$bin='Rushyard\Binaries\Win64'
New-Item -Type Directory -Path $archive | Out-Null
Write-Host "Staging in $archive"
& cargo.exe build --locked --release --manifest-path tools/match-link/Cargo.toml --target-dir tools/match-link/target
if($LASTEXITCODE){throw 'Multiplayer helper failed to build.'}
$options=@('BuildCookRun',"-project=$project",'-nop4','-platform=Win64','-clientconfig=Development',
    '-build','-cook','-stage','-pak','-package','-prereqs','-archive',"-archivedirectory=$archive",
    '-map=/Engine/Maps/Entry','-unattended','-utf8output','-ubtargs=-Compiler=VisualStudio2022')
& $uat @options
if($LASTEXITCODE){throw 'Win64 build or cooking failed.'}
Copy-Item -LiteralPath 'tools\match-link\target\release\rushyard-link.exe' -Destination "$windows\$bin\rushyard-link.exe"
& "$PSScriptRoot\finish-windows.ps1" -Windows $windows -Python $Python -Redist $Redist
if($LASTEXITCODE){throw 'Runtime staging failed.'}
$pending=Join-Path $archive 'unverified.zip'
$final=Join-Path $archive "Rushyard-Win64-$stamp.zip"
$test=Join-Path $archive 'Extracted'
& $Python "$PSScriptRoot\friends_archive.py" $windows $pending $test
if($LASTEXITCODE){throw 'Archive validation failed.'}
& "$PSScriptRoot\verify-soma-windows.ps1" -Windows $test
& $Python "$PSScriptRoot\match-link\check_windows.py" $test
if($LASTEXITCODE){throw 'Draft or Kickoff relay check failed. Do not distribute this ZIP.'}
Move-Item -LiteralPath $pending -Destination $final
(Get-FileHash -LiteralPath $final).Hash | Set-Content -Encoding ASCII -LiteralPath "$final.sha256"
Write-Host "Verified friend package: $final"
