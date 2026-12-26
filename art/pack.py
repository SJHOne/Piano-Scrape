"""Gathers the rendered pieces into art/images, which is built into the plugin. Usage: pack.py rendered_folder"""
import sys, os
from PIL import Image, ImageFilter
src = sys.argv[1]; dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), "images"); os.makedirs(dst, exist_ok=True)
def load(n): i = Image.open(os.path.join(src, n + ".png")).convert("RGBA"); b = Image.new("RGBA", i.size, (0, 0, 0, 255)); b.alpha_composite(i); return b.convert("RGB")
load("board").save(os.path.join(dst, "board.jpg"), quality=91)            # twice the size of the window as designed
load("off").crop((690 * 2, 680 * 2, 842 * 2, 760 * 2)).save(os.path.join(dst, "off.jpg"), quality=93)
coin = Image.open(os.path.join(src, "coin.png")).convert("RGBA"); coin.save(os.path.join(dst, "coin.png"))
shadow = Image.new("RGBA", coin.size, (0, 0, 0, 0)); shadow.putalpha(coin.getchannel("A").filter(ImageFilter.GaussianBlur(12))); shadow.resize((100, 100), Image.LANCZOS).save(os.path.join(dst, "shadow.png"))
