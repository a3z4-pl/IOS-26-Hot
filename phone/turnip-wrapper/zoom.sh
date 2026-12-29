#!/bin/bash
# ./zoom.sh ETYKIETA [ILE] : płynność samego ruchu przy otwieraniu i zamykaniu Ustawień (400 ms po starcie animacji), bez śledzenia
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local; N=${2:-5}; P=$(./mi9 psx | awk '$NF=="backboardd"{b=$1} $NF=="SpringBoard"{s=$1} END{print b,s,s}')
G=""; for i in $(seq 1 $N); do G+="tap 416 1604; czekaj 1.1; swipe 540 2330 540 1000 120; czekaj 1.1; "; done
timeout 30 ./mi9 "$V/szybkie/ruch d $((N*5/2+2)) $P" > ruch/zo-$1.bin & sleep .4; ./dotyk.py "$G"; wait
python3 - ruch/zo-$1.bin $1 <<'P'
import sys,numpy as np
q=np.fromfile(sys.argv[1],'<u8').reshape(-1,17); t=q[:,0]/1e6; k=t[np.nonzero(q[:,1])[0]]; A=[];p=[]
c=lambda a:np.interp(a,t,q[:,2].astype(float))/19200.
last=-1e9
for a,b in zip(k[:-1],k[1:]):
    if not 75<b-a<=260 or b-last<700: continue
    f=k[(k>=b)&(k<b+400)]
    if len(f)<9: continue
    last=b; p.append(b-a); A.append((np.diff(f),(c(f[-1])-c(f[0]))/(len(f)-1)))
o=np.concatenate([x[0] for x in A]) if A else np.array([1.])
print(f'{sys.argv[2]:10} animacji {len(A)}, ruch {1000/o.mean():.0f} kl./s, >20 ms {100*(o>20).mean():.0f}%, >28 ms {100*(o>28).mean():.0f}%, procesor {np.mean([x[1] for x in A]):.0f} ms/kl., pauza przed {np.median(p):.0f} ms')
P
