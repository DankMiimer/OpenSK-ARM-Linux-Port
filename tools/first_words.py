#!/usr/bin/env python3
"""The words of the picture at a new installation's first start (gles/kes_first.h): python3 tools/first_words.py > gles/kes_first.h
Drawn here with DejaVu Sans, so that the program needs no font for it. Sixteen steps of brightness."""
import sys
from PIL import Image, ImageDraw, ImageFont
font = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed.ttf"
WORDS = [("Getting the graphics ready for this handheld", 26), ("Only the first time: it takes one to four minutes", 18), *[(c, 22) for c in "0123456789%"]]
print("/* made by tools/first_words.py: width, height, then the brightness of each pixel, 'a' to 'p'; a number before one: so many of it */")
print("static const struct { short w, h; const char *px; } k_words[] = {")
for text, size in WORDS:
    f = ImageFont.truetype(font, size)
    up, down = f.getmetrics()
    w = int(f.getlength(text) + 1)
    im = Image.new("L", (w, up + down))
    ImageDraw.Draw(im).text((0, 0), text, 255, font=f)
    px = [v >> 4 for v in im.tobytes()]
    out, i = "", 0
    while i < len(px):
        n = 1
        while i + n < len(px) and px[i + n] == px[i]: n += 1
        out += (str(n) if n > 1 else "") + "abcdefghijklmnop"[px[i]]
        i += n
    print("    {%d, %d, /* %s */" % (w, up + down, text))
    for k in range(0, len(out), 150): print('     "%s"' % out[k:k + 150])
    print("    },")
print("};")
