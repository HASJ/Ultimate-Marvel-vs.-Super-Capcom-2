# The light over the shouting drawings: how it was laid, found again in a drawing, and taken off.
# clean.py uses it; ../maps/format.md, "The shouting drawings", tells the story.
#
# The light is one flat orange laid over the finished drawing with the blend "screen":
#   lit = 1 - (1 - clean) * (1 - LIGHT * strength)
# Its strength is full on the left, falls along one straight, slightly tilted band and is nothing right
# of it, always along the same curve. So a drawing's light is four numbers:
# [angle in degrees, where it begins to fall, where it ends, the most red it gives].
import numpy as np, cv2, os
from itertools import combinations_with_replacement
from scipy.optimize import minimize
from PIL import Image

LIGHT = np.array([.965, .573, .145], np.float32)       # over black: 246, 146, 37
AT = np.array([
    -0.02, -0.0187, 0.0187, 0.0563, 0.0938, 0.1313, 0.1688, 0.2062, 0.2438, 0.2812, 0.3188, 0.3563,
    0.3937, 0.4313, 0.4688, 0.5063, 0.5437, 0.5813, 0.6188, 0.6562, 0.6938, 0.7312, 0.7688, 0.8063,
    0.8438, 0.8813, 0.9188, 0.9563, 0.9938, 1.01])
FALL = np.array([
    1.0, 0.9995, 0.9804, 0.9567, 0.9326, 0.9073, 0.882, 0.8556, 0.8316, 0.8061, 0.7796, 0.7529,
    0.7268, 0.7013, 0.6734, 0.6438, 0.6145, 0.5854, 0.5532, 0.5164, 0.4822, 0.4385, 0.3922, 0.3362,
    0.2746, 0.2101, 0.1419, 0.0704, 0.0034, 0.0])
PAIRS = {'cyclops': 'cyclops.JPG', 'doctor_doom': 'Doom.jpg', 'guile': 'guile.JPG', 'hayato': 'hayato.JPG', 'hulk': 'hulk.JPG', 'jill': 'jill..JPG'}


def red(p, x, y, fall=FALL):
    angle, a, b, most = p
    angle = np.radians(angle)
    s = x * np.cos(angle) + y * np.sin(angle)
    return most * np.interp((s - a) / max(b - a, 1), AT, fall)


# The paper's own tint shows the light roughly, the black ink exactly: along the fall, the darkest ink
# in each short stretch is the light and nothing else. The first search takes small squares of the whole
# drawing, the second fits the four numbers to the darkest ink.
def find(lit, fall=FALL):
    h, w = lit.shape[:2]
    soft = cv2.GaussianBlur(lit, (0, 0), .8)
    T, H, V = 24, h // 24, w // 24
    q = soft[:H * T, :V * T].reshape(H, T, V, T, 3).transpose(0, 2, 1, 3, 4).reshape(H * V, T * T, 3)
    order = np.argsort(q[..., 0], 1)[:, :12]
    dark = np.take_along_axis(q, order[..., None], 1).mean(1)
    mid, rough = np.median(q, 1), q[..., 1].std(1)
    y, x = [(v.ravel() + .5) * T for v in np.mgrid[:H, :V]]
    seen = 1 - (1 - dark[:, 0]) / .945
    ink = dark[:, 2] < .55
    paper = (mid[:, 1] > .84) & (mid[:, 0] > .96) & (rough < .02) & (dark[:, 1] > .8)
    far = paper & (x > .8 * w)
    tint = np.median(mid[far, 1]) if far.sum() > 10 else .872
    veil = 1 - (1 - mid[:, 1]) / (1 - tint)
    ratio = LIGHT[1] / LIGHT[0]
    full = float(LIGHT[0])

    def cost(p):
        off = seen[ink] - red(p, x[ink], y[ink], fall)
        c = np.where(off < 0, np.minimum((off / .02) ** 2 * .5, 6), np.minimum(off / .03, 1)).mean()
        if paper.sum() > 30:
            c += .35 * np.minimum(np.abs(veil[paper] - ratio * red(p, x[paper], y[paper], fall)) / .12, 1).mean()
        return c

    tries = sorted((cost((t, a * w, (a + d) * w, full)), t, a, a + d)
                   for t in range(-14, 32, 3) for a in np.arange(-.3, .8, .05) for d in (.12, .2, .28, .36, .45, .55))
    rough = []
    for _, t, a, b in tries[:12]:
        at = np.array([t / 10, a, b])
        r = minimize(lambda z: cost((z[0] * 10, z[1] * w, z[2] * w, full)), at, method='Nelder-Mead',
                     options=dict(initial_simplex=at + np.vstack([np.zeros(3), np.diag([.3, .05, .05])]), maxiter=400, xatol=1e-4, fatol=1e-6))
        rough.append((r.fun, *r.x))
    rough.sort()

    # the darkest pixel of every 12 by 12
    T, H, V = 12, h // 12, w // 12
    q = soft[:H * T, :V * T, 0].reshape(H, T, V, T).transpose(0, 2, 1, 3).reshape(H * V, T * T)
    k = q.argmin(1)
    v = q[np.arange(len(q)), k]
    ty, tx = [c.ravel() * T for c in np.mgrid[:H, :V]]
    px, py = tx + k % T, ty + k // T

    def miss(z):
        p = (z[0] * 10, z[1] * w, z[2] * w, z[3])
        if p[2] < p[1] + 60 or not 0 <= z[4] <= .12 or not .85 < z[3] < .967:
            return 9
        c, s = np.cos(np.radians(p[0])), np.sin(np.radians(p[0]))
        along, across = px * c + py * s, py * c - px * s
        cell = np.floor(along / 25).astype(int) * 4 + np.clip((across - across.min()) / (np.ptp(across) + 1) * 4, 0, 3).astype(int)
        cell -= cell.min()
        order = np.lexsort((v, cell))
        first = np.r_[True, np.diff(cell[order]) > 0]
        n = np.diff(np.r_[np.flatnonzero(first), len(order)])
        at = order[np.flatnonzero(first) + np.minimum(2, n - 1)]     # the third darkest: a speck is no ink
        L = red(p, px[at], py[at], fall)
        off = v[at] - (1 - (1 - L) * (1 - z[4]))
        return np.where(off < 0, np.minimum(-off / .02, 4) * 1.5, np.minimum(off / .03, 1)).mean()

    angles = {round(r[1] + d, 2) for r in rough[:3] for d in (-.2, 0, .2)}
    starts = [(miss((t, a, a + d, full, .02)), t, a, a + d, full) for t in angles for a in np.arange(-.15, .75, .05) for d in np.arange(.15, .7, .06)]
    starts = sorted(starts)[:4] + [(0, *r[1:], full) for r in rough[:2]]
    best = None
    for weaker in (False, True):
        for _, t, a, b, most in starts if not weaker else [(0, *best[1][:3], m) for m in (.945, .91)]:
            z = np.array([t, a, b, most, .02])
            for step in (1, .3):
                r = minimize(miss, z, method='Nelder-Mead', options=dict(
                    initial_simplex=z + np.vstack([np.zeros(5), np.diag([.2 * step, .04 * step, .04 * step, -.01 * step, .02 * step])]), maxiter=400, xatol=1e-4, fatol=1e-5))
                z = r.x
            if best is None or r.fun < best[0]:
                best = (r.fun, z)
    z = best[1]
    if abs(z[3] - full) < .008:
        z[3] = full
    return [round(float(z[0] * 10), 1), round(float(z[1] * w), 1), round(float(z[2] * w), 1), round(float(z[3]), 3)]


# Some drawings have more of the light, or less of it, on one place alone, laid on or rubbed out with a
# soft brush. Such a dab has no form of its own, so clean/NAME.json keeps its strength on a coarse grid, in
# percent of the orange: `at` is the first point and `step` the way to the next one, both x,y. Around the grid
# it is nothing. The numbers come from the drawing: a flat paint that is also found where no light
# falls tells the light in each of its pixels, and so does the darkest ink.
def dab(told, x, y):
    grid = np.pad(np.array([[int(v) for v in row.split()] for row in told['rows']], np.float32) / 100, 2)
    (x0, y0), (dx, dy) = told['at'], told['step']
    return cv2.remap(grid, (x - x0) / dx + 2, (y - y0) / dy + 2, cv2.INTER_CUBIC, borderMode=cv2.BORDER_CONSTANT)


# Under the full light only the last 9 of 255 steps of the red are left. Green and blue come back almost
# whole, so the red takes their shape around each pixel (a guided filter) and keeps of its own
# only what stands out of the noise.
def take_off(lit, p, fall=FALL, dabs=()):
    h, w = lit.shape[:2]
    y, x = np.mgrid[:h, :w].astype(np.float32)
    r = red(p, x, y, fall).astype(np.float32)
    for told in dabs:
        r = np.maximum(r + LIGHT[0] * dab(told, x, y), 0)
    out = np.empty_like(lit)
    left = [1 - r * float(LIGHT[k] / LIGHT[0]) for k in range(3)]
    for k in (1, 2):
        out[..., k] = 1 - (1 - lit[..., k]) / left[k]
    raw = 1 - (1 - lit[..., 0]) / left[0]
    noise = np.minimum(.0025 / left[0], .2)
    guide = np.clip(out[..., 1:], 0, 1)
    smooth = guided(guide, np.clip(raw, -.5, 1.5), noise)
    rest = raw - smooth
    for sigma in (6, 2.5, 1.2):
        n = noise / (2 * sigma * 1.77) * 1.6
        g = cv2.GaussianBlur(rest, (0, 0), sigma)
        keep = g * g / (g * g + n * n)
        smooth += g * keep
        rest -= g * keep
    t = np.clip((noise - .004) / .012, 0, 1)      # where the light is weak the red stays as it is
    out[..., 0] = raw * (1 - t) + smooth * t
    return np.clip(out, 0, 1)


def guided(guide, v, noise, radius=10):
    mean = lambda a: cv2.blur(a, (2 * radius + 1,) * 2)
    a, b = guide[..., 0], guide[..., 1]
    ma, mb, mv = mean(a), mean(b), mean(v)
    aa, bb, ab = mean(a * a) - ma * ma + 4e-4, mean(b * b) - mb * mb + 4e-4, mean(a * b) - ma * mb
    av, bv = mean(a * v) - ma * mv, mean(b * v) - mb * mv
    det = aa * bb - ab * ab
    ka, kb = (bb * av - ab * bv) / det, (aa * bv - ab * av) / det
    k0 = mv - ka * ma - kb * mb
    return mean(ka) * a + mean(kb) * b + mean(k0)


# The six drawings without the light are CMYK without a profile. Where the light does not reach, the
# lit file shows the same pixels in RGB: that teaches the conversion, one for all six.
def terms(ink, degree=4):
    q = ink.reshape(-1, 4).astype(np.float64)
    out = [np.ones(len(q))]
    for d in range(1, degree + 1):
        for i in combinations_with_replacement(range(4), d):
            out.append(np.prod(q[:, i], 1))
    return np.stack(out, 1)


def read(path):
    a = np.asarray(Image.open(path))
    return a[..., :4].astype(np.float32) / 255


def clean_cmyk(folder, name):
    ink = read(os.path.join(folder, 'full-art-no-light', PAIRS[name]))
    return ink[:, ::-1] if name == 'doctor_doom' else ink   # Doom's file is mirrored


def conversion(folder, lits, lights):
    X, Y = [], []
    for name, lit in lits.items():
        h, w = lit.shape[:2]
        y, x = np.mgrid[:h, :w]
        dark = red(lights[name], x, y) <= 0
        dark &= x > .3 * w
        soft = [cv2.GaussianBlur(np.ascontiguousarray(v), (0, 0), 1.2) for v in (lit, clean_cmyk(folder, name))]
        pick = np.zeros((h, w), bool)
        pick[::6, ::6] = True
        X.append(soft[1][pick & dark]); Y.append(soft[0][pick & dark])
    X, Y = np.concatenate(X), np.concatenate(Y).astype(np.float64)
    # colours that no unlit spot has follow plain ink on white
    grid = np.stack(np.meshgrid(*[np.linspace(0, 1, 5)] * 4), -1).reshape(-1, 4)
    pull = .02 * np.sqrt(len(X) / len(grid))
    A = np.vstack([terms(X), pull * terms(grid)])
    B = np.vstack([Y, pull * (1 - grid[:, :3]) * (1 - grid[:, 3:])])
    return np.linalg.lstsq(A, B, rcond=None)[0]


def convert(ink, table):
    out = np.empty(ink.shape[:2] + (3,), np.float32)
    for y in range(0, len(ink), 200):
        out[y:y + 200] = (terms(ink[y:y + 200]) @ table).reshape(ink[y:y + 200].shape[:2] + (3,))
    return np.clip(out, 0, 1)
