"""os-klatek.py NAGRANIE : przerwy między kolejnymi klatkami (ms), grupa na linię po ciszy >300 ms; [c] = procesor backboardd/SpringBoard w długiej klatce"""
import sys,numpy as np
q=np.fromfile(sys.argv[1],'<u8').reshape(-1,17); t=q[:,0]/1e6; i=np.nonzero(q[:,1])[0]; k=t[i]
def c(col,a,b): return np.interp(b,t,q[:,col].astype(float))/19200.-np.interp(a,t,q[:,col].astype(float))/19200.
g=[]; 
for a,b in zip(k[:-1],k[1:]):
    d=b-a
    if d>300: 
        if len(g)>4: print(f'{g0-t[0]:7.0f}:',' '.join(g))
        g=[]; g0=b; continue
    if not g: g0=a
    g.append(f'{d:.0f}'+(f'[{c(2,a,b):.0f}/{c(3,a,b):.0f}]' if d>26 else ''))
if len(g)>4: print(f'{g0-t[0]:7.0f}:',' '.join(g))
