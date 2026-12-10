"""Draw the app's soccer ball icons.

Usage: python tools/make_icon.py

Writes:
- resources/images/menu_icon.png: the 25x25 launcher menu icon, using only
  black, white and transparent pixels, so it reads on every platform (color
  and black and white) and on both the plain and highlighted launcher rows.
- store/icon-large.png (144x144) and store/icon-small.png (48x48): a more
  detailed ball with thin seams and smooth edges, to upload as the app store
  icons. They aren't part of the app build.
"""

import math
import os

from PIL import Image, ImageDraw

SIZE = 25
SCALE = 16  # draw large, then shrink, so edges come out clean
ROOT = os.path.join(os.path.dirname(__file__), '..')
OUT = os.path.join(ROOT, 'resources', 'images', 'menu_icon.png')
STORE_ICONS = [(144, os.path.join(ROOT, 'store', 'icon-large.png')),
               (48, os.path.join(ROOT, 'store', 'icon-small.png'))]

BLACK = (0, 0, 0, 255)
WHITE = (255, 255, 255, 255)


def pentagon(cx, cy, r, rot):
    return [(cx + r * math.cos(rot + i * 2 * math.pi / 5),
             cy + r * math.sin(rot + i * 2 * math.pi / 5)) for i in range(5)]


def draw_big():
    n = SIZE * SCALE
    c = n / 2
    R = c - SCALE * 0.5           # ball radius
    line = SCALE * 1.6            # outline width
    up = -math.pi / 2             # pentagon points straight up

    im = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse([c - R, c - R, c + R, c + R], fill=BLACK)
    d.ellipse([c - R + line, c - R + line, c + R - line, c + R - line],
              fill=WHITE)

    # Seams from the center patch out to the edge patches.
    inner = pentagon(c, c, R * 0.33, up)
    for i, (x, y) in enumerate(inner):
        a = up + i * 2 * math.pi / 5
        d.line([(x, y), (c + R * 0.8 * math.cos(a), c + R * 0.8 * math.sin(a))],
               fill=BLACK, width=int(SCALE * 1.1))

    # Patches cut off by the edge, between the seams.
    for i in range(5):
        a = up + (i + 0.5) * 2 * math.pi / 5
        d.polygon(pentagon(c + R * 1.02 * math.cos(a),
                           c + R * 1.02 * math.sin(a),
                           R * 0.40, a + math.pi), fill=BLACK)

    d.polygon(inner, fill=BLACK)

    # Keep everything inside the ball.
    mask = Image.new('L', (n, n), 0)
    ImageDraw.Draw(mask).ellipse([c - R, c - R, c + R, c + R], fill=255)
    im.putalpha(Image.composite(im.getchannel('A'), mask, mask))
    return im


def draw_store(size):
    """Draw a more detailed ball for the store icons, which are big enough for
    thin seams: a center patch, five patches cut off by the edge and the
    seams of the white hexagons between them."""
    n = size * SCALE
    c = n / 2
    R = n * 0.46                  # ball radius, leaving a small margin
    line = n * 0.035              # outline width
    seam = n * 0.022              # seam width
    up = -math.pi / 2
    step = 2 * math.pi / 5

    im = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse([c - R, c - R, c + R, c + R], fill=WHITE)

    inner = pentagon(c, c, R * 0.30, up)
    outer = [pentagon(c + R * 0.98 * math.cos(up + (i + 0.5) * step),
                      c + R * 0.98 * math.sin(up + (i + 0.5) * step),
                      R * 0.34, up + (i + 0.5) * step + math.pi)
             for i in range(5)]

    def nearest(points, x, y):
        return min(points, key=lambda q: math.hypot(q[0] - x, q[1] - y))

    for i, (x, y) in enumerate(inner):
        a = up + i * step
        # Seam straight out from the center patch, then forking to the two
        # edge patches on either side.
        px, py = c + R * 0.62 * math.cos(a), c + R * 0.62 * math.sin(a)
        d.line([(x, y), (px, py)], fill=BLACK, width=int(seam))
        for patch in (outer[i], outer[i - 1]):
            d.line([(px, py), nearest(patch, px, py)], fill=BLACK, width=int(seam))
        r = seam / 2
        d.ellipse([px - r, py - r, px + r, py + r], fill=BLACK)

    d.polygon(inner, fill=BLACK)
    for patch in outer:
        d.polygon(patch, fill=BLACK)

    # Keep everything inside the ball, then draw the outline on top.
    mask = Image.new('L', (n, n), 0)
    ImageDraw.Draw(mask).ellipse([c - R, c - R, c + R, c + R], fill=255)
    im.putalpha(Image.composite(im.getchannel('A'), mask, mask))
    ImageDraw.Draw(im).ellipse([c - R, c - R, c + R, c + R], outline=BLACK,
                               width=int(line))
    return im


def to_1bit(big):
    small = big.resize((SIZE, SIZE), Image.LANCZOS)
    px = small.load()
    for y in range(SIZE):
        for x in range(SIZE):
            r, g, b, a = px[x, y]
            # Drop single pixels that poke out of the ball's outline.
            if a < 128 or math.hypot(x + 0.5 - SIZE / 2, y + 0.5 - SIZE / 2) > 11.9:
                px[x, y] = (0, 0, 0, 0)
            elif (r + g + b) / 3 < 128:
                px[x, y] = BLACK
            else:
                px[x, y] = WHITE
    return small


if __name__ == '__main__':
    icon = to_1bit(draw_big())
    icon.save(os.path.normpath(OUT))
    print('wrote', os.path.normpath(OUT))

    for size, path in STORE_ICONS:
        path = os.path.normpath(path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        draw_store(size).resize((size, size), Image.LANCZOS).save(path)
        print('wrote', path)
