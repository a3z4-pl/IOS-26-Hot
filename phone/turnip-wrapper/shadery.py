"""shadery.py LOG : programy grafiki z IR3_SHADER_DEBUG=shaderdb,nocache,fs wg długości (instrukcje, puste cykle, próbkowania, odczyty z pamięci, kill)"""
import re,sys
L=[l.replace('MESA: info: ','').rstrip() for l in open(sys.argv[1],errors='replace')]; S={};b=0
for n,l in enumerate(L):
    m=re.match(r'; (FRAG|VERT|\w+) prog (\S+): (\d+) instr, (\d+) nops',l)
    if not m: continue
    body=L[b:n]; b=n; t=' '.join(L[n:n+9]); c=lambda r:sum(re.search(r,x) is not None for x in body); g=lambda r:(re.search(r,t) or [0,'?'])[1]
    S[m[2]]=(m[1],int(m[3]),int(m[4]),c(r'\bsam\w*'),c(r'\b(ldib|ldg|isam|ldc)\b'),c(r'\bkill|demote'),g(r'(\d+) sstall'),g(r'(\d+) half'),g(r'(\d+) full'),n+1)
print('prog  instr puste sam ld kill czekanie half full linia')
for k,s in sorted(S.items(),key=lambda q:-q[1][1]):
    if s[0]=='FRAG': print(k,*s[1:])
