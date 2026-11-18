@echo off
rem Usage: tools\run_tests.bat [UE_ROOT]   Runs all MedXR automation tests headless and exits with their status.
setlocal
set UE_ROOT=%~1
if "%UE_ROOT%"=="" set UE_ROOT=C:\Program Files\Epic Games\UE_5.8
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0..\MedXRSuite.uproject" ^
  -ExecCmds="Automation RunTests MedXR; Quit" -unattended -nopause -nullrhi -nosplash -log -TestExit="Automation Test Queue Empty"
endlocal
