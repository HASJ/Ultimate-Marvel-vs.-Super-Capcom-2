"""Replay the Akuma Gamma → Tenma Gou Zankuu → DAT regression with the Windows port."""

import argparse
from datetime import datetime, timezone
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from time import monotonic
import traceback


def read_frames(trace):
    jobs = {}
    current = None
    for line in trace.splitlines():
        if start := re.match(r"PROBE (\w+) start ", line):
            current = jobs.setdefault(start[1], {})
        elif line.startswith("PROBE ") and " end " in line:
            current = None
        elif current is not None and (row := re.match(r"(?:P1|P2|W) k=(\d+) (.*)", line)):
            current.setdefault(int(row[1]), {}).update(re.findall(r"([\w.]+)=([\w.-]+)", row[2]))
    return jobs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, help="a run folder that mvc2_test prepared: the game runs in it, with its patch and disc. Exit code 2 then says "
                        "that the test could not do its work, which is no verdict")
    parser.add_argument("paths", type=Path, nargs="+", metavar="PATH", help="the built Windows mvc2dc.exe, the matching signed patch directory, the Dreamcast "
                        "disc files directory and a new directory for this test run; with --game that last one alone")
    parser.add_argument("--slot", type=int, choices=(1, 2), default=1, help="Akuma's assist slot")
    args = parser.parse_args()
    if len(args.paths) != (1 if args.game else 4):
        parser.error("expected EXE PATCH DISC OUT, or --game GAME OUT")
    out = args.paths[-1].resolve()
    if args.game:
        home = args.game.resolve()
        disc, patch, out = home / "disc", next((home / "patches").iterdir()), out / "run"
        out.mkdir(parents=True)
    else:
        exe, patch, disc = args.paths[:3]
        home, disc = out, disc.resolve()
        out.mkdir(parents=True)
        shutil.copy2(exe, out / "mvc2dc.exe")
        shutil.copy2(exe.with_name("SDL3.dll"), out)
        shutil.copytree(patch, out / "patches" / patch.name)

    assist, other = f"A{args.slot}", f"A{3 - args.slot}"
    assist_types = "0,2,0" if args.slot == 1 else "0,0,2"
    setup = f"probe,mid,tail:310,gauge_off,cs:37:3,type1:{assist_types},seed:1"
    active_tag = f"w:65,{assist},w:33,{assist}"
    hyper = active_tag + ",w:8,h:8:7,236+PP"
    cases = {
        "flash": (hyper + f",w:20,{assist}", setup, ["2c", "1e", "2c"], [72, 144, 72]),
        "after_flash": (hyper + f",w:50,{assist}", setup, ["2c", "1e", "2c"], [72, 144, 72]),
        # The other assist button in a hyper combo is a super tag when a bar is left; two bars leave less than that here.
        "wrong_button": (hyper + f",w:20,{other}", setup.replace("cs:37:3", "cs:37:2"), ["2c", "1e"], [72, 144]),
        "short_meter": (
            hyper.replace(f"65,{assist}", f"65,2{assist}", 1) + f",w:20,{assist}",
            setup.replace(f"cs:37:3,type1:{assist_types}", "cs:37:2,type1:0,0,0"),
            ["2c", "1e"], [36, 72, 144],
        ),
    }
    jobs = ["MVC2MJOB 1", "CHAR\t2c\tMagneto"]
    jobs.extend(f"JOB\t{name}\tHYPER\t{inputs}\tauto\t{options}"
                for name, (inputs, options, _, _) in cases.items())
    (home / "jobs.txt").write_text("\n".join(jobs) + "\n", encoding="ascii")
    env = {**os.environ, "MVC2_FRAMES": "5000", "SDL_WINDOW_ACTIVATE_WHEN_SHOWN": "0",
           "MVC2_SHOW_TEST_WINDOW": "0", "MVC2_DC_DISC": str(disc),
           "MVC2_MEASURE_P1_PARTNERS": "1e,27" if args.slot == 1 else "27,1e",
           "MVC2_MEASURE_TRACE": str(out / "frames.txt"),
           "MVC2_MEASURE_WATCH": "p1.hyper_stop_flag,p1a.disp_flag,p1b.disp_flag"}
    started = monotonic()
    lines = ["## Results", ""]
    failed = not_run = False
    try:
        subprocess.run([home / "mvc2dc.exe", "--measure-movelist=jobs.txt", "--measure-out=results.txt"],
                       cwd=home, env=env, creationflags=subprocess.CREATE_NO_WINDOW, check=True, timeout=600 if args.game else 45)
        frames = read_frames((out / "frames.txt").read_text(encoding="utf-8"))
        for name, (_, _, expected_points, expected_costs) in cases.items():
            points, costs = [], []
            gauge = 0
            for row in frames.get(name, {}).values():
                if not points or points[-1] != row["ch"]:
                    points.append(row["ch"])
                current = int(row["g1"])
                if current < gauge:
                    costs.append(gauge - current)
                gauge = current
            passed = points == expected_points and costs == expected_costs
            if name == "flash":
                rows = frames.get(name, {})
                visible = "p1a.disp_flag" if args.slot == 1 else "p1b.disp_flag"
                flash = [tick for tick, row in rows.items() if row.get("p1.hyper_stop_flag") == "1"]
                returned = [tick for tick, row in rows.items() if flash and tick > flash[0] and row["ch"] == "2c"]
                passed &= bool(flash and returned and returned[0] == flash[-1] + 2
                               and all(rows[tick].get(visible) == "1" for tick in flash))
            failed |= not passed
            lines.append(f"- {name} {'passed' if passed else 'failed'}. Point order {points}. Gauge costs {costs}.")
    except (OSError, subprocess.SubprocessError, KeyError, ValueError) as error:
        failed, not_run = True, not failed and args.game is not None and isinstance(error, (OSError, subprocess.TimeoutExpired))
        lines.append(f"- Game or trace failed with {type(error).__name__}.")
        print(error)
    finally:
        lines.extend(["", "## Run metadata", "", f"- UTC {datetime.now(timezone.utc).isoformat()}",
                      f"- Duration {monotonic() - started:.2f} s", f"- Patch {patch.name}",
                      f"- Akuma's assist slot {args.slot}"])
        (out / "report.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("\n".join(lines))
    return 2 if not_run else int(failed)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception:  # its exit code would be 1, which says that the test failed
        if "--game" not in sys.argv:
            raise
        traceback.print_exc()
        raise SystemExit(2)
