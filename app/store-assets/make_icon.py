"""Jenix Nurse Call app icon: white patient call handset with a red cross button and
signal waves on Jenix navy (same family as the School Bell icon). Writes the Android
launcher icons (adaptive + legacy + round), the splash screens and a 512 px store icon.
Run: python make_icon.py  (from this folder)."""
import math, os
from PIL import Image, ImageDraw

NAVY = (22, 35, 63, 255)
WHITE = (255, 255, 255, 255)
RED = (235, 87, 87, 255)
WAVE = (255, 255, 255, 120)
WAVE2 = (255, 255, 255, 200)
S = 4  # supersampling
RES = os.path.join(os.path.dirname(__file__), "..", "android", "app", "src", "main", "res")


def glyph(size):
    """The symbol on a transparent canvas of `size` px, drawn to fill it."""
    n = size * S
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    cx = n / 2
    # handset body
    bw, bh = n * 0.34, n * 0.62
    top = n * 0.20
    body = [cx - bw / 2, top, cx + bw / 2, top + bh]
    d.rounded_rectangle(body, radius=bw * 0.48, fill=WHITE)
    # cord stub at the bottom
    cw = n * 0.05
    d.rounded_rectangle([cx - cw / 2, top + bh - n * 0.02, cx + cw / 2, top + bh + n * 0.10], radius=cw / 2, fill=WHITE)
    # red call button
    br = bw * 0.36
    by = top + bh * 0.36
    d.ellipse([cx - br, by - br, cx + br, by + br], fill=RED)
    # white cross on the button
    arm, th = br * 0.62, br * 0.26
    d.rounded_rectangle([cx - arm, by - th, cx + arm, by + th], radius=th * 0.35, fill=WHITE)
    d.rounded_rectangle([cx - th, by - arm, cx + th, by + arm], radius=th * 0.35, fill=WHITE)
    # speaker slots under the button
    for i in range(3):
        y = top + bh * (0.66 + i * 0.075)
        d.rounded_rectangle([cx - bw * 0.22, y, cx + bw * 0.22, y + n * 0.016], radius=n * 0.008, fill=(22, 35, 63, 70))
    # signal waves left and right of the button
    for k, (r, col) in enumerate(((bw * 0.78, WAVE2), (bw * 1.02, WAVE))):
        w = int(n * 0.034)
        box = [cx - r, by - r, cx + r, by + r]
        d.arc(box, 180 + 35 + 0, 180 + 35 + 0 + 0.001, fill=col)  # no-op keeps API symmetric
        d.arc(box, -40, 40, fill=col, width=w)
        d.arc(box, 140, 220, fill=col, width=w)
    return im.resize((size, size), Image.LANCZOS)


def background(size, shape):
    n = size * S
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if shape == "round":
        d.ellipse([0, 0, n - 1, n - 1], fill=NAVY)
    elif shape == "square":
        d.rounded_rectangle([0, 0, n - 1, n - 1], radius=n * 0.22, fill=NAVY)
    else:
        d.rectangle([0, 0, n, n], fill=NAVY)
    return im.resize((size, size), Image.LANCZOS)


def compose(size, shape, glyph_frac):
    bg = background(size, shape)
    g = glyph(int(size * glyph_frac))
    off = (size - g.size[0]) // 2
    bg.alpha_composite(g, (off, off))
    return bg


DENS = {"mdpi": 1, "hdpi": 1.5, "xhdpi": 2, "xxhdpi": 3, "xxxhdpi": 4}
for name, k in DENS.items():
    folder = os.path.join(RES, f"mipmap-{name}")
    legacy = int(48 * k)
    compose(legacy, "square", 0.86).save(os.path.join(folder, "ic_launcher.png"))
    compose(legacy, "round", 0.86).save(os.path.join(folder, "ic_launcher_round.png"))
    # adaptive foreground: 108 dp canvas, symbol inside the 66 dp safe zone
    fg_size = int(108 * k)
    fg = Image.new("RGBA", (fg_size, fg_size), (0, 0, 0, 0))
    g = glyph(int(fg_size * 0.72))
    off = (fg_size - g.size[0]) // 2
    fg.alpha_composite(g, (off, off))
    fg.save(os.path.join(folder, "ic_launcher_foreground.png"))

# splash screens: navy with the symbol centred, about a quarter of the short side
for folder in sorted(os.listdir(RES)):
    path = os.path.join(RES, folder, "splash.png")
    if not os.path.exists(path):
        continue
    w, h = Image.open(path).size
    im = Image.new("RGBA", (w, h), NAVY)
    g = glyph(int(min(w, h) * 0.30))
    im.alpha_composite(g, ((w - g.size[0]) // 2, (h - g.size[1]) // 2))
    im.convert("RGB").save(path)

here = os.path.dirname(os.path.abspath(__file__))
compose(512, "full", 0.80).convert("RGB").save(os.path.join(here, "icon-512.png"))
compose(1024, "square", 0.86).save(os.path.join(here, "icon-preview-1024.png"))
print("icons written")
