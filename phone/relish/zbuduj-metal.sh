#!/bin/bash
# Warstwa Metal z Relish (Rust) dla iOS: wynik/librelish_metal.a. SZYBKO=1: bez pełnego LTO (do sprawdzania kompilacji)
set -e
cd "$(dirname "$(realpath "$0")")"; D=$PWD; T=$HOME/.rustup/toolchains/1.98.1-x86_64-unknown-linux-gnu; mkdir -p wynik
[ -z "$SZYBKO" ] || export CARGO_PROFILE_RELEASE_LTO=off CARGO_PROFILE_RELEASE_CODEGEN_UNITS=16
IPHONEOS_DEPLOYMENT_TARGET=16.0 SDKROOT=${IOS_SDK:?path of an iPhoneOS SDK} RUSTFLAGS="-C target-cpu=cortex-a76" RUSTC=$T/bin/rustc nice $T/bin/cargo build --offline --release --manifest-path $D/relish-gpu/metal/Cargo.toml --target aarch64-apple-ios --target-dir $D/bud-metal${SZYBKO:+-szybko} > metal.log 2>&1 || { grep -E "^error" -A6 metal.log | head -60; tail -3 metal.log; exit 1; }
cp bud-metal${SZYBKO:+-szybko}/aarch64-apple-ios/release/librelish_metal.a wynik/; cp wynik/librelish_metal.a wynik/librelish_metal_pac.a; ls -la wynik/*.a
