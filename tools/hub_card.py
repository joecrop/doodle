#!/usr/bin/env python3
"""Draws Doodle's card picture for The Firmware Hub: its name, and the screens that are its own.

    python3 tools/hub_card.py      # writes docs/img/hub-card.webp

CHORDS and TRACKS are large; the mixer, MASTER FX, B-SIDE with a progression, MOCHI, TURBO and KOI are small.
The screens are docs/img's stills, which tools/guide_media.py renders from the real firmware: run that first
when a screen changed. The Hub wants a square of 240 to 1024 px, 300 KB at most (fmhub.json's "image").
Needs Pillow.
"""
import os

from PIL import Image, ImageDraw

IMG = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs", "img")
OUT = os.path.join(IMG, "hub-card.webp")
ACCENT = (0xFF, 0xB0, 0x8A)  # fmhub.json "color"
SIZE, MARGIN, GAP, TILE = 1024, 14, 12, 240
# the picture, its column and row in a 4 x 4 grid, and how many cells it is across
TILES = (("chords", 0, 0, 2), ("mixer", 2, 0, 1), ("turbo", 3, 0, 1), ("mochi", 2, 1, 1), ("prog", 3, 1, 1),
         ("tracks", 2, 2, 2), ("masterfx", 0, 3, 1), ("koi", 1, 3, 1))


def cell(c, r):
    return MARGIN + c * (TILE + GAP), MARGIN + r * (TILE + GAP)


def name():
    """"doodle" in one weight of line, all rounds and stems, two cells wide."""
    k, w, h, t = 4, 2 * TILE + GAP, TILE, 15          # drawn at 4 x and brought down
    im = Image.new("L", (w * k, h * k))
    d = ImageDraw.Draw(im)
    r, gap, base = 37, 19, 168

    def ring(x, a=0, b=360):
        d.arc([(x - r - t / 2) * k, (base - r - r - t / 2) * k, (x + r + t / 2) * k, (base + t / 2) * k], a, b, 255, t * k)

    def line(x0, y0, x1, y1):
        d.line([x0 * k, y0 * k, x1 * k, y1 * k], 255, t * k)
        for x, y in ((x0, y0), (x1, y1)):
            d.ellipse([(x - t / 2) * k, (y - t / 2) * k, (x + t / 2) * k, (y + t / 2) * k], 255)

    x, top = t / 2, base - 120
    for c in "doodle":
        if c == "l":
            line(x, top, x, base)
            x += gap + 2
            continue
        ring(x + r, 40 if c == "e" else 0, 360)
        if c == "d":
            line(x + 2 * r, top, x + 2 * r, base)
        if c == "e":
            line(x, base - r, x + 2 * r, base - r)
        x += 2 * r + gap + (2 if c == "d" else 0)
    box = im.getbbox()
    im = im.crop(box)
    s = min((w - 24) / im.width, 1 / k)
    return im.resize((round(im.width * s), round(im.height * s)), Image.LANCZOS)


def main():
    card = Image.new("RGB", (SIZE, SIZE), (0, 0, 0))
    for pic, c, r, n in TILES:
        im = Image.open(os.path.join(IMG, pic + ".png")).convert("RGB")
        side = n * TILE + (n - 1) * GAP
        im = im.resize((TILE, TILE), Image.BOX) if n == 1 else im
        x, y = cell(c, r)
        card.paste(im, (x + (side - im.width) // 2, y + (side - im.height) // 2))
    word, (x, y) = name(), cell(0, 2)
    card.paste(ACCENT, (x + (2 * TILE + GAP - word.width) // 2, y + (TILE - word.height) // 2), word)
    card.save(OUT, lossless=True, quality=100, method=6)
    print("wrote", OUT, os.path.getsize(OUT), "bytes")


if __name__ == "__main__":
    main()
