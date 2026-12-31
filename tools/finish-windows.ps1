param([Parameter(Mandatory)][string]$Windows,
      [Parameter(Mandatory)][string]$Python,
      [string]$Redist)
$ErrorActionPreference='Stop'
$Windows=(Resolve-Path -LiteralPath $Windows).Path
$Python=(Resolve-Path -LiteralPath $Python).Path
$runtime="$Windows\SOMA\runtime"
$site="$runtime\Lib\site-packages"
if(Test-Path -LiteralPath $site){throw 'Use a fresh Windows staging directory to avoid mixing CPU and GPU runtime files.'}
& "$PSScriptRoot\stage-soma-windows.ps1" -Windows $Windows
& "$PSScriptRoot\stage-python-windows.ps1" -Windows $Windows -Python $Python
& $Python -I -m pip install --target $site --only-binary=:all: --no-compile --require-hashes -r "$Windows\SOMA\requirements-win64.lock"
if($LASTEXITCODE){throw 'Portable dependency installation failed'}
if($Redist){& "$PSScriptRoot\stage-msvc-windows.ps1" -Windows $Windows -Redist $Redist}
else{& "$PSScriptRoot\stage-msvc-windows.ps1" -Windows $Windows}
$worker="$Windows\SOMA\tools\field"
& "$runtime\python.exe" -I -B -c "import runpy,sys;sys.path.insert(0,sys.argv[1]);runpy.run_module('fast_scan',run_name='__main__')" $worker
if($LASTEXITCODE){throw 'Run from an x64 Visual Studio developer shell to build scan.dll'}
& "$runtime\python.exe" -I -B -c "import runpy,sys;sys.path.insert(0,sys.argv[1]);runpy.run_module('recover_step',run_name='__main__')" $worker
if($LASTEXITCODE){throw 'Native recovery build failed'}
& "$PSScriptRoot\verify-soma-windows.ps1" -Windows $Windows

