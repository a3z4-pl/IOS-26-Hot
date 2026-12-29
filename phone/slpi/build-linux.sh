#!/bin/bash
# Buduje na PC „slpid” (układ czujników) z cepheus/phone/slpi i ładowarką z cepheus/phone/adsp
set -euo pipefail; cd "$(dirname "$(realpath "$0")")"; mkdir -p out; O=(); Z=../cepheus/phone
for f in slpi/slpid adsp/adsp_hw; do o=out/$(basename $f).o
	clang -target arm64-apple-ios16.0 -DCEPHEUS -DSLPI -nostdinc -isystem "$(clang -print-resource-dir)/include" -isystem ../dzwiek/inc -ffreestanding -fno-stack-protector -ffunction-sections -O2 -Wall -Wextra -Wno-four-char-constants -Wno-unused-parameter -c $Z/$f.c -o $o; O+=($o); done
S=$(llvm-nm -u "${O[@]}" | grep -oE '_[A-Za-z_0-9]+$' | sort -u | grep -vE '^_(adsp_|smem_|smp2p_|pm_|rd32|wr32|now_ms|delay_ms|apcs_|slpi_|g_)' | tr '\n' ',')
printf -- "--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-ios ]\ninstall-name: '/usr/lib/libSystem.B.dylib'\ncurrent-version: 1351\nexports:\n  - targets: [ arm64-ios ]\n    symbols: [ ${S}dyld_stub_binder ]\n...\n" > out/libSystem.tbd
ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -adhoc_codesign -e _main -dead_strip -o out/slpid "${O[@]}" out/libSystem.tbd; llvm-nm -u out/slpid | tr '\n' ' '; echo; ls -la out/slpid
