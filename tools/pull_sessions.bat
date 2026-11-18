@echo off
rem Usage: tools\pull_sessions.bat   Pulls session JSON/CSV telemetry from a connected Quest into .\Saved\QuestSessions
setlocal
set PKG=com.portfolio.medxrsuite
set OUT=%~dp0..\Saved\QuestSessions
if not exist "%OUT%" mkdir "%OUT%"
adb pull /sdcard/Android/data/%PKG%/files/UnrealGame/MedXRSuite/MedXRSuite/Saved/Sessions "%OUT%"
endlocal
