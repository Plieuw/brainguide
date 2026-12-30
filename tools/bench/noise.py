# SPDX-License-Identifier: GPL-3.0-only
# How much of the sound is noise: the floor between the partials, against all of it. Usage: see run.sh
import numpy as np,sys
N="Stentor Worm Jelly Anemone Diatom Xylem Paramecium Tadpoles Lamprey Folds Fern Neuron TreeRings Roots Cochlea Feather Moth Amoeba Mitosis Mycelium Heart Fishbone Tortoise Flytrap Dandelion Toadstool Sunflower Manta Beetle Tendril".split()
G=("noon",0,1),("knob half",1,17,(0,1)),("knob end",1,17,(2,3)),("mixed",17,33),("hard",33,36),("atten",36,40),("all",40,51)
def share(y):
    n=8192;hop=4096;w=np.hanning(n);num=den=0
    f=np.arange(n//2+1)*48000/n;tilt=np.minimum(f/1000,1)**1*(f<16000)        # the ear forgives the lows
    for a in range(0,y.shape[-1]-n+1,hop):
        P=abs(np.fft.rfft(y[...,a:a+n]*w))**2*tilt
        m=P[...,:2720].reshape(P.shape[:-1]+(85,32))                          # bands of 187 Hz: one partial or two
        fl=np.sort(m,-1)[...,11]*32/.42                                       # third part from below, as noise would have it
        num=num+np.minimum(fl,m.sum(-1)).sum(-1);den=den+m.sum(-1).sum(-1)
    return num/(den+1)
R={}
for p in sys.argv[1:] if __name__=="__main__" else ():
    d=np.concatenate([np.fromfile(f"{p}_{a}","<i2") for a in range(0,30,5)]).reshape(30,51,28800).astype(float);R[p]=100*share(d)
if __name__=="__main__":
    for p,r in R.items():
        print(p.split('/')[-1]);print("%-10s"%""+"".join("%10s"%g[0] for g in G)+"  worst single knobs (H T M F, -/+ half -/+ end)")
        tot=[]
        for m in range(30):
            v=[]
            for g in G:
                i=[s for s in range(g[1],g[2]) if len(g)<4 or (s-1)%4 in g[3]];v.append(np.mean(r[m,i]))
            tot.append(v);print("%-10s"%N[m]+"".join("%10.0f"%x for x in v)+"  "+" ".join("/".join("%.0f"%x for x in r[m,1+4*k:5+4*k]) for k in range(4)))
        print("%-10s"%"mean"+"".join("%10.1f"%x for x in np.mean(tot,0)))
