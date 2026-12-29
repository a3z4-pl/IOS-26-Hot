#!/usr/bin/env python3
"""Put the Mi 9 touch driver (cepheus_touch.c from xnu/patches-26/0152) into a prebuilt SWEET kernel.

  inject-touch.py KERNEL OUT [--source cepheus_touch.c]

For when no Mac is at hand to build the kernel. The driver is compiled here with clang, and its code
replaces that of the flame/sweet/RMX1931 touch drivers (other phones' hardware); its variables go to the
zero-filled slack behind __DATA,__common. bsd_init's call of rmx1931_audio_init (also other hardware)
becomes the call of cepheus_touch_init, and the calls of the replaced drivers become NOPs. Everything the
script relies on is checked against the kernel, and it stops when anything differs.
"""
import os, re, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PATCH = os.path.join(HERE, '../xnu/patches-26/0152-cepheus-board-and-touch.patch')
FIRST, KEEP = '_sweet_touch_init', '_rmx_abort'     # the code replaced: from FIRST up to KEEP (still used)
REPLACED = ('_sweet_touch_init', '_sweet_fts_init', '_rmx1931_touch_init')
HOOK = '_rmx1931_audio_init'
REDIRECT = (    # calls of (2) inside (1) go to (3); how many there have to be, None: any
    ('_sweet_gpu_present', '_a6_blit_ib', '_cepheus_flip_blit', None),
    ('_sweet_gpu_present', '_a6_submit_ib_async', '_cepheus_flip_submit', 1),
    ('__ZN9AppleCLCD10vsyncFiredEP8OSObjectP18IOTimerEventSource', '_mach_absolute_time', '_cepheus_flip_now', None),
    ('__ZN9AppleCLCD7presentEPKh', '__ZN9AppleCLCD10presentGPUEPKh', '_cepheus_flip_present', 1),
)
CALM = (       # the same for cepheus_calm.c
    ('_sweet_hid_key', '_sweet_cpufreq_boost', '_cepheus_calm_touch', 1),
    ('_sweet_hid_touch', '_sweet_cpufreq_boost', '_cepheus_calm_touch', 1),
    ('__ZN26SweetAcceleratorUserClient8v2MethodEjPKvjPvPj', '_sweet_cpufreq_boost', '_cepheus_calm_submit', 1),
    ('__ZN29IOMobileFramebufferUserClient14externalMethodEjP25IOExternalMethodArgumentsP24IOExternalMethodDispatchP8OSObjectPv',
     '_sweet_cpufreq_note_swap', '_cepheus_calm_swap', 1),
    ('_sweet_rpmh_write', '_rh_send_cmds', '_cepheus_rpmh_send', 1),      # cepheus_rpmh.c
    ('_sweet_rpmh_vreg_enable', '_rh_send_cmds', '_cepheus_rpmh_send', 1),
)
NOP = 0xd503201f


class MachO:
    def __init__(self, data):
        self.b, self.seg, self.sect, self.sym = bytearray(data), [], [], []
        magic, _, _, _, n = struct.unpack_from('<5I', data)
        assert magic == 0xfeedfacf
        o = 32
        for _ in range(n):
            c, s = struct.unpack_from('<II', data, o)
            if c == 0x19:
                va, vs, fo, fs, _, _, ns, _ = struct.unpack_from('<4Q4I', data, o + 24)
                self.seg.append((data[o + 8:o + 24].rstrip(b'\0').decode(), va, vs, fo, fs))
                for q in range(o + 72, o + 72 + 80 * ns, 80):
                    a, z = struct.unpack_from('<2Q', data, q + 32)
                    off, al, ro, nr, fl = struct.unpack_from('<5I', data, q + 48)
                    self.sect.append(dict(name=data[q:q + 16].rstrip(b'\0').decode(), addr=a, size=z, off=off,
                                          align=1 << al, rel=ro, nrel=nr, zero=(fl & 0xff) == 1))
            elif c == 2:
                so, ns, st, _ = struct.unpack_from('<4I', data, o + 8)
                for q in range(so, so + 16 * ns, 16):
                    x, t, sc, _, v = struct.unpack_from('<IBBHQ', data, q)
                    self.sym.append((data[st + x:data.index(b'\0', st + x)].decode(), t, sc, v))
            o += s

    def off(self, va):
        for _, a, _, fo, fs in self.seg:
            if a <= va < a + fs:
                return fo + va - a
        raise SystemExit(f'{va:#x} is not in the file')

    def word(self, va, new=None):
        o = self.off(va)
        if new is not None:
            struct.pack_into('<I', self.b, o, new)
        return struct.unpack_from('<I', self.b, o)[0]


def compile_driver(source):
    out = tempfile.mkstemp(suffix='.o')[1]
    inc = os.path.join(HERE, 'kstub')
    text = re.sub(r'#include <[^>]+>', '', source)
    p = subprocess.run(['clang', '--target=arm64-apple-ios', '-O2', '-ffreestanding', '-fno-builtin',
                        '-fno-stack-protector', '-mgeneral-regs-only', '-fno-common', '-Wall', '-Werror=implicit',
                        '-mllvm', '-enable-machine-outliner=never', '-DARM64_BOARD_CONFIG_SWEET',
                        '-include', os.path.join(inc, 'all.h'), '-x', 'c', '-c', '-', '-o', out],
                       input=text, text=True)
    p.check_returncode()
    data = open(out, 'rb').read()
    os.unlink(out)
    return MachO(data)


def main():
    kernel, out = sys.argv[1:3]
    if '--source' in sys.argv:
        source = open(sys.argv[sys.argv.index('--source') + 1]).read()
    else:
        part = open(PATCH).read().split('+++ b/bsd/dev/cepheus_touch.c\n')[1].split('\ndiff --git')[0]
        source = '\n'.join(l[1:] for l in part.split('\n') if l.startswith('+')) + '\n'
    # the Mi 9's extra memory for the GPU pool rides along: same hook, before anything opens the GPU
    entry_line = 'void\ncepheus_touch_init(void)\n{\n'
    assert source.count(entry_line) == 1
    pool = open(os.path.join(HERE, 'cepheus_pool.c')).read()
    head, tail = source.split(entry_line)
    tail = tail.replace('\tPE_parse_boot_argn("ceptouch"', '\tcepheus_pool_init();\n\tcepheus_battery_init();\n\tcepheus_use_init();\n\tcepheus_calm_init();\n\tPE_parse_boot_argn("ceptouch"', 1)
    assert 'cepheus_battery_init();' in tail
    # and frames without tearing (cepheus_flip.c); --no-flip leaves them out
    flip = '' if '--no-flip' in sys.argv else open(os.path.join(HERE, 'cepheus_flip.c')).read()
    # and the real battery percentage (cepheus_battery.c)
    battery = open(os.path.join(HERE, 'cepheus_battery.c')).read()
    # and use counts of surfaces (cepheus_use.c)
    use = open(os.path.join(HERE, 'cepheus_use.c')).read()
    # and less power while nothing moves (cepheus_calm.c, needs the flip's declarations)
    calm = open(os.path.join(HERE, 'cepheus_calm.c')).read() if flip else 'static void cepheus_calm_init(void) {}\n'
    # and memory-bus and rail votes that do not give up on a finished one (cepheus_rpmh.c)
    if flip:
        calm += open(os.path.join(HERE, 'cepheus_rpmh.c')).read()
    source = head + pool + flip + battery + use + calm + entry_line + tail
    K, D = MachO(open(kernel, 'rb').read()), compile_driver(source)
    ksym = {}
    for name, t, _, v in K.sym:
        if not t & 0xe0 and v:
            ksym.setdefault(name, set()).add(v)

    def ks(name):
        assert len(ksym.get(name, ())) == 1, f'{name}: {len(ksym.get(name, ()))} symbols in the kernel'
        return next(iter(ksym[name]))

    lo, hi = ks(FIRST), ks(KEEP)
    text = next(s for s in K.seg if s[0] == '__TEXT_EXEC')
    assert text[1] <= lo < hi < text[1] + text[4]
    data = next(s for s in K.seg if s[0] == '__DATA')
    used = max(s['addr'] + s['size'] for s in K.sect if data[1] <= s['addr'] < data[1] + data[2])
    dlo, dhi = (used + 255) & ~255, data[1] + data[2]
    assert dlo > data[1] + data[4], 'the slack is not zero-filled'

    # nothing outside may enter the replaced code, except the calls that are taken out below
    words = struct.unpack_from(f'<{text[4] // 4}I', K.b, text[3])
    calls, hook = [], []
    for i, w in enumerate(words):
        pc = text[1] + 4 * i
        d = None
        if w >> 26 in (5, 37):
            d = ((w & 0x3ffffff) ^ 0x2000000) - 0x2000000
        elif (w >> 24) & 0xfe == 0x54 or (w >> 25) & 0x3f == 0x1a:
            d = (((w >> 5) & 0x7ffff) ^ 0x40000) - 0x40000
        elif (w >> 25) & 0x3f == 0x1b:
            d = (((w >> 5) & 0x3fff) ^ 0x2000) - 0x2000
        if d is None:
            continue
        to = pc + 4 * d
        if to == ks(HOOK):
            hook.append((pc, w))
        if lo <= to < hi and not lo <= pc < hi:
            assert w >> 26 == 37 and to in [ks(n) for n in REPLACED], f'{pc:#x} enters the replaced code at {to:#x}'
            calls.append(pc)
    assert len(calls) == len(REPLACED), calls
    assert len(hook) == 1 and hook[0][1] >> 26 == 37, hook

    # layout: code and constants over the old drivers, variables (which must start as zero) in the slack
    # and variables with a starting value go behind __DATA,__data, where the file has padding before __percpu
    kd = next(s for s in K.sect if s['name'] == '__data' and data[1] <= s['addr'] < data[1] + data[2])
    ilo = (kd['addr'] + kd['size'] + 255) & ~255
    ihi = min(s['addr'] for s in K.sect if s['addr'] >= kd['addr'] + kd['size'])
    assert ilo < ihi and not any(K.b[K.off(ilo):K.off(ihi - 1) + 1]), 'no padding behind __data'
    at, ta, da, ia = [], lo, dlo, ilo
    for s in D.sect:
        body = bytes(D.b[s['off']:s['off'] + s['size']]) if not s['zero'] else b''
        al = max(s['align'], 16)
        if s['name'] in ('__compact_unwind', '__eh_frame'):
            at.append(None)
        elif s['name'] == '__data':
            assert not s['nrel'], 'a pointer in __data'
            ia = (ia + al - 1) & -al; at.append(ia); ia += s['size']
        elif s['zero']:
            da = (da + al - 1) & -al; at.append(da); da += s['size']
        else:
            assert s['name'] in ('__text', '__cstring', '__const', '__literal4', '__literal8', '__literal16'), s['name']
            ta = (ta + al - 1) & -al; at.append(ta); ta += s['size']
    assert ta <= hi and da <= dhi and ia <= ihi, 'no room'

    def resolve(i):
        name, t, sc, v = D.sym[i]
        return ks(name) if t & 0x0e == 0 else at[sc - 1] + v - D.sect[sc - 1]['addr']

    K.b[K.off(lo):K.off(lo) + hi - lo] = struct.pack('<I', 0xd4200000) * ((hi - lo) // 4)     # brk: never run
    for s, base in zip(D.sect, at):
        if base is None or s['zero']:
            continue
        code, add = bytearray(D.b[s['off']:s['off'] + s['size']]), 0
        for q in range(s['rel'], s['rel'] + 8 * s['nrel'], 8):
            where, r = struct.unpack_from('<iI', D.b, q)
            sym, pcrel, length, ext, typ = r & 0xffffff, r >> 24 & 1, r >> 25 & 3, r >> 27 & 1, r >> 28
            if typ == 10:       # ARM64_RELOC_ADDEND, for the next one
                add = (sym ^ 0x800000) - 0x800000
                continue
            assert ext and length == 2, 'a relocation this script does not know'
            to, pc = resolve(sym) + add, base + where
            w, add = struct.unpack_from('<I', code, where)[0], 0
            if typ == 2:        # BRANCH26
                d = (to - pc) >> 2
                assert -1 << 25 <= d < 1 << 25 and not to & 3
                w = w & 0xfc000000 | d & 0x3ffffff
            elif typ in (3, 5):  # PAGE21, GOT_LOAD_PAGE21
                d = (to >> 12) - (pc >> 12)
                assert -1 << 20 <= d < 1 << 20
                w = w & 0x9f00001f | (d & 3) << 29 | (d >> 2 & 0x7ffff) << 5
            elif typ == 6:      # GOT_LOAD_PAGEOFF12: ldr from the GOT -> add of the address
                w = 0x91000000 | w & 0x3ff | (to & 0xfff) << 10
            elif typ == 4:      # PAGEOFF12
                shift = 0
                if w & 0x3b000000 == 0x39000000:
                    shift = w >> 30
                    if w & 0x04800000 == 0x04800000:
                        shift = 4
                assert not (to & 0xfff) & ((1 << shift) - 1), 'misaligned access'
                assert w >> 10 & 0xfff == 0
                w |= (to & 0xfff) >> shift << 10
            else:
                raise SystemExit(f'relocation type {typ}')
            struct.pack_into('<I', code, where, w)
        K.b[K.off(base):K.off(base) + len(code)] = code

    entry = next(at[sc - 1] + v - D.sect[sc - 1]['addr'] for n, t, sc, v in D.sym if n == '_cepheus_touch_init')
    for pc in calls:
        K.word(pc, NOP)
    K.word(hook[0][0], 0x94000000 | (entry - hook[0][0]) >> 2 & 0x3ffffff)
    ours = {n: at[sc - 1] + v - D.sect[sc - 1]['addr'] for n, t, sc, v in D.sym if t & 0x0e}
    starts = sorted({v for vs in ksym.values() for v in vs})
    for inside, called, new, count in REDIRECT + CALM if flip else ():
        a = ks(inside); z = next(v for v in starts if v > a); found = []
        for pc in range(a, z, 4):
            w = K.word(pc)
            if w >> 26 == 37 and pc + 4 * (((w & 0x3ffffff) ^ 0x2000000) - 0x2000000) == ks(called):
                found.append(pc)
        if new == '_cepheus_flip_now':          # only the first one, where x0 still is the AppleCLCD
            assert found[0] == a + 0x38 and K.word(a + 0x2c) == 0xaa0003f3, 'not the vsyncFired expected'
            # fNextVsync, fVsyncAbs, fPixels, fFlushTicks where cepheus_flip.c has them
            assert [K.word(a + o) for o in (0x58, 0x44, 0x2a4, 0x2fc)] == [0xf9405269, 0xf84a8ec8, 0xf9408269, 0xb94e7268], \
                [hex(K.word(a + o)) for o in (0x58, 0x44, 0x2a4, 0x2fc)]
            found = found[:1]
        assert found and count in (None, len(found)), f'{inside}: {len(found)} calls of {called}'
        for pc in found:
            K.word(pc, 0x94000000 | (ours[new] - pc) >> 2 & 0x3ffffff)
        print(f'{len(found)} call(s) of {called} in {inside} -> {new} {ours[new]:#x}')
    # pointers: the surface client's traps 0, 1 and 15, and SweetSurfaceRef::free in its vtable
    trap, free = ks('__ZN23IOSurfaceRootUserClient12trapUseCountEPvS0_S0_S0_S0_S0_'), ks('__ZN15SweetSurfaceRef4freeEv')
    assert [K.word(trap + o) for o in (0, 4)] == [0x2a1f03e0, 0xd65f03c0], 'trapUseCount does something'
    # fLock, ref->surface, surface->id, surface->state where cepheus_use.c has them
    release, add = ks('__ZN23IOSurfaceRootUserClient11trapReleaseEPvS0_S0_S0_S0_S0_'), ks('__ZN23IOSurfaceRootUserClient6addRefEP12SweetSurfacePP15SweetSurfaceRefPb')
    assert [K.word(release + o) for o in (0x14, 0x54, 0x58, 0x84)] == [0xf9407000, 0xf9400808, 0xb9400d08, 0xb9402808]
    assert K.word(add + 0x114) == 0xf941b680 and K.word(add + 0x130) == 0xf90012c0
    table, vtable = ks('__ZL19sweet_surface_traps'), ks('__ZTV15SweetSurfaceRef')
    for at_, was, new in [(table + 24 * i + 8, trap, n) for i, n in ((0, '_cepheus_use_inc'), (1, '_cepheus_use_dec'), (15, '_cepheus_use_mode'))] + \
            [(vtable + 8 * 24, free, '_cepheus_use_ref_free')]:
        o = K.off(at_)
        assert struct.unpack_from('<Q', K.b, o)[0] == was, f'{at_:#x}: not the pointer expected'
        struct.pack_into('<Q', K.b, o, ours[new])
        print(f'pointer at {at_:#x} -> {new} {ours[new]:#x}')
    open(out, 'wb').write(K.b)
    print(f'code {lo:#x}..{ta:#x} of {hi:#x}, variables {dlo:#x}..{da:#x} of {dhi:#x} and {ilo:#x}..{ia:#x}, '
          f'cepheus_touch_init {entry:#x} called from {hook[0][0]:#x}')


if __name__ == '__main__':
    main()
