import sys,zlib,struct
d=sys.argv[1]; names=sys.argv[3:]; ims=[]
for n in names:
    b=open(f'{d}/{n}.ppm','rb').read(); h,r=b.split(b'\n',1); _,W,H,_=h.split(); W=int(W);H=int(H); ims.append((W,H,r))
K=3; cols=2; rows=(len(ims)+1)//2; W,H,_=ims[0]; out=[]
for ry in range(rows):
    for y in range(H):
        line=b''
        for cx in range(cols):
            i=ry*cols+cx
            r=ims[i][2][y*W*3:(y+1)*W*3] if i<len(ims) else bytes(W*3)
            line+=b''.join(r[x*3:x*3+3]*K for x in range(W))
        out+=[b'\0'+line]*K
raw=b''.join(out); c=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open(sys.argv[2],'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',W*K*cols,H*K*rows,8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))
