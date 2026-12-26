# test_netplay

Paths in this page are relative to `tools/c`.

- They are the registered tests `netplay-e2e`, `netplay-match` and `netplay-gekko` ([TESTING](../../../../docs/TESTING.md)).
  `--game DIR`, before the names of scenarios, takes the game from a run folder that `mvc2_test` prepared; exit code 2 then says that a game could not be started or did not end in time, or that the server is missing, which is no verdict.
  Everything stays on 127.0.0.1: a game that `mvc2_test` starts (`MVC2_TEST_RUN`) listens there only, so the firewall never asks about it.
  In a worktree that lies elsewhere the server is the one beside the main checkout.
- The programs `test_netplay_e2e` and `test_netplay_match [match|ahead|spoof|openfail|kill|desync ...]` are the two netplay tests.
  They start the game (and the first also `netplay-server.exe`), so they are not part of `tools_c_tests`.
  `--dump DIR` starts nothing and writes the synthetic replay, `without_played_at` of it and the forged packets, one file each.
  Each was run once for real on 2026-11-26: `test_netplay_match` passed its six scenarios (exit 0, 1278 s) and `test_netplay_e2e` its six steps (exit 0, 45 s).
  Both drive GGPO.
  `test_netplay_gekko [--game DIR] [--report FILE] [rollback|delay|lag|desync|stress|layouts|trace|patch|patch_old|patch_mix|play_mix ...]` (all by default) is the third:
  it tests the game's own GekkoNet session (`ports/port/net/net_play.c`) with two copies of `mvc2dc.exe --host PORT` and `--join 127.0.0.1:PORT` (one process with `MVC2_NET_STRESS=8` for `stress`), a test run with its own `MVC2_CONFIG` folder and `MVC2_NET_LOG` file for each side,
  a fixed `MVC2_CLOCK` and a press list that reaches a fight.
  Only `stress` draws its frames: the frames it runs again are not drawn, so it finds a drawing that changes the state; the others start with `1:minimize`.
  The scenarios are `rollback`, `delay` (`MVC2_NET_MODE=delay`), `lag` (`MVC2_NET_LAG=40,15,5`), `desync` (`MVC2_NET_TEST_DESYNC` on side 2: both sessions must find the difference and end), `stress`,
  `layouts` (side 1 with `MVC2_SELECT_LAYOUT=2` and side 2 with `3`: each cursor moves over the select by its own player's screen, and both sides hold the same two layouts),
  `trace` (side 1 alone with `MVC2_GUARD_TRACE=1` and `MVC2_HOP_TRACE=1`: the two sides still agree, as the trace variables are not in the state list),
  `patch` (both sides started with `--patch <the default patch>`, whose DLL is linked from the same `dc.o` as the executable and so shares its state names),
  `patch_old` (both sides on another patch of `ports/build-dist/patches`: each refuses before it connects, in words that name the patch, and no session starts; not with `--game`, as a run folder has the build's patch alone),
  `patch_mix` (the host on the default patch's DLL, the joiner on the executable's own program: the hello carries where the program runs from, so the host refuses it) and `play_mix` (the host with `MVC2_PDS_TEST=1`, one of the 14 switches that change play, the joiner without:
  the hello carries a hash of them, so the host refuses it, and is stopped then instead of waiting a minute for another joiner, which `patch_mix` still does);
  each session scenario checks the two `mvc2.log` files (session opened and started, the two sides' data agree, the state list read, no `frame N differs`, `0 desyncs`, an end line, no `can't be kept`, no time-out) and that the two checksum logs agree on every frame both have.
  It ends by writing a report in two sections, Results (each scenario and check, PASS or FAIL, the same on every run) and Run metadata (times, ports, frame, rollback and checksum counts, the build),
  to `FILE` or `report.txt` in its scratch folder (the last line printed says where; `NETGEKKO_KEEP` keeps the logs and `NETGEKKO_FRAMES` sets `MVC2_FRAMES`).
  It exits 1 when a check failed.
  A scenario takes about 10 s, `lag` 30 s, one whose host sits out its minute 65 s, and `stress`, which draws, one to two minutes.
  First run, 2026-12-16 (v0.6.83.3.8, the default press list, 4600 frames): `delay` (twice) and `desync` pass;
  `rollback` (twice), `lag` and `stress` fail on `frame N differs` at 3803 to 3808, just after the press list's `b1` of frame 3800 (defect A7: `PLAYER_WORK` was 0x5a8 bytes, so the state list compared the wrong bytes).
  On v0.6.84.5.2, with B9 (`PLAYER_WORK` is 0x5a4 again), `rollback`, `lag` and `stress` pass.
