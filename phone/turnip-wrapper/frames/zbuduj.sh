#!/bin/bash
# Buduje na PC narzędzie „ruch” dla iOS
set -euo pipefail
cd "$(dirname "$(realpath "$0")")"
clang -target arm64-apple-ios16.0 -ffreestanding -fno-stack-protector -Os -Wall -Wextra -c ruch.c -o ruch.o
ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -adhoc_codesign -e _main -o ruch ruch.o libSystem.tbd
