"""../ICON0.PNG (320x176) in the app's style: its card with a headset in
pixels, before the stars. Needs Pillow. python make_icon.py"""
import colorsys
import math
import os

from PIL import Image, ImageDraw, ImageFont

APP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
ACCENT, GOLD, CARD = '#2FAF36', '#B59410', '#1E1E1E'


def art(name):
    return Image.open(os.path.join(APP, 'art', name)).convert('RGB')


im = Image.new('RGB', (320, 176))
for x in 0, 200:
    im.paste(art('stars.gif'), (x, 0))
d = ImageDraw.Draw(im)
d.fontmode = '1'                         # sharp pixels: text sizes in steps of 12
d.rectangle((14, 10, 305, 165), fill=CARD)
for y in range(98):                      # the card's head
    d.line((14, 10 + y, 305, 10 + y), fill=(y * 15 // 97,) * 3)
d.rectangle((14, 108, 305, 109), fill=ACCENT)

# the headset, 3 pixels per dot
P = 3
W, H = 34, 28
LEFT = (320 - W * P) // 2
for y in range(H):
    for x in range(W):
        dx, dy = x - 16.5, y - 15.5
        r = math.hypot(dx, dy)
        cup = 13 <= y < 27 and (1 <= x < 9 or 25 <= x < 33)
        corner = cup and y in (13, 26) and x in (1, 8, 25, 32)
        band = dy < 0 and 11.5 <= r < 15
        if corner or not (cup or band):
            continue
        hue = (0.5 + math.atan2(dx, -min(dy, 0) + 0.01) / math.pi) * 0.66
        c = colorsys.hsv_to_rgb(hue, 0.75, 1)
        if cup and (y in (13, 26) or x in (1, 8, 25, 32)):
            c = [v * 0.6 for v in c]     # the cups' dark edge
        if cup and x in (3, 27) and 15 <= y < 20:
            c = (1, 1, 1)                # a gleam
        d.rectangle((LEFT + x * P, 17 + y * P, LEFT + x * P + P - 1, 17 + y * P + P - 1),
                    fill=tuple(int(v * 255) for v in c))


def line(y, size, parts):
    f = ImageFont.truetype(os.path.join(APP, 'art', 'W95FA.ttf'), size)
    x = (320 - sum(f.getlength(t) for t, c in parts)) // 2
    for t, c in parts:
        d.text((x, y), t, font=f, fill=c)
        x += f.getlength(t)


line(111, 36, (('Headset', '#FFFFFF'), ('R', '#FF4040'), ('G', '#40E040'), ('B', '#5090FF')))
line(148, 12, (('by MrPrinceYL', GOLD),))
im.save(os.path.join(APP, 'ICON0.PNG'))
