"""source/art.dat from art/: python make_art.py
The starry background (stars.gif, 200x200, 4 frames, one grey byte a pixel),
then the logo (logo.png, 84x84, RGB). Needs Pillow."""
import os

from PIL import Image

app = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
gif = Image.open(os.path.join(app, 'art', 'stars.gif'))
out = b''
for i in range(4):
    gif.seek(i)
    out += gif.convert('RGB').convert('L').tobytes()
logo = Image.open(os.path.join(app, 'art', 'logo.png')).convert('RGB')
assert len(out) == 4 * 200 * 200 and logo.size == (84, 84)
open(os.path.join(app, 'source', 'art.dat'), 'wb').write(out + logo.tobytes())
