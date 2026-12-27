param([switch]$SkipInstall)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:VSROOT=& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$env:VSROOT){throw 'Install Visual Studio 2022 C++ Build Tools and Windows SDK'}
if(!(Test-Path heroes.json)){
 Invoke-WebRequest 'https://game.gtimg.cn/images/lol/act/img/js/heroList/hero_list.js' -OutFile heroes.json
}
New-Item -Type Directory -Force verify,release-v5 | Out-Null
if(!(Test-Path verify/wv.zip)){
 Invoke-WebRequest 'https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3405.78/microsoft.web.webview2.1.0.3405.78.nupkg' -OutFile verify/wv.zip
}
if((Get-FileHash verify/wv.zip).Hash -ne 'D035807B2AABA871E8C014759626F566E96934E6CE6F0587056EE81D5228C373'){throw 'SDK checksum mismatch'}
Expand-Archive verify/wv.zip verify/wv -Force
if(!$SkipInstall){
 npm.cmd ci --no-audit --no-fund
 if($LASTEXITCODE){throw 'Dependency install failed'}
}
npm.cmd test
if($LASTEXITCODE){throw 'Tests failed'}
npm.cmd run build
if($LASTEXITCODE){throw 'Vue build failed'}
& .\native\compile.cmd
if($LASTEXITCODE){throw 'MSVC failed'}
Move-Item -LiteralPath release-v5/ChampionPicker.exe -Destination release-v5/抢英雄助手.exe -Force
node -e "const r=require('child_process').spawnSync('release-v5/抢英雄助手.exe',['--check'],{timeout:25000});process.exit(r.status??1)"
if($LASTEXITCODE){throw 'Window check failed'}
Get-FileHash release-v5/抢英雄助手.exe
