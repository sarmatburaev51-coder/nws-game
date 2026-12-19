@echo off
setlocal
set "PROJECT=%~dp0NWS.uproject"
set "UE_ROOT=C:\Users\BushidoPC\Epic Games\UE_5.9"

if not exist "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" (
    echo Unreal Engine 5.9 was not found at "%UE_ROOT%".
    echo Edit UE_ROOT in this file if the engine is installed elsewhere.
    pause
    exit /b 1
)

start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJECT%" -game -windowed -ResX=1600 -ResY=900 -NoSplash -NoLoadingScreen
exit /b 0
