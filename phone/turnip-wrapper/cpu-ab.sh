#!/bin/bash
# ./cpu-ab.sh "POLECENIE" : restart interfejsu, rozgrzewka, 12 s ciągłego przeciągania; kl./s, GPU i procesor backboardd na klatkę
cd "$(dirname "$(realpath "$0")")"; ./mi9 "$1; psx -k backboardd" >/dev/null; sleep 12
S="swipe 950 1500 150 1500 1500; swipe 150 1500 950 1500 1500;"
./dotyk.py "swipe 540 2300 540 900 250; czekaj 2; $S"
./dotyk.py "$S $S $S $S $S" & p=$!; sleep 1; ./mi9 'date +%s.%N; psx | grep backboardd' > /tmp/mi9-c1; sleep 5.5; ./mi9 'hotdiag json' > /tmp/mi9-h1; sleep 4.7; ./mi9 'hotdiag json' > /tmp/mi9-h2; ./mi9 'date +%s.%N; psx | grep backboardd' > /tmp/mi9-c2; wait $p
python3 -I - "$1" <<'P'
import re,json,sys
def c(f): a=open(f).read().split('\n'); return float(a[0]),float(a[1].split()[3])
t1,c1=c('/tmp/mi9-c1'); t2,c2=c('/tmp/mi9-c2'); F=[];G=[]
for f in '12':
    s=open('/tmp/mi9-h'+f).read(); x=float(re.search(r'"fps_5s": ([\d.]+)',s)[1]); F.append(x); G.append(sum(y["busy_ms"] for y in json.loads(re.search(r'"owners_5s": (\[.*?\])',s)[1]))/(x*5 or 1))
f=sum(F)/2; cpu=(c2-c1)/(t2-t1)
print(f'{sys.argv[1][-20:]:20} kl/s {F[0]:.1f} {F[1]:.1f} | GPU {G[0]:.1f} {G[1]:.1f} ms | procesor {cpu*100:.0f}% = {cpu*1000/f:.1f} ms na klatkę')
P
