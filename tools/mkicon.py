#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the app's icons (metadata/icon16.png, icon32.png, icon64.png): the
# view out of a cockpit with a gun sight on a small wedge-shaped ship. Own
# art, nothing from the game. Run from the repository root.
from PIL import Image, ImageDraw

S = 16  # drawn at 64 units, S times as large, then made small
AMBER = (255, 176, 46, 255)


def p(*xy):
    return [(x * S, y * S) for x, y in xy]


img = Image.new("RGBA", (64 * S, 64 * S), (0, 0, 0, 0))
mask = Image.new("L", img.size, 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, 64 * S - 1, 64 * S - 1), 10 * S, fill=255)

view = Image.new("RGBA", img.size, (12, 16, 48, 255))
d = ImageDraw.Draw(view)
for x, y in ((6, 8), (14, 30), (52, 10), (58, 27), (44, 5), (22, 5), (9, 40), (55, 41)):
    d.rectangle((x * S, y * S, (x + 1) * S, (y + 1) * S), fill=(214, 224, 255, 255))
# a moon behind the ship
d.ellipse((38 * S, 4 * S, 72 * S, 38 * S), fill=(74, 88, 142, 255))
d.ellipse((42 * S, 4 * S, 76 * S, 38 * S), fill=(104, 122, 182, 255))
# the ship, from behind: wings, hull, two engines
d.polygon(p((32, 19), (47, 31), (32, 28)), fill=(120, 130, 150, 255))
d.polygon(p((32, 19), (17, 31), (32, 28)), fill=(170, 180, 198, 255))
d.polygon(p((32, 15), (37, 28), (32, 32), (27, 28)), fill=(222, 228, 238, 255))
for x in (28, 33):
    d.ellipse((x * S, 26 * S, (x + 3) * S, 29 * S), fill=(255, 96, 56, 255))
# the gun sight
d.ellipse((13 * S, 5 * S, 51 * S, 43 * S), outline=AMBER, width=int(2.4 * S))
for a in ((30.8, 1, 33.2, 11), (30.8, 37, 33.2, 47), (9, 22.8, 19, 25.2), (45, 22.8, 55, 25.2)):
    d.rectangle([v * S for v in a], fill=AMBER)
# the dashboard, with a round scanner and two lights
d.polygon(p((0, 50), (18, 45), (46, 45), (64, 50), (64, 64), (0, 64)), fill=(58, 62, 72, 255))
d.polygon(p((0, 50), (18, 45), (46, 45), (64, 50), (64, 52), (46, 47), (18, 47), (0, 52)), fill=(112, 118, 132, 255))
d.ellipse((25 * S, 48 * S, 39 * S, 62 * S), fill=(8, 40, 22, 255), outline=(96, 220, 120, 255), width=S)
d.rectangle((31 * S, 52 * S, 33 * S, 54 * S), fill=(96, 220, 120, 255))
d.rectangle((9 * S, 54 * S, 17 * S, 58 * S), fill=(222, 62, 48, 255))
d.rectangle((47 * S, 54 * S, 55 * S, 58 * S), fill=(64, 168, 240, 255))
img.paste(view, (0, 0), mask)

for size in (16, 32, 64):
    img.resize((size, size), Image.LANCZOS).save(f"metadata/icon{size}.png")
