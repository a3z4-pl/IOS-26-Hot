#!/usr/bin/env python3
"""profil.py PLIK : podsumowanie profilu z profil.sh (najdroższe wątki, biblioteki i funkcje)"""
import sys, struct, bisect, collections, subprocess, os
import nazwy as N
P=sys.argv[1]; M='cepheus/work/boot/HotMetal2-cepheus/HotMetal2.bundle/'
im=sorted((int(a,16),b.strip()) for a,b in (l.split(' ',1) for l in open(P+'.txt') if ' ' in l))
base={os.path.basename(b):a for a,b in im}
known={la:p for la,_,p in N.img}; byname={p:la for la,_,p in N.img}
slide=collections.Counter(a-byname[b] for a,b in im if b in byname).most_common(1)[0][0]
loc={}
for f in ('HotMetal2','libturnip.dylib','libvulkan_freedreno.dylib'):
    if f not in base: continue
    s=[]
    for l in subprocess.run(['llvm-nm','-n','-C',(M+f) if f!='libvulkan_freedreno.dylib' else 'szybkie-shadery/'+f],capture_output=True,text=True).stdout.split('\n'):
        q=l.split(' ',2)
        if len(q)==3 and q[0] and q[1] in 'tT': s.append((int(q[0],16),q[2]))
    loc[f]=(base[f],[x[0] for x in s],s,os.path.getsize(M+f) if f!='libvulkan_freedreno.dylib' else 1<<18)
C={}
def nm(a):
    if a in C: return C[a]
    r=None
    for f,(b,k,s,sz) in loc.items():
        if b<=a<b+sz+(1<<22):
            i=bisect.bisect_right(k,a-b)-1
            r=(f,s[i][1][:110] if i>=0 else hex(a-b)); break
    if not r:
        n=N.name(a-slide)
        if ': ' in n: l,x=n.split(': ',1); r=(l,x.rsplit(' + ',1)[0][:110])
        else: r=(n.split(' + ')[0] if '+' in n else '?',n)
    C[a]=r; return r
d=open(P+'.bin','rb').read(); Z=31*8; pr=[struct.unpack_from('<31Q',d,i) for i in range(0,len(d)//Z*Z,Z)]; pr=[p for p in pr if p[1]]
T=len(pr); print('próbek',T)
cp=collections.defaultdict(collections.Counter)
for p in pr: cp[p[0]&~7][p[0]&7]+=1
for t,c in sorted(cp.items(),key=lambda x:-sum(x[1].values()))[:4]: print(f'wątek {sum(c.values())*100/T:.0f}%: rdzenie',{k:f'{v*100/sum(c.values()):.0f}%' for k,v in sorted(c.items())})
pr=[(p[0]&~7,)+p[1:] for p in pr]
w=collections.Counter(p[0] for p in pr); print('wątki:',[f'{c*100/T:.0f}%' for _,c in w.most_common(8)])
top=collections.Counter(); lib=collections.Counter(); inc=collections.Counter(); wl=collections.defaultdict(collections.Counter)
for p in pr:
    st=[nm(p[1])]+[nm(x) for x in p[3:] if x]
    top[st[0]]+=1; lib[st[0][0]]+=1
    for x in set(st): inc[x]+=1; wl[p[0]][x]+=1
print('\nbiblioteki:',', '.join(f'{k} {v*100/T:.0f}%' for k,v in lib.most_common(12)))
print('\nWŁASNY CZAS'); [print(f'{v*100/T:5.1f}%  {k[0]}: {k[1]}') for k,v in top.most_common(32)]
print('\nZ WYWOŁANIAMI'); [print(f'{v*100/T:5.1f}%  {k[0]}: {k[1]}') for k,v in inc.most_common(75)]
if len(sys.argv)>2:
    for f in sys.argv[2:]:
        c=collections.Counter(); n=0
        for p in pr:
            if nm(p[1])[1]!=f: continue
            n+=1; st=[x for x in p[2:] if x][:9]; c[tuple(f'{nm(x)[0][:14]}:{nm(x)[1][-46:]}@{x-loc[nm(x)[0]][0]:x}' if nm(x)[0] in loc else nm(x)[1][:60] for x in st)]+=1
        print('\n###',f,n)
        for k,v in c.most_common(6): print(f'{v*100/T:.1f}%','\n      '.join(('',)+k))
