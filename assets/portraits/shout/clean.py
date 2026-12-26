# The shouting drawings without the light and without the paper: art/NAME.png from the sources.
#   uv run --with numpy,scipy,pillow,opencv-python-headless clean.py [NAME ...] [--sheets DIR] [--spots] [--measure]
# All of it is told in ../maps/format.md, "The shouting drawings". clean/NAME.json holds what one drawing needs.
import sys, os, json, argparse
from concurrent.futures import ProcessPoolExecutor
import numpy as np, cv2
from light import *

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES = os.environ.get('SHOUT_SOURCES', 'J:/Users/Dudu/Documents/Programas/XMvSF2/previews/shouting-portraits')
SCRATCH = os.environ.get('SHOUT_SCRATCH', 'J:/Users/Dudu/Documents/Programas/XMvSF2/wt/shout-scratch')
FILES = {
    'akuma': 'Akuma', 'amingo': 'Amingo', 'anakaris': 'Anakaris', 'bb_hood': 'B.B. Hood', 'blackheart': 'Blackheart', 'cable': 'Cable', 'cammy': 'Cammy',
    'captain_america': 'Captain America', 'captain_commando': 'Captain Commando', 'chun_li': 'Chun-Li', 'colossus': 'Colossus', 'cyclops': 'Cyclops', 'dan': 'Dan',
    'dhalsim': 'Dhalsim', 'doctor_doom': 'Doctor Doom', 'felicia': 'Felicia', 'gambit': 'Gambit', 'guile': 'Guile', 'hayato': 'Hayato', 'hiryu': 'Strider', 'hulk': 'Hulk',
    'iceman': 'Iceman', 'ironman': 'Iron Man', 'jill': 'Jill', 'jin': 'Jin', 'juggernaut': 'Juggernaut', 'ken': 'Ken', 'kobun': 'Servbot', 'm_bison': 'M. Bison',
    'magneto': 'Magneto', 'marrow': 'Marrow', 'megaman': 'Mega Man', 'morrigan': 'Morrigan', 'nash': 'Charlie', 'omega_red': 'Omega Red', 'psylocke': 'Psylocke',
    'rogue': 'Rogue', 'roll': 'Roll', 'ruby_heart': 'Ruby Heart', 'ryu': 'Ryu', 'sabretooth': 'Sabretooth', 'sakura': 'Sakura', 'sentinel': 'Sentinel',
    'shumagorath': 'Shuma-Gorath', 'silver_samurai': 'Silver Samurai', 'sonson': 'SonSon (small)', 'spider_man': 'Spider-Man', 'spiral': 'Spiral', 'storm': 'Storm',
    'thanos': 'Thanos', 'tron': 'Tron Bonne', 'venom': 'Venom', 'war_machine': 'War Machine', 'wolverine': 'Wolverine (Adamantium)', 'wolverine_bone': 'Wolverine (Bone)',
    'zangief': 'Zangief'}


def source(name):
    return read(os.path.join(SOURCES, 'full-art', FILES[name] + '.png'))


def settings(name):
    path = os.path.join(HERE, 'clean', name + '.json')
    return json.load(open(path)) if os.path.exists(path) else {}


# The table that turns the six CMYK files into RGB, learned once
def table():
    path = os.path.join(SCRATCH, 'conversion.npy')
    if not os.path.exists(path):
        os.makedirs(SCRATCH, exist_ok=True)
        lits = {n: source(n) for n in PAIRS}
        np.save(path, conversion(SOURCES, lits, {n: find(l) for n, l in lits.items()}))
    return np.load(path)


# The drawing on its paper, the light off; kept in the scratch folder
def unlit(name):
    path = os.path.join(SCRATCH, 'unlit', name + '.png')
    if not os.path.exists(path):
        if name in PAIRS:
            out = convert(clean_cmyk(SOURCES, name), table())
        elif settings(name).get('light', True) is None:
            out = source(name)
        else:
            lit = source(name)
            p = settings(name).get('light') or find(lit)
            print(name, 'light', p, flush=True)
            out = take_off(lit, p, dabs=settings(name).get('dabs', []))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        cv2.imwrite(path, np.uint8(np.round(out[..., ::-1] * 255)))
    return cv2.imread(path)[..., ::-1].astype(np.float32) / 255


def polygon(shape, path):
    mask = np.zeros(shape, np.uint8)
    cv2.fillPoly(mask, [np.array(path, np.int32)], 1)
    return mask > 0


def points(text):
    return [tuple(int(v) for v in p.split(',')) for p in text.split()]


DISK = lambda r: cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1, 2 * r + 1))


# What is paper: what the paper's colour reaches from outside without passing a gap in the ink that is
# narrower than 2 * GAP, and the holes clean/NAME.json names. Returns it with the enclosed spots of paper
# colour that are not named, for a person to look at.
GAP, EDGE, NOOK = 4, 32, 40
def paper_of(im, told):
    h, w = im.shape[:2]
    soft = cv2.GaussianBlur(im, (0, 0), 1)
    r, g, b = soft[..., 0], soft[..., 1], soft[..., 2]
    # The paper is a warm white, more orange beside the ink; never green, blue or grey
    tint = told.get('tint', [.86, .56, .3])
    open_ = (r > tint[0]) & (g > tint[1]) & (b > tint[2]) & (r - g > .03) & (g - b > .02)
    # A pale wash of paint is pinker than the paper: its blue falls off less than half as much as its green
    even = cv2.GaussianBlur(im, (0, 0), 2.5)
    open_ &= (even[..., 1] - even[..., 2]) > told.get('pink', .65) * (even[..., 0] - even[..., 1])
    for wall in told.get('walls', []):
        line = np.zeros((h, w), np.uint8)
        cv2.polylines(line, [np.array(points(wall), np.int32)], False, 1, 3)
        open_ &= line == 0
    for path in told.get('keep', []) + told.get('hold', []):
        open_ &= ~polygon((h, w), points(path))
    for path in told.get('drop', []):
        open_ |= polygon((h, w), points(path))
    gap = told.get('gap', GAP)
    wide = cv2.copyMakeBorder(open_.astype(np.uint8), gap + 1, gap + 1, gap + 1, gap + 1, cv2.BORDER_REPLICATE)
    wide = cv2.erode(wide, DISK(gap))[gap + 1:-gap - 1, gap + 1:-gap - 1]
    n, label, stat, _ = cv2.connectedComponentsWithStats(wide, connectivity=4)
    out = np.zeros(n, bool)
    for edge in (label[0], label[-1], label[:, 0], label[:, -1]):
        out[np.unique(edge)] = True
    for x, y in [points(p)[0] for p in told.get('inside', [])]:
        out[label[y, x]] = False
    for x, y in [points(p)[0] for p in told.get('holes', [])]:
        k = label[max(0, y - 6):y + 7, max(0, x - 6):x + 7]
        k = k[k > 0]
        if not len(k):
            print('  no paper at', x, y)
        else:
            out[np.bincount(k).argmax()] = True
    for path in told.get('drop', []):
        k = np.unique(label[polygon((h, w), points(path))])
        out[k] = True
    out[0] = False
    # The sheet's own edge shows as a line at the sides of many scans and cuts the paper off from there
    ring = np.zeros((h, w), bool)
    ring[EDGE:-EDGE, [EDGE, -EDGE]] = ring[[EDGE, -EDGE], EDGE:-EDGE] = True
    for k in np.unique(label[ring]):
        out[k] |= k > 0 and stat[k, 4] > .03 * h * w and not any(polygon((h, w), points(p))[label == k].any() for p in told.get('keep', []))
    seed = out[label]
    for a, line in ((seed, open_), (seed[:, ::-1], open_[:, ::-1]), (seed.T, open_.T), (seed.T[:, ::-1], open_.T[:, ::-1])):
        rows = a[:, EDGE:EDGE + 12].all(1)
        a[rows, :EDGE] = line[rows, :EDGE] = True
    # back up to the ink, and a little way into the nooks
    grown = cv2.dilate(seed.astype(np.uint8), DISK(gap)) > 0
    grown &= open_
    for _ in range(told.get('nook', 3)):
        grown |= (cv2.dilate(grown.astype(np.uint8), DISK(1)) > 0) & open_
    # narrow nooks, through gaps half as wide but no deeper than NOOK
    thin = cv2.erode(open_.astype(np.uint8), DISK(2)) > 0
    front = grown.copy()
    for _ in range(told.get('deep', NOOK) // 2):
        front |= (cv2.dilate(front.astype(np.uint8), DISK(2)) > 0) & (thin | grown)
    grown |= (cv2.dilate((front & ~grown).astype(np.uint8), DISK(3)) > 0) & open_
    # slivers of plain paper shut in between two lines of the outline
    rest = open_ & ~grown
    m, lab, st, _ = cv2.connectedComponentsWithStats(rest.astype(np.uint8), connectivity=4)
    close = cv2.dilate(grown.astype(np.uint8), DISK(7)) > 0
    tint = cv2.blur(np.where(grown[..., None], im, 0), (61, 61)) / np.maximum(cv2.blur(grown.astype(np.float32), (61, 61)), .02)[..., None]
    for k in np.flatnonzero((st[:, 4] >= 8) & (st[:, 4] < 700)):
        x, y, ww, hh, _ = st[k]
        box = (slice(y, y + hh), slice(x, x + ww))
        here = lab[box] == k
        if k and close[box][here].any() and np.abs(np.median(im[box][here], 0) - np.median(tint[box][here], 0)).max() < .07:
            grown[box] |= here
    left = [(stat[k, 4], label == k) for k in range(1, n) if not out[k] and stat[k, 4] >= 60]
    spots = []
    for area, where in left:
        d = cv2.distanceTransform(where.astype(np.uint8), cv2.DIST_L2, 3)
        y, x = np.unravel_index(d.argmax(), d.shape)
        spots.append((int(area), int(x), int(y), [round(float(v), 2) for v in np.median(im[where], 0)]))
    return grown, sorted(spots, reverse=True)


# Cut the drawing out: a pixel on the outer slope of the outline takes the ink's colour and as much
# cover as it has ink, so nothing of the paper stays in it.
def cut(im, paper, told):
    h, w = im.shape[:2]
    figure = ~paper
    # thin pale strokes that the three clean-ups below would take for stain or dust
    held = np.zeros((h, w), bool)
    for path in told.get('hold', []):
        held |= polygon((h, w), points(path)) & figure
    # crumbs of orange stain that hang on the outline
    solid = cv2.morphologyEx(figure.astype(np.uint8), cv2.MORPH_OPEN, DISK(5))
    figure &= (cv2.dilate(solid, DISK(2)) > 0) | (cv2.GaussianBlur(im[..., 0], (0, 0), .8) < .72)
    # and dabs of it on the paper beside the outline: orange, small, with no ink towards the paper
    r, g, b = [cv2.GaussianBlur(im[..., k], (0, 0), .8) for k in range(3)]
    dab = figure & (r > .8) & (r - g > .15) & (g - b > .1)
    n, label, stat, _ = cv2.connectedComponentsWithStats(dab.astype(np.uint8), connectivity=8)
    beside = np.bincount(label[(cv2.dilate((~figure).astype(np.uint8), DISK(2)) > 0) & dab], minlength=n)
    gone = (beside >= 6) & (stat[:, 4] < 1500) & (beside > .12 * stat[:, 4])
    gone[0] = False
    figure &= ~gone[label]
    figure |= held
    # dust: small pieces that lie apart
    n, label, stat, _ = cv2.connectedComponentsWithStats(figure.astype(np.uint8), connectivity=8)
    main = label == 1 + stat[1:, 4].argmax()
    far = cv2.distanceTransform((~main).astype(np.uint8), cv2.DIST_L2, 5)
    soft = cv2.GaussianBlur(im, (0, 0), 1)
    keep, loose = np.zeros(n, bool), []
    for k in range(1, n):
        x, y, ww, hh, area = stat[k]
        box = label[y:y + hh, x:x + ww] == k
        near, dark = far[y:y + hh, x:x + ww][box].min(), soft[y:y + hh, x:x + ww, 0][box].min()
        keep[k] = area >= 1500 or (near < 30 and area >= 90 and dark < .4) or (near < 8 and area >= 40 and dark < .35)
        if any(label[q[1], q[0]] == k for p in told.get('strokes', []) for q in [points(p)[0]]):
            keep[k] = True
        if keep[k] and not main[y:y + hh, x:x + ww][box].any():
            loose.append((int(area), int(x), int(y)))
    figure = keep[label] | held
    depth = cv2.distanceTransform(figure.astype(np.uint8), cv2.DIST_L2, 5)
    tint = cv2.blur(np.where(figure[..., None], 0, im), (41, 41)) / np.maximum(cv2.blur((~figure).astype(np.float32), (41, 41)), .02)[..., None]
    rim = figure & (depth <= 5)
    ys, xs = np.nonzero(rim)
    lum = soft @ np.array([.5, .35, .15], np.float32)
    best = lum[ys, xs] - .02
    by, bx = ys.copy(), xs.copy()
    for dy in range(-4, 5):
        for dx in range(-4, 5):
            if dx * dx + dy * dy > 17:
                continue
            Y, X = np.clip(ys + dy, 0, h - 1), np.clip(xs + dx, 0, w - 1)
            v = np.where(figure[Y, X] & (depth[Y, X] > depth[ys, xs]), lum[Y, X], 9)
            better = v < best
            best[better], by[better], bx[better] = v[better], Y[better], X[better]
    ink, back, own = soft[by, bx], tint[ys, xs], im[ys, xs]
    span = back - ink
    weight = np.where((span[:, :1] > .4), np.array([1, .15, .05]), np.array([1, 1, 1]))
    cover = ((back - own) * span * weight).sum(1) / np.maximum((span * span * weight).sum(1), 1e-4)
    cover = np.clip((cover - .1) / .82, 0, 1)
    outer = (by != ys) | (bx != xs)
    alone = lum[ys, xs] > (tint[ys, xs] @ np.array([.5, .35, .15])) - .12     # nothing darker near: paper left over
    alpha = figure.astype(np.float32)
    alpha[ys[outer], xs[outer]] = cover[outer]
    alpha[ys[~outer & alone], xs[~outer & alone]] = 0
    # paint just inside a thin outline, where the cover does not open to the paper, is whole
    n, label = cv2.connectedComponents(((alpha < .9) | ~figure).astype(np.uint8), connectivity=4)
    open_ = np.zeros(n, bool)
    open_[0] = open_[label[~figure]] = True
    alpha[~open_[label]] = 1
    for path in told.get('solid', []):
        alpha[figure & polygon((h, w), points(path))] = 1
    out = im.copy()
    part = outer & (cover < .97) & (alpha[ys, xs] < 1)
    out[ys[part], xs[part]] = np.minimum(ink[part], own[part])
    return np.dstack([out, alpha]), loose


def edges(alpha):
    found = []
    for side, line in (('left', alpha[:, 1]), ('top', alpha[1]), ('right', alpha[:, -2]), ('bottom', alpha[-2])):
        if (line > .5).sum() > 8:
            found.append(side)
    return found


def make(name):
    told = settings(name)
    im = unlit(name)
    paper, spots = paper_of(im, told)
    out, loose = cut(im, paper, told)
    os.makedirs(os.path.join(HERE, 'art'), exist_ok=True)
    a = np.uint8(np.round(np.clip(out, 0, 1) * 255))
    a[a[..., 3] == 0] = 0
    cv2.imwrite(os.path.join(HERE, 'art', name + '.png'), a[..., [2, 1, 0, 3]])
    return name, edges(out[..., 3]), spots, loose


# Each drawing on a dark and on a mid ground, and before and after
def sheets(folder, names):
    os.makedirs(folder, exist_ok=True)
    def on(name, ground, tall, wide):
        a = cv2.imread(os.path.join(HERE, 'art', name + '.png'), -1).astype(np.float32)
        c = a[..., 3:] / 255
        flat = a[..., :3] * c + np.array(ground[::-1], np.float32) * (1 - c)
        return fit(flat, tall, wide)
    def fit(im, tall, wide):
        k = min(tall / im.shape[0], wide / im.shape[1])
        return cv2.resize(im, None, fx=k, fy=k, interpolation=cv2.INTER_AREA)
    for kind in ('dark', 'mid', 'before-after'):
        cols, wide, tall = (4, 560, 420) if kind == 'before-after' else (6, 370, 480)
        rows = 3 if kind == 'before-after' else 2
        for page in range(0, len(names), cols * rows):
            sheet = np.full((rows * (tall + 16), cols * wide, 3), 128, np.float32)
            for i, name in enumerate(names[page:page + cols * rows]):
                y, x = i // cols * (tall + 16) + 14, i % cols * wide
                if kind == 'before-after':
                    tiles = [fit(source(name)[..., ::-1] * 255, tall, wide // 2 - 4), on(name, (92, 94, 112), tall, wide // 2 - 4)]
                else:
                    tiles = [on(name, (24, 24, 34) if kind == 'dark' else (128, 128, 128), tall, wide - 6)]
                for k, t in enumerate(tiles):
                    sheet[y:y + t.shape[0], x + k * wide // 2:x + k * wide // 2 + t.shape[1]] = t
            sheet = np.uint8(np.clip(sheet, 0, 255))
            for i, name in enumerate(names[page:page + cols * rows]):
                cv2.putText(sheet, name, (i % cols * wide + 2, i // cols * (tall + 16) + 11), 0, .42, (255, 255, 255), 1, cv2.LINE_AA)
            cv2.imwrite(os.path.join(folder, '%s-%d.png' % (kind, page // (cols * rows) + 1)), sheet)


# How well the light comes off, on the six drawings that exist without it. Nothing of them is in the
# curve (light.py) or in clean/NAME.json: their light is found in the lit drawing alone.
def measure(folder):
    os.makedirs(folder, exist_ok=True)
    for name in PAIRS:
        lit, real = source(name), convert(clean_cmyk(SOURCES, name), table())
        p = find(lit)
        got = take_off(lit, p)
        h, w = lit.shape[:2]
        y, x = np.mgrid[:h, :w]
        r, ink = red(p, x, y), real.min(2) < .55
        line = []
        for where in (r > .95 * p[3], (r > .02) & (r <= .95 * p[3]), r <= .02):
            line.append(' '.join('%4.1f' % v for v in 255 * np.abs(got - real)[where & ink].mean(0)))
        print('%-12s %s mean error of 255, red green blue: full light %s | fall %s | no light %s' % (name, p, *line), flush=True)
        cv2.imwrite(os.path.join(folder, 'measure-%s.png' % name), np.uint8(np.hstack([lit, got, real])[..., ::-1] * 255))


if __name__ == '__main__':
    ask = argparse.ArgumentParser()
    ask.add_argument('names', nargs='*')
    ask.add_argument('--sheets')
    ask.add_argument('--spots', action='store_true', help='list the enclosed spots of paper colour that stay in the figure')
    ask.add_argument('--measure', action='store_true', help='only compare the six drawings that exist without the light')
    ask = ask.parse_args()
    if ask.measure:
        sys.exit(measure(ask.sheets or SCRATCH))
    # SonSon's drawing was rebuilt by hand (sonson.png): cleaning her small sketch would overwrite it
    names = [n for n in ask.names or FILES if n != 'sonson']
    if len(names) < len(ask.names):
        print('sonson | left alone: art/sonson.png is the rebuilt drawing, sonson.png')
    table()
    with ProcessPoolExecutor(4) as pool:
        for name, side, spots, loose in pool.map(make, names):
            print(name, '| cut at', ' '.join(side) or 'none', '| loose pieces', len(loose), flush=True)
            if ask.spots:
                for s in [s for s in spots if s[0] > 250 and max(abs(a - b) for a, b in zip(s[3], (.99, .87, .75))) < .1][:14]:
                    print('   spot %d px at %d,%d colour %s' % s)
    if ask.sheets:
        sheets(ask.sheets, names)
