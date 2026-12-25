"""app/egg/ from the files of mr-prince.com: the pictures and the music of its
Konami code, for "make pkg EGG=1". They are not free: never commit or release
them (egg/ is in .gitignore). Needs Pillow, numpy and ffmpeg.
python make_egg.py <the website's folder> <ffmpeg>

NAME.dat, big endian: "EGG2", the numbers of picture frames, tile frames and
sound samples (u32); the logo (84x84); the sound (16 bit, mono, 48 kHz); the
tile's 256 colours; the tile (256x256, a byte a pixel) and the picture (PIC x
PIC), frame after frame. RGB.
NAME.mus: "EGGM", samples to leave out and to play (u32), the MP3 as it is."""
import os
import struct
import subprocess
import sys

import numpy
from PIL import Image, ImageDraw

SITE, FFMPEG = sys.argv[1:3]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'egg')
PIC = 144                                # EGG_PIC (ui.h) on a 1080 line screen
MODES = (                                # the card's and the frame's colour: ui.c
    ('psycho', 'pics/mr_prince_LOGO1_psycho1.jpg', 'pics/gifs/patrick-bateman.gif', '#0F0F0F', '#DC143C',
     'pics/gifs/hintergrund2.gif', 'sounds/konamiCode/click/hey-paul.mp3', 'sounds/konamiCode/a_psycho.mp3'),
    ('liquid', 'pics/konamiCode/logo_liquid.png', 'pics/konamiCode/liquid.png', '#1E0A1E', '#FF1493',
     None, 'sounds/click_menu.mp3', 'sounds/konamiCode/liquid.mp3'),
)


def frames(path):
    im = Image.open(os.path.join(SITE, path))
    for i in range(getattr(im, 'n_frames', 1)):
        im.seek(i)
        yield im.convert('RGB')


def pcm(path, *args):
    return subprocess.run([FFMPEG, '-loglevel', 'error', '-i', os.path.join(SITE, path), '-vn', '-ar', '48000',
                           *args], stdout=subprocess.PIPE, check=True).stdout


def mp3(path):
    """without the tags; what the encoder added at both ends is in its LAME tag"""
    d = open(os.path.join(SITE, path), 'rb').read()
    if d[:3] == b'ID3':
        d = d[10 + (d[6] << 21 | d[7] << 14 | d[8] << 7 | d[9]):]
    assert d[0] == 0xFF and d[1] & 0xFE == 0xFA and d[2] & 0x0C == 0 and d[3] >> 6 != 3   # MPEG 1 layer 3, 44.1 kHz, stereo
    if d[-128:-125] == b'TAG':
        d = d[:-128]
    count = at = 0
    while at < len(d):
        assert d[at] == 0xFF
        rate = (0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320)[d[at + 2] >> 4]
        at += 144000 * rate // 44100 + (d[at + 2] >> 1 & 1)
        first = first if count else at
        count += 1
    if d[36:40] not in (b'Info', b'Xing'):
        return 0, count * 1152, d
    assert d[40:44] == b'\0\0\0\x0F'
    ends = int.from_bytes(d[36 + 120 + 21:36 + 120 + 24], 'big')
    return (ends >> 12) + 529, (count - 1) * 1152 - (ends >> 12) - (ends & 0xFFF), d[first:]   # 529: the decoder's


def framed(im, back, line):
    """like .game-logo-border: 155 pixels, radius 25, border 3"""
    z, r = 4 * PIC, 4 * PIC * 25 // 155
    mask = Image.new('L', (z, z))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, z - 1, z - 1), r, fill=255)
    big = im.resize((z, z), Image.LANCZOS)
    ImageDraw.Draw(big).rounded_rectangle((0, 0, z - 1, z - 1), r, outline=line, width=12)
    out = Image.new('RGB', (z, z), back)
    out.paste(big, (0, 0), mask)
    return out.resize((PIC, PIC), Image.LANCZOS).tobytes()


os.makedirs(OUT, exist_ok=True)
for name, logo, pic, back, line, tile, sound, music in MODES:
    im = Image.open(os.path.join(SITE, logo)).convert('RGBA')
    black = Image.new('RGBA', im.size, '#000000')
    black.alpha_composite(im)
    im = black.convert('RGB')            # cut like art/logo.png: 84 lines high
    box = im.convert('L').point(lambda v: 255 * (v > 24)).getbbox()
    half, mid = (box[3] - box[1]) // 2, (box[0] + box[2]) // 2
    im = im.crop((mid - half, box[1], mid + half, box[3])).resize((84, 84), Image.LANCZOS)
    pics = [framed(f, back, line) for f in frames(pic)]
    tiles = [numpy.asarray(f).reshape(-1, 3) for f in frames(tile)] if tile else []
    colours, index = numpy.unique(numpy.concatenate(tiles or [numpy.zeros((1, 3), 'u1')]), axis=0, return_inverse=True)
    assert len(colours) <= 256
    colours = colours.astype('u1').tobytes().ljust(768, b'\0')
    index = index.astype('u1').tobytes() if tiles else b''
    fx = numpy.frombuffer(pcm(sound, '-ac', '1', '-f', 's16le', '-'), '<i2').astype('>i2').tobytes()
    with open(os.path.join(OUT, name + '.dat'), 'wb') as f:
        f.write(b'EGG2' + struct.pack('>3I', len(pics), len(tiles), len(fx) // 2) + im.tobytes() + fx +
                colours + index + b''.join(pics))
    skip, total, song = mp3(music)
    with open(os.path.join(OUT, name + '.mus'), 'wb') as f:
        f.write(b'EGGM' + struct.pack('>2I', skip, total) + song)
    print(name, len(pics), len(tiles), len(fx) // 2, skip, '%.1f s' % (total / 44100))
