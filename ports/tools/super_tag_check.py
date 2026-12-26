"""Replay the super tag cases (Magneto with Akuma and Ken, and with Strider and Akuma) and the counter tag's timing with the Windows port.

A super tag is an assist button pressed in the middle of the point's hyper combo while that partner is off the
screen. Every case is one measurement job or more, and the cases with the same partners are played by one run of the game,
with `MVC2_GRAV_TRACE`, whose log lines (`CTAG`, `TAGFREEZE`, `TAGPORTRAIT`, `TAGCTRL`; src/pl_tag.c) say the frame of
each step. A case reads the trace and the log lines of its own jobs only."""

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

MAGNETO, AKUMA, KEN, STRIDER = "2c", "1e", "27", "05"
ACT_CHANGE, ACT_NML_ATCK, ACT_JUMP, ACT_SUPER = 28, 20, 2, 29
TEMPEST = "236+KK"
SUPER_TAG_FREEZE, SUPER_TAG_RUN = 6, 20
COUNTER_TAG_FREEZE, COUNTER_TAG_TOTAL = 13, 50
BAR = 144
GOLD_COST, GOLD_FRAMES = BAR // 2, 3  # a Gold Tag: the assist button pressed in the first three frames after the hyper combo's flash
# Level 3 in the gauge: the hyper costs a bar, and the super tag the bar after it.
SETUP = "probe,mid,gauge_off,noheal,cs:37:{level},seed:1,tail:{tail}"
WATCH = "p1.act_st,p1.team_no,p1.dm_flag,p1.atck_flag,p1a.be_flag,p1a.act_st,p1a.team_type,p1b.be_flag,p1b.act_st,p1b.team_type,p1.routine_1,p1.vital_new,p1.w+4e0:2,p1.hyper_stop_flag,p1a.hyper_stop_flag,p1b.hyper_stop_flag,p2.combo_dm_cnt,p1.combo_cnt"
PAD_ON = "p1.w+4e0:2"  # pad_sw.on (include/pl_work.h): the buttons pressed on this tick
ASSIST_KEYS = 0x90
FLASH = 45  # the ticks a hyper combo's flash or a snapback's stops the fight
DELAYED_FLASH = 48  # the same for Akuma's delayed 236+PP after Magneto's hyper combo, his coming in included
SHOCKWAVE = "236+PP"  # its flash comes 17 ticks into the move; Tempest's comes after 4, the snapback's after 8
TURBO_STEPS = 4  # at the default speed, turbo, every fourth frame runs a second game step (vs_rule_set, src/vs_sys.c)
TURBO_SAVE, TURBO_FIRST, TURBO_TRIAL = 60, 70, 90  # frames of the turbo run: the fight is saved, the first trial loads it, a trial's length


def read_traces(text):
    """Each probe's rows by tick, by the job's name: P1 and P2 lines as `P1.key`, `P2.key`, the watch line as its own item names."""
    jobs = {}
    current = None
    for line in text.splitlines():
        if line.startswith("PROBE ") and " start " in line:
            current = jobs[line.split()[1]] = {}
        elif line.startswith("PROBE ") and " end " in line:
            current = None
        elif current is not None and (row := re.match(r"(P1|P2|W) k=(\d+) (.*)", line)):
            tick = current.setdefault(int(row[2]), {})
            for key, value in re.findall(r"([\w.+:]+)=([\w.-]+)", row[3]):
                tick[key if row[1] == "W" else f"{row[1]}.{key}"] = value
    return jobs


def read_log(text):
    """The trace lines of the game's log: (name, {field: value}) in order."""
    log = []
    for line in text.splitlines():
        if m := re.search(r"\b(CTAG|TAGFREEZE|TAGPORTRAIT|TAGCTRL) (.*)", line):
            fields = dict(re.findall(r"(\w+)=(-?\w+)", m[2]))
            if m[1] == "CTAG":
                fields["what"] = m[2].split()[1] if len(m[2].split()) > 1 else ""
            log.append((m[1], fields))
    return log


def split_log(text):
    """The lines of the game's log by the job that wrote them, by the job's name: the `MEASURE_MOVELIST job` line ends a job's own. A refused job has none."""
    jobs, own = {}, []
    for line in text.splitlines():
        if m := re.search(r"MEASURE_MOVELIST job \w+ (\S+) ", line):
            jobs[m[1]], own = own, []
        else:
            own.append(line)
    return jobs


def jobs_of(name, inputs, setup, expect):
    """A case's CHAR line and its JOB lines by the job's name: one named as the case, or for a list of inputs `<case>_<number>` each."""
    section = "NORM" if name.startswith("counter_tag") else "HYPER"
    char = "CHAR\t" + "\t".join(expect.get("char", (MAGNETO, "Magneto")))
    if not isinstance(inputs, list):
        return char, {name: f"JOB\t{name}\t{section}\t{inputs}\tauto\t{setup}"}
    tags = expect.get("tags", [""] * len(inputs))
    return char, {f"{name}_{i}": f"JOB\t{name}_{i}\t{section}\t{one}\tauto\t{setup}" + (f",{tag}" if tag else "") for i, (one, tag) in enumerate(zip(inputs, tags))}


def play(home, out, env, run, cases):
    """Plays the jobs of the cases ({name: jobs_of}) in one run of the game, character by character. Returns each job's trace rows and log lines by the
    job's name, and by the case's name what kept its jobs from being played: a run that crashed says nothing sure about any of its cases, so it fails them all."""
    manifest = ["MVC2MJOB 1"]
    for char in dict.fromkeys(char for char, _ in cases.values()):
        manifest += [char] + [line for own, jobs in cases.values() if own == char for line in jobs.values()]
    names = [line.split("\t")[1] for line in manifest if line.startswith("JOB\t")]
    (home / "jobs.txt").write_text("\n".join(manifest) + "\n", encoding="ascii")
    trace = out / f"{run}.trace"
    (home / "mvc2.log").unlink(missing_ok=True)
    code = subprocess.run([home / "mvc2dc.exe", "--measure-movelist=jobs.txt", "--measure-out=results.txt"], cwd=home,
                          env={**env, "MVC2_MEASURE_TRACE": str(trace)}, creationflags=subprocess.CREATE_NO_WINDOW, timeout=300).returncode
    text = ""
    if not code or (home / "mvc2.log").exists():
        text = shutil.copy2(home / "mvc2.log", out / f"{run}.log").read_text(encoding="utf-8", errors="replace")
    logs = split_log(text)
    # a job the game refuses plays nothing, and one that could not start clean plays on from the job before it; the game still ends with 0
    errors = []
    for m in re.finditer(r"MEASURE_MOVELIST FAIL (.+?): (.*)|\bF5ERR (\S+) (.*)", text):
        who = m[1] or m[3]
        if line := re.fullmatch(r"line (\d+)", who):
            who = manifest[int(line[1]) - 1].split("\t")[1]
        errors.append((who, f"refused: {who}: {m[2]}" if m[1] else f"error: {who}: {m[4]}"))
    if code:
        at = next((name for name in names if name not in logs and name not in dict(errors)), None)
        crash = f"the game ended with exit code {code} in the run {run}, which plays this case too, " + (f"at the job {at}" if at else "after its last job")
        return {}, {}, {case: [crash] for case in cases}
    traces, faults = read_traces(trace.read_text(encoding="utf-8")), {}
    for case, (_, jobs) in cases.items():
        # an error that names none of the jobs (a character's boot) is every case's
        faults[case] = [error for who, error in errors if who in jobs or who not in names] or [f"not played: {name}" for name in jobs if name not in logs or name not in traces]
    return traces, logs, faults


def costs_of(rows):
    """The gauge a tick spent, in points, in the order they were spent (P2's line g1 is P1's gauge)."""
    costs, gauge = [], None
    for tick in sorted(rows):
        now = int(rows[tick]["P2.g1"])
        if gauge is not None and now < gauge:
            costs.append(gauge - now)
        gauge = now
    return costs


def points_of(rows):
    points = []
    for tick in sorted(rows):
        if not points or points[-1] != rows[tick]["P1.ch"]:
            points.append(rows[tick]["P1.ch"])
    return points


def runs_of(rows, key):
    """The lengths of the runs of ticks on which rows[tick][key] is not 0."""
    runs, last = [], None
    for tick in sorted(rows):
        if int(rows[tick][key]):
            if last == tick - 1:
                runs[-1] += 1
            else:
                runs.append(1)
            last = tick
    return runs


def stops_of(rows):
    """How long the fight stood still each time for a flash of P1's: the ticks its point carried the stop flag."""
    return runs_of(rows, "p1.hyper_stop_flag")


def stuck_of(rows):
    """The longest time a partner of P1's carried the stop flag. A whole flash is no fault, more is a flag left behind."""
    return max(runs_of(rows, "p1a.hyper_stop_flag") + runs_of(rows, "p1b.hyper_stop_flag") + [0])


def presses_of(rows):
    """The ticks on which an assist button of P1's went down."""
    return [t for t in sorted(rows) if int(rows[t][PAD_ON], 0) & ASSIST_KEYS]


def hyper_ticks(rows, slot):
    """The ticks the hyper combo (act 29) ran: by the point, then by the old point in its slot once the point changed."""
    return sum(1 for r in rows.values() if r["p1.act_st"] == str(ACT_SUPER) and r["P1.ch"] == MAGNETO
               or slot and r[f"{slot}.act_st"] == str(ACT_SUPER))


def golds_of(log, side=None):
    """The super tags of the log (of one side, or of both) in order: 1 for a Gold Tag, 0 for an ordinary one, each with its cost."""
    return [(int(f["gold"]), int(f["cost"])) for f in tags_of(log, side)]


def tags_of(log, side=None):
    return [f for name, f in log if name == "CTAG" and f["what"] == "super" and side in (None, int(f["wn"]) % 2)]


def flash_end(rows):
    """The last tick of the point's flash: play goes on from the next one."""
    return next((t for t in sorted(rows) if t - 1 in rows and int(rows[t - 1]["p1.hyper_stop_flag"]) and not int(rows[t]["p1.hyper_stop_flag"])), None)


def turbo_golds(home, out, env_base, waits):
    """A training fight with infinite gauge at its own (turbo) speed, in one run: for each place of the hyper combo among turbo's steps,
    1 for each wait if the assist press that many frames after the hyper combo's buttons made a Gold Tag, 0 for an ordinary super tag.
    Each trial loads the same saved fight, so turbo's extra steps fall alike in all of them. None if a trial made no tag, or two."""
    keys, actions, starts = ["0:minimize"], [f"{TURBO_SAVE}:save"], []
    for shift in range(TURBO_STEPS):
        for wait in waits:
            start = TURBO_FIRST + len(starts) * TURBO_TRIAL
            at = start + 20 + shift
            starts.append(start)
            actions.append(f"{start}:load")
            keys.append(f"{at - 7}+4:down,{at - 4}+6:right,{at}+3:b1,{at}+3:b2,{at + wait}+3:b3")
    config = out / "turbo"
    config.mkdir()
    (config / "mvc2.cfg").write_text("training_gauge=infinite\n", encoding="ascii")
    env = {**env_base, "MVC2_FRAMES": str(TURBO_FIRST + len(starts) * TURBO_TRIAL), "MVC2_PRESS": ",".join(keys), "MVC2_TRAINING_KEYS": ",".join(actions),
           "MVC2_TRAINING_PERSIST": "1", "MVC2_PAINTINGS": "0", "MVC2_CLOCK": "1700000000", "MVC2_RENDERER": "soft", "MVC2_CONFIG": str(config)}
    env.pop("MVC2_MEASURE_WATCH")
    subprocess.run([home / "mvc2dc.exe", "--training-char=13"], cwd=home, env=env, creationflags=subprocess.CREATE_NO_WINDOW, check=True, timeout=300)
    tags = golds_of(read_log((config / "mvc2.log").read_text(encoding="utf-8", errors="replace")))
    if len(tags) != len(starts) or any(tag not in ((0, BAR), (1, GOLD_COST)) for tag in tags):
        return None
    golds = [gold for gold, _ in tags]
    return {shift: golds[shift * len(waits):(shift + 1) * len(waits)] for shift in range(TURBO_STEPS)}


def super_tag_facts(rows, log):
    """What a super tag that happened shows: the tick of the swap, the freeze, the run and the control."""
    ticks = sorted(rows)
    swap = next((t for t in ticks if rows[t]["P1.ch"] != MAGNETO), None)
    fire = [f for name, f in log if name == "CTAG" and f["what"] == "super"]
    freeze = [f for name, f in log if name == "TAGFREEZE"]
    control = [f for name, f in log if name == "TAGCTRL" and f.get("super") == "1"]
    return swap, fire, freeze, control


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, help="a run folder that mvc2_test prepared: the game runs in it, with its patch and disc. Exit code 2 then says "
                        "that the test could not do its work, which is no verdict")
    parser.add_argument("paths", type=Path, nargs="+", metavar="PATH", help="the built Windows mvc2dc.exe, the matching signed patch directory, the Dreamcast "
                        "disc files directory and a new directory for this test run; with --game that last one alone")
    parser.add_argument("--only", help="comma separated case names")
    parser.add_argument("--part", choices=("tag", "gold", "turbo"), help="a third of the cases: the Gold Tag's (gold), its window at turbo speed (turbo), all others (tag)")
    parser.add_argument("--shot-case", help="the case whose ticks are drawn")
    parser.add_argument("--shot-token", help="the setup token that draws them (shot:<every>:<limit>:<first tick>)")
    parser.add_argument("--shots", help="MVC2_SHOT value: which of the drawn frames are saved as shot_<n>.bmp, comma separated")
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

    # name: (inputs, setup, partners, P1 character, expectation)
    after = f"w:65,{TEMPEST},w:60,A1"
    flash = f"w:65,{TEMPEST},w:20,A1"
    POOR = f"w:65,2A1,w:250,2A2,w:300,{TEMPEST}"
    cases = {
        "after_flash": (after + ",w:40,h:6:30", SETUP.format(level=3, tail=520), "1e,27", "super", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "walk": True}),
        "flash": (flash + ",w:40,h:6:30", SETUP.format(level=3, tail=520), "1e,27", "super", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "walk": True}),
        "strider": (after + ",w:40,h:6:30", SETUP.format(level=3, tail=520), "05,1e", "super", {"points": [MAGNETO, STRIDER], "costs": [BAR, BAR], "walk": True}),
        "slot_two": (f"w:65,{TEMPEST},w:60,A2,w:40", SETUP.format(level=3, tail=520), "1e,27", "super", {"points": [MAGNETO, KEN], "costs": [BAR, BAR]}),
        "exact_bar": (after + ",w:40", SETUP.format(level=2, tail=520), "1e,27", "super", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "end_gauge": 0}),
        "short_meter": (after + ",w:40", SETUP.format(level=1, tail=520), "1e,27", "none", {"points": [MAGNETO], "costs": [BAR]}),
        "no_tag": (f"w:65,{TEMPEST},w:300", SETUP.format(level=3, tail=520), "1e,27", "none", {"points": [MAGNETO], "costs": [BAR]}),
        "locked": (after + ",w:10,LP,w:4,HP,w:40", SETUP.format(level=3, tail=520), "1e,27", "locked", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR]}),
        "hit": (after + ",w:60", SETUP.format(level=3, tail=520).replace("tail:", "set:146:p2.pos_x:-100,p2at:146:HP:3,tail:"), "1e,27", "hit", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR]}),
        "jump": (after + ",w:10,8,w:40", SETUP.format(level=3, tail=520), "1e,27", "jump", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR]}),
        # DAT after a super tag: Magneto's button again gives the control back to him while he is still on the screen
        "dat_back": (after + ",w:40,A1,w:120", SETUP.format(level=3, tail=520), "1e,27", "dat", {"points": [MAGNETO, AKUMA, MAGNETO], "costs": [BAR, BAR, BAR // 2]}),
        "dat_back_hyper": (after + ",w:40,236+PP,w:30,A1,w:120", SETUP.format(level=4, tail=520), "1e,27", "dat", {"points": [MAGNETO, AKUMA, MAGNETO], "costs": [BAR, BAR, BAR, BAR // 2]}),
        # a counter tag opens no DAT: Magneto's button after it does not bring him back
        "counter_no_dat": ("w:300", "probe,mid,gauge_off,noheal,cs:37:3,set:60:p2.pos_x:-100,p2at:60:HP:3,on:hit1:2:h:4:3:LP+LK|w:60|A1|w:20|A1,seed:1,tail:260", "1e,27", "dat", {"points": [MAGNETO, AKUMA]}),
        "counter_tag": ("w:65,HP,w:200", "probe,close_in,gauge_off,gauge2:3,p2tag:2:8,seed:1,tail:260", "1e,27", "counter", {}),
        # P2's super tag: Ryu jumps, lands and throws Shinku Hadoken, then presses his first partner's assist button
        "super_tag_p2": ("w:400", "probe,mid,gauge_off,noheal,gauge2:3,p2at:5:8:3,p2on:land:0:236+PP|w:70|A1,seed:1,tail:400", "1e,27", "super_p2", {}),
        # P1's counter tag: P2 is put next to Magneto and hits him, and he tags out of the hit (back + LP+LK)
        # A press before the flash of the point's move, or on the frame it starts, waits until the flash is over: the
        # hyper combo is paid for, its flash lasts, and the point does not leave a stop flag behind
        "snap_early_tag": ("w:65,236+A1,w:1,A2,w:400,TAG2,w:300", SETUP.format(level=3, tail=900), "1e,27", "early", {"points": [MAGNETO, KEN, MAGNETO], "costs": [BAR, BAR], "stops": [FLASH]}),
        "snap_early_active": ("w:65,236+A1,w:1,A2,w:430,A2,w:33,A2,w:200", SETUP.format(level=3, tail=900), "1e,27", "early", {"points": [MAGNETO, KEN, MAGNETO], "costs": [BAR, BAR, BAR // 2], "stops": [FLASH]}),
        "hyper_early": (f"w:65,{SHOCKWAVE},w:3,A1,w:200", SETUP.format(level=3, tail=520), "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "stops": [FLASH]}),
        "hyper_early_short": (f"w:65,{SHOCKWAVE},w:3,A1,w:200", SETUP.format(level=1, tail=520), "1e,27", "early", {"points": [MAGNETO], "costs": [BAR], "stops": [FLASH]}),
        "active_early": (f"w:65,A1,w:17,{SHOCKWAVE},w:3,A1,w:200", SETUP.format(level=3, tail=520), "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR // 2], "stops": [FLASH]}),
        # P2 hits Magneto after the press and before the flash: no tag then, and none in his next hyper combo
        "early_hit": (f"w:65,{SHOCKWAVE},w:1,A1,w:150,{SHOCKWAVE},w:200", SETUP.format(level=3, tail=620).replace("tail:", "set:70:p2.pos_x:-100,p2at:70:HP:3,tail:"), "1e,27", "early", {"points": [MAGNETO], "costs": [BAR], "stops": [FLASH], "hit": True}),
        # a flag left on a partner by whatever cause (planted here) does not outlive the frame, so his return does not stop the fight
        "planted_flag": ("w:120,TAG1,w:300", SETUP.format(level=3, tail=520).replace("tail:", "set:30:p1a.hyper_stop_flag:1,tail:"), "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [], "stops": [], "stuck": 1}),
        # No press waits where no flash is to come: in a move that never flashes (Strider's Warp), and in the grab and the throw
        # that a hyper combo already flashed and paid for makes later (Shuma-Gorath's Chaos Dimension, Spiral's Metamorphose)
        "warp_at_once": ("w:65,421+LP,w:3,A1,w:200", SETUP.format(level=3, tail=300), "1e,27", "early", {"char": (STRIDER, "Strider"), "points": [STRIDER, AKUMA], "costs": [BAR], "stops": [], "at_once": True}),
        "shuma_grab": ("w:65,236+PP,w:235,HP,w:40,A1,w:100", SETUP.format(level=5, tail=500).replace("tail:", "set:300:p2.pos_x:-100,tail:"), "1e,27", "early", {"char": ("2d", "Shuma-Gorath"), "points": ["2d", AKUMA], "costs": [3 * BAR, BAR], "stops": [FLASH], "at_once": True}),
        "spiral_throw": ("w:65,214+PP,w:235,HP,w:20,A1,w:100", SETUP.format(level=5, tail=500).replace("tail:", "set:300:p2.pos_x:-100,tail:"), "1e,27", "early", {"char": ("31", "Spiral"), "points": ["31", AKUMA], "costs": [3 * BAR, BAR], "stops": [FLASH], "at_once": True}),
        # Jill's Tyrant Escape flashes again at its second command: tagged out before that, she stops the fight for the whole flash
        "second_flash": ("w:65,214+KK,w:305,236+LK,w:3,A1,w:200", SETUP.format(level=5, tail=300).replace("tail:", "set:60:p2.pos_x:-60,tail:"), "1e,27", "early", {"char": ("11", "Jill"), "points": ["11", AKUMA], "costs": [BAR, BAR, BAR], "stops": [FLASH], "stuck": FLASH, "partner_flash": True}),
        # Maximum Spider and Killer Bee Assault go on only while their combo lasts, and the tag hands the combo count to the new point: all the hits
        # come whichever hit the tag follows. The first job has no tag
        "maximum_spider": (["w:65,236+PP,w:300" for _ in range(5)], SETUP.format(level=3, tail=520), "1e,27", "hits", {"char": ("0c", "Spider-Man"), "tags": ["", "on:hit:5:A1", "on:hit#2:5:A1", "on:hit#3:5:A1", "on:hit#4:5:A1"]}),
        "killer_bee": (["w:65,214+PP,w:300" for _ in range(5)], SETUP.format(level=3, tail=520), "1e,27", "hits", {"char": ("24", "Cammy"), "tags": ["", "on:hit:5:A1", "on:hit#2:5:A1", "on:hit#3:5:A1", "on:hit#4:5:A1"]}),
        # Cammy comes in by the tag and starts Killer Bee while Maximum Spider still hits: his hits in her dives' hit stop, and his
        # knocking the opponent down (the third job; in the last one his super is over by then), do not end her chase
        "killer_bee_both": (["w:65,236+PP,w:300" for _ in range(4)], SETUP.format(level=5, tail=520), "24,27", "chase", {"char": ("0c", "Spider-Man"), "tags": [f"on:hit{n}:5:A1,on:hit{n}:{k}:214+PP" for n, k in (("", 32), ("", 40), ("", 56), ("#2", 65))], "least": 2}),
        # one press on each frame from the hyper combo's first to the first ones of its flash, a job each
        "flash_steps": ([f"w:65,{SHOCKWAVE}," + (f"w:{k}," if k else "") + "A1,w:60" for k in range(19)], SETUP.format(level=3, tail=200), "1e,27", "steps", {}),
        # The Gold Tag: one press on each frame around the end of the flash, a job each
        "gold_steps": ([f"w:65,{TEMPEST},w:{k},A1,w:60" for k in range(42, 55)], SETUP.format(level=3, tail=260), "1e,27", "gold_steps", {}),
        "gold_held": (f"w:65,{TEMPEST},w:30,h:5:40:A1,w:100", SETUP.format(level=3, tail=400), "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "stops": [FLASH], "golds": [(0, BAR)]}),
        # the button is down before the hyper combo begins, is let go in its flash and pressed again on the first frame after it
        "gold_again": ("w:65,h:2:2:A1,h:3:2:A1,h:6:1:A1,h:6:20:A1+LK+HK,w:30,A1,w:100", SETUP.format(level=3, tail=400), "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, GOLD_COST], "stops": [FLASH], "golds": [(1, GOLD_COST)]}),
        # P2 (Ryu, in his Shinku Hadoken, which Magneto jumps over) super tags on the first frame after the flash of P1's Tempest,
        # so the second to the seventh frame are P2's tag freeze: a press in the second or third is still gold, one in the others is not
        "gold_freeze_steps": ([f"w:62,8,w:66,236+KK,w:{k},A1,w:60" for k in range(48, 58)], SETUP.format(level=3, tail=260).replace("tail:", "gauge2:3,p2at:5:8:3,p2on:land:0:236+PP,p2at:187:A1:1,tail:"), "1e,27", "gold_steps", {"presses": range(1, 10), "freeze": True}),
        # the mashes have a press in the three frames too; the gauge pays no return to Magneto after the tag
        "gold_mash": (f"w:65,{TEMPEST},w:20,m:5:A1:20,w:100", SETUP.format(level=2, tail=400), "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "stops": [FLASH], "golds": [(0, BAR)], "mash": True}),
        "gold_early_press": (f"w:65,{SHOCKWAVE},w:3,A1,w:100", SETUP.format(level=3, tail=400) + ",on:flashend:0:A1", "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "stops": [FLASH], "golds": [(0, BAR)]}),
        "gold_exact": (f"w:65,{TEMPEST},w:200", SETUP.format(level=2, tail=400) + ",on:flashend:0:A2", "1e,27", "early", {"points": [MAGNETO, KEN], "costs": [BAR, GOLD_COST], "stops": [FLASH], "golds": [(1, GOLD_COST)]}),
        # two extra assists first (36 each), so that the gauge pays the hyper combo and half a bar
        "gold_poor": (POOR + ",w:200", SETUP.format(level=2, tail=1100) + ",on:flashend:0:A1", "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [36, 36, BAR, GOLD_COST], "stops": [FLASH], "golds": [(1, GOLD_COST)]}),
        "gold_poor_late": (POOR + ",w:200", SETUP.format(level=2, tail=1100) + ",on:flashend:2:A1", "1e,27", "early", {"points": [MAGNETO], "costs": [36, 36, BAR], "stops": [FLASH], "golds": []}),
        "gold_poor_held": (POOR + ",w:30,h:5:40:A1,w:100", SETUP.format(level=2, tail=1100), "1e,27", "early", {"points": [MAGNETO], "costs": [36, 36, BAR], "stops": [FLASH], "golds": []}),
        "gold_poor_mash": (POOR + ",w:20,m:5:A1:20,w:100", SETUP.format(level=2, tail=1100), "1e,27", "early", {"points": [MAGNETO], "costs": [36, 36, BAR], "stops": [FLASH], "golds": [], "mash": True}),
        # the press before the flash loses the Gold Tag also when the gauge does not pay the ordinary one
        "gold_poor_early": (POOR.replace(TEMPEST, SHOCKWAVE) + ",w:3,A1,w:100", SETUP.format(level=2, tail=1100) + ",on:flashend:0:A1", "1e,27", "early", {"points": [MAGNETO], "costs": [36, 36, BAR], "stops": [FLASH], "golds": [], "mash": True}),
        "gold_snapback": ("w:65,236+A1,w:200", SETUP.format(level=3, tail=400) + ",on:flashend:0:A2", "1e,27", "early", {"points": [MAGNETO, KEN], "costs": [BAR, BAR], "stops": [FLASH], "golds": [(0, BAR)]}),
        # A delayed hyper combo: Magneto is still leaving in the three frames after Akuma's own flash, so no super tag is
        # possible then; once he has left, one is, and it is an ordinary one
        "gold_delayed": (f"w:65,{TEMPEST},w:300", SETUP.format(level=4, tail=520) + f",on:flashend:0:{SHOCKWAVE},on:flashend#2:0:A1", "1e,27", "early", {"points": [MAGNETO, AKUMA], "costs": [BAR, BAR], "stops": [FLASH, DELAYED_FLASH], "golds": []}),
        "gold_delayed_late": (f"w:65,{TEMPEST},w:300", SETUP.format(level=4, tail=520) + f",on:flashend:0:{SHOCKWAVE},on:flashend#2:30:A1", "1e,27", "early", {"points": [MAGNETO, AKUMA, KEN], "costs": [BAR, BAR, BAR], "stops": [FLASH, DELAYED_FLASH], "golds": [(0, BAR)]}),
        # P2 on the other side of the screen: Ryu throws Shinku Hadoken and presses his first partner's assist button in time
        "gold_p2": ("w:400", "probe,mid,gauge_off,noheal,gauge2:3,p2at:5:8:3,p2on:land:0:236+PP,p2on:flashend:0:A1,seed:1,tail:400", "1e,27", "super_p2", {"golds": [(1, GOLD_COST)]}),
        "counter_tag_p1": ("w:300", "probe,mid,gauge_off,noheal,cs:37:3,set:60:p2.pos_x:-100,p2at:60:HP:3,on:hit1:2:h:4:3:LP+LK,seed:1,tail:260", "1e,27", "counter", {}),
    }
    only = set(args.only.split(",")) if args.only else None
    if args.part:
        only = {"gold_turbo"} if args.part == "turbo" else {name for name in cases if name.startswith("gold_") == (args.part == "gold")}
    # The window stays hidden (MVC2_SHOW_TEST_WINDOW would show it), and 0:minimize only notes it as minimized: its frames are not drawn
    env_base = {**os.environ, "MVC2_FRAMES": "3000", "SDL_WINDOW_ACTIVATE_WHEN_SHOWN": "0", "MVC2_PRESS": "0:minimize",
                "MVC2_DC_DISC": str(disc),
                "MVC2_GRAV_TRACE": "1", "MVC2_MEASURE_WATCH": WATCH}
    started = monotonic()
    lines = ["## Results", ""]
    failed = not_run = False
    results = {}
    try:
        cases = {name: case for name, case in cases.items() if not only or name in only}
        # the run that plays each case: one for each pair of partners, and one of its own for the case that is drawn
        run_of = {name: name if args.shot_token and name == args.shot_case else "partners_" + case[2].replace(",", "_") for name, case in cases.items()}
        runs = {}
        for name, (inputs, setup, partners, kind, expect) in cases.items():
            run = run_of[name]
            if run not in runs:
                env = {**env_base, "MVC2_MEASURE_P1_PARTNERS": partners}
                played = {one: jobs_of(one, cases[one][0], cases[one][1], cases[one][4]) for one in cases if run_of[one] == run}
                if run == name:
                    env["MVC2_SHOT"] = args.shots or ""
                    own = played[name][1]
                    own[list(own)[-1]] += "," + args.shot_token
                runs[run] = play(home, out, env, run, played)
            traces, logs, faults = runs[run]
            own = jobs_of(name, inputs, setup, expect)[1]
            jobs = {one: traces[one] for one in own if one in traces}
            rows = ([{}] + list(jobs.values()))[-1]
            log = read_log("\n".join(line for one in own for line in logs.get(one, [])))
            results[name] = (rows, log)
            problems = faults[name]
            if problems:
                failed = True
                lines.append(f"- {name} failed. Problems: {problems}.")
                continue
            note = ""
            if kind == "counter":
                fire = [int(f["f"]) for n, f in log if n == "CTAG" and f["what"] == "fire"]
                freeze = [(int(f["f"]), f["invert"]) for n, f in log if n == "TAGFREEZE"]
                control = [int(f["f"]) for n, f in log if n == "TAGCTRL" and f.get("super") == "0"]
                portrait = [f for n, f in log if n == "TAGPORTRAIT"]
                problems += [] if len(fire) == 1 else [f"counter tag fired {len(fire)} times"]
                problems += [] if len(freeze) == COUNTER_TAG_FREEZE and all(i == "1" for _, i in freeze) else [f"freeze {freeze}"]
                problems += [] if fire and control and control[0] - fire[0] == COUNTER_TAG_TOTAL else [f"control {control} after {fire}"]
                problems += [] if len(portrait) == 1 and portrait[0].get("frames") == str(COUNTER_TAG_FREEZE) else [f"portrait {portrait}"]
                problems += [] if name != "counter_tag_p1" or len(portrait) != 1 or int(portrait[0]["ch"]) == int(partners.split(",")[0], 16) else [f"portrait of {portrait[0]['ch']}, not {partners.split(',')[0]}"]
                note = f"fired {fire}, freeze {len(freeze)} frames inverted, control {control[0] - fire[0] if fire and control else None} after, portraits {len(portrait)}."
            elif kind == "super_p2":
                fire = [f for n, f in log if n == "CTAG" and f["what"] == "super"]
                freeze = [f for n, f in log if n == "TAGFREEZE"]
                control = [int(f["f"]) for n, f in log if n == "TAGCTRL" and f.get("super") == "2"]   # super is the old point's work + 1
                portrait = [f for n, f in log if n == "TAGPORTRAIT"]
                problems += [] if len(fire) == 1 and fire[0]["wn"] == "1" else [f"super tags {fire}"]
                problems += [] if len(freeze) == SUPER_TAG_FREEZE and all(f["invert"] == "0" for f in freeze) else [f"freeze {len(freeze)}"]
                wait = control[0] - int(fire[0]["f"]) if fire and control else None
                problems += [] if wait == SUPER_TAG_FREEZE + SUPER_TAG_RUN else [f"control {control} after {fire}"]
                problems += [] if len(portrait) == 1 and portrait[0].get("frames") == str(SUPER_TAG_FREEZE) and int(portrait[0]["wn"]) % 2 == 1 else [f"portrait {portrait}"]
                problems += [] if golds_of(log) == expect.get("golds", [(0, BAR)]) else [f"super tags (gold, cost) {golds_of(log)}"]
                note = f"P2's super tag {golds_of(log)} (gold, cost) fired {len(fire)} time, freeze {len(freeze)} frames not inverted, control {wait} after, portraits {len(portrait)} on P2's works."
            elif kind == "early":
                points, costs, stops, stuck = points_of(rows), costs_of(rows), stops_of(rows), stuck_of(rows)
                problems += [] if points == expect["points"] else [f"points {points}"]
                problems += [] if costs == expect["costs"] else [f"costs {costs}"]
                problems += [] if stops == expect["stops"] else [f"fight stopped {stops}"]
                problems += [] if stuck <= expect.get("stuck", 0) else [f"a partner carried the stop flag for {stuck} ticks"]
                problems += [] if not expect.get("partner_flash") or stuck == FLASH else [f"the old point's flash stopped the fight for {stuck} ticks"]
                golds = golds_of(log)
                problems += [] if golds == expect.get("golds", golds) else [f"super tags (gold, cost) {golds}"]
                if expect.get("mash"):
                    problems += [] if {press - flash_end(rows) for press in presses_of(rows)} & set(range(1, GOLD_FRAMES + 1)) else ["no press in the three frames"]
                if expect.get("at_once"):
                    change = next((t for t in sorted(rows) if rows[t]["P1.ch"] != expect["points"][0]), None)
                    press = max((t for t in presses_of(rows) if change is not None and t <= change), default=None)
                    problems += [] if press is not None and change - press <= 1 else [f"pressed {presses_of(rows)}, changed at {change}"]
                    points = points + [f"changed {change - press} ticks after the press"] if press is not None else points
                if expect.get("hit"):
                    hit = next((t for t in sorted(rows) if rows[t]["p1.routine_1"] == "3"), 0)
                    held = [t for t in presses_of(rows) if t < hit and rows[t]["p1.act_st"] == str(ACT_SUPER)]
                    problems += [] if held else [f"hit at {hit}, presses {presses_of(rows)}"]
                    points = points + [f"hit {hit - held[0]} ticks after the press"] if held else points
                note = f"points {points}, gauge costs {costs}, the fight stopped for {stops} ticks, a partner's stop flag {stuck} ticks" + (f", super tags (gold, cost) {golds}." if "golds" in expect else ".")
            elif kind == "chase":
                # the new point's own hits in its hyper combo, by its combo count, which starts from the side's at the tag
                own = []
                for one in jobs.values():
                    ticks = [t for t in sorted(one) if t - 1 in one and one[t]["P1.ch"] == one[t - 1]["P1.ch"] != expect["char"][0] and one[t]["p1.act_st"] == str(ACT_SUPER)]
                    own.append(sum(int(one[t]["p1.combo_cnt"]) > int(one[t - 1]["p1.combo_cnt"]) for t in ticks))
                problems += [] if len(own) == len(expect["tags"]) and min(own) >= expect["least"] else [f"own hits {own}, at least {expect['least']} wanted"]
                note = f"the new point's own hits in its hyper combo beside the old point's: {own}."
            elif kind == "hits":
                hits = [max(int(row["p2.combo_dm_cnt"]) for row in one.values()) for one in jobs.values()]
                points = [points_of(one) for one in jobs.values()]
                char = expect["char"][0]
                problems += [] if points == [[char] + ([AKUMA] if tag else []) for tag in expect["tags"]] else [f"points {points}"]
                problems += [] if hits and hits[0] > 1 and set(hits) == {hits[0]} else [f"hits {hits}"]
                note = f"hits of the combo without a tag and with one after each of its hits: {hits}."
            elif kind == "steps":
                seen = []
                for one in jobs.values():
                    start = next((t for t in sorted(one) if one[t]["p1.act_st"] == str(ACT_SUPER)), 0)
                    flash = next((t for t in sorted(one) if any(int(one[t][f"{w}.hyper_stop_flag"]) for w in ("p1", "p1a", "p1b"))), None)
                    press = next((t for t in presses_of(one) if t > start), 0)
                    seen.append(press - flash if flash else None)
                    facts = (points_of(one), costs_of(one), stops_of(one), stuck_of(one))
                    problems += [] if facts == ([MAGNETO, AKUMA], [BAR, BAR], [FLASH], 0) else [f"press {press - start} after the start ({f'{press - flash} from the flash' if flash else 'no flash'}): points {facts[0]}, costs {facts[1]}, stops {facts[2]}, stuck {facts[3]}"]
                problems += [] if None in seen or {-1, 0, 1} <= set(seen) else [f"presses {seen} from the flash"]
                note = f"{len(jobs)} presses at {seen} ticks from the flash's first."
            elif kind == "gold_steps":
                golds, seen = golds_of(log, 0), {}
                fires, others = ([int(f["f"]) for f in tags_of(log, side)] for side in (0, 1))
                problems += [] if len(others) == (len(jobs) if expect.get("freeze") else 0) else [f"{len(others)} super tags of P2's"]
                for number, one in enumerate(jobs.values()):
                    end = flash_end(one)
                    press = max(presses_of(one), default=0) - end
                    seen[press] = gold = golds[number] if number < len(golds) else None
                    want = (1, GOLD_COST) if 1 <= press <= GOLD_FRAMES else (0, BAR)
                    facts = (points_of(one), costs_of(one), stops_of(one))
                    problems += [] if gold == want and facts == ([MAGNETO, AKUMA], [BAR, want[1]], [FLASH]) else [f"press {press} from the flash's last frame: (gold, cost) {gold}, points {facts[0]}, costs {facts[1]}, stops {facts[2]}"]
                    if expect.get("freeze") and not problems:
                        # P2's tag comes on the frame after the flash, and a press in its freeze is carried out on the frame after that
                        late, wait = fires[number] - others[number], 0 if press == 1 else max(press - 1, SUPER_TAG_FREEZE + 1)
                        problems += [] if late == wait else [f"press {press}: P1's tag comes {late} frames after P2's, not {wait}"]
                problems += [] if len(golds) == len(jobs) and set(expect.get("presses", range(-2, 5))) <= set(seen) else [f"{len(golds)} super tags, presses {sorted(seen)}"]
                note = "press, from the flash's last frame (0): cost and colour. " + ", ".join(f"{k:+d}: {v and v[1]} {'gold' if v and v[0] else 'blue'}" for k, v in sorted(seen.items())) + "."
            elif kind == "dat":
                points, costs = points_of(rows), costs_of(rows)
                problems += [] if points == expect["points"] else [f"points {points}"]
                problems += [] if "costs" not in expect or costs == expect["costs"] else [f"costs {costs}"]
                note = f"points {points}, gauge costs {costs}."
            else:
                points, costs = points_of(rows), costs_of(rows)
                swap, fire, freeze, control = super_tag_facts(rows, log)
                problems += [] if all(gold == (0, BAR) for gold in golds_of(log)) else [f"super tags (gold, cost) {golds_of(log)}"]
                problems += [] if points == expect["points"] else [f"points {points}"]
                problems += [] if costs == expect["costs"] else [f"costs {costs}"]
                if "end_gauge" in expect:
                    end = int(rows[max(rows)]["P2.g1"])
                    problems += [] if end == expect["end_gauge"] else [f"gauge at the end {end}"]
                if kind == "none":
                    problems += [] if not freeze else [f"freeze {len(freeze)}"]
                    note = f"points {points}, gauge costs {costs}, no freeze."
                else:
                    ticks = sorted(rows)
                    problems += [] if len(freeze) == SUPER_TAG_FREEZE and all(f["invert"] == "0" for f in freeze) else [f"freeze {len(freeze)}"]
                    wait = int(control[0]["f"]) - int(fire[0]["f"]) if fire and control else None
                    # a jump can take two player moves in one frame (move_again_flag), so the lock ends a frame early
                    if kind == "hit":
                        # a hit ends the lock early: the log line says the fighter was in damage (r1 3) with frames to go
                        problems += [] if wait is not None and wait < SUPER_TAG_FREEZE + SUPER_TAG_RUN and control[0]["r1"] == "3" else [f"control {control} after {fire}"]
                    else:
                        problems += [] if len(fire) == 1 and wait is not None and SUPER_TAG_FREEZE + SUPER_TAG_RUN - (1 if kind == "jump" else 0) <= wait <= SUPER_TAG_FREEZE + SUPER_TAG_RUN else [f"control {control} after {fire}"]
                    portrait = [f for n, f in log if n == "TAGPORTRAIT"]
                    problems += [] if len(portrait) == 1 and portrait[0].get("frames") == str(SUPER_TAG_FREEZE) else [f"portrait {portrait}"]
                    # the portrait is the incoming fighter's own: the partner that became the point
                    problems += [] if len(portrait) != 1 or len(points) < 2 or int(portrait[0]["ch"]) == int(points[1], 16) else [f"portrait of {portrait[0]['ch']}, not {points[1]}"]
                    # the partner is the point from the swap: in N_CHANGE until the control, hittable, then standing
                    run = [t for t in ticks if swap is not None and swap <= t < swap + SUPER_TAG_FREEZE + SUPER_TAG_RUN]
                    problems += [] if kind in ("jump", "hit") or all(rows[t]["p1.act_st"] == str(ACT_CHANGE) for t in run) else ["not running the whole time"]
                    problems += [] if kind == "hit" or all(rows[t]["p1.dm_flag"] == "-128" for t in run[SUPER_TAG_FREEZE:]) else ["not hittable"]
                    after_run = swap + SUPER_TAG_FREEZE + SUPER_TAG_RUN if swap is not None else None
                    if kind == "locked":
                        problems += [] if all(rows[t]["p1.act_st"] != str(ACT_NML_ATCK) for t in run) else ["attacked while locked"]
                    if kind == "hit":
                        hurt = [t for t in run if rows[t]["p1.routine_1"] == "3" and int(rows[t]["p1.vital_new"]) < 200]
                        problems += [] if hurt else ["not hit during the run"]
                    if kind == "jump":
                        problems += [] if any(rows[t]["p1.act_st"] in ("2", "3") for t in run) else ["no jump during the run"]
                    x = [float(rows[t]["P1.x"]) for t in run[SUPER_TAG_FREEZE:]]
                    ran = abs(x[-1] - x[0]) if x else 0.0
                    problems += [] if kind in ("jump", "hit") or ran > 100 else [f"ran only {ran:.1f}"]
                    if expect.get("walk") and after_run is not None:
                        walked = abs(float(rows[ticks[-1]]["P1.x"]) - float(rows[after_run]["P1.x"]))
                        problems += [] if walked > 20 else [f"stuck after the control ({walked:.1f})"]
                    # the old point finishes its hyper combo and leaves
                    slot = "p1a" if rows[ticks[-1]]["P1.ch"] == partners.split(",")[0] else "p1b"
                    magneto = [t for t in ticks if swap is not None and t >= swap]
                    finish = next((t for t in magneto if rows[t][f"{slot}.act_st"] != str(ACT_SUPER)), None)
                    left = next((t for t in magneto if rows[t][f"{slot}.be_flag"] == "0"), None)
                    still = rows[swap][f"{slot}.team_type"] if swap is not None else None
                    problems += [] if kind == "hit" or still == "8" and finish and left and left - finish >= 120 else [f"old point team_type {still}, finished at {finish}, left at {left}"]
                    note = (f"points {points}, gauge costs {costs}, freeze {len(freeze)} frames not inverted, control "
                            f"{wait} frames after the tag, ran {ran:.1f} dots, hyper combo {hyper_ticks(rows, slot)} ticks, "
                            f"old point's hyper ends at tick {finish}, it leaves at tick {left}.")
            failed |= bool(problems)
            lines.append(f"- {name} {'failed' if problems else 'passed'}. {note}" + (f" Problems: {problems}." if problems else ""))
        # The Gold Tag at turbo speed: the window is three displayed frames wherever turbo's extra steps fall
        if not only or "gold_turbo" in only:
            waits, problems = range(37, 43), []
            seen = turbo_golds(home, out, env_base, waits)
            if seen is None:
                problems.append("the trials did not make one super tag each")
            for shift, golds in (seen or {}).items():
                first = golds.index(1) if 1 in golds else 0
                problems += [] if first and first + GOLD_FRAMES < len(golds) and golds == [int(first <= i < first + GOLD_FRAMES) for i in range(len(golds))] else [f"shift {shift}: {golds}"]
            failed |= bool(problems)
            lines.append(f"- gold_turbo {'failed' if problems else 'passed'}. Training fight at turbo speed, gold (1) or not (0) for a press {waits[0]} to {waits[-1]} frames "
                         f"after the hyper combo's buttons, by the hyper combo's place among turbo's steps: {seen}." + (f" Problems: {problems}." if problems else ""))
        if not only or {"after_flash", "no_tag"} <= only:
            a, b = hyper_ticks(results["after_flash"][0], "p1a"), hyper_ticks(results["no_tag"][0], None)
            same = a - b == SUPER_TAG_FREEZE
            failed |= not same
            lines.append(f"- hyper_finishes {'passed' if same else 'failed'}. The hyper combo runs {a} ticks with the super tag and {b} without it: "
                         f"the difference is the freeze ({SUPER_TAG_FREEZE}).")
    except (OSError, subprocess.SubprocessError, KeyError, ValueError, IndexError) as error:
        failed, not_run = True, not failed and args.game is not None and isinstance(error, (OSError, subprocess.TimeoutExpired))
        lines.append(f"- Game or trace failed with {type(error).__name__}: {error}.")
        print(error)
    finally:
        lines.extend(["", "## Run metadata", "", f"- UTC {datetime.now(timezone.utc).isoformat()}",
                      f"- Duration {monotonic() - started:.2f} s", f"- Patch {patch.name}"])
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
