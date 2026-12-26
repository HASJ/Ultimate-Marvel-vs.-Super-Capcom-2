# The self-checks

Paths in this page are written as in `ports/README.md`: `port/` is under `ports/`; `src/`, `tools/` and `docs/` are under the repository root.

Start a check with `mvc2_test run game-checks/<flag without its dashes>`, for example `mvc2_test run game-checks/text-check` ([docs/TESTING.md](../../docs/TESTING.md)): it is hidden, and its result is kept until something it depends on changes.
Started by hand (without `MVC2_TEST_RUN`, which `mvc2_test` sets) a check only prints the command to use and exits 2; `--versus-rec-check` alone still starts, as the trainers start their workers with it.

The self-checks are flags of `mvc2dc.exe`, and each is a row of `port/sdl/check_flags.h`, which also says which flags make a run a
test run and which words after a flag are its own (a `--` flag that has no row is logged as unknown). A check runs once the game has
started and ends the program with its exit code. Every check and `--headless` (or `MVC2_HEADLESS`, which `0`, `off`, `no` or `false` leave off; it used to be on whenever it was set) is a test run: a hidden window on
the soft renderer, no audio or gamepad, no focus, and `mvc2.cfg`'s window settings left alone. `MVC2_FRAMES` is another thing: it also
leaves the player's unlocks and memory card alone and lets `MVC2_CLOCK` act. Tests keep setting
`MVC2_FRAMES` (`.agent/rules/headless-test.md`): the table is a second safety. `mvc2dc.exe --check-list=FILE` writes the list below and exits (a
byte-for-byte copy of it: `sed -n '/^<!-- check-flags: begin/,/^<!-- check-flags: end/{//!p}' docs/self-checks.md | cmp - FILE`):

<!-- check-flags: begin -->
- `--savestate-check` (or the variable `MVC2_SAVESTATE_TEST`): the save state's round trip: save, run on, load, run again, and the two must agree
- `--patch-check`: the patch DLL loader's self-test
- `--training-check`: training mode's self-test
- `--dummy-check`: the scripted dummy's self-test
- `--measure-movelist`: the movelist measuring run: `--measure-movelist JOBS OUT`, or `--measure-movelist=JOBS --measure-out=OUT`
- `--vs-names-check`: the versus names' self-test
- `--versus-rec-check`: the versus recording's self-test
- `--netplay-match-check`: the netplay match loop's self-test
- `--replay-chapter-check`: the replay chapters' self-test
- `--text-check`: the menu text's self-test (case, shaping, the text field)
- `--display-check`: the training displays' self-test (hitboxes, meter, input display, readouts, the replay overlay)
- `--movelist-check`: the training movelist's self-test
- `--replay-store-check`: the replay folders' self-test
- `--replay-sets-check`: the replay sets' self-test
- `--input-check`: the input and controls screen's self-test
- `--replay-verify`: `--replay-verify FILE` plays a replay and checks its hashes
- `--takeover-test`: `--takeover-test FILE` takes over a replay's side part of the way and checks it
- `--ui-smoke-test`: the netplay screens' smoke test
- `--headless` (or the variable `MVC2_HEADLESS`): a test run with no check: the window hidden
- `--synctest` (or the variable `MVC2_SYNCTEST`): a GGPO synctest session of 1500 frames (`--synctest N`, with `MVC2_FRAMES` not set)
<!-- check-flags: end -->

`--savestate-check` (`savestate_run_self_test`, `port/sys/savestate.c`) goes through 1800 scripted frames of a versus fight in windows
of 8. It hashes the whole state before the save, after it, after the 8th frame, after the load, and after the 8th frame of the second run.
Every eighth window, the first one included, has all its frames hashed in both runs: only there is a difference seen that is gone again by the 8th frame.
When the two runs end differently, `SAVESTATE_TEST FAIL [resim, the window's last frame]` names the window (`f=`) and the regions; the
window is then repeated, from the snapshot of the window before it, with a hash per frame, and `SAVESTATE_TEST FAIL [resim]` names
the first frame that differs (`f=` plus `k=`) and its regions. When the difference does not come back, the log says so and the window
and the regions are all it names.

When the first match's file of `--netplay-match-check` does not play back, the check runs the replay and the series again to the first
check that failed (`log_difference`, `port/net/net_match_check.c`) and logs the words of the game's state they differ in as
`STATE_DIFF[netmatch]` lines. None there means that the series, run a second time in the same process, agrees with its replay.

`--display-check` plays its recorded match until the training displays have ticked for 30 frames of the fight and the frame meter
has recorded one: the meter holds while everyone is idle (`fm_step`, `port/training/frame_meter.c`), so the first frames may leave it empty.

With `MVC2_PUNISH_TRACE=1`, `--training-check` logs the hit and the front word as well as the result of
`check_excalibur` (`port/training/training_check.c`). Strider whiffs air LP Excalibur twice. The first pass checks
recovery through the fall and landing. In the second, Ryu walks under him and jabs him during the fall. Look for
`kind=punish` with `anim=1535`, then `PUNISH word side=1 kind=15` in `mvc2.log`.
