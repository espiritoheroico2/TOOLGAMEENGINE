# sheet.ps1 -out x.png -cols 2 -w 860 -crop 'x,y,w,h' -items 'arquivo.png|Rotulo',...
param([string]$out,[int]$cols=2,[int]$w=860,[string]$crop='291,132,958,538',[string[]]$items)
Add-Type -AssemblyName System.Drawing
$s=$PSScriptRoot; $c=$crop -split ','|ForEach-Object{[int]$_}; $h=[int]($w*$c[3]/$c[2]); $bar=40; $gap=10
$rows=[Math]::Ceiling($items.Count/$cols); $W2=$cols*$w+($cols-1)*$gap; $H2=$rows*($h+$bar)+($rows-1)*$gap
$b=New-Object Drawing.Bitmap $W2,$H2; $g=[Drawing.Graphics]::FromImage($b); $g.Clear([Drawing.Color]::White); $g.InterpolationMode='HighQualityBicubic'; $g.TextRenderingHint='AntiAliasGridFit'
$f=New-Object Drawing.Font 'Segoe UI Semibold',15; $bg=New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(23,42,79)); $i=0
foreach($t in $items){ $n,$l=$t -split '\|',2; $x=($i%$cols)*($w+$gap); $y=[Math]::Floor($i/$cols)*($h+$bar+$gap)
 $a=[Drawing.Bitmap]::FromFile("$s\$n"); $g.FillRectangle($bg,$x,$y,$w,$bar); $g.DrawString($l,$f,[Drawing.Brushes]::White,$x+12,$y+5)
 $g.DrawImage($a,(New-Object Drawing.Rectangle $x,($y+$bar),$w,$h),(New-Object Drawing.Rectangle $c[0],$c[1],$c[2],$c[3]),'Pixel'); $a.Dispose(); $i++ }
$b.Save($out); "$out $W2 x $H2"; $g.Dispose(); $b.Dispose()
