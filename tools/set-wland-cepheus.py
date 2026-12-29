#!/usr/bin/env python3
"""Point a ready-made RMX1931 `wland` (phone/wifi) at the Xiaomi Mi 9's memory map, without a Mac or an SDK.

                 RMX1931                   Mi 9 (cepheus)
  modem (MPSS)   0x8dc00000 + 0xa000000    0x8e000000 + 0x9600000
  WLAN MSA       0x9b000000 + 0x180000     0x8bc00000 + 0x100000
  rmtfs window   2 MB (+ 1 MB for OPPO)    3 MB: the modem asks for 0x300000 and stops with ERR-FATAL when refused

Usage: set-wland-cepheus.py IN OUT      Every word is checked before it is replaced; the ad hoc page hashes are redone.
"""
import hashlib
import struct
import sys


def movz(rd, imm16):            # movz wRd, #imm16, lsl #16
    return 0x52a00000 | imm16 << 5 | rd


def movk(rd, imm16):
    return 0x72a00000 | imm16 << 5 | rd


def cmp_i(rn, imm, sf):         # cmp rn, #imm
    return 0x7100001f | sf << 31 | imm << 10 | rn << 5


def sub_i(rd, rn, imm):         # sub wRd, wRn, #imm
    return 0x51000000 | imm << 10 | rn << 5 | rd


def lsr_x(rd, rn, n):
    return 0xd340fc00 | n << 16 | rn << 5 | rd


def adrp(rd, pc, target):
    n = (target >> 12) - (pc >> 12)
    return 0x90000000 | (n & 3) << 29 | (n >> 2 & 0x7ffff) << 5 | rd


def add_x(rd, rn, imm):
    return 0x91000000 | imm << 10 | rn << 5 | rd


# rmtfs.c: iovec()'s static tmp[] holds 2 MB. The 1.5 MB in front of it (oem_cache, _len, scratch, ro_warned) only serve
# OPPO's partitions, so tmp starts there on the Mi 9: 0x380000 bytes up to the next variable (_srv_up).
TMP, OEM_CACHE = 0x28579f, 0x105791

PATCH = [
    # wland.c boot_modem(): mem setup, its log line, and the bounds of each segment (4 MB units, then the end)
    (0x5f44, movz(19, 0x0a00), movz(19, 0x0960)),
    (0x5f60, movz(8, 0x8dc0), movz(8, 0x8e00)),     # MPSS_PA in the log line
    (0x5fcc, cmp_i(10, 0x237, 0), cmp_i(10, 0x238, 0)),
    (0x5fd4, movk(10, 0x97c0), movk(10, 0x9760)),
    # wlfw.c wlfw_start(): MSA address and size, and the bounds of the regions the firmware names
    (0xeb18, movz(2, 0x9b00), movz(2, 0x8bc0)),
    (0xeb28, movz(2, 0x18), movz(2, 0x10)),
    (0xebd8, lsr_x(8, 23, 24), lsr_x(8, 23, 22)),
    (0xebdc, cmp_i(8, 0x9b, 1), cmp_i(8, 0x22f, 1)),
    (0xebe8, movz(9, 0x9b18), movz(9, 0x8bd0)),
    # rmtfs.c caller_window() for callers 1..4, inlined twice, and iovec()'s size check (in sectors; 3 MB is not encodable,
    # the window check right behind it is the tighter one)
    (0xbc7c, movz(9, 0x20), movz(9, 0x30)),
    (0xbcf8, movz(13, 0x20), movz(13, 0x30)),
    (0xc128, 0x7140077f, 0x71400b7f),           # cmp w27, #0x1, lsl #12 -> #0x2, lsl #12
    # radio.c, beacon -> bss: rssi = snr - 95. At -80 dBm and below iOS leaves a known network alone; report 10 dB more, so
    # that it joins on a weak signal too (the bars and wland's own log then read 10 dB high)
    (0x11dbc, sub_i(8, 8, 95), sub_i(8, 8, 85)),
] + [x for pc in (0xc098, 0xc0ec, 0xc19c) for x in (
    (pc, adrp(22, pc, TMP), adrp(22, pc, OEM_CACHE)),
    (pc + 4, add_x(22, 22, TMP & 0xfff), add_x(22, 22, OEM_CACHE & 0xfff)))]
DATA = [(0x178f8, 0x8dc00000, 0x8e000000)]      # MPSS_PA in the SMC argument block


def resign(d):
    n, = struct.unpack_from('<I', d, 16)
    o = 32
    for _ in range(n):
        cmd, size = struct.unpack_from('<II', d, o)
        if cmd == 0x1d:
            off, _ = struct.unpack_from('<II', d, o + 8)
        o += size
    magic, _, count = struct.unpack_from('>III', d, off)
    assert magic == 0xfade0cc0
    for k in range(count):
        cd = off + struct.unpack_from('>II', d, off + 12 + 8 * k)[1]
        if struct.unpack_from('>I', d, cd)[0] != 0xfade0c02:
            continue
        hash_off, _, _, slots, limit = struct.unpack_from('>IIIII', d, cd + 16)
        hsize, htype, _, psize = struct.unpack_from('4B', d, cd + 36)
        assert (hsize, htype) == (32, 2) and limit == off
        for i in range(slots):
            page = bytes(d[i << psize:min((i + 1) << psize, limit)])
            d[cd + hash_off + 32 * i:cd + hash_off + 32 * i + 32] = hashlib.sha256(page).digest()


def main():
    d = bytearray(open(sys.argv[1], 'rb').read())
    for off, old, new in PATCH:
        now, = struct.unpack_from('<I', d, off)
        if now != old:
            sys.exit(f'{off:#x}: unexpected instruction {now:08x}, another build of wland?')
        struct.pack_into('<I', d, off, new)
    for off, old, new in DATA:
        if struct.unpack_from('<Q', d, off)[0] != old:
            sys.exit(f'{off:#x}: unexpected data')
        struct.pack_into('<Q', d, off, new)
    resign(d)
    open(sys.argv[2], 'wb').write(d)
    print(len(PATCH) + len(DATA), 'places changed')


if __name__ == '__main__':
    main()
