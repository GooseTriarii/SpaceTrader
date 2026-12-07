# Generates the Space Trader line-art icons (106x110, 8-bit grayscale BMP, like the KOReader ones).
import math
from PIL import Image, ImageDraw
S = 8; W, H = 106 * S, 110 * S; LW = 3.6 * S

def ink_mask():
    m = Image.new('L', (W, H), 0)
    # rocket drawn upright on its own layer, then rotated
    r = Image.new('L', (W, H), 0); d = ImageDraw.Draw(r)
    cx, top, bw = W // 2, 120, 120
    pts = []
    for i in range(0, 41):  # ogive nose
        t = i / 40.0
        y = top + t * 260
        half = bw * math.sqrt(max(0.0, 1 - (1 - t) ** 2.2))
        pts.append((cx - half, y))
    left = pts; right = [(2 * cx - x, y) for x, y in pts]
    body_bot = 560
    d.line(left + [(cx - bw, body_bot)], fill=255, width=int(LW), joint='curve')
    d.line(right + [(cx + bw, body_bot)], fill=255, width=int(LW), joint='curve')
    d.line([(cx - bw, body_bot), (cx + bw, body_bot)], fill=255, width=int(LW))
    # fins
    d.line([(cx - bw, 420), (cx - bw - 110, 600), (cx - bw, body_bot)], fill=255, width=int(LW), joint='curve')
    d.line([(cx + bw, 420), (cx + bw + 110, 600), (cx + bw, body_bot)], fill=255, width=int(LW), joint='curve')
    # porthole
    d.ellipse([cx - 55, 300, cx + 55, 410], outline=255, width=int(LW))
    # nozzle and flame
    d.line([(cx - 55, body_bot), (cx - 70, body_bot + 50), (cx + 70, body_bot + 50), (cx + 55, body_bot)], fill=255, width=int(LW * 0.8), joint='curve')
    d.line([(cx - 45, body_bot + 80), (cx, body_bot + 170), (cx + 45, body_bot + 80)], fill=255, width=int(LW * 0.8), joint='curve')
    r = r.rotate(-38, resample=Image.BICUBIC, center=(W // 2, H // 2))
    k = 0.95
    r = r.resize((int(W * k), int(H * k)), Image.LANCZOS)
    full = Image.new('L', (W, H), 0); full.paste(r, (int(W * 0.14), int(H * -0.04)))
    r = full
    m.paste(255, (0, 0), r)
    # small ringed planet, bottom-left
    d2 = ImageDraw.Draw(m)
    pcx, pcy, pr = 170, 710, 85
    d2.ellipse([pcx - pr, pcy - pr, pcx + pr, pcy + pr], fill=0, outline=255, width=int(LW))
    ring = Image.new('L', (W, H), 0); dr = ImageDraw.Draw(ring)
    dr.ellipse([pcx - 145, pcy - 38, pcx + 145, pcy + 38], outline=255, width=int(LW * 0.9))
    ring = ring.rotate(20, resample=Image.BICUBIC, center=(pcx, pcy))
    m.paste(255, (0, 0), ring)
    return m

def save(img, path):
    img = img.resize((106, 110), Image.LANCZOS)
    p = img.convert('P', palette=Image.ADAPTIVE, colors=256)
    # explicit grayscale palette
    pal = []
    for i in range(256): pal += [i, i, i]
    p = Image.new('P', img.size); p.putpalette(pal); p.paste(img.convert('L'))
    p.save(path, format='BMP')

ink = ink_mask()
# normal: black line art on white
normal = Image.new('L', (W, H), 255); normal.paste(0, (0, 0), ink)
save(normal, 'spacetrader.bmp')
# focused: white line art in a black disc on white
foc = Image.new('L', (W, H), 255)
disc = Image.new('L', (W, H), 0); ImageDraw.Draw(disc).ellipse([4 * S, 4 * S, W - 4 * S, H - 4 * S], fill=255)
foc.paste(0, (0, 0), disc); foc.paste(255, (0, 0), ink.point(lambda v: v if True else 0))
# keep ink only inside the disc
inside = Image.composite(ink, Image.new('L', (W, H), 0), disc)
foc = Image.new('L', (W, H), 255); foc.paste(0, (0, 0), disc); foc.paste(255, (0, 0), inside)
save(foc, 'spacetrader_f.bmp')
for n in ('spacetrader', 'spacetrader_f'):
    Image.open(n + '.bmp').convert('RGB').save(n + '_preview.png')
