#!/usr/bin/env python3
"""Estimate SuperTuxKart's texture memory on the Xbox, by loading stage.

    texture_budget.py DATA_DIR [--top N]

Reads the SGI (.rgb) headers of the textures each stage loads:
  - shared materials: every texture in textures/materials.dat (MaterialManager::loadMaterial, at start);
  - karts: every kart's models, icon and shadow (KartPropertiesManager::loadKartData, at start: all karts);
  - each track: its .ac models' textures and its own materials.dat (at race start).
Memory per texture: the GPU copy of the image and its mip chain (4/3 of the base), at 4 bytes a texel for RGB and RGBA
(PLIB uploads them with internal formats 3 and 4, which XODK keeps as 32-bit), 2 for luminance-alpha, 1 for
luminance. This is the estimate to check against the free-memory markers in the serial log, not a measurement.
"""

import os
import re
import struct
import sys

BYTES_PER_TEXEL = {1: 1, 2: 2, 3: 4, 4: 4}


def sgi_info(path):
    with open(path, "rb") as f:
        header = f.read(12)
    magic, storage, bpc, dim, w, h, z = struct.unpack(">hbbHHHH", header)
    if magic != 474:
        return None
    return w, h, z


def gpu_bytes(info):
    w, h, z = info
    return w * h * BYTES_PER_TEXEL.get(z, 4) * 4 // 3


def textures_in_materials(path):
    names = []
    if os.path.exists(path):
        for line in open(path, errors="replace"):
            m = re.match(r'\s*"([^"]+)"', line)
            if m:
                names.append(m.group(1))
    return names


def textures_in_ac(path):
    return re.findall(r'^texture\s+"([^"]+)"', open(path, errors="replace").read(), re.M)


def find(data, name, search):
    for d in search:
        p = os.path.join(data, d, name)
        if os.path.exists(p):
            return p
    return None


def stage(data, label, names, search):
    seen, rows, missing = set(), [], []
    for n in names:
        if n in seen:
            continue
        seen.add(n)
        p = find(data, n, search)
        if not p:
            missing.append(n)
            continue
        info = sgi_info(p) if p.endswith(".rgb") or p.endswith(".rgba") else None
        if info:
            rows.append((gpu_bytes(info), os.path.relpath(p, data), info))
    total = sum(r[0] for r in rows)
    return label, total, sorted(rows, reverse=True), missing


def main():
    data = sys.argv[1]
    top = int(sys.argv[sys.argv.index("--top") + 1]) if "--top" in sys.argv else 8
    stages = [stage(data, "shared materials (textures/materials.dat)",
                    textures_in_materials(os.path.join(data, "textures", "materials.dat")), ["textures"])]
    kart_names, kart_dirs = [], []
    for k in sorted(os.listdir(os.path.join(data, "karts"))):
        kd = os.path.join(data, "karts", k)
        if not os.path.isdir(kd):
            continue
        kart_dirs.append(os.path.join("karts", k))
        for f in sorted(os.listdir(kd)):
            if f.endswith(".ac"):
                kart_names += textures_in_ac(os.path.join(kd, f))
            if f.endswith(".rgb") and ("icon" in f or "shadow" in f):
                kart_names.append(f)
    stages.append(stage(data, "all karts", kart_names, kart_dirs + ["textures"]))
    tracks = []
    for t in sorted(os.listdir(os.path.join(data, "tracks"))):
        td = os.path.join(data, "tracks", t)
        if not os.path.isdir(td):
            continue
        names = textures_in_materials(os.path.join(td, "materials.dat"))
        for f in sorted(os.listdir(td)):
            if f.endswith(".ac"):
                names += textures_in_ac(os.path.join(td, f))
        tracks.append(stage(data, "track " + t, names, [os.path.join("tracks", t), "textures"]))
    MB = 1048576.0
    for label, total, rows, missing in stages:
        print(f"\n{label}: {len(rows)} textures, {total / MB:.1f} MB")
        for b, p, (w, h, z) in rows[:top]:
            print(f"    {b / MB:6.2f} MB  {w}x{h}x{z}  {p}")
        if missing:
            print(f"    (not found: {', '.join(missing[:6])}{'...' if len(missing) > 6 else ''})")
    print("\ntracks (loaded one at a time, at race start):")
    for label, total, rows, missing in sorted(tracks, key=lambda s: -s[1]):
        big = rows[0] if rows else None
        print(f"    {total / MB:6.1f} MB  {label[6:]:18s} {len(rows):3d} textures"
              + (f", largest {big[2][0]}x{big[2][1]} {os.path.basename(big[1])}" if big else ""))
    sizes = {}
    for root, _, files in os.walk(data):
        for f in files:
            if f.endswith(".rgb"):
                info = sgi_info(os.path.join(root, f))
                if info:
                    key = f"{max(info[0], info[1])}"
                    sizes[key] = sizes.get(key, 0) + 1
    print("\nall .rgb textures by largest side: " +
          ", ".join(f"{k}: {v}" for k, v in sorted(sizes.items(), key=lambda kv: int(kv[0]))))


if __name__ == "__main__":
    main()
