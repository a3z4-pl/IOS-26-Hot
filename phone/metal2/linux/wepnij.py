#!/usr/bin/env python3
"""wepnij.py STARY_HotMetal2 WYJŚCIE : skoki nmb_* -> tablica -> libhotmost.dylib, LC_LOAD_DYLIB, nowe sumy stron"""
import sys,struct,subprocess,importlib.util
SLOTY=0x132a000
def symbole(p):
    r=[l.split() for l in subprocess.run(['llvm-nm','-n',p],capture_output=True,text=True,check=True).stdout.split('\n')]
    r=[(int(q[0],16),q[2]) for q in r if len(q)==3 and q[1] in 'tT']; k=sorted({a for a,_ in r}); return sorted((n,a) for a,n in r if n.startswith('_nmb_')),k
if __name__=='__main__':
    d=bytearray(open(sys.argv[1],'rb').read()); S,k=symbole(sys.argv[1]); assert len(S)==138
    nx=sorted(a for _,a in S); fs=set(k)
    K=sorted(fs); konce={a:min(x for x in K if x>a) for _,a in S}; assert len(konce)==137           # jedyna wspólna para: heap_size = heap_allocated_size, w nowym też
    duza=max((a for _,a in S),key=lambda a:konce[a]-a); wolne=duza+12
    def skok(gdzie,z): pd=(z>>12)-(gdzie>>12); struct.pack_into('<3I',d,gdzie,0x90000010|(pd&3)<<29|(pd>>2&0x7ffff)<<5,0xf9400210|(z&0xfff)//8<<10,0xd61f0200)
    for i,(n,a) in enumerate(S):
        z=SLOTY+8*i
        if konce[a]-a>=12: skok(a,z); continue
        assert wolne+12<=konce[duza]; skok(wolne,z); struct.pack_into('<I',d,a,0x14000000|(wolne-a>>2&0x3ffffff)); print('krótka',n,konce[a]-a,'B'); wolne+=12
    n,sz=struct.unpack_from('<II',d,16); nm=b'@loader_path/libhotmost.dylib\0'; cs=(24+len(nm)+7)&~7; e=32+sz; assert e+cs<=0x4000 and not any(d[e:e+cs])
    d[e:e+cs]=struct.pack('<6I',0xc,cs,24,2,0x10000,0x10000)+nm.ljust(cs-24,b'\0'); struct.pack_into('<II',d,16,n+1,sz+cs)
    sp=importlib.util.spec_from_file_location('wl','../cepheus/tools/set-wland-cepheus.py'); wl=importlib.util.module_from_spec(sp); sp.loader.exec_module(wl); wl.resign(d); open(sys.argv[2],'wb').write(d)
