@echo off
set "QS_DIR=%~dp0"
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $s=(New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('SendTo')) 'QuickShareCN.lnk')); $s.TargetPath=Join-Path $env:QS_DIR 'QuickShareCN.exe'; $s.Save()"
if errorlevel 1 pause
