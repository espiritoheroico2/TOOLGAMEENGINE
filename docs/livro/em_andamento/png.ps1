param([string]$f,[int]$w=1400,[int]$h=700)
$e="C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"; $d="$PSScriptRoot\figs"
foreach($x in Get-ChildItem $d -Filter $f){ $svg=[IO.File]::ReadAllText($x.FullName); $html="$d\_t.html"; if($svg -match 'viewBox="0 0 (\d+) (\d+)"'){$w=[int]$matches[1];$h=[int]$matches[2]}; [IO.File]::WriteAllText($html,"<!doctype html><meta charset=utf-8><style>body{margin:0;overflow:hidden}svg{display:block}</style>$svg")
 $o=$x.FullName -replace 'svg$','png'; if(Test-Path $o){Remove-Item $o}
 Start-Process $e -Wait -WindowStyle Hidden -ArgumentList "--headless=new","--disable-gpu","--hide-scrollbars","--user-data-dir=`"$d\_edge`"","--force-device-scale-factor=1.25","--window-size=$w,$h","--screenshot=`"$o`"","`"file:///$($html.Replace([char]92,[char]47))`""
 "$($x.Name) $((Get-Item $o -EA SilentlyContinue).Length)" }
