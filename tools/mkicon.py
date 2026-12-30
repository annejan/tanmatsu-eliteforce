#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
"""Draws the app's icons: a dark cube with green light in its seams, in front of stars, and an orange beam that hits it.
Drawn from nothing: no game artwork and no emblem of the series.

    tools/mkicon.py            # writes metadata/icon16.png, icon32.png, icon64.png
"""
import os

from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "metadata")
BIG = 512  # drawn large, then scaled down
BACK, STAR = (8, 10, 26), (170, 180, 220)
TOP, LEFT, RIGHT, SEAM = (52, 74, 66), (34, 50, 46), (20, 30, 30), (90, 240, 130)
BEAM, HOT = (255, 140, 30), (255, 235, 170)
STARS = [(56, 72), (424, 56), (480, 200), (40, 232), (456, 440), (200, 40)]


def draw(size):
    im = Image.new("RGB", (BIG, BIG), BACK)
    d = ImageDraw.Draw(im)
    one = BIG // size  # a pixel of the small picture
    for x, y in STARS[: 3 if size == 16 else 6]:
        x, y = x // one * one, y // one * one
        d.rectangle([x, y, x + one - 1, y + one - 1], fill=STAR)
    x, y, w, h = 288, 256, 192, 104  # the middle, half the width, height of a slanted edge
    up, down = (x, y - 2 * h), (x, y + 2 * h)
    lt, rt, lb, rb = (x - w, y - h), (x + w, y - h), (x - w, y + h), (x + w, y + h)
    d.polygon([up, rt, (x, y), lt], fill=TOP)
    d.polygon([lt, (x, y), down, lb], fill=LEFT)
    d.polygon([rt, (x, y), down, rb], fill=RIGHT)
    n, width = {16: (1, 36), 32: (2, 18), 64: (3, 10)}[size]

    def mix(a, b, t):
        return a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
    for a, b, c, e in ((lt, (x, y), lb, down), ((x, y), rt, down, rb), (lt, (x, y), up, rt)):  # each side as a grid
        for i in range(n + 1):
            d.line([mix(a, b, i / n), mix(c, e, i / n)], fill=SEAM, width=width)
            d.line([mix(a, c, i / n), mix(b, e, i / n)], fill=SEAM, width=width)
    hit = (x - w // 2, y + h // 2)
    d.line([(-20, BIG + 20), hit], fill=BEAM, width=max(44, 2 * one))
    d.line([(-20, BIG + 20), hit], fill=HOT, width=max(14, one // 2))
    r = 52
    d.ellipse([hit[0] - r, hit[1] - r, hit[0] + r, hit[1] + r], fill=HOT, outline=BEAM, width=16)
    return im.resize((size, size), Image.BOX)


for size in (16, 32, 64):
    draw(size).save(os.path.join(OUT, "icon%d.png" % size), optimize=True)
