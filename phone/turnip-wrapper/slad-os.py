"""slad-os.py PLIK.csv [OD_MS DO_MS] : bez zakresu: zajętość grafiki co 100 ms (ostatnie 6 s); z zakresem (ms od końca, np. 1500 1380): każdy przebieg po kolei"""
import sys,re
P=[];st={}
for l in open(sys.argv[1]):
    a=l.split(',',4)
    if len(a)<5 or not a[2].isdigit(): continue
    k=a[3].replace('start_','').replace('end_','')
    if k not in('render_pass','compute','copy_buffer_to_image','copy_image_to_buffer','copy_image','blit','copy_buffer','slow_clear_lrz'): continue
    if a[3][0]=='s': st[k]=(int(a[2]),a[4])
    elif k in st: s,o=st.pop(k); P.append((s,int(a[2]),k,o+' '+a[4].strip()))
P.sort(); T=max(p[1] for p in P); ms=lambda x:(T-x)/1e6
if len(sys.argv)<4:
    B={}
    for s,e,k,o in P:
        i=int(ms(s)//100); c=B.setdefault(i,[0,0,0,0]); c[0]+=(e-s)/1e6; c[1]+=1; c[2]+=(e-s)/1e6*(k=='compute'); c[3]+=(e-s)/1e6*(k not in('compute','render_pass'))
    for i in sorted(B,reverse=True):
        if i<60: c=B[i]; print(f'{i*100+100:5d}..{i*100:<5d} grafika {c[0]:5.1f} ms, przebiegów {c[1]:3d}, obliczenia {c[2]:5.1f}, kopie {c[3]:4.1f}')
else:
    A,Z=float(sys.argv[2]),float(sys.argv[3]); pop=None
    for s,e,k,o in P:
        if A>=ms(s)>=Z:
            d=dict(re.findall(r'(\w+)=([^,\s]+)',o)); w=' '.join(f'{x}={d[x]}' for x in('width','height','numberOfBins','binWidth','binHeight','attachment_count','MRTs','samples','drawCount','indirect','num_groups_x','num_groups_y','local_size_x','local_size_y','hash','cs_hash') if x in d)
            print(f'{A-ms(s):7.2f} +{(e-s)/1e6:5.2f} {"  przerwa %.1f"%((s-pop)/1e6) if pop and s-pop>1.5e6 else ""} {k} {w or o[:120]}'); pop=e
