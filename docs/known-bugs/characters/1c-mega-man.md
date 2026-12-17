# Mega Man (1c)

[9 items kept, 15 dropped as ordinary move properties, false claims or system items. Sources: see ../sources.md]

Move names: Mega Buster (HP, held to charge), Mega Uppercut, Rock Ball, Tornado Hold and Leaf Shield (the "summon power-up", DF/D/DB + K picks the item), Rush Drill (hyper), Beat Plane (hyper), Hyper Mega Man (HMM, hyper). Joo calls him Rockman. Roll shares the code (`src/s_pl1c.c`, `src/shl1c_*.c`; her own file is `src/s_pl1d.c`), so the glitches that sit in the shared files are Roll's too (`1d-roll.md`). Charge state is `PL1C_LOCAL_W` (`include/pl1c_def.h`).

Dropped (15): an item given by Eddy (Rock Ball or another weapon) that an opposing Mega Man or Roll can pick up ("they can take your weapon and vice versa"; GameFAQs 7978 PhatDan81: the item is a pick-up by design, and the trick is to call Eddy where the opponent will walk onto it); the Charged Buster assist that survives the point's super jump (an assist shot has no link to its caller); Tornado Hold OTG and no damage on block; Rush Drill invincible after it starts; Beat Plane hit out by almost any move and Sentinel flying above it; HMM's offscreen frame, its downward bullets and the DHC into Cable's HVB while off screen (the wiki calls them quirks of the move; the DHC part is a system item); the Buster "no-block damage" line (unclear, 14578); the Buster "charges to infinitely higher levels" (it is capped: `pls1c_02_flash`, `src/pls1c_02.c:284`, stops at 50); Joo's pattern 78 cell and the dizzy cap items (system); the win-pose taunt "repeat" (not a loop); Joo's property tables and "unclear" cells; the zachd.com "Corner only, LK, MP, HP" video (same as the FAQ's infinite, below).

## Glitches

### 1c-G1 The charged Buster fires after Mega Man's death
- What happens: Mega Man holds HP to charge, is killed by the Venom and B.B. Hood glitch, and the shot comes out with the stored charge ("however long he charged, that much damage comes out when he dies").
- How: P1 Venom and B.B. Hood, P2 Mega Man holding HP; kill him with the Hood glitch (Venom Web, DHC into Beautiful Memory); the charge is released while he stands dead.
- Sources: FAQ (Will Moose 2001, "Megaman Glitch", lines 767-775); code-garnet.md "Mega Man glitch"; wiki-chars-4 tournament ban list ("Megaman glitch").
- Versions in the sources: not stated; no `BUILD_DATE` branch in the Mega Man files.
- Cause: the first link is the Hood glitch: a fighter that reaches vital 0 while it is `PL_NORM` is never sent to `N_DOWN` (code-garnet.md, "Graveyard glitch", the KO is only carried out by `act_down`, `src/pl_main.c:1434`). With HP still held, `com_hold_release` fires and `pl1c_sp_buster` starts. `sp_ok_common_ck` (`src/pl_com.c:1862-1884`) tests timers, `act_st`, `routine_1` and the stance, never `vital_new` or `ko_flag`. The charge lives in `com_w` and `lw->charge_lv` (`PL1C_LOCAL_W`); death stops the glow only (`pls1c_02_move`, `src/pls1c_02.c:154`). The shot reads the stored level: `shl1c_01_set` sets `ew->obj_flag = lw->charge_lv` (`src/shl1c_01.c:19`), and `obj_flag` is the number of hits it goes through. Confidence: high for this chain, given the first link (medium: never run).
- In our build: yes, shown in round 3: after Venom's Web into B.B. Hood's Memory, Mega Man at 1 vitality is dead but standing (`vital_new` 0, `ko_flag` 255, `routine_1` 0, walking and jumping) and, with HP held from tick 100, charges and fires his Buster at Hood. Nothing in `pl_main.c` or `pl_com.c` handles a standing fighter at vital 0.
- The mod today: nothing. (Counter-tag cannot happen while held, and PDS does not touch a shot with no victim.)
- Fix idea: the safety net of code-garnet.md: in `pl_main`, any fighter at `routine_1 == PL_NORM` with `vital_new == 0` and `ko_flag` set is sent to the KO blow (`dm_ko_set3`, `src/pl_dmg.c:2258`). That also removes the dead-body family (Graveyard, Slow Death). A narrow fix: `sp_ok_common_ck` returns 0 when `vital_new <= 0`.
- Recommendation: **fix**: it is on the tournament ban list and the safety net is small (F2, shared with Venom's 0e-G2 to 0e-G4 and Bison's 26-G1).

### 1c-G2 Leaf Shield near death: the life bar goes and the shots never stop (2022 clip)
- What happens: Mega Man near death activates the Leaf Shield and blocks one-point chip hits until the life bar disappears. He then keeps fighting at vital 0; his projectiles never stop hitting (in the clip a shot holds Juggernaut in the air in block stun until he dies).
- How: Mega Man near death, Leaf Shield up, attacks that do one point of chip.
- Sources: web-community "Megaman Buster glitch" (Romneto tweet, BrettH123, EventHubs 2022-01-10; first-hand report of a video).
- Versions in the sources: not named.
- Cause: not found. It looks like the same state as 1c-G1 (a fighter at vital 0 that stays `PL_NORM`) reached by chip, but round 3 left `ko_flag` at 0 here (1c-G1 has 255). `dm_life_take` (`src/pl_dmg.c:456`) requests the KO through `dm_ko_req` for a guarded chip, and the hit row's `NO_KO` flag keeps 1 vital; why the shield changes that is not read. The shot that "never stops" fits the Buster's `obj_flag` pass-through count. Confidence: low.
- In our build: yes for the first half, shown in round 3: Mega Man at 3 vitality with the Leaf Shield up (select 214+LK, pick the item up, then 236+LP) guards Ryu's fireballs at one point of chip each; at 0 the leaves go but he is not knocked out (`vital_new` 0, `ko_flag` 0, `routine_1` 0) and goes on playing, with a charged Buster that hits Ryu. Without the shield the third fireball knocks him out normally. The "shots never stop" half was not seen.
- The mod today: nothing specific.
- Fix idea: the safety net of 1c-G1.
- Recommendation: **decide**: the state is shown; why the shield leaves him alive at 0 is not read yet.

### 1c-G3 Leaf Shield and body hit at the same time make a corpse
- What happens: hitting the Leaf Shield and Mega Man's body at once makes a "corpse" (a dead fighter that stays). Joo marks it as usable (死体化).
- How: one attack that touches a leaf and the body on the same frame.
- Sources: joo-system sheet 2, item 76 (section "AF. Rockman, Roll").
- Versions in the sources: not stated.
- Cause: not found. The leaves are shots with their own hit and body flags (`HIT_OBJ`, `shl1c_04_b_keep`, `src/shl1c_04.c:293`); a hit that lands on a leaf and the body gives two registered hits on one frame. The corpse state is the same one as 1c-G1 (a fighter at vital 0 not sent to `N_DOWN`). Round 4 shows the same mechanism as 1c-G2, reached by one hit: with the leaves up, the one guarded hit takes the leaves and his last point on the same tick. Confidence: low.
- In our build: yes, shown in round 4: Mega Man at 1 vitality with the Leaf Shield up (select 214+LK, then 236+LP), holding back, guards one Hadouken; the hit takes the leaves and the last point on one tick (`vital_new` 0, `ko_flag` 0, `routine_1` 0, no knock-out blow), and he stays on his feet and walks at 0. Round 3's unguarded hits (7 attacks) took a leaf first and the body died later in the ordinary way, never on the same tick; without the shield the same guarded fireball knocks him out normally.
- The mod today: nothing.
- Fix idea: the safety net of 1c-G1.
- Recommendation: **decide**: one claim by Joo; settle it with the 1c-G1 safety net and a test.

### 1c-G4 "Rush" glitch and bug flight (Venom bug)
- What happens: Joo: with the Venom bug Beat Plane "can turn into Rush"; the Rush form is a flight state and 3HP is a different move from the ordinary j.HP. Joo's "bug flight" (バグ飛行) is an opener for Mega Man and Roll (patterns 120 and 121), used in "Rockman10: bug flight > HP xN". A video "MvC2 Broken: Rush!" and zachd.com's "Fake/glitch combo using the Rush glitch" show it.
- How: no recipe in the notes.
- Sources: joo-system sheet 2, item 75 (lines 198-199); joo-skill-combo lines 389, 398, 511; web-community lines 225 and 314.
- Versions in the sources: not stated.
- Cause: not found. The Beat Plane and Rush Drill are controlled forms (`drill_main`, `src/s_pl1c.c:2586`, with `lw->join_sp`, `apart_flag` and `sp_step`). The Venom bug is the family where a held fighter is released by a stale effect (code-garnet.md). A release in the middle of the form would leave `join_sp` or the helpers' state set. Confidence: not found.
- In our build: the bug-time flight shown in round 4, not the "Rush" form: Venom's Web into B.B. Hood's Memory, the web lets go of Mega Man (P2) at tick 256 while Hood's hyper still runs, and a Beat Plane entered then (214+KK) starts; he flies 217 ticks inside Hood's hyper scene and lands free. It is the ordinary plane (the same 217 ticks as one started alone, round 3): no Rush form or changed HP was seen, and `catch_type` 16 was left on him at the end (not compared with a plane alone). Without the plane Mega Man is free from tick 256 and takes Hood's drain. Whether this is Joo's "bug flight" is not known.
- The mod today: nothing.
- Fix idea: none until the recipe is known; the web-release fix of code-garnet.md removes the Venom-bug trigger.
- Recommendation: **decide**: needs the recipe (the user may know a video).

## Unblockables and guard breaks

### 1c-U1 Guard break: corner jumping fierce, then standing roundhouse
- What happens: the defender blocks `J.Fierce` in the air in the corner, then cannot guard again before `S.Roundhouse` hits.
- How: `(corner) J.Fierce, S.Roundhouse` (the Shoryuken.com list quoted in a guide).
- Sources: GameFAQs 9003 ReCharredSigh (line 2817, as relayed, not tested).
- Versions in the sources: not stated.
- Cause: the original one-air-action rule: a block in a normal jump spent the air guard until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`). Confidence: high for the rule, not tested for this string.
- In our build: no for the rule-based break. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`).
- The mod today: system.md, Guard: no limit of one air guard per normal jump.
- Fix idea: none.
- Recommendation: **covered**: the rule is gone.

## Infinites and loops

### 1c-I1 FAQ Infinite 1: j.LP, j.MP, j.HP, down, re-jump
- Loop: FAQ (Will Moose 2001): "(j.LP, j.MP, j.HP, \/, re-jump)"; the zachd.com video "Corner only, LK, MP, HP" is probably the same. Repeating part not given.
- Conditions: the video says corner only.
- Sources: MvC2 glitches and infinites.txt lines 434-435; web-community line 314.
- What ends it in the original: not stated.
- Against PDS: each air normal is one use per pass; reverse beat allows each once per string; the 4th use loses its properties, the 7th frees the opponent.
- Recommendation: **covered**.

### 1c-I2 Rockman09: (c.LK, c.HK > SJGC) xN, to build charge time
- Loop: Joo: "(crouching LK, crouching HK > SJGC) xN"; the loop is used to build the Buster's charge (patterns 187 and 219).
- Conditions: not stated.
- Sources: joo-skill-combo line 388.
- What ends it in the original: not stated.
- Against PDS: c.LK and c.HK are one use each per pass; c.HK has a knockdown that is lost first (4th use), the 7th use of either frees. The charge is held in `com_w` and keeps going, so the loop ends but the charge stays.
- Recommendation: **covered**.

### 1c-I3 Rockman20: charge shot > chase > charge shot > ... and Rockman1: Beat Plane opener, air dashes xn (Juggernaut)
- Loop: Joo: "charge shot > chase > charge shot > ..." (open-ended); and "Beat Plane > D*n" (opener with Leaf Shield and charge shot, then air dashes xn) on Juggernaut.
- Conditions: Juggernaut for the dashes; not stated for the charge shot.
- Sources: joo-skill-combo lines 387, 390, 524.
- What ends it in the original: not stated.
- Against PDS: the charged Buster is one special (`pl1c_sp_buster`, one count for all strengths); each shot is a use, whatever number of hits it passes through. 4th use loses properties, 7th frees. The air dashes make no hits. The Beat Plane is a hyper, so PDS does not count it (it is one use per combo anyway).
- Recommendation: **covered**: PDS ends the shot repeats. The air dash chase has no hit to count; if it keeps the opponent in the air it relies on a hit that PDS does count.

### 1c-I4 Rockman10: bug flight, then HP xN
- Loop: Joo: "バグ飛行 > 大P*N" (bug flight then HP, N times).
- Conditions: not stated; the bug flight is 1c-G4.
- Sources: joo-skill-combo line 389.
- What ends it in the original: not stated.
- Against PDS: HP is counted once per use; 7th use frees. If the bug flight lets HP hit a victim who is not in the combo, PDS still counts per combo.
- Recommendation: **covered**: with the caveat that 1c-G4's recipe is unknown.

## Quirks

None documented.

## Port-only

- XBLA/PS3 (2009): Mega Man's jump Buster sometimes cancels with Hail Storm; the charge sound is wrong; sounds do not cancel (Mega Man's Buster against Storm's Typhoon assist); the screen width is wrong (thread 75488, srk-3 lines 4, 9, 172). A beam still hits the incoming Cable when Mega Man VCs to him before dying (srk-3 line 8); one poster says it also existed on Xbox and PS2.
