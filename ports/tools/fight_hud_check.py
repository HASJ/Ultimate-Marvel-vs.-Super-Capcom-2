"""Windows HUD E2E. Give a staged game folder, its patch ID, a disc folder and a new output directory.

Each capture runs a real training match. The temporary installation keeps players' screenshots,
settings and logs untouched. The 64 combinations of looks are compared part by part with each look
on its own, and every new life bar's lit outline, inner end included, with the same bar beside the Classic
clock. Then each look is drawn with fighters knocked out and at 1 health. The combinations are drawn by the
software renderer, at 640 by 480. Full, empty and 1 health are checked there and on the GPU at twice that size
with a pixel art filter on, where the frames must also show the art's finer level.

The meter: the liquid's colour at each level, how it rises, the red trail after a spend and the fire at five levels,
in every look, the colours and the fire on the GPU too. The fire's job is run twice and must draw the same frames.
"""
import argparse
import colorsys
from concurrent.futures import ThreadPoolExecutor
import hashlib
import itertools
import os
from pathlib import Path
import shutil
import statistics
import queue
import struct
import subprocess
import time
import zlib

STYLES = ("classic", "chrome", "panel", "jazz")
KEYS = ("life", "meter", "clock")
REGIONS = ((0, 0, 266, 108), (0, 424, 640, 480), (305, 6, 335, 69))
# the life bars' outlines, as hud_bars in fight_hud.c has them: x, y, w, h, the length of the point or the round end,
# where a point closes, None for a round end
BARS = {"chrome": ((54, 23, 234, 15, 8, .5), (47, 58, 170, 7, 5, .5), (47, 79, 170, 7, 5, .5)),
        "panel": ((57, 19, 224, 16, 8, 0), (45, 58, 170.5, 7, 6.5, 0), (45, 81, 170.5, 7, 6.5, 0)),
        "jazz": ((55, 22, 218, 14, 7, None), (42, 57, 166, 6, 3, None), (42, 76, 166, 6, 3, None))}
# the meter's cells, as hud_cells in fight_hud_draw.h has them: x, y, w, h, the gap between two, the slant
CELLS = {"chrome": (56, 447, 41, 13, 3, 0), "panel": (62, 449, 37, 12, 3, -5), "jazz": (56, 443, 34, 12, 3, 0)}
HUES = (216, 180, 122, 45, 28)      # the liquid's at 0 to 4 levels, in degrees: azure, teal, green, gold, orange
# a player's settings for the GPU renderer
GPU = """window = 1280x960
sprites = texel
texel_grid = shared
tex_filter = xbr
filter_scale = 4
filter_target = sprites
aspect = 4:3
aa = 3
scale = integer
hud = sharp
"""
ATLAS = Path(__file__).resolve().parent.parent / "port/nl/fight_hud.deflate"
EMPTY = (0x2f, 0x15, 0x21)      # B, G, R
# where the old meters had their marks: Chrome Circuit's fifth cell, empty here, and past After Hours' closed end.
# The glass and the stage have no red to speak of
MARKS = {"chrome": (262, 448, 273, 459), "jazz": (249, 442, 262, 457)}


hung = []      # the runs started again


def pixels(path, scale=1):
    data = path.read_bytes()
    offset = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    if w != 640 * scale or abs(h) != 480 * scale or len(data) - offset != w * abs(h) * 4:
        raise ValueError(f"Expected a {640 * scale}x{480 * scale} 32-bit BMP, not {w}x{abs(h)}")
    rows = [data[i:i + w*4] for i in range(offset, len(data), w*4)]
    return rows[::-1] if h > 0 else rows


def digest(rows, region):
    x, y, right, bottom = region
    return hashlib.sha256(b"".join(row[x*4:right*4] for row in rows[y:bottom])).digest()


def outline(rows, bar, side, inset=0):
    """The pixels whose centres are in a bar's outline, moved in by inset (and clear of the portrait's slanted frame)."""
    x, y, w, h, tip, close = bar
    scale = len(rows) // 480
    found = []
    for row in range(int(y * scale), int((y + h) * scale)):
        for col in range(int(x * scale), int((x + w) * scale) + 1):
            px, py = (col + .5) / scale, (row + .5) / scale
            if close is None:
                past, reach = max(px - (x + w - tip), 0), tip - inset
                inside = past <= reach and abs(py - (y + h/2)) <= (reach*reach - past*past)**.5
            else:
                t = min(max((px + inset - (x + w - tip)) / tip, 0), 1)
                inside = px <= x + w and y + h*t*close + inset <= py <= y + h*(1 - t*(1 - close)) - inset
            if inside and px >= x + (4 if inset else 0):
                found.append((640*scale - 1 - col if side else col, row))
    return found


def color(rows, at):
    return tuple(rows[at[1]][at[0]*4:at[0]*4 + 3])


def lit(rows, bar, side, inset=0):
    return [at for at in outline(rows, bar, side, inset) if max(color(rows, at)) > 90]


def capture(run, disc, styles, count=1, renderer="soft", setup="gauge:3,gauge_off,tail:80", entry="w:10,2A1", shots=None):
    gpu = renderer != "soft"
    (run / "hud.cfg").write_text((GPU if gpu else "") + "".join(f"hud_{k} = {v}\n" for k, v in zip(KEYS, styles)))
    shots = shots or range(1, count + 1)
    (run / "job.txt").write_text(f"MVC2MJOB 1\nCHAR\t00\tRyu\nJOB\thud\tNORM\t{entry}\tauto\t"
                                 f"probe,{setup},shot:1:{max(shots)}\n")
    env = dict(os.environ, MVC2_DC_DISC=str(disc), MVC2_CONFIG="hud.cfg", MVC2_HEADLESS="1",
               MVC2_RENDERER=renderer, MVC2_MEASURE_P1_PARTNERS="39,1b",
               MVC2_SHOT=",".join(map(str, shots)))
    if gpu:
        env["MVC2_SHOTVIEW"] = "1"      # the shot at the window's size
    for name in ("result.txt", f"shot_{shots[0]}.bmp"):
        (run / name).unlink(missing_ok=True)
    for left in range(11, -1, -1):
        try:
            subprocess.run([str(run / "mvc2dc.exe"), "--measure-movelist", "job.txt", "result.txt"],
                           cwd=run, env=env, check=True, creationflags=subprocess.CREATE_NO_WINDOW, timeout=40)
            break
        except subprocess.TimeoutExpired:   # on a busy machine a start can hang before the match
            hung.append(run.name)
            if not left:
                raise
    expected = "OK" if "," in entry else "NO_ATTACK"        # an entry of one part only waits
    if f"\t{expected}\t" not in (run / "result.txt").read_text():
        raise RuntimeError((run / "result.txt").read_text())
    return pixels(run / f"shot_{shots[0]}.bmp", 2 if gpu else 1)


def parts(rows):
    return [digest(rows, region) for region in REGIONS]


def bars(rows, style):
    """Every pixel of a look's lit outlines on both sides."""
    return [color(rows, at) for bar in BARS.get(style, ()) for side in (0, 1) for at in outline(rows, bar, side)]


def check_marks(rows, style):
    x, y, right, bottom = MARKS[style]
    for side in (0, 1):
        for row in range(y, bottom):
            for col in range(x, right):
                at = (639 - col if side else col, row)
                if color(rows, at)[2] > 100:
                    raise AssertionError(f"{style}: a mark at the meter's end, at {at}: {color(rows, at)}")


def check_full(rows, style):
    """A full bar runs on under the portrait's frame: the white edge of a part-filled one is not there."""
    scale = len(rows) // 480
    for x, y, w, h, *_ in BARS[style]:
        for side in (0, 1):
            for col in range(int(x * scale), int((x + 8) * scale)):
                at = (640*scale - 1 - col if side else col, int((y + h/2) * scale))
                if min(color(rows, at)) > 200:
                    raise AssertionError(f"{style}: a white edge on player {side+1}'s full bar, at {at}")


def check_fine(rows, style):
    """At twice the game's size the inner end of player 1's frame is nearer the atlas's fine level than its coarse one."""
    raw = zlib.decompress(ATLAS.read_bytes(), -15)
    band, near, apart = (STYLES.index(style) - 1) * 168, 0, 0

    def texel(at):
        t = struct.unpack_from("<H", raw, at * 2)[0]
        return t >> 12, [(t >> shift & 15) * 17 for shift in (0, 4, 8)]

    def far(a, b):
        return max(abs(p - q) for p, q in zip(a, b))

    for y in range(128):
        for x in range(320, 604):       # past the portrait and the name, which cover the frame
            alpha, fine = texel((band*2 + y) * 2048 + x)
            _, coarse = texel(2048*1024 + (band + y//2) * 1024 + x//2)
            if alpha == 15 and far(fine, coarse) > 60:
                got = color(rows, (x, y))
                apart += 1
                near += far(got, fine) < far(got, coarse)
    if not apart or near < .9 * apart:
        raise AssertionError(f"{style}: {near} of {apart} pixels show the art's fine level")


def check_gpu(run, disc, style):
    rows = capture(run, disc, (style,)*3, renderer="gpu")
    check_full(rows, style)
    check_fine(rows, style)
    check_empty(run, disc, style, "gpu")


def check_empty(run, disc, style, renderer="soft"):
    """A knocked out point fighter's bar is bare to its end, one at 1 health still shows a little of it."""
    keep = "noheal,gauge:0,gauge_off,tail:140"
    ko = (("vit2:3,close," + keep, "w:5,5HP"), ("vit1:3,close,p2at:40:HP:3," + keep, "w:5,5LP"))
    for side, (setup, entry) in enumerate(ko):
        fallen = 1 - side
        rows = capture(run, disc, (style,)*3, renderer=renderer, setup=setup, entry=entry, shots=[90])
        bar = BARS[style][0]
        bad = [(at, color(rows, at)) for at in outline(rows, bar, fallen, 1) if color(rows, at) != EMPTY]
        bad += [(at, color(rows, at)) for at in lit(rows, bar, fallen, .5)]
        if bad:
            raise AssertionError(f"{style}: player {fallen+1} knocked out, still drawn: {bad[:4]}")
        if len(lit(rows, bar, side, 1)) < 1500 * (len(rows) // 480)**2:
            raise AssertionError(f"{style}: player {side+1}'s full bar is not lit")
    rows = capture(run, disc, (style,)*3, renderer=renderer, setup="vit1:1,vit2:1,vit1b:1,vit2c:1," + keep,
                   entry="w:5,5LP")
    for side, bar in ((0, BARS[style][0]), (1, BARS[style][0]), (0, BARS[style][1]), (1, BARS[style][2])):
        got = lit(rows, bar, side, .1)
        width, inner = len(rows[0]) // 4, (bar[0] + bar[2] - 6) / 640
        if len(got) < 4 or any((width - 1 - x if side else x) < inner * width for x, y in got):
            raise AssertionError(f"{style}: 1 health on side {side+1} shows {got}")


def cell_rows(rows, style, side, cell, part=.5):
    """A cell's pixels at part of its width, top to bottom."""
    x, y, w, h, gap, slant = CELLS[style]
    scale, found = len(rows) // 480, []
    for row in range(int(y * scale), int((y + h) * scale)):
        col = int((x + cell * (w + gap) + w * part + slant * ((row + .5) / scale - y) / h) * scale)
        found.append(color(rows, (640*scale - 1 - col if side else col, row)))
    return found


def wet(pixel):
    """Liquid, not the stage through dark glass."""
    return max(pixel) > 105


def full(rows, style, side, cell):
    return all(wet(pixel) for pixel in cell_rows(rows, style, side, cell))


def empty(rows, style, side, cell):
    """No liquid lies in the lower half (the upper one lets a fighter's bright feet through)."""
    columns = [cell_rows(rows, style, side, cell, part) for part in (.3, .5, .7)]
    return not any(wet(pixel) for column in columns for pixel in column[len(column) // 2:])


def hue(rows, style, side, cell):
    """The liquid's, from a little above the floor to halfway up."""
    found = []
    for part in (.4, .5, .6):
        column = cell_rows(rows, style, side, cell, part)
        for b, g, r in column[len(column) // 2:-max(2, len(column) // 6)]:
            if wet((b, g, r)):
                found.append(colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)[0] * 360)
    return statistics.median(found) if found else None


def check_levels(run, disc, style, renderer="soft"):
    """Each level has its colour and as many full cells as its number, and none past them holds liquid."""
    for level in range(5):
        # at level 0, which only player 2 can be given, the training mode's own filling puts some in the first cell. What the job
        # took from it may still stand in red in the second
        setup = f"gauge:{level},gauge2:{level},tail:80" + (",gauge_off" if level else "")
        rows = capture(run, disc, (style,)*3, renderer=renderer, setup=setup, entry="w:5", shots=[70 if level else 28])
        for side in (0, 1) if level else (1,):
            for cell in range(max(level, 1)):
                got = hue(rows, style, side, cell)
                if got is None or abs(got - HUES[level]) > 8 or level and not full(rows, style, side, cell):
                    raise AssertionError(f"{style}: cell {cell+1} at level {level}, player {side+1}: hue {got}")
            for cell in range(level or 2, 5):
                if not empty(rows, style, side, cell):
                    raise AssertionError(f"{style}: liquid in cell {cell+1} at level {level}, player {side+1}")


def check_rise(run, disc, style):
    """While the training mode fills the meter the liquid stands on the floor under glass, one cell after the other."""
    capture(run, disc, (style,)*3, 100, setup="gauge:0,tail:110", entry="w:5")
    half_full, last, h = 0, 0, CELLS[style][3]
    for i in range(1, 101):
        rows = pixels(run / f"shot_{i}.bmp")
        done = next((cell for cell in range(5) if not full(rows, style, 0, cell)), 5)
        if done < last:
            raise AssertionError(f"{style}: update {i}: {done} full cells after {last}")
        last = done
        if done == 5:
            break
        column = [wet(pixel) for pixel in cell_rows(rows, style, 0, done, .7)]
        surface = column.index(True) if any(column) else h
        if not all(column[surface+3:]):     # glass, then liquid down to the floor, under Panel Break's ink line
            raise AssertionError(f"{style}: update {i}: cell {done+1} is not filled from its floor up: {column}")
        half_full += any(column)
        for cell in range(done + 1, 5):
            if not empty(rows, style, 0, cell):
                raise AssertionError(f"{style}: update {i}: liquid in cell {cell+1}, cell {done+1} is not full")
    if last < 2 or half_full < 20:
        raise AssertionError(f"{style}: {last} cells filled, {half_full} updates with a part-filled one")


def check_tail(run, disc, style):
    """At three levels Down+A1 spends a quarter of the third. The liquid drops at once and what was spent stays in red
    for 8 updates, then drains over 40. On contact the assist can earn some back."""
    capture(run, disc, ("classic", style, "classic"), 130, setup="gauge:3,gauge_off,tail:140", entry="w:60,2A1")
    x, y, w, h, gap, _ = CELLS[style]
    red, liquid = [], []
    for i in range(1, 131):
        rows = pixels(run / f"shot_{i}.bmp")
        cell = [color(rows, (col, row)) for row in range(y, y + h)
                for col in range(x + 2 * (w + gap) + 3, x + 2 * (w + gap) + w - 6)]
        red.append(sum(r > 110 and r > 1.8 * g and r > 1.4 * b for b, g, r in cell))
        liquid.append(sum(g > 130 for _, g, _ in cell))
    first = next((i for i, n in enumerate(red) if n), None)
    if first is None or first < 40:
        raise AssertionError(f"{style}: the trail after a spend begins at {first}: {red}")
    spent, slack = red[first], .15 * red[first]
    if not (spent > .12 * w * h and liquid[first] < .88 * liquid[first-1]
            and all(abs(n - spent) <= slack for n in red[first:first+8])
            and all(b <= a + slack for a, b in zip(red[first:], red[first+1:]))
            and 0 < red[first+30] < .6 * spent and not any(red[first+48:])):
        raise AssertionError(f"{style}: trail {red[first:first+50]}, liquid {liquid[first-1:first+50]}")


def flames(rows, style, side):
    """The orange and the purple pixels over the meter's frame. No fighter's skin has the flames' little blue."""
    x, y, w, h, gap, _ = CELLS[style]
    scale, orange, purple = len(rows) // 480, 0, 0
    for row in range((y - 17) * scale, (y - 5) * scale):
        for col in range(x * scale, int((x + 5 * w + 4 * gap) * scale)):
            b, g, r = color(rows, (640*scale - 1 - col if side else col, row))
            orange += r > 190 and 60 < g < r and b < 60
            purple += b > 150 and r > 120 and g < .6 * min(b, r)
    return orange / scale**2, purple / scale**2


def check_fire(run, disc, style, renderer="soft"):
    """Fire over the frame at five levels only: purple for the side that hits, orange for the one that is hit."""
    setup = "gauge:{0},gauge2:{0},gauge_off,noheal,close,p2at:150:HP:3,tail:240"
    shots = [130, 220]
    frames = {}
    for level in (4, 5):
        capture(run, disc, (style,)*3, renderer=renderer, setup=setup.format(level), entry="w:85,5LP", shots=shots)
        frames[level] = [pixels(run / f"shot_{i}.bmp", 2 if renderer != "soft" else 1) for i in shots]
    for i in (0, 1):
        for side in (0, 1):
            cold, burning = (flames(frames[level][i], style, side) for level in (4, 5))
            wanted = i ^ side ^ 1       # player 1 hits first, player 2 after it
            if max(cold) > 25 or burning[wanted] < cold[wanted] + 60 or burning[1 - wanted] > cold[1 - wanted] + 25:
                raise AssertionError(f"{style}: player {side+1}'s fire at update {shots[i]}, orange and purple: "
                                     f"{burning}, at four levels {cold}")
    return [hashlib.sha256(b"".join(rows)).hexdigest() for rows in frames[5]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("game", "disc", "out"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--patch", required=True)
    parser.add_argument("--jobs", type=int, default=4, help="games run at once")
    args = parser.parse_args()
    out, disc = args.out.resolve(), args.disc.resolve()
    out.mkdir(parents=True)
    free = queue.Queue()
    start = time.time()
    passed, failures = 0, []
    empty_passed, gpu_passed = [], []
    meter_passed = {}
    try:
        if not args.patch.startswith("umvsc2-") or Path(args.patch).name != args.patch:
            raise ValueError("Expected a single patch folder name")
        patch = Path("patches") / args.patch
        for i in range(args.jobs):
            run = out / f"game{i}"
            run.mkdir()
            for name in ("mvc2dc.exe", "SDL3.dll"):
                shutil.copy2(args.game / name, run)
            shutil.copytree(args.game / patch, run / patch)
            free.put(run)

        def alone(work, *rest):
            """work in a game folder nothing else runs in"""
            run = free.get()
            try:
                return work(run, disc, *rest)
            finally:
                free.put(run)

        def every_look(name, check, *rest):
            """a check of the meter in the three looks at once"""
            looks = meter_passed[name] = []
            for style, _ in zip(BARS, pool.map(lambda style: alone(check, style, *rest), BARS)):
                looks.append(style)

        def same_twice(run, disc, style):
            first = check_fire(run, disc, style)
            if check_fire(run, disc, style) != first:
                raise AssertionError(f"{style}: the same job run twice drew other frames")

        with ThreadPoolExecutor(args.jobs) as pool:
            combos = list(itertools.product(STYLES, repeat=3))
            frames = dict(zip(combos, pool.map(lambda c: alone(capture, c), combos)))
            refs = {style: parts(frames[(style,)*3]) for style in STYLES}
            for i, key in enumerate(KEYS):
                if len({v[i] for v in refs.values()}) != 4:
                    raise AssertionError(f"indistinguishable {key} styles")
            for styles, rows in frames.items():
                got, life = parts(rows), styles[0]
                diff = [k for i, k in enumerate(KEYS) if got[i] != refs[styles[i]][i]]
                if bars(rows, life) != bars(frames[(life, styles[1], "classic")], life):
                    diff.append("life bars under the clock")
                if diff:
                    failures.append(f"{styles} differed in {diff}")
                else:
                    passed += 1
            for style in MARKS:
                check_marks(frames[(style,)*3], style)
            for style in BARS:
                check_full(frames[(style,)*3], style)
            every_look("the colour of each level", check_levels)
            every_look("the liquid rises", check_rise)
            every_look("the red trail", check_tail)
            every_look("the fire, the same twice", same_twice)
            every_look("the colours on the GPU", check_levels, "gpu")
            every_look("the fire on the GPU", check_fire, "gpu")
            for style, _ in zip(BARS, pool.map(lambda style: alone(check_empty, style), BARS)):
                empty_passed.append(style)
            for style, _ in zip(BARS, pool.map(lambda style: alone(check_gpu, style), BARS)):
                gpu_passed.append(style)
        if failures:
            raise AssertionError(failures)
    except Exception as exc:
        failures.append(str(exc))
        raise
    finally:
        meter = "".join(f"Meter, {name}: {', '.join(looks) or 'unverified'}. " for name, looks in meter_passed.items())
        result = (f"## Results\n{passed}/64 combinations matched. {meter or 'Meter: unverified. '}"
                  f"Full, empty and nearly empty life bars: {', '.join(empty_passed) or 'unverified'}. "
                  f"The same and the fine art on the GPU at 1280x960: {', '.join(gpu_passed) or 'unverified'}. Failures: {failures}\n")
        meta = (f"\n## Run metadata\n{time.ctime(start)}, {time.time()-start:.1f} seconds, patch {args.patch}, "
                f"{len(hung)} hung starts run again\n")
        (out / "report.md").write_text(result + meta)
        print(result)


if __name__ == "__main__":
    main()
