#!/bin/bash
# przejscie.c.in -> wynik/librelish_most.dylib (tablica 138 funkcji dla HotMetal2)
set -e; cd "$(dirname "$(realpath "$0")")"
SDK=${IOS_SDK:?path of an iPhoneOS SDK}
(cd ../most; python3 -c "import wepnij;print('\n'.join(n[1:] for n,_ in wepnij.symbole('stary/HotMetal2')[0]))") > nazwy.txt
python3 - <<'P'
import re
N=open('nazwy.txt').read().split(); t=open('przejscie.c.in').read(); W=set(re.findall(r'\bp_(nmb_\w+)\(',t)); H=open('../cepheus/phone/metal2/bridge/NativeMetalObjects.h').read()
assert not W-set(N),W-set(N); L=[('p_' if n in W else '')+n for n in N]
D='\n'.join(f'extern void {n}(void);' for n in N if n not in W and not re.search(rf'\b{n}\(',H))
open('przejscie.c','w').write(t.replace('@DEKL@',D).replace('@LISTA@',', '.join('(void *)'+x for x in L))); print(len(N),'funkcji, przepisanych',len(W))
P
clang -target arm64-apple-ios16.0 -isysroot $SDK -mcpu=cortex-a76 -O2 -Wall -fvisibility=hidden -dynamiclib -fuse-ld=lld -Wl,-adhoc_codesign -install_name @rpath/librelish_most.dylib -Wl,-rpath,@loader_path -o wynik/librelish_most.dylib przejscie.c wynik/librelish_nmb.dylib
ls -la wynik/librelish_most.dylib
