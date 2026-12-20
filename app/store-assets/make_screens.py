"""Play Store / website screenshots: phone captures (screens/raw, taken from the app with
demo/demo_receiver.py) framed on Jenix navy with a caption, 1080x1920 (Play limit 2:1)."""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
RAW = os.path.join(HERE, "screens", "raw")
OUT = os.path.join(HERE, "screens", "play")
SHOTS = [
    ("restaurant-1-calls", "Every call on your phone", "the moment a button is pressed"),
    ("hospital-1-calls", "Hospital mode", "nurse call from every bed"),
    ("hotel-1-calls", "Hotel mode", "room service, laundry, housekeeping"),
    ("office-1-calls", "Office mode", "call the peon for tea, water, cleaning"),
    ("05-used-for", "One system, four modes", "hospital · hotel · restaurant · office"),
    ("restaurant-4-attend", "Attend in one tap", "or hold the button at the table"),
    ("hotel-3-history", "Response time for every call", "who attended and how fast"),
    ("restaurant-2-buttons", "Add call buttons in seconds", "4-button table bells too"),
]
F = lambda size, bold: ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf", size)
os.makedirs(OUT, exist_ok=True)
for i, (name, title, sub) in enumerate(SHOTS, start=1):
    W, H = 1080, 1920
    img = Image.new("RGB", (W, H))
    d = ImageDraw.Draw(img)
    for y in range(H):
        d.line([(0, y), (W, y)], fill=(22, 35 + y * 25 // H, 63 + y * 45 // H))
    d.text((W // 2, 120), title, font=F(70, True), fill="white", anchor="mm")
    d.text((W // 2, 205), sub, font=F(40, False), fill=(200, 210, 228), anchor="mm")
    shot = Image.open(os.path.join(RAW, name + ".png")).convert("RGB")
    sh = 1560
    sw = int(shot.width * sh / shot.height)
    shot = shot.resize((sw, sh), Image.LANCZOS)
    x, y = (W - sw) // 2, 300
    mask = Image.new("L", (sw, sh), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, sw, sh], radius=44, fill=255)
    shadow = Image.new("L", (W, H), 0)
    ImageDraw.Draw(shadow).rounded_rectangle([x, y + 18, x + sw, y + sh + 18], radius=44, fill=140)
    shadow = shadow.filter(ImageFilter.GaussianBlur(28))
    img.paste((8, 14, 30), (0, 0), shadow)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([x - 10, y - 10, x + sw + 10, y + sh + 10], radius=52, fill=(12, 18, 34))
    img.paste(shot, (x, y), mask)
    img.save(os.path.join(OUT, f"{i:02d}-{name}.png"))
print("written", len(SHOTS))
