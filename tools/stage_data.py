#!/usr/bin/env python3
"""Stage SuperTuxKart's data/ for the Xbox disc.

    stage_data.py SOURCE_DATA_DIR STAGE_DIR

Mirrors SOURCE_DATA_DIR into STAGE_DIR (hard links where possible, so it is quick and takes no space), leaving out
what the game never reads on the Xbox: translations (gettext is not built), autotools files, desktop icons. The
licence and credit files stay, since they travel with the assets. Files in STAGE_DIR that are no longer in the source
are removed. This is the place for offline asset conversion (texture shrinking, PORT_NOTES.md): the source data is
never edited.

Generated files: fonts/Cantarell-Latin1.txf, from third_party/fonts/Cantarell-Regular.otf by tools/make_txf.py, with
its licence as fonts/Cantarell-OFL.txt (remade when the font, the reference font or the converter changes); and
textures/xodk-loading.bin, the start-up loading screen, from the title screen and Images/Just tux in his kart.png by
tools/make_loading.py. And TEXTURE.rgb.dds next to each power-of-two RGB or RGBA texture: its DXT levels, made by
tools/make_dxt.py (remade when the texture or the converter changes).
"""

import os
import shutil
import sys

PORT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = os.path.join(PORT, "third_party", "fonts")

SKIP_DIRS = {"po"}
SKIP_NAMES = {"Makefile.am", "Makefile.in"}
SKIP_SUFFIXES = (".xpm", ".template", ".sh")


def wanted(rel_path):
    parts = rel_path.split(os.sep)
    if parts[0] in SKIP_DIRS:
        return False
    name = parts[-1]
    return name not in SKIP_NAMES and not name.endswith(SKIP_SUFFIXES)


def place(src, dst):
    if os.path.exists(dst):
        s, d = os.stat(src), os.stat(dst)
        if (s.st_ino == d.st_ino and s.st_dev == d.st_dev) or (s.st_size == d.st_size and s.st_mtime <= d.st_mtime):
            return False
        os.remove(dst)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    try:
        os.link(src, dst)
    except OSError:
        shutil.copy2(src, dst)
    return True


def generate(source, stage):
    """Makes the generated files that are out of date; returns their paths relative to stage."""
    sys.dont_write_bytecode = True  # no __pycache__ in the port's tools/
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import make_loading
    import make_txf

    font = os.path.join(FONTS, "Cantarell-Regular.otf")
    reference = os.path.join(source, "fonts", "DomesticMannersLatin1.txf")
    txf = os.path.join(stage, "fonts", "Cantarell-Latin1.txf")
    inputs = (font, reference, make_txf.__file__)
    if not os.path.exists(txf) or os.path.getmtime(txf) < max(os.path.getmtime(p) for p in inputs):
        os.makedirs(os.path.dirname(txf), exist_ok=True)
        _, glyphs, _ = make_txf.read_txf(reference)
        chars = sorted(set(glyphs) | {" "})
        make_txf.convert(font, txf, chars, 512, reference)
    licence = os.path.join(stage, "fonts", "Cantarell-OFL.txt")
    shutil.copy2(os.path.join(FONTS, "OFL.txt"), licence)
    loading = os.path.join(stage, "textures", "xodk-loading.bin")
    tux = os.path.join(PORT, "Images", "Just tux in his kart.png")
    inputs = (font, tux, make_loading.__file__, os.path.join(source, "textures", "st_title_screen.rgb"))
    if not os.path.exists(loading) or os.path.getmtime(loading) < max(os.path.getmtime(p) for p in inputs):
        make_loading.compose_file(source, font, tux, loading)
    generated = [txf, licence, loading]

    import make_dxt
    textures = []
    for root, dirs, files in os.walk(stage):
        textures += [os.path.join(root, name) for name in files if name.endswith(".rgb")]
    converted = make_dxt.convert_all(sorted(textures), os.path.join(os.path.dirname(stage), "host"))
    if converted:
        kinds = [result for result in converted.values()]
        print(f"[ DXT  ] {len(converted)} textures converted: {kinds.count('dxt1')} DXT1, {kinds.count('dxt5')} DXT5, "
              f"{len(kinds) - kinds.count('dxt1') - kinds.count('dxt5')} left as they are")
    generated += [t + ".dds" for t in textures if os.path.exists(t + ".dds")]
    return [os.path.relpath(p, stage) for p in generated]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source, stage = (os.path.abspath(p) for p in sys.argv[1:])
    kept, changed, total = set(), 0, 0
    for root, dirs, files in os.walk(source):
        dirs.sort()
        for name in sorted(files):
            src = os.path.join(root, name)
            rel = os.path.relpath(src, source)
            if not wanted(rel):
                continue
            kept.add(rel)
            total += os.path.getsize(src)
            changed += place(src, os.path.join(stage, rel))
    for rel in generate(source, stage):
        kept.add(rel)
        total += os.path.getsize(os.path.join(stage, rel))
    removed = 0
    for root, dirs, files in os.walk(stage):
        for name in files:
            rel = os.path.relpath(os.path.join(root, name), stage)
            if rel not in kept:
                os.remove(os.path.join(root, name))
                removed += 1
    print(f"[ DATA ] {len(kept)} files, {total / 1048576:.1f} MB staged ({changed} updated, {removed} removed)")


if __name__ == "__main__":
    main()
