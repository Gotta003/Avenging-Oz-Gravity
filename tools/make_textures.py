#!/usr/bin/env python3
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = Path(sys.argv[1] if len(sys.argv) > 1 else "assets/textures")
OUT.mkdir(parents=True, exist_ok=True)
RNG = np.random.default_rng(7)
random.seed(7)


def fractal(size, beta, aniso=(1.0, 1.0), rng=RNG):
    """Tileable noise in [-1, 1]: white noise filtered by 1/f^beta (an FFT result is periodic)."""
    white = rng.standard_normal((size, size))
    spectrum = np.fft.fft2(white)
    fy = np.fft.fftfreq(size)[:, None] * aniso[0]
    fx = np.fft.fftfreq(size)[None, :] * aniso[1]
    f = np.sqrt(fx ** 2 + fy ** 2)
    f[0, 0] = 1.0
    spectrum = spectrum / f ** beta
    spectrum[0, 0] = 0
    noise = np.real(np.fft.ifft2(spectrum))
    noise -= noise.min()
    noise /= noise.max()
    return noise * 2 - 1


def to_image(rgb):
    return Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB")


def tint(base, *layers):
    """base color (r,g,b) + sum of (noise, amount) layers -> float array."""
    h, w = layers[0][0].shape
    out = np.zeros((h, w, 3)) + np.array(base, dtype=float)
    for noise, amount in layers:
        out += noise[:, :, None] * amount
    return out


def wood(size=512):
    grain = fractal(size, 1.2, aniso=(0.04, 1.0))          # long streaks along x
    fine = fractal(size, 0.6, aniso=(0.3, 1.0))
    blotch = fractal(size, 2.0)
    img = tint((62, 41, 26), (grain, 16), (fine, 6), (blotch, 7))
    plank = size // 4
    for k in range(4):
        shade = RNG.uniform(-9, 9)
        img[k * plank:(k + 1) * plank] += shade
        img[k * plank:k * plank + 2] *= 0.45      # seam
        img[(k + 1) * plank - 1:(k + 1) * plank] *= 0.6
    # a few knots
    pic = to_image(img)
    d = ImageDraw.Draw(pic)
    for _ in range(3):
        x, y = random.randrange(size), random.randrange(size)
        for r in range(14, 2, -3):
            c = 70 - r * 2
            d.ellipse((x - r * 2, y - r, x + r * 2, y + r), outline=(c, int(c * .66), int(c * .42)))
    pic.save(OUT / "table_wood.png")


def parchment(size=256):
    stains = fractal(size, 2.2)
    mid = fractal(size, 1.3)
    fine = fractal(size, 0.5)
    img = tint((238, 224, 192), (stains, 14), (mid, 7), (fine, 5))
    pic = to_image(img)
    d = ImageDraw.Draw(pic, "RGBA")
    for _ in range(160):                                   # fibers
        x, y = random.randrange(size), random.randrange(size)
        a = random.uniform(0, math.tau)
        l = random.uniform(4, 14)
        for dx in (-size, 0, size):
            for dy in (-size, 0, size):
                d.line((x + dx, y + dy, x + dx + math.cos(a) * l, y + dy + math.sin(a) * l), fill=(120, 90, 50, 26))
    pic.save(OUT / "parchment.png")


def leather(size=256, name="leather.png", base=(52, 38, 30)):
    mid = fractal(size, 1.5)
    fine = fractal(size, 0.4)
    img = tint(base, (mid, 8), (fine, 9))
    pic = to_image(img)
    d = ImageDraw.Draw(pic, "RGBA")
    for _ in range(900):                                    # pores
        x, y = random.randrange(size), random.randrange(size)
        d.point((x, y), fill=(10, 6, 4, 70))
    pic.save(OUT / name)


def frame(name, size, border, outer, gold, inner, corner_dot=True):
    """A 9-slice frame: transparent in the middle, `border` px at the edges."""
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    s = size - 1
    d.rectangle((0, 0, s, s), outline=outer, width=3)
    d.rectangle((4, 4, s - 4, s - 4), outline=gold, width=2)
    d.rectangle((8, 8, s - 8, s - 8), outline=inner, width=1)
    if corner_dot:
        for cx, cy in ((10, 10), (s - 10, 10), (10, s - 10), (s - 10, s - 10)):
            d.polygon([(cx, cy - 5), (cx + 5, cy), (cx, cy + 5), (cx - 5, cy)], fill=gold, outline=outer)
    img.save(OUT / name)


def banner(name, base, accent, emblem):
    w, h = 112, 58
    n = fractal(128, 1.4)[:h, :w] if False else None
    yy, xx = np.mgrid[0:h, 0:w]
    glow = 1 - np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2)
    glow = np.clip(glow, 0, 1)
    img = np.zeros((h, w, 3)) + np.array(base, dtype=float)
    img += glow[:, :, None] * np.array(accent, dtype=float) * 0.55
    hatch = ((xx + yy) % 6 < 1) * 10
    img += hatch[:, :, None]
    pic = to_image(img)
    d = ImageDraw.Draw(pic, "RGBA")
    cx, cy = w // 2, h // 2
    ink = (30, 16, 10, 230)
    if emblem == "sword":
        d.line((cx - 22, cy + 18, cx + 22, cy - 18), fill=ink, width=5)
        d.line((cx - 10, cy - 4, cx + 2, cy + 8), fill=ink, width=4)
        d.polygon([(cx + 22, cy - 18), (cx + 30, cy - 24), (cx + 26, cy - 12)], fill=ink)
    elif emblem == "shield":
        d.polygon([(cx - 18, cy - 20), (cx + 18, cy - 20), (cx + 18, cy + 4), (cx, cy + 22), (cx - 18, cy + 4)], fill=ink)
        d.line((cx, cy - 16, cx, cy + 16), fill=(255, 255, 255, 60), width=2)
    elif emblem == "star":
        pts = []
        for i in range(10):
            r = 22 if i % 2 == 0 else 9
            a = -math.pi / 2 + i * math.pi / 5
            pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
        d.polygon(pts, fill=ink)
    else:  # cross
        d.line((cx - 16, cy - 16, cx + 16, cy + 16), fill=ink, width=5)
        d.line((cx - 16, cy + 16, cx + 16, cy - 16), fill=ink, width=5)
    d.rectangle((0, 0, w - 1, h - 1), outline=(30, 16, 10, 255), width=2)
    pic.save(OUT / name)


def vignette(w=1280, h=720):
    yy, xx = np.mgrid[0:h, 0:w]
    r = np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2)
    alpha = np.clip((r - 0.55) / 0.75, 0, 1) ** 1.6 * 200
    img = np.zeros((h, w, 4), dtype=np.uint8)
    img[:, :, 3] = alpha.astype(np.uint8)
    Image.fromarray(img, "RGBA").save(OUT / "vignette.png")


wood()
parchment()
leather()
leather(name="leather_dark.png", base=(34, 26, 22))
frame("card_frame.png", 96, 14, (58, 36, 16, 255), (176, 141, 60, 255), (90, 62, 30, 200))
frame("panel_frame.png", 96, 14, (24, 16, 10, 255), (201, 162, 75, 255), (120, 90, 40, 220))
frame("button_frame.png", 64, 12, (24, 16, 10, 255), (201, 162, 75, 255), (120, 90, 40, 220), corner_dot=False)
banner("art_attack.png", (96, 40, 36), (210, 110, 70), "sword")
banner("art_skill.png", (40, 62, 92), (110, 160, 210), "shield")
banner("art_power.png", (72, 48, 96), (170, 120, 210), "star")
banner("art_status.png", (62, 62, 62), (140, 140, 140), "cross")
vignette()
print("textures written to", OUT)