@echo off
"%~dp0Profile.exe" cloud-off
if errorlevel 1 echo Could not clear the cloud settings.
pause
