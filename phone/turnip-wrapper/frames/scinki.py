"""scinki.py PLIK... : długie klatki (nagranie ruch k ... backboardd SpringBoard) z czasem procesora; zegar 19,2 MHz"""
import sys,numpy as np
for p in sys.argv[1:]:
    d=np.fromfile(p,'<u8').reshape(-1,8); t=(d[:,0]-d[0,0])/1e6; c=d[:,2:4].astype(float)/19.2e3
    i=np.nonzero(d[:,1])[0]; r=[]; ost=None
    for a,b in zip(i[:-1],i[1:]):
        g=t[b]-t[a]
        if g>110: ost=t[b]; continue
        r.append((t[b],g,c[b]-c[a],t[b]-(ost if ost is not None else t[i[0]])))
    x=np.array([q[1] for q in r]); s=np.array([q[2] for q in r]); print(f'{p}: klatek {len(r)}, >25 ms: {(x>25).sum()}, >45 ms: {(x>45).sum()}, najgorsza {x.max():.0f}; typowo backboardd {np.median(s[x<25,0]):.1f}, SpringBoard {np.median(s[x<25,1]):.1f} ms')
    for q in r:
        if q[1]>25: print(f'   {q[3]:4.0f} ms od startu ruchu: przerwa {q[1]:3.0f}, backboardd {q[2][0]:5.1f}, SpringBoard {q[2][1]:5.1f}')
