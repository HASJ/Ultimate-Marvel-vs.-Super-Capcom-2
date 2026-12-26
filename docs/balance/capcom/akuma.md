# Akuma

- [x] 6HP
  - [x] Make it cancellable
- [/] 6HK
  - [x] Decrease recovery
  - [x] Normal cancellable
    - [x] Allow only once per combo
      - [x] The cancel counts only inside a counted combo: a guarded 6HK cancel, or one with no combo going, does not use up the next combo's cancel, and a combo that ends while Akuma is out of the point frees it again (`pl_nml_atck_ck` and `pl_cmd_atck_ck` in `src/pl_act.c` set the flag only when `combo_cnt` is not 0; `combo_reset` in `src/combo.c` clears it on the whole team; the cancel stays per fighter)
- [/] j236LK
  - [x] Make it jump cancellable, on a hit, a guard or a whiff (the user, 2026-12-13; the check that refused it on a hit, which the old hold needed, is gone from `kuujin_move` and `kuujin_end`)
    - [] Actions can be taken afterwards even during a normal jump
    - [] Can cancel the jump's rising momentum with superhop (pressing `2`)
  - [x] Allow player to control its angle of descent with 4 or 6 after pressing LK
    - [x] j236LK4 goes down in a shallow angle, almost directly below Akuma
    - [x] j236LK6 goes in a wide angle, hitting almost fullscreen
    - [x] Any other direction results in its default trajectory
  - [x] An airborne opponent takes an ordinary hit, with the hit row's own reaction and poses, that ends in a hard knockdown: no air recovery and, when they land, no ground recovery (the row of `air_hit_rules`, `src/rules/air_hit_rules.h`, alone since 2026-12-14); the dive hits them only once (`kuujin_hard_down`, `src/s_pl1e.c`).
 The hold that dragged them down under his foot is gone (the user, 2026-12-13). A grounded opponent takes an ordinary hit, and a guard is an ordinary guard
  - [x] A Tatsumaki Zankuukyaku tiger-kneed out of its jump cancel (2149K) keeps the dive's fall (the user, 2026-12-13): started within 6 ticks of the cancel, it takes the dive's downward speed and the cancel's height (the new jump's first ticks, which take no special, rise about 40 units) instead of the jump's rise (`kj_tk_tm`, `jtatsumaki_init`). The jump cancel gives back the jump's one special the dive took (the user, 2026-12-13; `jump_com_cnt`), so in a normal jump too a special follows it, the Tatsumaki or another dive

* [/] j236HK
  - [/] Lower its recovery to make comboing off of it more consistent
  - [x] Allow player to control its angle of descent with 4 or 6 after pressing HK
    - [x] j236HK4 goes down in a shallow angle, almost directly below but further than j236LK4
    - [x] j236HK6 goes in a wide angle, hitting fullscreen
      - [/] Passes through enemies
    - [x] Any other direction results in its default trajectory
* [/] j236PP super
  - [/] Lower its recovery
* [x] j236P (Zankuu Hadouken)
  - [x] Fired twice in a row: a second j236P during the first, LP or HP in either order (j236LP x2, j236HP x2, LP then HP, HP then LP); the second shot flies 10 degrees steeper (`zankuu_ck`, `src/s_pl1e.c`; `shl1e_00_zankuu_turn`, `src/shl1e_00.c`)
  - [x] Lower recovery: 12 ticks shorter (whole move 19 ticks for LP, 21 for HP, was 31 and 33; `Char_Special` 14 and 15)
  - [x] Faster shots, HP still the faster: LP 8 dots a frame across and 5 down (was 6 and 4), HP 13 and 8 (was 10 and 6)
  - [x] Cancels into the Ashura Senkuu for half a level (72 of 144 points), as 236P does, out of the first or the second shot; refused with less. Out of the air it is the air version (see the Ashura Senkuu)
    - [x] AI macro in `ashura_take` (`src/s_pl1e.c`): CPU Akuma cancels `j236P` into air Ashura Senkuu forward once the shot is out, when he has `PL1E_SHOT_TP_COST` gauge.
  - [x] Cancels into the misogi (the Gou Shoryuken's 22P follow-up), 22LP or 22HP, for a whole level (144 points), out of the first or the second shot: only once the shot is out and while he is still in the move's recovery (`followup_window_ck`). He vanishes in the follow-up's vertical lines over the pose he is in (sprites 554 to 592, three for each pose the window can catch; `fu_take_over`), then the follow-up plays as out of the shoryuken; its impact fire shows only if the dive hits
  - [x] No ground bounce (the user, 2026-12-13): its two rows are out of `bounce_rules[]` in `src/rules/bounce_rules.h`
  - [x] From the third Zankuu Hadouken since he left the ground he falls faster instead of stalling (the user, 2026-12-13): only those played out to their end count (a pair counts once; one cancelled into the Ashura Senkuu or the misogi does not count), and each one past the second adds 1 dot a frame (2.14 units) to his fall, during the move and as it ends, up to 4 (`zankuu_fall`, `zk_air`, reset on the ground). In a super jump with four single ones he falls about 2.5 units a tick during the third and 5 during the fourth
* [x] 623+LK+HP, 421+LK+HP, 623+LP+HK, 421+LP+HK (Ashura Senkuu)
  - [x] The buttons are LK+HP (the longer slide) and LP+HK (the shorter) (the user, 2026-12-13; swapped on 2026-12-14, LP+HK was the longer): both punches and both kicks are the hypers' buttons (236PP came out as the teleport)
  - [x] Shorter startup: about 14 ticks to the slide instead of 24 (whole move 58, 30, 51 and 32 ticks, was 68, 40, 61 and 42; `Char_Special` 21)
  - [x] 236P (and j236P) cancels into it once the shot is out, for half a level (72 points); refused with less (`pl1e_sp_cancel_ck`, `ashura_take`)
  - [/] The air version (out of a Zankuu Hadouken): he holds still in the Zankuu Hadouken's pose with the Tenma Gou Zankuu's flames on his head and shoulders, 8 ticks (the red of the stock 267 to 274 pasted over the stock 258, without their blacked-out body: sprites 546 to 553, `Char_Special` 36), then glides down in an arc in the teleport's pose (`Char_Special` 37), forward for 623 and back for 421: 24 dots a frame across for LK+HP, 18 for LP+HK (raised from 16 and 12 on the user's word); the fall starts shallow, 4 down (LK+HP) or 3 (LP+HK), and steepens by 1.6 or 1.2 a frame up to 36 or 28 (the user, 2026-12-14: it was a straight slant at 18 or 14 down), and lands into the ground version's slide (`ashura_air_init`, `ashura_air_aura`, `ashura_air_glide`); waiting for the user's look
* [x] 236KK super (Messatsu Gou Rasen)
  - [x] Shorter startup: 25 ticks (was 34; `Char_Super` 10)
  - [x] Usable in the air: he keeps the jump's momentum through the spin; the first unguarded hit holds the opponent at their place to him ("glued") so that every hit lands, and the last hit is a wall bounce (hit row 5c, `bounce_rules[]` in `src/pl_bounce.c`) instead of the flying screen; landing during the wind-up turns it into the ground version, landing during the hits ends them (`gou_rasen_air_move`, `gou_rasen_glue`)
  - [x] The air version hits harder, as it lands only 2 to 4 hits (it combos after j236LK): its rising hits are hit row 5d (10 damage, the ground ones 4) and its last hit, row 5c, does 25 (the ground one 16); on Ryu 2 hits and the last do 45, what the whole ground version does
  - [x] The ground version's last hit cancels into the misogi (22LP or 22HP) for a quarter of a level (36 points), from that hit until his fall ends (not inside its hit stop), even though it sends the opponent into the flying screen: they leave it (the camera and the walls go back to normal), so the dive finds them; he vanishes in vertical lines over his own pose, as out of the Zankuu Hadouken
* [x] 236PP (Messatsu Gou Shouryuu)
  - [x] First uppercut hit row (`0x49`, `data/hit_dt1e.c`) launches steeper (`0x1e`, power `9`, up from `0x18`, power `4`) so it does not drop against airborne opponents.
* [x] Shun Goku Satsu (LP LP 6 LK HP)
  - [x] Faster travel: 18 dots a frame (was 10, originally 3.5; `SG_SPD`, `src/s_pl1e.c`), so it crosses the screen much faster.
  - [x] AI macro in `shungoku_ck` (`src/s_pl1e.c`): CPU Akuma can trigger Shun Goku Satsu with 3 gauge levels when the opponent is free and alive.
  - [x] Fully invincible from the command to the end: nothing hits or throws him
  - [x] Usable in the air: a straight line at his height (no fall), which catches an opponent in the air or on the ground; as the screen goes dark both are put on the floor and it ends as on the ground; a miss falls from the end of the line
* [x] 623PP
  - [x] Make it cancellable into supers
* [/] 623P follow-up (SFV Akuma's V-Trigger 1 slam): 22P after the last hit of the Gou Shoryuken, when that hit connected and the side has the gauge; as soon as it is taken Akuma vanishes in vertical lines (Strider's Vajra teleport), appears right above the opponent, turns over and drives his fist straight down onto them, which slams them down (`followup_ck` and the shoryuken's sub-states 5 to 11, `src/s_pl1e.c`; from the vanish to the hit 18 ticks)
  - [/] 22P cuts the launch short (a rule of the move, so that the strike is seen): when the vanish starts, the opponent's upward speed is capped so that at the strike their feet are no higher than 245 dots under the top of the stage (never aimed lower than 100 dots above the floor); a 22P on an opponent already higher sends them down (`fu_cut_launch`)
  - [x] The strike is an overhead (the user, 2026-12-12): hit rows 5a and 5b of `data/hit_dt1e.c` have `A_HI`, as his 6HP has, so a standing guard is the only guard on the ground; in the air back alone guards it, as it does every hit
  - [x] Cancelled into an air hyper (236PP or 236KK) on its hit, it leaves him the ordinary gravity of a fall; before, the hyper took the height between the two fighters for his gravity and he flew off the top of the screen (`fu_start`, `fu_dx` and `fu_dy` of `PL1E_LOCAL_W`, `src/s_pl1e.c`)
  - [x] 22LP: a hard knockdown (hit row 5a, reaction 21); costs a quarter of a level (36 of 144 points)
  - [x] 22HP: a ground bounce, then a hard knockdown (hit row 5b, `bounce_rules[]` in `src/rules/bounce_rules.h` and `hard_down_rules[]` in `src/rules/hard_down_rules.h`); costs a third of a level (48 points); the bounce rises the default 8 dots a frame: the opponent lands 44 ticks after it, and Akuma is free 29 ticks after it, so that he can dash (66) and 2HP before they land (2HP connects 39 ticks after the bounce, 5 ticks to spare)
  - [/] New sprites, the user's redrawn body (`data/sprites/char_1e/misogi_coil.png`, `_turn`, `_pitch`, `_dive`, `_legs`, `_knees`, `_kneel` and `_lift`, each with an `_alt` mask, `image` items of `data/sprites/char_1e.txt`, sprites 525 to 532), waiting for the user's look: the Gou Shoryuken plays its stock sprites again; coil, turn and pitch are the wind-up (`Char_Special` 29, 8 ticks with the reappear lines), the dive is held to the floor (30 and 33), the fist on the floor, the legs and the knees are the landing (31, 8 ticks), the kneel, the lift and two stock stance sprites the get-up (32, 19 ticks): 27 ticks from the landing to neutral (was 43)
  - [/] The teleport instead of the chase (Strider's Vajra vanish and reappear, in vertical lines instead of slanted ones; sprites 541 to 545, `compose` items with the `stripes` step, `Char_Special` 34 and 35 and the wind-up's first frames; vanish 4 ticks, gone 4, reappear and wind-up 8; invisible and unhittable while gone; he reappears 110 dots above their feet and keeps that place while he winds up; the drop is 3 ticks to the strike at their chest, and on the way down his fist sinks to 40 dots above their feet; the reappear is clamped by the walls and 120 dots under the top of the stage, the Homing Warp's way, and when that still leaves him lower than a head over them, the dive starts from above them), waiting for the user's look
  - [/] Impact effect after the user's reference (Shin Akuma's diving punch in Capcom vs SNK 2), a picture only (`src/pls1e_05.c`, bead 9cu.3), now the user's hand-drawn fire (`data/sprites/char_1e/misogi_fx_1.png` to `_8.png`, sprites 533 to 540, drawn in the empty palette line 7 that the code fills with the fire's seven colours): when Akuma lands from the dive (only after an unblocked hit) the streak, the floor ring, the ignition, the column, the flare, the breakup and the embers play in front of the fighters at his fist on the floor, 15 ticks, with a quake (level 1 for 22LP, 2 for 22HP); the fire is the same size for 22LP and 22HP
  - [] Damage, timings and the dive's speed are first values, not tuned
- 6+HK (Hop Kick) (move editor)
  - [x] Launch Angle (0..31) 24 to 5 (move editor)
  - [x] Knockback Power (0..15) 10 to 5 (move editor)
  - [x] frame 7, atk box (box 0x48): x -31 to -35, y -51 to -61, width 36 to 40, height 13 to 23 (move editor)
  - [x] Pull on Grounded Hit/Block (EX_PULL) off to on (move editor)
- 6+HP (Zugai Hasatsu) (move editor)
  - [x] frame 2: Duration (ctr) 6 to 3 (move editor)
  - [x] frame 3: Duration (ctr) 6 to 3 (move editor)
  - [x] frame 4: Duration (ctr) 4 to 2 (move editor)
  - [x] frame 5: Duration (ctr) 4 to 2 (move editor)
- [x] Tenma Kuujinkyaku (j236K) pressed too low no longer costs him the jump's attacks and air special (`kuujin_ck`, `src/s_pl1e.c`)
