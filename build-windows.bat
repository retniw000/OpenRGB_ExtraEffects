@echo off
REM -----------------------------------------------------------------
REM  Build OpenRGBExtraEffectsPlugin.dll on Windows.
REM  Run from "x64 Native Tools Command Prompt for VS 2022".
REM  Needs Qt 6.8.x for MSVC 2022 64-bit (same as OpenRGB 1.x) and git.
REM  Usage: build-windows.bat C:\Qt\6.8.3\msvc2022_64
REM -----------------------------------------------------------------
setlocal
if "%~1"=="" (
    echo Usage: build-windows.bat ^<path to Qt msvc2022_64 folder^>
    exit /b 1
)
set QTDIR=%~1
set PATH=%QTDIR%\bin;%PATH%

if not exist OpenRGB\OpenRGBPluginInterface.h (
    git clone --depth 1 --branch release_1.1 https://github.com/CalcProgrammer1/OpenRGB.git OpenRGB || exit /b 1
)

if not exist build mkdir build
cd build
qmake ..\OpenRGBExtraEffectsPlugin.pro "CONFIG-=debug_and_release" "CONFIG+=release" || exit /b 1
nmake || exit /b 1
cd ..
for /r build %%f in (OpenRGBExtraEffectsPlugin.dll) do if exist "%%f" (
    copy /y "%%f" . >nul
    echo.
    echo Built: %CD%\OpenRGBExtraEffectsPlugin.dll
    echo Copy it to %%APPDATA%%\OpenRGB\plugins\ and restart OpenRGB.
)
