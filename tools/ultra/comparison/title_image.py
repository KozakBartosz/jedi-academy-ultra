#!/usr/bin/env python3
"""The picture at the top of the README and the web page: an empty hangar on Vjun with the title JEDI ACADEMY ULTRA reflected in the floor.

title_image.py picture.jpg result.jpg
Picture 2560x1440: devmap vjun3, noclip, setviewpos -8060 -78 3440 203.
The letters are drawn here, without anyone else's font and without the logo from the film.
"""
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

Z = 6          # drawn this many times bigger, then scaled down
S = 27         # thickness of a stroke at height 100
YELLOW, BLUE = (255, 214, 10), (96, 214, 238)


def letter(c, w):
    """Shape of a letter 100 high: (add, cut), each a list of polygons."""
    m = w / 2; k = 16   # k: cut corner
    box = lambda x0, y0, x1, y1: [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    if c == 'I': return [box(0, 0, S, 100)], []
    if c == 'E': return [box(0, 0, w, 100)], [box(S, 23, w + 1, 39), box(S, 61, w + 1, 77)]
    if c == 'L': return [box(0, 0, S, 100), box(0, 75, w, 100)], []
    if c == 'T': return [box(0, 0, w, 25), box(m - S / 2, 0, m + S / 2, 100)], []
    if c == 'J': return [[(w - S, 0), (w, 0), (w, 100 - k), (w - k, 100), (k, 100), (0, 100 - k), (0, 62), (S - 3, 62), (S - 3, 75), (w - S, 75)]], []
    if c == 'U': return [[(0, 0), (S, 0), (S, 75), (w - S, 75), (w - S, 0), (w, 0), (w, 100 - k), (w - k, 100), (k, 100), (0, 100 - k)]], []
    if c == 'D': return [[(0, 0), (w - k * 1.6, 0), (w, k * 1.6), (w, 100 - k * 1.6), (w - k * 1.6, 100), (0, 100)]], [[(S, 25), (w - S - 7, 25), (w - S, 32), (w - S, 68), (w - S - 7, 75), (S, 75)]]
    if c == 'C': return [[(k, 0), (w, 0), (w, 25), (S + 6, 25), (S, 31), (S, 69), (S + 6, 75), (w, 75), (w, 100), (k, 100), (0, 100 - k), (0, k)]], []
    if c == 'M': return [box(0, 0, w, 100)], [[(S - 2, 101), (S - 2, 44), (m - 9, 101)], [(w - S + 2, 101), (w - S + 2, 44), (m + 9, 101)], [(S + 9, -1), (w - S - 9, -1), (m, 40)]]
    if c == 'Y': return [[(0, 0), (S + 4, 0), (m, 36), (w - S - 4, 0), (w, 0), (m + S / 2, 62), (m + S / 2, 100), (m - S / 2, 100), (m - S / 2, 62)]], []
    if c == 'A': return [[(m - 18, 0), (m + 18, 0), (w, 100), (0, 100)]], [[(m, 24), (m + 10, 54), (m - 10, 54)], [(m - 17, 76), (m + 17, 76), (m + 25, 101), (m - 25, 101)]]
    if c == 'R': return [[(0, 0), (w - k, 0), (w, k), (w, 48), (w - k, 63), (w, 100), (w - S - 6, 100), (S, 62), (S, 100), (0, 100)]], [[(S, 24), (w - S - 4, 24), (w - S, 28), (w - S, 38), (w - S - 4, 42), (S, 42)]]


def line(text, widths, height, gap=7, left=0, right=0):
    """A line of letters as a mask. left and right: how far the strokes stick out at the ends of the line."""
    q = height / 100 * Z; P = 40
    total = left + right + sum(widths[c] + gap for c in text) - gap
    M = Image.new('L', (int(total * q) + 2 * P, int(100 * q) + 2 * P)); x = left
    for i, c in enumerate(text):
        if c != ' ':
            L = Image.new('L', M.size); d = ImageDraw.Draw(L); add, cut = letter(c, widths[c])
            if left and i == 0: add.append([(-left, 0), (S, 0), (S, 25), (-left + 25, 25)])
            if right and i == len(text) - 1: add.append([(widths[c] - 10, 75), (widths[c] + right - 25, 75), (widths[c] + right, 100), (widths[c] - 10, 100)])
            for polys, v in ((add, 255), (cut, 0)):
                for p in polys: d.polygon([((x + a) * q + P, b * q + P) for a, b in p], fill=v)
            M = ImageChops.lighter(M, L)
        x += widths[c] + gap
    return M


def title(width):
    """The whole title as a mask of the given width."""
    W = dict(J=74, E=74, D=84, I=S, A=98, C=78, M=108, Y=92, U=104, L=88, T=104, R=102); W[' '] = 34
    a = line('JEDI ACADEMY', W, 100)
    b = line('ULTRA', {**W, 'A': 116}, 150, left=88, right=88)
    b = b.resize((a.width, round(b.height * a.width / b.width)), Image.LANCZOS)
    gap = -50
    M = Image.new('L', (a.width, a.height + b.height + gap)); M.paste(a, (0, 0))
    M.paste(ImageChops.lighter(b, M.crop((0, a.height + gap, a.width, M.height))), (0, a.height + gap))
    return M.resize((width, round(M.height * width / M.width)), Image.LANCZOS)


def main():
    src, out = sys.argv[1:3]
    im = Image.open(src).convert('RGB'); w, h = im.size
    im = im.crop((0, 0, w, w // 2)); h = im.height
    fill = title(round(w * 0.56)); tw, th = fill.size
    x, y = (w - tw) // 2, round(h * 0.092)
    col = lambda c: Image.new('RGB', (w, h), c); black = col((0, 0, 0))
    rows = lambda f: (lambda g: (g.putdata([max(0, min(255, int(255 * f(j / h)))) for j in range(h)]), g.resize((w, h)))[1])(Image.new('L', (1, h)))
    F = Image.new('L', (w, h)); F.paste(fill, (x, y))
    # a darker top, so the title stands out
    im = Image.composite(black, im, rows(lambda j: 0.62 * (1 - max(0, j - 0.30) / 0.16) if j < 0.46 else 0))
    im = Image.composite(black, im, F.filter(ImageFilter.GaussianBlur(20)).point(lambda v: v * 0.6))
    # reflection: mirrored in the floor, blurred and weaker closer to us
    R = Image.new('L', (w, h)); R.paste(fill.transpose(Image.FLIP_TOP_BOTTOM), (x, round(h * 1.195) - y - th))
    R = R.filter(ImageFilter.GaussianBlur(7))
    R = ImageChops.multiply(R, rows(lambda j: 0 if j < 0.735 else 0.42 * (1 - (j - 0.735) / 0.36)))
    floor = im.convert('L').filter(ImageFilter.GaussianBlur(1)).point(lambda v: min(255, 120 + v * 2))   # joints and scratches break up the reflection
    im = ImageChops.screen(im, Image.composite(col(YELLOW), black, ImageChops.multiply(R, floor)))
    # yellow glow and the letters
    im = ImageChops.screen(im, Image.composite(col((255, 180, 0)), black, F.filter(ImageFilter.GaussianBlur(30)).point(lambda v: v * 0.38)))
    im = Image.composite(col(YELLOW), im, F)
    d = ImageDraw.Draw(im); f = ImageFont.truetype('/System/Library/Fonts/Avenir Next.ttc', round(w * 0.0165), index=5)
    d.text((w / 2, y - h * 0.042), 'A long time ago, in a renderer far, far away....', font=f, fill=BLUE, anchor='mm')
    im.resize((1920, 960), Image.LANCZOS).save(out, quality=90, optimize=True); print(out)


if __name__ == '__main__': main()
