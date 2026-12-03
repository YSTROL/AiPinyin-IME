@echo off
pushd "%~dp0"
powershell.exe -NoProfile -Command "Start-Process -FilePath powershell.exe -Verb RunAs -ArgumentList ('-NoProfile -NoExit -ExecutionPolicy RemoteSigned -File ' + [char]34 + (Join-Path (Get-Location) 'Setup.ps1') + [char]34 + ' -Action Uninstall')"
popd

