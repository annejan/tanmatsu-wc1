#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the app's icons (metadata/icon16.png, icon32.png, icon64.png): a
# fighter seen from above, two shots in front of it, over a red planet. Own
# art, nothing from the game. Run from the repository root.
from PIL import Image, ImageDraw

S = 16  # drawn at 64 units, S times as large, then made small


def p(*xy):
    return [(x * S, y * S) for x, y in xy]


img = Image.new("RGBA", (64 * S, 64 * S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.rounded_rectangle((0, 0, 64 * S - 1, 64 * S - 1), 10 * S, fill=(10, 12, 34, 255))
mask = Image.new("L", img.size, 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, 64 * S - 1, 64 * S - 1), 10 * S, fill=255)

space = Image.new("RGBA", img.size, (10, 12, 34, 255))
e = ImageDraw.Draw(space)
for x, y in ((7, 9), (15, 25), (53, 7), (58, 22), (46, 16), (24, 6), (6, 38), (36, 28)):
    e.rectangle((x * S, y * S, (x + 1) * S, (y + 1) * S), fill=(210, 220, 255, 255))
e.ellipse((-14 * S, 38 * S, 78 * S, 130 * S), fill=(120, 34, 28, 255))
e.ellipse((-14 * S, 41 * S, 78 * S, 133 * S), fill=(168, 58, 36, 255))
img.paste(space, (0, 0), mask)

for x in (25, 36):
    d.rounded_rectangle((x * S, 5 * S, (x + 3) * S, 17 * S), S, fill=(255, 210, 70, 255))
# engines' fire
d.polygon(p((24, 53), (29, 53), (26.5, 61)), fill=(90, 190, 255, 255))
d.polygon(p((35, 53), (40, 53), (37.5, 61)), fill=(90, 190, 255, 255))
# wings, hull, cockpit
d.polygon(p((32, 28), (56, 50), (56, 55), (38, 50), (26, 50), (8, 55), (8, 50)), fill=(120, 128, 150, 255))
d.polygon(p((32, 28), (8, 50), (8, 55), (26, 50), (32, 50)), fill=(158, 168, 190, 255))
d.polygon(p((32, 14), (40, 40), (38, 54), (32, 54)), fill=(186, 196, 214, 255))
d.polygon(p((32, 14), (24, 40), (26, 54), (32, 54)), fill=(228, 234, 244, 255))
d.ellipse((28.5 * S, 29 * S, 35.5 * S, 42 * S), fill=(30, 110, 200, 255))
d.ellipse((29.5 * S, 30 * S, 32.5 * S, 36 * S), fill=(150, 215, 255, 255))
d.rectangle((9 * S, 42 * S, 11 * S, 52 * S), fill=(214, 60, 48, 255))
d.rectangle((53 * S, 42 * S, 55 * S, 52 * S), fill=(214, 60, 48, 255))

for size in (16, 32, 64):
    img.resize((size, size), Image.LANCZOS).save(f"metadata/icon{size}.png")
