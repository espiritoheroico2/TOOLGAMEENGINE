# zoom.ps1 entrada saida fator 'x,y,w,h' ... (recortes empilhados, com ganho)
param([string]$in,[string]$out,[int]$k,[single]$gain,[string[]]$rects)
Add-Type -AssemblyName System.Drawing
$a=[Drawing.Bitmap]::FromFile($in); $W=0;$H=0
$rs=$rects|%{,($_ -split ','|%{[int]$_})}; foreach($r in $rs){$W=[Math]::Max($W,$r[2]*$k);$H+=$r[3]*$k+4}
$b=New-Object Drawing.Bitmap $W,$H; $g=[Drawing.Graphics]::FromImage($b); $g.InterpolationMode='NearestNeighbor';$g.PixelOffsetMode='Half'
$m=New-Object Drawing.Imaging.ColorMatrix; $m.Matrix00=$gain;$m.Matrix11=$gain;$m.Matrix22=$gain; $ia=New-Object Drawing.Imaging.ImageAttributes; $ia.SetColorMatrix($m)
$y=0; foreach($r in $rs){ $g.DrawImage($a,(New-Object Drawing.Rectangle 0,$y,($r[2]*$k),($r[3]*$k)),$r[0],$r[1],$r[2],$r[3],'Pixel',$ia); $y+=$r[3]*$k+4 }
$b.Save($out); $a.Dispose(); $b.Dispose()
