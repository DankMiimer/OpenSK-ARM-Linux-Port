#!/usr/bin/env python3
"""The letters of the pictures before the game (gles/kes_letters.h): python3 tools/letters.py > gles/kes_letters.h
Drawn here with DejaVu Sans, so that the program needs no font for them. Sixteen steps of brightness."""
import sys
from PIL import Image, ImageDraw, ImageFont
font = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed.ttf"
SIZES = (28, 20, 17)
print("/* made by tools/letters.py: ' ' to '~' in three sizes. Each: how far to the next in 64ths of a pixel, where the picture is from the line's")
print(" * top left corner, its width and height, then the brightness of each pixel, 'a' to 'p'; a number before one: so many of it */")
print("static const short k_line[%d] = {%s}; /* from one line to the next */" % (len(SIZES), ", ".join(str(round(s * 1.3)) for s in SIZES)))
print("static const struct { short on; signed char x, y; unsigned char w, h; const char *px; } k_letters[%d][95] = {" % len(SIZES))
for size in SIZES:
    f = ImageFont.truetype(font, size)
    print("    {")
    for c in map(chr, range(32, 127)):
        im = Image.new("L", (size * 2, size * 2))
        ImageDraw.Draw(im).text((8, 0), c, 255, font=f)
        x0, y0, x1, y1 = im.getbbox() or (8, 0, 8, 0)
        px = [v >> 4 for v in im.crop((x0, y0, x1, y1)).tobytes()]
        out, i = "", 0
        while i < len(px):
            n = 1
            while i + n < len(px) and px[i + n] == px[i]: n += 1
            out += (str(n) if n > 1 else "") + "abcdefghijklmnop"[px[i]]
            i += n
        print('        {%d, %d, %d, %d, %d, "%s"},' % (round(f.getlength(c) * 64), x0 - 8, y0, x1 - x0, y1 - y0, out))
    print("    },")
print("};")