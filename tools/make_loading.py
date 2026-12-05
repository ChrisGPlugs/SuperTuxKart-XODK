#!/usr/bin/env python3
"""Compose the Xbox loading screen from STK's own title art (PORT_NOTES.md, loading screen).

    make_loading.py DATA_DIR FONT OUT.bin [--preview OUT.png]

The picture is the sky, clouds and logo of textures/st_title_screen.rgb, with Tux driving head-on cut out of the
green circle of textures/st_title_screen2.rgb, enlarged in the middle, and "Loading" over a slot left for the bar,
which the title draws itself (src/xbox/loading_screen.cpp, whose BAR_* constants must match the ones here).

OUT.bin is what the title reads without PLIB, before anything else is loaded: the magic "XLS1", width and height as
little-endian 32-bit integers, then the pixels as RGB bytes, top row first. 512x512, stretched to the 640x480 screen,
is drawn from a 640x480 composition. --preview also saves that composition as a PNG.
"""

import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

SCREEN = (640, 480)
TEXTURE = 512
# The bar, in 640x480 screen pixels from the top left (loading_screen.cpp: BAR_LEFT, BAR_TOP, ...).
BAR_LEFT, BAR_TOP, BAR_RIGHT, BAR_BOTTOM = 160, 424, 480, 440


def sky_and_logo(data):
    """The title screen's top: sky, clouds and logo, cropped above the track to 4:3."""
    title = Image.open(os.path.join(data, "textures", "st_title_screen.rgb")).convert("RGB")
    top = title.crop((0, 0, 1024, 640))                       # the track starts near row 690
    sky = top.resize((SCREEN[0], round(640 * SCREEN[0] / 1024)), Image.Resampling.LANCZOS)    # 640x400
    canvas = Image.new("RGB", SCREEN)
    canvas.paste(sky, (0, 0))
    # Below the sky, a band of the sky's lowest colour fading to a darker blue, under "Loading" and the bar.
    low = sky.getpixel((SCREEN[0] // 2, sky.height - 1))
    draw = ImageDraw.Draw(canvas)
    for y in range(sky.height, SCREEN[1]):
        t = (y - sky.height) / (SCREEN[1] - sky.height)
        draw.line([(0, y), (SCREEN[0], y)], fill=tuple(round(c * (1 - 0.45 * t)) for c in low))
    return canvas


def tux(data):
    """Tux in his kart, head-on, cut out of title screen 2's green circle (a key on greenness), as RGBA."""
    art = Image.open(os.path.join(data, "textures", "st_title_screen2.rgb")).convert("RGB")
    box = (0, 700, 300, 1024)
    crop = art.crop(box)
    alpha = Image.new("L", crop.size, 0)
    rgb, a = crop.load(), alpha.load()
    cx, cy, radius = rim_circle(crop)
    radius -= 4                                               # inside the light rim
    for y in range(crop.height):
        for x in range(crop.width):
            if (x - cx) ** 2 + (y - cy) ** 2 > radius ** 2:
                continue
            r, g, b = rgb[x, y]
            greenness = g - max(r, b)
            a[x, y] = 255 if greenness < 12 else 0 if greenness > 50 else round(255 * (50 - greenness) / 38)
            if greenness > 0:
                rgb[x, y] = (r, max(r, b), b)                 # no green fringe on the edges
    alpha = largest_shape(alpha.filter(ImageFilter.MinFilter(3)))
    crop.putalpha(alpha.filter(ImageFilter.GaussianBlur(0.6)))
    return crop.crop(crop.getbbox())


def rim_circle(image):
    """Centre and radius of the circle's light green rim (99dd99), by a least-squares fit of its pixels."""
    px = image.load()
    points = [(x, y) for y in range(image.height) for x in range(image.width)
              if all(abs(c - t) < 12 for c, t in zip(px[x, y], (0x99, 0xdd, 0x99)))]
    # x^2 + y^2 = 2ax + 2by + c, solved by the normal equations.
    sums = [[0.0] * 4 for _ in range(3)]
    for x, y in points:
        row, rhs = (2 * x, 2 * y, 1), x * x + y * y
        for i in range(3):
            for j in range(3):
                sums[i][j] += row[i] * row[j]
            sums[i][3] += row[i] * rhs
    for i in range(3):                                        # Gauss-Jordan on the 3x4 system
        pivot = sums[i][i]
        sums[i] = [v / pivot for v in sums[i]]
        for k in range(3):
            if k != i:
                sums[k] = [vk - sums[k][i] * vi for vk, vi in zip(sums[k], sums[i])]
    a, b, c = (sums[i][3] for i in range(3))
    return a, b, (c + a * a + b * b) ** 0.5


def largest_shape(alpha):
    """Only the largest connected opaque area (Tux and the kart): drops bits of palm trees at the circle's edge."""
    w, h = alpha.size
    a = alpha.load()
    seen, best = set(), set()
    for start in ((x, y) for y in range(h) for x in range(w)):
        if start in seen or a[start] < 128:
            continue
        shape, todo = set(), [start]
        seen.add(start)
        while todo:
            x, y = todo.pop()
            shape.add((x, y))
            for n in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= n[0] < w and 0 <= n[1] < h and n not in seen and a[n] >= 128:
                    seen.add(n)
                    todo.append(n)
        if len(shape) > len(best):
            best = shape
    out = Image.new("L", alpha.size, 0)
    o = out.load()
    for x, y in best:
        o[x, y] = a[x, y]
    # Keep the soft edge pixels that touch the shape.
    for y in range(h):
        for x in range(w):
            if 0 < a[x, y] < 128 and any((x + dx, y + dy) in best for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
                o[x, y] = a[x, y]
    return out


def compose(data, font):
    canvas = sky_and_logo(data)
    kart = tux(data)
    height = 250
    kart = kart.resize((round(kart.width * height / kart.height), height), Image.Resampling.LANCZOS)
    # A soft shadow under the kart, then the kart, centred between the logo and the text.
    shadow = Image.new("L", SCREEN, 0)
    sx, sy = SCREEN[0] // 2, 128 + height - 14
    ImageDraw.Draw(shadow).ellipse((sx - 120, sy - 12, sx + 120, sy + 12), fill=110)
    canvas.paste((0, 0, 0), (0, 0), shadow.filter(ImageFilter.GaussianBlur(8)))
    canvas.paste(kart, ((SCREEN[0] - kart.width) // 2, 128), kart)
    draw = ImageDraw.Draw(canvas)
    face = ImageFont.truetype(font, 26)
    text_y = BAR_TOP - 12
    for dx, dy, colour in ((2, 2, (0, 0, 0)), (0, 0, (255, 255, 255))):
        draw.text((SCREEN[0] // 2 + dx, text_y + dy), "Loading", font=face, fill=colour, anchor="ms")
    # The bar's empty slot: a dark frame the title fills from the left.
    draw.rectangle((BAR_LEFT - 2, BAR_TOP - 2, BAR_RIGHT + 1, BAR_BOTTOM + 1), fill=(10, 20, 50))
    draw.rectangle((BAR_LEFT, BAR_TOP, BAR_RIGHT - 1, BAR_BOTTOM - 1), fill=(35, 55, 100))
    return canvas


def compose_file(data, font, out, preview=None):
    picture = compose(data, font)
    if preview:
        picture.save(preview)
    texture = picture.resize((TEXTURE, TEXTURE), Image.Resampling.LANCZOS)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "wb") as f:
        f.write(b"XLS1" + struct.pack("<II", TEXTURE, TEXTURE) + texture.tobytes())
    print(f"[ LOAD ] {os.path.basename(out)}: {TEXTURE}x{TEXTURE}")


def main():
    args = sys.argv[1:]
    preview = None
    if "--preview" in args:
        i = args.index("--preview")
        preview = args[i + 1]
        del args[i:i + 2]
    if len(args) != 3:
        sys.exit(__doc__)
    compose_file(*args, preview=preview)


if __name__ == "__main__":
    main()
