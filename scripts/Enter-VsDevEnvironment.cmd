@echo off
rem Do not use setlocal: the caller needs the Visual Studio environment.
set "ANYFSE_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%ANYFSE_VSWHERE%" (
    echo Visual Studio Installer vswhere.exe was not found. 1>&2
    exit /b 1
)
set "ANYFSE_VSINSTALL="
for /f "usebackq tokens=*" %%i in (`call "%ANYFSE_VSWHERE%" -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "ANYFSE_VSINSTALL=%%i"
if not defined ANYFSE_VSINSTALL (
    echo Visual Studio 2022 with the C++ toolset was not found. 1>&2
    exit /b 1
)
call "%ANYFSE_VSINSTALL%\Common7\Tools\VsDevCmd.bat" %*
exit /b %errorlevel%
