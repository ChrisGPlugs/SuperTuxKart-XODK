#!/usr/bin/env python3
"""Stage SuperTuxKart's data/ for the Xbox disc.

    stage_data.py SOURCE_DATA_DIR STAGE_DIR

Mirrors SOURCE_DATA_DIR into STAGE_DIR (hard links where possible, so it is quick and takes no space), leaving out
what the game never reads on the Xbox: translations (gettext is not built), autotools files, desktop icons. The
licence and credit files stay, since they travel with the assets. Files in STAGE_DIR that are no longer in the source
are removed. This is the place for offline asset conversion (texture shrinking, PORT_NOTES.md): the source data is
never edited.
"""

import os
import shutil
import sys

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
