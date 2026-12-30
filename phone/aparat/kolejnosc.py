"""kolejnosc.py PLIK: z nagrania wiersza panelu (ruch Y S) przy aparat-pasy-y: która klatka (faza 0..9) była na ekranie i jak długo"""
import sys,numpy as np,collections
d=np.fromfile(sys.argv[1],dtype=np.uint8).reshape(-1,4328); t=d[:,:8].copy().view('<u8')[:,0]/1e6; w=d[:,8:].reshape(len(d),1080,4)[:,:,1].astype(float)
x=np.arange(1080); f=[]
for r in w:
    r=r-r.mean(); z=(r*np.exp(-2j*np.pi*x/216)).sum(); f.append((-np.angle(z)/(2*np.pi)*10)%10)
f=np.array(f); a=np.unwrap(f,period=10); k=np.round(np.diff(a)*2)/2; g=np.diff(t)
zn=np.sign(np.median(k[k!=0])) if (k!=0).any() else 1; k*=zn
print(len(d),'zmian w %.1f s;'%((t[-1]-t[0])/1000),'skok o ile klatek:',sorted(collections.Counter(k.tolist()).items()))
print('odstępy ms:',sorted(collections.Counter((np.round(g/16.67)*17).astype(int).tolist()).items()))
print('kolejno (skok@ms):',' '.join('%g@%.0f'%(p,q) for p,q in zip(k[:70],g[:70])))
