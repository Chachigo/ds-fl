#!/usr/bin/env python3
import os
from PIL import Image, ImageDraw, ImageFont

INTER = "/usr/share/fonts/opentype/inter/"
FONTS = [
    ("small", "Inter-Medium.otf", 9),
    ("body", "Inter-Medium.otf", 10),
    ("title", "Inter-SemiBold.otf", 13),
]
CHARS = [chr(c) for c in range(32, 127)]
OUT = os.path.join(os.path.dirname(__file__), "..", "source", "font_data.h")


def render(path, size):
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    glyphs, blob = [], bytearray()
    for ch in CHARS:
        adv = round(f.getlength(ch))
        bbox = f.getbbox(ch)
        if ch == " " or bbox[2] <= bbox[0]:
            glyphs.append((adv, 0, 0, 0, 0, len(blob)))
            continue
        x0, y0, x1, y1 = bbox
        w, h = x1 - x0, y1 - y0
        img = Image.new("L", (w, h), 0)
        ImageDraw.Draw(img).text((-x0, -y0), ch, font=f, fill=255)
        off = len(blob)
        px = list(img.getdata())
        nib = [min(15, (p + 8) // 17) for p in px]
        for i in range(0, len(nib), 2):
            a = nib[i]
            b = nib[i + 1] if i + 1 < len(nib) else 0
            blob.append(a | (b << 4))
        glyphs.append((adv, x0, y0, w, h, off))
    return asc, asc + desc, glyphs, blob


def main():
    out = [
           "#ifndef DSFL_FONT_DATA_H", "#define DSFL_FONT_DATA_H", "#include <stdint.h>", "",
           "typedef struct { uint8_t adv; int8_t x, y; uint8_t w, h; uint16_t off; } FGlyph;",
           "typedef struct { uint8_t ascent, height; const FGlyph *g; const uint8_t *bits; } FFont;", ""]
    for name, file, size in FONTS:
        asc, height, glyphs, blob = render(INTER + file, size)
        out.append(f"static const uint8_t k_{name}_bits[{max(1, len(blob))}] = {{")
        for i in range(0, len(blob), 24):
            out.append("    " + ",".join(str(b) for b in blob[i:i + 24]) + ",")
        if not blob:
            out.append("    0,")
        out.append("};")
        out.append(f"static const FGlyph k_{name}_glyphs[{len(glyphs)}] = {{")
        for (adv, x, y, w, h, off) in glyphs:
            out.append(f"    {{{adv},{x},{y},{w},{h},{off}}},")
        out.append("};")
        out.append(f"static const FFont FONT_{name.upper()} = {{ {asc}, {height}, k_{name}_glyphs, k_{name}_bits }};")
        out.append("")
        print(f"{name}: {size}px ascent {asc} height {height} bitmap {len(blob)} bytes")
    out.append("#endif")
    open(OUT, "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
