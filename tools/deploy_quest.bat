@echo off
rem Usage: tools\deploy_quest.bat [UE_ROOT]   e.g. tools\deploy_quest.bat "C:\Program Files\Epic Games\UE_5.8"
rem Cooks, packages and installs the Android (Quest) build in one command. Run from the repo root.
setlocal
set UE_ROOT=%~1
if "%UE_ROOT%"=="" set UE_ROOT=C:\Program Files\Epic Games\UE_5.8
set PROJECT=%~dp0..\MedXRSuite.uproject

call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="%PROJECT%" -platform=Android -cookflavor=ASTC -clientconfig=Development ^
  -build -cook -stage -pak -package -archive -archivedirectory="%~dp0..\Build\Archive" ^
  -deploy -utf8output -nop4
endlocal
