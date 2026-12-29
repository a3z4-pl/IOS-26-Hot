#!/bin/bash
# Buduje gallium freedreno z Relish dla iOS (arm64) na Linuksie. Użycie: ./zbuduj-mesa.sh [CELE...]  (NOWY=1: konfiguracja od zera)
# SDK: tylko do odczytu, nic z niego nie trafia do gita.
set -e
cd "$(dirname "$(realpath "$0")")"; D=$PWD; R=$D/relish-gpu; T=$D/mesa; B=$D/bud-mesa; ABI=$(realpath ../cepheus/phone/turnip)
SDK=${SDK:-${IOS_SDK:?path of an iPhoneOS SDK}}
export PYTHONPATH=$D/py
G=$T/src/gallium/targets/relish; mkdir -p $T/src/freedreno/drm/darwin/compat $G $T/src/compiler/air wynik
k() { for f in "${@:2}"; do cmp -s "$f" "$1/$(basename "$f")" || cp "$f" "$1/"; done; }
k $T/src/freedreno/drm/darwin $R/src/freedreno/drm/darwin/*.[ch]; k $T/src/freedreno/drm/darwin/compat $R/src/freedreno/drm/darwin/compat/*.h
k $T/src/compiler/air $R/src/compiler/air/*.[ch] $R/src/compiler/air/meson.build
k $G $R/tools/{m2test,m3run,relish_renderonly}.c $R/tools/m4/{galliumbench,relish_metalbench,relish_surface}.c $R/src/gallium/relish_gallium.[ch]
for a in librelish_metal.a librelish_metal_pac.a; do [ -f wynik/$a ] && k $G wynik/$a; done
echo "/* arm64: bez podpisywania wskaźników */" > pac.tmp; mkdir -p pac; mv pac.tmp pac/relish_pac.c; k $G pac/relish_pac.c
id=$(cat $R/patches/mesa/*.patch latki-unixnu/* | sha256sum | cut -c1-32); id2=$( (echo $id; cat $R/src/gallium/relish_gallium.[ch] $R/src/compiler/air/*.[ch]) | sha256sum | cut -c1-32)
w() { echo "#define $2 \"$3\"" > $1.n; cmp -s $1.n $1 && rm $1.n || mv $1.n $1; }
w $T/src/freedreno/ir3/relish_ir3_cache_id.h RELISH_IR3_CACHE_ID $id; w $G/relish_nir_cache_id.h RELISH_NIR_CACHE_ID $id2
F="'-target', 'arm64-apple-ios16.0', '-isysroot', '$SDK'"
cat > ios.cross <<X
[binaries]
c = 'clang'
cpp = 'clang++'
objc = 'clang'
ar = 'llvm-ar'
strip = 'llvm-strip'
pkg-config = '/usr/bin/false'
[host_machine]
system = 'darwin'
cpu_family = 'aarch64'
cpu = 'arm64'
endian = 'little'
[properties]
needs_exe_wrapper = true
[built-in options]
c_args = [$F, '-mcpu=cortex-a76']
cpp_args = [$F, '-mcpu=cortex-a76']
objc_args = [$F]
c_link_args = [$F, '-fuse-ld=lld', '-Wl,-U,_relish_note_c', '-Wl,-U,_relish_ir3_variant_note']
cpp_link_args = [$F, '-fuse-ld=lld', '-Wl,-U,_relish_note_c', '-Wl,-U,_relish_ir3_variant_note']
objc_link_args = [$F, '-fuse-ld=lld', '-Wl,-U,_relish_note_c', '-Wl,-U,_relish_ir3_variant_note']
X
[ -z "$NOWY" ] || rm -rf $B
if [ ! -f $B/build.ninja ]; then rm -rf $B; meson setup $B $T --cross-file ios.cross -Dgallium-drivers=freedreno -Dvulkan-drivers= -Dfreedreno-kmds=darwin -Dtu-darwin-abi-dir=$ABI \
 -Dplatforms=macos -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dopengl=false -Dgles1=disabled -Dgles2=disabled -Dllvm=disabled -Dxmlconfig=disabled -Dtools= -Dbuild-tests=false \
 -Dvideo-codecs= -Dvulkan-layers= -Dlibunwind=disabled -Dlmsensors=disabled -Dvalgrind=disabled -Dexpat=disabled -Dzstd=disabled -Dshader-cache=enabled -Dperfetto=false \
 -Dbuildtype=release -Db_ndebug=true --wrap-mode=nodownload > konfiguracja.log 2>&1 || { tail -25 konfiguracja.log; exit 1; }; fi
for c in "${@:-relish-m2test}"; do nice ninja -k 0 -j 10 -C $B src/gallium/targets/relish/$c > budowa.log 2>&1 || { grep -E "error:|undefined|FAILED" budowa.log | head -${ILE:-30}; exit 1; }; cp $B/src/gallium/targets/relish/$c wynik/; ls -la wynik/$c; done
