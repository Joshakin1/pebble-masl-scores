"""Draw the app's launcher menu icon: a 25x25 soccer ball.

Usage: python tools/make_icon.py

Writes two files with a black outline and patches on a transparent canvas:
  resources/images/menu_icon.png        white ball, for black and white watches
  resources/images/menu_icon~color.png  yellow ball, which the Pebble SDK
                                        uses instead on color watches
"""

import math
import os

from PIL import Image, ImageDraw

SIZE = 25
SCALE = 16  # draw large, then shrink, so edges come out clean
OUT_DIR = os.path.join(os.path.dirname(__file__), '..', 'resources', 'images')

BLACK = (0, 0, 0, 255)
WHITE = (255, 255, 255, 255)
YELLOW = (255, 255, 0, 255)  # GColorYellow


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


def shrink(big, ball):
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
                px[x, y] = ball
    return small


if __name__ == '__main__':
    big = draw_big()
    for name, ball in (('menu_icon.png', WHITE),
                       ('menu_icon~color.png', YELLOW)):
        path = os.path.normpath(os.path.join(OUT_DIR, name))
        shrink(big, ball).save(path)
        print('wrote', path)
