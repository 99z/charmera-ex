#!/usr/bin/env python3
"""Charmera EX banner, pachinko-machine style. Needs Pillow, NumPy and the Sazanami Gothic font.

Usage: python3 assets/make_banner.py assets/banner.png
"""
import math, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

FONT = "/usr/share/fonts/sazanami/sazanami-gothic.ttf"
W, H = 1280, 400
SS = 2                      # supersampling
random.seed(7)


def font(px):
    return ImageFont.truetype(FONT, px * SS)


def text_mask(text, px, bold):
    """L mask of the text, thickened by `bold` px, tight-cropped."""
    f = font(px)
    pad = (bold + 90) * SS          # room for outlines and glows
    l, t, r, b = f.getbbox(text, stroke_width=bold * SS)
    m = Image.new("L", (r - l + 2 * pad, b - t + 2 * pad), 0)
    ImageDraw.Draw(m).text((pad - l, pad - t), text, font=f, fill=255,
                           stroke_width=bold * SS, stroke_fill=255)
    return m


def shear(img, k):
    w, h = img.size
    nw = w + int(abs(k) * h)
    return img.transform((nw, h), Image.AFFINE, (1, k, -k * h if k > 0 else 0, 0, 1, 0),
                         resample=Image.BICUBIC)


def grow(mask, r):
    return mask.filter(ImageFilter.MaxFilter(2 * r * SS + 1)) if r > 0 else mask


def vgrad(size, stops):
    """Vertical gradient image from [(pos 0..1, (r,g,b)), ...]."""
    w, h = size
    ys = np.linspace(0, 1, h)
    out = np.zeros((h, 3))
    for c in range(3):
        out[:, c] = np.interp(ys, [p for p, _ in stops], [col[c] for _, col in stops])
    return Image.fromarray(np.repeat(out[:, None, :], w, 1).astype(np.uint8))


def rainbow(size, phase=0.0):
    w, h = size
    xs, ys = np.meshgrid(np.arange(w), np.arange(h))
    hue = ((xs + ys * 0.6) / (w * 0.5) + phase) % 1.0
    hsv = np.stack([hue * 255, np.full_like(hue, 230), np.full_like(hue, 255)], -1).astype(np.uint8)
    return Image.fromarray(hsv, "HSV").convert("RGB")


def layer(canvas, fill, mask, at):
    canvas.paste(fill, at, mask)


def glow(canvas, mask, at, color, radius, strength=1.0):
    g = Image.new("RGB", mask.size, color)
    blurred = mask.filter(ImageFilter.GaussianBlur(radius * SS)).point(lambda v: min(255, int(v * strength)))
    tmp = Image.new("RGB", canvas.size, 0)
    tmp.paste(g, at, blurred)
    return ImageChops.add(canvas, tmp)


def sparkle(d, x, y, r, color=(255, 255, 255)):
    """Four-point star glint."""
    r *= SS
    for ang, ln in ((0, 1.0), (90, 1.0), (45, 0.45), (135, 0.45)):
        a = math.radians(ang)
        dx, dy = math.cos(a) * r * ln, math.sin(a) * r * ln
        w = max(1, int(r * 0.12))
        d.polygon([(x - dx, y - dy), (x + dy * 0.08, y - dx * 0.08), (x + dx, y + dy),
                   (x - dy * 0.08, y + dx * 0.08)], fill=color)
    d.ellipse((x - r * 0.12, y - r * 0.12, x + r * 0.12, y + r * 0.12), fill=color)


def main(out):
    w, h = W * SS, H * SS
    bg = Image.new("RGB", (w, h), (0, 0, 0))
    d = ImageDraw.Draw(bg)
    # sunburst rays from behind EX
    cx, cy = int(w * 0.74), int(h * 0.50)
    for i in range(36):
        a0, a1 = math.radians(i * 10), math.radians(i * 10 + 5)
        R = w
        d.polygon([(cx, cy), (cx + R * math.cos(a0), cy + R * math.sin(a0)),
                   (cx + R * math.cos(a1), cy + R * math.sin(a1))],
                  fill=(38, 6, 22) if i % 2 else (28, 10, 40))
    # vignette: fade the rays toward the edges
    yy, xx = np.mgrid[0:h, 0:w]
    dist = np.sqrt(((xx - cx) / w) ** 2 + ((yy - cy) / h * 0.5) ** 2)
    fade = np.clip(1.2 - dist * 1.6, 0, 1)[..., None]
    bg = Image.fromarray((np.asarray(bg) * fade).astype(np.uint8))
    d = ImageDraw.Draw(bg)

    # marquee bulbs around the edge
    m = 14 * SS
    step = 30 * SS
    pts = [(x, m) for x in range(m, w - m + 1, step)] + [(x, h - m) for x in range(m, w - m + 1, step)] \
        + [(m, y) for y in range(m + step, h - m, step)] + [(w - m, y) for y in range(m + step, h - m, step)]
    bulbs = Image.new("RGB", (w, h), 0)
    bd = ImageDraw.Draw(bulbs)
    for k, (x, y) in enumerate(pts):
        on = k % 3 != 0
        col = (255, 214, 90) if on else (120, 40, 30)
        r = 5 * SS
        bd.ellipse((x - r, y - r, x + r, y + r), fill=col)
    bg = ImageChops.add(bg, bulbs.filter(ImageFilter.GaussianBlur(6 * SS)))
    bg = ImageChops.add(bg, bulbs)

    # layout from the ink boxes: "Charmera" then "EX" overlapping slightly, centered as a group
    cm = shear(text_mask("Charmera", 150, 3), -0.18)
    em = shear(text_mask("EX", 230, 7), -0.18)
    cb, eb = cm.getbbox(), em.getbbox()
    gap = 22 * SS
    group_w = (cb[2] - cb[0]) + gap + (eb[2] - eb[0])
    left = (w - group_w) // 2
    cx0 = left - cb[0]
    cy0 = int(h * 0.47) - (cb[1] + cb[3]) // 2
    ex0 = left + (cb[2] - cb[0]) + gap - eb[0]
    ey0 = int(h * 0.50) - (eb[1] + eb[3]) // 2
    bg = glow(bg, grow(cm, 10), (cx0, cy0), (255, 40, 80), 18, 1.4)
    layer(bg, Image.new("RGB", cm.size, (130, 0, 30)), grow(cm, 10), (cx0, cy0))
    layer(bg, Image.new("RGB", cm.size, (10, 10, 20)), grow(cm, 6), (cx0, cy0))
    chrome = vgrad(cm.size, [(0, (255, 255, 255)), (0.42, (200, 210, 230)), (0.5, (70, 80, 110)),
                             (0.56, (225, 230, 245)), (1, (150, 160, 190))])
    layer(bg, chrome, cm, (cx0, cy0))

    # "EX": gold, rainbow outline, sparkles
    bg = glow(bg, grow(em, 16), (ex0, ey0), (255, 200, 60), 26, 1.6)
    layer(bg, rainbow(em.size), grow(em, 16), (ex0, ey0))
    layer(bg, Image.new("RGB", em.size, (60, 8, 0)), grow(em, 9), (ex0, ey0))
    layer(bg, Image.new("RGB", em.size, (255, 236, 170)), grow(em, 6), (ex0, ey0))
    gold = vgrad(em.size, [(0, (255, 250, 210)), (0.3, (255, 215, 60)), (0.5, (190, 110, 10)),
                           (0.55, (255, 230, 110)), (0.8, (230, 150, 20)), (1, (140, 70, 0))])
    # diagonal shine streaks across the gold
    sw, sh = em.size
    xs, ys = np.meshgrid(np.arange(sw), np.arange(sh))
    band = (xs + ys * 0.9) / sw
    shine = np.clip(1 - np.abs(band - 0.42) / 0.05, 0, 1) + 0.6 * np.clip(1 - np.abs(band - 0.55) / 0.02, 0, 1)
    g = np.asarray(gold).astype(float)
    g = np.clip(g + shine[..., None] * 160, 0, 255).astype(np.uint8)
    layer(bg, Image.fromarray(g), em, (ex0, ey0))

    # sparkles: glints on EX and a few around
    d = ImageDraw.Draw(bg)
    flare = Image.new("RGB", (w, h), 0)
    fd = ImageDraw.Draw(flare)
    fx, fy = ex0 + 0.27 * em.size[0], ey0 + 0.25 * em.size[1]
    sparkle(fd, fx, fy, 95, (255, 240, 190))
    bg = ImageChops.add(bg, flare.filter(ImageFilter.GaussianBlur(5 * SS)))
    bg = ImageChops.add(bg, flare)
    d = ImageDraw.Draw(bg)
    for (fx, fy, r) in [(0.70, 0.30, 26), (0.82, 0.72, 30), (0.45, 0.62, 16), (0.30, 0.80, 12)]:
        sparkle(d, ex0 + fx * em.size[0], ey0 + fy * em.size[1], r)

    # katakana tagline ribbon under "Charmera"
    km = text_mask("チャーメラ", 34, 1)
    kb = km.getbbox()
    kw, kh = kb[2] - kb[0], kb[3] - kb[1]
    mid = cx0 + (cb[0] + cb[2]) // 2
    top = cy0 + cb[3] + 14 * SS
    px, py = 26 * SS, 8 * SS
    rib = Image.new("L", (w, h), 0)
    ImageDraw.Draw(rib).rounded_rectangle((mid - kw // 2 - px, top, mid + kw // 2 + px, top + kh + 2 * py),
                                          radius=10 * SS, fill=255)
    bg = glow(bg, rib, (0, 0), (255, 40, 80), 8, 0.8)
    bg.paste((200, 20, 50), (0, 0), rib)
    bg.paste((255, 245, 230), (mid - kw // 2 - kb[0], top + py - kb[1]), km)
    d = ImageDraw.Draw(bg)          # the glow above made a new image
    ink = Image.new("L", (w, h), 0)            # keep background sparkles off the lettering
    ink.paste(255, (cx0, cy0), grow(cm, 14))
    ink.paste(255, (ex0, ey0), grow(em, 20))
    ink.paste(255, (0, 0), rib)
    n = 0
    while n < 40:
        x = random.uniform(0.04, 0.97) * w
        y = random.uniform(0.08, 0.92) * h
        if ink.getpixel((int(x), int(y))):
            continue
        n += 1
        sparkle(d, x, y, random.uniform(7, 17), (255, 255, random.choice([200, 255])))

    bg = bg.resize((W, H), Image.LANCZOS)
    bg.save(out)


if __name__ == "__main__":
    main(sys.argv[1])
