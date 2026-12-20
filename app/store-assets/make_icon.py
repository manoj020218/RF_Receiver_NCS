"""Jenix SmartCall app icon: white service bell with an amber knob and signal waves on
Jenix navy (neutral for hospital, hotel, restaurant and office). Writes the Android
launcher icons (adaptive + legacy + round), the splash screens and a 512 px store icon.
Run: python make_icon.py  (from this folder)."""
import math, os
from PIL import Image, ImageDraw

NAVY = (22, 35, 63, 255)
WHITE = (255, 255, 255, 255)
RED = (235, 87, 87, 255)
ACCENT = (245, 166, 35, 255)   # amber: neutral, not medical
WAVE = (255, 255, 255, 120)
WAVE2 = (255, 255, 255, 200)
S = 4  # supersampling
RES = os.path.join(os.path.dirname(__file__), "..", "android", "app", "src", "main", "res")


def glyph(size):
    """Neutral service bell (desk call bell) with signal waves: one symbol for nurse,
    waiter or peon calls. Transparent canvas of `size` px."""
    n = size * S
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    cx = n / 2
    base_y = n * 0.70
    r = n * 0.25                       # dome radius
    # dome: upper half of a circle sitting on the base
    d.pieslice([cx - r, base_y - r, cx + r, base_y + r], 180, 360, fill=WHITE)
    # highlight on the dome
    hr = r * 0.62
    d.arc([cx - hr, base_y - hr, cx + hr, base_y + hr], 200, 245, fill=(22, 35, 63, 60), width=int(n * 0.022))
    # base plate
    bw, bh = r * 1.36, n * 0.055
    d.rounded_rectangle([cx - bw, base_y + n * 0.012, cx + bw, base_y + n * 0.012 + bh], radius=bh / 2, fill=WHITE)
    # press knob on top (amber accent) and its stem
    sw = n * 0.035
    d.rectangle([cx - sw / 2, base_y - r - n * 0.06, cx + sw / 2, base_y - r + n * 0.01], fill=WHITE)
    kr = n * 0.052
    ky = base_y - r - n * 0.075
    d.ellipse([cx - kr, ky - kr, cx + kr, ky + kr], fill=ACCENT)
    # signal waves left and right of the knob
    for rr, col in ((n * 0.15, WAVE2), (n * 0.22, WAVE)):
        w = int(n * 0.03)
        box = [cx - rr, ky - rr, cx + rr, ky + rr]
        d.arc(box, -50, 20, fill=col, width=w)
        d.arc(box, 160, 230, fill=col, width=w)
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

# Android 12+ system splash icon (drawable-xxxhdpi/splash_icon.png): symbol inside the
# 2/3 circle the system shows, on transparent so the navy splash background shows through.
icon_path = os.path.join(RES, "drawable-xxxhdpi", "splash_icon.png")
w = Image.open(icon_path).size[0] if os.path.exists(icon_path) else 1152
sp = Image.new("RGBA", (w, w), (0, 0, 0, 0))
g = glyph(int(w * 0.50))
sp.alpha_composite(g, ((w - g.size[0]) // 2, (w - g.size[1]) // 2))
sp.save(icon_path)

here = os.path.dirname(os.path.abspath(__file__))
compose(512, "full", 0.80).convert("RGB").save(os.path.join(here, "icon-512.png"))
compose(1024, "square", 0.86).save(os.path.join(here, "icon-preview-1024.png"))
print("icons written")
