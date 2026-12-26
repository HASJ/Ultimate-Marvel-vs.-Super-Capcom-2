# Spider-Man (0c)

[3 items kept, 17 dropped as ordinary move properties, rules, tables, system items or other characters' items. Sources: see ../sources.md]

His code is `src/s_pl0c.c`, with the Web Ball in `src/shl0c_00.c` and `src/shl0c_01.c`, and the swing's chain in `src/pls0c_04.c`. The file has no `BUILD_DATE` block, so the arcade and Dreamcast builds are the same for him. The mod has no balance file for him. `docs/balance/system.md` names Web Throw once (the wall splat when a throw lets go, `pl_wall_splat_on_catch_release`); nothing in it touches the items below.

Dropped (17): rules the code writes on purpose (a second Web Ball in the same combo lets go at once, `WEB_HIT` in `shl0c_00.c:173-176` and `:208`; one Web Ball per super jump, `jump_com_cnt` in `webball_init`; Web Swing four times in a super jump, `swing_cnt = 3` in `swing_ck`, `s_pl0c.c:201`); the Web Ball being mashable (`hold_renda_ck`, `shl0c_00.c:249`); Crawler Assault hitting a downed opponent; the wall bounce and the pop-up kicks; 5HK launching a juggled opponent; Maximum Spider doing a point less in one DHC (damage rounding); the "Iceman beam cannot be blocked" trick (an ordinary assist cross-up); Iceman being "partly invincible" (his page); Joo's tables, the "Maximum (corner)" table and pattern 1093; the Web Ball test results against a Zangief assist; the online remark; pattern 78 (the cell reads a Hiryu combo, not a Spider-Man one); the delayed-hyper repeat and the taunt repeat (system items and win poses); the Captain Commando loop on the CPU Spider-Man (his page).

## Glitches

### 0c-G1 Timelock: Cable's grenade on a Spider-Man (Web Ball) assist freezes the opponent
- What happens: the opponent's main character, and the assist, stay frozen in a hit pose until another hit lands.
- How: Cable close to the opponent; the opponent calls the Alpha Spider-Man assist; "immediately" (FAQ) or about a quarter second later (fan page) Cable throws the LK grenade. The Thanos capture assist does the same. In the runs the grenade held only a fighter in hit stun and it bursts above the target, so the victim was a jumping fighter (Ryu; a Hulk takes it with no reaction and is not held), and the assist was called 35 to 75 frames before the grenade caught him.
- Sources: FAQ (Will Moose 2001, "Timelock Glitch"); warganic fan page, glitch 13 (KDX); the official-list summary; Joo's system sheet ("Web Ball: being hit by two at once freezes the opponent; famously with Electrap from an assist").
- Versions in the sources: DC and arcade (fan page and list); not stated in the others.
- Cause: the whole entry, with the cause and the fix idea, is on Cable's page, `17-cable.md`, item 17-G1. Spider-Man's half: the Web Ball catch writes the victim's pointers through `pl_ef_catch_set( ew, em )` and sets `em->catch_type = 6` (`shl0c_00_fly`, `src/shl0c_00.c`), which overwrites Cable's `catch_w`, the field the grenade read. Confidence: medium (see 17-G1).
- In our build: it was, shown in round 3 (fixed with 17-G1, F9): the Web Ball hits Cable inside the grenade's hold, Cable is let go after his own hold, and the opponent stays caught (`routine_1` 2, `catch_type` 6) for the rest of the 520-frame pass; without the assist the grenade lets him go after 60 frames.
- The mod today: see 17-G1.
- Fix idea: the one on 17-G1. It lives in Cable's `shl17_01.c`.
- Recommendation: **fix**: see 17-G1.

### 0c-G2 Web Swing freezes if its chain never shows
- What happens: Joo: "if it stops before the last motion, it freezes." (「技の最後のモーションを取るまでに止まると、固まる。」) His index lists "Spider-Man Spider Swing freeze".
- How: no recipe in the sources.
- Sources: Joo's system sheet, section K item 25 and the list of oddities.
- Versions in the sources: not stated.
- Cause: found as a candidate (confidence low). `swing_shot` (`src/s_pl0c.c:1647-1663`) starts the chain with `pls0c_04_set( pl_w, no, 0 )` and goes on to `swing_pull` whatever that call returns. The call makes nothing when the free work slots are fewer than the link count (`work_rest_cnt <= no`, `src/pls0c_04.c:41`), and the chain shell frees itself if Spider-Man's `routine_1`, `act_st` or `char_no.b.grp` is not the swing's (`pls0c_04.c:97-101`). The only thing that ends `swing_pull` is `lw->swing_st` becoming nonzero (`s_pl0c.c:1670`), and only the shell sets it (`pls0c_04.c:197`). With no shell, nothing does: `swing_pull` has no timer, and Spider-Man stays in it, hanging from nothing. Joo's "stops before the last motion" fits a chain that is cut off before its last link is shown.
- In our build: yes, shown in round 3: a light Web Swing started with 8 or fewer free works freezes him in the swing pose high above the stage for the rest of the pass (400 frames); with 10 or more it swings and lands. It needs a full work list (many shells on screen), which the mod makes more likely than the original with its extra effects. The test is inside `pls0c_04_set`, so no `WORKFAIL` line is logged.
- The mod today: nothing.
- Fix idea: in `swing_shot`, when `pls0c_04_set` returns 0, send him to `swing_swing`'s end (or the land state) instead of `swing_pull`; or give `swing_pull` a frame limit.
- Recommendation: **decide**: needs a test run (fill the work list, then Web Swing) to show it; the fix is small and safe.

### 0c-G3 Turn-around bug: the main's facing flips at fixed intervals after a chain hit and a Spider-Man swing
- What happens: Joo: the main's facing changes every fixed number of frames. His method: hit a support with Ruby Heart's chain, then make Spider-Man (main) go underground with the Web Swing. He says the Cyclops K-throw plus chain bug is better.
- How: as above; no inputs given.
- Sources: Joo's system sheet 2 (support and cross bugs), item 14; his support-glitch sheet and index item 9 (「振り向きバグ」, the turn-around bug).
- Versions in the sources: not stated.
- Cause: not found. The swing writes his position from the chain's end each frame while `swing_st == 1` (`src/pls0c_04.c:306-309`) with no ground clamp until `sp_swing_end` (`s_pl0c.c:1713`), and `swing_again` flips `pl_dir` and `disp_dir` (`s_pl0c.c:1742-1755`); `swing_again` was shown to run in round 5 (a flip once per press of the swing command in the air after a super jump, up to three, not at a fixed interval); the underground write only when forced. Guess only (confidence not found).
- In our build: not reproduced (rounds 2 to 5, 6 round-5 attempts): there is no flip at fixed intervals. A Web Swing turns him once (`pl_dir` 1 to 0 as he passes the opponent); started from a super jump, the swing command pressed again in the air starts a swing the other way (`swing_again`, `src/s_pl0c.c:1742`; `swing_ck` gives `swing_cnt` 3 only after a super jump, `:190-203`), so `pl_dir` flips once per press, up to three times, 42 ticks apart for presses 34 apart (the swing's own length): the designed repeat, driven by the presses. It did not change after a Ruby assist hit a forced support, and he never went under the floor (`pos_y` minimum 0; a forced underground re-lands every 17 ticks without turning). The step that cannot be built is the chain hit on the support: Ruby's chain never hit a support (13-G3) and the support itself cannot be made (2d-G1).
- The mod today: nothing.
- Fix idea: none until a run shows what flips the facing.
- Recommendation: **decide**: needs a test run (Ruby chain on a support, then Spider-Man's Web Swing; log `pl_dir` and `pos.y` each frame).

## Unblockables and guard breaks

None documented.

## Infinites and loops

None documented. No source lists a combo infinite for him: the SuperCombo wiki page, the 7397 and 8167 guides, Joo's 47 loops and the FAQ have none. Joo's pattern 78 names him in the index, but the cell in his column reads a Hiryu combo.

## Quirks

None documented.

## Port-only

None documented.
