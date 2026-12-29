"""shader-tekst.py LOG PROG [ILE] : NIR danego programu"""
import re,sys
L=[l.replace('MESA: info: ','').rstrip() for l in open(sys.argv[1],errors='replace')]
e=[n for n,l in enumerate(L) if ' prog '+sys.argv[2]+':' in l and 'instr,' in l][0]; a=max(n for n in range(e) if L[n].startswith('NIR (final'))
print(*[re.sub(r'^\s*(div|con)\s','',x)[:118] for x in L[a:a+int(sys.argv[3])]],sep='\n')
