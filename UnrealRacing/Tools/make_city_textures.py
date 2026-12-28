"""City surfaces: Brick, Stone, Paving and Bark from Poly Haven (CC0, see Content/CREDITS.md), the dusk sky,
and an original atlas of shop signs and lit shop windows. Usage: make_city_textures.py <downloads folder>"""
import sys, random
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

src, root = Path(sys.argv[1]), Path(__file__).parent.parent
OUT = (root / "Content/Textures", root / "WebPreview/tex")


def linear(p): c = np.asarray(Image.open(p).convert("RGB")) / 255.; return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
def srgb(c): c = np.clip(c, 0, 1); return (np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055) * 255 + .5).astype(np.uint8)


for name, asset, mean in (("Brick", "brick_wall_006", (.135, .066, .044)), ("Stone", "granite_wall", (.29, .25, .20)), ("Paving", "concrete_pavement_02", (.22, .205, .185)), ("Bark", "bark_platanus", (.115, .088, .064))):
    col = linear(src / f"{asset}_Diffuse.jpg"); m = col.mean((0, 1))
    c = Image.fromarray(srgb(col * np.array(mean) / m))
    n = np.array(Image.open(src / f"{asset}_nor_gl.jpg").convert("RGB")); n[..., 1] = 255 - n[..., 1]
    for o in OUT: c.save(o / f"T_{name}_C.jpg", quality=88); Image.fromarray(n).save(o / f"T_{name}_N.jpg", quality=90)


def rgbe(p):
    b = Path(p).read_bytes(); i = b.index(b"\n\n") + 2; j = b.index(b"\n", i); d = b[i:j].split(); h, w = int(d[1]), int(d[3]); q = j + 1
    out = np.zeros((h, w, 4), np.uint8)
    for y in range(h):
        q += 4
        for c in range(4):
            x = 0
            while x < w:
                n = b[q]; q += 1
                if n > 128: out[y, x:x + n - 128, c] = b[q]; q += 1; x += n - 128
                else: out[y, x:x + n, c] = np.frombuffer(b, np.uint8, n, q); q += n; x += n
    return out[..., :3] * np.ldexp(1., out[..., 3:].astype(int) - 136)


sky = np.clip(rgbe(src / "dusk2k.hdr") / 16, 0, 1) ** .4  # decode: pow(t, 2.5) * 16
Image.fromarray((sky * 255 + .5).astype(np.uint8)).save(root / "WebPreview/tex/T_Dusk.jpg", quality=92)

# Atlas, 2048 square. Top half: 16 fascia signs, 2 across. Bottom half: 8 shop interiors, 4 across.
A = Image.new("RGB", (2048, 2048)); D = ImageDraw.Draw(A)
F = "/usr/share/fonts/"
FONTS = {"sans": F + "opentype/inter/InterDisplay-Bold.otf", "wide": F + "opentype/inter/Inter-ExtraBold.otf", "serif": F + "truetype/dejavu/DejaVuSerif-Bold.ttf", "mono": F + "truetype/jetbrains-mono/JetBrainsMono-BoldItalic.ttf", "lean": F + "truetype/freefont/FreeSansBoldOblique.ttf"}
SIGNS = [("Salt Line Deli", "serif", "#12302f", "#f4e6c4"), ("NIGHT HERON", "wide", "#0b0d16", "#ff5a86"), ("Palmera Records", "lean", "#2a1030", "#ffc65c"), ("volta cycles", "sans", "#e9ecec", "#123c5a"),
         ("ORCHARD PHARMACY", "sans", "#f2f5f0", "#1d7a4a"), ("Blue Tile Noodles", "serif", "#0d2c52", "#e6f1ff"), ("LANTERN HOTEL", "serif", "#1a120c", "#ffb65a"), ("Kestrel Tailors", "serif", "#23201c", "#d9c39a"),
         ("Quayside Bakery", "lean", "#f0dfc0", "#6b2d17"), ("REDLINE PARTS", "mono", "#160707", "#ff4a34"), ("MOONTIDE CINEMA", "wide", "#190a24", "#ffe08a"), ("Terrazzo Gelato", "lean", "#f8c9cf", "#3a4b86"),
         ("harbour optics", "sans", "#0f1417", "#8fe0e8"), ("Fern & Fig", "serif", "#1f3524", "#e8e4cf"), ("CITY DRY CLEAN", "wide", "#dfe9ef", "#1a5b94"), ("Sixth Street Books", "serif", "#4a1518", "#f3dcb4")]
for i, (text, font, back, ink) in enumerate(SIGNS):
    x, y = (i % 2) * 1024, (i // 2) * 128
    D.rectangle((x, y, x + 1023, y + 127), fill=back)
    f = ImageFont.truetype(FONTS[font], 78); b = D.textbbox((0, 0), text, font=f); w = b[2] - b[0]
    if w > 940: f = ImageFont.truetype(FONTS[font], int(78 * 940 / w)); b = D.textbbox((0, 0), text, font=f); w = b[2] - b[0]
    p = (x + 512 - w / 2 - b[0], y + 64 - (b[1] + b[3]) / 2)
    glow = Image.new("RGB", (1024, 128), back); ImageDraw.Draw(glow).text((p[0] - x, p[1] - y), text, font=f, fill=ink)
    A.paste(Image.blend(Image.new("RGB", (1024, 128), back), glow.filter(ImageFilter.GaussianBlur(9)), .55), (x, y))
    D.text(p, text, font=f, fill=ink)
    D.rectangle((x + 8, y + 8, x + 1015, y + 119), outline=ink if i % 3 == 0 else back, width=3)

rnd = random.Random(12)
WALLS = ["#b58a5e", "#8fa3a6", "#c9b79a", "#7d5b4a", "#dcd3c2", "#6d7f74", "#a8806a", "#9aa7b8"]
for k in range(8):
    S = 512; im = Image.new("RGB", (S, S), WALLS[k]); d = ImageDraw.Draw(im)
    L, R_, T_, B = 70, S - 70, 90, S - 130  # back wall in one-point perspective
    mix = lambda c, f: tuple(int(v * f) for v in Image.new("RGB", (1, 1), c).getpixel((0, 0)))
    d.polygon([(0, 0), (S, 0), (R_, T_), (L, T_)], fill=mix("#efe6d6", .86)); d.polygon([(0, S), (S, S), (R_, B), (L, B)], fill=mix("#8a6f55", .72))
    d.polygon([(0, 0), (L, T_), (L, B), (0, S)], fill=mix(WALLS[k], .70)); d.polygon([(S, 0), (R_, T_), (R_, B), (S, S)], fill=mix(WALLS[k], .78))
    for j in range(1, 9): d.line([(S * j / 9, S), (L + (R_ - L) * j / 9, B)], fill=mix("#8a6f55", .55), width=2)
    for r in range(3):  # ceiling lights
        y = 22 + r * 24; s = .9 - r * .14; d.rectangle((256 - 150 * s, y, 256 + 150 * s, y + 7), fill="#fffaf0")
    goods = ["#d6543c", "#e8b23a", "#2f6d8e", "#f3efe4", "#4d7d4a", "#8b3f5a", "#27303a", "#d98a5a"]
    for r in range(4):  # shelves with stock
        y = T_ + 62 + r * 58; d.rectangle((L + 14, y, R_ - 14, y + 5), fill="#4a3a2c"); x = L + 18
        while x < R_ - 30:
            w, h = rnd.randint(7, 24), rnd.randint(16, 44)
            if rnd.random() < .86: d.rectangle((x, y - h, x + w, y - 1), fill=mix(rnd.choice(goods), rnd.uniform(.55, .95)))
            x += w + rnd.randint(1, 6)
        d.rectangle((L + 14, y + 6, R_ - 14, y + 13), fill=mix(WALLS[k], .55))
    for q in range(2 + k % 3):  # tables or counters in front
        x = 80 + q * 135 + rnd.randint(-15, 15); w = rnd.randint(70, 110)
        d.rectangle((x, 398, x + w, 410), fill="#5b4330"); d.rectangle((x + 6, 410, x + w - 6, 476), fill=mix("#3b2c22", .9))
        for _ in range(4): a = x + rnd.randint(5, w - 20); h = rnd.randint(12, 34); d.rectangle((a, 398 - h, a + rnd.randint(8, 18), 398), fill=mix(rnd.choice(goods), .9))
    for q in range(3): x = 110 + q * 146; d.line((x, 0, x, 120), fill="#1c1a18", width=2); d.ellipse((x - 15, 114, x + 15, 144), fill="#ffedc4")
    im = im.filter(ImageFilter.GaussianBlur(1.1))
    a = np.asarray(im).astype(float); yy, xx = np.mgrid[0:S, 0:S]; v = 1.12 - .55 * (((xx - 256) / 300) ** 2 + ((yy - 200) / 380) ** 2)
    A.paste(Image.fromarray(np.clip(a * v[..., None] * [1.04, .98, .86], 0, 255).astype(np.uint8)), ((k % 4) * 512, 1024 + (k // 4) * 512))
for o in OUT: A.save(o / "T_City.jpg", quality=90)
