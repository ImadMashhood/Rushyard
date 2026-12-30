param([Parameter(Mandatory)][string]$Windows,
      [string]$Redist="$([Environment]::GetFolderPath('ProgramFilesX86'))\Microsoft Visual Studio\2022\BuildTools\VC\Redist\MSVC\14.44.35112\x64\Microsoft.VC143.CRT")
$ErrorActionPreference='Stop'
$base=(Resolve-Path -LiteralPath $Windows).Path
foreach($dir in @($base,"$base\Rushyard\Binaries\Win64","$base\SOMA\runtime")){
    if(!(Test-Path -LiteralPath $dir)){ throw "Missing game directory $dir" }
    foreach($dll in 'msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','msvcp140_atomic_wait.dll','msvcp140_codecvt_ids.dll','vcruntime140.dll','vcruntime140_1.dll','vcruntime140_threads.dll','concrt140.dll'){
        $file=Join-Path $Redist $dll
        Copy-Item -LiteralPath $file -Destination $dir -Force
        if((Get-FileHash -LiteralPath "$dir\$dll").Hash -ne (Get-FileHash -LiteralPath $file).Hash){throw "Bad runtime copy in $dir"}
    }
}

