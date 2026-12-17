@echo off
setlocal
set "UE=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%UE%" set "UE=%ProgramFiles%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%UE%" (
  echo Unreal Engine 5.9 nao encontrada.
  pause
  exit /b 1
)
start "" "%UE%" "%~dp0fut4fun.uproject" /Engine/Maps/Entry -game -windowed -ResX=1280 -ResY=800
