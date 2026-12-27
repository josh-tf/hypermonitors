#!/usr/bin/env python3
"""Draws the Handheld Monitor's stickers into assets/handheld/decal_*.png, for make-handheld.py. Needs Pillow:
../.toolchains/py/bin/python scripts/make-handheld-decals.py"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FONT = str(ROOT.parent / "teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf")
CREAM, INK, YELLOW, WHITE = (222, 214, 190, 255), (24, 24, 26, 255), (240, 178, 20, 255), (205, 208, 212, 255)


def sheet(width, height, back=(0, 0, 0, 0)):
    image = Image.new("RGBA", (width, height), back)
    return image, ImageDraw.Draw(image)


def words(draw, at, text, size, fill, anchor="lm"):
    draw.text(at, text, font=ImageFont.truetype(FONT, size), fill=fill, anchor=anchor)


def save(image, name):
    image.save(ROOT / "assets/handheld" / ("decal_%s.png" % name))


image, d = sheet(1024, 80)
words(d, (512, 38), "H Y P E R M O N I T O R S", 58, WHITE, "mm")
save(image, "brand")

image, d = sheet(1000, 100, YELLOW)
for x in range(-100, 1100, 100):
    d.polygon([(x, 100), (x + 50, 100), (x + 110, 0), (x + 60, 0)], fill=INK)
save(image, "hazard")

# The type plate on the back.
image, d = sheet(1000, 460)
d.rounded_rectangle((4, 4, 995, 455), 26, fill=CREAM)
d.rounded_rectangle((18, 18, 981, 441), 18, outline=INK, width=6)
d.rectangle((18, 18, 981, 118), fill=INK)
words(d, (48, 66), "HANDHELD MONITOR", 62, CREAM)
words(d, (950, 66), "HM-1", 62, YELLOW, "rm")
for i, (a, b) in enumerate((("RANGE", "ANYWHERE"), ("CHANNELS", "24"), ("SERIAL", "0300-7877"))):
    words(d, (48, 168 + i * 66), a, 38, INK)
    words(d, (330, 168 + i * 66), b, 38, INK)
words(d, (48, 392), "DO NOT DROP INTO MACHINERY", 34, INK)
x = 640
for w in (6, 3, 9, 3, 6, 12, 3, 6, 3, 9, 6, 3, 12, 3, 6, 9, 3, 6):  # a bar code
    d.rectangle((x, 146, x + w, 330), fill=INK)
    x += w + 9
save(image, "plate")

# By the keys.
image, d = sheet(500, 400)
words(d, (250, 120), "HM-1", 190, WHITE, "mm")
d.rectangle((20, 232, 480, 248), fill=YELLOW)
words(d, (250, 312), "24 CHANNEL", 80, WHITE, "mm")
save(image, "keys")

image, d = sheet(400, 360)
d.polygon([(200, 8), (392, 350), (8, 350)], fill=INK)
d.polygon([(200, 48), (358, 330), (42, 330)], fill=YELLOW)
d.line([(110, 250), (165, 250), (190, 170), (222, 300), (244, 230), (290, 230)], fill=INK, width=17, joint="curve")
save(image, "warning")

# What its display shows in renders and on the icon, as UHypermonitorsDisplay::HandheldFace draws it. Never in the mod itself.
KEYS = "LMB: scan   R: pin   RMB: dashboard"
GREEN, AMBER, RED = (70, 220, 90, 255), (250, 149, 40, 255), (255, 70, 50, 255)
WIRE = ("Wire, line 2", "270 /min", .9, GREEN)
REST = [("Iron Ingots", "1,140 /min", .95, GREEN), ("Main grid", "1,820 MW", .7, GREEN), ("Fuel line", "480 m\u00b3/min", .8, AMBER), ("Water tower", "310 / 400 m\u00b3", .78, AMBER)]
for file, alarm, rows in (("screen", True, [("Wire, line 2", "86 /min", .11, RED)] + REST), ("screen_calm", False, REST[:2] + [WIRE] + REST[2:])):
    image, d = sheet(900, 600, (20, 21, 24, 255))
    d.rectangle((0, 0, 900, 58), fill=(43, 46, 51, 255))
    d.rectangle((0, 58, 900, 62), fill=(200, 45, 30, 255) if alarm else (232, 150, 60, 255))
    words(d, (18, 28), "Pinned", 34, WHITE)
    if alarm:
        d.rectangle((560, 9, 770, 49), fill=(200, 45, 30, 255))
        words(d, (665, 28), "1 in alarm", 28, (255, 255, 255, 255), "mm")
    words(d, (882, 28), "1/2", 30, WHITE, "rm")
    for i, (name, value, share, colour) in enumerate(rows):
        y = 68 + i * 98
        d.rectangle((8, y, 892, y + 92), fill=(122, 30, 21, 255) if colour == RED else (35, 38, 42, 255) if i % 2 else (23, 25, 28, 255))
        d.rectangle((8, y, 16, y + 92), fill=colour)
        words(d, (34, y + 38), name, 36, WHITE)
        words(d, (876, y + 38), value, 40, (255, 255, 255, 255), "rm")
        d.rectangle((34, y + 72, 876, y + 83), fill=(60, 62, 66, 255))
        d.rectangle((34, y + 72, 34 + 842 * share, y + 83), fill=colour)
    words(d, (18, 577), KEYS, 25, (150, 152, 156, 255))
    save(image, file)

# A scan of a container, as ScanFace draws it.
image, d = sheet(900, 600, (20, 21, 24, 255))
d.rectangle((0, 0, 900, 58), fill=(43, 46, 51, 255))
d.rectangle((0, 58, 900, 62), fill=GREEN)
words(d, (18, 28), "Scan: Storage Container", 34, WHITE)
d.rectangle((762, 9, 882, 49), fill=(170, 96, 26, 255))
words(d, (822, 28), "Pinned", 28, (255, 255, 255, 255), "mm")
words(d, (34, 112), "Iron Plate", 44, WHITE)
words(d, (450, 238), "3,120 / 4,800", 104, (255, 255, 255, 255), "mm")
d.rectangle((34, 340, 866, 366), fill=(60, 62, 66, 255))
d.rectangle((34, 340, 34 + 832 * .65, 366), fill=GREEN)
for y, name, value in ((444, "Percent full", "65%"), (504, "Net change", "+120 /min")):
    words(d, (34, y), name, 34, (150, 152, 156, 255))
    words(d, (866, y), value, 36, (255, 255, 255, 255), "rm")
words(d, (18, 577), KEYS, 25, (150, 152, 156, 255))
save(image, "screen_scan")
