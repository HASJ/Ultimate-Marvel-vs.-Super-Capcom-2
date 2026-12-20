# Proof for seeded maps. Per fighter, two rows:
#   art | parts overlay (with the strokes) | portrait colours 1-6
#   palette ramps per part              | idle sprite colours 1-6
import sys, os, json, struct, re
from PIL import Image, ImageDraw

MAPS = 'J:/Users/Dudu/Documents/Programas/XMvSF2/mvc2-naomi-dc/assets/portraits/maps'
SCR = 'J:/Users/Dudu/AppData/Local/Temp/mvc2-seeded'
names, out = sys.argv[1].split(','), sys.argv[2]
S = int(sys.argv[3]) if len(sys.argv) > 3 else 260
HUES = [(255, 60, 60), (60, 200, 255), (255, 220, 40), (90, 255, 90), (255, 90, 255), (255, 150, 40),
        (150, 110, 255), (40, 255, 200), (255, 255, 255), (140, 140, 140), (255, 120, 170), (120, 200, 60)]


def palettes(j):
    d = open(os.path.join(MAPS, '../../../ports/build-dist/disc/PL%s_DAT.BIN' % j['id']), 'rb').read()
    st = struct.unpack_from('<I', d, 8)[0]
    return [[(lambda v: ((v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17))(
        struct.unpack_from('<H', d, st + 256 * c + 2 * s)[0]) for s in range(32)] for c in range(6)]


def sprite(j):
    t = open(os.path.join(SCR, j['id'] + '_codes', 'spr_%04x.txt' % j['idle'])).read()
    w, h = map(int, re.search(r': (\d+)x(\d+)', t).groups())
    px = [0] * (w * h)
    for bank, body in re.findall(r'bank (\d+)\s*\n([\s\S]*?)(?=bank |$)', t):
        g = ''.join(l[6:] for l in body.splitlines()[3:3 + h])
        for i, ch in enumerate(g):
            if ch in '0123456789abcdef':
                px[i] = 16 * int(bank) + int(ch, 16)
    return w, h, px


def fit(im, box, nearest=False):
    f = min(box / im.size[0], box / im.size[1])
    if nearest:
        f = min(f, 3)
    return im.resize((max(1, int(im.size[0] * f)), max(1, int(im.size[1] * f))), Image.NEAREST if nearest else Image.LANCZOS)


tiles = []
for n in names:
    j = json.load(open(os.path.join(MAPS, n + '.json')))
    x, y, w = j['crop']
    pal = palettes(j)
    art = Image.open(os.path.join(MAPS, '..', n + '.png')).convert('RGBA').crop((x, y, x + w, y + w))
    lut = open(os.path.join(MAPS, n + '.lut'), 'rb').read()
    row1 = [art]
    parts_file = os.path.join(SCR, n + '.parts')
    if os.path.exists(parts_file) and 'seeds' in j:
        lab = open(parts_file, 'rb').read()
        names_p = list(j['parts'].keys())
        ov = Image.new('RGBA', (w, w))
        ov.putdata([HUES[(v - 1) % len(HUES)] + (150,) if v else (0, 0, 0, 0) for v in lab])
        o2 = art.copy()
        o2.alpha_composite(ov)
        dr = ImageDraw.Draw(o2)
        for part, path in j['seeds']:
            pts = [(int(a) - x, int(b) - y) for a, b in (p.split(',') for p in path.split())]
            col = HUES[names_p.index(part) % len(HUES)]
            if len(pts) == 1:
                dr.ellipse([pts[0][0] - 5, pts[0][1] - 5, pts[0][0] + 5, pts[0][1] + 5], fill=(0, 0, 0), outline=col, width=3)
            else:
                dr.line(pts, fill=(0, 0, 0), width=7)
                dr.line(pts, fill=col, width=3)
        row1.append(o2)
    else:
        row1.append(art)
    for c in range(6):
        px = bytearray(w * w * 4)
        P = pal[c]
        for i in range(0, len(lut), 4):
            lo, hi, wt, a = lut[i], lut[i + 1], lut[i + 2], lut[i + 3]
            if a:
                A, B = P[lo], P[hi]
                px[i] = ((255 - wt) * A[0] + wt * B[0] + 127) // 255
                px[i + 1] = ((255 - wt) * A[1] + wt * B[1] + 127) // 255
                px[i + 2] = ((255 - wt) * A[2] + wt * B[2] + 127) // 255
                px[i + 3] = a
        row1.append(Image.frombytes('RGBA', (w, w), bytes(px)))
    sw, sh, sp = sprite(j)
    legend = Image.new('RGBA', (S * 2, S), (0, 0, 0, 0))
    dr = ImageDraw.Draw(legend)
    if 'parts' in j:
        for k, (part, spec) in enumerate(j['parts'].items()):
            yy = 6 + k * 18
            dr.rectangle([4, yy, 16, yy + 12], fill=HUES[k % len(HUES)])
            dr.text((20, yy), part, fill=(255, 255, 255))
            slots = ([spec['ink']] if spec.get('ink') is not None else ([j['ink']] if j.get('ink') is not None else [])) + spec['ramp']
            for m, s in enumerate(slots):
                dr.rectangle([90 + m * 26, yy, 110 + m * 26, yy + 12], fill=pal[0][s])
                dr.text((92 + m * 26, yy + 1), str(s), fill=(0, 0, 0) if sum(pal[0][s]) > 380 else (255, 255, 255))
    row2 = [legend, None]
    for c in range(6):
        im = Image.new('RGBA', (sw, sh))
        im.putdata([pal[c][v] + (255,) if v else (0, 0, 0, 0) for v in sp])
        row2.append(im)
    tiles.append((row1, row2))

sheet = Image.new('RGB', (S * 8, S * 2 * len(tiles)), (66, 66, 82))
for r, (row1, row2) in enumerate(tiles):
    for c, im in enumerate(row1):
        im = fit(im, S)
        sheet.paste(im, (c * S, 2 * r * S), im)
    for c, im in enumerate(row2):
        if im is None:
            continue
        if c == 0:
            sheet.paste(im, (0, (2 * r + 1) * S), im)
            continue
        im = fit(im, S, nearest=True)
        sheet.paste(im, (c * S + (S - im.size[0]) // 2, (2 * r + 1) * S + (S - im.size[1])), im)
sheet.save(out)
print('ok', out)
