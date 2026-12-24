# Servbot (3a)

[8 items kept (5 glitches, 0 unblockables and guard breaks, 1 infinite and loop, 2 quirks), 12 dropped as ordinary move properties or Joo's table notes with no recipe (Engo Kougeki missing a stunned opponent, the Exploding Paper Plane's controller properties, hyper armour rules, the tablecover on an invisible table, Strider's Ouroboros not hitting him, Robot Attack's dizzy, the stamina note, life-up crystals and damage per hit, crouching whiffs, Joo's move notes by sheet, Joo's snapback table cells, Vector Drain on Servbot), 0 port-only. Servbot is also called Kobun and Servebot. Sources: see ../sources.md]

Placement: the two team hyper glitches with Gambit and with SonSon (3a-G1 and 3a-G2) are given in full here, because the cause is Servbot's Alpha team hyper (`pl3a_sp_unison`, `src/s_pl3a.c:2219-2227`). Gambit's page and SonSon's page carry a pointer to these two entries.

## Glitches

### 3a-G1 Gambit's Royal Flush keeps going until a delayed hyper combo, with the Servbot team hyper out (Dreamcast only)
- What happens: "Gambit keeps doing the super until you DHC." Called "Servbot and Gambit 999 hit Glitch" in the FAQ.
- How: "Choose Gambit and someone big that the assist goes in front of Gambit. Player 2 picks 3 Servbot with Alpha assist. Gambit calls the assist, Player 2 does the triple team super. Gambit does a QCF+PP super. Now Gambit keeps doing the super until you DHC. This only works on the Dreamcast version." (FAQ).
- Sources: FAQ (Will Moose, 2001, lines 686-693); code-onyx "Servbot and Gambit 999 hit glitch". No independent source was found for it (the web search found none).
- Versions in the sources: Dreamcast only.
- Cause: not confirmed; a candidate. Royal Flush (`sp_royal`, `src/s_pl28.c`) has no hit counter: it ends after `timer1` loops of its animation (`royal_move`, `src/s_pl28.c`), and `timer1 = 3` was written only if the type-2 effect was allocated: `ew = shl28_00_set( pl_w, 2 ) ; if( ew ){ ... pl_w->timer1 = 3 ; }` (`royal_wait`, `src/s_pl28.c`). If the effect cannot be allocated, `timer1` keeps whatever Gambit's last move left (`pl_work_set` clears it only at round start), and a large stale value would run the super for that many loops, with the delayed hyper combo window open because `delay_timer = 2` is refreshed every frame (`royal_move`). Servbot's Alpha team hyper makes a line of 40 pieces per Servbot (about 120 works for three, `shl3a_01_line_main`) and the assists add more, against a pool of 256 works with 10 kept (`WORK_MAX`, `include/hit_work.h`; `work_get`, `src/hit_work.c`, returns 0 when it is empty), so the allocation can fail. The other half of the Royal Flush's own code already knows the pool can run dry: the shower effect has an `ef_ng_flag` fallback (`royal_wait`, `src/s_pl28.c`). Nothing found says why a big assist in front of Gambit is needed or why only the Dreamcast build. The only Dreamcast difference on this path is the struck fighter's hit stop (`hit_data_set`, `src/hit.c`, `BUILD_DATE >= 20000529`), which does not touch Gambit's own timer. Confidence: low.
- In our build: fixed (F16). Before, the Royal Flush that keeps going existed once Gambit's `armor_flag` 1 (from tick 60) and `timer1` 100 (tick 62) are forced (round 5): P2's Servbots do the triple team hyper (`p2at:6:A1+A2:3`), Gambit does 236+PP after the flash with Juggernaut as his assist, and with the pool empty at `royal_wait` (4 free works, then 0) `shl28_00_set( pl_w, 2 )` fails and `timer1` stays 100 instead of becoming 3: the Flush is still running at the pass's end, 900 ticks after the input (`timer1` 99 at tick 166, one fewer a loop; `delay_timer` 2 on every tick; combo count 201); the same forced state with no team hyper ends at tick 280 after 3 loops. No natural route in rounds 5 and 6: round 6 built both halves naturally for the first time: a stale `timer1` of 255 from a blow-away (Ryu's Shoryuken or a Servbot's `236+HK`, `dm_no` 1) and an empty pool at `royal_wait` (22, 0 and -1 free works) from P2's three Servbots with the variable combination (about 300 passes), and the Flush then loops as the page says (`timer1` 255, 254), but the pieces hit Gambit at the first loop's end (tick 314, the home rule's `armor_all` takes none of them, with or without `rule:13:1`) and the super ends after 105 ticks, shorter than the control's 215; only the forced `armor_flag` keeps the pieces off him. With two Servbots the pool does not empty; Juggernaut's A1 before the Flush does not keep the pieces off Gambit. A DHC'd Gambit has no stale value (`timer1` 0, then -1), and the Cajun Strike's 20 (`strike_jump_set`, `src/s_pl28.c`) is never cancelled into the Royal Flush (`com_royal` is `COM_GROUND` and the Strike a special).
- The mod today: `royal_wait` (`src/s_pl28.c`) sets the 3 loops before it asks for the effect. That a stale count is replaced was shown with inputs alone; that a Flush no longer goes on and on, only with forced fields.
- Fix idea (done): write `timer1 = 3` before the allocation in `royal_wait`, so a failed allocation cannot leave a stale count. Touches only Royal Flush's length when the effect cannot be made.
- Recommendation: **fix**: the change is safe and local; one test run to confirm (log `timer1`, `work_rest_cnt` and the return of `shl28_00_set( pl_w, 2 )` at `royal_wait` in the described setup).

### 3a-G2 SonSon's POW fruit passes through the Servbot team hyper for 100+ hits (Dreamcast only)
- What happens: "SonSon's super will do 100+ hits and very good damage."
- How: SonSon's QCF+KK super (POW) fired from about half screen away, while Player 2 picks three Servbots with the Alpha assist and does the triple team super (FAQ lines 701-705, "Servbot and SonSon Glitch").
- Sources: FAQ (Will Moose, 2001, lines 697-705); code-onyx "Servbot and SonSon glitch". No independent source was found.
- Versions in the sources: Dreamcast only.
- Cause: found. The fruit is the catching shot `shl14_02` (`src/shl14_02.c`). In its flight (`shl14_02_fly`), when the thing it struck is not a player (`em_w->chain_no != 0`, which a Servbot piece is: a solid `HIT_OBJ` body, `shl3a_01_body_set`), it clears the hit, re-arms it (`HIT_RESET`, which also adds to the attack count) and returns before it moves or registers for the next check. It then moves on the next frame, so it crawls through the cloud of pieces, re-arming on every other frame. If the opponent's body is inside the box in those frames, the opponent takes the hit through the ordinary player path whatever the shot's own target is (`hit_ck_side`, `src/hit.c`: one hit per frame for each defender). On the Dreamcast build the struck fighter also gets the move's hit stop (`dm_w->hit_stop = hd->hit_stop`, `hit_data_set`, `src/hit.c`) and stands frozen inside the box (`pl_move_fight`, `src/pl_main.c`), so each re-armed frame is a new hit; on the arcade build (`BUILD_DATE` 20000225) the struck fighter gets no hit stop and walks out after the first hit, which fits "Dreamcast only". The open point is settled: the players are entered after the shots (`pl_hit_work_set`, `src/pl_team.c`), so the fighter is struck first and the piece last, and `em_w` was left at the piece. The fighter was hit and not caught. Confidence: high.
- In our build: fixed (F15). Before, with the variable combination: P2's three Servbots (Alpha) do the triple team hyper (`p2at:70:A1+A2:3`), SonSon (P1, gap 300) throws the POW (236+KK, wait 122) after the flash, and the fruit sits in the cloud of pieces and keeps hitting: 105 hits, the Servbot point from 200 to 121, the work pool at 0 free works and P2's side entering 92 works in the hit check (`HIT_W_MAX` 94); the same POW with no team hyper catches the lone Servbot once. It is the 14-G3 recipe (round 2: 105 hits, the Servbot point loses 79). Rounds 1 to 4 missed it with `236+PP` as the team hyper (the pieces peak at 41 works in P2's hit list, against 92 with the variable combination) at gaps 150 to 250 (best 3 hits). The fruit re-arms only on a work with `chain_no` non-zero (a piece, `shl14_02_fly`) with the opponent's body in its box on those frames. Where it stops: it needs Alpha Servbots (Beta: his own hyper carries P2 across the screen, 0 hits; Gamma: the pool and hit list fill but the fruit hits nothing); P2 against the wall (SonSon 300 from it) takes 6 hits, not 105, while SonSon at the wall still gives 105; the POW must come on the first tick after the flash (89 hits; 10 ticks or more later it is made and never hits, and before the cloud 0 to 1); the game's CPU as the Servbots never called the team hyper in 8 seeds. The Dreamcast code is ours.
- The mod today: `shl14_02_em_set` (`src/shl14_02.c`) gives `em_w` back to the struck fighter, who is then caught.
- Fix idea (not used, see 14-G3): in `shl14_02_fly`, when the hit is on a non-player, clear the hit and fall through to the movement code instead of returning, or leave `HIT_OBJ` pieces out of the fruit's targets in `hit_ng_tbl` (`src/hit.c`); or cap re-arms for each target. The change touches how the POW fruit meets any other shot or object (Servbot pieces, Sentinel's drones, Morrigan's objects).
- Recommendation: **fix**: a repeated hit by a cap or a pass-through; a test run first (SonSon POW against the Servbot team hyper with `HIT_RESET` and `hit_stop` logged).

### 3a-G3 The "Servbot alpha bug" and the "Servbot corpse bug": too many pieces break other things (Joo)
- What happens: Joo names two bugs without a recipe: "Servbot corpse bug" and "Servbot-alpha bug". His sheet: "alpha hyper combo: a big crowd of Servbots exceeds the object (and processing) limit so things that should appear don't or existing things vanish; induces various bugs. Gamma hyper combo: many Servbots produce effects different from alpha, so the alpha bug is not only the object count." The corpse bug freezes Omega Red's 236K ("the coil vanishes").
- How: three Alpha Servbots, the team hyper; the recipe for the corpse bug is not given.
- Sources: Joo system sheet (names at line 11, Omega Red item at 183, AL. Servbot items 97-98, bug list at 506).
- Versions in the sources: not stated.
- Cause: the limits are in the code: the pool has 256 works, 10 kept (`include/hit_work.h:9`, `src/hit_work.c:6, 45`), a side enters at most 94 works into the hit check (`HIT_W_MAX`, `include/hit_work.h:6`) and later ones silently get no hit check (`hit_work_set`, `src/hit.c:281-288`), and an allocation that fails returns 0 to its caller, which must test it (3a-G1 shows a caller that does not). So "things that should appear don't" and "attacks that do not hit" follow from the Alpha team hyper (about 120 pieces plus their parts). The corpse bug was not found. Confidence: medium for the limits, not found for the corpse bug.
- In our build: yes, shown in round 5 (the alpha half, and the corpse half's symptom without a corpse): P2's three Alpha Servbots do the triple team hyper (the variable combination, `p2at:20:A1+A2:3`) and Ryu throws a Hadouken into it at tick 101: the fireball does not appear (a puff at his hand, no hit, combo count 0) while the pieces fill the screen and knock Ryu down; the pool is at 0 free works with 384 `WORKFAIL` lines from tick 102 to 212 and `g.hit_work_cnt1` at 94 (`HIT_W_MAX`); the control Hadouken leaves his hand and hits (pool minimum 174). The corpse half's symptom (Omega Red's coil gone and Omega Red held in the move) came with inputs alone, with the empty pool under the team hyper and no corpse (6 attempts); whether it is Joo's corpse bug or only the alpha state is not settled. Rounds 1 to 4 used 236+PP for the team hyper and never reached the pool or hit-list limit (the pool stayed above 71 free works and P2's side entered at most 41). The alpha state holds beyond Ryu (Cyclops's Optic Blast and Mega Optic Blast are not made either, chain 1 `WORKFAIL`, and Ryu at the left wall the same); with Gamma assists the pool and hit list reach the same limits but the Hadouken is made, the failures being the hit effects, so Alpha is needed for the shot to vanish. For the corpse half's symptom the coil is held for 53 ticks at its own x and y with no strands drawn, at Omega Red's `236+LK`, `236+MK` and `236+HK` and at gaps 300 and 426, only when the press is at tick 80 to 120 (the call is at 20; during the flash or after the pieces arrive it gives no coil); the game's CPU as the Servbots called the team hyper once in 5 seeds, after Omega Red's coils.
- The mod today: nothing.
- Fix idea: none in general; each caller that ignores a failed allocation is a bug of its own (3a-G1 is one). Raising `HIT_W_MAX` costs hit-check time on every frame.
- Recommendation: **decide**: keep the limit and fix the callers, or raise it; ask only if Servbot's team hyper is to be tuned. A test run (count `work_rest_cnt` and `hit_work_cnt` during the Alpha hyper) would give the numbers.

### 3a-G4 The Kobun pieces negate other characters' projectiles and beams (Dreamcast)
- What happens: "For some reason the kobuns negate any move done by another character": Ryu's Shinkuu Hadouken, Jin's Blodia Punch and Vulcan, Cyclops' Mega Optic Blast vanish when they run into the pieces. A fireball thrown in the air vanishes, but the next one comes out normally.
- How: three Servbots with the Alpha assist, a triple Variable Combination while the opponent throws a fireball or a super.
- Sources: GameFAQs 7603 Kao Megura (credit Erik Peterson).
- Versions in the sources: Dreamcast.
- Cause: the pieces are solid bodies (`HIT_OBJ`, `shl3a_01_body_set`), and the hit table lets a shot meet them: a shot against an object is paired (`hit_ng_tbl[1][2] = 0`, `src/hit.c:12-17`), so a shot that touches a piece takes a hit and ends as it would against any object; the beams that are made of parts end the same way where the parts meet a piece. That the claim names the Dreamcast was not checked in the code (the table is the same in both builds). Confidence: medium.
- In our build: yes, shown in round 3 (the PC port plays the Dreamcast build): Ryu's Shinkuu Hadouken fired into the three Servbots' team hyper ends on the first Kobun piece (1 hit instead of 11), while the same beam against a lone Servbot goes the whole screen and keeps hitting; fired a little earlier it hits 3 times before the pieces close in.
- The mod today: nothing.
- Fix idea: none needed if intended; to let beams through, drop the pair for beam shots (`hit_ng_tbl`), which touches every shot and object.
- Recommendation: **decide**: it is a defence of the Alpha hyper by design; keep unless the user wants it removed.

### 3a-G5 His damage smoke starts at an unscaled vitality number (found in the code, not in the sources)
- What happens: Servbot gives off smoke below a level of vitality, more of it the lower he goes.
- How: let his vitality fall.
- Sources: none; found in the code while checking the vitality literals against `VITAL_MAX`.
- Versions in the sources: not applicable.
- Cause: `pl3a_main` (`src/s_pl3a.c`) made the smoke piece when `vital_new < 32`, and the piece's own check, `pls3a_02_low_vital_move` (`src/pls3a_02.c`), ended at `>= 32` and used a table of levels `{ 32, 8, 16, 8, 24, 8, 16, 8 }`. On the original 144-point bar 32 was 22%; on this mod's 200 (`VITAL_MAX`, `include/pl_work.h`) it was 16%, and the other levels shrank the same way. Other low-life rules use `VITAL_PART` (`ef12_ck_vital`, `src/ef12.c`; `pl_change_ck`, `src/pl_com.c`). Same family as 37-G1. Confidence: high.
- In our build: yes, shown in round 3 (the mod's bar made it). Before the fix: a Servbot at 6 of 200 vitality gives off grey smoke from his head about every 16 ticks, the low-vitality piece of `pls3a_02_low_vital_move` that started below the literal 32, while the control at 36 showed none. The GIF shows the side of the threshold, not the exact number.
- The mod today: fixed (F24). The smoke starts below 44 and its levels are 44, 33, 22 and 11.
- Fix idea: done.
- Recommendation: **fix**: cosmetic, small and in line with the user's scaling rule.

## Quirks

### 3a-Q1 The Kobun "moonwalk" with the King Kobun hammer (2P side)
- What happens: "you can 'moonwalk' with Kobun by walking forward, then pressing in the opposite direction": he walks the wrong way while swinging the hammer the other way.
- How: walk forward, then press the other direction "before Kobun takes a second step".
- Sources: GameFAQs 7603 Kao Megura (credit Chris MacDonald); GameFAQs 7861 Khaotika (lines 197-199): "Activate King Kobun, and quickly move the pad/stick back and forth, ending with holding left or right..the King should now Moonwalk." (Dreamcast).
- Versions in the sources: not stated; the second guide is for the Dreamcast.
- Cause: not found (the King Kobun movement was not read). Confidence: not found.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until the cause is known.
- Recommendation: **keep**: harmless and visual.

### 3a-Q2 Beta Chuushoku Rush keeps "running" in place after it hits the wall
- What happens: "Whenever this super hits a corner, it stops but Kobun still sits there like it's going. That's bad."
- How: the Beta air strike near the left corner.
- Sources: GameFAQs 7493 Sailor Bacon.
- Versions in the sources: not stated.
- Cause: not found (`sp_lunch_drop` was not read for the wall case). Confidence: not found.
- In our build: a Kobun piece does stay at one spot in its running pose for about 2 seconds after the rush at the left wall, but the same happens at mid-screen, so the stuck pose may be the move's normal end and not a wall effect.
- The mod today: nothing.
- Fix idea: none until the cause is known.
- Recommendation: **decide**: the author calls it bad; the run shows the same pose away from the wall, so it may be nothing to fix.

## Infinites and loops

### 3a-I1 Servbot's own loop on large characters (Joo's "Servbot12", SRK j.LK, j.MP, j.HK)
- Loop: Joo's combo table "Servbot12: (NJ, LP MP HP, land) xN against Colossus"; SRK "j.lk, j.mp, j.hk, land, repeat on Doctor Doom-sized characters (unsure if it works on Sentinel or Blackheart)" (Crono_Mashitoka, 2003). Joo counts it among the 47 repeating loops of 33 characters.
- Conditions: large characters; a normal jump each pass. No corner stated.
- Sources: Joo combo sheet (lines 339-340, 356, 524); SRK thread of 2003-05-07.
- What ends it in the original: nothing stated; Servbot's own chip and the victim's size.
- Against PDS: each j.LK, j.MP and j.HK is a counted row (kind 1 by hit row), and each pass is new actions with the same rows, so after 3 free uses each repeat loses a property and deals 80% of the use before; the 22nd deals 1%. Servbot's hits do 1 damage, so the 80% scale hurts quickly. Not infinite.
- Recommendation: **covered**.

Loops other characters perform on Servbot (Amingo's corner loop, Psylocke's corner loop, Magneto's flying-screen break, Joo's Jill and Sabretooth loops, Ken's note that his Hurricane loop fails on him, Tron Bonne's launcher loop with Servbot's moves) are on those characters' pages.

## Port-only

None documented.
