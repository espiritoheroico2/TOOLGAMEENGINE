# zones.ps1 -proj <dir em TEMP> -api <api> -tests 'nome|cmd;cmd',...  : mediana de cada passe de GPU por estado (Play, vista Game maximizada)
param([string]$proj,[string]$api='d3d12',[string[]]$tests,[string]$want='gtao|ssao|probe_gi|volumetric|cpu:probe gi|gpu:passes',[int]$frames=600)
$s=$PSScriptRoot
Add-Type -Name W2 -Namespace N -MemberDefinition '[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h,int c);'
$d="$($PWD.Path)\Projeto Final"; $log="$d\spikes.log"; $bak="$env:TEMP\spikes_user.log"
if((Test-Path $log) -and !(Test-Path $bak)){ Move-Item $log $bak }
$env:TOOL_GPU_TIMERS='1'
$p=Start-Process "$d\ToolEditor.exe" -ArgumentList "--console-server --project `"$env:TEMP\$proj`" --api $api" -WorkingDirectory $d -PassThru
Start-Sleep 18; $p.Refresh(); [void][N.W2]::ShowWindow($p.MainWindowHandle,3); Start-Sleep 2
function Send-Cmd($k){ python tools/console_client.py --pid $p.Id $k | Out-String -Width 20000 }
try {
  [void](Send-Cmd 'view.show game so=1'); [void](Send-Cmd 'play'); Start-Sleep 4
  foreach($t in $tests){
    $n,$c=$t -split '\|',2
    foreach($k in ($c -split ';' | Where-Object {$_})){ $o=Send-Cmd $k; if($o -notmatch '"ok":true'){"$k => $($o.Trim())"} }
    Start-Sleep 6
    $from=0; if(Test-Path $log){ $from=@(Get-Content $log).Count }
    [void](Send-Cmd 'spikes.on 1')
    $x=((Send-Cmd "perf.bench $frames 1")|ConvertFrom-Json).data
    [void](Send-Cmd 'spikes.off'); Start-Sleep 1
    $l=@(); if(Test-Path $log){ $l=@(Get-Content $log | Select-Object -Skip $from) }
    $z=@{}; foreach($m in [regex]::Matches(($l -join "`n"),"(?:gpu:)?(?<k>[A-Za-z_: ]+?) (?<v>\d+\.\d+)(?=[,\s|]|$)")){ $k=$m.Groups['k'].Value.Trim(); if($m.Value -match $want){ if(!$z[$k]){$z[$k]=New-Object Collections.Generic.List[double]}; $z[$k].Add([double]::Parse($m.Groups['v'].Value,[Globalization.CultureInfo]::InvariantCulture)) } }
    $r=($z.Keys | Sort-Object | ForEach-Object { $q=$z[$_]; $q.Sort(); "$_ $($q[[int]($q.Count/2)].ToString('0.00',[Globalization.CultureInfo]::InvariantCulture)) (n$($q.Count))" }) -join ' | '
    "[$api $proj] $n => fps $($x.fps) p99 $($x.p99Ms) max $($x.maxMs) || $r"
    if($l.Count){ $l[-1] | Out-File "$s\zones_last.txt" }
  }
} finally { Stop-Process -Id $p.Id -Force -Confirm:$false; $env:TOOL_GPU_TIMERS=$null; Start-Sleep 1; Remove-Item $log -ErrorAction SilentlyContinue; if(Test-Path $bak){ Move-Item $bak $log -Force } }
