# Sheets for checking a full-art map (format.md, "Full-art maps"). full.mjs writes the layers first.
#   look.py study [shout] NAME OUT.png         the painting on a grid, the idle sprite, its slots, the palettes
#   look.py proof DIR NAME OUT.png             painting, parts and the whole figure in six colours with the sprite
#   look.py zoom  DIR NAME OUT.png X,Y,W,H [COLOUR] [OUT.png X,Y,W,H [COLOUR]]...
#                                              each area: painting on a grid, part outlines, one colour
#   look.py tiles DIR NAME OUTPREFIX [COLOUR]  the whole figure in overlapping zooms, one file each
# DIR is full, v2 or shout: the last is the drawings of ../shout/art (format.md, "The shouting drawings").
# Several agents draw at the same time, so two run at a time on the PC.
import sys, os, json, re, struct, subprocess, colorsys, msvcrt, time
from PIL import Image, ImageDraw

MAPS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCR = os.environ.get('PORTRAIT_SCRATCH', 'J:/Users/Dudu/AppData/Local/Temp/mvc2-seeded')
LOOK = SCR + '/look'


# The disc and the sprite exporter: in this tree, or in the main one when this is a worktree without them
def in_tree(path):
    here = os.path.join(MAPS, '../../..', path)
    if os.path.exists(here):
        return here
    git = subprocess.run(['git', '-C', MAPS, 'rev-parse', '--path-format=absolute', '--git-common-dir'], check=True, capture_output=True, text=True, creationflags=0x08000000)
    return os.path.join(git.stdout.strip(), '..', path)


BG = (92, 94, 112)
HUES = [(255, 60, 60), (60, 180, 255), (255, 225, 40), (80, 235, 80), (255, 80, 255), (255, 140, 30), (140, 100, 255),
        (30, 255, 205), (255, 255, 255), (125, 85, 45), (255, 160, 190), (165, 200, 30), (30, 90, 190), (120, 120, 120),
        (215, 200, 150), (0, 140, 100), (150, 30, 80), (150, 210, 255)]
# more hues for maps with more parts, a golden angle apart in three strengths
HUES += [tuple(round(255 * v) for v in colorsys.hsv_to_rgb(n * .618 % 1, (1, .55, .8)[n % 3], (1, .9, .6)[n % 3])) for n in range(110)]


# Wait for one of two places, half a minute at most; the lock goes when the program ends
def queue():
    end = time.time() + 30
    while time.time() < end:
        for n in range(2):
            f = open('%s/look-%d.lock' % (SCR, n), 'a+b')
            f.seek(0)
            try:
                msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
                return f
            except OSError:
                f.close()
        time.sleep(.2)


def layers(d, name):
    tag = '%s/%s-%s' % (LOOK, d, name)
    m = json.load(open(tag + '.json'))
    w, h = m['w'], m['h']
    src = Image.frombytes('RGBA', (w, h), open(tag + '.src', 'rb').read())
    # the glow around the figure is not part of the map
    src.putalpha(src.getchannel('A').point(lambda a: 0 if a <= 160 else round(255 * (a - 160) / 95)))
    raw = open(tag + '.six', 'rb').read()
    six = [Image.frombytes('RGBA', (w, h), raw[c * w * h * 4:(c + 1) * w * h * 4]) for c in range(6)]
    lab = Image.frombytes('L', (w, h), open(tag + '.labels', 'rb').read())
    return m, src, six, lab


def on(im, bg=BG):
    out = Image.new('RGBA', im.size, bg + (255,))
    out.alpha_composite(im)
    return out.convert('RGB')


# Each part in its own hue, shaded by the painting's light
def parts_view(src, lab):
    light = src.convert('L').point(lambda v: 60 + v * 195 // 255)
    out = Image.new('RGB', src.size, BG)
    for k in range(1, max(lab.getextrema()) + 1):
        hue = HUES[(k - 1) % len(HUES)]
        flat = Image.merge('RGB', [light.point(lambda v, c=c: v * c // 255) for c in hue])
        out.paste(flat, (0, 0), lab.point(lambda v, k=k: 255 if v == k else 0))
    return out


def legend(dr, m, x, y, col=1):
    for k, part in enumerate(m['parts']):
        cx, cy = x, y + k * 16
        dr.rectangle([cx, cy, cx + 11, cy + 11], fill=HUES[k % len(HUES)], outline=(0, 0, 0))
        dr.text((cx + 15, cy), part, fill=(255, 255, 255), stroke_width=2, stroke_fill=(0, 0, 0))


def sprite_im(m, c):
    s = m['sprite']
    im = Image.new('RGBA', (s['width'], s['height']))
    P = m['colors'][c]
    im.putdata([tuple(P[v]) + (255,) if v else (0, 0, 0, 0) for v in s['pixels']])
    return im


def grid(im, x0, y0, f, step):
    dr = ImageDraw.Draw(im, 'RGBA')
    w, h = im.size
    u = -(-x0 // step) * step
    while (u - x0) * f < w:
        p = (u - x0) * f
        dr.line([(p, 0), (p, h)], fill=(255, 255, 255, 190 if u % (5 * step) == 0 else 85))
        dr.text((p + 2, 1), str(u), fill=(255, 255, 0), stroke_width=2, stroke_fill=(0, 0, 0))
        u += step
    u = -(-y0 // step) * step
    while (u - y0) * f < h:
        p = (u - y0) * f
        dr.line([(0, p), (w, p)], fill=(255, 255, 255, 190 if u % (5 * step) == 0 else 85))
        dr.text((2, p + 1), str(u), fill=(255, 255, 0), stroke_width=2, stroke_fill=(0, 0, 0))
        u += step


def proof(d, name, out):
    m, src, six, lab = layers(d, name)
    w, h = m['w'], m['h']
    H = 860
    f = H / h
    W = round(w * f)
    tiles = [on(src), parts_view(src, lab)] + [on(s) for s in six]
    sheet = Image.new('RGB', (4 * (W + 8), 2 * (H + 8)), (40, 40, 52))
    for k, im in enumerate(tiles):
        x, y = (k % 4) * (W + 8), (k // 4) * (H + 8)
        sheet.paste(im.resize((W, H), Image.LANCZOS), (x, y))
        if k >= 2:
            sp = sprite_im(m, k - 2)
            g = max(1, int(min(W * .36 / sp.size[0], H * .24 / sp.size[1]) * 2) / 2)
            sp = sp.resize((round(sp.size[0] * g), round(sp.size[1] * g)), Image.NEAREST)
            sheet.paste(sp, (x + W - sp.size[0], y + H - sp.size[1]), sp)
    dr = ImageDraw.Draw(sheet)
    legend(dr, m, W + 12, 4)
    for k in range(6):
        dr.text((((k + 2) % 4) * (W + 8) + 4, ((k + 2) // 4) * (H + 8) + 4), 'colour %d' % (k + 1), fill=(255, 255, 255), stroke_width=2, stroke_fill=(0, 0, 0))
    sheet.save(out)
    print('ok', out, sheet.size)


def zoom(d, name, out, area, colour=None, data=None):
    m, src, six, lab = data or layers(d, name)
    x, y, w, h = area
    x, y = max(x, m['left']), max(y, m['top'])
    w, h = min(w, m['left'] + m['w'] - x), min(h, m['top'] + m['h'] - y)
    X, Y = x - m['left'], y - m['top']
    box = (X, Y, X + w, Y + h)
    f = min(840 / w, 900 / h, 10)
    size = (round(w * f), round(h * f))
    src, lab = src.crop(box), lab.crop(box)
    art = on(src).resize(size, Image.LANCZOS)
    a = art.copy()
    grid(a, x, y, f, 10 if w <= 170 else 20 if w <= 340 else 50)
    b = art.copy()
    dr = ImageDraw.Draw(b)
    px = lab.load()
    for j in range(h):
        for i in range(w):
            v = px[i, j]
            for (i2, j2, seg) in ((i + 1, j, (i + 1, j, i + 1, j + 1)), (i, j + 1, (i, j + 1, i + 1, j + 1))):
                if i2 >= w or j2 >= h:
                    continue
                u = px[i2, j2]
                if u != v and u and v:
                    q = [c * f for c in seg]
                    dx, dy = (1, 0) if seg[0] == seg[2] else (0, 1)
                    dr.line([q[0] - dx, q[1] - dy, q[2] - dx, q[3] - dy], fill=HUES[(v - 1) % len(HUES)], width=2)
                    dr.line([q[0] + dx, q[1] + dy, q[2] + dx, q[3] + dy], fill=HUES[(u - 1) % len(HUES)], width=2)
    c = parts_view(src, lab).resize(size, Image.NEAREST if f >= 3 else Image.LANCZOS)
    legend(ImageDraw.Draw(c), m, 4, 4)
    e = on(six[(colour or 1) - 1].crop(box)).resize(size, Image.LANCZOS)
    ImageDraw.Draw(e).text((4, 4), 'colour %d' % (colour or 1), fill=(255, 255, 255), stroke_width=2, stroke_fill=(0, 0, 0))
    wide = size[0] * 4 + 24 <= 2560
    panels = [a, b, c, e]
    cols = 4 if wide else 2
    rows = -(-4 // cols)
    sheet = Image.new('RGB', (cols * (size[0] + 8), rows * (size[1] + 8)), (20, 20, 28))
    for k, im in enumerate(panels):
        sheet.paste(im, ((k % cols) * (size[0] + 8), (k // cols) * (size[1] + 8)))
    sheet.save(out)
    print('ok', out, 'area', [x, y, w, h], 'scale %.1f' % f)


def tiles(d, name, prefix, colour=None, side=250):
    if d == 'shout':
        side = 400
    data = layers(d, name)
    m, src, six, lab = data
    n = 0
    step = side - 30
    y = m['top']
    while y < m['top'] + m['h'] - 30:
        x = m['left']
        while x < m['left'] + m['w'] - 30:
            box = (x - m['left'], y - m['top'], x - m['left'] + side, y - m['top'] + side)
            seen = lab.crop(box).histogram()
            if side * side - seen[0] > 900:
                n += 1
                zoom(d, name, '%s-%02d.png' % (prefix, n), (x, y, side, side), colour, data)
            x += step
        y += step


def study(name, out, d=None):
    j = None
    for folder in ('full', 'v2', '.') if d != 'shout' else ('v2',):
        p = os.path.join(MAPS, folder, name + '.json')
        if os.path.exists(p):
            j = json.load(open(p))
            break
    if d == 'shout':
        art = Image.open(os.path.join(MAPS, '../shout/art', name + '.png')).convert('RGBA')
    else:
        art = Image.open(os.path.join(MAPS, '..', name + '.png')).convert('RGBA')
        art.putalpha(art.getchannel('A').point(lambda a: 0 if a <= 160 else round(255 * (a - 160) / 95)))
    box = art.getbbox()
    x0, y0, x1, y1 = max(0, box[0] - 4), max(0, box[1] - 4), min(art.size[0], box[2] + 4), min(art.size[1], box[3] + 4)
    f = 1500 / (y1 - y0)
    a = on(art.crop((x0, y0, x1, y1)).resize((round((x1 - x0) * f), 1500), Image.LANCZOS))
    grid(a, x0, y0, f, 100 if d == 'shout' else 50)
    dat = in_tree('ports/build-dist/disc/PL%s_DAT.BIN' % j['id'])
    d = open(dat, 'rb').read()
    st = struct.unpack_from('<I', d, 8)[0]
    pal = [[tuple((v >> k & 15) * 17 for k in (8, 4, 0)) for v in struct.unpack_from('<32H', d, st + 256 * c)] for c in range(6)]
    folder = '%s/%s_codes' % (SCR, j['id'])
    txt = '%s/spr_%04x.txt' % (folder, j['idle'])
    if not os.path.exists(txt):
        subprocess.run([in_tree('tools/c/build/sprite_export.exe'), '--dat', dat,
                        '--spr', str(j['idle']), '--out', folder, '--codes'], check=True, capture_output=True, creationflags=0x08000000)
    t = open(txt).read()
    sw, sh = map(int, re.search(r': (\d+)x(\d+)', t).groups())
    px = [0] * (sw * sh)
    for bank, body in re.findall(r'bank (\d+)\s*\n([\s\S]*?)(?=bank |$)', t):
        g = ''.join(l[6:] for l in body.splitlines()[3:3 + sh])
        for i, ch in enumerate(g):
            if ch in '0123456789abcdef':
                px[i] = 16 * int(bank) + int(ch, 16)
    count = [px.count(s) for s in range(32)]
    used = [s for s in range(1, 32) if count[s]]

    def spr(c, g, hot=None):
        im = Image.new('RGBA', (sw, sh))
        im.putdata([((255, 0, 255) if v == hot else tuple(int(q * .35 + 40) for q in pal[c][v]) if hot else pal[c][v]) + (255,) if v else (0, 0, 0, 0) for v in px])
        return im.resize((round(sw * g), round(sh * g)), Image.NEAREST)
    RW = 1050
    sheet = Image.new('RGB', (a.size[0] + RW + 10, 1500), (62, 63, 78))
    sheet.paste(a, (0, 0))
    X = a.size[0] + 10
    dr = ImageDraw.Draw(sheet)
    g = min(5, 560 / sh, 520 / sw)
    im = spr(0, g)
    sheet.paste(im, (X, 0), im)
    g2 = min(2.5, 280 / sh, (RW - 530) / 3 / sw)
    for c in range(1, 6):
        im = spr(c, g2)
        sheet.paste(im, (X + 530 + ((c - 1) % 3) * int((RW - 530) / 3), ((c - 1) // 3) * 285), im)
    g3 = min(1.6, 145 / sw, 175 / sh)
    cols = RW // 150
    for k, s in enumerate(used):
        im = spr(0, g3, s)
        cx, cy = X + (k % cols) * 150, 580 + (k // cols) * 195
        sheet.paste(im, (cx, cy + 14), im)
        dr.text((cx, cy), 'slot %d' % s, fill=(255, 255, 255))
    y = 1500 - 2 * 100
    for s in range(32):
        cx, cy = X + (s % 16) * 64, y + (s // 16) * 98
        dr.text((cx, cy), '%d: %d px' % (s, count[s]), fill=(255, 255, 255) if count[s] else (130, 130, 130))
        for c in range(6):
            dr.rectangle([cx, cy + 14 + c * 13, cx + 60, cy + 14 + c * 13 + 11], fill=pal[c][s])
    sheet.save(out)
    print(name, j['id'], 'idle', j['idle'], 'art box', [x0, y0, x1 - x0, y1 - y0], 'used slots', used, 'sheet', sheet.size)
    print('colour 1:', ' '.join('%d=%s' % (s, '%x%x%x' % tuple(v // 17 for v in pal[0][s])) for s in used))


cmd, arg = sys.argv[1], sys.argv[2:]
turn = queue()
if cmd == 'study':
    study(*arg) if arg[0] != 'shout' else study(arg[1], arg[2], 'shout')
elif cmd == 'proof':
    proof(*arg)
elif cmd == 'zoom':
    data, rest = layers(arg[0], arg[1]), arg[2:]
    while rest:
        out, area = rest.pop(0), [int(v) for v in rest.pop(0).split(',')]
        zoom(arg[0], arg[1], out, area, int(rest.pop(0)) if rest and rest[0].isdigit() else None, data)
elif cmd == 'tiles':
    tiles(arg[0], arg[1], arg[2], int(arg[3]) if len(arg) > 3 else None)
