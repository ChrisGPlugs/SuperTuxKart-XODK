#!/usr/bin/env python3
"""Convert a TrueType/OpenType font into a PLIB texture font (TXF), the only font format STK 0.6 draws with.

    make_txf.py FONT OUT.txf --chars-from REFERENCE.txf [--size 512] [--match REFERENCE.txf]
    make_txf.py --preview OUT.png FONT.txf [FONT.txf ...]

The first form draws each character of REFERENCE.txf (so the new font covers exactly what the old one did) with
FreeType (Pillow), packs the glyphs into one SIZE x SIZE 8-bit texture, and writes a TXF that PLIB's fntTXF.cxx reads:
the byte format, little-endian, each glyph's offsets from the baseline in texels, rows stored bottom first. The pixel
size is the largest at which every glyph fits with a margin for the mipmaps PLIB builds.

PLIB scales text by the header's height, so --match keeps the old font's widths: the new height is chosen so that the
letters A-Z and a-z are as wide on average, relative to the point size STK asks for, as in REFERENCE.txf. Menus and
the race screen are laid out for that font's widths (matching its capital height instead made text 26% wider). It also
raises the glyphs so the capitals' tops are where REFERENCE.txf's are, which centres them in STK's widgets.

The second form reads TXF files back and renders sample text with each, one block per file, for looking at the result
without a console (xemu offscreen takes no pictures). PORT_NOTES.md, fonts.
"""

import struct
import sys

from PIL import Image, ImageDraw, ImageFont

MAGIC = b"\xfftxf"
ENDIAN = 0x12345678
BYTE_FORMAT = 0
MARGIN = 3  # texels between glyphs: PLIB averages 2x2 blocks for each mipmap level
SAMPLES = ["SuperTuxKart  Single Player  Splitscreen  Options  Quit",
           "Race results  Highscores  Lap 2/3  1st  0:42.7  60 fps",
           "abcdefghijklmnopqrstuvwxyz ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789",
           "Äöü ß é ñ ç å ø ¿¡ © « » ° ± ½"]


def read_txf(path):
    """Header values, the glyphs ({char: (w, h, x_off, y_off, step, x, y)}) and the texture (rows bottom first)."""
    data = open(path, "rb").read()
    if data[:4] != MAGIC or struct.unpack("<I", data[4:8])[0] != ENDIAN:
        sys.exit(f"{path}: not a little-endian TXF")
    fmt, width, height, max_height, max_descent, count = struct.unpack("<6i", data[8:32])
    if fmt != BYTE_FORMAT:
        sys.exit(f"{path}: only the byte format is read")
    glyphs, offset = {}, 32
    for _ in range(count):
        ch, w, h, x_off, y_off, step, _unused, x, y = struct.unpack("<HBBbbbbhh", data[offset:offset + 12])
        glyphs[chr(ch)] = (w, h, x_off, y_off, step, x, y)
        offset += 12
    texture = data[offset:offset + width * height]
    return {"width": width, "height": height, "max_height": max_height, "max_descent": max_descent}, glyphs, texture


def render_glyphs(font_path, pixels, chars):
    """Each character's bitmap (top row first) and metrics in texels: (image, x_off, y_off up from the baseline, step)."""
    font = ImageFont.truetype(font_path, pixels)
    out = {}
    for ch in chars:
        step = round(font.getlength(ch))
        left, top, right, bottom = font.getbbox(ch, anchor="ls")
        if ch == " " or right <= left or bottom <= top:
            out[ch] = (None, 0, 0, step)
            continue
        image = Image.new("L", (right - left, bottom - top), 0)
        ImageDraw.Draw(image).text((-left, -top), ch, font=font, fill=255, anchor="ls")
        out[ch] = (image, left, -bottom, step)
    return out


def pack(glyphs, size):
    """Shelf packing, tallest first: {char: (x, top_row)}, or None when the glyphs do not fit."""
    order = sorted((ch for ch in glyphs if glyphs[ch][0] is not None), key=lambda c: -glyphs[c][0].height)
    places, x, y, shelf = {}, MARGIN, MARGIN, 0
    for ch in order:
        w, h = glyphs[ch][0].size
        if x + w + MARGIN > size:
            x, y, shelf = MARGIN, y + shelf + MARGIN, 0
        if y + h + MARGIN > size:
            return None
        places[ch] = (x, y)
        x += w + MARGIN
        shelf = max(shelf, h)
    return places


LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
CAPITALS = LETTERS[:26]


def letter_width(steps):
    """The letters' average advance, from {char: advance}."""
    return sum(steps[c] for c in LETTERS) / len(LETTERS)


def convert(font_path, out_path, chars, size, match):
    best = None
    for pixels in range(8, 200):
        glyphs = render_glyphs(font_path, pixels, chars)
        if any(not -128 <= g[1] < 128 or not -128 <= g[2] < 128 or not 0 <= g[3] < 128 for g in glyphs.values()):
            break
        places = pack(glyphs, size)
        if places is None:
            break
        best = (pixels, glyphs, places)
    if best is None:
        sys.exit(f"{font_path}: no size fits {size}x{size}")
    pixels, glyphs, places = best
    font = ImageFont.truetype(font_path, pixels)
    ascent, descent = font.getmetrics()
    max_height = ascent
    raise_by = 0
    if match:
        header, reference, _ = read_txf(match)
        reference_ratio = letter_width({c: reference[c][4] for c in LETTERS}) / header["max_height"]
        max_height = round(letter_width({c: glyphs[c][3] for c in LETTERS}) / reference_ratio)
        # STK draws a widget's text with its baseline half the text size under the widget's middle (less at 640x480,
        # where the text is scaled but that offset is not), which the reference font fills with capitals reaching
        # 0.99 of the size. The new font's capitals reach only 0.70 and sat low in every box, so all glyphs are raised
        # until the capitals' tops are where the reference font's are: no ink above where it was, capitals centred.
        reference_top = sum((reference[c][3] + reference[c][1]) for c in CAPITALS) / len(CAPITALS) / header["max_height"]
        new_top = sum(glyphs[c][2] + glyphs[c][0].height for c in CAPITALS) / len(CAPITALS)
        raise_by = round(reference_top * max_height - new_top)
        glyphs = {c: (g[0], g[1], g[2] + raise_by if g[0] is not None else 0, g[3]) for c, g in glyphs.items()}

    canvas = Image.new("L", (size, size), 0)
    records = []
    for ch in chars:
        image, x_off, y_off, step = glyphs[ch]
        if image is None:
            records.append(struct.pack("<HBBbbbbhh", ord(ch), 0, 0, 0, 0, step, 0, 0, 0))
            continue
        x, top = places[ch]
        canvas.paste(image, (x, top))
        w, h = image.size
        # TXF rows count from the bottom of the texture, and a glyph's y is its bottom row.
        records.append(struct.pack("<HBBbbbbhh", ord(ch), w, h, x_off, y_off, step, 0, x, size - top - h))
    texture = canvas.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes()
    with open(out_path, "wb") as f:
        f.write(MAGIC + struct.pack("<I6i", ENDIAN, BYTE_FORMAT, size, size, max_height, descent, len(records)))
        f.write(b"".join(records))
        f.write(texture)
    print(f"[ FONT ] {out_path.split('/')[-1]}: {len(records)} glyphs at {pixels} px in {size}x{size}, height {max_height}, raised {raise_by}")


def preview(out_path, fonts):
    """Draws SAMPLES with each TXF as PLIB would (text height = point size x glyph height / header height)."""
    point, line, blocks = 28, 34, []
    for path in fonts:
        header, glyphs, texture = read_txf(path)
        atlas = Image.frombytes("L", (header["width"], header["height"]), texture).transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        scale = point / header["max_height"]
        block = Image.new("RGB", (1180, line * (len(SAMPLES) + 1) + 10), (40, 60, 110))
        ImageDraw.Draw(block).text((8, 4), path.split("/")[-1], fill=(255, 220, 120))
        for row, text in enumerate(SAMPLES):
            pen_x, baseline = 10.0, line * (row + 1) + 26
            for ch in text:
                if ch not in glyphs:
                    pen_x += point * 0.5
                    continue
                w, h, x_off, y_off, step, x, y = glyphs[ch]
                if w and h:
                    top = header["height"] - y - h
                    glyph = atlas.crop((x, top, x + w, top + h))
                    gw, gh = max(1, round(w * scale)), max(1, round(h * scale))
                    glyph = glyph.resize((gw, gh), Image.Resampling.BILINEAR)
                    px, py = round(pen_x + x_off * scale), round(baseline - (y_off + h) * scale)
                    block.paste((255, 255, 255), (px, py, px + gw, py + gh), glyph)
                pen_x += step * scale
        blocks.append(block)
    sheet = Image.new("RGB", (1180, sum(b.height for b in blocks)), 0)
    y = 0
    for block in blocks:
        sheet.paste(block, (0, y))
        y += block.height
    sheet.save(out_path)
    print(f"[ FONT ] preview {out_path}")


def main():
    args = sys.argv[1:]
    if args[:1] == ["--preview"] and len(args) >= 3:
        return preview(args[1], args[2:])
    if len(args) < 4 or "--chars-from" not in args:
        sys.exit(__doc__)

    def option(name, default=None):
        return args[args.index(name) + 1] if name in args else default

    _, reference, _ = read_txf(option("--chars-from"))
    chars = sorted(reference)
    if " " not in chars:
        chars.insert(0, " ")
    convert(args[0], args[1], chars, int(option("--size", 512)), option("--match"))


if __name__ == "__main__":
    main()
