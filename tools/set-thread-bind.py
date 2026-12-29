#!/usr/bin/env python3
"""Ready-made 0151 kernel: kern.sched_thread_bind_cpu may be used by processes that are not root (backboardd is uid 501).

  set-thread-bind.py KERNEL OUT

The sysctl still needs the boot-arg enable_skstb=1 and only binds the calling thread. In source: CTLFLAG_ANYBODY on it.
"""
import importlib.util, os, struct, sys
_s = importlib.util.spec_from_file_location('inject_touch', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'inject-touch.py'))
_m = importlib.util.module_from_spec(_s); _s.loader.exec_module(_m)
if len(sys.argv) != 3:
    sys.exit(__doc__)
K = _m.MachO(open(sys.argv[1], 'rb').read())
o = K.off([s[3] for s in K.sym if s[0] == '_sysctl__kern_sched_thread_bind_cpu'][0]) + 20
assert struct.unpack_from('<I', K.b, o)[0] == 0xc0e00002, 'not the expected oid_kind'
struct.pack_into('<I', K.b, o, 0xd0e00002)
open(sys.argv[2], 'wb').write(K.b)
print('kern.sched_thread_bind_cpu: open to all users')
