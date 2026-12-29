"""slad-powody.py SLEDZ NAGRANIE : dzieli klatki 25-60 ms na „system nic nie robił” (limit 30 kl./s) i „grafika/procesor nie zdążyły”"""
import sys,numpy as np
d=np.fromfile(sys.argv[1],dtype=[('t','<u8'),('w','<u4'),('r','<u2'),('n','<u2')]); d=d[d['t']>0]; d=d[np.argsort(d['t'])]; t=d['t']/1e6; r=np.array([chr(x) for x in d['r']])
q=np.fromfile(sys.argv[2],'<u8').reshape(-1,17); tq=q[:,0]/1e6; k=tq[np.nonzero(q[:,1])[0]]; R=[]; ok=0
for a,b in zip(k[:-1],k[1:]):
    if a<t[0] or b>t[-1]: continue
    if b-a<=25: ok+=1; continue
    if b-a>60: continue
    e=t[(t>a-12)&(t<b)]; e=np.r_[a-12,e,b]; dziura=np.diff(e); j=dziura.argmax(); przed=r[t<=e[j]+1e-6]
    R.append((a-tq[0],b-a,dziura[j],przed[-1] if len(przed) else '?'))
idle=[x for x in R if x[3]=='w' and x[2]>12]; gpu=[x for x in R if x[3]!='w' and x[2]>12]
print(f'dobrych {ok}, 25-60 ms: {len(R)}; system bezczynny {len(idle)}, czeka na grafikę {len(gpu)}, reszta {len(R)-len(idle)-len(gpu)}')
print('bezczynny o:',' '.join(f'{x[0]:.0f}' for x in idle)); print('grafika o:',' '.join(f'{x[0]:.0f}({x[2]:.0f})' for x in gpu)); print('reszta o:',' '.join(f'{x[0]:.0f}({x[1]:.0f}/{x[2]:.0f}{x[3]})' for x in R if x not in idle and x not in gpu))
