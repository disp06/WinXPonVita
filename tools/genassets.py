#!/usr/bin/env python3
"""Generate the LiveArea assets (assets/sce_sys/...) for the VPK: an XP-ish
icon and backgrounds drawn with PIL - nothing copied from Windows."""
from PIL import Image, ImageDraw, ImageFont
import os

ROOT = os.path.join(os.path.dirname(__file__), "..")
ASSETS = os.path.join(ROOT, "assets", "sce_sys")

BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
BOOK = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"

def vgrad(d, box, top, bottom):
    w = box[2] - box[0]
    h = box[3] - box[1]
    for j in range(h):
        t = j / max(1, h - 1)
        c = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        d.line([(box[0], box[1] + j), (box[0] + w, box[1] + j)], fill=c)

def hill(d, size, base, amp, color):
    w, h = size
    pts = []
    for x in range(0, w + 8, 8):
        import math
        y = base - amp * math.sin(x / w * math.pi * 1.15 + 0.6)
        pts.append((x, y))
    d.polygon(pts + [(w, h), (0, h)], fill=color)

def window_logo(d, x, y, scale=1.0):
    w, h = int(84 * scale), int(64 * scale)
    d.rounded_rectangle([x, y, x + w, y + h], radius=int(6 * scale), fill=(240, 244, 248))
    d.rounded_rectangle([x, y, x + w, y + int(14 * scale)], radius=int(6 * scale), fill=(41, 92, 168))
    d.rounded_rectangle([x, y, x + w, y + int(10 * scale)], radius=int(6 * scale), fill=(70, 130, 200))
    for i, c in enumerate([(255, 96, 48), (240, 192, 32), (64, 160, 64), (64, 128, 224)]):
        cx = x + int(12 * scale) + i * int(17 * scale)
        cy = y + int(30 * scale)
        s = int(11 * scale)
        d.rectangle([cx, cy, cx + s, cy + s], fill=c)

def text_c(d, img, cx, cy, s, font, fill, anchor="mm"):
    d.text((cx, cy), s, font=font, fill=fill, anchor=anchor)

def main():
    os.makedirs(os.path.join(ASSETS, "livearea", "contents"), exist_ok=True)

    # icon0.png - 256x256
    img = Image.new("RGB", (256, 256), (24, 40, 72))
    d = ImageDraw.Draw(img)
    vgrad(d, (0, 0, 256, 256), (110, 160, 215), (180, 210, 240))
    hill(d, (256, 256), 180, 40, (52, 118, 60))
    hill(d, (256, 256), 210, 34, (76, 150, 84))
    window_logo(d, 86, 60, 1.0)
    text_c(d, img, 128, 172, "WinXP", ImageFont.truetype(BOLD, 34), (255, 255, 255))
    text_c(d, img, 128, 206, "Recomp", ImageFont.truetype(BOLD, 26), (200, 220, 245))
    d.text((128, 240), "PS VITA", font=ImageFont.truetype(BOLD, 15), fill=(255, 255, 255), anchor="mm")
    img.save(os.path.join(ASSETS, "icon0.png"))

    # livearea bg - 840x500
    img = Image.new("RGB", (840, 500), (18, 32, 60))
    d = ImageDraw.Draw(img)
    vgrad(d, (0, 0, 840, 500), (96, 148, 205), (186, 214, 240))
    hill(d, (840, 500), 340, 70, (50, 112, 58))
    hill(d, (840, 500), 400, 60, (74, 146, 82))
    window_logo(d, 378, 96, 1.0)
    text_c(d, img, 420, 220, "WinXP Recomp", ImageFont.truetype(BOLD, 44), (255, 255, 255))
    text_c(d, img, 420, 268, "Windows XP userland, statically recompiled",
           ImageFont.truetype(BOOK, 22), (222, 234, 248))
    text_c(d, img, 420, 300, "PS Vita shell", ImageFont.truetype(BOLD, 24), (255, 214, 92))
    img.save(os.path.join(ASSETS, "livearea", "contents", "bg.png"))

    # startup splash - 840x500
    img = Image.new("RGB", (840, 500), (12, 20, 40))
    d = ImageDraw.Draw(img)
    vgrad(d, (0, 0, 840, 500), (16, 28, 54), (10, 16, 32))
    window_logo(d, 378, 170, 1.0)
    text_c(d, img, 420, 290, "WinXP Recomp", ImageFont.truetype(BOLD, 44), (255, 255, 255))
    text_c(d, img, 420, 340, "starting the shell...", ImageFont.truetype(BOOK, 22), (170, 190, 215))
    img.save(os.path.join(ASSETS, "livearea", "contents", "startup.png"))

    with open(os.path.join(ASSETS, "livearea", "contents", "template.xml"), "w") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n'
                '<livearea style="a1" format-ver="01.00" content-revision="1">\n'
                '\t<livearea-background>\n'
                '\t\t<image>bg.png</image>\n'
                '\t</livearea-background>\n'
                '</livearea>\n')
    print("assets written to", ASSETS)

if __name__ == "__main__":
    main()
