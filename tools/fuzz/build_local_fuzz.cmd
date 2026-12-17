@echo off
setlocal
set "RF_VS_ROOT=%VSINSTALLDIR%"
if not defined RF_VS_ROOT if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
    for /f "usebackq delims=" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "RF_VS_ROOT=%%V"
)
if "%RF_VS_ROOT:~-1%"=="\" set "RF_VS_ROOT=%RF_VS_ROOT:~0,-1%"
if not defined RF_FUZZ_VCVARS64 if defined RF_VS_ROOT set "RF_FUZZ_VCVARS64=%RF_VS_ROOT%\VC\Auxiliary\Build\vcvars64.bat"
if not defined RF_FUZZ_CMAKE if defined RF_VS_ROOT set "RF_FUZZ_CMAKE=%RF_VS_ROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not defined RF_FUZZ_VCVARS64 exit /b 2
if not defined RF_FUZZ_CMAKE exit /b 3
call "%RF_FUZZ_VCVARS64%" >nul
if errorlevel 1 exit /b 2
set "RF_FUZZ_BUILD=%~dp0..\..\work\local_fuzz_candidate\build"
"%RF_FUZZ_CMAKE%" -S "%~dp0." -B "%RF_FUZZ_BUILD%" -A x64
if errorlevel 1 exit /b 3
"%RF_FUZZ_CMAKE%" --build "%RF_FUZZ_BUILD%" --config Release --parallel 4
exit /b %errorlevel%
