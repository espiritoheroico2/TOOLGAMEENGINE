def sub(f,ps):
    t=open(f,encoding='utf8',newline='').read(); crlf='\r\n' in t; t=t.replace('\r\n','\n')
    for p in ps:
        a,b=p[0],p[1]; n=p[2] if len(p)>2 else 1
        assert t.count(a)==n,(f,t.count(a),a[:90]); t=t.replace(a,b)
    open(f,'w',encoding='utf8',newline='').write(t.replace('\n','\r\n') if crlf else t)
