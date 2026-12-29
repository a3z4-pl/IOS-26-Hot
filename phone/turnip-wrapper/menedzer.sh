#!/bin/bash
# ./menedzer.sh ETYKIETA : przewijanie menedżera aplikacji do ostatnich kart, płynność w kolejnych sekundach
cd "$(dirname "$(realpath "$0")")"; P=$(./mi9 psx | awk '$NF=="backboardd"{b=$1} $NF=="SpringBoard"{s=$1} END{print b,s,s}')
F="swipe 250 1200 950 1200 120; czekaj .45"
timeout 25 ./mi9 "/private/var/local/szybkie/ruch d 9 $P" > ruch/men-$1.bin & sleep .4; ./dotyk.py "swipe 540 2338 540 1750 900; czekaj 1; $F; $F; $F; $F; $F"; wait
python3 - ruch/men-$1.bin $1 <<'P'
import sys,numpy as np	# przerwa bez pracy backboardd (<10 ms) to bezruch, nie przycięcie
q=np.fromfile(sys.argv[1],'<u8').reshape(-1,17); t=q[:,0]/1e6; k=t[np.nonzero(q[:,1])[0]]; o=np.diff(k)
c=lambda i,x:np.interp(x,t,q[:,i].astype(float))/19200.
w=np.array([c(2,b)-c(2,a) for a,b in zip(k[:-1],k[1:])]); r=o[(w>=10)&(k[:-1]>t[0]+500)]; r=r[r<400]
print(f'{sys.argv[2]:8} klatek w ruchu {len(r):3}, średnio {1000/r.mean():.0f} kl./s, >20 ms {100*(r>20).mean():.0f}%, >25 ms {(r>25).sum()}, >45 ms {(r>45).sum()}, najdłuższa {r.max():.0f} ms')
P
