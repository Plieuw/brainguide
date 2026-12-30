# SPDX-License-Identifier: GPL-3.0-only
# Which models and knobs sound alike. Usage: see run.sh
import numpy as np,sys,os
N="Stentor Worm Jelly Anemone Diatom Xylem Paramecium Tadpoles Lamprey Folds Fern Neuron TreeRings Roots Cochlea Feather Moth Amoeba Mitosis Mycelium Heart Fishbone Tortoise Flytrap Dandelion Toadstool Sunflower Manta Beetle Tendril".split()
F=[]
pitches=[round(int(f)/1000,1) for f in os.getenv("BG_PITCHES","146832 293665").split()]
for suffix,f0 in zip("ab",pitches):
    fn=sys.argv[1]+suffix
    d=np.fromfile(fn,'<i2').reshape(30,41,52800).astype(float)
    c=62.5*2**(np.arange(24)/3)
    def bands(y):
        S=abs(np.fft.rfft(y*np.hanning(y.shape[-1])))**2;f=np.arange(S.shape[-1])*48000/y.shape[-1]
        b=np.stack([S[...,(f>=a)&(f<a*1.26)].sum(-1) for a in c],-1);return 10*np.log10(b/(b.sum(-1,keepdims=True)+1e-9)+10**-4.5)
    e=10*np.log10((d.reshape(30,41,110,480)**2).mean(-1)+1);e=np.maximum(e-e.max(-1,keepdims=True),-40)
    t=np.stack([e[...,0:1].mean(-1),e[...,2:5].mean(-1),e[...,20:30].mean(-1),e[...,70:84].mean(-1),e[...,100:].mean(-1)],-1)
    flut=e[...,20:84].std(-1)[...,None]
    y=d[...,9600:9600+24000];S=abs(np.fft.rfft(y*np.hanning(24000)))**2;fr=np.arange(S.shape[-1])*2.
    near=np.zeros(len(fr),bool)
    for k in range(1,40):near|=abs(fr-k*f0)<7
    hn=10*np.log10(S[...,near&(fr<8000)].sum(-1)/(S[...,(~near)&(fr<8000)&(fr>60)].sum(-1)+1)+1e-3).clip(-10,40)[...,None]
    F+= [bands(d[...,:9600]),bands(d[...,14400:40000]),t*1.6,flut*1.5,hn*.5]
F=np.concatenate(F,-1)
P=F.reshape(1230,-1);D=np.sqrt(((P[:,None]-P[None])**2).mean(-1));lab=np.repeat(np.arange(30),41)
M=np.zeros((30,30));near=np.zeros((30,30))
for a in range(30):
    for b in range(30):
        if a!=b:M[a,b]=D[a*41:(a+1)*41,b*41:(b+1)*41].min()
noon=D[::41,::41]+99*np.eye(30)
own=0;conf=np.zeros((30,30),int)
C=D+999*np.eye(1230);j=C.argmin(1)
for i in range(1230):conf[lab[i],lab[j[i]]]+=1
print("noon: min %.1f"%noon.min(),"| settings whose nearest neighbour is their own model: %d/1230 (%.1f%%)"%(np.trace(conf),100*np.trace(conf)/1230))
for a in range(30):
    o=[(conf[a,b],N[b]) for b in range(30) if b!=a and conf[a,b]];o.sort(reverse=True)
    q=np.argsort(np.where(np.arange(30)==a,99,M[a]))[:2]
    reach=D[a*41,a*41:(a+1)*41];print(f"{N[a]:12s} own {conf[a,a]*100//41:3d}%  noon->nearest noon {N[noon[a].argmin()]:10s}{noon[a].min():4.1f}  knob reach {reach[1:].mean():4.1f}  closest anywhere {N[q[0]]} {M[a,q[0]]:.1f}, {N[q[1]]} {M[a,q[1]]:.1f}  leaks {o[:3]}")
print("\nknob pairs that move a model the same way:")
for a in range(30):
    V=[F[a,1+i]-F[a,0] for i in range(8)]
    for i in range(8):
        for k in range(i):
            if i//2!=k//2:
                r=V[i]@V[k]/np.linalg.norm(V[i])/np.linalg.norm(V[k])
                if r>.8:print("  ",N[a],"HTMB"[k//2]+"-+"[k%2],"HTMB"[i//2]+"-+"[i%2],round(r,2))
np.save('/tmp/D.npy',D)
