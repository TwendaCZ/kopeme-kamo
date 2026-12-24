# Spusti hostitele a klienta vedle sebe, oba hraji sami. Vystup: Saved\Bot
param([string]$Exe = '', [int]$Timeout = 170, [switch]$Duel)
$root = Split-Path $PSScriptRoot
$common = @('-windowed', '-RenderOffscreen', '-nosound', '-ResX=1280', '-ResY=720', '-KopNoSave', '-nosplash', '-unattended', '-NoVerifyGC')
if ($Duel) { $common += '-KopDuel' }
if ($Exe) { $bot = "$env:LOCALAPPDATA\KopemeKamo\Saved\Bot"; $pre = @() }
else { $Exe = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"; $pre = @("`"$root\KopemeKamo.uproject`"", '-game'); $bot = "$root\Saved\Bot" }
if (-not (Test-Path -LiteralPath $Exe)) { throw "Unreal Editor or game executable not found at $Exe" }
New-Item -ItemType Directory -Force $bot | Out-Null
Get-ChildItem $bot -File | Where-Object { $_.Name -match '^(host|client)' } | Remove-Item -Confirm:$false
$h = Start-Process $Exe -PassThru -ArgumentList ($pre + $common + @('-KopBot=host', '-WinX=0', '-WinY=40', '-log=BotHost.log'))
$c = Start-Process $Exe -PassThru -ArgumentList ($pre + $common + @('-KopBot=client', '-WinX=640', '-WinY=300', '-log=BotClient.log'))
$end = (Get-Date).AddSeconds($Timeout)
while ((Get-Date) -lt $end -and -not ($h.HasExited -and $c.HasExited)) { Start-Sleep -Milliseconds 500 }
foreach ($p in $h, $c) { if (-not $p.HasExited) { "TIMEOUT pid $($p.Id)"; Stop-Process -Id $p.Id -Force } else { "exit $($p.ExitCode)" } }
Get-ChildItem $bot -Filter *.txt | ForEach-Object { "== $($_.Name)"; Get-Content $_.FullName -Encoding UTF8 }
Get-ChildItem $bot -Filter *.png | ForEach-Object Name

foreach ($role in 'host','client') {
    $report = Join-Path $bot "$role.txt"
    if (!(Test-Path -LiteralPath $report) -or !(Select-String -LiteralPath $report -Pattern '^PASS mountain$' -Quiet)) {
        throw "$role did not verify the shared mountain upgrade"
    }
}
