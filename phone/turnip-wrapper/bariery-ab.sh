#!/bin/bash
# ./bariery-ab.sh [PAR] : otwieranie i zamykanie Ustawień na przemian z pominiętymi barierami i z kompletem
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local; P=$(./mi9 psx | awk '$NF=="backboardd"{b=$1} $NF=="SpringBoard"{s=$1} END{print b,s,s}')
R="swipe 900 1200 250 1200 90; czekaj .4; swipe 250 1200 900 1200 90; czekaj .4"; G=""; for i in 1 2 3 4; do G+="tap 416 1604; czekaj 1.1; swipe 540 2330 540 1000 120; czekaj 1.1; "; done
for n in $(seq 1 ${1:-2}); do for w in bez z; do
	[ $w = z ] && ./mi9 "touch $V/z-barierami" || ./mi9 "rm -f $V/z-barierami"
	./dotyk.py "$R; $R; swipe 540 2330 540 1000 120; czekaj 1.2"; timeout 20 ./mi9 "$V/szybkie/ruch d 10 $P" > ruch/ba-$w$n.bin & sleep .4; ./dotyk.py "$G"; wait
done; done; ./mi9 "rm -f $V/z-barierami; cat $V/bariery.log"
python3 - ${1:-2} <<'P'
import sys,numpy as np
for w in ('bez','z'):
    A=[]
    for n in range(1,int(sys.argv[1])+1):
        q=np.fromfile(f'ruch/ba-{w}{n}.bin','<u8').reshape(-1,17); t=q[:,0]/1e6; k=t[np.nonzero(q[:,1])[0]]; d=np.diff(k); r=d[d<75]; A.append(r)
        print(f'{w}{n}: klatek {len(r)}, średnio {r.mean():.1f} ms, >20 {100*(r>20).mean():.0f}%, >28 {100*(r>28).mean():.0f}%')
    r=np.concatenate(A); print(f'== {w}: {1000/r.mean():.1f} kl./s, >20 {100*(r>20).mean():.1f}%, >28 {100*(r>28).mean():.1f}%')
P
