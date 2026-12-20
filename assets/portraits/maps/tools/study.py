# Study sheet for one fighter: the art crop on a grid in full-image coordinates (left), and the
# idle sprite: in colour 1 at 4x, then one thumbnail per used slot with that slot in magenta,
# and the palette's first 32 slots in all six colours with each slot's pixel count in the sprite.
import sys, os, json, struct, re
from PIL import Image, ImageDraw

MAPS = 'J:/Users/Dudu/Documents/Programas/XMvSF2/mvc2-naomi-dc/assets/portraits/maps'
WORK = 'J:/Users/Dudu/AppData/Local/Temp/mvc2-palette-jrzs'
name, out = sys.argv[1], sys.argv[2]
crop = [int(v) for v in sys.argv[3].split(',')] if len(sys.argv) > 3 else None

j = json.load(open(os.path.join(MAPS, name + '.json')))
x, y, w = crop or j['crop']
d = open(os.path.join(MAPS, '../../../ports/build-dist/disc/PL%s_DAT.BIN' % j['id']), 'rb').read()
st = struct.unpack_from('<I', d, 8)[0]
pal = [[(lambda v: ((v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17))(
    struct.unpack_from('<H', d, st + 256 * c + 2 * s)[0]) for s in range(32)] for c in range(6)]

t = open(os.path.join(WORK, j['id'] + '_idle', 'spr_%04x.txt' % j['idle'])).read()
sw, sh = map(int, re.search(r': (\d+)x(\d+)', t).groups())
sp = [0] * (sw * sh)
for bank, body in re.findall(r'bank (\d+)\s*\n([\s\S]*?)(?=bank |$)', t):
    g = ''.join(l[6:] for l in body.splitlines()[3:3 + sh])
    for i, ch in enumerate(g):
        if ch in '0123456789abcdef':
            sp[i] = 16 * int(bank) + int(ch, 16)
count = [0] * 32
for v in sp:
    count[v] += 1

A = 760
art = Image.open(os.path.join(MAPS, '..', name + '.png')).convert('RGBA').crop((x, y, x + w, y + w)).resize((A, A), Image.LANCZOS)
bg = Image.new('RGBA', (A, A), (66, 66, 82, 255))
bg.alpha_composite(art)
dr = ImageDraw.Draw(bg)
stepu = 20 if w < 500 else 50
f = A / w
u = (x // stepu + 1) * stepu
while u < x + w:
    p = (u - x) * f
    dr.line([(p, 0), (p, A)], fill=(255, 255, 255, 90 if u % (stepu * 5) else 200))
    dr.text((p + 2, 2), str(u), fill=(255, 255, 0))
    u += stepu
u = (y // stepu + 1) * stepu
while u < y + w:
    p = (u - y) * f
    dr.line([(0, p), (A, p)], fill=(255, 255, 255, 90 if u % (stepu * 5) else 200))
    dr.text((2, p + 2), str(u), fill=(255, 255, 0))
    u += stepu

used = [s for s in range(1, 32) if count[s]]
K = 4
thumbW = sw
cols = max(1, 760 // (thumbW + 6))
rows_t = (len(used) + cols - 1) // cols
H = max(A, max(sh * K, 3 * (sh * 2 + 4)) + 10 + rows_t * (sh + 16) + 4 + 2 * (6 * 9 + 18) + 10)
sheet = Image.new('RGB', (A + 780, H), (40, 40, 52))
sheet.paste(bg.convert('RGB'), (0, 0))
dr = ImageDraw.Draw(sheet)
X0 = A + 10
spr = Image.new('RGBA', (sw, sh))
spr.putdata([pal[0][v] + (255,) if v else (0, 0, 0, 0) for v in sp])
spr = spr.resize((sw * K, sh * K), Image.NEAREST)
sheet.paste(spr, (X0, 0), spr)
for c in range(1, 6):
    s2 = Image.new('RGBA', (sw, sh))
    s2.putdata([pal[c][v] + (255,) if v else (0, 0, 0, 0) for v in sp])
    s2 = s2.resize((sw * 2, sh * 2), Image.NEAREST)
    sheet.paste(s2, (X0 + sw * K + 10 + ((c - 1) % 2) * (sw * 2 + 4), ((c - 1) // 2) * (sh * 2 + 4)), s2)
Y0 = max(sh * K, 3 * (sh * 2 + 4)) + 10
for k, s in enumerate(used):
    im = Image.new('RGBA', (sw, sh))
    im.putdata([((255, 0, 255) if v == s else tuple(int(q * .35 + 40) for q in pal[0][v])) + (255,) if v else (0, 0, 0, 0) for v in sp])
    px, py = X0 + (k % cols) * (thumbW + 6), Y0 + (k // cols) * (sh + 16)
    sheet.paste(im, (px, py + 12), im)
    dr.text((px, py), '%d (%x)' % (s, s), fill=(255, 255, 255))
Y1 = Y0 + rows_t * (sh + 16) + 4
for s in range(32):
    cx = X0 + (s % 16) * 47
    cy = Y1 + (s // 16) * (6 * 9 + 18)
    dr.text((cx, cy), '%d:%d' % (s, count[s]), fill=(255, 255, 255) if count[s] else (120, 120, 120))
    for c in range(6):
        dr.rectangle([cx, cy + 12 + c * 9, cx + 42, cy + 12 + c * 9 + 7], fill=pal[c][s])
sheet.save(out)
print(name, j['id'], 'idle', j['idle'], 'crop', [x, y, w], 'used', used)
