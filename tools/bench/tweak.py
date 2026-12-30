# SPDX-License-Identifier: GPL-3.0-only
# Smear between the partials while a knob is turned quickly, over what stands still. Usage: see run.sh
import numpy as np,sys
from noise import N
def share(y):
    n=4096;w=np.blackman(n);num=den=0;f=np.arange(n//2+1)*48000/n;t=np.minimum(f/1000,1)*(f<16000)
    for a in range(0,y.shape[-1]-n+1,2048):
        P=abs(np.fft.rfft(y[...,a:a+n]*w))**2*t;m=P[...,:1375].reshape(P.shape[:-1]+(55,25))
        num=num+np.minimum(np.sort(m,-1)[...,8]*25/.42,m.sum(-1)).sum(-1);den=den+m.sum(-1).sum(-1)
    return 100*num/(den+3e9)                                               # what has died away does not count
T=[share(np.concatenate([np.fromfile(f"{p}_{a}","<i2") for a in range(0,30,5)]).reshape(30,4,6,24576).astype(float)) for p in sys.argv[1:]]
print("smear by turning: H T M F, one group per file")
for m in range(30):print("%-10s"%N[m]+"   ".join(" ".join("%4.0f"%(r[m,k,0]-r[m,k,1:].mean()) for k in range(4)) for r in T))
for a,b,n in((0,20,"winds/str"),(20,30,"struck")):print("%-10s"%n+"   ".join(" ".join("%4.1f"%(r[a:b,k,0]-r[a:b,k,1:].mean(-1)).mean() for k in range(4)) for r in T))
