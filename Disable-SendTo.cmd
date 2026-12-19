@echo off
powershell.exe -NoProfile -Command "Remove-Item -LiteralPath (Join-Path ([Environment]::GetFolderPath('SendTo')) 'QuickShareCN.lnk') -ErrorAction SilentlyContinue"
