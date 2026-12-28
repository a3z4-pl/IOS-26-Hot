#!/bin/bash
set -euo pipefail
cd "$(dirname "$(realpath "$0")")"
clang -target arm64-apple-ios16.0 -ffreestanding -fno-stack-protector -fvisibility=hidden -O2 -Wall -isystem ../wypelnianie/inc -c nakladka.c -o nakladka.o
ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -dylib -adhoc_codesign -install_name @rpath/libvulkan_freedreno.dylib -o libvulkan_freedreno.dylib nakladka.o libSystem.tbd
