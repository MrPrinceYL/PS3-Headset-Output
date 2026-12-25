"""source/sounds.dat (read by source/music.c) from ../art/*.mp3. Needs numpy
and ffmpeg. python make_sounds.py <ffmpeg>"""
import os
import struct
import subprocess
import sys

import numpy

HERE = os.path.dirname(os.path.abspath(__file__))
# in the order of the SOUND_ names in music.h
NAMES = 'click_menu', 'generic_correct_riddle', 'generic_wrong_riddle', 'generic_wrong_riddle2'

starts, out = [0], b''
for name in NAMES:
    raw = subprocess.run([sys.argv[1], '-loglevel', 'error', '-i', os.path.join(HERE, '..', 'art', name + '.mp3'),
                          '-ar', '48000', '-ac', '1', '-f', 's16le', '-'], stdout=subprocess.PIPE, check=True).stdout
    pcm = numpy.frombuffer(raw, '<i2')
    loud = numpy.nonzero(abs(pcm.astype(int)) > 60)[0]     # without the silent ends
    pcm = pcm[loud[0]:loud[-1] + 1].astype(float)
    pcm[-240:] *= numpy.linspace(1, 0, 240)                # 5 ms: no click at the end
    out += pcm.astype('>i2').tobytes()
    starts.append(len(out) // 2)
with open(os.path.join(HERE, '..', 'source', 'sounds.dat'), 'wb') as f:
    f.write(struct.pack('>%dI' % len(starts), *starts) + out)
print(starts)
