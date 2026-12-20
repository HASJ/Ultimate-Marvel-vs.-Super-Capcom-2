"""Windows HUD E2E. Give a staged game folder, its patch ID, a disc folder and a new output directory.

Each capture runs a real training match. The temporary installation keeps players' screenshots,
settings and logs untouched. The three clock frames have different wings that overlap the ends
of some lifebars, so only compare the dial itself when checking independent choices.
"""
import argparse
import hashlib
import itertools
import os
from pathlib import Path
import shutil
import struct
import subprocess
import time

STYLES = ("classic", "chrome", "panel", "jazz")
KEYS = ("life", "meter", "clock")
REGIONS = ((0, 0, 266, 108), (0, 424, 640, 480), (305, 6, 335, 69))


def pixels(path):
    data = path.read_bytes()
    offset = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    if w != 640 or abs(h) != 480 or len(data) - offset != 640 * 480 * 4:
        raise ValueError("Expected a 640x480 32-bit BMP")
    rows = [data[i:i + 2560] for i in range(offset, len(data), 2560)]
    return rows[::-1] if h > 0 else rows


def digest(rows, region):
    x, y, right, bottom = region
    return hashlib.sha256(b"".join(row[x*4:right*4] for row in rows[y:bottom])).digest()


def capture(run, disc, styles, count=1, renderer="soft"):
    (run / "hud.cfg").write_text("".join(f"hud_{k} = {v}\n" for k, v in zip(KEYS, styles)))
    (run / "job.txt").write_text("MVC2MJOB 1\nCHAR\t00\tRyu\nJOB\thud\tNORM\tw:10,2A1\tauto\t"
                                 f"probe,gauge:3,gauge_off,tail:80,shot:1:{count}\n")
    env = dict(os.environ, MVC2_DC_DISC=str(disc), MVC2_CONFIG="hud.cfg", MVC2_HEADLESS="1",
               MVC2_RENDERER=renderer, MVC2_MEASURE_P1_PARTNERS="39,1b",
               MVC2_SHOT=",".join(str(i+1) for i in range(count)))
    for name in ("result.txt", "shot_1.bmp"):
        (run / name).unlink(missing_ok=True)
    subprocess.run([str(run / "mvc2dc.exe"), "--measure-movelist", "job.txt", "result.txt"],
                   cwd=run, env=env, check=True, creationflags=subprocess.CREATE_NO_WINDOW, timeout=60)
    if "\tOK\t" not in (run / "result.txt").read_text():
        raise RuntimeError((run / "result.txt").read_text())
    rows = pixels(run / "shot_1.bmp")
    return [digest(rows, region) for region in REGIONS]


def check_tail(run):
    # At three levels Down+A1 spends a quarter of segment three. The bright
    # portion drops immediately. On contact the assist can earn some back.
    widths, available = [], []
    for i in range(1, 76):
        row = pixels(run / f"shot_{i}.bmp")[453]
        colors = [row[x*4:x*4+3] for x in range(134, 172)]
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
    args = parser.parse_args()
    out, disc = args.out.resolve(), args.disc.resolve()
    out.mkdir(parents=True)
    run = out / "game"
    run.mkdir()
    start = time.time()
    passed, failures = 0, []
    trail_passed = False
    try:
        for name in ("mvc2dc.exe", "SDL3.dll"):
            shutil.copy2(args.game / name, run)
        if not args.patch.startswith("umvsc2-") or Path(args.patch).name != args.patch:
            raise ValueError("Expected a single patch folder name")
        patch = Path("patches") / args.patch
        shutil.copytree(args.game / patch, run / patch)
        refs = {}
        for style in STYLES:
            refs[style] = capture(run, disc, (style,)*3)
        for i, key in enumerate(KEYS):
            if len({v[i] for v in refs.values()}) != 4:
                raise AssertionError(f"indistinguishable {key} styles")
        passed = 4
        capture(run, disc, ("classic", "chrome", "classic"), 75)
        check_tail(run)
        trail_passed = True
        for styles in itertools.product(STYLES, repeat=3):
            if len(set(styles)) == 1:
                continue
            got = capture(run, disc, styles)
            diff = [k for i, k in enumerate(KEYS) if got[i] != refs[styles[i]][i]]
            if diff:
                failures.append(f"{styles} differed in {diff}")
            else:
                passed += 1
            print(passed, styles, diff, flush=True)
        if failures:
            raise AssertionError(failures)
    except Exception as exc:
        failures.append(str(exc))
        raise
    finally:
        trail = "passed" if trail_passed else "unverified"
        result = f"## Results\n{passed}/64 combinations matched. Meter trail: {trail}. Failures: {failures}\n"
        meta = f"\n## Run metadata\n{time.ctime(start)}, {time.time()-start:.1f} seconds, patch {args.patch}\n"
        (out / "report.md").write_text(result + meta)
        print(result)


if __name__ == "__main__":
    main()
