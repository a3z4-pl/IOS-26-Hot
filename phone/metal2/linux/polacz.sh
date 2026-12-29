#!/bin/bash
# libnative_metal_bridge.a -> libhotmost.dylib (iOS arm64), potem HotMetal2 ze skokami do niej
set -euo pipefail; cd "$(dirname "$(realpath "$0")")"; A=bud/${CEL:-target}/aarch64-apple-ios/release/libnative_metal_bridge.a; STARY=${STARY:-stary/HotMetal2}; W=${W:-wynik}; mkdir -p $W
python3 - "$STARY" <<'P'
import sys,wepnij
S,_=wepnij.symbole(sys.argv[1]); t=open('hak.c.in').read()
open('bud/hak.c','w').write(t.replace('@DEKL@','\n'.join(f'extern void {n[1:]}(void);' for n,_ in S)).replace('@LISTA@',', '.join(f'(void *){n[1:]}' for n,_ in S)).replace('SLOTY)',hex(wepnij.SLOTY)+')'))
open('bud/eksport.txt','w').write('\n'.join(n for n,_ in S)+'\n')
P
clang -target arm64-apple-ios16.0 -mcpu=cortex-a76 -ffreestanding -O2 -Wall ${DEF:-} -c bud/hak.c -o bud/hak.o
l() { ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -dylib -dead_strip -adhoc_codesign -install_name @loader_path/libhotmost.dylib -exported_symbols_list bud/eksport.txt "$@" bud/hak.o $A ${DOD:-}; }
l -undefined dynamic_lookup -o bud/proba.dylib 2>&1 | grep -v "^$" | head -20 || true
U=$(llvm-nm -u bud/proba.dylib | awk '{print $NF}' | sort -u | paste -sd, | sed 's/,/, /g'); echo "importy: $U" | cut -c1-1500
case "$U" in *llvm_*|*__rust*) echo "importy spoza iOS"; exit 1;; esac
cat > bud/libSystem.tbd <<T
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-ios ]
install-name: '/usr/lib/libSystem.B.dylib'
current-version: 1351
exports:
  - targets: [ arm64-ios ]
    symbols: [ $U, dyld_stub_binder ]
...
T
l bud/libSystem.tbd -o $W/libhotmost.dylib; llvm-strip -x $W/libhotmost.dylib 2>/dev/null || true
python3 wepnij.py "$STARY" $W/HotMetal2; ls -l $W
