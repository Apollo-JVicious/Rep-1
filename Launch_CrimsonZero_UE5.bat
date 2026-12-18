@echo off
setlocal
set "UE_EXE=C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
set "UPROJECT=%~dp0CrimsonZero.uproject"

if not exist "%UE_EXE%" (
    echo [CrimsonZero] ERROR: UnrealEditor.exe not found at "%UE_EXE%"
    pause
    exit /b 1
)

echo [CrimsonZero] Launching Crimson Zero Title Screen...
start "" "%UE_EXE%" "%UPROJECT%" /Game/Maps/L_TitleScreen -game -ResX=1920 -ResY=1080 -windowed %*
