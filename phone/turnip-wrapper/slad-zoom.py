"""slad-zoom.py SLEDZ NAGRANIE [MS] : pierwsze MS animacji po każdej pauzie >80 ms: odstępy klatek i podział czasu (nagrywanie / czekanie na grafikę / cisza)"""
import sys,numpy as np
d=np.fromfile(sys.argv[1],dtype=[('t','<u8'),('w','<u4'),('r','<u2'),('n','<u2')]); d=d[d['t']>0]; d=d[np.argsort(d['t'])]; t=d['t']/1e6; r=np.array([chr(x) for x in d['r']]); n=d['n']
q=np.fromfile(sys.argv[2],'<u8').reshape(-1,17); tq=q[:,0]/1e6; k=tq[np.nonzero(q[:,1])[0]]; L=float(sys.argv[3]) if len(sys.argv)>3 else 450
cpu=lambda c,a,b:(np.interp(b,tq,q[:,c].astype(float))-np.interp(a,tq,q[:,c].astype(float)))/19200.
for a,b in zip(k[:-1],k[1:]):
    if not 80<b-a<=250 or a<t[0] or b+L>t[-1]: continue
    f=k[(k>=b)&(k<b+L)]; o=np.diff(f)
    if len(o)<8: continue
    print(f'\n## po pauzie {b-a:.0f} ms (o {b-tq[0]:.0f}): {len(o)} klatek, średnio {1000/o.mean():.0f} kl./s, odstępy:',' '.join(f'{x:.0f}' for x in o))
    for x,y in list(zip(f[:-1],f[1:]))[:14]:
        m=(t>=x)&(t<y); tt=t[m]; rr=r[m]; p=(rr=='p'); 
        ev=[(u-x,v) for u,v in zip(tt,rr) if v in 'bSw']; ser=[]
        for u,v in ev:
            if ser and ser[-1][0]==v and v=='b': ser[-1][2]=u; continue
            ser.append([v,u,u])
        print(f'  {y-x:4.0f} ms | przebiegów {p.sum():3d}, Mpix {n[m][p].sum()/1024:5.1f} |',' '.join(f'{v}{u:.0f}' if u==w else f'{v}{u:.0f}-{w:.0f}' for v,u,w in ser)[:110])
