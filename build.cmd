@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
 for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
)
if not exist build\v0.9.0-alpha.1 mkdir build\v0.9.0-alpha.1
cl /nologo /std:c++20 /utf-8 /EHsc /MT tools\shaders.cpp /Fo:build\shaders.obj /Fe:build\shaders.exe /link d3dcompiler.lib
if errorlevel 1 exit /b 1
build\shaders.exe
if errorlevel 1 exit /b 1
rc /nologo /fo build\keys.res src\keys.rc
if errorlevel 1 exit /b 1
copy /y Anime4K-LICENSE.txt build\v0.9.0-alpha.1\Anime4K-LICENSE.txt >nul
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /W4 /DUNICODE /D_UNICODE /DNOMINMAX src\main.cpp build\keys.res /Fo:build\main.obj /Fe:build\v0.9.0-alpha.1\VitaLink.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib ole32.lib mfplat.lib mf.lib mfreadwrite.lib mfuuid.lib propsys.lib d3d11.lib d3dcompiler.lib dxgi.lib dwmapi.lib winmm.lib
