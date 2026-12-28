#!/usr/bin/env python3
"""Ready-made 0151 kernel: the file and command server (tcp 2223, sweet_files.c) listens on 127.0.0.1 only.

  set-files-local.py KERNEL OUT

It has no password: any file as root, and kernel commands. It was made for a USB link; with Wi-Fi up, INADDR_ANY offers it to
the whole network. Reach it through SSH (-L 2223:127.0.0.1:2223). In source: sin_addr = htonl(INADDR_LOOPBACK). Here the
address goes into x22, which already holds the rest of the sockaddr, in place of the SO_REUSEADDR call (nothing else binds the port).
"""
import importlib.util, os, struct, sys
_s = importlib.util.spec_from_file_location('inject_touch', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'inject-touch.py'))
_m = importlib.util.module_from_spec(_s); _s.loader.exec_module(_m)
if len(sys.argv) != 3:
    sys.exit(__doc__)
K = _m.MachO(open(sys.argv[1], 'rb').read())
f = [s[3] for s in K.sym if s[0] == '_sf_thread'][0]
want = {0x54: 0x52804216, 0x60: 0x72b5e116, 0xcc: 0x910153e3, 0xd0: 0x529fffe1, 0xd4: 0x52800082, 0xd8: 0x52800084, 0xe8: 0xa905fff6}
for o, w in want.items():
    assert K.word(f + o) == w, f'not the expected code at +{o:#x}'
assert K.word(f + 0xdc) >> 26 == 0x25
NOP = 0xd503201f
for o, w in {0xcc: 0xf2c00ff6, 0xd0: 0xf2e02016, 0xd4: NOP, 0xd8: NOP, 0xdc: NOP}.items():   # movk x22, #0x7f, lsl #32; movk x22, #0x100, lsl #48
    struct.pack_into('<I', K.b, K.off(f + o), w)
open(sys.argv[2], 'wb').write(K.b)
print('tcp 2223: 127.0.0.1 only')
