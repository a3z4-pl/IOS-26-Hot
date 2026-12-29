#!/bin/bash
# ./aplikacje.sh ETYKIETA [app|men] [ILE] : otwieranie/zamykanie Ustawień z ikony albo menedżer aplikacji; długie klatki z podziałem procesora (ms) na programy
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local; N=${3:-4}; P=$(./mi9 psx | awk '$NF=="backboardd"{b=$1} $NF=="SpringBoard"{s=$1} $NF=="Preferences"{l=$1} END{print b,s,(l?l:s)}')
if [ "${2:-app}" = app ]; then O="tap 416 1604; czekaj 1.2; swipe 540 2330 540 1000 120; czekaj 1.2; "; else O="swipe 540 2338 540 1750 900; czekaj .9; swipe 300 1200 900 1200 120; czekaj .8; swipe 900 1200 300 1200 120; czekaj .8; swipe 540 2330 540 1000 120; czekaj 1; "; fi
G=""; for i in $(seq 1 $N); do G+="$O"; done; timeout 25 ./mi9 "$V/szybkie/ruch d ${S:-11} $P" > ruch/ap-$1.bin & sleep .4; ./dotyk.py "$G"; wait
python3 - ruch/ap-$1.bin $1 <<'P'
import sys,numpy as np
d=np.fromfile(sys.argv[1],'<u8').reshape(-1,17); t=(d[:,0]-d[0,0])/1e6; i=np.nonzero(d[:,1])[0]; R=[]
for a,b in zip(i[:-1],i[1:]):
    x=(d[b]-d[a]).astype(np.int64)/19.2e3; R.append((t[b],t[b]-t[a],x[2]+x[3],x[6]+x[7],x[10]+x[11]))
R=np.array(R); r=R[(R[:,1]<=250)&~((R[:,1]>90)&(R[:,1]<110)&(R[:,2]<16)&(R[:,3]<16))]  # bez taktów wskazówki zegara w spoczynku
g=r[:,1]
print(f'{sys.argv[2]}: klatek {len(g)}, >25 ms {(g>25).sum()}, >45 ms {(g>45).sum()}, najgorsze {np.sort(g)[-8:].round().astype(int)}, procesor na klatkę: backboardd {np.median(r[:,2]):.0f} SpringBoard {np.median(r[:,3]):.0f}')
for q in r[g>38][:30]: print('   t=%5.0f przerwa %3.0f | backboardd %3.0f SpringBoard %3.0f aplikacja %3.0f'%tuple(q))
P
