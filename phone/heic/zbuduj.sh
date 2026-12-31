#!/bin/bash
# heic/zbuduj.sh : libheic.dylib, wyświetlanie zdjęć HEIC (opis w heic.c)
set -euo pipefail; cd "$(dirname "$(realpath "$0")")"; mkdir -p out
printf -- '--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-ios ]\ninstall-name: "/usr/lib/libSystem.B.dylib"\nexports:\n  - targets: [ arm64-ios ]\n    symbols: [ _dlsym, _mach_task_self_, _vm_protect, _sys_icache_invalidate, _memset, _memcpy, dyld_stub_binder ]\n...\n' > out/libSystem.tbd
clang -target arm64-apple-ios16.0 -march=armv8.3-a -ffreestanding -fno-stack-protector -fvisibility=hidden -O2 -Wall -c heic.c -o out/heic.o
ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -dylib -adhoc_codesign -install_name /usr/local/lib/libheic.dylib -o out/libheic.dylib out/heic.o out/libSystem.tbd
