param([string]$proj,[string]$api='d3d12',[string[]]$tests,[switch]$timers)
$s=$PSScriptRoot
Add-Type -Name W -Namespace N -MemberDefinition '[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h,int c);'
if($timers){$env:TOOL_GPU_TIMERS='1'}else{$env:TOOL_GPU_TIMERS=$null}
$d="$($PWD.Path)\Projeto Final"
$p=Start-Process "$d\ToolEditor.exe" -ArgumentList "--console-server --project `"$env:TEMP\$proj`" --api $api" -WorkingDirectory $d -PassThru
Start-Sleep 18; $p.Refresh(); [void][N.W]::ShowWindow($p.MainWindowHandle,3); Start-Sleep 2
function Send-Cmd($k){ python tools/console_client.py --pid $p.Id $k | Out-String -Width 20000 }
try {
  [void](Send-Cmd 'view.show game so=1'); [void](Send-Cmd 'play'); Start-Sleep 4
  foreach($t in $tests){
    foreach($k in ($t -split ';' | Where-Object {$_})){ $o=Send-Cmd $k; if($o -notmatch '"ok":true'){"$k => $o"} }
    Start-Sleep 2
    $x=((Send-Cmd 'perf.bench 900 1')|ConvertFrom-Json).data
    "[$api $proj] $t => fps $($x.fps) p99 $($x.p99Ms) max $($x.maxMs) >25 $($x.over25)"
    if($timers){ $q=Send-Cmd 'profiler.stats'; [IO.File]::WriteAllText("$s\stats.json",$q); [regex]::Matches($q,'\{[^{}]*(volumetric|"gpu[^"]*"|[Rr]esol)[^{}]*\}') | Select-Object -First 6 | ForEach-Object { $_.Value.Substring(0,[math]::Min(300,$_.Value.Length)) } }
  }
  . "$s\cap.ps1"; Save-EditorWindow $p.Id "$s\max.png"
  [void](Send-Cmd 'stop')
} finally { Stop-Process -Id $p.Id -Force -Confirm:$false; $env:TOOL_GPU_TIMERS=$null; Start-Sleep 1 }
