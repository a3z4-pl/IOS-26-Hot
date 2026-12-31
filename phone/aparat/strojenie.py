#!/usr/bin/env python3
"""strojenie.py TUNED.bin WYJSCIE.isp|-   colour tuning for camera_isp.c (isp_load_tuning, "RWCISP02") out of a Parameter Parser V1.3.1 file

The same modules as camtuning.py takes from V3.0.1 files, laid out in 64-bit words: a symbol is { u64 id, name[32], u32 kind[4], u64 offset,
size }, a tree goes drc gain -> hdr -> led -> aec -> cct, every scalar takes 8 bytes and only the tables themselves are packed floats.
Taken: the first cc13_ipe (preview's colour matrices) and the first lsc34_ife (lens shading), no flash. Vendor data: neither file goes to git."""
import struct, sys
GRID = 17 * 13; CCTS = (10000, 7500, 6500, 5000, 4150, 4000, 3800, 2850, 2300, 1900)
d = open(sys.argv[1], 'rb').read()
assert d.startswith(b'QTI Chromatix Header') and b'Parameter Parser V1.3.1' in d[:0x60], 'nieznany format'
sec = [struct.unpack_from('<6I', d, struct.unpack_from('<I', d, 0x98)[0] + 24 * i) for i in range(struct.unpack_from('<I', d, 0x9c)[0])]
B = sec[1][2]; sym = {}; o = sec[0][2]
while o + 72 <= sec[0][2] + sec[0][4]:
    nr, = struct.unpack_from('<Q', d, o); off, size = struct.unpack_from('<2Q', d, o + 56); sym[nr] = (d[o + 8:o + 40].split(b'\0')[0].decode('latin1'), d[B + off:B + off + size]); o += 72
q = lambda b, i: struct.unpack_from('<Q', b, 8 * i)[0]
f = lambda b, i: struct.unpack_from('<f', b, 8 * i)[0]
def drzewo(mod, lisc, n):
    i = min(k for k, v in sym.items() if v[0] == mod); b = sym[i][1]
    korzen = [q(b, j) for j in range(len(b) // 8) if sym.get(q(b, j), ('',))[0] in (f'mod_{lisc}_drc_gain_data', f'mod_{lisc}_lens_position_data')][0]
    s = korzen
    while not sym[s][0].endswith('led_idx_data'): s = q(sym[s][1], len(sym[s][1]) // 8 - 1)
    led = sym[s][1]; r = next(j for j in range(0, len(led) // 8, 3) if q(led, j) == 0); ile, aec = q(led, r + 1), sym[q(led, r + 2)][1]; out = []
    for a in range(ile):
        m, c = q(aec, 6 * a + 4), sym[q(aec, 6 * a + 5)]; assert c[0] == f'mod_{lisc}_cct_data'; w = len(c[1]) // m
        out.append((f(aec, 6 * a), f(aec, 6 * a + 1), [(struct.unpack_from('<f', c[1], w * j)[0], struct.unpack_from('<f', c[1], w * j + 8)[0], struct.unpack_from(f'<{n}f', c[1], w * j + 16)) for j in range(m)]))
    return out
ccm, lsc = drzewo('cc13_ipe', 'cc13', 9), drzewo('lsc34_ife', 'lsc34', 4 * (GRID + 1))	# each grid is padded to 8 bytes
lsc = [(a, b, [(x, y, sum((m[c * (GRID + 1):c * (GRID + 1) + GRID] for c in range(4)), ())) for x, y, m in r]) for a, b, r in lsc]
v = next(x[1] for x in sym.values() if x[0] == 'refPtV1'); p = [f(v, i) for i in range(len(v) // 8)]
ref = [(p[i], p[i + 1]) for i in range(6, len(p) - 1, 2) if p[i] > 0 and p[i + 1] > 0]; assert len(ref) == 10
for nz, t in (('kolor', ccm), ('cienie', lsc)):
    for a, b, r in t:
        for x, y, m in r: print(nz, '%.0f-%.0f' % (a, b), '%.0f-%.0f K' % (x, y), ' '.join('%.3f' % z for z in (m if len(m) == 9 else [m[c * GRID] for c in range(4)] + [m[c * GRID + 110] for c in range(4)])))
for (a, b), c in zip(ref, CCTS): print('swiatlo R/G %.3f B/G %.3f, %d K' % (a, b, c))
if sys.argv[2] != '-':
    w = bytearray(b'RWCISP02')
    for t in (ccm, lsc):
        w += struct.pack('<I', len(t))
        for a, b, r in t:
            w += struct.pack('<2fI', a, b, len(r))
            for x, y, m in r: w += struct.pack(f'<{2 + len(m)}f', x, y, *m)
    w += struct.pack('<I', 10) + b''.join(struct.pack('<3f', a, b, c) for (a, b), c in zip(ref, CCTS)); open(sys.argv[2], 'wb').write(w); print(len(w), 'B')
