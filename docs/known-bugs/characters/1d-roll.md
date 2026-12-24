# Roll (1d)

[7 items kept, 13 dropped as ordinary move properties, stats, other characters' items or notes with no content. Sources: see ../sources.md]

Move names: Roll Buster (qcf+P), Flowers (bouquet bomb, f, d, df + P: `com_flower`, `src/s_pl1d.c:55`), Weapon Activation (the item: Rock Ball, Leaf Shield, Tornado Hold style items, `item_ck`), Hyper Roll, Rush Drill, Beat Plane (hypers). Her code is `src/s_pl1d.c`; the charge state is `PL1D_LOCAL_W` (`include/pl1d_def.h`). She shares the Mega Man items of Joo's section "AF. Rockman, Roll": see `1c-mega-man.md`.

Dropped (13): Roll and Jill double team "guarantees the hits" (the author's own timing note, not a bug); the Beat Plane ground only and hit out by almost any move (`com_beat` has `COM_GROUND`, `src/s_pl1d.c:58`: a move property); the Roll Buster half damage and floating recovery (move data); "Zero Health 137% damage" (a stat tier, not a glitch); the small sprite "whiff" idea (an interview's unexplored idea); Khaotika's OTG list (move properties); the FAQ-style video-only entry on zachd.com (no content); the win-pose taunt "repeat" (not a loop); the "coverage disagreement" between two guides (about the guides); infinites other characters perform on Roll (Gambit02, Jill05, Hayato08, Amingo: in their own pages); Joo's unclear cells and tables (staircase, matrices, hurtbox survey, re-pickup lists: no legend); the wiki's Roll Buster motion contradiction; the "Shaowebb" extra point line (not a glitch).

## Glitches

### 1d-G1 One-hit-limiter state is lost with Cable alpha and the bug
- What happens: Joo: Roll in the one-hit-limiter-released state (一発リミリ) loses that state if she calls Cable alpha, the opponent counters, and she moves "by the bug". "Other characters are fine."
- How: no recipe in the notes ("the bug" is not described).
- Sources: joo-system sheet 2 (line 305; one author's claim).
- Versions in the sources: not stated.
- Cause: not found. The limiter is Joo's name for the down-limit (how many hits a body takes before it cannot be launched again). This build keeps the original limiter beside PDS: `dm_air` (`src/pl_dmg.c:1837-1843`) sets `down_hit_flag` 0xff (unless the attack has `ATR_DOWN_HIT_NG`), `act_st_set` clears it when the next action is not 23 (`src/pl_act.c:1547`) and `act_down` reads it (`:1964`). Confidence: not found for the claim.
- In our build: not reproduced (rounds 3 to 5, 6 round-5 attempts): the state the claim names is the down limiter, which this build keeps in its original form beside PDS (`down_hit_flag`, set by `dm_air`, `src/pl_dmg.c:1843`; with it forced to 255 the throw's knock-down is skipped and P2 gets up at once), so it exists to be lost. Roll never had it to lose: her only knock-down with a lying phase is the throw (act 23 for 9 ticks), P1 is still in the throw's recovery then, the Cable alpha assist's attack never touches the lying P2, no route gave P2 the limiter state, and the page does not describe "the bug" (a forum remark, joo-system.md sheet 7, gives no input).
- The mod today: nothing specific (the limiter belongs to the original combo rules, PDS's count is in `combo_reset`).
- Fix idea: none.
- Recommendation: **decide**: one claim, no recipe; drop it unless the user wants a test run.

### 1d-G2 Drain bug shown for Rockman as "Roll04"
- What happens: Joo's drain bug (ドレインバグ): "move properties change, float"; the release of Gambit or Colossus; for Rockman the cell is Roll's combo 04 (Joo's combo sheet 004, line 1793: Roll4, super jump, light, light, heavy, heavy, land, LK, Roll Buster, against Sentinel).
- How: not stated.
- Sources: joo-skill-combo pattern 211 (line 329); Joo combo sheet 004 (`dl/misc/joo/01_Combo_sheet004.txt`, line 1793).
- Versions in the sources: not stated.
- Cause: not found. Gambit's and Cyclops's release states are the first link; Roll's part is a combo she takes part in. Confidence: not found.
- In our build: not reproduced (rounds 3 to 6): Joo's combo 04 is written (sheet 004, `dl/misc/joo/01_Combo_sheet004.txt` line 1793: Roll4, super jump, light, light, heavy, heavy, land, LK, Roll Buster, against Sentinel) and round 6 played it (13 runs, 170 passes): the air normals hit Ryu from 93 ticks after the input and Sentinel from 108 (his hurtbox is lower), and the rows against Sentinel are the same as against Ryu (air LP `dm_lv` 4, `dm_kind` 144; air HP 6, 160; LK; Roll Buster 6, 176; `dm_no` 0 throughout; the ground chain and 2HP, 2HK, HK too), so nothing changes the hit property on a Sentinel; only the damage differs (his defence). Drained by Rogue's Power Drain (Roll in either seat; the CPU as Rogue), Roll's HP, 2HP, HK and 2HK hit with the same rows as undrained (`dm_no` 0, 0, 1, 4; `dm_kind` 48, 48, 176, 176), so sheet 017's "Roll 2HP becomes a knock-down" and "floating" are not seen; the one change the drain leaves is on Roll herself (`catch_type` 1, `dm_no` 2 and `dm_kind` 160 stay after the release), and a tag-in partner's hits are unchanged. Joo's note may be the damage or the string's range, which the sheet does not say. The drain bug it rides on (0a-G3) has no recipe.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: the cause is in other characters' pages (Gambit, Cyclops); revisit there.

### 1d-G3 Two projectiles on screen (Joo's pattern 171, "Roll05")
- What happens: Joo's pattern 171: two or more projectiles on screen under some conditions (Venom, cyclone, chaos bug, counter may allow it). Joo's cell for Rockman is "Roll05" (her combo 05, not written in the notes).
- How: not stated. Found in round 3: Roll called as the Beta assist throws her bouquet bomb; about 50 frames after that call the same assist button again tags her in as the point, and she throws a second bomb (623+P) while the first still flies, so two bombs are out for about 35 frames. A gap of 30 or 42 frames cuts the first bomb short. As the point from the start, a second bomb is refused until the first has ended.
- Sources: joo-skill-combo pattern 171 (line 323).
- Versions in the sources: not stated.
- Cause: the limit on the bouquet bomb (`flower_ck`, `src/s_pl1d.c:481`, 623+P) is `lw->shot_cnt`: on the ground it refuses the move while it is set, in the air past 2. `shl1d_00_set` raises it (`src/shl1d_00.c:36`) and the bomb lowers it when it ends (`shl1d_00_end`, `:184`). It lives in `tlocal` (`PL1D_LOCAL_W`), and `tlocal` is cleared on every tag-in (`pl_change_set`, `src/pl_sub.c:418`; `change_active_tag`, `src/pl_tag.c:407`; `change_counter_tag`, `src/pl_tag.c:542`, through `pl_tlocal_init`). So a Roll who has a bomb out, leaves and comes back (the active tag of her own assist) has `shot_cnt` 0 and throws a second one: the same route as Marrow's two Bone-merangs (`16-marrow.md`, 16-G1). The Weapon Activation's flags (`item_ck`, `s_pl1d.c:548`: `ball_flag`, `tornado_flag`, `shield_st`) are not a route: `shl1c_02_a_wait` bursts the Rock Ball when its owner is not the point (`pl_w->team_no`, `src/shl1c_02.c:197`). A counter that sends her into the Venom bug state is the other route in Joo's list (stale held state, `code-garnet.md`) and was not tested. Confidence: high for the tag route (seen in a run); low for Joo's cell.
- In our build: the tag route yes, shown in round 3 (two bombs on screen for 35 frames, both explode); Joo's cell unknown.
- The mod today: nothing.
- Fix idea: where a fighter's `tlocal` is cleared at tag-in, the flags of a shot still on screen should survive; or the flag check should read the shot objects instead of the flag (the same fix as Marrow).
- Recommendation: **decide**: take it together with Marrow's G1.

### 1d-G4 Beat Plane "Rush" with the Venom bug, bug flight (Roll11, Roll12) and the Leaf Shield corpse
- What happens: pointers to Mega Man's file: Joo's item 75 (Beat Plane turns into Rush, flight state; for Roll "HP is not a special so 3HP is just the normal j.HP"), item 76 (the Leaf Shield and body hit at once make a corpse), and the "bug flight" opener (patterns 120, 121): Roll11 "bug flight > HK > LK", Roll12 "bug flight > Psylocke alpha > HK > LK" (the recipe is not given).
- How: no recipe in the notes.
- Sources: joo-system sheet 2 items 75 and 76 (lines 198-201); joo-skill-combo lines 398 and 511.
- Versions in the sources: not stated.
- Cause: the shared Mega Man code is `drill_main` and the item routines in `src/s_pl1c.c`; Roll's own copy is `pl1d_sp_beat` and `beat_ck` (`src/s_pl1d.c`). Not found; see `1c-mega-man.md`, 1c-G3 and 1c-G4. Confidence: not found. The Leaf Shield corpse: found, see `1c-mega-man.md`, 1c-G2.
- In our build: the Leaf Shield corpse (Mega Man's 1c-G3) shown in round 4 with Roll: at 1 vitality with the leaves up (214+LK, then 214+LP), holding back, one guarded Hadouken takes the leaves and her last point on one tick (`vital_new` 0, `ko_flag` 0, `routine_1` 0); she stays on her feet and walks at 0. The "Rush" form and the bug flight are not reproduced: the plane in the victim's seat came out ordinary (round 2; Mega Man's version in 1c-G4, round 4), and the bug flight has no recipe, so nothing was run for it.
- The mod today: nothing.
- Fix idea: the web-release fix of `code-garnet.md` removes the Venom-bug trigger.
- Recommendation: **decide**: it follows Mega Man's 1c-G3 and 1c-G4; decide them together.

## Unblockables and guard breaks

None documented.

## Infinites and loops

### 1d-I1 Semi-infinite: jump jab, jab, strong, air throw in the corner (Khaotika)
- Loop: "Jump in jab, ji strong, stand jab, stand r.house, sjump, jab, short, strong, forward, air throw, land before they do, stand fierce, stand r.house, sjump, and repeat." The repeating part is from "stand fierce, stand r.house, sjump" to the next air throw.
- Conditions: the opponent is in the corner; works on most sizes, not on heavier characters who land before her; fails if the opponent rolls or tech hits the throw. The guide calls it "not really a TRUE infinite".
- Sources: gf-J-infinites lines 87-93 and 648-659.
- What ends it in the original: the opponent's tech or roll.
- Against PDS: stand HK, stand HP, the air normals and the air throw all repeat in one string; each normal's use count rises on every pass (the 4th use loses its properties, the 7th frees the opponent), and reverse beat allows each normal once per string. The air throw is a catch (`pl1d_catch`, `src/s_pl1d.c:392`); whether it enters the PDS count was not read, but the normals before it do. The opponent's air tech (manual under PDS) also ends it.
- Recommendation: **covered**.

### 1d-I2 Roll01: air dash, LK MK, super jump, double jump, LK MK, LK HK, land, x N (corner Doom)
- Loop: Joo's table (line 386): "(D > LK MK > SJ > 2nd jump > LK MK > LK HK > land) xN"; patterns 77 and 78 (chain into an immediate second jump "develops into an infinite").
- Conditions: corner Doom.
- Sources: joo-skill-combo lines 386, 321, 339.
- What ends it in the original: not stated.
- Against PDS: LK, MK, HK are counted once each per pass (3 free uses, the 4th loses properties, the 7th frees); reverse beat limits each normal to once per string.
- Recommendation: **covered**.

### 1d-I3 FAQ Infinite 1: LK, up special, double jump, dj.LK, dj.MK, dj.LK, dj.MK, dj.HK, down
- Loop: "(LK XX /\ XX Forward Double Jump, dj.LK, dj.MK, dj.LK, dj.MK, dj.HK \/)" (Will Moose 2001). The repeating part is not given.
- Conditions: not stated.
- Sources: MvC2 glitches and infinites.txt lines 489-496.
- What ends it in the original: not stated.
- Against PDS: dj.LK and dj.MK are used twice per pass; the 4th use loses properties and the 7th frees the opponent; reverse beat blocks a repeat of the same normal within the string.
- Recommendation: **covered**.

## Quirks

None documented.

## Port-only

None found.
