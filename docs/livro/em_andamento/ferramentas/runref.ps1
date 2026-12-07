$s=$PSScriptRoot; cmake --build out/lp_alone --config Release --target LightPrism | Select-String 'error'
cmd /c "$s\ref.bat" 2>$null | Select-String 'error|LNK'
foreach($o in '0 0 0 al','0.5 0.5 0.5 d5','0.37 0.37 0.37 d37','0.4 0.3 0.4 d43','0.25 0.25 0.25 d25','0.7 0.6 0.7 d7','0.1 0.9 0.15 d1','0.9 0.1 0.9 d9','0.05 0.05 0.05 d05'){ $q=$o -split ' '; & "$s\ref.exe" $s.Replace('\','/') $q[0] $q[1] $q[2] $q[3] }
