param([string]$proj,[string]$api='d3d12',[string[]]$states,[int]$wait=6,[switch]$play)
# states: "nome|cmd;cmd"
$s=$PSScriptRoot; . "$s\cap.ps1"; $env:TOOL_GPU_TIMERS=$null; $d="$($PWD.Path)\Projeto Final"
$p=Start-Process "$d\ToolEditor.exe" -ArgumentList "--console-server --project `"$env:TEMP\$proj`" --api $api" -WorkingDirectory $d -PassThru
Start-Sleep 18
function Send-Cmd($k){ $o=python tools/console_client.py --pid $p.Id $k | Out-String -Width 4000; if($o -notmatch '"ok":true'){"$k => $($o.Trim())"} }
try { Send-Cmd 'view.show game so=1'; if($play){Send-Cmd 'play'}
 foreach($t in $states){ $n,$c=$t -split '\|',2; foreach($k in ($c -split ';'|Where-Object{$_})){Send-Cmd $k}; Start-Sleep $wait; Save-EditorWindow $p.Id "$s\m_$n.png" } }
finally { Stop-Process -Id $p.Id -Force -Confirm:$false }
