# Monta o Engine_Book: base + edicoes do Gemini (bkNN_out.md) + correcoes minhas (bk_fix.md) + figuras (bk_figs.txt: indice|arquivo|legenda).
import sys,re,zipfile,glob,os,struct,copy
from lxml import etree as E
S,OUT=sys.argv[1],sys.argv[2]
WN='http://schemas.openxmlformats.org/wordprocessingml/2006/main'; W='{%s}'%WN
AN='http://schemas.openxmlformats.org/drawingml/2006/main'
z=zipfile.ZipFile(S+'/book_base.docx'); files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
doc=files['word/document.xml'].decode('utf8')
doc=re.sub(r' ns1:Ignorable="[^"]*"','',doc,count=1)
root=E.fromstring(doc.encode('utf8'),E.XMLParser(remove_blank_text=False)); body=root.find(W+'body'); els=list(body)
def el(t,**a):
    e=E.Element(W+t)
    for k,v in a.items(): e.set(W+k,str(v))
    return e
def runs(text,size=None,ital=False):
    out=[]
    for part in re.split(r'(`[^`]+`|\*\*.+?\*\*)',text):
        if not part: continue
        code=part[0]=='`' and len(part)>2; bold=part.startswith('**') and part.endswith('**') and len(part)>4
        if bold and '`' in part: part=part.replace('`','')
        r=el('r'); rp=el('rPr')
        if code:
            f='Consolas'; rp.append(el('rFonts',ascii=f,cs=f,eastAsia=f,hAnsi=f))
        if bold: rp.append(el('b')); rp.append(el('bCs'))
        if ital: rp.append(el('i')); rp.append(el('iCs'))
        sz=20 if code else size
        if sz: rp.append(el('sz',val=sz)); rp.append(el('szCs',val=sz))
        if len(rp): r.append(rp)
        t=el('t'); t.text=part[1:-1] if code else part[2:-2] if bold else part
        t.set('{http://www.w3.org/XML/1998/namespace}space','preserve'); r.append(t); out.append(r)
    return out
def para(kind,text):
    p=el('p'); pp=el('pPr'); p.append(pp)
    if kind=='li':
        pp.append(el('pStyle',val='ListParagraph')); n=el('numPr'); n.append(el('ilvl',val=0)); n.append(el('numId',val=2)); pp.append(n); pp.append(el('spacing',after=80))
    elif kind in('h1','h2','h3'):
        pp.append(el('pStyle',val='Heading'+kind[1]))
        if kind=='h1': pp.append(el('pageBreakBefore'))
    elif kind=='cap': pp.append(el('spacing',before=60,after=200)); pp.append(el('jc',val='center'))
    else: pp.append(el('spacing',after=140,line=300)); pp.append(el('jc',val='both'))
    for r in runs(text,20 if kind=='cap' else None,kind=='cap'): p.append(r)
    return p
def box(text):   # tabela de uma celula: fundo claro, faixa azul a esquerda
    text=re.sub(r'^\**Em palavras simples:?\**:?\s*','',text); text=text[0].upper()+text[1:]
    t=el('tbl'); tp=el('tblPr'); t.append(tp); tp.append(el('tblW',type='dxa',w=9026)); tp.append(el('tblLayout',type='fixed'))
    g=el('tblGrid'); g.append(el('gridCol',w=9026)); t.append(g)
    tr=el('tr'); pr=el('trPr'); pr.append(el('cantSplit')); tr.append(pr); t.append(tr); tc=el('tc'); tr.append(tc); cp=el('tcPr'); tc.append(cp); cp.append(el('tcW',type='dxa',w=9026))
    b=el('tcBorders'); b.append(el('left',val='single',sz=24,space=0,color='2563EB')); cp.append(b); cp.append(el('shd',val='clear',color='auto',fill='EAF2FF'))
    m=el('tcMar'); [m.append(el(k,w=w,type='dxa')) for k,w in(('top',100),('left',180),('bottom',100),('right',180))]; cp.append(m)
    h=el('p'); hp=el('pPr'); hp.append(el('keepNext')); hp.append(el('spacing',after=40)); h.append(hp); [h.append(r) for r in runs('**Em palavras simples**')]; tc.append(h)
    p=el('p'); pp=el('pPr'); pp.append(el('spacing',after=0,line=290)); p.append(pp); [p.append(r) for r in runs(text)]; tc.append(p)
    sp=el('p'); s=el('pPr'); s.append(el('spacing',after=60)); sp.append(s)
    return [t,sp]
def table(text):   # linhas " // ", celulas " ; "
    rows=[r.split(' ; ') for r in text.split(' // ')]; n=len(rows[0]); w=[9026//n]*n; w[0]+=9026-sum(w)
    t=el('tbl'); tp=el('tblPr'); t.append(tp); tp.append(el('tblW',type='dxa',w=9026)); bd=el('tblBorders'); tp.append(bd)
    for k in('top','left','bottom','right','insideH','insideV'): bd.append(el(k,val='single',sz=4,space=0,color='999999'))
    g=el('tblGrid'); [g.append(el('gridCol',w=x)) for x in w]; t.append(g)
    for ri,r in enumerate(rows):
        assert len(r)==n,(text[:80],r)
        tr=el('tr'); pr=el('trPr'); pr.append(el('cantSplit')); tr.append(pr); t.append(tr)
        if ri==0: pr.append(el('tblHeader'))
        for x,c in zip(w,r):
            tc=el('tc'); cp=el('tcPr'); tc.append(cp); cp.append(el('tcW',type='dxa',w=x))
            if ri==0: cp.append(el('shd',val='clear',color='auto',fill='E3E8EF'))
            m=el('tcMar'); [m.append(el(k,w=v,type='dxa')) for k,v in(('top',60),('left',100),('bottom',60),('right',100))]; cp.append(m)
            p=el('p'); pp=el('pPr'); pp.append(el('spacing',after=0)); p.append(pp); [p.append(q) for q in runs(('**%s**'%c) if ri==0 else c,20)]; tc.append(p); tr.append(tc)
    return t
def code(text):
    p=el('p'); pp=el('pPr'); pp.append(el('keepLines')); pp.append(el('shd',val='clear',color='auto',fill='F1F5F9')); pp.append(el('spacing',before=60,after=160)); p.append(pp)
    for n,l in enumerate(text.split('¶')):
        r=el('r'); rp=el('rPr'); rp.append(el('rFonts',ascii='Consolas',cs='Consolas',eastAsia='Consolas',hAnsi='Consolas')); rp.append(el('sz',val=18)); rp.append(el('szCs',val=18)); r.append(rp)
        if n: r.append(el('br'))
        q=el('t'); q.text=l; q.set('{http://www.w3.org/XML/1998/namespace}space','preserve'); r.append(q); p.append(r)
    return p
rels=files['word/_rels/document.xml.rels'].decode('utf8'); pid=[700]
pre=re.search(r'<((?:\w+:)?)Relationship ',rels).group(1)
def figure(path,cap):
    global rels
    d=open(path,'rb').read(); assert d[:4]==b'\x89PNG',path
    w,h=struct.unpack('>II',d[16:24]); cx=5669280; cy=int(cx*h/w); n=os.path.basename(path); pid[0]+=1; rid='rId%d'%pid[0]
    files['word/media/'+n]=d
    rels=re.sub(r'(</(?:\w+:)?Relationships>)',lambda m:'<%sRelationship Id="%s" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/%s"/>'%(pre,rid,n)+m.group(1),rels)
    from xml.sax.saxutils import quoteattr
    x=f'''<w:p xmlns:w="{WN}" xmlns:a="{AN}" xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><w:pPr><w:keepNext/><w:spacing w:before="160" w:after="60"/><w:jc w:val="center"/></w:pPr><w:r><w:drawing><wp:inline distT="0" distB="0" distL="0" distR="0"><wp:extent cx="{cx}" cy="{cy}"/><wp:effectExtent l="0" t="0" r="0" b="0"/><wp:docPr id="{pid[0]}" name="{n}" descr={quoteattr(cap)}/><wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect="1"/></wp:cNvGraphicFramePr><a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture"><pic:pic><pic:nvPicPr><pic:cNvPr id="{pid[0]}" name="{n}"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed="{rid}"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="{cx}" cy="{cy}"/></a:xfrm><a:prstGeom prst="rect"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>'''
    return [E.fromstring(x),para('cap',cap)]
def txt(e): return ''.join(t.text or '' for t in e.iter(W+'t'))
tail={}; warn=[]; stats={}
def after(i,new):
    ref=tail.get(i,els[i])
    for n in new: ref.addnext(n); ref=n
    tail[i]=ref
num=lambda s:set(re.findall(r'\d+(?:[.,]\d+)*',s)); pth=lambda s:set(re.findall(r'[\w./]+\.(?:hpp|cpp|hlsl|hlsli|md|json|py|bat)\b',s))
edits={}; adds=[]; tabs={}
PLAIN=set('build GPU CPU benchmarks presets parsers headless Profiler matrizes threads culling entidades instanciamento roadmap shaders selftest Debug hash drivers benchmark bloom skybox hot-reload dithering threads-chamadora'.split())
def clean(x):
    x=re.sub(r'`([^`]+)`',lambda m:m.group(1) if m.group(1) in PLAIN or re.fullmatch(r'\d[\d.,]*( ?(ms|KB|MB|GB|bytes|s|mil|s por quadro))?',m.group(1)) else m.group(0),x)
    for a,b in(('FSR 1 funciona em todas as APIs)','FSR 1, sem OpenGL)'),('funciona em todas as APIs de GPU','funciona em Direct3D 12, Direct3D 11 e Vulkan'),('em todas as APIs de GPU','em Direct3D 12, Direct3D 11 e Vulkan')): x=x.replace(a,b)
    return re.sub(r'\b922\b',CHECKS,x)
CHECKS=open(S+'/checks.txt').read().strip()
def load(f,strip):
    fixed=f.endswith('bk_fix.md')
    for ln in open(f,encoding='utf-8-sig').read().split('\n'):
        ln=ln.strip('\r ').lstrip('﻿')
        if not ln or ln.startswith('#'): continue
        m=re.match(r'([RDATX])\|(\d+)\|(.*)$',ln)
        if not m: warn.append('linha ignorada %s: %s'%(os.path.basename(f),ln[:90])); continue
        op,i,rest=m.group(1),int(m.group(2)),m.group(3); stats[op]=stats.get(op,0)+1
        rest=re.sub(r'^(ListParagraph|-|Heading\d)\|','',rest)
        rest=clean(rest)
        if op=='A' and not fixed and rest.startswith('p|Fechamento:'): continue
        if op=='X': tabs[i]=rest; continue
        if strip and op in 'RA':   # negrito so na abertura do texto
            h=re.match(r'((?:(?:p|li|h2|h3|box)\|)?\*\*[^*]+\*\*)(.*)$',rest) if op=='A' else re.match(r'(\*\*[^*]+\*\*)(.*)$',rest)
            rest=(h.group(1)+h.group(2).replace('**','')) if h else rest.replace('**','')
        if op=='A':
            k,t=rest.split('|',1)
            if k not in('p','li','h1','h2','h3','box','cap','tbl','fig','code'): warn.append('tipo '+k); continue
            adds.append((i,k,t,fixed))
        elif op=='T': r,c,t=rest.split('|',2); edits[('T',i,int(r),int(c))]=t
        else: edits[i]=(op,rest)
for f in sorted(glob.glob(S+'/bk[0-9][0-9]_out.md')): load(f,f.endswith('bk03_out.md'))
if os.path.exists(S+'/bk_fix.md'): load(S+'/bk_fix.md',False)
addtxt={}
for i,k,t,_ in adds: addtxt[i]=addtxt.get(i,'')+' '+t
skip={int(x) for x in open(S+'/bk_skip.txt').read().split()} if os.path.exists(S+'/bk_skip.txt') else set()
for i,k,t,fixed in adds:
    if i in skip and not fixed: continue
    if k=='box': after(i,box(t))
    elif k=='tbl': after(i,[table(t)])
    elif k=='code': after(i,[code(t)])
    elif k=='fig': n,c=t.split('|',1); after(i,figure(S+'/figs/'+n,c))
    else: after(i,[para(k,t)])
for i,t in tabs.items():
    n=table(t); els[i].addprevious(n); ref=els[i]
    if tail.get(i) is None: body.remove(els[i])
    else: body.remove(els[i])
    edits={k:v for k,v in edits.items() if not(isinstance(k,tuple) and k[1]==i)}
for k,v in edits.items():
    if isinstance(k,tuple):
        _,i,r,c=k; tc=els[i].findall(W+'tr')[r].findall(W+'tc')[c]; ps=tc.findall(W+'p')
        for p in ps[1:]: tc.remove(p)
        for ch in list(ps[0]):
            if ch.tag!=W+'pPr': ps[0].remove(ch)
        for q in runs(v,20): ps[0].append(q)
        continue
    i,(op,t)=k,v; e=els[i]
    if e.tag!=W+'p': warn.append('R/D em nao paragrafo %d'%i); continue
    if list(e.iter('{%s}blip'%AN)): warn.append('R/D em imagem %d'%i); continue
    old=txt(e)
    if op=='D': body.remove(e) if i not in tail else [e.remove(c) for c in list(e) if c.tag!=W+'pPr']; print('APAGADO',i,old[:110]); continue
    new=t+addtxt.get(i,''); miss=(num(old)-num(new))|(pth(old)-pth(new))
    if miss: warn.append('%d perdeu %s'%(i,sorted(miss)))
    st=e.find(W+'pPr/'+W+'pStyle'); hd=st is not None and st.get(W+'val').startswith('Heading'); bm=[c for c in e if c.tag in(W+'bookmarkStart',W+'bookmarkEnd')]
    cap=old.startswith(('Figura ','Tabela '))
    for c in list(e):
        if c.tag!=W+'pPr': e.remove(c)
    if bm and bm[0].tag==W+'bookmarkStart': e.append(bm[0])
    for q in runs(t.replace('`','').replace('**','') if hd else t,20 if cap else None,cap): e.append(q)
    if len(bm)>1: e.append(bm[1])
# "**" literal que a versao anterior deixou no texto
for p in body.iter(W+'p'):
    if '**' in txt(p) and p.getparent() is body:
        s=''
        for r in p.findall(W+'r'):
            x=''.join(t.text or '' for t in r.findall(W+'t')); s+=('`%s`'%x) if r.find(W+'rPr/'+W+'rFonts') is not None and x else x
        for r in p.findall(W+'r'): p.remove(r)
        for q in runs(s): p.append(q)
# ordem do esquema em pPr: keepNext antes de spacing/jc
for pp in body.iter(W+'pPr'):
    k=pp.find(W+'keepNext')
    if k is not None: pp.remove(k); pp.insert(1 if pp.find(W+'pStyle') is not None else 0,k)
# sumario novo: um item por titulo, com marcador proprio
hs=[]; bid=5000
for p in body.findall(W+'p'):
    st=p.find(W+'pPr/'+W+'pStyle')
    if st is None or not st.get(W+'val').startswith('Heading'): continue
    b=p.find(W+'bookmarkStart')
    if b is None or not b.get(W+'name').startswith('_Toc'):
        bid+=1; b=el('bookmarkStart',id=bid,name='_Toc%d'%bid); p.insert(1,b); p.append(el('bookmarkEnd',id=bid))
    hs.append((int(st.get(W+'val')[-1]),txt(p),b.get(W+'name')))
sdt=body.find(W+'sdt').find(W+'sdtContent')
for c in list(sdt): sdt.remove(c)
def fld(p,code,inner=None,open_=True,close=True):
    if open_:
        for c in('begin',code,'separate'):
            r=el('r')
            if c==code: t=el('instrText'); t.text=code; t.set('{http://www.w3.org/XML/1998/namespace}space','preserve'); r.append(t)
            else: r.append(el('fldChar',fldCharType=c))
            p.append(r)
    if close: r=el('r'); r.append(el('fldChar',fldCharType='end')); p.append(r)
for n,(lv,t,a) in enumerate(hs):
    p=el('p'); pp=el('pPr'); p.append(pp); pp.append(el('pStyle',val='TOC%d'%lv)); tb=el('tabs'); tb.append(el('tab',val='right',leader='dot',pos=9026)); pp.append(tb)
    if n==0: fld(p,'TOC \\h \\o "1-3"',close=False)
    h=el('hyperlink',anchor=a,history=1); p.append(h); [h.append(q) for q in runs(t)]; r=el('r'); r.append(el('tab')); h.append(r); fld(h,'PAGEREF %s \\h'%a)
    sdt.append(p)
p=el('p'); fld(p,'',open_=False); sdt.append(p)
files['word/document.xml']=E.tostring(root,xml_declaration=True,encoding='UTF-8',standalone=True); files['word/_rels/document.xml.rels']=rels.encode('utf8')
with zipfile.ZipFile(OUT,'w',zipfile.ZIP_DEFLATED) as o:
    for n in sorted(files,key=lambda n:(n!='[Content_Types].xml',n)): o.writestr(n,files[n])
print(stats,'titulos',len(hs)); print('\n'.join(warn))
