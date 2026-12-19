$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'Install VS 2022 Desktop development with C++ and Windows SDK'}
cmd /c "`"$vs\Common7\Tools\VsDevCmd.bat`" -arch=x64 -host_arch=x64 >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') {Set-Item "Env:$($matches[1])" $matches[2]}
}
New-Item dist -ItemType Directory -Force | Out-Null
cl /nologo /std:c++20 /EHsc /utf-8 test.cpp
if ($LASTEXITCODE) {throw 'test build'}
.\test.exe
if ($LASTEXITCODE) {throw 'core tests'}
rc /nologo ui.rc
if ($LASTEXITCODE) {throw 'resources'}
cl /nologo /std:c++20 /EHsc /MT /O2 /utf-8 /DUNICODE /D_UNICODE /Fe:dist\QuickShareCN.exe main.cpp ui.res /link /manifest:no /subsystem:windows user32.lib comctl32.lib ole32.lib shell32.lib uuid.lib windowsapp.lib
if ($LASTEXITCODE) {throw 'application build'}
$p=Start-Process .\dist\QuickShareCN.exe -ArgumentList '--self-test' -Wait -PassThru
if ($p.ExitCode) {throw 'result parsing'}
Invoke-WebRequest https://github.com/storageto/cli/releases/download/v0.5.0/storageto-windows-amd64.zip -OutFile cli.zip
if ((Get-FileHash cli.zip).Hash -ne '5A83406FCB8DEB83AD906CCE0BFB36C72DE6911B1AD35233EF5965B130F2526C') {throw 'ZIP digest'}
Expand-Archive cli.zip -DestinationPath cli-temp -Force
$exe=Get-ChildItem cli-temp -Recurse -Filter storageto.exe | Select-Object -First 1
if ((Get-FileHash $exe.FullName).Hash -ne 'B197D32AA7D1ED1742CE61EA5159F9E98F7A7220D2F8872141B4786A979F59A3') {throw 'CLI digest'}
Copy-Item $exe.FullName dist
Copy-Item README.md,LICENSE,NOTICE.txt,*.cmd dist
