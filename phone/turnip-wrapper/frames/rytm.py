#!/usr/bin/env python3
"""rytm.py PLIK... : odstępy między wyświetlonymi klatkami, w podziale na osobne ruchy (przerwa > 200 ms = nowy ruch)"""
import sys,numpy as np
for p in sys.argv[1:]:
    d=np.fromfile(p,dtype=np.uint8).reshape(-1,4328); t=d[:,:8].copy().view('<u8')[:,0]/1e6; g=np.diff(t); r=[]
    for x in g:
        if x>200: r.append([])
        elif r: r[-1].append(x)
    print(p)
    for q in r: print('  pierwsze 200 ms: %d klatek, najdłuższa przerwa %3.0f | '%(1+np.sum(np.cumsum(q)<=200),max(q or [0])),' '.join('%.0f'%x for x in q))
