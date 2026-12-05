#!/usr/bin/env python3
"""Compose the Xbox loading screen from STK's own title art (PORT_NOTES.md, loading screen).

    make_loading.py DATA_DIR FONT TUX.png OUT.bin [--preview OUT.png]

The picture is the sky, clouds and logo of textures/st_title_screen.rgb, with TUX.png (Tux in his kart, with
transparency: the user's Images/Just tux in his kart.png) in the middle, and "Loading" over a slot left for the bar,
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


def tux(path):
    """Tux in his kart, cropped to its opaque part, as RGBA."""
    picture = Image.open(path).convert("RGBA")
    return picture.crop(picture.getchannel("A").getbbox())


def compose(data, font, tux_path):
    canvas = sky_and_logo(data)
    kart = tux(tux_path)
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


def compose_file(data, font, tux_path, out, preview=None):
    picture = compose(data, font, tux_path)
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
    if len(args) != 4:
        sys.exit(__doc__)
    compose_file(*args, preview=preview)


if __name__ == "__main__":
    main()
