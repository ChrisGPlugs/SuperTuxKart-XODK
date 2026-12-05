#!/usr/bin/env python3
"""Lets an XBE use all of a 128 MB console's memory: clears the "limit to 64 MB" bit (4) of the header's init flags
(offset 0x124), which XODK's cxbe always sets. A kernel gives a title the upper 64 MB only without it; a 64 MB console
is not affected. Writes the file only when the bit is set, so a second run changes nothing (and make sees no change).

Usage: xbe_allow_128mb.py default.xbe
"""
import struct
import sys

INIT_FLAGS = 0x124
LIMIT_64_MB = 4

path = sys.argv[1]
with open(path, 'r+b') as f:
    header = f.read(INIT_FLAGS + 4)
    if header[:4] != b'XBEH':
        sys.exit(f'{path}: not an XBE')
    flags, = struct.unpack_from('<I', header, INIT_FLAGS)
    if flags & LIMIT_64_MB:
        f.seek(INIT_FLAGS)
        f.write(struct.pack('<I', flags & ~LIMIT_64_MB))
