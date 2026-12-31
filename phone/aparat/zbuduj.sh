#!/bin/bash
# Aparat w iOS: libaparat.dylib (usługa cameracaptured) i libaparat-app.dylib (aplikacja Aparat). Bez SDK Apple: deklaracje w inc/apple.h
set -euo pipefail; cd "$(dirname "$(realpath "$0")")"; O=../out; mkdir -p $O
F="-target arm64-apple-ios16.0 -mcpu=cortex-a76 -O3 -fno-math-errno -fno-trapping-math -fblocks -fno-stack-protector -fvisibility=hidden -nostdinc -isystem $(clang -print-resource-dir)/include -Iinc -I. -DHAKIOS_IOS27 -DHAKIOS_CAMERA_CEPHEUS -Wall -Wno-unused-function -Wno-unused-variable -Wno-incompatible-library-redeclaration -Wno-pointer-sign"
for f in camera_isp camera_device inject_capture inject_camera_app zrodlo podglad; do clang $F -c -o $O/$f.o $f.c & done; wait
python3 - $O <<'P'
import subprocess,sys,glob
O=sys.argv[1]; n=['camera_isp','camera_device','inject_capture','inject_camera_app','zrodlo','podglad']
u=set(); d=set()
for f in n:
    for l in subprocess.run(['llvm-nm',f'{O}/{f}.o'],capture_output=True,text=True).stdout.splitlines():
        p=l.split(); (u if p[-2]=='U' else d).add(p[-1])
u-=d
lib={'cf':[],'cm':[],'cv':[],'ios':[],'objc':[],'sys':[]}
for s in sorted(u):
    k='cf' if s.startswith(('_CF','_kCF','___CF')) else 'cm' if s.startswith(('_CM','_kCM')) else 'cv' if s.startswith(('_CV','_kCV')) else 'ios' if s.startswith('_IOSurface') else 'objc' if s.startswith(('_objc_','_class_','_object_','_method_','_ivar_','_sel_')) else 'sys'
    lib[k].append(s)
path={'cf':'/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation','cm':'/System/Library/Frameworks/CoreMedia.framework/CoreMedia','cv':'/System/Library/Frameworks/CoreVideo.framework/CoreVideo','ios':'/System/Library/Frameworks/IOSurface.framework/IOSurface','objc':'/usr/lib/libobjc.A.dylib','sys':'/usr/lib/libSystem.B.dylib'}
for k,v in lib.items():
    if k=='sys': v=v+['dyld_stub_binder']
    open(f'{O}/ap-{k}.tbd','w').write(f"--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-ios ]\ninstall-name: '{path[k]}'\ncurrent-version: 1\nexports:\n  - targets: [ arm64-ios ]\n    symbols: [ {', '.join(repr(x) for x in v)} ]\n...\n")
P
L="ld64.lld -arch arm64 -platform_version ios 16.0 18.5 -dylib -adhoc_codesign"
$L -install_name /usr/local/lib/libaparat.dylib -o $O/libaparat.dylib $O/{camera_isp,camera_device,inject_capture,zrodlo,podglad}.o $O/ap-{cf,cm,cv,ios,objc,sys}.tbd
$L -install_name /usr/local/lib/libaparat-app.dylib -o $O/libaparat-app.dylib $O/inject_camera_app.o $O/ap-{cf,objc,sys}.tbd
