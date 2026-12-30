"""gen_art.py: writes stereo_lfo_art.h, the pictures the pack paints on VALUE's page when another pack's picture is there.

Drawn here from plain strokes, as cover for op1f_paint_mask (0 none, 255 all). Needs Pillow.
"""
import os
from PIL import Image, ImageDraw

S = 16                                                       # drawn this many times larger, then averaged

class Sheet:
    def __init__(self, w, h):
        self.w, self.h, self.im = w, h, Image.new('L', (w * S, h * S), 0)
        self.d = ImageDraw.Draw(self.im)
    def line(self, points, wide):
        p = [(x * S, y * S) for x, y in points]
        self.d.line(p, fill=255, width=round(wide * S))
        for x, y in p: self.disc(x / S, y / S, wide / 2)
    def disc(self, x, y, r):
        self.d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S - 1, (y + r) * S - 1], fill=255)
    def cover(self):
        return list(self.im.resize((self.w, self.h), Image.BOX).tobytes())

def note_and_speaker():                                      # 42 x 27
    s = Sheet(42, 27)
    s.disc(4, 23, 4)
    s.line([(7, 1), (7, 23)], 1.7)
    s.line([(14.9, 8), (24.9, 8), (24.9, 20), (14.9, 20), (14.9, 8)], 1.7)
    s.line([(25, 11), (29, 11)], 1.5)
    s.line([(25, 17), (29, 17)], 1.5)
    s.line([(29.5, 8), (39.7, 1.2), (39.7, 25.8), (29.5, 20), (29.5, 8)], 1.7)
    return s

LETTERS = {                                                  # width, strokes; 8 tall
    'V': (6.4, [[(0, 0), (3.2, 8), (6.4, 0)]]), 'L': (5.4, [[(0, 0), (0, 8), (5.4, 8)]]),
    'O': (6.2, [[(2, 0), (4.2, 0), (6.2, 2), (6.2, 6), (4.2, 8), (2, 8), (0, 6), (0, 2), (2, 0)]]),
    'U': (6.2, [[(0, 0), (0, 6), (2, 8), (4.2, 8), (6.2, 6), (6.2, 0)]]),
    'M': (6.4, [[(0, 8), (0, 0), (3.2, 4), (6.4, 0), (6.4, 8)]]),
    'E': (5.6, [[(5.6, 0), (0, 0), (0, 8), (5.6, 8)], [(0, 4), (5, 4)]]),
    'P': (6, [[(0, 8), (0, 0), (4, 0), (6, 1.6), (6, 3), (4, 4.6), (0, 4.6)]]),
    'I': (0, [[(0, 0), (0, 8)]]), 'T': (6.4, [[(0, 0), (6.4, 0)], [(3.2, 0), (3.2, 8)]]),
    'C': (5.8, [[(5.8, 0), (2, 0), (0, 2), (0, 6), (2, 8), (5.8, 8)]]),
    'H': (6, [[(0, 0), (0, 8)], [(6, 0), (6, 8)], [(0, 4), (6, 4)]]),
    'A': (6.6, [[(0, 8), (3.3, 0), (6.6, 8)], [(1.2, 5.6), (5.4, 5.6)]]),
    'N': (6, [[(0, 8), (0, 0), (6, 8), (6, 0)]]),
}

def word(text, wide=60, tall=11):
    step = 3.4
    full = sum(LETTERS[c][0] for c in text) + step * (len(text) - 1)
    s, x = Sheet(wide, tall), (wide - full) / 2
    for c in text:
        w, strokes = LETTERS[c]
        for k in strokes: s.line([(x + a, 1.3 + b) for a, b in k], 1.6)
        x += w + step
    return s

def array(name, sheets):
    print(f'enum {{ {name}_WIDE = {sheets[0].w}, {name}_TALL = {sheets[0].h} }};', file=out)
    print(f'static const unsigned char {name}_COVER[{len(sheets)}][{sheets[0].w * sheets[0].h}] = {{', file=out)
    for s in sheets:
        c = s.cover()
        print('    {', file=out)
        for i in range(0, len(c), 32): print('        ' + ','.join(map(str, c[i:i + 32])) + ',', file=out)
        print('    },', file=out)
    print('};', file=out)

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'stereo_lfo_art.h'), 'w') as out:
    print('// Made by gen_art.py: do not edit. Cover for op1f_paint_mask.', file=out)
    array('ICON', [note_and_speaker()])
    array('NAME', [word('VOLUME'), word('PITCH'), word('PAN')])
