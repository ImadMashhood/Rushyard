@echo off
setlocal
cd /d "%~dp0"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VSFILE=%TEMP%\ry-vs-%RANDOM%-%RANDOM%.txt"
"%VSWHERE%" -latest -products * -version "[17.14,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%VSFILE%"
set "VSDIR="
set /p VSDIR=<"%VSFILE%"
del "%VSFILE%"
if not defined VSDIR goto novs
call "%VSDIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 goto failed
:build
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build-friends.ps1" %*
if errorlevel 1 goto failed
echo Success. Share the verified ZIP shown above.
pause
exit /b 0
:novs
echo Visual Studio 2022 17.14 with C++ tools is required.
:failed
echo Build or verification failed. Do not distribute an unverified package.
pause
exit /b 1
