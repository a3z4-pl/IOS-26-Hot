#!/usr/bin/env python3
"""Ad hoc sign a thin arm64 Mach-O on Linux with boolean/string entitlements (XML and DER).

Usage: podpisz.py FILE IDENTIFIER KEY[=STRING] ...    FILE must carry ld64.lld's own ad hoc signature; it is replaced.
"""
import hashlib, plistlib, struct, sys


def der(tag, body):
    n = len(body)
    return bytes([tag]) + (bytes([n]) if n < 128 else bytes([0x81, n]) if n < 256 else bytes([0x82, n >> 8, n & 255])) + body


def main():
    path, ident, keys = sys.argv[1], sys.argv[2].encode(), sys.argv[3:]
    ent = {k.split('=', 1)[0]: (k.split('=', 1)[1] if '=' in k else True) for k in keys}
    d = bytearray(open(path, 'rb').read())
    ncmds, o = struct.unpack_from('<I', d, 16)[0], 32
    for _ in range(ncmds):
        cmd, size = struct.unpack_from('<II', d, o)
        if cmd == 0x1d: sig = o
        if cmd == 0x19:
            name = d[o + 8:o + 24].rstrip(b'\0')
            if name == b'__LINKEDIT': link = o
            if name == b'__TEXT': text = struct.unpack_from('<Q', d, o + 48)[0]
        o += size
    off = struct.unpack_from('<I', d, sig + 8)[0]
    del d[off:]
    xml = plistlib.dumps(ent)
    items = b''.join(der(0x30, der(0x0c, k.encode()) + (der(1, b'\xff') if v is True else der(0x0c, v.encode()))) for k, v in sorted(ent.items()))
    blobs = {5: struct.pack('>II', 0xfade7171, 8 + len(xml)) + xml}
    x = der(0x70, b'\x02\x01\x01' + der(0xb0, items))
    blobs[7] = struct.pack('>II', 0xfade7172, 8 + len(x)) + x
    req = struct.pack('>III', 0xfade0c01, 12, 0); blobs[2] = req
    slots = (off + 4095) // 4096
    cdlen = 88 + len(ident) + 1 + 32 * (7 + slots)
    total = 12 + 8 * 4 + cdlen + sum(map(len, blobs.values()))
    total = (total + 15) & ~15
    struct.pack_into('<I', d, sig + 12, total)
    loff = struct.unpack_from('<Q', d, link + 40)[0]
    struct.pack_into('<Q', d, link + 48, off + total - loff)
    struct.pack_into('<Q', d, link + 32, (off + total - loff + 0x3fff) & ~0x3fff)
    hoff = 88 + len(ident) + 1 + 32 * 7
    cd = struct.pack('>IIIIIIIII4BIIIIQQQQ', 0xfade0c02, cdlen, 0x20400, 2, hoff, 88, 7, slots, off, 32, 2, 0, 12, 0, 0, 0, 0, 0, 0, text, 1)
    assert len(cd) == 88, len(cd)
    cd += ident + b'\0'
    for s in range(7, 0, -1):
        cd += hashlib.sha256(blobs[s]).digest() if s in blobs else bytes(32)
    for i in range(slots):
        cd += hashlib.sha256(bytes(d[i * 4096:min((i + 1) * 4096, off)])).digest()
    parts = [(0, cd), (2, blobs[2]), (5, blobs[5]), (7, blobs[7])]
    p, idx, body = 12 + 8 * len(parts), b'', b''
    for t, b in parts:
        idx += struct.pack('>II', t, p + len(body)); body += b
    s = struct.pack('>III', 0xfade0cc0, p + len(body), len(parts)) + idx + body
    d += s + bytes(total - len(s))
    open(path, 'wb').write(d)
    print(f'{path}: signed, {len(ent)} entitlements')


main()
