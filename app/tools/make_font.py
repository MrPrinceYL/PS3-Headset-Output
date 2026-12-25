"""source/font.dat from ../art/W95FA.ttf (its licence: W95FA-OFL.txt):
python make_font.py

Three sizes, each: u16 line height, 95 x {u16 advance, u32 offset of the 8-bit
alpha bitmap, advance x height}, bitmaps. Big-endian, offsets from the file's
start. Then the button icons: u16 width, height, for each icon its plate and
its symbol as alpha bitmaps. Needs Pillow."""
import os
import struct

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
TTF = os.path.join(HERE, '..', 'art', 'W95FA.ttf')

out = b''
for size in (36, 48, 24):                # its pixels are 3, 4 and 2 of ours
    font = ImageFont.truetype(TTF, size)
    asc, desc = font.getmetrics()
    h = asc + desc
    base = len(out) + 2 + 95 * 6
    tab, bits = b'', b''
    for c in range(32, 127):
        w = round(font.getlength(chr(c)))
        im = Image.new('L', (w, h))
        ImageDraw.Draw(im).text((0, 0), chr(c), font=font, fill=255)
        tab += struct.pack('>HI', w, base + len(bits))
        bits += im.tobytes()
    out += struct.pack('>H', h) + tab + bits
    out += b'\0' * (-len(out) % 4)
    print('size %d: next at %d' % (size, len(out)))

# the icons, drawn four times as large: cross, square, triangle, circle,
# left/right, L1, R1, L2, R2 (the numbers of the ICON_ strings in ui.c)
W, H, Z = 34, 33, 4


def icon(n):
    plate, sign = Image.new('L', (W * Z, H * Z)), Image.new('L', (W * Z, H * Z))
    p, s = ImageDraw.Draw(plate), ImageDraw.Draw(sign)
    if n < 5:
        p.ellipse((8, 8, 128, 128), fill=255)
    else:
        p.rounded_rectangle((2, 24, 134, 112), 24, fill=255)
    if n == 0:
        s.line((44, 44, 92, 92), fill=255, width=11)
        s.line((92, 44, 44, 92), fill=255, width=11)
    elif n == 1:
        s.rectangle((42, 42, 94, 94), outline=255, width=10)
    elif n == 2:
        s.polygon((68, 30, 105, 94, 31, 94), fill=255)
        s.polygon((68, 51, 87, 84, 49, 84), fill=0)
    elif n == 3:
        s.ellipse((38, 38, 98, 98), outline=255, width=10)
    elif n == 4:
        s.polygon((24, 68, 58, 44, 58, 92), fill=255)
        s.polygon((112, 68, 78, 44, 78, 92), fill=255)
    else:
        s.text((68, 68), ('L1', 'R1', 'L2', 'R2')[n - 5], font=ImageFont.truetype(TTF, 84),
               fill=255, anchor='mm', stroke_width=2)
    return b''.join(i.resize((W, H), Image.LANCZOS).tobytes() for i in (plate, sign))


out += struct.pack('>HH', W, H) + b''.join(icon(n) for n in range(9))
open(os.path.join(HERE, '..', 'source', 'font.dat'), 'wb').write(out)
