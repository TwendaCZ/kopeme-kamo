# Plays whole races on many mountains without the engine. A number sets how many mountains (24), "map" also draws halls that got stuck.
param([string]$What = '')
$root = Split-Path $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -property installationPath
$out = Join-Path $env:TEMP 'kopeme_race_sim'
New-Item -ItemType Directory -Force $out | Out-Null
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cd /d `"$out`" && cl /nologo /std:c++20 /EHsc /O2 /W4 `"$root\Tools\sim_race.cpp`" `"$root\Source\KopemeKamo\Factory.cpp`" /F67108864 /Fe:sim.exe"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
if ($What) { & "$out\sim.exe" $What } else { & "$out\sim.exe" }
exit $LASTEXITCODE