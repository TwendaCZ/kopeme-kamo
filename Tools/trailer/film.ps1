param([string]$Scenes='', [int]$Parts=3)
if(-not $env:UE_ROOT){ throw 'Set UE_ROOT to the UE_5.9 folder' }
$n=(Resolve-Path "$PSScriptRoot\..\..").Path; $o="$n\Saved\Film"
$all='hall','dig','drill','line','belt','fire','grand','robot','swarm','menu','blast','fall','west','bit','press','feed','out','card'
$want=@(if($Scenes){$Scenes -split ','}else{$all})
foreach($w in $want){ if(Test-Path "$o\$w"){ Remove-Item "$o\$w\*.jpg" -Confirm:$false }; New-Item -ItemType Directory -Force "$o\$w" | Out-Null }
$ps=@(for($k=0;$k -lt [Math]::Min($Parts,$want.Count);$k++){ $set=@(for($i=$k;$i -lt $want.Count;$i+=$Parts){$want[$i]}) -join '+'
  $p=Start-Process "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor.exe" -PassThru -ArgumentList @("`"$n\KopemeKamo.uproject`"",'-game','-windowed','-ForceRes','-RenderOffscreen','-nosound','-ResX=1920','-ResY=1080','-nosplash','-unattended','-benchmark','-fps=30','-novsync','-KopNoSave','-KopBot=factrailer',"-Scenes=$set","-log=Film_$k.log")
  $null=$p.Handle; try{$p.PriorityClass='BelowNormal'}catch{}; $p })
$end=(Get-Date).AddSeconds(280)
foreach($p in $ps){ $left=[int]($end-(Get-Date)).TotalMilliseconds; if(-not $p.WaitForExit([Math]::Max(1000,$left))){ "TIMEOUT $($p.Id)"; Stop-Process -Id $p.Id -Force } }
0..($ps.Count-1) | % { Select-String "$n\Saved\Logs\Film_$_.log" -Pattern 'Fatal|Assertion|Ensure' | Select-Object -First 5 | % Line }
Add-Type -AssemblyName System.Drawing
# contact sheet: four moments of every scene
$page=0; for($s=0;$s -lt $want.Count;$s+=5){ $bm=New-Object Drawing.Bitmap 1920,1350; $g=[Drawing.Graphics]::FromImage($bm); $r=0
  foreach($w in $want[$s..([Math]::Min($s+4,$want.Count-1))]){ $fs=@(Get-ChildItem "$o\$w" -Filter *.jpg | Sort-Object Name); if($fs.Count){ $q=[Drawing.Image]::FromFile($fs[0].FullName); "$w $($fs.Count) $($q.Width)x$($q.Height)"; $q.Dispose()
    0..3 | % { $im=[Drawing.Image]::FromFile($fs[[int](($fs.Count-1)*(.02+.32*$_))].FullName); $g.DrawImage($im,$_*480,$r*270,480,270); $im.Dispose() } } else { "$w NOTHING" }; $r++ }
  $bm.Save("$o\sheet$page.jpg",[Drawing.Imaging.ImageFormat]::Jpeg); $g.Dispose(); $bm.Dispose(); $page++ }
