#!/usr/bin/env python3
"""Change the panel height compiled into a prebuilt SWEET 0151 kernel from the RMX1931's to the Mi 9's.

  set-panel-height.py KERNEL OUT

Same effect as the panel part of xnu/patches-26/0152 (panel 1080x2400 -> 1080x2340, logical canvas
1125x2499 -> 1125x2436), for when no Mac is at hand to build the kernel. Each instruction or constant
is located from its symbol and must be exactly the expected one, else nothing is written.
"""
import importlib.util, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location('inject_touch', os.path.join(HERE, 'inject-touch.py'))
_m = importlib.util.module_from_spec(_s); _s.loader.exec_module(_m)

OLD_H, NEW_H, OLD_L, NEW_L = 2400, 2340, 2499, 2436
PRESENT = '_sweet_gpu_present'
CLCD = '__ZN9AppleCLCD5startEP9IOService'
START, TOUCH = '__ZN13SweetHIDTouch5startEP9IOService', '__ZN13SweetHIDTouch5touchEibii'

movz = lambda rd, v: 0x52800000 | v << 5 | rd
cmpi = lambda rn, v: 0x7100001f | v << 10 | rn << 5
addi = lambda rd, rn, v: 0x11000000 | v << 10 | rn << 5 | rd
# (symbol, offset, encoder, registers, old value, new value)
CODE = [
    (PRESENT, 0xf0, movz, (19,), OLD_H, NEW_H),                 # frame.dh = PANEL_H
    (PRESENT, 0x150, cmpi, (9,), OLD_H - 2, NEW_H - 2),         # PANEL_H - dh <= 2
    (PRESENT, 0x194, movz, (10,), OLD_H, NEW_H),                # (PANEL_H - dh) / 2
    (CLCD, 0x104, cmpi, (8,), OLD_L, NEW_L),                    # fHeight <= SWEET_FB_LOGICAL_H
    (START, 0x70, movz, (8,), OLD_H, NEW_H),                    # fLogicalH, native
    (START, 0x78, movz, (10,), OLD_L, NEW_L),                   # fLogicalH
    (START, 0x88, addi, (11, 8), -OLD_H & 0xff, -NEW_H & 0xff), # fOffY = (fLogicalH - PANEL_H) / 2, modulo 128
    (TOUCH, 0x84, cmpi, (10,), OLD_H - 1, NEW_H - 1),           # clamp y
    (TOUCH, 0x88, movz, (8,), OLD_H - 1, NEW_H - 1),
    (TOUCH, 0xf0, movz, (30,), OLD_H, NEW_H),                   # fitH default
    (TOUCH, 0x454, movz, (8,), OLD_H - 1 - 48, NEW_H - 1 - 48), # the bottom edge
]
# 64-bit constants loaded by: adrp + ldr d at symbol+offset
DATA = [(PRESENT, 0x654, (1080, OLD_H), (1080, NEW_H)), (PRESENT, 0x924, (1080, OLD_H), (1080, NEW_H)),
        (CLCD, 0x110, (1125, OLD_L), (1125, NEW_L))]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    K = _m.MachO(open(sys.argv[1], 'rb').read())
    size = len(K.b)

    def sym(n):
        v = [s[3] for s in K.sym if s[0] == n]
        assert len(v) == 1, (n, v)
        return v[0]

    todo = []
    for name, off, enc, regs, old, new in CODE:
        va = sym(name) + off
        assert K.word(va) == enc(*regs, old), f'{name}+{off:#x}: {K.word(va):#010x}, expected {enc(*regs, old):#010x}'
        todo.append((K.off(va), struct.pack('<I', enc(*regs, new)), f'{name}+{off:#x}: {old} -> {new}'))
    for name, off, old, new in DATA:
        va = sym(name) + off
        ldr = K.word(va)
        assert ldr >> 22 == 0x3f5, f'{name}+{off:#x} is not ldr d'
        rn, imm = ldr >> 5 & 31, (ldr >> 10 & 0xfff) * 8
        for back in range(4, 64, 4):
            w = K.word(va - back)
            if w & 0x9f00001f == 0x90000000 | rn:
                break
        else:
            raise AssertionError(f'{name}+{off:#x}: no adrp')
        d = (w >> 29 & 3) | (w >> 5 & 0x7ffff) << 2
        at = ((va - back) & ~0xfff) + ((d - (1 << 21) if d >> 20 else d) << 12) + imm
        o = K.off(at)
        assert K.b[o:o + 8] == struct.pack('<II', *old), f'{at:#x}: {bytes(K.b[o:o + 8]).hex()}'
        todo.append((o, struct.pack('<II', *new), f'constant {at:#x}: {old} -> {new}'))
    for o, b, what in todo:
        K.b[o:o + len(b)] = b
        print(what)
    assert len(K.b) == size
    open(sys.argv[2], 'wb').write(K.b)


if __name__ == '__main__':
    main()
