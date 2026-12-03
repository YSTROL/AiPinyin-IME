@echo off
"%~dp0Profile.exe" cloud-on
if errorlevel 1 echo Could not save the key and enable cloud predictions.
pause
