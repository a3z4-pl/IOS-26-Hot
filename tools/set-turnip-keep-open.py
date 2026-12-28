#!/usr/bin/env python3
"""Ready-made libvulkan_freedreno.dylib: keep the kernel client open between enumeration and vkCreateDevice.

tu_knl_darwin opens the GPU client to fill the physical device, closes it, and opens it again for the logical device.
The kernel gives each connection the first free 4 GB address window, and the physical device keeps the first one's
va_start. When another process opens or closes a client in between, the second window differs, the first BoMap is outside
it, and vkCreateDevice fails with VK_ERROR_OUT_OF_DEVICE_MEMORY ("BO init"): no Metal device for that process, for good
(WebKit's GPU process: blank Safari pages; MapKit's snapshotter; Spotlight). 4-6 m2vtest at once: about 1 in 10 failed.
The device init already reuses an open connection, so the close after enumeration is simply skipped.

Usage: set-turnip-keep-open.py IN OUT      The instruction is checked before it is replaced; the page hashes are redone.
"""
import importlib.util
import os
import struct
import sys

CONTEXT = [(0x1082f8, 0x394002c8), (0x1082fc, 0x7100051f)]     # ldrb w8, [x22]; cmp w8, #1
SITE, OLD, NEW = 0x108300, 0x540000e1, 0x14000007               # b.ne 0x10831c -> b 0x10831c


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    spec = importlib.util.spec_from_file_location('wl', os.path.join(here, 'set-wland-cepheus.py'))
    wl = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(wl)
    d = bytearray(open(sys.argv[1], 'rb').read())
    for off, want in CONTEXT + [(SITE, OLD)]:
        now, = struct.unpack_from('<I', d, off)
        if now != want:
            sys.exit(f'{off:#x}: unexpected instruction {now:08x}, another build of the driver?')
    struct.pack_into('<I', d, SITE, NEW)
    wl.resign(d)
    open(sys.argv[2], 'wb').write(d)


if __name__ == '__main__':
    main()
