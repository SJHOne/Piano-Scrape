"""A still picture of how the window could look. Usage: mockup.py build/art art/images/knobs.png out.png"""
import sys, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
folder, sheet, out = sys.argv[1:4]; K = 2; rnd = random.Random(1963)
im = Image.open(folder + "/board.png").convert("RGBA"); base = Image.new("RGBA", im.size, (0, 0, 0, 255)); base.alpha_composite(im)
sheet = Image.open(sheet).convert("RGBA"); knob = sheet.crop((0, 0, sheet.height, sheet.height)); GOLD = (222, 182, 104, 255); INK = (34, 28, 24, 255)
font = lambda size, f="georgia": ImageFont.truetype(f"C:/Windows/Fonts/{f}.ttf", round(size * K))
def layer(): return Image.new("RGBA", base.size, (0, 0, 0, 0))
def text(x, y, t, size=13, fill=GOLD, anchor="mm", f="georgia"):
    s = layer(); ImageDraw.Draw(s).text((x * K + 1, y * K + 2), t, font=font(size, f), fill=(0, 0, 0, 130 if fill == GOLD else 0), anchor=anchor); ImageDraw.Draw(s).text((x * K, y * K), t, font=font(size, f), fill=fill, anchor=anchor); base.alpha_composite(s)
# Strings that are sounding: the string smeared up and down.
LEFT, REACH = 96, 905; still = base.copy()
for i, much in ((4, 2.2), (5, 3.4), (6, 5), (7, 6)):
    y = 514 - 22 * i - 3; x1 = LEFT + REACH * (1.25 / 1.95) ** (i / 19); mask = Image.new("L", base.size, 0); g = ImageDraw.Draw(mask); g.rectangle((LEFT * K, (y - 5.5) * K, x1 * K - 20 * K, (y + 5.5) * K), fill=255); src = np.asarray(still, np.float32); dst = np.asarray(base, np.float32).copy()
    for px in range((LEFT + 4) * K, round((x1 - 15) * K)):
        a = much * math.sin(math.pi * (px / K - LEFT) / (x1 - LEFT)); m = max(1, round(a * K)); rows = slice(round((y - 10) * K), round((y + 10) * K)); acc = 0
        for d in range(-m, m + 1): acc = acc + src[rows.start + d:rows.stop + d, px]
        dst[rows, px] = np.maximum(acc / (2 * m + 1), dst[rows, px] * 0 + acc / (2 * m + 1))
    base = Image.fromarray(dst.astype(np.uint8), "RGBA")
# The coin over them, with its shadow.
hand = np.asarray(Image.open(folder + "/with_coin.png").convert("RGB"), np.float32); clear = np.asarray(still, np.float32)[..., :3]; now = np.asarray(base, np.float32).copy(); yy, xx = np.mgrid[0:base.height, 0:base.width] / K; t = math.radians(-8); u, v = (xx - 493.6) * math.cos(t) + (yy - 348) * math.sin(t), -(xx - 493.6) * math.sin(t) + (yy - 348) * math.cos(t)
soft = lambda q: np.asarray(Image.fromarray(q.astype(np.uint8)).filter(ImageFilter.GaussianBlur(7)), np.float32); shade = np.clip((soft(hand.mean(-1)) + 4) / (soft(clear.mean(-1)) + 4), 0, 1)[..., None]
inside = np.clip((1 - np.hypot(u / 26, v / 33.2)) * 30 + .5, 0, 1)[..., None]; now[..., :3] = now[..., :3] * shade * (1 - inside) + hand * inside; base = Image.fromarray(now.astype(np.uint8), "RGBA")
names = "A A# B C C# D D# E F F# G G# A A# B C C# D D# E".split()
for i, n in enumerate(names): text(13, 514 - 22 * i, n.replace("#", "\u266f"), 11, (46, 26, 8, 255), f="seguisym" if "#" in n else "georgiab")
text(36, 21, "Piano Scrape", 21, anchor="lm", f="georgiab"); text(204, 21, "Groan", 13, (236, 222, 190, 255), "lm"); text(405, 21, "\u25be", 13, GOLD, f="seguisym"); text(440, 21, "410 turns of copper a second", 12, anchor="lm", f="georgiai")
g = ImageDraw.Draw(base); g.rounded_rectangle((922 * K, 19 * K, 1022 * K, 24 * K), 4, fill=(226, 160, 60, 255))
# The strokes, pencilled on cards.
for k in range(9):
    w, h = (108 if k == 0 else 62), 70; x, y = (24 if k == 0 else 143 + 68 * (k - 1)), 567; c = Image.new("RGBA", ((w + 12) * K, (h + 12) * K), (0, 0, 0, 0)); g = ImageDraw.Draw(c); t = rnd.randint(-5, 5)
    paper = (236 + t, 226 + t, 200 + t, 255) if k != 1 else (250, 240, 214, 255); g.rectangle((6 * K, 6 * K, (6 + w) * K, (6 + h) * K), fill=paper)
    for q in range(3): g.line((6 * K, (32 + 14 * q) * K, (6 + w) * K, (32 + 14 * q) * K), fill=(120, 140, 170, 90), width=1)
    g.text((11 * K, 8 * K), "Last" if k == 0 else str(k), font=font(12.5, "georgiab"), fill=(150, 40, 30, 255) if k == 1 else INK); curve = {0: lambda u: .3 + .3 * (.5 - .5 * math.cos(math.pi * u)), 1: lambda u: .2 + .45 * (.5 - .5 * math.cos(math.pi * u)), 2: lambda u: .2 + .5 * (.5 - .5 * math.cos(2 * math.pi * u)), 3: lambda u: .05 + .85 * (.5 - .5 * math.cos(math.pi * u)), 4: lambda u: .5 + .35 * math.sin(9 * u) * (1 - u)}.get(k)
    if curve: g.line([((12 + (w - 12) * j / 60) * K, (6 + h - 7 - 42 * curve(j / 60)) * K) for j in range(61)], fill=(52, 50, 54, 235), width=4, joint="curve")
    if k == 1: g.rectangle((7 * K, 7 * K, (5 + w) * K, (5 + h) * K), outline=(150, 40, 30, 255), width=3)
    c = c.rotate(rnd.uniform(-1, 1), Image.BICUBIC); s = Image.new("RGBA", c.size, (0, 0, 0, 0)); s.putalpha(c.getchannel("A").point(lambda v: v * .6).filter(ImageFilter.GaussianBlur(4))); l = layer(); l.paste(s, ((x - 6) * K + 4, (y - 6) * K + 6)); l.alpha_composite(c, ((x - 6) * K, (y - 6) * K)); base.alpha_composite(l)
for x, y, t in ((764, 583, "Play again"), (764, 620, "Turn over"), (956, 620, "Save as WAV\u2026")): text(x, y, t, 13, INK)
# A luggage label to drag away.
c = Image.new("RGBA", (260 * K, 44 * K), (0, 0, 0, 0)); g = ImageDraw.Draw(c); g.polygon([(p * K, q * K) for p, q in ((22, 8), (248, 8), (248, 36), (22, 36), (10, 27), (10, 17))], fill=(206, 170, 112, 255)); g.ellipse((17 * K, 17 * K, 27 * K, 27 * K), fill=(150, 60, 40, 255)); g.ellipse((20 * K, 20 * K, 24 * K, 24 * K), fill=(30, 20, 14, 255)); g.text((136 * K, 22 * K), "Drag as WAV", font=font(13.5), fill=INK, anchor="mm")
s = Image.new("RGBA", c.size, (0, 0, 0, 0)); s.putalpha(c.getchannel("A").point(lambda v: v * .6).filter(ImageFilter.GaussianBlur(4))); base.alpha_composite(s, (826 * K + 4, 561 * K + 6)); base.alpha_composite(c.rotate(-.6, Image.BICUBIC), (826 * K, 561 * K))
for k, (t, v, value) in enumerate((("Press", .0, "0.0"), ("Edge", .0, "0.0"), ("Damping", .5, "5.0"), ("Tape speed", .5, "-12 st"), ("Vary", .15, "1.5"), ("Output", .667, "0.0 dB"))):
    x = 65 + 125 * k if k < 5 else 995; y = 710; text(x, 661, t, 13.5); w = round(27 * 2.45 * K); base.alpha_composite(knob.resize((w, w), Image.LANCZOS), (round(x * K - w / 2), round(y * K - w / 2))); g = ImageDraw.Draw(base)
    for m in range(11): a = math.radians(-140 + 28 * m); g.line([((x + r * math.sin(a)) * K, (y - r * math.cos(a)) * K) for r in (33, 37.5 if m % 5 == 0 else 36)], fill=GOLD, width=3)
    a = math.radians(-140 + 280 * v); g.line([((x + r * math.sin(a)) * K, (y - r * math.cos(a)) * K) for r in (13, 24)], fill=(240, 238, 230, 255), width=5); text(x, 768, value, 11.5, (236, 222, 190, 255))
for i, t in enumerate(("Tape", "Tone", "Echo", "Plate")): text(728 + 120 * (i % 2), 698 + 40 * (i // 2), t, 13.5, anchor="lm")
base.convert("RGB").save(out); base.convert("RGB").resize((1375, 988), Image.LANCZOS).save(folder + "/look.png")
