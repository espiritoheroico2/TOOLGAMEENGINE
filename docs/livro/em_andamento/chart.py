# barras horizontais para o livro: python chart.py <dir>; cada grafico e uma chamada de bars()
import sys
from xml.sax.saxutils import escape as X
F=sys.argv[1]+'/figs/'
INK,SUB,GRID='#191919','#555f6e','#d9dee7'
def fmt(v,d): return f'{v:.{d}f}'.replace('.',',')
def bars(name,title,sub,groups,unit,dec=1,ref=None,series=None,note=''):
    """groups: [(rotulo,[v1,v2])]; series: [(nome,cor)]"""
    series=series or [('', '#257de0')]; n=len(series); bh=24; gap=2; gg=26; top=150 if n>1 else 118
    L,R=400,130; W=1400; gh=n*bh+(n-1)*gap; H=top+len(groups)*(gh+gg)+(70 if note or ref else 30)
    mx=max([v for _,vs in groups for v in vs]+([ref[0]] if ref else []))*1.02; sx=lambda v:(W-L-R)*v/mx
    o=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="Segoe UI, Arial, sans-serif"><rect width="{W}" height="{H}" fill="#ffffff"/>',
       f'<text x="40" y="48" font-size="26" font-weight="bold" fill="{INK}">{X(title)}</text><text x="40" y="80" font-size="18" fill="{SUB}">{X(sub)}</text>']
    if n>1:
        x=L
        for s,c in series: o.append(f'<rect x="{x}" y="104" width="16" height="16" rx="3" fill="{c}"/><text x="{x+24}" y="118" font-size="17" fill="{INK}">{X(s)}</text>'); x+=60+len(s)*10
    y=top; y1=top+len(groups)*(gh+gg)-gg
    o.append(f'<line x1="{L}" y1="{top-8}" x2="{L}" y2="{y1+8}" stroke="{GRID}" stroke-width="2"/>')
    for lab,vs in groups:
        o.append(f'<text x="{L-16}" y="{y+gh/2+6}" font-size="18" text-anchor="end" fill="{INK}">{X(lab)}</text>')
        for k,v in enumerate(vs):
            w=max(sx(v),3); yy=y+k*(bh+gap); r=min(4,w/2)
            o.append(f'<path d="M{L} {yy}h{w-r}a{r} {r} 0 0 1 {r} {r}v{bh-2*r}a{r} {r} 0 0 1 {-r} {r}h{-(w-r)}z" fill="{series[k][1]}"/><text x="{L+w+10}" y="{yy+18}" font-size="18" font-weight="600" fill="{INK}">{fmt(v,dec)} {unit}</text>')
        y+=gh+gg
    if ref:
        rx=L+sx(ref[0]); o.append(f'<line x1="{rx}" y1="{top-8}" x2="{rx}" y2="{y1+12}" stroke="{SUB}" stroke-width="2" stroke-dasharray="6 5"/><text x="{rx}" y="{y1+34}" font-size="16" text-anchor="middle" fill="{SUB}">{X(ref[1])}</text>')
    if note: o.append(f'<text x="40" y="{H-16}" font-size="15" fill="{SUB}">{X(note)}</text>')
    open(F+name,'w',encoding='utf8').write(''.join(o)+'</svg>'); print(name,H)
BA=[('Antes','#9aa4b5'),('Depois','#257de0')]
exec(open(sys.argv[1]+'/charts_data.py',encoding='utf8').read())
