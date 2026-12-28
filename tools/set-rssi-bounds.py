#!/usr/bin/env python3
"""Let a prebuilt SWEET 0151 kernel answer APPLE80211_IOC_RSSI_BOUNDS (106).

  set-rssi-bounds.py KERNEL OUT [MIN MAX THRESHOLD]

wifid asks for it once, when it binds to en0 ("Device RSSI bounds (%d, %d) with treshold (%d)"), and the threshold becomes
the weakest signal it joins by itself. Refused, the threshold stays 0 dBm, so auto-join finds the known network, has its
password, and turns it down at any strength: "Join candidate ... is not allowed (Below minimum RSSI threshold)". Only a
join by hand works. IO80211 reads 16 bytes: version, RSSI_MIN, RSSI_MAX, RSSI_THRESHOLD.

The source fix is a case 106 in redwood_apple80211.c's get; here the branch to its default case goes through a few
instructions in the room left by the other phones' touch drivers (run inject-touch.py first). All is checked first.
"""
import importlib.util, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location('inject_touch', os.path.join(HERE, 'inject-touch.py'))
_m = importlib.util.module_from_spec(_s); _s.loader.exec_module(_m)
BRK, SITE, DONE = 0xd4200000, 0xc94, 0x1598             # b.ne default; where the network's state is freed


def bne(pc, to):
    d = to - pc
    assert -(1 << 20) <= d < 1 << 20 and not d & 3
    return 0x54000001 | (d >> 2 & 0x7ffff) << 5


def b(pc, to):
    return 0x14000000 | (to - pc) >> 2 & 0x3ffffff


def main():
    if len(sys.argv) not in (3, 6):
        sys.exit(__doc__)
    low, high, least = map(int, sys.argv[3:]) if len(sys.argv) == 6 else (-90, -50, -85)
    assert -100 <= low <= least < high < 0
    K = _m.MachO(open(sys.argv[1], 'rb').read())
    size = len(K.b)
    at = lambda n: [s[3] for s in K.sym if s[0] == n][0]
    f, give = at('_redwood_apple80211_ioctl'), at('_give')
    site, done = f + SITE, f + DONE
    assert K.word(site - 4) == 0x71019d1f and K.word(site) == bne(site, done), 'not the expected dispatch'  # cmp w8, #103
    # the room: brk up to _rmx_abort
    lo, hi = at('_sweet_touch_init'), at('_rmx_abort')
    room = hi
    while K.word(room - 4) == BRK:
        room -= 4
    assert lo < room, 'run inject-touch.py first'
    room = (room + 31) & ~15
    data = room + 32
    adr = 0x10000001 | ((data - (room + 12)) >> 2) << 5                             # adr x1, data
    code = [0x7101a91f, bne(room + 4, done), 0xaa1303e0, adr, 0x52800202,           # cmp w8, #106; mov x0, x19; mov w2, #16
            b(room + 20, give) | 1 << 31, 0x2a0003f5, b(room + 28, done)]           # bl give; mov w21, w0; b done
    assert room + 48 <= hi
    for i, w in enumerate(code):
        struct.pack_into('<I', K.b, K.off(room + 4 * i), w)
    struct.pack_into('<Iiii', K.b, K.off(data), 1, low, high, least)
    struct.pack_into('<I', K.b, K.off(site), bne(site, room))
    assert len(K.b) == size
    open(sys.argv[2], 'wb').write(K.b)
    print(f'answer at {room:#x}: {low}, {high}, threshold {least} dBm')


if __name__ == '__main__':
    main()
