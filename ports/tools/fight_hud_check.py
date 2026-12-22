"""Windows HUD E2E. Give a staged game folder, its patch ID, a disc folder and a new output directory.

Each capture runs a real training match. The temporary installation keeps players' screenshots,
settings and logs untouched. The 64 combinations of looks are compared part by part with each look
on its own, and every new life bar's lit outline, inner end included, with the same bar beside the Classic
clock. Then each look is drawn with fighters knocked out and at 1 health. The combinations are drawn by the
software renderer, at 640 by 480. Full, empty and 1 health are checked there and on the GPU at twice that size
with a pixel art filter on, where the frames must also show the art's finer level.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import itertools
import os
from pathlib import Path
import shutil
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
    if "\tOK\t" not in (run / "result.txt").read_text():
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


def check_tail(run):
    # At three levels Down+A1 spends a quarter of segment three. The bright
    # portion drops immediately. On contact the assist can earn some back.
    widths, available = [], []
    for i in range(1, 76):
        row = pixels(run / f"shot_{i}.bmp")[453]
        colors = [row[x*4:x*4+3] for x in range(146, 184)]
        widths.append(sum(r > 210 and b < 170 for b, g, r in colors))
        available.append(sum(b > 190 and r < 160 for b, g, r in colors))
    first = next((i for i, w in enumerate(widths) if w), None)
    if first is None:
        raise AssertionError("The Chrome Circuit meter never showed the spent-meter trail")
    if not (available[0] == 38 and 27 <= available[first] <= 30 and available[first:] == sorted(available[first:])
            and widths[first] >= 8 and widths[first:first+9] == [widths[first]] * 9
            and all(a >= b for a, b in zip(widths[first:], widths[first+1:]))
            and available[first+30] + widths[first+30] < available[0]
            and 0 < widths[first+30] < widths[first] and widths[first+48] == 0):
        raise AssertionError(f"available {available}, trail {widths}")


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
    trail_passed, empty_passed, gpu_passed = False, [], []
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

        def meter_trail(run, disc):
            capture(run, disc, ("classic", "chrome", "classic"), 75)
            check_tail(run)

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
            alone(meter_trail)
            trail_passed = True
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
        trail = "passed" if trail_passed else "unverified"
        result = (f"## Results\n{passed}/64 combinations matched. Meter trail: {trail}. "
                  f"Full, empty and nearly empty life bars: {', '.join(empty_passed) or 'unverified'}. "
                  f"The same and the fine art on the GPU at 1280x960: {', '.join(gpu_passed) or 'unverified'}. Failures: {failures}\n")
        meta = (f"\n## Run metadata\n{time.ctime(start)}, {time.time()-start:.1f} seconds, patch {args.patch}, "
                f"{len(hung)} hung starts run again\n")
        (out / "report.md").write_text(result + meta)
        print(result)


if __name__ == "__main__":
    main()
