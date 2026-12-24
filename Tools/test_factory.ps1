$root = Split-Path $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -property installationPath
$out = Join-Path $env:TEMP 'kopeme_factory_test'
New-Item -ItemType Directory -Force $out | Out-Null
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cd /d `"$out`" && cl /nologo /std:c++20 /EHsc /O2 /W4 `"$root\Tools\test_factory.cpp`" `"$root\Source\KopemeKamo\Factory.cpp`" /F67108864 /Fe:test.exe && .\test.exe `"$root\Tools\old28.bin`""
exit $LASTEXITCODE
