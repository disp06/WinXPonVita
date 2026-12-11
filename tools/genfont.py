#!/usr/bin/env python3
"""Generate src/font8x8.h: an 8x8 monospace pixel font for the shell UI.

Rasterises DejaVu Sans Mono at 16 px, downsamples to 8x8 and thresholds -
good enough for panel labels at the Vita's 960x544, and committed to the
repo so builds need no font dependency.
"""
from PIL import Image, ImageDraw, ImageFont
import sys

FONT_CANDIDATES = [
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/dejavu/DejaVuSansMono.ttf",
]

def main(out_path: str) -> None:
    path = next(p for p in FONT_CANDIDATES if __import__("os").path.exists(p))
    font = ImageFont.truetype(path, 16)
    glyphs = []
    for code in range(32, 127):
        img = Image.new("L", (16, 16), 0)
        d = ImageDraw.Draw(img)
        d.text((2, 0), chr(code), font=font, fill=255)
        small = img.resize((8, 8), Image.BILINEAR)
        rows = []
        for y in range(8):
            v = 0
            for x in range(8):
                if small.getpixel((x, y)) > 110:
                    v |= 1 << (7 - x)
            rows.append(v)
        glyphs.append(rows)

    with open(out_path, "w") as f:
        f.write("/*\n")
        f.write(" * font8x8: 8x8 monospace pixel font, ASCII 32..126, MSB left.\n")
        f.write(" * Generated from DejaVu Sans Mono by tools/genfont.py - do not edit.\n")
        f.write(" */\n")
        f.write("#ifndef WV_FONT8X8_H\n#define WV_FONT8X8_H\n\n")
        f.write("const unsigned char wv_font8x8[95][8] = {\n")
        for rows in glyphs:
            f.write("    {" + ", ".join(f"0x{v:02X}" for v in rows) + "},\n")
        f.write("};\n\n#endif /* WV_FONT8X8_H */\n")
    print(f"wrote {out_path} ({len(glyphs)} glyphs)")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "src/font8x8.h")
