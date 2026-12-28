#!/usr/bin/env python3
"""Write copies of the widget extensions' Info.plist files without the `arm64e` device requirement.

installd skips every extension whose UIRequiredDeviceCapabilities asks for arm64e on a SoC that does not report it
("not applicable to this device's capabilities"), so LaunchServices never learns about the widgets and they stay blank.
Feed the result to make-ios26-overlay.py as `--extra` lines, then run `lsreg -r` once on the phone.

Usage: relax-widget-caps.py ROOT_IMAGE OUT_DIR     (writes OUT_DIR/*.plist and OUT_DIR/lista.txt: SRC:DEST:MODE)

Apps from /private/var/staged_system_apps are written to their final place in /Applications, so use this only on a phone
that has already finished its first boot. The output is Apple's data: keep it out of git.
"""
import importlib.util
import os
import plistlib
import struct
import sys

STAGED = '/private/var/staged_system_apps/'


def overlay_module():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'make-ios26-overlay.py')
    spec = importlib.util.spec_from_file_location('ov', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def read_catalog(h):
    """cnid -> (parent cnid, name, data fork or None for a folder)"""
    buf = h._read_fork_bytes(h.catalog_fork, 0, h.catalog_fork[0], 4)
    ns, n, rec = h.cat_node_size, h.cat_first_leaf, {}
    while n:
        nd = buf[n * ns:(n + 1) * ns]
        nxt, _, _, _, count = struct.unpack_from('>IIbbH', nd, 0)
        for r in range(count):
            o, = struct.unpack_from('>H', nd, ns - 2 * (r + 1))
            klen, pid = struct.unpack_from('>HI', nd, o)
            nc, = struct.unpack_from('>H', nd, o + 6)
            name = nd[o + 8:o + 8 + nc * 2].decode('utf-16-be', 'replace')
            v = o + 2 + klen
            v += v & 1
            kind, = struct.unpack_from('>h', nd, v)
            if kind in (1, 2):
                cnid, = struct.unpack_from('>I', nd, v + 8)
                rec[cnid] = (pid, name, h._parse_fork(nd, v + 88) if kind == 2 else None)
        n = nxt
    return rec


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    out = os.path.abspath(sys.argv[2])
    os.makedirs(out, exist_ok=True)
    h = overlay_module().HFSReadOnly(sys.argv[1])
    rec = read_catalog(h)

    def path_of(cnid):
        parts = []
        while cnid in rec and cnid != 2:
            parts.append(rec[cnid][1])
            cnid = rec[cnid][0]
        return '/' + '/'.join(reversed(parts))

    roots = {c for c, r in rec.items() if r[1] == 'staged_system_apps'}
    staged = {r[1] for r in rec.values() if r[0] in roots}
    lines = []
    for cnid, (_, name, fork) in sorted(rec.items()):
        if name != 'Info.plist' or fork is None:
            continue
        p = path_of(cnid)
        if p.startswith('/Applications/') and p.split('/')[2] in staged:
            continue        # placeholder, replaced by the staged app on first boot
        if p.startswith(STAGED):
            p = '/Applications/' + p[len(STAGED):]
        if not (p.startswith('/Applications/') and '.app/PlugIns/' in p and p.endswith('.appex/Info.plist') and p.count('/') == 5):
            continue
        raw = h._read_fork_bytes(fork, 0, fork[0], cnid)
        info = plistlib.loads(raw)
        point = ((info.get('NSExtension') or {}).get('NSExtensionPointIdentifier')
                 or (info.get('EXAppExtensionAttributes') or {}).get('EXExtensionPointIdentifier'))
        appex = p.split('/')[-2]
        if point != 'com.apple.widgetkit-extension' and 'Widget' not in appex:
            continue
        caps = info.get('UIRequiredDeviceCapabilities')
        if not isinstance(caps, list) or 'arm64e' not in caps:
            continue
        info['UIRequiredDeviceCapabilities'] = [c for c in caps if c != 'arm64e'] or ['arm64']
        fn = os.path.join(out, (p.split('/')[2] + '__' + appex).replace(' ', '_') + '.plist')
        fmt = plistlib.FMT_BINARY if raw[:6] == b'bplist' else plistlib.FMT_XML
        with open(fn, 'wb') as f:
            f.write(plistlib.dumps(info, fmt=fmt, sort_keys=False))
        os.chmod(fn, 0o644)
        lines.append(f'{fn}:{p[1:]}:644')
    with open(os.path.join(out, 'lista.txt'), 'w') as f:
        f.write('\n'.join(lines) + '\n')
    print(len(lines), 'widget descriptions written to', out)


if __name__ == '__main__':
    main()
