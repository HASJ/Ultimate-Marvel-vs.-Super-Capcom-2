"""Windows HUD E2E. Give a staged game folder, its patch ID, a disc folder and a new output directory.

Each capture runs a real training match. The temporary installation keeps players' screenshots,
settings and logs untouched. The 64 combinations of looks are compared part by part with each look
on its own, and every new life bar's lit outline, inner end included, with the same bar beside the Classic
clock. Then each look is drawn with fighters knocked out and at 1 health. The combinations are drawn by the
software renderer, at 640 by 480. Every bar has its fighter's assist type for a colour at the inner end and yellow at
the other, and nothing but the bars and the portraits' grounds tells the types apart. Full, empty and 1 health are
checked there and on the GPU at twice that size with a pixel art filter on, where the frames must also show the art's
finer level. The portraits are the fighters' painted faces, which fill their windows in the frames and show nowhere else.

The meter: the liquid's colour at each level, how it rises, how a gain pours in, the red trail after a spend, the fire
at five levels, how that catches and dies, how its flames climb before they turn into Psycho Power's purple aura and
come back out of it at their calm height, what the aura of either side is like, and a fight paused in either, in every
look, the colours and the fire on the GPU too.
The smoke the fire goes out in when a burning bar is spent from: it stands over the bar once the flames are gone, climbs,
thins out and is gone, on both sides, warm after an orange fire, and there is none after a spend from three levels, from
four or from just under five; on the GPU too. A second spend while it is up leaves it as it is and smokes too, and the
aura stays purple to its end and leaves no warm smoke. It is told from the same match with the meter lower, where
nothing burned, and the checks hold for any smoke that does these things, however it is drawn.
The fire's and the smoke's jobs are run twice, the second time after another job or with a pause in the match, so that
more time has gone by for the host and none for the match: both must draw the same.

A check that fails, or whose game never ends, does not stop the others. What its last run left (the shots, the log, the
settings, the job and its result) is kept under wrong/ in the output directory, in a folder named after the check, and so are
a combination that differs and the looks it was compared with. The report's Results depend on the game alone;
what depends on how busy the PC is stands under Run metadata.
"""
import argparse
import colorsys
from concurrent.futures import ThreadPoolExecutor
from contextlib import suppress
import hashlib
import itertools
import os
from pathlib import Path
import shutil
import statistics
import queue
import re
import struct
import subprocess
import sys
import time
import traceback
from typing import NamedTuple
import zlib

STYLES = ("classic", "chrome", "panel", "jazz")
KEYS = ("life", "meter", "clock")
REGIONS = ((0, 0, 266, 108), (0, 424, 640, 480), (305, 6, 335, 69))
# the life bars' outlines, as hud_bars in fight_hud.c has them: x, y, w, h, the length of the point or the round end,
# where a point closes, None for a round end
BARS = {"chrome": ((54, 23, 234, 15, 8, .5), (47, 58, 170, 7, 5, .5), (47, 79, 170, 7, 5, .5)),
        "panel": ((57, 19, 224, 16, 8, 0), (45, 58, 170.5, 7, 6.5, 0), (45, 81, 170.5, 7, 6.5, 0)),
        "jazz": ((55, 22, 218, 14, 7, None), (42, 57, 166, 6, 3, None), (42, 76, 166, 6, 3, None))}
# the boxes round the portraits' windows, as hud_windows in fight_hud.c has them: left, top, right, bottom
WINDOWS = {"chrome": ((9, 18, 50, 51), (25, 56, 44, 73), (25, 77, 44, 94)),
           "panel": ((11, 13, 56, 56), (19, 56, 44, 75), (19, 79, 44, 98)),
           "jazz": ((10, 11, 52, 53), (20, 52, 40, 72), (20, 71, 40, 91))}
# the meter's cells, as hud_cells in fight_hud_draw.h has them: x, y, w, h, the gap between two, the slant
CELLS = {"chrome": (56, 447, 41, 13, 3, 0), "panel": (62, 449, 37, 12, 3, -5), "jazz": (56, 443, 34, 12, 3, 0)}
# the arcade bar's colours for alpha, beta and gamma, as type_colors in fight_hud.c has them, and where they run to: R, G, B
TYPES = ((255, 64, 255), (0, 255, 0), (0, 192, 255))
YELLOW = (255, 255, 0)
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
CEILING = 32        # no part of the aura stands higher over the frame, in pixels. It does up to 30
# where the old meters had their marks: Chrome Circuit's fifth cell, empty here, and past After Hours' closed end.
# The glass and the stage have no red to speak of
MARKS = {"chrome": (262, 448, 273, 459), "jazz": (249, 442, 262, 457)}


# A full PC can make a run ten times as long, so its time says nothing. One is stopped, and tried again, when its log, its
# result and its shots have all stood still for this long
STILL = 180
TRIES = 4
stopped = []      # the runs stopped


class NotRun(Exception):
    """The game stood still in every try."""


def play(run, env):
    for _ in range(TRIES):
        # its output goes nowhere (mvc2.log has it): with none given it writes to this program's console, and stands still when
        # nothing empties that
        game = subprocess.Popen([str(run / "mvc2dc.exe"), "--measure-movelist", "job.txt", "result.txt"], cwd=run, env=env,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW)
        seen, since = None, time.monotonic()
        try:
            while True:
                with suppress(subprocess.TimeoutExpired):
                    if game.wait(1):
                        raise RuntimeError(f"the game ended with {game.returncode}")
                    return
                now = []
                for path in (run / "mvc2.log", run / "result.txt", *run.glob("shot_*.bmp")):
                    with suppress(FileNotFoundError):
                        now.append((path.name, path.stat().st_size, path.stat().st_mtime_ns))
                if now != seen:
                    seen, since = now, time.monotonic()
                elif time.monotonic() - since > STILL:
                    break
        finally:
            if game.poll() is None:
                game.kill()
                game.wait()
        stopped.append(run.name)
    raise NotRun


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


def capture(run, disc, styles, count=1, renderer="soft", setup="gauge:3,gauge_off,tail:80", entry="w:10,2A1", shots=None,
            first="", late=False, types=("0,0,0", "0,0,0"), paintings=None):
    """One training match's frames, its first given back. first: a line of a job that runs before it in the same game."""
    gpu = renderer != "soft"
    (run / "hud.cfg").write_text((GPU if gpu else "") + "".join(f"hud_{k} = {v}\n" for k, v in zip(KEYS, styles)))
    shots = shots or range(1, count + 1)
    (run / "job.txt").write_text(f"MVC2MJOB 1\nCHAR\t00\tRyu\n{first}JOB\thud\tNORM\t{entry}\tauto\t"
                                 f"probe,{setup},shot:1:{max(shots)}\n")
    env = dict(os.environ, MVC2_DC_DISC=str(disc), MVC2_CONFIG="hud.cfg", MVC2_HEADLESS="1",
               MVC2_RENDERER=renderer, MVC2_MEASURE_P1_PARTNERS="39,1b",
               MVC2_MEASURE_P1_TYPES=types[0], MVC2_MEASURE_P2_TYPES=types[1],
               MVC2_SHOT=",".join(map(str, shots)),
               MVC2_PRESS="1:minimize")     # only those are drawn; the game makes its lists in all of them
    env.pop("MVC2_PAINTINGS", None)
    if paintings is not None:
        env["MVC2_PAINTINGS"] = paintings
    if gpu:
        env["MVC2_SHOTVIEW"] = "1"      # the shot at the window's size
    for path in (run / "result.txt", *run.glob("shot_*.bmp")):
        path.unlink(missing_ok=True)
    play(run, env)
    # an entry that only waits or pauses has no attack to measure, and one that comes late or is guarded may count as none:
    # a check that depends on it looks for what it does
    attack = any(part[0] != "w" and part != "START" for part in entry.split(","))
    expected = ("OK", "NO_ATTACK") if late else ("OK",) if attack else ("NO_ATTACK",)
    if not any(f"\thud\t{word}\t" in (run / "result.txt").read_text() for word in expected):
        raise RuntimeError((run / "result.txt").read_text())
    return pixels(run / f"shot_{shots[0]}.bmp", 2 if gpu else 1)


def keep(run, out, name):
    """Puts what a run left where the next game in its folder does not write over it"""
    kept = out / "wrong" / re.sub(r"[^\w.-]+", "_", name)
    shutil.rmtree(kept, ignore_errors=True)
    kept.mkdir(parents=True)
    for path in (*run.glob("shot_*.bmp"), *run.glob("mvc2*.log"), run / "hud.cfg", run / "job.txt", run / "result.txt"):
        with suppress(FileNotFoundError):
            shutil.copy2(path, kept)
    return kept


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


def trail(rows, style, cell, side=0):
    """The pixels of what was spent in a cell: the only red with more blue than green in it"""
    x, y, w, h, gap, _ = CELLS[style]
    left = x + cell * (w + gap)
    found = (color(rows, (639 - col if side else col, row)) for row in range(y, y + h) for col in range(left + 3, left + w - 6))
    return sum(r > 110 and b > g and r > 1.05 * g for b, g, r in found)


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
        red.append(trail(rows, style, 2))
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


def fiery(pixel):
    """The fire's orange. No fighter's skin has so little blue."""
    b, g, r = pixel
    return r > 190 and 60 < g < r and b < 60


def violet(pixel):
    """The aura's, from its bright rim down to its deep body. Not the red heat between it and the fire, and not a thin
    flame over a blue stage, which has more green. Nor blue: 99 in 100 of the aura's pixels have at least .19 of their
    blue in red, in Panel Break, and .31 in the other looks."""
    b, g, r = pixel
    return b > g + 60 and g < .6 * r and .17 * b < r < 1.25 * b


def flames(rows, style, side):
    """The fire's and the aura's pixels over the meter's frame"""
    x, y, w, h, gap, _ = CELLS[style]
    scale, orange, purple = len(rows) // 480, 0, 0
    for row in range((y - 17) * scale, (y - 5) * scale):
        for col in range(x * scale, int((x + 5 * w + 4 * gap) * scale)):
            pixel = color(rows, (640*scale - 1 - col if side else col, row))
            orange += fiery(pixel)
            purple += violet(pixel)
    return orange / scale**2, purple / scale**2


def front(rows, style, side, cell):
    """How far liquid lies along a cell's floor from its left wall, in pixels"""
    x, y, w, h, gap, slant = CELLS[style]
    reach = 0
    for row in range(y + h - 3, y + h - 1):
        left = x + cell * (w + gap) + slant * (row + .5 - y) / h
        for u in range(w):
            col = int(left + u + .5)
            if wet(color(rows, (639 - col if side else col, row))):
                reach = max(reach, u + 1)
    return reach


def lasting(seen):
    """Without what is there for one update only: the light of a hit behind the glass"""
    return [min(a, b) for a, b in zip(seen, seen[1:])]


def surface(rows, style, side, cell):
    """How high the liquid stands in a cell away from the stream, in pixels"""
    return statistics.median(sum(wet(pixel) for pixel in cell_rows(rows, style, side, cell, part)) for part in (.5, .6, .7, .8))


def pour(start, points):
    """What the liquid stands at after each update of a gain, as hud_liquid_step (src/bg_hud.c) has it: the stream falls to
    what lies in the cell, then 15% of what is left comes an update, at least .4 points."""
    shown, points, fall, updates = start * 40, points * 40, 0, []
    while shown < points:
        room, fall = 5760 - shown % 5760, fall + 1
        if fall * fall * 5760 >= 24 * room:
            step = min(max((points - shown) * 3 // 20, 16), points - shown, room)
            shown, fall = shown + step, 0 if step == room else fall
        updates.append(shown / 40)
    return updates


def check_pour(run, disc, style):
    """The job's start takes player 1 from one level to four, and three hits later earn a little more: each gain comes in
    after the balance has it, none draws back what already lies there, and the stream reaches the floor before it does."""
    capture(run, disc, (style,)*3, 170, setup="gauge:4,gauge_off,noheal,close,tail:180", entry="w:85,5LP,w:30,5HP")
    frames = [pixels(run / f"shot_{i}.bmp") for i in range(1, 171)]
    expected, h = pour(144, 576), CELLS[style][3]
    for n, points in enumerate(expected[1:]):       # the job begins one update into it
        cell, high = int(points // 144), points % 144 / 144 * h
        got = surface(frames[n], style, 0, cell) if high else 0
        if abs(got - high) > 2.5 or not all(full(frames[n], style, 0, i) for i in range(cell)):
            raise AssertionError(f"{style}: update {n+1} of a gain: cell {cell+1} stands at {got} pixels, not {high:.1f}")
    for cell in range(1, 5):
        reach = lasting([front(rows, style, 0, cell) for rows in frames])
        if any(b < a for a, b in zip(reach, reach[1:])):
            raise AssertionError(f"{style}: the water in cell {cell+1} draws back: {reach}")
        high = lasting([surface(rows, style, 0, cell) for rows in frames])
        if any(b < a - 2 for a, b in zip(high, high[1:])):
            raise AssertionError(f"{style}: the water in cell {cell+1} sinks: {high}")
    rests = [n for n in range(1, 168) if reach[n] and len(set(reach[max(0, n-12):n+1])) == 1 and reach[n+1] > reach[n]]
    if not rests:
        raise AssertionError(f"{style}: no gain came onto a puddle at rest: {reach}")
    x, y, w, h, gap, slant = CELLS[style]
    left, middle = x + 4 * (w + gap) + slant // 2, y + h // 2       # beside the cell's left wall, where the stream falls
    def falling(n):
        return any(wet(color(frames[n], (col, middle))) for col in range(left + 1, left + 7))
    if falling(rests[0] - 6) or not falling(rests[0] + 1):
        raise AssertionError(f"{style}: no stream falls before the puddle grows at update {rests[0]+2}")


def check_catch(run, disc, style):
    """Five levels: the fire runs along the bar from its first cell in 28 updates. A spend of a quarter level puts it out
    in 24, and it only sinks. What the dying flames light a little longer is their smoke (check_smoke)."""
    capture(run, disc, (style,)*3, 190, setup="gauge:5,gauge_off,noheal,tail:200", entry="w:120,2A1")
    x, y, w, h, gap, _ = CELLS[style]
    frames = [pixels(run / f"shot_{i}.bmp") for i in range(1, 191)]
    def burning(rows, cell):
        """The fire's pixels over a cell's middle"""
        left = x + cell * (w + gap) + 8
        found = (color(rows, (col, row)) for row in range(y - 17, y - 4) for col in range(left, left + w - 16))
        return sum(r > 150 and r > 1.3 * g and r > 2 * b for b, g, r in found)
    heat = [[burning(rows, cell) for cell in range(5)] for rows in frames]
    lit = [next((n for n, cells in enumerate(heat) if cells[cell] >= 12), None) for cell in range(5)]
    if None in lit or lit != sorted(lit) or not 12 <= lit[4] - lit[0] <= 28:
        raise AssertionError(f"{style}: the fire reaches the cells at updates {lit}")
    filled = len(pour(144, 720))
    if any(heat[lit[0]][1:]) or not filled - 2 <= lit[0] <= filled + 8:
        raise AssertionError(f"{style}: the fire starts at update {lit[0]+1} with {heat[lit[0]]}, the bar is full at {filled}")
    spent = next((n for n in range(lit[4], 189) if trail(frames[n], style, 4) > 2), None)
    if spent is None:
        raise AssertionError(f"{style}: nothing was spent")
    total = [sum(cells) for cells in heat]
    before = statistics.median(total[spent-20:spent])
    dying = [statistics.mean(total[spent+n:spent+n+4]) for n in (0, 6, 12, 18)]
    if not (all(b <= a + .1 * before for a, b in zip(dying, dying[1:])) and dying[1] < before and dying[2] < .5 * before
            and total[spent+5] > .1 * before and max(total[spent+26:spent+50]) <= .1 * before + 2):
        raise AssertionError(f"{style}: {before} pixels of fire before the spend, then {total[spent:spent+50]}")


def check_pause(run, disc, style):
    """While the fight is paused the burning meter stands still with it (the pause's own window does not), and moves on
    after it: the fire, and the aura in a combo."""
    fire = "w:100,START,w:60,START,w:20", (96, 98), (110, 125, 150), (175, 177)
    aura = "w:110,5LP,5MP,5HP,w:34,START,w:60,START,w:20", (154, 156), (180, 195, 210), (250, 252)
    for entry, before, held, after in (fire, aura):
        capture(run, disc, (style,)*3, setup="gauge:5,gauge_off,noheal,close,tail:260", entry=entry, late=True,
                shots=[*before, *held, *after])
        still = [pixels(run / f"shot_{i}.bmp") for i in held]
        if any(rows[400:] != still[0][400:] for rows in still):
            raise AssertionError(f"{style}: the meter moves in a pause")
        for a, b in (before, after):
            if parts(pixels(run / f"shot_{a}.bmp"))[1] == parts(pixels(run / f"shot_{b}.bmp"))[1]:
                raise AssertionError(f"{style}: the meter stands still from update {a} to {b}, with no pause")
        orange, purple = flames(pixels(run / f"shot_{before[1]}.bmp"), style, 0)     # a pause darkens the picture
        if (purple < orange + 60) if "5LP" in entry else (orange < purple + 60):
            raise AssertionError(f"{style}: before the pause in {entry} there are {orange} pixels of fire and {purple} "
                                 "of the aura")


def check_fire(run, disc, style, renderer="soft", first=""):
    """Fire over the frame at five levels only, and the purple aura in its place for a side while it has the other in
    stun."""
    setup = "gauge:{0},gauge2:{0},gauge_off,noheal,close,p2at:150:HP:3,tail:270"
    shots = [95, 118, 190, 250]
    purple = [None, 0, 1, None]     # whose, at each of them: player 1 hits first, player 2 after it
    frames = {}
    for level in (4, 5):
        capture(run, disc, (style,)*3, renderer=renderer, setup=setup.format(level), entry="w:85,5LP", shots=shots,
                first=first)
        frames[level] = [pixels(run / f"shot_{i}.bmp", 2 if renderer != "soft" else 1) for i in shots]
    for i, hitter in enumerate(purple):
        for side in (0, 1):
            cold, burning = (flames(frames[level][i], style, side) for level in (4, 5))
            wanted = int(side == hitter)
            if max(cold) > 25 or burning[wanted] < cold[wanted] + 60 or burning[1 - wanted] > cold[1 - wanted] + 25:
                raise AssertionError(f"{style}: player {side+1}'s fire at update {shots[i]}, orange and purple: "
                                     f"{burning}, at four levels {cold}")
    return [hashlib.sha256(b"".join(rows)).hexdigest() for rows in frames[5]]


class Blaze(NamedTuple):
    """The fire or the aura of one frame"""
    high: list          # how high each column of it stands over the frame
    tone: str           # orange, purple, or None between the two
    changed: float      # how much of it has changed since the frame before,
    tints: list         # and how much red each pixel of its violet has for its blue
    places: set         # where it is


def blaze(hot, cold, before, style, side):
    """What burns in one frame, told from the same frame of a match with a level less"""
    x, y, w, h, gap, _ = CELLS[style]
    high, places, orange, tints, changed = [], set(), 0, [], 0
    for col in range(x + 8, x + 5 * w + 4 * gap - 8):
        top, at = 0, 639 - col if side else col
        for row in range(y - 45, y - 4):
            pixel = color(hot, (at, row))
            if max(abs(p - q) for p, q in zip(pixel, color(cold, (at, row)))) > 60:
                top = max(top, y - row)
                places.add((col, row))
                changed += max(abs(p - q) for p, q in zip(pixel, color(before, (at, row)))) > 60
                orange += fiery(pixel)
                if violet(pixel):
                    tints.append(pixel[2] / pixel[0])
        high.append(top)
    purple = len(tints)
    seen = max(orange, purple) >= 40
    tone = "orange" if seen and purple < .1 * orange else "purple" if seen and orange < .1 * purple else None
    return Blaze(high, tone, changed / max(len(places), 1), tints, places)


def blazes(run, disc, style, entry, first, last, more=""):
    """What blaze says of both sides' fires, an update at a time"""
    frames = []
    for level in (5, 4):
        capture(run, disc, (style,)*3, entry=entry, late=True, shots=range(first, last + 1),
                setup=f"gauge:{level},gauge2:{level},gauge_off,noheal,close,tail:{last+10}{more}")
        frames.append([pixels(run / f"shot_{i}.bmp") for i in range(first, last + 1)])
    return [[blaze(hot, cold, before, style, side) for hot, cold, before in zip(*frames, frames[0][:1] + frames[0])]
            for side in (0, 1)]


def check_aura(name, orange, aura):
    """What the aura is, against the fire it came from. Its violet is deep: .28 to .60 of it by look and side has less
    red than half its blue, and of a fire coloured purple only .05 to .14. It is no blue either, with .49 to .65 as much
    red as blue in its middle pixel. It stands no higher than its ceiling, and is never gone for long from half of the
    bar or from all of one of its five cells. Its motion is calm. In the painted looks less of it changes in an update
    than of the fire, about .56 to .76 as much. Panel Break's fire holds each drawing and then changes most of it at
    once, which its aura never does. In 16 updates it is somewhere else."""
    top = max(max(fire.high) for fire in aura)
    if top > CEILING:
        raise AssertionError(f"{name}: the aura stands {top} pixels high")
    deep = statistics.mean(sum(tint < .5 for tint in fire.tints) / len(fire.tints) for fire in aura)
    tint = statistics.mean(statistics.median(fire.tints) for fire in aura)
    if deep < .2 or tint < .42:
        raise AssertionError(f"{name}: {deep:.2f} of the aura's violet is deep, and it has {tint:.2f} of its "
                             "blue in red")
    wide = len(aura[0].high)
    for first, last, most in ((0, wide, .5), *((wide * i // 5, wide * (i + 1) // 5, .9) for i in range(5))):
        bare = [sum(high < 8 for high in fire.high[first:last]) > most * (last - first) for fire in aura]
        empty = max((len(list(run)) for gone, run in itertools.groupby(bare) if gone), default=0)
        if empty > 10:
            raise AssertionError(f"{name}: columns {first} to {last} of {wide} have no aura for {empty} updates")
    calm, moves = statistics.mean(fire.changed for fire in orange), [fire.changed for fire in aura]
    if min(moves) < .005 or (max(moves) > .5 if "panel" in name else statistics.mean(moves) > .8 * calm):
        raise AssertionError(f"{name}: {calm:.3f} of the fire changes in an update, and of the aura {moves}")
    stays = statistics.mean(len(a.places & b.places) / max(len(a.places | b.places), 1)
                            for a, b in zip(aura, aura[16:]))
    if stays > .75:
        raise AssertionError(f"{name}: {stays:.2f} of the aura is where it was 16 updates before")


def turns(fires):
    """The colours of a side's fires in turn"""
    return [key for key, _ in itertools.groupby(fire.tone for fire in fires if fire.tone)]


def check_combo(name, mine, other, climb):
    """The fires of a side in a combo of its own and of the one it hits. The flames climb before the colour turns, and
    their height is back before the colour is: they come out of the aura as low as they were at first. climb: whether to
    look at the first of that"""
    if turns(mine) != ["orange", "purple", "orange"] or turns(other) != ["orange"]:
        raise AssertionError(f"{name}: in a combo the fires are {turns(mine)}, and {turns(other)} for the one hit")
    if sum(abs(a - b) > 2 for a, b in zip(mine[0].high, other[0].high)) < .25 * len(mine[0].high):
        raise AssertionError(f"{name}: the two sides burn as mirror images")
    size, colours = [len(fire.places) for fire in mine], [fire.tone for fire in mine]
    start, end = colours.index("purple"), len(colours) - 1 - colours[::-1].index("purple")
    leaves, back = max(n for n in range(start) if colours[n] == "orange"), colours.index("orange", end)
    # the calm fire's own flicker takes six updates of it up to 1.12 of its mean. The nine updates after the aura are
    # .8 to 1.04 of it, and 1.3 to 1.5 if the height goes back last
    calm, after = statistics.mean(size[:40]), statistics.mean(size[back:back+9])
    climbed = statistics.mean(size[leaves-2:leaves+1])
    if end - start < 50 or climb and climbed < 1.2 * calm or after > 1.15 * calm:
        raise AssertionError(f"{name}: the orange flames cover {calm:.0f} pixels, {climbed:.0f} when they turn, and "
                             f"{after:.0f} when they are back, {back-leaves} updates later")
    check_aura(name, mine[1:40], mine[start+12:end-14])


def check_turn(run, disc, style):
    """A side's fire turns into the purple aura while it has the other in hit stun or block stun, and into fire again,
    whichever side it is. While both are in stun, both have their orange fire."""
    mine, other = blazes(run, disc, style, "w:130,5LP,5MP,5HP,236+P,w:60", 90, 290)
    check_combo(f"{style}, player 1", mine, other, True)
    # Panel Break's few drawings happen to shrink just when these climb, by as much. The game has one rule for both
    # sides, so player 1 stands for it
    other, mine = blazes(run, disc, style, "w:170", 90, 290, ",p2at:130:HP:3,p2on:hit1:0:236+P")
    check_combo(f"{style}, player 2", mine, other, False)
    mine, other = blazes(run, disc, style, "w:110,5HP", 100, 210, ",guard:3")
    if turns(mine) != ["orange", "purple", "orange"] or turns(other) != ["orange"]:
        raise AssertionError(f"{style}: against a guard the fires are {turns(mine)}, and {turns(other)} for the one that blocks")
    # the second hit comes a few updates after the first one's stun is over: a dip, and no other colour
    mine, _ = blazes(run, disc, style, "w:110,5LP", 100, 215, ",on:hit:20:5HP")
    colours = [fire.tone for fire in mine]
    if turns(mine) != ["orange", "purple", "orange"] or None in colours[colours.index("purple"):colours.index("purple")+30]:
        raise AssertionError(f"{style}: in a string with a short gap the fire goes {colours}")
    # both strike in the same update, and both are hit
    both = blazes(run, disc, style, "w:110,5HP", 100, 180, ",p2at:110:HP:3")
    health = [[len(lit(pixels(run / f"shot_{i}.bmp"), BARS[style][0], side)) for i in (100, 180)] for side in (0, 1)]
    if any(before <= after for before, after in health):
        raise AssertionError(f"{style}: the two did not hit each other, their life bars' lit pixels: {health}")
    if [turns(fires) for fires in both] != [["orange"]] * 2:
        raise AssertionError(f"{style}: with both in stun the fires are {turns(both[0])} and {turns(both[1])}")
    mine, _ = blazes(run, disc, style, "w:28,5LP,5MP,5HP", 45, 75)
    if turns(mine) != ["purple"]:
        raise AssertionError(f"{style}: a bar filled in its owner's combo catches in {turns(mine)}")


def veil(hot, cold, style, side):
    """What stands over a side's bar in one picture and not in the other, the same match with a lower meter. A flame is
    stronger in colour than what is behind it; smoke, a grey laid over it, never much. Gives the heights of the smoke's
    pixels over the frame, how many columns of the bar have some, the pixels of a flame, and how much more red than blue the
    smoke has laid on"""
    x, y, w, h, gap, _ = CELLS[style]
    scale, wide = len(hot) // 480, 5 * w + 4 * gap
    high, columns, flame, tint = [], set(), 0, []
    for col in range((x + 4) * scale, (x + wide - 4) * scale):
        at = 640*scale - 1 - col if side else col
        for row in range((y - 60) * scale, (y - 3) * scale):
            a, b = color(hot, (at, row)), color(cold, (at, row))
            if max(abs(p - q) for p, q in zip(a, b)) <= 16:
                continue
            if max(a) - min(a) > max(b) - min(b) + 40:
                b, g, r = a
                flame += r > 1.6 * b or min(r, b) > 1.4 * g      # down to the dark red or violet it cools to
            else:
                high.append(y - row / scale)
                columns.add(col)
                tint.append((b[2] - b[0], a[2] - a[0]))
    # over a stage of many colours the smoke's own is what is left where the stage's is none: the line through the pixels.
    # A hyper's flash is of one colour
    warm = 0
    if len(tint) > 50:
        behind, seen = zip(*tint)
        warm = statistics.linear_regression(behind, seen)[1] if len(set(behind)) > 1 else statistics.mean(seen) - behind[0]
    return high, len(columns) / (wide * scale), flame / scale**2, warm


def spend(run, disc, style, level, shots, entry="w:120,2A1", renderer="soft", first=""):
    """The pictures of a match in which both sides spend a quarter of a level on an assist, from that many levels"""
    capture(run, disc, (style,)*3, renderer=renderer, late=True, shots=shots, first=first, entry=entry,
            setup=f"gauge:{level},gauge2:{level},gauge_off,noheal,p2at:121:2A1:3,tail:{max(shots)+10}")
    return [pixels(run / f"shot_{i}.bmp", 1 if renderer == "soft" else 2) for i in shots]


def check_smoke(run, disc, style):
    """A spend from five levels: the flames sink and are gone within 30 updates, and where they stood smoke does, over most of
    the bar. It climbs, thins, and nothing is left of it 104 updates after the spend. After a spend from three levels or
    four there is none."""
    shots = range(105, 250)
    cold, low, hot = (spend(run, disc, style, level, shots) for level in (4, 3, 5))
    warmth = []
    for side in (0, 1):
        for n, (a, b) in enumerate(zip(low, cold)):
            high, _, flame, _ = veil(a, b, style, side)
            if high or flame:
                raise AssertionError(f"{style}: player {side+1}, update {shots[n]}: spends from three levels and from four "
                                     f"differ over the bar in {len(high) + flame} pixels")
        spent = next((n for n, rows in enumerate(hot) if trail(rows, style, 4, side) > 2), None)
        if spent is None or not 8 <= spent <= 35:
            raise AssertionError(f"{style}: player {side+1} spends at {spent}")
        seen = [veil(a, b, style, side) for a, b in zip(hot, cold)]
        size = [len(high) for high, *_ in seen[spent:]]
        flame = [flames for _, _, flames, _ in seen]
        rise = [statistics.median(high) if high else 0 for high, *_ in seen[spent:]]
        name, burning = f"{style}: player {side+1}, updates since the spend", statistics.median(flame[spent-8:spent])
        if burning < 100 or statistics.mean(flame[spent+13:spent+17]) > .75 * burning or max(flame[spent+30:]) > .1 * burning + 5:
            raise AssertionError(f"{name}: pixels of flame {flame[spent-5:spent+50]}")
        if min(size[20:41]) < 700 or min(wide for _, wide, *_ in seen[spent+20:spent+41]) < .5:
            raise AssertionError(f"{name}: pixels of smoke {size}, from 20 to 40 it should cover the bar")
        if statistics.mean(rise[45:56]) < statistics.mean(rise[14:21]) + 4:
            raise AssertionError(f"{name}: the smoke does not climb: {rise[:60]}")
        if statistics.mean(size[78:85]) > .5 * max(size) or any(size[104:]):
            raise AssertionError(f"{name}: the smoke does not thin out and go: {size}")
        warmth.append(statistics.mean(tint for *_, tint in seen[spent+40:spent+61]))
    if min(warmth) < 2:
        raise AssertionError(f"{style}: the smoke after an orange fire is not warm on both sides: {warmth}")


def check_smoke_never(run, disc, style):
    """Eleven fireballs bring a bar one point under the fifth level: it has never burned, so a spend from there shows no
    smoke. The match with a level less tells."""
    shots, frames = range(645, 780), []
    for level in (4, 3):
        capture(run, disc, (style,)*3, late=True, shots=shots, entry="w:20," + "236+P,w:50,"*11 + "2A1",
                setup=f"gauge:{level},gauge2:1,gauge_off,tail:790")
        frames.append([pixels(run / f"shot_{i}.bmp") for i in shots])
    spent = next((n for n, rows in enumerate(frames[0]) if trail(rows, style, 4) > 2), None)
    if spent is None or not 5 <= spent <= 30 or surface(frames[0][spent-1], style, 0, 4) < .9 * CELLS[style][3]:
        raise AssertionError(f"{style}: the bar is not spent from just under five levels: {spent}")
    for n, (a, b) in enumerate(zip(*frames)):
        high, _, flame, _ = veil(a, b, style, 0)
        if high or flame:
            raise AssertionError(f"{style}: {n-spent} updates after a spend from under five levels {len(high)} pixels of smoke "
                                 f"and {flame} of flame")


def check_smoke_again(run, disc, style):
    """The training mode fills the bar up and it is spent again while the smoke of the first spend is still up: that one goes
    on as if nothing had happened, new smoke stands under it, and nothing is left 104 updates after the second spend. Told
    from the same match with the Classic meter."""
    shots, frames = range(130, 285), []
    for meter in (style, "classic"):
        capture(run, disc, (style, meter, style), late=True, shots=shots, entry="w:90,2A1,w:58,2A2,w:20",
                setup="gauge:5,gauge2:5,noheal,tail:300")
        frames.append([pixels(run / f"shot_{i}.bmp") for i in shots])
    x, y, w, h, gap, _ = CELLS[style]
    # in how many places something stands well above the frame, an update at a time: the flames are lower
    high = [sum(max(abs(p - q) for p, q in zip(color(a, (col, row)), color(b, (col, row)))) > 16
                for col in range(x + 4, x + 5*w + 4*gap - 4) for row in range(y - 60, y - 22)) for a, b in zip(*frames)]
    high = dict(zip(shots, high))
    # The spend is at 156. The liquid that pours in just before it has the trail's red in it, so that one does not tell
    if min(high[n] for n in range(140, 165)) < 1000 or any(abs(high[n+1] - high[n]) > .2 * high[n] for n in range(140, 165)):
        raise AssertionError(f"{style}: the older smoke jumps or goes at the second spend: {high}")
    if statistics.mean(high[n] for n in range(201, 217)) < 1000 or max(high[n] for n in shots if n >= 260) > 40:
        raise AssertionError(f"{style}: no smoke after the second spend, or for too long: {high}")


def check_smoke_purple(run, disc, style):
    """An aura that is spent stays purple until it is out, though its owner's combo ends meanwhile, and its smoke is not
    warm as the fire's is"""
    shots, frames = [*range(150, 195), *range(195, 231, 5)], []
    for level in (5, 4):
        capture(run, disc, (style,)*3, late=True, shots=shots, entry="w:110,5LP,5MP,5HP,w:32,2A1",
                setup=f"gauge:{level},gauge2:{level},gauge_off,noheal,close,tail:240")
        frames.append([pixels(run / f"shot_{i}.bmp") for i in shots])
    x, y, w, h, gap, _ = CELLS[style]
    warm = cool = 0
    for n, (hot, cold) in enumerate(zip(*frames)):
        if shots[n] > 194:
            break
        for col in range(x + 4, x + 5*w + 4*gap - 4):
            for row in range(y - 60, y - 3):
                p, q = color(hot, (col, row)), color(cold, (col, row))
                if max(abs(i - j) for i, j in zip(p, q)) > 16 and max(p) - min(p) > max(q) - min(q) + 40:
                    warm += p[2] > 1.6 * p[0]
                    cool += p[0] > .9 * p[2]
    if cool < 3000 or warm > 100:
        raise AssertionError(f"{style}: {cool} pixels of the aura and {warm} of fire, from the combo to the fire's end")
    tint = [veil(a, b, style, 0)[3] for i, a, b in zip(shots, *frames) if i >= 190 and i % 5 == 0]
    if statistics.mean(tint) > 4:
        raise AssertionError(f"{style}: the smoke after the aura is warm: {tint}")


def check_smoke_twice(run, disc, style):
    """The same smoke after another job, and with a pause in it of 41 frames, through which it stands still"""
    after = [150, 165, 185]
    plain = spend(run, disc, style, 5, after)
    if spend(run, disc, style, 5, after, first="JOB\twait\tNORM\tw:5\tauto\tprobe,tail:37\n") != plain:
        raise AssertionError(f"{style}: the same match drew another smoke after another job")
    x, y, w, h, gap, _ = CELLS[style]

    def bar(rows):
        """The smoke's place over both bars, clear of the pause's own window"""
        return [row[(x + 4)*4:(x + 5*w + 4*gap)*4] + row[(640 - x - 5*w - 4*gap)*4:(636 - x)*4] for row in rows[y-55:y+h]]

    held = [160, 170, 180, 206, 226]
    frames = spend(run, disc, style, 5, held, entry="w:120,2A1,w:26,START,w:37,START,w:80")
    if any(bar(rows) != bar(frames[0]) for rows in frames[1:3]):
        raise AssertionError(f"{style}: the smoke moves in a pause")
    if [bar(rows) for rows in frames[3:]] != [bar(rows) for rows in plain[1:]]:
        raise AssertionError(f"{style}: the smoke goes on differently after a pause")
    if bar(frames[0]) == bar(frames[3]):
        raise AssertionError(f"{style}: the smoke stands still after a pause")


def check_smoke_gpu(run, disc, style):
    """The GPU renderer has it too, at twice the game's size"""
    shots = [118, 160, 245]
    hot, cold = (spend(run, disc, style, level, shots, renderer="gpu") for level in (5, 4))
    for side in (0, 1):
        seen = [veil(a, b, style, side) for a, b in zip(hot, cold)]
        size, flame = [len(high) for high, *_ in seen], [flames for _, _, flames, _ in seen]
        if flame[0] < 100 or max(flame[1:]) > .1 * flame[0] + 5 or size[1] < 1400 or seen[1][1] < .5 or size[2]:
            raise AssertionError(f"{style}: player {side+1}: pixels of flame {flame} and of smoke {size} at updates {shots}")


def check_same_twice(run, disc, style):
    """The same match draws the same after another job, when what a host counts for itself has gone on, and after a pause
    of 41 frames, when the count of the game's frames has."""
    first = check_fire(run, disc, style)
    if check_fire(run, disc, style, first="JOB\twait\tNORM\tw:5\tauto\tprobe,tail:37\n") != first:
        raise AssertionError(f"{style}: the same match drew other frames after another job")
    drawn = []
    for entry, late in (("w:200", 0), ("w:90,START,w:37,START,w:70", 41)):
        shots = [130 + late, 160 + late]
        capture(run, disc, (style,)*3, setup="gauge:5,gauge2:5,gauge_off,noheal,tail:260", entry=entry, shots=shots)
        drawn.append([pixels(run / f"shot_{i}.bmp")[400:] for i in shots])
    if drawn[0] != drawn[1]:
        raise AssertionError(f"{style}: the same match drew another meter after a pause")


def check_types(run, disc, style, renderer="soft"):
    """Each bar runs from its fighter's assist type's colour to yellow, and past the portraits only the bars differ between
    types."""
    around = []
    for types in (("0,1,2", "2,0,1"), ("1,2,0", "0,1,2")):
        rows = capture(run, disc, (style,)*3, renderer=renderer, setup="gauge_off,tail:80", entry="w:20", types=types)
        scale = len(rows) // 480
        bare = [bytearray(row) for row in rows[:108*scale]]
        for side in (0, 1):
            for slot, (x, y, w, h, *_) in enumerate(BARS[style]):
                kind = int(types[side].split(",")[slot])
                for part in (.1, .3, .5, .7, .9):
                    col, row = int((x + w*part) * scale), int((y + h*.6) * scale)
                    got = color(rows, (640*scale - 1 - col if side else col, row))[::-1]
                    want = [a + (b - a)*part for a, b in zip(YELLOW, TYPES[kind])]
                    if max(abs(a - b) for a, b in zip(got, want)) > 40:
                        raise AssertionError(f"{style}: player {side+1}, slot {slot}, type {kind}: {got} at {part}, not {want}")
                left, right = 0, int((x + w + 2) * scale)
                if side:
                    left, right = 640*scale - right, 640*scale - left
                for row in range(int((y - 1) * scale), int((y + h + 1) * scale)):
                    bare[row][left*4:right*4] = bytes((right - left) * 4)
        for row in bare:    # the portraits, whose ground has the type's colour too
            row[:58*scale*4] = row[-58*scale*4:] = bytes(58*scale*4)
        around.append(bare)
    if around[0] != around[1]:
        raise AssertionError(f"{style}: the types show outside the life bars")


def check_faces(run, disc, style, renderer="soft"):
    """The fighters' painted faces take the game's own pictures' place: up to the rim of each window, and nowhere else. The game's
    first drawn frame, as which a measuring run may begin, has none yet."""
    own, face = (capture(run, disc, (style,)*3, renderer=renderer, setup="gauge_off,tail:80", entry="w:20", shots=(2,), paintings=given)
                 for given in ("0", None))
    scale = len(own) // 480
    # both players' together: where one fighter's two pictures have the same colour at the rim, the other's do not
    changed = {(col, row) for row in range(108*scale) for col in range(100*scale) for at in (col, 640*scale - 1 - col)
               if color(own, (at, row)) != color(face, (at, row))}
    for left, top, right, bottom in WINDOWS[style]:
        seen = {at for at in changed if left - 1 <= at[0]/scale <= right + 1 and top - 1 <= at[1]/scale <= bottom + 1}
        changed -= seen
        if not seen:
            raise AssertionError(f"{style}: the window at {left}, {top} has the game's own picture")
        box = [f(at[k] for at in seen)/scale for f, k in ((min, 0), (min, 1), (max, 0), (max, 1))]
        if max(abs(a - b) for a, b in zip(box, (left, top, right, bottom))) > 3:
            raise AssertionError(f"{style}: the face fills {box}, not {left, top, right, bottom}")
    if changed:
        raise AssertionError(f"{style}: a face shows outside its window, at {sorted(changed)[:4]}")


def check_ends(run, disc, style):
    """The meter's closed end and the life bars' full one, in the look on its own"""
    rows = capture(run, disc, (style,)*3)
    if style in MARKS:
        check_marks(rows, style)
    check_full(rows, style)


CHECKS = (("the clean ends of the full bars", check_ends),
          ("the assist types' colours", check_types),
          ("the faces beside the life bars", check_faces),
          ("the faces beside the life bars on the GPU", check_faces, "gpu"),
          ("the colour of each level", check_levels),
          ("the liquid rises", check_rise),
          ("a gain pours in", check_pour),
          ("the red trail", check_tail),
          ("the fire catches and dies", check_catch),
          ("the fire turns into the aura and back", check_turn),
          ("the fire, the same twice", check_same_twice),
          ("the fire goes out into smoke", check_smoke),
          ("no smoke from under five levels", check_smoke_never),
          ("smoke over older smoke", check_smoke_again),
          ("the aura goes out into cool smoke", check_smoke_purple),
          ("the smoke, the same twice", check_smoke_twice),
          ("a pause holds the picture", check_pause),
          ("the colours on the GPU", check_levels, "gpu"),
          ("the assist types on the GPU", check_types, "gpu"),
          ("the fire on the GPU", check_fire, "gpu"),
          ("the smoke on the GPU", check_smoke_gpu),
          ("empty and nearly empty life bars", check_empty),
          ("life bars and the fine art on the GPU at 1280x960", check_gpu))


PARTS = ("looks", "meter", "fire", "smoke")


def part_of(name):
    """The part of tests/registry/fight-hud.txt that has a check: each has one, so none can be forgotten"""
    return next((part for word, part in (("smoke", "smoke"), ("fire", "fire"), ("bars", "looks"), ("combinations", "looks")) if word in name), "meter")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for key in ("game", "out"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--disc", type=Path)
    parser.add_argument("--patch", help="without it the game folder is one that mvc2_test prepared: it has the disc and one patch, the games' folders in "
                        "OUT are removed at the end, and exit code 2 says that a check could not be run, which is no verdict")
    parser.add_argument("--jobs", type=int, default=4, help="games run at once")
    parser.add_argument("--only", action="append", help="a part of a check's name (or 'combinations'); any number of them")
    parser.add_argument("--part", choices=PARTS, help="one of the four parts that the checks fall into")
    args = parser.parse_args()
    prepared = args.patch is None
    if prepared:
        args.patch, args.disc, args.out = next((args.game / "patches").iterdir()).name, args.game / "disc", args.out / "run"
    elif not args.disc:
        parser.error("--patch needs --disc")
    out, disc = args.out.resolve(), args.disc.resolve()
    if not args.patch.startswith("umvsc2-") or Path(args.patch).name != args.patch:
        parser.error("expected a single patch folder name")
    out.mkdir(parents=True)
    free = queue.Queue()
    start = time.time()
    patch = Path("patches") / args.patch
    for i in range(args.jobs):
        run = out / f"game{i}"
        run.mkdir()
        for name in ("mvc2dc.exe", "SDL3.dll"):
            shutil.copy2(args.game / name, run)
        shutil.copytree(args.game / patch, run / patch)
        shutil.copytree(args.game / "paintings", run / "paintings")
        free.put(run)
    failures, missing, lines, kept = [], [], [], {}

    def alone(name, work, *rest):
        """work in a game folder nothing else runs in: what it gives back, or None when it failed or was not run"""
        run = free.get()
        try:
            return work(run, disc, *rest) or True
        except NotRun:
            missing.append(name)
            keep(run, out, name)
        except Exception as exc:
            failures.append(f"{name}: {exc}")
            keep(run, out, name)
        finally:
            free.put(run)

    def wanted(name):
        return (not args.only or any(part in name for part in args.only)) and args.part in (None, part_of(name))

    def mix(run, disc, styles):
        """One combination's frame. Whether it is right shows only once all are there, so what the run left is kept till then"""
        rows = capture(run, disc, styles)
        kept[styles] = keep(run, out, f"combination {', '.join(styles)}")
        return rows

    def compare(combos, frames):
        """How many combinations match the looks on their own"""
        suspects = set()
        passed, refs = 0, {style: parts(frames[(style,)*3]) for style in STYLES if frames[(style,)*3]}
        for i, key in enumerate(KEYS):
            if len({v[i] for v in refs.values()}) != len(refs):
                failures.append(f"indistinguishable {key} styles")
        for styles in combos:
            life, plain = styles[0], frames[(styles[0], styles[1], "classic")]
            if not frames[styles]:
                continue
            if not plain or any(style not in refs for style in styles):
                missing.append(f"combination {', '.join(styles)}")
                continue
            got = parts(frames[styles])
            diff = [k for i, k in enumerate(KEYS) if got[i] != refs[styles[i]][i]]
            if bars(frames[styles], life) != bars(plain, life):
                diff.append("life bars under the clock")
            if diff:
                failures.append(f"{styles} differed in {diff}")
                suspects |= {styles, (life, styles[1], "classic"), *((style,)*3 for style in styles)}
            else:
                passed += 1
        for styles in set(kept) - suspects:
            shutil.rmtree(kept[styles])
        return passed

    with ThreadPoolExecutor(args.jobs) as pool:
        if wanted("combinations"):
            combos = list(itertools.product(STYLES, repeat=3))
            frames = dict(zip(combos, pool.map(lambda c: alone(f"combination {', '.join(c)}", mix, c), combos)))
            lines.append(f"{compare(combos, frames)}/{len(combos)} combinations matched")
        checks = [check for check in CHECKS if wanted(check[0])]
        jobs = [(name, style, pool.submit(alone, f"{name}, {style}", work, style, *rest))
                for name, work, *rest in checks for style in BARS]
        for name, *_ in checks:
            passed = [style for its, style, job in jobs if its == name and job.result()]
            lines.append(f"{name}: {', '.join(passed) or 'none'}")
    lines += [f"not run: {name}" for name in sorted(missing)] + [f"FAILED {text}" for text in sorted(failures)]
    result = "## Results\n" + "".join(f"- {line}\n" for line in lines)
    meta = (f"\n## Run metadata\n- {time.ctime(start)}, {time.time()-start:.1f} seconds, patch {args.patch}\n"
            f"- {len(stopped)} runs stopped after standing still for {STILL} seconds, at most {TRIES} tries each\n")
    with suppress(OSError):
        (out / "wrong").rmdir()     # nothing was kept
    (out / "report.md").write_text(result + meta)
    print(result + meta)
    if prepared:
        for i in range(args.jobs):
            shutil.rmtree(out / f"game{i}")
        if missing and not failures:
            sys.exit(2)
    if failures or missing:
        sys.exit(1)


if __name__ == "__main__":
    try:
        main()
    except Exception:  # its exit code would be 1, which says that the test failed
        if "--patch" in sys.argv:
            raise
        traceback.print_exc()
        sys.exit(2)
