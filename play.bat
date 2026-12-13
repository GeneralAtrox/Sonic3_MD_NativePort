@echo off
setlocal DisableDelayedExpansion
rem Let Windows PowerShell load its own modules even when called from PowerShell 7.
set "PSModulePath="
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -STA -File "%~dp0tools\play.ps1" %*
exit /b %errorlevel%
