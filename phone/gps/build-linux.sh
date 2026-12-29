#!/bin/bash
# Buduje na PC program GPS „gps-mi9” (nazwa gpsd jest zajęta przez usługę Apple) (źródło: cepheus/phone/gps)
set -euo pipefail; cd "$(dirname "$(realpath "$0")")"; mkdir -p out
clang -target arm64-apple-ios16.0 -nostdinc -isystem "$(clang -print-resource-dir)/include" -ffreestanding -fno-stack-protector -O2 -Wall -Wextra -Wno-incompatible-library-redeclaration -c gps-mi9.c -o out/gpsd.o
S=$(llvm-nm -u out/gpsd.o | grep -oE '_[A-Za-z_0-9]+$' | sort -u | tr '\n' ',')
printf -- "--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-ios ]\ninstall-name: '/usr/lib/libSystem.B.dylib'\ncurrent-version: 1351\nexports:\n  - targets: [ arm64-ios ]\n    symbols: [ ${S}dyld_stub_binder ]\n...\n" > out/libSystem.tbd
ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -adhoc_codesign -e _main -dead_strip -o out/gps-mi9 out/gpsd.o out/libSystem.tbd
python3 ../../tools/podpisz.py out/gps-mi9 pl.mi9.gps com.apple.locationd.simulation com.apple.locationd.effective_bundle com.apple.locationd.preauthorized com.apple.locationd.status; ls -la out/gps-mi9
