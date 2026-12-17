# Rogue (0a)

[10 items kept, 17 dropped as ordinary move properties, tables or false claims. Sources: see ../sources.md]

Her code is `src/s_pl0a.c`, with the drain's effects in `src/shl0a_00.c` and `src/pls0a_*.c`. No `BUILD_DATE` block exists in the file, so the arcade and Dreamcast builds are the same. The mod's file for her (`docs/balance/marvel/rogue.md`) lists one planned change (a new super that picks the buff); nothing in it touches what is below.

## Glitches

### 0a-G1 Rogue teleport: s.MK after d.LP, d.MP puts her on the opponent's far side
- What happens: close to the opponent, d.LP, d.MP, then standing MK; each press of MK puts her on the other side of the opponent. The FAQ: "This is very useful in a real match in case anyone was wondering."
- How: the FAQ: "Do Rouges kiss move. Get near opponent Down+LP, Down+MP s.MK." (the "kiss" is Power Drain). A fan page (oocities warganic, web-community glitch 3): with Speed Up active, close range, `d+LP, d+MP, s.MK`. SRK (Dj_Clayface 2004-03-16, Dreamcast): "Get speed up (Power drain qcb+k). Then do c.lp, c.lp, s.mk." and white_shadow: "You don't need Speed Up to do it either on certain characters".
- Sources: FAQ (Will Moose 2001, "Rouge Teleport Glitch"); warganic fan page; SRK thread 4922; `code-slate.md` section "Rogue teleport"; Joo dummy sheet 7 ("Rogue d.MP MK cross-up works on almost nobody"), which may be the same moves.
- Versions in the sources: DC and arcade (fan page); the SRK report says Dreamcast.
- Cause: found for the crossing, a candidate for the drain's part. s.MK is move 3 of `nml_atck` (`src/s_pl0a.c:417-430`): `nml_move_step_mk` adds 32 dots to `pos.x` on the animation's mark, with no check against the opponent (`s_pl0a.c:656-666`). c.MP is a slide of 16 dots a frame (`nml_move_slide`, `s_pl0a.c:613-637`), so d.LP, d.MP leaves her next to or inside him. The body push `pl_push` (`src/pl_sub.c:591`) then puts her on the side her centre is on, so a step past his centre ends on his far side; `pl_dir_set` turns her to him again and the next s.MK crosses again (`code-slate.md`). Candidate for the drain: Speed Up runs the normal's move twice every frame (`act_nml_atck`, `src/pl_main.c:1413`), so the c.MP slide is twice as long (32 dots a frame), which carries her through a narrow body before the push is worked out. That would explain "needed on some characters, not on others". Round 4's trace fits the slide better than the step: her x went 0, 50, 167, 192 over four ticks (35 to 38), far more than one 32-dot step, but the trace has no split per move, so the move that carries her was not isolated. Confidence: medium for the crossing, low for the speed part.
- In our build: yes, shown in round 4 with Speed Up (`cs:3:3`): Rogue and Ryu in mid-screen, 90 apart, d.LP, d.MP, then three s.MK; she passes his centre inside one tick and ends on his far side facing him, the following MKs hitting from there. The same string without Speed Up never crosses (she walks into him), and against the wall she stops 26.7 from his centre. Speed Up was needed in every run; whether another character needs none (white_shadow's claim) was not tried.
- The mod today: nothing. The mod's reverse beat lets d.LP, d.MP, s.MK chain as before.
- Fix idea: in `nml_move_step_mk` (and `nml_move_step`) stop the step at the opponent's push-box edge instead of adding 32 dots blindly; or skip the double run of a slide under Speed Up. It changes her s.MK range only against close opponents.
- Recommendation: **decide**: it is a documented technique ("very useful"), not a harm; the user chooses to keep it or to stop the step at the opponent.

### 0a-G2 Good Night Sugar (and any hyper that grabs a hit) turns into one hit when an assist hit first
- What happens: the other auto combos (Cable's Time Warp, Rogue's Good Night Sugar) "will only cause one hit if used when a partner assist connects"; "only Sakura's work in such a situation".
- How: a partner assist hits the opponent, then Rogue's Good Night Sugar (`qcf + PP`) hits as the next thing to land.
- Sources: GameFAQs 7494 (Edwin Chow, note by KronoVortx).
- Versions in the sources: not stated.
- Cause: `sugah_dash` and `sugah_catch` turn the first hit into the grab only if `pl_sp_catch_ck( pl_w )` is true (`src/s_pl0a.c:1969`, `2008`). That function refuses unless `pl_w == pl_w->em_w->dm_hit_w` (`src/pl_act.c:949`), the fighter that hit last is Rogue herself. When an assist's hit is the last one recorded on the opponent (or the opponent is in a state other than `PL_DAMAGE`), the test fails and the move falls to `sugah_miss` (`s_pl0a.c:1986`, routine 6): the first hit is all that lands. Twenty-two fighter files use the same function (Wolverine's Weapon X, Guile, Ruby's and Hayato's hypers, and so on), so any hyper built on it has the same hole; Sakura's does not use it. Confidence: high.
- In our build: yes, shown in play in round 6: Ken's alpha assist called on A2, then Good Night Sugar (`236+PP`) 36 ticks later: Ken's Shoryuken hits Ryu at tick 29 and launches him (`routine_1` 3, `pos_y` 286); Rogue's flash runs (ticks 45 to 104), her dash hits him once in the air (tick 107, 180 to 174) and the hyper ends there in `sugah_miss` (`routine_2` 6, tick 128): no grab, no slam, Rogue free at tick 192 with a combo of 3. `p2.dm_hit_w` reads 4 (Ken's assist work), not Rogue's 0, from the assist's hit through the dash's contact, so `pl_sp_catch_ck` (`src/pl_act.c:938`) is false: the page's first reason. It is not a same-tick hit: the assist's hit comes 78 ticks before the contact and P2 is still in the air in his hit state when the dash reaches him; a launching assist called before the hyper is what makes his last hit an assist's (a one-tick sweep of the call delay wins from 32 ticks with Ken on A2). Strider on A1 never cuts it, and the fast beam assists of rounds 3 to 5 (Cyclops, Cable, Sentinel) hit at tick 88 to 91, before the dash contact (98 to 114), so the hyper runs to its end (12 hits). Forced the same way (round 5, P2's `routine_1` 0 at tick 113) the dash hits for 8 and she goes to `sugah_miss`; forced at the second check (`sugah_catch`, tick 200 to 204) the grab's 11 hits land and the rise and the slam are lost. With Ryu's Hadouken assist the shot hits P2 before the flash and the dash misses him altogether (no hit, no grab). Weapon X and Time Flip, built on the same function, are not cut by an assist called 0 to 40 ticks before.
- The mod today: the mod allows both assists to be called in one combo and calls during specials, so an assist hit just before a hyper is more likely than in the original.
- Fix idea: make `pl_sp_catch_ck` accept any hit of the same team that landed in the same combo (compare `dm_hit_w->team_no` side rather than the pointer); affects the 22 moves that use it.
- Recommendation: **fix**: a hyper that silently loses most of its hits only because an assist hit first is a bug, and the mod makes the case more common.

### 0a-G3 The "drain bug": the drained state changes how moves behave
- What happens: Joo's glossary: "ドレインバグ" is "Rogue's Power Drain version of the same kind of bug [as the barrel bug] (move properties change, character floats, hitback reversed)". His sheet 017 records per character: everything bounces for Guile and Captain America, everything becomes a knockdown for Cammy, Colossus, Shuma-Gorath and Jin, single heavy normals become knockdowns (Rogue's HP too), Anakaris's HP has very short hit stun, War Machine's d.HP lasts for ever.
- How: Joo gives no recipe; patterns 211 and 1098 name Power Drain on the target.
- Sources: Joo's Unabridged MvC2 Data, sheets 014, 017, patterns 211 and 1098, glossary, index item 3.
- Versions in the sources: not stated.
- Cause: not found. `pl_sp_catch_set` stores the victim's element (`dm_elem_old = dm_elem; dm_elem = 0`, `src/pl_act.c:~828-860`) and the drain ends by a hold-release path of its own (`sugah_drop`, `sp_drain_end`); if a release path does not restore these, the victim keeps changed fields. That is a guess. See the same family in `code-flint.md` (a stale `atck_level` after a snapback). Confidence: not found.
- In our build: not reproduced (rounds 1 to 5, 6 round-5 attempts; no recipe): a fighter drained by Power Drain reacts to Rogue's heavy normals as an undrained one (the HP hits with `dm_no` 1 and 35 ticks of hit stun, the same as the HP alone; no bounce, knockdown or float) for Guile, Captain America, Cammy, Anakaris, Colossus and War Machine (the characters of Joo's sheet 017) and for the game's CPU. The catch adds to `catch_dm_cnt` (`pl_sp_catch_set`) but nothing reads it, and a forced `stun_cnt` 0 makes no knockdown. Drained on a support (rounds 4 and 5) the assist is an attacker, not a body the grab takes: it hits Rogue at tick 58 to 60 and cuts the drain, and `catch_type` and `routine_1` stay 0 (`catch_ck` refuses a `team_no`), so no drained support exists in this build.
- The mod today: nothing.
- Fix idea: none until a run shows which field stays changed.
- Recommendation: **decide**: needs a test run (Power Drain then log the victim's `dm_elem`, `catch_type`, `dm_flag` and the hit rows of its normals); until then no fix can be named.

## Unblockables and guard breaks

None documented. (Power Drain is a command throw and cannot be blocked by design; dropped.)

## Infinites and loops

### 0a-I1 Speed Up repeats: c.LP into c.MP (and the other links)
- Loop: wiki: "With speed buff, Rogue can cancel this into itself until the buff runs out". GameFAQs 8306: "activate speed up - d.lp - d.mp (repeat until speed is almost gone)". GameFAQs 8167: `c.Jab > c.Strong` repeated, "c.Jab > c.Short > c.Strong > c.Forward" (o3, 1o), and `s.Short > s.Forward` while walking (o5, o6); the guide's o1 ends `XX Fierce Repeating Punch [4 hit] XX "Goodnight, Sugah"`. SRK 95048 (Cee_Dizzy 2010-03-17): "cr. lp, cr. lk, cr. mp+doom, repeat until you are about to run out, then power drain to get another speed mode" (a trap, "not an infinite").
- Conditions: Speed Up from a Power Drain on a Speed Up opponent (Wolverine, Cammy, Spider-Man and others, table in the sources). Wiki: "until the buff runs out".
- Sources: SuperCombo wiki; GameFAQs 8306, 8167, 7272, 57829; SRK thread 95048.
- What ends it in the original: the 8-second timer (`power_set`, `src/s_pl0a.c:3482-3487`, 600 frames), or the dizzy: GameFAQs 8167 says she hits "20+ times before the hits knock them dizzy"; "technically these are not true infinites".
- Against PDS: c.LP and c.MP repeat as the same moves (and Doom's assist hits count as Doom's own moves). The 4th use of each cuts hit stun; the 7th frees the opponent. Rogue has no PDS install exemption (`pl_pds_install`, `src/pl_pds.c:184-216`), so Speed Up changes nothing. The mod's reverse beat also lets each normal be used once a string.
- Recommendation: **covered**.

### 0a-I2 Rogue vs Sentinel: jump loop
- Loop: GameFAQs 8167: `j.Short > j.Strong > j.d + Roundhouse \/ /\` repeated, Rogue a quarter screen away.
- Conditions: Sentinel; "apparently ... Blackheart and Juggernaut, but I've only gotten it to work on Sentinel".
- Sources: GameFAQs 8167 (afroshouji).
- What ends it in the original: not stated.
- Against PDS: j.LP, j.MP and j.2HK repeat; the loop is freed by the 7th pass.
- Recommendation: **covered**.

### 0a-I3 Joo's Rogue01: NJ, 6D, LP MP HP, xN
- Loop: `(ＮＪ＞６Ｄ＞小Ｐ中Ｐ大Ｐ)＊Ｎ`; repeating part: neutral jump, forward air dash, LP MP HP.
- Conditions: corner Sentinel; patterns 95 and 217 ("can loop but cannot be entered").
- Sources: Joo's loop table.
- What ends it in the original: nothing stated.
- Against PDS: three normals repeat, freed by the 7th pass.
- Recommendation: **covered**.

### 0a-I4 Joo's Rogue07: Power Drain, then (air dash, d.HP with Zangief β, Good Night Sugar) xN
- Loop: `パワードレイン＞(Ｄ＞↓大Ｐ＋ザンギエフβ＞グッドナイト)＊Ｎ`; repeating part: air dash, c.HP with Zangief's β assist, Good Night Sugar.
- Conditions: Rogue in her own corner, target Wolverine; pattern 3.
- Sources: Joo's loop table.
- What ends it in the original: the super bar (each pass needs one level).
- Against PDS: hyper hits are never counted, but c.HP is, and the Zangief assist's move is counted as Zangief's. After 7 passes c.HP is freed. Each pass also needs a bar. Good Night Sugar loses its catch when the Zangief assist hit last (0a-G2), so the loop breaks earlier in practice.
- Recommendation: **covered**.

### 0a-I5 FAQ infinite 1 and the "Rogue 1" video
- Loop: `Down+LK, Down+HP, /\, sj.LP, sj.LK, sj.MK, sj.HK, sj.LP(OTG), \/, (LP, LK)`; repeating part: LP, LK.
- Conditions: not stated. zachd.com has one "Rogue 1" video with no notation.
- Sources: FAQ (Will Moose 2001); zachd.com list.
- What ends it in the original: nothing stated.
- Against PDS: LP and LK repeat as the same moves; freed by the 7th use.
- Recommendation: **covered**.

Rogue's anti-air assist is the start of other characters' loops (Magneto, GameFAQs/SRK 95048; Akuma, Joo's dizzy sheet); those are on their pages.

## Quirks

### 0a-Q1 The stolen-move checks in her code can never be true
- What happens: her code tests the drained fighter's type to give her a stolen move: Ken's and Wolverine's hypers (`leap_ck`, `src/s_pl0a.c:207-213`; team hypers, `3631-3647`), Cammy's spike (`0x24`), Akuma's Shun Goku (`shungoku_ck`, `285`), Zangief's Screw (`screw_ck`, `311`), Juggernaut's charged HP (`nml_atck`, `433`). None of it can run: `power_set` ends with `PL0A_LW( pl_w )->power_type = pl_w->pl_type` (`s_pl0a.c:3452`), so `power_type` is Rogue's own type from the end of every drain on.
- How: Power Drain on Ken, Akuma, Zangief, Cammy, Wolverine or Juggernaut, then the stolen move's input.
- Sources: `code-slate.md` (`power_type` overwritten); HOW_THE_GAME_WORKS.md says Rogue's `6HP` with Juggernaut's power "only changes the animation", which the code makes impossible.
- Versions in the sources: none; this is a code reading, not a report.
- Cause: `src/s_pl0a.c:3452` (and the same reset in the timer path, `s_pl0a.c:386`). It may be a decompilation artefact; nothing was run. Confidence: medium that the code never reaches the tests, not found whether the original game did.
- In our build: yes (as read), shown in round 1: Rogue drains Ken, and once she is free Ken's hyper input 236+KK gives her a plain jump, the same as the control without the drain.
- The mod today: nothing.
- Fix idea: move the reset above the `switch` and keep the stolen type until the power ends; it would turn on six unfinished moves.
- Recommendation: **decide**: whether the stolen moves are a feature the user wants; the table of what she steals needs a test run (drain Ken, input `qcf+PP`).

### 0a-Q2 Stolen Hyper Armor: no snapback, no dizzy, even in the air
- What happens: "Hyper Armor users can never be dizzied, and the Hyper Armor stays in effect even when they're airborne. They can never be Snapbacked." Rogue with a stolen armour is one of them; each armour use stops the timer for a moment; she shakes the ground like Metal Zangief.
- How: Power Drain on Colossus (Super Armor hyper), Silver Samurai (Touki x3) or Mecha Zangief.
- Sources: GameFAQs 7603 (Kao Megura), 7421.
- Versions in the sources: Japanese Dreamcast.
- Cause: `power_set` case 7 sets `ARMOR_HEAVY`, case 8 `ARMOR_ON` (`src/s_pl0a.c:3503-3513`). Any hit on a fighter with `armor_flag` takes the armour branch of `pl_damage` and never reaches the snapback or dizzy reaction (`src/pl_dmg.c:317-327`). The same branch is behind the Ice Metal glitch (`09-iceman.md`, 09-G1). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a rule the guides state; the real bug is on the Iceman page.

## Port-only

None documented.
