"""profil-kategorie.py PROFIL NAGRANIE [PRÓG_MS] : ile ms na długą klatkę zajmują wybrane rodzaje pracy głównego wątku (z wywołaniami; kategorie mogą się nakładać)"""
import sys,io,contextlib,re
with contextlib.redirect_stdout(io.StringIO()): exec(open('profil-galezie.py').read(),globals())
K={'dzienniki (os_log, signpost)':r'os_log|signpost|_os_trace|OSLog|BSLog|SBLog','opisy tekstowe':r'description|AppendFormat|stringWithFormat|DescriptionBuilder|DescriptionStream','pasek stanu':r'StatusBar|STUI','cechy widoków (traits)':r'[Tt]rait','auto layout':r'NSIS|NSLayout|AutoLayout|updateConstraints','xpc i komunikaty':r'xpc|mach_msg|BSServiceConnection|FBSScene|FBScene','ikony':r'Icon','modyfikatory przełącznika':r'Modifier','obrazy':r'JPEG|ImageIO|CGImage|CUI','commit CA':r'commit_transaction','pamięć':r'malloc|xzm_|free$','preferencje':r'CFPref|NSUserDefaults|PTSettings|_settings','wyszukiwanie klas/metod wolne':r'lookUpImp|getMethodNoSuper|class_getInstance|_objc_msgSend_uncached|cache_fill','NSNotification':r'NSNotif|CFXNotif|CFNotif'}
n=len(st); print('klatek',len(G),'ms/klatkę',round(n*k))
for a,w in K.items(): r=re.compile(w); print(f'{sum(any(r.search(q[1]) for q in s) for s in st)*k:6.1f} ms  {a}')
import collections
b=collections.Counter()
for s in st:
    for q in s:
        if q[0]=='SpringBoard' and q[1].startswith('-['): b[q[1]]+=1; break
print('NAJBLIŻSZA METODA SPRINGBOARD:'); [print(f'{c*k:6.1f} {a[:120]}') for a,c in b.most_common(25)]
