#!/usr/bin/env python3
"""Draws the Mac app icon from src/icon.png: the logo on the rounded square that
macOS icons have. Only needed again when the logo changes.

    python3 packaging/macos/make_icon.py        (needs Pillow)
"""
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps

S = 1024  # Apple's icon grid: an 824 px square with 185 px corners in 1024 px
big = S * 4

# the logo is 256 px: its outline is enlarged and made sharp again
alpha = Image.open("src/icon.png").convert("RGBA").getchannel("A")
box = alpha.getbbox()
alpha = ImageOps.expand(alpha.crop(box), 8) # room for the outline's soft edge
scale = 550 * 4 / max(alpha.size)
alpha = alpha.resize([round(n * scale) for n in alpha.size], Image.BICUBIC)
alpha = alpha.filter(ImageFilter.GaussianBlur(9)).point(lambda v: max(0, min(255, (v - 118) * 13)))

square = Image.new("L", (big, big), 0)
ImageDraw.Draw(square).rounded_rectangle([400, 400, big - 401, big - 401], 185 * 4, fill=255)

shade = Image.linear_gradient("L").resize((big, big))
plate = Image.composite(Image.new("RGB", (big, big), "#17171a"),
                        Image.new("RGB", (big, big), "#34343a"), shade)
shape = Image.new("L", (big, big), 0)
shape.paste(alpha, ((big - alpha.width) // 2, (big - alpha.height) // 2))
plate.paste(Image.new("RGB", (big, big), "#ffc800"), mask=shape)

icon = Image.new("RGBA", (big, big), (0, 0, 0, 0))
shadow = ImageChops.offset(square, 0, 40).filter(ImageFilter.GaussianBlur(40)).point(lambda v: v * 0.3)
icon.putalpha(shadow)
icon.paste(plate, mask=square)
out = Image.new("RGBA", (big, big), (0, 0, 0, 0))
out.alpha_composite(icon)
out = out.resize((S, S), Image.LANCZOS)
out.save("packaging/macos/RcloneExplorer.icns")
