#!/usr/bin/env python3
"""Draws the setup wizard's pictures from the app icon (src/icon.ico).

    pip install pillow
    python packaging/windows/wizard/make_images.py

- wizard-<w>.png: the panel on the Welcome and Finish pages, in the sizes
  Inno Setup 6.7 asks for at 100 % to 250 % display scaling (it picks the
  best fit). Dark with the gold logo, in light and dark Windows alike.
- small-<n>.png: the logo in the top right corner of the other pages.

The pictures are committed; run this again only to change them.
"""
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))

# Inno Setup 6.7's image areas (WizardImageFile / WizardSmallImageFile help)
WIZARD_SIZES = [(202, 386), (269, 515), (336, 643), (403, 772), (430, 824),
                (498, 953), (534, 1022)]
SMALL_SIZES = [58, 77, 97, 116, 124, 143, 159]

GOLD = (245, 183, 10)
FONTS = ["/usr/share/fonts/opentype/inter/Inter-SemiBold.otf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"]


def logo(size):
    ico = Image.open(os.path.join(ROOT, "src", "icon.ico"))
    ico.size = (256, 256)
    return ico.convert("RGBA").resize((size, size), Image.LANCZOS)


def font(px):
    for f in FONTS:
        if os.path.exists(f):
            return ImageFont.truetype(f, px)
    return ImageFont.load_default()


def wizard(w, h):
    # near-black, a little warmer at the top
    img = Image.new("RGB", (w, h))
    top, bottom = (28, 24, 16), (10, 10, 11)
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        c = tuple(round(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        for x in range(w):
            px[x, y] = c
    img = img.convert("RGBA")

    size = round(w * 0.46)
    cx, cy = w // 2, round(h * 0.36)
    # soft gold glow behind the logo
    glow = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    r = round(size * 0.95)
    ImageDraw.Draw(glow).ellipse((cx - r, cy - r, cx + r, cy + r), fill=GOLD + (70,))
    img = Image.alpha_composite(img, glow.filter(ImageFilter.GaussianBlur(size * 0.45)))
    img.alpha_composite(logo(size), (cx - size // 2, cy - size // 2))

    d = ImageDraw.Draw(img)
    f = font(round(w * 0.098))
    for i, line in enumerate(["Rclone", "Explorer"]):
        tw = d.textlength(line, font=f)
        d.text(((w - tw) / 2, cy + size * 0.72 + i * w * 0.125), line, font=f,
               fill=(255, 255, 255) if i == 0 else GOLD)
    # a short gold line near the bottom
    lw, ly = round(w * 0.16), round(h * 0.86)
    d.rounded_rectangle((cx - lw // 2, ly, cx + lw // 2, ly + max(2, w // 120)),
                        radius=2, fill=GOLD)
    return img.convert("RGB")


def small(n):
    # the logo with a little room around it, on a transparent background
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    s = round(n * 0.86)
    img.alpha_composite(logo(s), ((n - s) // 2, (n - s) // 2))
    return img


for w, h in WIZARD_SIZES:
    wizard(w, h).save(os.path.join(HERE, f"wizard-{w}.png"), optimize=True)
for n in SMALL_SIZES:
    small(n).save(os.path.join(HERE, f"small-{n}.png"), optimize=True)
print("wizard images written to", HERE)
