# Q-199: roofline do denoiser neural (gera as tabelas de roofline.md). python tools/denoise/roofline.py
# conv3x3 cin->cout: MACs/px = 9*cin*cout
def c3(i,o): return 9*i*o
def c1(i,o): return i*o
FP32=5.8e12; FP16=11.5e12; BW=144e9
effs={'FP32 35%':FP32*0.35,'FP16 30%':FP16*0.30,'FP16 55% (best)':FP16*0.55}
nets={}
# kernel prediction: (layers [(cin,cout,k)], apply 5x5 on 4ch = 100 MAC)
def kpn(layers, apply=100):
    m=sum(9*i*o if k==3 else i*o for i,o,k in layers)+apply
    # activation bytes/px unfused fp16: read input (cin0*2) + per layer write+read of out except last (cout*2*2) + last write (25*2)
    byt=layers[0][0]*2+sum(l[1]*2*2 for l in layers[:-1])+layers[-1][1]*2+16  # +16 = apply: read noisy 4ch fp16 (8B) + write 8B
    fused=layers[0][0]*2*1.3+16   # halo ~30%, so only input + output touch DRAM/IC
    return m,byt,fused
nets['KPN-16 (12>16>16>16>25, 3x3)']=kpn([(12,16,3),(16,16,3),(16,16,3),(16,25,3)])
nets['KPN-24 (12>24>24>24>25, 3x3)']=kpn([(12,24,3),(24,24,3),(24,24,3),(24,25,3)])
nets['KPN-8  (10>8>8>25, 3x3)']=kpn([(10,8,3),(8,8,3),(8,25,3)])
def unet(b, cin=12, cout=4):
    # niveis: res 1, 1/4, 1/16 px; canais b,2b,4b; 2 convs por nivel no encoder, up(concat)+2 convs no decoder
    L0=[(cin,b),(b,b)]; L1=[(b,2*b),(2*b,2*b)]; L2=[(2*b,4*b),(4*b,4*b)]
    D1=[(4*b+2*b,2*b),(2*b,2*b)]; D0=[(2*b+b,b),(b,b),(b,cout)]
    lv=[(L0+D0,1.0),(L1+D1,0.25),(L2,1/16)]
    m=0; act=0
    for layers,s in lv:
        for i,o in layers:
            m+=9*i*o*s
            act+=(o*2*2)*s   # escreve + le fp16
    act+=cin*2
    return m,act,cin*2*1.5+cout*2
nets['U-Net b=16 (3 niveis)']=unet(16)
nets['U-Net b=8  (3 niveis)']=unet(8)
for res,(w,h) in {'1920x1080':(1920,1080),'960x540':(960,540)}.items():
    px=w*h
    print('##',res,px)
    for n,(m,byt,fused) in nets.items():
        fl=2*m*px
        row=f'{n}: MAC/px={m:.0f} GFLOP={fl/1e9:.1f} |'
        for e,t in effs.items(): row+=f' {e}: {fl/t*1e3:.2f} ms |'
        row+=f' mem unfused {byt*px/1e6:.0f} MB = {byt*px/BW*1e3:.2f} ms; fused {fused*px/1e6:.0f} MB = {fused*px/BW*1e3:.2f} ms'
        print(row)
