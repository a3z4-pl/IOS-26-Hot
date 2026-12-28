import sys,os,struct,subprocess,collections as C
from concurrent.futures import ThreadPoolExecutor
S=sys.argv[1]; o=S+'/spv'; os.makedirs(o,exist_ok=True); L=[]
for r,_,fs in os.walk(S+'/bb'):
    for f in fs:
        d=open(os.path.join(r,f),'rb').read(); i=d.find(b'\x03\x02\x23\x07')
        if i<0: continue
        n=struct.unpack_from('<I',d,i-4)[0]*4
        if n>len(d)-i: n=struct.unpack_from('<I',d,i-4)[0]
        b=d[i:i+n]; k=f[:14]; open(f'{o}/{k}.spv','wb').write(b); L.append(k)
def ile(p):
    q=p+'.opt'; subprocess.run(['spirv-opt','-O',p,'-o',q],capture_output=True); d=open(q,'rb').read() if os.path.exists(q) else b''
    w=struct.unpack(f'<{len(d)//4}I',d); p=5; c=0; m=None
    while p<len(w):
        op,l=w[p]&0xffff,w[p]>>16
        if op==15: m=w[p+1]
        c+=op>=77 and op not in(248,247,246,253); p+=l
    return m,c
def f(k):
    a,b=f'{o}/{k}.spv',f'{o}/{k}.new'
    t=subprocess.run(['./test-pc',a,b],capture_output=True,text=True).stdout.split()
    v0=subprocess.run(['spirv-val','--target-env','vulkan1.3',a],capture_output=True,text=True); v=subprocess.run(['spirv-val','--target-env','vulkan1.3',b],capture_output=True,text=True)
    return k,list(map(int,t)),v0.returncode,v.returncode,v.stderr[:200],ile(a),ile(b)
R=list(ThreadPoolExecutor(12).map(f,L)); F=[r for r in R if r[5][0]==4 and r[5][1]]
print('shaderów',len(R),'fragmentowych',len(F)); print('poprawne przed/po',C.Counter((r[2]==0,r[3]==0) for r in R))
for r in R:
    if r[2]==0 and r[3]: print('ZEPSUTY',r[0],r[4]); break
print('zaokrągleń na shader',C.Counter(r[1][1] for r in F).most_common(6),'bez zmian',sum(r[1][0]==0 for r in F))
g=sorted(r[6][1]/r[5][1] for r in F); print('instrukcji po/przed: mediana %.2f, min %.2f, max %.2f'%(g[len(g)//2],g[0],g[-1])); print('suma',sum(r[5][1] for r in F),'->',sum(r[6][1] for r in F))
F.sort(key=lambda r:r[5][1]); print([(r[0][:8],r[5][1],r[6][1]) for r in F[::len(F)//14]])
