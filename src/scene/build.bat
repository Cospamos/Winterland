@echo off
rem WinterlandScene.exe -> build\
setlocal
cd /d "%~dp0"
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
where cl >nul 2>nul || for /f "delims=" %%i in ('vswhere.exe -latest -products * -property installationPath') do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist ..\..\build mkdir ..\..\build
rc /nologo /fo ..\..\build\scene.res scene.rc || exit /b 1
cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W3 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS scene.cpp /Fo..\..\build\scene.obj /Fe..\..\build\WinterlandScene.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:scene.manifest /MANIFESTUAC:NO ..\..\build\scene.res d3d11.lib dxgi.lib d3dcompiler.lib windowscodecs.lib ole32.lib oleaut32.lib oleacc.lib user32.lib gdi32.lib shell32.lib advapi32.lib || exit /b 1
