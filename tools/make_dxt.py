#!/usr/bin/env python3
"""Compress SuperTuxKart's SGI textures to DXT offline, for the Xbox (PORT_NOTES.md, Phase 4: slow track loads).

    make_dxt.py TEXTURE.rgb... (writes TEXTURE.rgb.dds next to each)

On the Xbox, PLIB loads an SGI texture, makes its mipmaps and gives each level to glTexImage2D with a DXT internal
format, and XODK compresses it on the 733 MHz CPU: most of a track's load time. This does the same work once on the
PC and writes the result next to the texture as TEXTURE.rgb.dds, which PLIB's ssgLoadTexture (under XODK) uploads as
it is with glCompressedTexImage2D. The picture is the same as before:
  - the image as PLIB's SGI loader reads it (rows bottom first, as GL takes them);
  - PLIB's mipmaps (ssgMakeMipMaps): each texel of a level the average of 2x2 texels of the level above (rounded down),
    alpha their maximum, the second texel wrapping round at an odd edge; levels down to 1x1;
  - XODK's compression on upload (v0.1.7): stb_dxt v1.13, normal mode; DXT1 for RGB, DXT5 for RGBA. One difference:
    an RGBA image whose alpha is 255 everywhere is written as DXT1, as if it were RGB (XODK's upload would make DXT5)
    (tools/dxt_blocks.c).
Only what PLIB asked XODK to compress gets a file: power-of-two RGB and RGBA images. Grey and grey-alpha images and
other sizes are left to load as before.

The file is a DDS (DX7 header: 'DXT1' or 'DXT5', every level), but with rows bottom first as GL takes them, so a DDS
viewer shows it upside down.
"""

import ctypes
import os
import struct
import subprocess
import sys

import numpy as np

TOOLS = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(TOOLS)
HELPER_SOURCE = os.path.join(TOOLS, "dxt_blocks.c")
STB = os.path.join(PORT, "third_party", "stb")

# Files whose change makes every .dds out of date.
INPUTS = (os.path.abspath(__file__), HELPER_SOURCE, os.path.join(STB, "stb_dxt.h"))


def build_helper(folder):
    """Compiles tools/dxt_blocks.c for the PC into FOLDER (when out of date) and loads it."""
    library = os.path.join(folder, "dxt_blocks.so")
    if not os.path.exists(library) or os.path.getmtime(library) < max(os.path.getmtime(p) for p in INPUTS):
        os.makedirs(folder, exist_ok=True)
        subprocess.run(["cc", "-O2", "-shared", "-fPIC", "-I", STB, "-o", library, HELPER_SOURCE], check=True,
                       timeout=120)
    helper = ctypes.CDLL(library)
    helper.compress_level.argtypes = (ctypes.c_char_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_char_p)
    helper.compress_level.restype = None
    return helper


def read_sgi(path):
    """The image as PLIB's ssgSGIHeader reads it: an array of rows (bottom first) x columns x channels, or None for
    what PLIB's loader would not read the same way (16-bit channels, more than 4 channels)."""
    data = open(path, "rb").read()
    magic, storage, bpc, dimension, xsize, ysize, zsize = struct.unpack(">hBBHHHH", data[:12])
    if magic != 474 or bpc != 1 or zsize > 4:
        return None
    if dimension == 1:
        ysize, zsize = 1, 1
    elif dimension == 2:
        zsize = 1
    image = np.zeros((ysize, xsize, zsize), dtype=np.uint8)
    if storage == 0:
        planes = np.frombuffer(data, dtype=np.uint8, count=xsize * ysize * zsize, offset=512)
        return planes.reshape(zsize, ysize, xsize).transpose(1, 2, 0).copy()
    rows = ysize * zsize
    starts = struct.unpack(">%dI" % rows, data[512:512 + 4 * rows])
    for z in range(zsize):
        for y in range(ysize):
            image[y, :, z] = decode_rle_row(data, starts[z * ysize + y], xsize)
    return image


def decode_rle_row(data, position, xsize):
    """One RLE row (SGI: a count byte, its low 7 bits the length; high bit set: that many bytes follow, else one byte
    repeated), as PLIB's getRow decodes it."""
    row = bytearray()
    while len(row) < xsize:
        count = data[position]
        position += 1
        length = count & 0x7F
        if length == 0:
            break
        if count & 0x80:
            row += data[position:position + length]
            position += length
        else:
            row += bytes([data[position]]) * length
            position += 1
    row = bytes(row[:xsize])
    return np.frombuffer(row.ljust(xsize, b"\0"), dtype=np.uint8)


def next_level(level):
    """The level below LEVEL, as PLIB's ssgMakeMipMaps makes it."""
    h1, w1, channels = level.shape
    w2, h2 = max(w1 >> 1, 1), max(h1 >> 1, 1)
    x1 = np.arange(w2) * 2
    y1 = np.arange(h2) * 2
    x1_1 = (x1 + 1) % w1
    y1_1 = (y1 + 1) % h1
    wide = level.astype(np.int32)
    t1 = wide[y1][:, x1]
    t2 = wide[y1_1][:, x1]
    t3 = wide[y1][:, x1_1]
    t4 = wide[y1_1][:, x1_1]
    out = (t1 + t2 + t3 + t4) // 4
    if channels == 4:
        out[:, :, 3] = np.maximum(np.maximum(t1[:, :, 3], t2[:, :, 3]), np.maximum(t3[:, :, 3], t4[:, :, 3]))
    return out.astype(np.uint8)


def dds_header(width, height, levels, dxt5, first_level_bytes):
    """A DX7 DDS header (128 bytes) for compressed levels."""
    DDSD_CAPS, DDSD_HEIGHT, DDSD_WIDTH, DDSD_PIXELFORMAT, DDSD_MIPMAPCOUNT, DDSD_LINEARSIZE = (
        0x1, 0x2, 0x4, 0x1000, 0x20000, 0x80000)
    DDPF_FOURCC = 0x4
    DDSCAPS_COMPLEX, DDSCAPS_TEXTURE, DDSCAPS_MIPMAP = 0x8, 0x1000, 0x400000
    flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_MIPMAPCOUNT | DDSD_LINEARSIZE
    pixel_format = struct.pack("<II4s5I", 32, DDPF_FOURCC, b"DXT5" if dxt5 else b"DXT1", 0, 0, 0, 0, 0)
    caps = DDSCAPS_TEXTURE | (DDSCAPS_COMPLEX | DDSCAPS_MIPMAP if levels > 1 else 0)
    header = struct.pack("<4s7I44x", b"DDS ", 124, flags, height, width, first_level_bytes, 0, levels)
    return header + pixel_format + struct.pack("<4I4x", caps, 0, 0, 0)


def convert(path, helper):
    """Writes PATH.dds; returns 'dxt1', 'dxt5' or why there is none."""
    image = read_sgi(path)
    if image is None:
        return "not 8-bit SGI"
    height, width, channels = image.shape
    if width & (width - 1) or height & (height - 1):
        return "not a power of two"
    if channels not in (3, 4):
        return "grey"
    # An RGBA image whose alpha is 255 everywhere is opaque: DXT1, as an RGB image (half the size of DXT5, the same
    # colour blocks). PLIB then reports no alpha, so its models draw it with the opaque leaves (PORT_NOTES.md, "Opaque
    # RGBA textures as DXT1").
    dxt5 = channels == 4 and int(image[:, :, 3].min()) < 255
    blocks = []
    level = image
    while True:
        h, w = level.shape[:2]
        rgba = np.empty((h, w, 4), dtype=np.uint8)
        rgba[:, :, :channels] = level
        if channels == 3:
            rgba[:, :, 3] = 255
        out = ctypes.create_string_buffer(((w + 3) // 4) * ((h + 3) // 4) * (16 if dxt5 else 8))
        helper.compress_level(np.ascontiguousarray(rgba).tobytes(), w, h, 1 if dxt5 else 0, out)
        blocks.append(out.raw)
        if w == 1 and h == 1:
            break
        level = next_level(level)
    temporary = path + ".dds.tmp"
    with open(temporary, "wb") as f:
        f.write(dds_header(width, height, len(blocks), dxt5, len(blocks[0])))
        for b in blocks:
            f.write(b)
    os.replace(temporary, path + ".dds")
    return "dxt5" if dxt5 else "dxt1"


def out_of_date(path):
    target = path + ".dds"
    if not os.path.exists(target):
        return True
    return os.path.getmtime(target) < max([os.path.getmtime(path)] + [os.path.getmtime(p) for p in INPUTS])


_helper = None


def _convert_one(arguments):
    global _helper
    path, folder = arguments
    if _helper is None:
        _helper = build_helper(folder)
    return path, convert(path, _helper)


def convert_all(paths, helper_folder):
    """Converts the PATHS that are out of date, in parallel; returns {path: result} for those converted."""
    import multiprocessing
    todo = [p for p in paths if out_of_date(p)]
    if not todo:
        return {}
    build_helper(helper_folder)
    with multiprocessing.Pool() as pool:
        return dict(pool.map(_convert_one, [(p, helper_folder) for p in todo], chunksize=4))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    helper = build_helper(os.path.join(PORT, "build", "host"))
    for path in sys.argv[1:]:
        print(path, convert(path, helper))


if __name__ == "__main__":
    main()
