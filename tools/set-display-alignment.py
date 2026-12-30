#!/usr/bin/env python3
"""set-display-alignment.py KERNEL OUT: hide AppleCLCD's DisplayPipePlaneBaseAlignment.

The driver publishes a number; iOS 26's VideoToolbox (FigGetAlignmentForIOSurfaceOutputToDisplayService) takes a dictionary with
PlaneBaseAlignmentLinear and calls CFDictionaryGetValue on it, so mediaplaybackd aborts at the first video frame. Without the
property it uses its own default, so the key is renamed in place."""
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); s = b'\0DisplayPipePlaneBaseAlignment\0'
assert d.count(s) == 1, 'expected exactly one key string'
d[d.index(s) + 1] = ord('x'); open(sys.argv[2], 'wb').write(d)
