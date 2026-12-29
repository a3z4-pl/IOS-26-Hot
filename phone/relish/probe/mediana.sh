#!/bin/bash
# relish/probaca/mediana.sh SCENA [PAR] : mediany czasu na klatkę z PAR przebiegów na przemian
cd "$(dirname "$(realpath "$0")")"; for i in $(seq ${2:-4}); do ./ab.sh $1; done | python3 -c "
import sys,re,statistics as s
d={}
for l in sys.stdin:
    m=re.search(r'(\w+) scena (\d+): procesor ([\d.]+) ms, zegar ([\d.]+)',l)
    if m: d.setdefault(m[1],[]).append((float(m[3]),float(m[4])))
for k,v in d.items(): c=sorted(x[0] for x in v); z=sorted(x[1] for x in v); print(f'scena $1 {k:8} procesor {s.median(c):5.1f} ({c[0]}-{c[-1]}), zegar {s.median(z):5.1f} ({z[0]}-{z[-1]}), n={len(v)}')"
