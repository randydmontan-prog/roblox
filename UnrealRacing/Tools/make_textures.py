"""Generates the tiling surface textures (albedo + tangent normal) used by the game.
All procedural, so there are no third-party licences. Needs numpy and Pillow."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image

N = 1024
out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).parent.parent / "Content/Textures")
out.mkdir(parents=True, exist_ok=True)
rng = np.random.default_rng(7)
fx, fy = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N)
freq = np.hypot(fx, fy)


def noise(lo, hi, slope=1.0):
    """Tileable band-limited noise, zero mean and unit variance."""
    amp = np.where((freq >= lo) & (freq <= hi), np.maximum(freq, 1) ** -slope, 0)
    n = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * amp).real
    return (n - n.mean()) / n.std()


def cells(count):
    """Tileable Worley noise: distance to nearest and second-nearest point, and cell id."""
    p = rng.random((count, 2)) * N
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    d1 = np.full((N, N), 1e9, np.float32); d2 = d1.copy(); who = np.zeros((N, N), np.int32)
    r = int(4 * N / np.sqrt(count)) + 2
    for i, (cx, cy) in enumerate(p):
        ix = np.arange(int(cx) - r, int(cx) + r); iy = np.arange(int(cy) - r, int(cy) + r)
        if len(ix) > N: ix = np.arange(N); iy = np.arange(N)
        g = np.ix_(iy % N, ix % N)
        dx = np.abs(ix % N - cx); dy = np.abs(iy % N - cy)
        d = np.hypot(np.minimum(dx, N - dx)[None, :], np.minimum(dy, N - dy)[:, None]).astype(np.float32)
        a, b, w = d1[g], d2[g], who[g]
        near = d < a
        d2[g] = np.where(near, a, np.minimum(b, d)); d1[g] = np.where(near, d, a); who[g] = np.where(near, i, w)
    return d1, d2, who


def save(name, rgb, height, strength):
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8)).save(out / f"T_{name}_C.jpg", quality=90)
    Image.fromarray(((n * .5 + .5) * 255).astype(np.uint8)).save(out / f"T_{name}_N.jpg", quality=92)


def tint(base, *layers):
    c = np.ones((N, N, 3)) * np.array(base)
    for n, col in layers: c += n[..., None] * np.array(col)
    return c


# Asphalt: packed aggregate with a few pale stones, tar between them, faint cracks.
d1, d2, who = cells(9000)
stone = np.clip((d2 - d1) / 5, 0, 1); shade = rng.random(9000)[who]
c1, c2, _ = cells(14); crack = np.exp(-((c2 - c1 + 5 * noise(4, 60, 1)) / 1.6) ** 2) * (noise(1, 5) > .5)
patch = noise(1, 7, 1.2)
save("Asphalt", tint((.150, .150, .156), (stone * (shade - .5), (.085, .083, .078)), ((shade > .97) * stone, (.07, .066, .058)), (patch, (.010, .010, .010)), (crack, (-.09, -.09, -.09))),
     stone * (.55 + .45 * shade) - crack * 1.5 + .05 * noise(40, 400, .5), 1.1)

# Grass: dense directional blades over clumps, with dry and bare patches.
blade = np.zeros((N, N))
for a in np.linspace(0, np.pi, 7, endpoint=False):
    u = fx * np.cos(a) + fy * np.sin(a); v = -fx * np.sin(a) + fy * np.cos(a)
    k = np.exp(-(u / 150) ** 2 - (v / 22) ** 2) * (np.abs(u) > 30)
    s = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * k).real
    blade = np.maximum(blade, s / s.std())
blade = (blade - blade.mean()) / blade.std(); clump = noise(3, 24, 1); dry = np.clip(noise(1, 6, 1), 0, 2)
save("Grass", tint((.225, .285, .105), (blade, (.050, .062, .026)), (clump, (.018, .024, .006)), (dry, (.065, .040, .015))), blade * .5 + clump * .5, .8)

# Sand: wind ripples plus grain.
y = np.mgrid[0:N, 0:N][0] / N
rip = np.sin(2 * np.pi * 18 * y + 1.6 * noise(1, 6, 1.4)); grit = noise(120, 500, .2)
save("Sand", tint((.66, .50, .335), (rip, (.022, .018, .013)), (grit, (.030, .025, .019)), (noise(1, 10, 1), (.022, .016, .010))), rip * 2.2 + grit * .35, .32)

# Rock: horizontal strata broken by fractures.
lay = np.sin(2 * np.pi * (7 * y + .10 * noise(1, 8, 1.4))) + .6 * np.sin(2 * np.pi * (19 * y + .16 * noise(1, 10, 1.3)))
r1, r2, _ = cells(90); frac = np.exp(-((r2 - r1) / 3.5) ** 2); rough = noise(6, 300, 1)
save("Rock", tint((.52, .285, .175), (lay, (.055, .032, .020)), (rough, (.045, .030, .022)), (frac, (-.16, -.09, -.06))), lay * 1.6 + rough * 1.5 - frac * 3, .65)

# Concrete: paving slabs, trowel marks, stains and pinholes.
g = np.minimum(np.minimum(np.arange(N) % 512, 511 - np.arange(N) % 512), 99)
joint = np.exp(-(np.minimum(g[None, :], g[:, None]) / 3.0) ** 2); pin = noise(150, 480, .2) > 2.7
save("Concrete", tint((.53, .52, .50), (noise(2, 12, 1), (.030, .029, .027)), (noise(30, 400, .7), (.022, .022, .021)), (joint, (-.24, -.24, -.23)), (pin * 1., (-.16, -.16, -.16))), noise(20, 300, .9) * .35 - joint * 5 - pin * 1.2, .55)
print("wrote", sorted(p.name for p in out.glob("*.jpg")))


# Foliage cards: a spray of leaves and a spray of needles, colour filled out under the alpha
# so distant mip levels do not pick up a dark halo. Drawn at 2x and reduced.
def spray(name, paint):
    from PIL import ImageDraw, ImageFilter
    S = 1024
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    paint(ImageDraw.Draw(im), S)
    im = im.resize((512, 512), Image.LANCZOS)
    a = im.getchannel("A")
    solid = np.asarray(im.convert("RGB"), float); w = np.asarray(a, float)[..., None] / 255
    mean = (solid * w).sum((0, 1)) / w.sum()
    rgb = Image.fromarray((solid * w + mean * (1 - w)).astype(np.uint8))
    rgb.putalpha(a)
    rgb.save(out / f"T_{name}.png", optimize=True)
    print(name, "covers", round(float(w.mean()), 2), "mean", mean.round())


def leaves(d, S):
    def leaf(x, y, ang, L, wid):
        base = np.array([72, 98, 34]) * rng.uniform(.72, 1.28) + np.array([rng.uniform(-6, 22), 0, 0])
        t = np.linspace(0, 1, 11); prof = np.sin(np.pi * t ** .82) * wid
        ca, sa = np.cos(ang), np.sin(ang)
        pts = [(x + ca * L * u - sa * q, y + sa * L * u + ca * q) for u, q in zip(t, prof)] + [(x + ca * L * u + sa * q, y + sa * L * u - ca * q) for u, q in zip(t[::-1], prof[::-1])]
        d.polygon(pts, fill=(*np.clip(base, 0, 255).astype(int), 255))
        d.polygon(pts[:11], fill=(*np.clip(base * 1.13, 0, 255).astype(int), 255))
        d.line([(x, y), (x + ca * L * .95, y + sa * L * .95)], fill=(*np.clip(base * 1.35, 0, 255).astype(int), 255), width=3)
    twigs = [((S / 2, S), (S / 2 + 10, S * .12))] + [((S / 2, S * f), (S / 2 + sx * S * .40, S * (f - .26))) for f, sx in ((.86, 1), (.78, -1), (.60, 1), (.52, -1), (.36, 1), (.30, -1))]
    for a, b in twigs: d.line([a, b], fill=(74, 58, 40, 255), width=9)
    for a, b in twigs:
        th = np.arctan2(b[1] - a[1], b[0] - a[0])
        for u in np.linspace(.12, 1, 11):
            x, y = a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u
            for s in (-1, 1): leaf(x, y, th + s * rng.uniform(.5, 1.15), rng.uniform(78, 128), rng.uniform(17, 27))


def needles(d, S):
    twigs = [((S / 2, S), (S / 2, S * .03))]
    for f in np.linspace(.96, .16, 9):
        for sx in (-1, 1): twigs.append(((S / 2, S * f), (S / 2 + sx * S * .47 * min(1, f * 1.15 + .12), S * (f - .19))))
    for a, b in twigs: d.line([a, b], fill=(70, 54, 38, 255), width=8)
    for a, b in twigs:
        th = np.arctan2(b[1] - a[1], b[0] - a[0]); n = int(np.hypot(b[0] - a[0], b[1] - a[1]) / 6)
        for u in np.linspace(0, 1, n):
            x, y = a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u
            for s in (-1, 1):
                L, g = rng.uniform(34, 56), th + s * rng.uniform(.55, .95)
                c = np.array([44, 68, 40]) * rng.uniform(.7, 1.4)
                d.line([(x, y), (x + np.cos(g) * L, y + np.sin(g) * L)], fill=(*np.clip(c, 0, 255).astype(int), 255), width=6)


spray("Leaf", leaves)
spray("Needle", needles)
