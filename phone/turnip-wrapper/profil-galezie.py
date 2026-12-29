"""profil-galezie.py PROFIL NAGRANIE [PRÓG_MS] : główny wątek w najdłuższych klatkach; drzewo wywołań (od góry), udział w ms na klatkę"""
import sys,io,contextlib,collections,struct,numpy as np
P0,Rn=sys.argv[1:3]; prog=float(sys.argv[3]) if len(sys.argv)>3 else 120; MIN=float(sys.argv[4]) if len(sys.argv)>4 else 5
sys.argv=['profil.py',P0]
with contextlib.redirect_stdout(io.StringIO()): exec(open('profil.py').read(),globals())
d=open(P0+'.bin','rb').read(); S=[r for r in struct.iter_unpack('<31Q',d[:len(d)//248*248]) if r[1]]
r=np.fromfile(Rn,'<u8').reshape(-1,17); t=r[:,0]/1e6; i=np.nonzero(r[:,1])[0]; G=[(t[a],t[b]) for a,b in zip(i[:-1],i[1:]) if prog<t[b]-t[a]<=250]; M=1<<25
g=collections.Counter(x[0]&~7 for x in S).most_common(1)[0][0]
ms=sum(b-a for a,b in G); sel=[x for x in S if x[0]&~7==g and any(a%M<=x[1]>>39<=b%M for a,b in G)]; k=ms/max(1,len(sel))/max(1,len(G))
print('klatek',len(G),'próbek',len(sel),'ms na próbkę na klatkę',round(k,3))
st=[]
for x in sel:
    p=[(x[1]&0x7fffffffff)]+[a for a in x[2:] if a]; st.append([nm(a) for a in p])
inc=collections.Counter(); own=collections.Counter(); lib=collections.Counter()
for s in st:
    for q in set(s): inc[q]+=1
    own[s[0]]+=1; lib[s[0][0]]+=1
print('BIBLIOTEKI', ', '.join(f'{a} {c*k:.0f}' for a,c in lib.most_common(14)))
for (l,f),c in inc.most_common(170):
    if l.startswith(('SpringBoard','SplashB','FrontBoard','BaseBoard','Backlight','RunningB','ImageIO','CoreGraphics','CoreText','QuartzCore','IOKit','IOSurface','CoreUI','UIKitCore','AppleJPEG','libsystem_kernel','Foundation','CoreAnim','SwiftUI','AttributeGraph')) or 'xpc' in f: print(f'{c*k:6.1f} {l[:18]:18} {f[:110]}')

print('WŁASNY CZAS'); 
for (l,f),c in own.most_common(60): print(f'{c*k:6.1f} {l[:22]:22} {f[:90]}')
print('KTO WOŁA libobjc'); wo=collections.Counter()
for s in st:
    if s[0][0].startswith('libobjc'):
        j=next((q for q in s if not q[0].startswith('libobjc')),('?','?')); wo[(s[0][1][:44],j[0][:16],j[1][:60])]+=1
for q,c in wo.most_common(25): print(f'{c*k:6.1f}',*q)
