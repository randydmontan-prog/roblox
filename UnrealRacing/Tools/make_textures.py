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
