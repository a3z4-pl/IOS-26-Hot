#!/usr/bin/env python3
"""Give the "a join is over" event (APPLE80211_M_ASSOC_DONE, 9) of a prebuilt SWEET 0151 kernel its payload.

  set-assoc-event.py KERNEL OUT

IO80211's _dispatchAsyncAssocEvent (iOS 26.5.2) reads a 460-byte record from the event without checking the length:
ten 44-byte candidates, then words at 440, 448 (status, logged), 452 (result) and 456 (0: ask ASSOCIATE_RESULT instead).
redwood_apple80211_event posts the event empty, so the record is the reader's fill pattern, the result -3902, and wifid
calls every join failed and never remembers the network, while the link is up. With 460 zero bytes it asks
ASSOCIATE_RESULT (21), which the kernel answers. The source fix: post(EVENT_ASSOC_DONE, zeros, 460).

kev_post_msg_internal drops (EMSGSIZE) a message that does not fit one mbuf, 288 bytes here. The reader takes 4120. So
messages now go in an mbuf with a 2 KB cluster, and the limit is that cluster: m_get(wait, MT_DATA) becomes
m_getcl(wait, MT_DATA, 0), through the two nops after the function. Without this part iOS never hears that the join is
over, gives up after half a minute, and says the password is wrong.

The code takes the place of the function's "the station says" log line. All instructions are checked first.
"""
import importlib.util, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location('inject_touch', os.path.join(HERE, 'inject-touch.py'))
_m = importlib.util.module_from_spec(_s); _s.loader.exec_module(_m)

LOG, AFTER_LOG, SITE, TAIL, SEND, RECORD = 0x28, 0x8c, 0x2c0, 0x2c4, 0x2f0, 460


def adr(rd, pc, to):
    d = (to >> 12) - (pc >> 12)
    assert -(1 << 20) <= d < 1 << 20
    return [0x90000000 | (d & 3) << 29 | (d >> 2 & 0x7ffff) << 5 | rd, 0x91000000 | (to & 0xfff) << 10 | rd << 5 | rd]


def b(pc, to):
    return 0x14000000 | (to - pc) >> 2 & 0x3ffffff


def big_events(K):
    f, = [s[3] for s in K.sym if s[0] == '_kev_post_msg_internal']
    get, = [s[3] for s in K.sym if s[0] == '_m_get']
    getcl, = [s[3] for s in K.sym if s[0] == '_m_getcl']
    bl = lambda pc, to: b(pc, to) | 1 << 31
    limit, call, spare = f + 0xb8, f + 0xe0, f + 0x358
    assert K.word(limit) == 0x7104851f and K.word(limit + 4) == 0x540000e3          # cmp w8, #289; b.lo
    assert K.word(call - 8) == 0x2a1303e0 and K.word(call - 4) == 0x52800021 and K.word(call) == bl(call, get)
    assert K.word(spare - 4) >> 26 == 5 and K.word(spare) == K.word(spare + 4) == 0xd503201f   # b; nop; nop
    return [(limit, 0x7120051f), (call, bl(call, spare)),                           # cmp w8, #2049
            (spare, 0x52800002), (spare + 4, b(spare + 4, getcl))]                  # mov w2, #0; b m_getcl


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    K = _m.MachO(open(sys.argv[1], 'rb').read())
    size = len(K.b)
    f, = [s[3] for s in K.sym if s[0] == '_redwood_apple80211_event']
    W = lambda o: K.word(f + o)
    # the log line: from `adrp x8, said` to the call of printf; nothing jumps into it from outside
    assert W(0x30) == 0x71031d3f and W(LOG) & 0x9f00001f == 0x90000008 and W(0x88) >> 26 == 0x25, 'not the expected log line'
    assert W(AFTER_LOG) == 0x7100069f                            # cmp w20, #1
    assert W(SITE) == 0x3dc3f121, hex(W(SITE))                   # ldr q1, [x9, #4032]
    # the shared tail builds the message at sp+32; dv[1] = {length, pointer} is at sp+64 and sp+72
    want = [None, 0x91008108, 0xad0303e0, 0x52800209, 0x3dc00102, 0xd10183a8, 0xad0103e1, 0xad0203e0, 0xb90033e9, 0x3c9a03a2, 0xf9001fe8]
    tail = [W(TAIL + 4 * i) for i in range(11)]
    for i, w in enumerate(want):
        assert w is None or tail[i] == w, (hex(TAIL + 4 * i), hex(tail[i]))
    assert tail[0] & 0x9f00001f == 0x90000008 and TAIL + 44 == SEND and W(SEND) == 0x910083e0   # add x0, sp, #32
    names = f + TAIL                                             # x8 = the interface's name
    imm = (tail[0] >> 29 & 3) | (tail[0] >> 5 & 0x7ffff) << 2
    name = (names & ~0xfff) + ((imm - (1 << 21) if imm >> 20 else imm) << 12) + 0x20
    # zeros: the page padding after __TEXT's last section, read-only
    _, va, vs, _, fs = [s for s in K.seg if s[0] == '__TEXT'][0]
    zeros = (max(s['addr'] + s['size'] for s in K.sect if va <= s['addr'] < va + vs) + 15) & ~15
    assert zeros + RECORD <= va + fs, 'no padding after __TEXT'
    o = K.off(zeros)
    assert not any(K.b[o:o + RECORD])
    at = f + LOG + 4
    code = [W(SITE)] + adr(8, at + 4, name) + tail[2:] + [0x52800009 | RECORD << 5, 0xb90043e9]     # mov w9, #460; str w9, [sp, #64]
    code += adr(9, at + 4 * len(code), zeros) + [0xf90027e9]                                        # str x9, [sp, #72]
    code.append(b(at + 4 * len(code), f + SEND))
    assert at + 4 * len(code) <= f + AFTER_LOG
    put = [(f + LOG, b(f + LOG, f + AFTER_LOG)), (f + SITE, b(f + SITE, at))] + [(at + 4 * i, w) for i, w in enumerate(code)] + big_events(K)
    for va, w in put:
        struct.pack_into('<I', K.b, K.off(va), w)
    assert len(K.b) == size
    open(sys.argv[2], 'wb').write(K.b)
    print(f'{len(put)} instructions, zeros at {zeros:#x}')


if __name__ == '__main__':
    main()
