#!/bin/bash
set -euo pipefail; cd "$(dirname "$(realpath "$0")")"; mkdir -p out
clang -target arm64-apple-ios16.0 -ffreestanding -fno-stack-protector -fvisibility=hidden -O2 -Wall -c pasek.c -o out/pasek.o
ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -dylib -adhoc_codesign -install_name /usr/local/lib/libpasek.dylib -o out/libpasek.dylib out/pasek.o ../szybkie-shadery/libSystem.tbd
