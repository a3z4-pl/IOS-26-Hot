#!/bin/bash
# Buduje most (Rust) dla iOS na Linuksie, z LTO i pod Cortex-A76
cd "$(dirname "$(realpath "$0")")"; B=$PWD/bud; T=$HOME/.rustup/toolchains/1.98.1-x86_64-unknown-linux-gnu
NMB_FIXTURE_AIR=$B/runtime_examples.air NMB_FC_AIR=$B/function_constant.air IPHONEOS_DEPLOYMENT_TARGET=16.0 SDKROOT=$B RUSTFLAGS="-C target-cpu=cortex-a76 $2" \
 RUSTC=$T/bin/rustc nice $T/bin/cargo build --release --manifest-path $B/Cargo.toml --target aarch64-apple-ios --target-dir $B/target-$1 
