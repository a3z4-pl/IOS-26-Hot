#!/usr/bin/env python3
"""slad-suma.py PLIK.csv [SEKUNDY] : z ostatnich sekund nagrania: na jakie przebiegi idzie czas grafiki (rozmiar, MSAA, liczba wyjść) i jak wyglądają najcięższe chwile"""
import sys,re,collections
S=float(sys.argv[2]) if len(sys.argv)>2 else 5; P=[];st={}
for l in open(sys.argv[1]):
    a=l.split(',',4)
    if len(a)<5 or not a[2].isdigit(): continue
    b,t,e=a[1],int(a[2]),a[3]
    k=e.replace('start_','').replace('end_','')
    if k not in('render_pass','compute','copy_buffer_to_image','copy_image_to_buffer','copy_image','blit','copy_buffer','update_buffer','slow_clear_lrz'): continue
    if e[0]=='s': st[k]=(t,a[4]+(" " if k!="compute" else ""))
    elif k in st:
        s,o=st.pop(k); g=lambda n:(re.search(r'\b%s=([^,]*)'%n,o) or [0,'?'])[1]
        n=f"{g('width')}x{g('height')} ms{g('maxSamples')} cl{g('clearCPP')} ld{g('loadCPP')} st{g('storeCPP')}" if k=='render_pass' else k+" "+"x".join(re.findall(r"num_groups_[xyz]=(\d+)",o))+" "+(re.search(r"cs_sha1=(\w{6})",o) or [0,""])[1]
        P.append((s,t-s,n,k,(re.search(r'tiledRender=(\w+)',a[4]) or [0,''])[1],int((re.search(r'drawCount=(\d+)',a[4]) or [0,0])[1])))
K=max(p[0] for p in P); P=[p for p in P if p[0]>K-S*1e9]; c=collections.defaultdict(lambda:[0,0,0])
for s,d,n,k,ti,dr in P:
    x=c[n+(' kafle' if ti=='true' else '')]; x[0]+=d/1e6; x[1]+=1; x[2]=max(x[2],d/1e6)
print('razem %.0f ms z %.0f s'%(sum(x[0] for x in c.values()),S))
for n,x in sorted(c.items(),key=lambda q:-q[1][0])[:22]: print('%7.0f ms %5d razy  śr. %6.2f  maks. %6.1f  %s'%(x[0],x[1],x[0]/x[1],x[2],n))
if len(sys.argv)>3:	# trzeci argument: ILE najcięższych okien 25 ms rozpisać po kolei
    P.sort(); W=[]
    for i,p in enumerate(P): W.append((sum(q[1] for q in P[i:i+200] if q[0]<p[0]+25e6)/1e6,p[0]))
    uz=[]
    for w,s in sorted(W,reverse=True):
        if any(abs(s-u)<40e6 for u in uz): continue
        uz.append(s); print(f'\n== okno od {(s-K)/1e9:.3f} s: {w:.1f} ms')
        for q in P:
            if s<=q[0]<s+25e6 and q[1]>7e5: print(f'  {(q[0]-s)/1e6:5.1f} {q[1]/1e6:6.2f} ms rysowań {q[5]:3d} {q[2]} {"kafle" if q[4]=="true" else ""}')
        if len(uz)>=int(sys.argv[3]): break
