param([string]$api,[int]$max=150)
$s=Split-Path $MyInvocation.MyCommand.Path
$d=(Resolve-Path "Projeto Final").Path
$p=Start-Process "$d\ToolEditor.exe" -WorkingDirectory $d -ArgumentList "--selftest","--api",$api -RedirectStandardOutput "$env:TEMP\st_$api.log" -RedirectStandardError "$env:TEMP\st_$api.err" -WindowStyle Hidden -PassThru
if(-not $p){ return }
$null=$p.Handle
$last=-1;$still=0
for($i=0;$i -lt $max -and -not $p.HasExited;$i++){ Start-Sleep 3; $p.Refresh(); if($p.HasExited){break}; $c=$p.TotalProcessorTime.TotalSeconds; if([math]::Abs($c-$last) -lt 0.02){$still++}else{$still=0}; $last=$c; if($still -ge 5){break} }
"== $api saiu: $($p.HasExited) t=$($i*3)s codigo $(if($p.HasExited){$p.ExitCode})"
if(-not $p.HasExited){ $t=($p.Threads | Sort-Object {$_.TotalProcessorTime} -Descending | Select-Object -First 1).Id; python "$s\stk.py" $p.Id $t; Stop-Process -Id $p.Id -Force -Confirm:$false }
Get-Content "$env:TEMP\st_$api.log" -Tail 2
Select-String -Path "$env:TEMP\st_$api.log" -Pattern "FAIL" | Select-Object -First 10 | ForEach-Object Line
