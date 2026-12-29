#!/usr/bin/env python3
"""sledz.py PLIK [ILE] : oś czasu zgłoszeń z sledz.h"""
import sys,numpy as np,collections
d=np.fromfile(sys.argv[1],dtype=[('t','<u8'),('w','<u4'),('r','<u2'),('n','<u2')]); d=d[d['t']>0]; d=d[np.argsort(d['t'])]; t=(d['t']-d['t'][0])/1e6; r=[chr(x) for x in d['r']]
print(collections.Counter(r)); print('watki wg rodzaju',{k:collections.Counter(d['w'][np.array(r)==k].tolist()).most_common(3) for k in 'bpsw'})
n=int(sys.argv[2]) if len(sys.argv)>2 else 90; o=len(d)//2
for i in range(o,o+n): print(f'{t[i]-t[o]:8.2f} {r[i]} n={d["n"][i]} w{d["w"][i]%9973}')
g=np.array(r); s=t[g=='S']; w=t[g=='w']; b=t[g=='b']; dn=d['n']; f=[]
for i in range(1,len(s)-1):
    a=b[(b>s[i-1])&(b<s[i])]; k=w[w>s[i]]
    if len(a) and len(k): f.append((a[0],s[i],k[0],s[i-1],((g=='p')&(t>s[i-1])&(t<s[i])).sum(),((g=='p')&(dn>2000)&(t>s[i-1])&(t<s[i])).sum(), (w[w<a[0]][-1] if (w<a[0]).any() else np.nan)))
f=np.array(f); ok=(f[:,4]>25)&(np.diff(np.r_[f[0,1]-30,f[:,1]])<60); q=f[ok]; per=np.diff(np.r_[f[0,1]-30,f[:,1]])[ok]
m=lambda n,x: print(f'{n:52} {np.median(x):6.1f}  ({np.percentile(x,10):.1f}-{np.percentile(x,90):.1f}) ms')
print('ciezkich klatek',len(q),'przebiegow',np.median(q[:,4]),'pelnoekranowych',np.median(q[:,5]))
m('okres klatki',per); m('nagrywanie (pierwszy bufor -> zgloszenie)',q[:,1]-q[:,0]); m('grafika (zgloszenie -> koniec)',q[:,2]-q[:,1]); m('przerwa: koniec poprzedniej grafiki -> nagrywanie',q[:,0]-q[:,6]); m('przerwa: poprzednie zgloszenie -> nagrywanie',q[:,0]-q[:,3]); m('od poczatku nagrywania do gotowego obrazu',q[:,2]-q[:,0])
