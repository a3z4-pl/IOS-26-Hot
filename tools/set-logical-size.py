#!/usr/bin/env python3
"""Change the logical screen size (what iOS draws) compiled into a kernel that went through set-panel-height.py.

  set-logical-size.py KERNEL OUT WIDTH HEIGHT      e.g. 828 1792, the iPhone 11's screen

Only the constant AppleCLCD::start loads into fLogicalW/fLogicalH changes: the GPU present scales any frame to the panel and
touches are normalised to that fit. The device tree has to say the same (mkadt.py --canvas=828x1792@2).
"""
import importlib.util, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location('inject_touch', os.path.join(HERE, 'inject-touch.py'))
_m = importlib.util.module_from_spec(_s); _s.loader.exec_module(_m)
K = _m.MachO(open(sys.argv[1], 'rb').read())
va, = [s[3] for s in K.sym if s[0] == '__ZN9AppleCLCD5startEP9IOService']
pc, ldr = va + 0x10c, K.word(va + 0x110)
w = K.word(pc)
assert w & 0x9f00001f == 0x90000008 and ldr >> 22 == 0x3f5 and ldr >> 5 & 31 == 8, 'not the expected adrp x8 / ldr d'
d = (w >> 29 & 3) | (w >> 5 & 0x7ffff) << 2
at = (pc & ~0xfff) + ((d - (1 << 21) if d >> 20 else d) << 12) + (ldr >> 10 & 0xfff) * 8
o = K.off(at)
assert bytes(K.b[o:o + 8]) == struct.pack('<II', 1125, 2436), bytes(K.b[o:o + 8]).hex()
K.b[o:o + 8] = struct.pack('<II', int(sys.argv[3]), int(sys.argv[4]))
open(sys.argv[2], 'wb').write(K.b)
print(f'constant {at:#x}: 1125x2436 -> {sys.argv[3]}x{sys.argv[4]}')
