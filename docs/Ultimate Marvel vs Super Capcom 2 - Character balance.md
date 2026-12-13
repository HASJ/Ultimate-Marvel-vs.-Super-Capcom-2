# Capcom

## Ruby Heart

- [] Gamma assist
  - [] Make it buff the characteristic that the active character lacks the most, which can be buffed up to three times and lasts 10 seconds but the timer does not restart once the buff reaches level 3, having to start at level 0 once its timer is up
    - [] Speed boost
      - Zangief, Hulk, Juggernaut, Colossus and other slow chars
      - Level 1 buff = 0f startup + -1f recovery + 15% movement speed
      - Level 2 buff = -1f startup + -2f recovery + 25% movement speed
      - Level 3 buff = -2f startup + -3f recovery + 35% movement speed
    - [] Defense boost
      - Zoners or low health characters, such as Blackheart, Strider, Magneto, Dhalsim, etc.
    - [] Damage boost
      - Everyone else
      - Level 1 = +10% damage
      - Level 2 = +25% damage
      - Level 3 = +40% damage
- [] Beta assist
  - [] Make it function more consistently in the corner

## Jill

- [] Zombie summon
  - [] Able to summon sequentially, cancelling summon into summon without recovery, up to three times
    - [] Cannot summon both human zombie types at the same time
    - [] Can repeat a summon zombie once
      - Examples:
        - Dog, dog, crow
        - Crow, dog, crow
        - Fire zombie, crow, crow
      - [] Except for human zombies
  - [] Crow causes a hard knockdown against airborne enemies on hit
  - [] Fire zombie is unblockable against airborne enemies
- [] Grenade Launcher
  - [] Faster projectiles
  - [] Goes the full distance without needing to hold the button
  - [] Faster recovery
- [] Charging S.T.A.R.
  - LP version
    - []
  - HP version
    - [] Faster charging
    - [] Charged version has faster startup that can combo after 5HK, jMP or jMK
    - [] Charged version causes a hard knockdown
- 5HK
  - [] Wall bounce on hit
- jHP
  - [] Forced ground bounce only against grounded enemy on hit

## Ken

- [x] Make 2LK 2HP more consistent by reducing 2LK's pushback
- [x] 6-way air dash
  - Directions: 4, 1, 2, 3, 6, 9
  - Neutral dashes forward; 7 and 8 don't dash
- [x] Can cancel specials and hypers into dashes and air dashes
  - Only after the move has touched (hit or blocked)
    - A move that whiffs can't be cancelled, and a move cancelled into from a normal that hit counts as whiffing until it touches itself (the Hadouken is the one exception, see below)
  - Shouryuuken has its own window:
    - Never on whiff, in any version: ground or air, LP or HP
    - 623LP: until Ken leaves the ground
    - j623LP: only in the first half of the rise
    - 623HP and j623HP: from the first hit's touch until the frame before the second hit starts; the LP limits don't apply
      - Both have three hits. Counted from the move's first frame, with no hit stop: 623HP hits from frames 3, 5 and 9 (the third stays out to frame 34), so its window is frames 3 to 4; j623HP hits from frames 5, 9 and 11 (the third stays out to frame 34, the end of the rise), so its window is frames 5 to 8. A hit stop in the window adds its frames to it
      - The code names the hits by their attack rows (atck_no, rows of hit_dt_27), not frames: 55, 56 and 57 on the ground, 56, 57 and 57 in the air. The start frames carry no attack box (rows 52 on the ground, 80 in the air)
    - A first hit that missed leaves no window at all
  - [x] Cancelling a special into a dash costs 33% gauge units (a third of a level) on hit and three times that, 100%, when blocked
  - [x] Cancelling a hyper costs 100% gauge units, on hit or blocked
  - [x] At most three dash cancels per combo and one per block string
    - Counted apart; each count starts again when its combo or block string ends
    - A Hadouken (ground or air) cancelled outside both (the shot is out and hasn't touched, no combo or block string under way) costs the on-hit 33%
      - It counts in the combo its shot starts when the shot hits, and as the block string's one when the shot is blocked
      - It isn't counted if the shot is gone (it hit nothing or left the screen) with neither under way
  - [x] At most three Hadoukens in a row dash-cancelled on whiff
    - Only dash cancels count and are refused here: cancelling a Hadouken into a special or a hyper is not limited by this row (a Hadouken into a Hadouken has its own limit, below)
    - The row ends, and the count goes back to zero, only when Ken recovers from a Hadouken without cancelling it; hits and blocks in between and time do not clear it
- [x] 623LP launches higher and soft knockdowns
- [x] Hadouken (ground and air) is cancellable into specials, hypers and dashes from the moment the shot is out
  - [x] At most three Hadoukens (ground or air) chained into each other in one combo, and three in one block string
    - The cancel of the third into a fourth Hadouken is refused, which ends the corner Hadouken loop; cancels into other specials, hypers and dashes are unchanged
    - A Hadouken started any other way (from neutral, a normal or a dash) starts a new row; each count starts again when its combo or block string ends
    - Not counted: a Hadouken cancelled into one while neither a combo nor a block string is under way
- [x] 623HP causes a hard knockdown
- [x] Air tatsu (j214K) has no landing recovery
- [x] Air dashes show a flame behind Ken, opposite the dash direction
  - [/] Uses his Shinryuuken fire, turned to point against his motion
- [x] 5HK launches into a soft knockdown, and wall bounces if the opponent reaches the wall

## Akuma

- [x] 6HP
  - [x] Make it cancellable
- [/] 6HK
  - [x] Decrease recovery
  - [x] Normal cancellable
    - [x] Allow only once per combo
- [/] j236LK
  - [x] Make it jump cancellable
    - [] Actions can be taken afterwards even during a normal jump
    - [] Can cancel the jump's rising momentum with superhop (pressing `2`)
  - [x] Allow player to control its angle of descent with 4 or 6 after pressing LK
    - [x] j236LK4 goes down in a shallow angle, almost directly below Akuma
    - [x] j236LK6 goes in a wide angle, hitting almost fullscreen
    - [x] Any other direction results in its default trajectory
  - [x] Drags an airborne opponent down with him: from the hit on they keep their place to Akuma (held at the screen's wall, Akuma with them) and the dive hits them only once; when they reach the floor, or he lands, they land into a hard knockdown (no ground recovery). A grounded opponent takes an ordinary hit, and a guard is not dragged (`kuujin_drag`, `src/s_pl1e.c`)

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
  - [x] Cancels into the Ashura Senkuu for half a level (72 of 144 points), as 236P does; refused with less; the teleport out of the air starts on the floor for now (its animation is to be tuned later)
  - [x] No ground bounce (the user, 2026-12-13): its two rows are out of `bounce_rules[]` in `src/pl_bounce.c`
* [x] 623PP, 421PP, 623KK, 421KK (Ashura Senkuu)
  - [x] Shorter startup: about 14 ticks to the slide instead of 24 (whole move 58, 30, 51 and 32 ticks, was 68, 40, 61 and 42; `Char_Special` 21)
  - [x] 236P (and j236P) cancels into it once the shot is out, for half a level (72 points); refused with less (`pl1e_sp_cancel_ck`, `ashura_take`)
* [x] 236KK super (Messatsu Gou Rasen)
  - [x] Shorter startup: 25 ticks (was 34; `Char_Super` 10)
  - [x] Usable in the air: he keeps the jump's momentum through the spin; the first unguarded hit holds the opponent at their place to him ("glued") so that every hit lands, and the last hit is a wall bounce (hit row 5c, `bounce_rules[]` in `src/pl_bounce.c`) instead of the flying screen; landing during the wind-up turns it into the ground version, landing during the hits ends them (`gou_rasen_air_move`, `gou_rasen_glue`)
* [x] Shun Goku Satsu (LP LP 6 LK HP)
  - [x] Faster travel: 10 dots a frame (was 3.5), so that its 40 ticks cross the whole visible screen
  - [x] Fully invincible from the command to the end: nothing hits or throws him
  - [x] Usable in the air: a straight line at his height (no fall), which catches an opponent in the air or on the ground; as the screen goes dark both are put on the floor and it ends as on the ground; a miss falls from the end of the line
* [x] 623PP
  - [x] Make it cancellable into supers
* [/] 623P follow-up (SFV Akuma's V-Trigger 1 slam): 22P after the last hit of the Gou Shoryuken, when that hit connected and the side has the gauge; as soon as it is taken Akuma vanishes in vertical lines (Strider's Vajra teleport), appears right above the opponent, turns over and drives his fist straight down onto them, which slams them down (`followup_ck` and the shoryuken's sub-states 5 to 11, `src/s_pl1e.c`; from the vanish to the hit 18 ticks)
  - [/] 22P cuts the launch short (a rule of the move, so that the strike is seen): when the vanish starts, the opponent's upward speed is capped so that at the strike their feet are no higher than 245 dots under the top of the stage (never aimed lower than 100 dots above the floor); a 22P on an opponent already higher sends them down (`fu_cut_launch`)
  - [x] The strike is an overhead (the user, 2026-12-12): hit rows 5a and 5b of `data/hit_dt1e.c` have `A_HI`, as his 6HP has, so a standing guard is the only guard on the ground; in the air back alone guards it, as it does every hit
  - [x] 22LP: a hard knockdown (hit row 5a, reaction 21); costs a quarter of a level (36 of 144 points)
  - [x] 22HP: a ground bounce, then a hard knockdown (hit row 5b, `bounce_rules[]` and `hard_down_rules[]` in `src/pl_bounce.c`); costs a third of a level (48 points); the bounce rises the default 8 dots a frame: the opponent lands 44 ticks after it, and Akuma is free 29 ticks after it, so that he can dash (66) and 2HP before they land (2HP connects 39 ticks after the bounce, 5 ticks to spare)
  - [/] New sprites, the user's redrawn body (`data/sprites/char_1e/misogi_coil.png`, `_turn`, `_pitch`, `_dive`, `_legs`, `_knees`, `_kneel` and `_lift`, each with an `_alt` mask, `image` items of `data/sprites/char_1e.txt`, sprites 525 to 532), waiting for the user's look: the Gou Shoryuken plays its stock sprites again; coil, turn and pitch are the wind-up (`Char_Special` 29, 8 ticks with the reappear lines), the dive is held to the floor (30 and 33), the fist on the floor, the legs and the knees are the landing (31, 8 ticks), the kneel, the lift and two stock stance sprites the get-up (32, 19 ticks): 27 ticks from the landing to neutral (was 43)
  - [/] The teleport instead of the chase (Strider's Vajra vanish and reappear, in vertical lines instead of slanted ones; sprites 541 to 545, `compose` items with the `stripes` step, `Char_Special` 34 and 35 and the wind-up's first frames; vanish 4 ticks, gone 4, reappear and wind-up 8; invisible and unhittable while gone; he reappears 110 dots above their feet and keeps that place while he winds up; the drop is 3 ticks to the strike at their chest, and on the way down his fist sinks to 40 dots above their feet; the reappear is clamped by the walls and 120 dots under the top of the stage, the Homing Warp's way, and when that still leaves him lower than a head over them, the dive starts from above them), waiting for the user's look
  - [/] Impact effect after the user's reference (Shin Akuma's diving punch in Capcom vs SNK 2), a picture only (`src/pls1e_05.c`, bead 9cu.3), now the user's hand-drawn fire (`data/sprites/char_1e/misogi_fx_1.png` to `_8.png`, sprites 533 to 540, drawn in the empty palette line 7 that the code fills with the fire's seven colours): when Akuma lands from the dive (only after an unblocked hit) the streak, the floor ring, the ignition, the column, the flare, the breakup and the embers play in front of the fighters at his fist on the floor, 15 ticks, with a quake (level 1 for 22LP, 2 for 22HP); the fire is the same size for 22LP and 22HP
  - [] Damage, timings and the dive's speed are first values, not tuned

## Bison

- [] Randomly, display his name as "Bipson"
- Gameplay redesign is to take the Psycho in Psycho Power to it's ultimate limits
  - Jump scare teleports
  - Horizontal vanishing ground and air dash
    - Inspired by Slayer and SF5 Bison
    - Unwiedly, the player has to be intentional on what he wants to do
      - Holding '6' or Dash determines how far Bison will appear from the initial spot
      -

## Strider

- Can cancel even normal double jump rising momentum with superhop (pressing `2`)
- 5HP
  - [x] Jump cancellable on hit: `8` gives a normal jump, a super jump input (`2` then `8`) a super jump
  - [x] Change Launch Angle to 31
- [] j236x
  - [] Allow Strider to move and attack after the special move
- 236LP
  - [] Reduce startup
  - [] Reduce recovery
- 236HP
  - [] Reduce startup
  - [] Ground bounce on hit
  - [] Reduce recovery
- 623LP
  - [x] Special cancellable
  - [] Reduce startup
- 623HP
  - [] Full screen
  - [] Hard knockdown on hit
  - [] Special cancellable
- 214LK
  - [x] Massively reduce startup
  - [x] Jump cancellable on block
    - [x] Jump has superjump properties (steering) but very low height
  - [x] Tracks/homing but does not follow to superjump height
- 214HK
  - [x] Ground bounce
  - [x] Massively reduce startup
  - [x] Massively reduce recovery
  - [x] Tracks/homing everywhere and as an assist too, even outside of the screen e.g. Storm flying upwards from the top of the stage
- 421x
  - [x] Reduce recovery
  - LK/HK versions
    - [x] Allow move (air steering) and attack after reappearing
    - [x] Turn towards the opponent's direction
- 214P (Wall cling stance)
  - [] Allow acting much faster after clinging to the wall
  - [] 46 (Wall change)
    - [] Speed up
- 46P (Formation B - Robot Summon)
  - [x] Reduce recovery
  - [x] 46P (Formation B - Robot Launch)
    - [x] Reduce recovery
    - [x] Allow it to be cancelled, as soon as the robot is launched, into 214P but instead of backwards, Strider goes to the wall he is facing
- 236LK
  - [x] Reduce recovery
- 236HK
  - [x] Reduce recovery
  - [x] Soft knockdown on hit
- 46LK
  - [x] Massively reduce recovery
  - [x] Hard knockdown on hit
- 46HK
  - [x] Bird drops bomb where the opponent is standing (instead of just in the corner)
  - [x] Reduce recovery
  - [x] Hard knockdown on hit
- 22x
  - [x] Same animation as 421x
  - [x] Homing
  - [x] Very low recovery
  - [x] Always facing the enemy on reappearance
  - [x] Can be used while airborne
  - [x] Each button has a different position relative to the opponent
    - [x] LP = UpLeft of the opponent
    - [x] HP = UpRight of the opponent
    - [x] LK = DownLeft of the opponent (on the ground, Strider appears at 421K height)
    - [x] HK = DownRight of the opponent (on the ground, Strider appears at 421K height)
    - Costs 50% gauge units
- 236KK
  - [x] Reduce recovery, allowing Strider to move while the animals are out

## Morrigan

- Ground throw
  - HP
    - [x] Causes a ground bounce
  - HK
    - [x] Causes a wall bounce
      - Her arm carries the opponent to the edge of the screen before letting go, so the wall is reached from the middle of the screen
  - Same damage as before, taken once. The bounce counts as the combo's ground or wall bounce
  - A throw's release (`caught_blow`, `src/pl_main.c`) flies the victim on its own and never passes through the bounce system, so `caught_blow_init` calls a hook, `pl_bounce_on_catch_release` (`src/pl_bounce.c`), that hands the victim of a throw listed in `catch_bounce_rules[]` to the hit state and starts the bounce
  - Her air throw and Vector Drain release another way (`caught_slam`) and are unchanged
- 5HP
  - [x] Has enough hitstun that Soul Drain can combo at max range
    - A 5HP hit on a grounded opponent holds them 27 frames longer: at its tip, 5HP cancelled into `236HK` combos with exactly 2 frames to spare (26 frames gives 1). The slower `236LK` does not combo from the tip
    - [x] Only when 5HP is the first normal of her ground chain. A 5HP she chained into from another normal gives the ordinary hit stun
      - `j.HK`, land, `5HP`: extended. `j.HK`, land, `2LK`, `5HP`: ordinary. The combo's hit count does not matter
      - The attacker's `nml_chained` (`include/pl_work.h`) is written as each normal starts (`pl_nml_atck_ck`, `src/pl_act.c`): 1 when it was cancelled into from another normal
      - With the ordinary stun, `2LK`, `5HP`, `236HP` combos against the wall with 1 frame to spare and misses by 5 frames in the middle of the screen; `2LK`, `2MK`, `5HP`, `236HP` misses by 5 frames at the wall and 11 in the middle. Each chained normal pushes the opponent further, and the shot has further to fly
    - Hit data has no hit stun number (the stun is the length of the victim's damage animation), so a hit row's first spare byte is now `stun_add` (`include/pl_data.h`): the frames a grounded victim's damage animation is held on its last frame (`dm_zuri`, `src/pl_dmg.c`; `dm_zuri_move`, `src/pl_dm.c`). It is 0 on every other row of every character. Blocks, air hits, throws and chained normals do not read it
    - The move editor shows it as "Extra Hit Stun"
- 2HP
  - [x] Increase the enemy-facing side of its hitbox by 20%, for more consistency
    - Its attack box reaches 8 dots further forward (44 to 52 dots wide, +18%); the box's numbers allow steps of 2 dots a side, and the next one is +23%
    - 2HP has its own box now (hit box 126), so the other moves that used the old one are unchanged
- 5HK
  - [x] Causes a wall bounce, only on hit against an airborne opponent
    - An airborne opponent is flown to the wall and bounces off it (`bounce_rules[]` with `need_air`, and `launch_rules[]`, `src/pl_bounce.c`)
  - [x] Launches a grounded opponent into the air at launch angle 31. Not a super jump launch: Morrigan does not follow
    - Hit row 05 of `data/hit_dt03.c`: reaction `BU_O`, vector 31, power 10 (the opponent peaks about 290 dots up and is in the air about 39 frames), 60 frames before air recovery. Damage and guard are unchanged
  - [x] The 30 degree Soul Fist combos after it: 5HK cancelled into `214LP`, from point blank up to a distance of about 130 dots between the two characters
  - [] The 60 degree Soul Fist combos after it
    - It does not, at any distance or power: at angle 31 the opponent drifts away about 3.8 dots a frame, the 60 degree shot moves 5 across, and by the time it is under them it has climbed past. The frames show it pass just behind the opponent at head height
    - Past about 130 dots the 30 degree shot misses as well: the opponent has landed before it arrives
- 6HK
  - [x] Soft knockdown
    - The move ends in it through the last hit's bounce. Hits 1 to 3 stay ordinary hit stun: as soft knockdowns the first one drops the opponent and the other three miss
  - [x] Only its last hit causes a very shallow ground bounce
    - `bounce_rules[]` (`src/pl_bounce.c`) row for hit row 16 (`pl03_at_fwd_hk_last`), bounce height 2.00 against 8.00 for the other ground bounces: the opponent rises about 14 dots for about 12 frames. It counts as the combo's ground bounce
  - [x] The last hit can be cancelled into `2HP` or into a ground special or hyper
    - Only after the last hit has hit (not guarded, not whiffed), and until her hop lands. `2HP` needs the stick down: HP alone gives nothing
    - `2HP` pressed up to about 12 frames after the last hit still reaches the opponent
    - The hop has her in the air, so the cancel puts her on the ground at once, from at most about 30 dots up (`pl03_com_ck`, `src/s_pl03.c`)
  - [x] No dash cancel
    - Not even the first two frames' dash cancel that every normal has (`pl_nml_atck_kara_ok`, `src/pl_main.c`)
  - Damage, hit count, startup and recovery are unchanged
- [x] 6-way air dash
  - Her original Up, Forward/Neutral and Down air dashes
  - [x] Plus UpBack, Backwards and DownBack air dashes
    - These have the same movement arcs as their opposite direction counterparts
    - [x] The Backwards air dash is slower, at 60% of the forward dash's speed
    - Back is the stick held away from the way she faces when the dash starts (a few frames after the buttons); she keeps facing the same way
    - Put in with two punches and the stick, or by tapping forward or back twice in the air
- [x] Three air dashes while in the air
  - A fourth press gives an air normal. A character who enters by tag or assist still has none on the way in
  - [x] An air dash cancels into another air dash
    - A fresh dash input (two punches, or the double tap) during an air dash starts the next one at once, in the direction the stick shows, the same direction included. Each counts as one of the three
    - From the first tick she moves, about 6 ticks after the press: a press during the dash's start-up hover is ignored and does not spend a dash. Punches held from the first dash do not start a second
    - Hers only (`pl_air_dash_ck`, `src/pl_com.c`): every other character's air dash is as before
    - The down dashes still end at the floor, and near the floor the press gives an air normal, as before
- Soul Fist
  - [x] Dash cancellable
    - All six shot moves: `236P`, `214P` and `236K` on the ground, `j236P`, `j214P` and `j236K` in the air. From the tick the shot is out to the end of the move, no gauge cost, no hit needed, and the shot keeps flying (`shot_dash_ck`, `src/s_pl03.c`)
    - [x] On the ground, into any dash by the stick: forward or neutral gives the ground forward dash, back the ground back dash, up the up air dash (her aerial Up+Dash arc), up-back the up-back air dash
      - An air dash out of a ground move does not count as one of the jump's three: she has three left after it
    - [x] In the air, into an air dash in any of the six directions, each counting as one of the three. With none left, or too close to the floor for an air dash, there is no cancel
    - The input is the game's own dash input: both punches pressed (a fresh press: punches held since before the shot do not count), or the double tap. The dash keeps the direction of the press even if the stick is let go
    - [x] A dash cancel frees her next shot: she can fire again at once, though the earlier shot still flies and though she already did an aerial one this jump. Without a cancel the limits are as before (one shot of hers in flight on the ground; the aerial ones once a jump unless super jumping). The aerial ones still cannot start close to the floor
      - A shot remembers the count of cancels at its start (`shot_gen`), so the end of an old shot does not free a newer one's flag
    - The aerial moves can start from about the eleventh tick of the air dash she cancelled into. The sequence `236P` > up dash > `j214P` > up-back dash > `j236P` > down-back dash > `j236LK` > down dash > `j236P` works
      - After a down dash the next `236` has to start within about 11 ticks: the dash's down on the stick is the motion's first step, and the game keeps a half-read motion only 12 to 17 ticks. A down dash also drops her fast, and the aerial moves need about 140 dots of height
    - [x] Three dash cancels a combo (`PL03_SHOT_DASH_COMBO_MAX`): `2LK`, `5HP`, `236HP`, forward dash cancel looped into itself
      - A cancel out of any of the six moves counts when it is made while her combo count is above 0, ground and air together, whatever dash it goes into. The fourth is refused and the move plays to its end. The count starts over when the combo ends
      - Out of a combo there is no limit, and a cancel made before the first hit lands does not count. The Shadow Blade `623LP` cancel is another rule and is not counted
      - The count is in her local work, which a tag-in clears: tagging out and back in during one combo gives three more
    - Not for a computer-controlled Morrigan
  - Recovery stays at 35 frames on the ground: with the dash cancel it does not need to be lower (ruling of 2026-12-02, which withdrew the planned "lower recovery")
- Shadow Blade
  - [x] Both strengths cause a soft knockdown
    - Ground and air versions: no air recovery, and the opponent can recover on the ground. It was a hard knockdown
  - [x] Can be done in the air
    - The game already had it (`j623P`, once a jump unless super jumping, not close to the floor): nothing changed
  - [x] LP Shadow Blade (`623LP`) can be dash cancelled
    - Three-frame cancel window, the first being the frame before the move becomes active: frames 3, 4 and 5 of the move
      - [x] First frame: the enemy isn't hit, no dash comes out, Morrigan is left airborne and can act one frame after the cancel
      - [x] Second frame: Morrigan does a grounded dash
        - The move stands still during its hit stop on this frame, so a press at any time in the hit stop gives the grounded dash
      - [x] Third frame: Morrigan does an air dash
    - [x] Costs 25% gauge units
      - 36 points, taken when the cancel happens; with fewer there is no cancel
    - Ground LP only; no hit is needed. The input is the dash button, both punches, or a double tap
- New moves
  - [x] `214P` Diagonal Soul Fist
    - LP aims at 30 degrees
    - HP aims at 60 degrees
      - [x] Causes a soft knockdown on hit
        - The 60 degree shot has a hit row of its own (4d, `pl03_at_dsoul_h`, a copy of the Soul Fist's row 37) so that `soft_down_rules[]` (`src/pl_bounce.c`) can single it out; damage and the rest of the hit are the same. The Mirror Image's twin of `236HP` is the same shot and knocks down as well
        - The shot starts at her raised hand and climbs 11 dots a frame, so it passes over a standing opponent at every distance: it hits airborne opponents
    - Ground only. Same damage, hit data and timing as Soul Fist (startup 16, active 1, recovery 35); the shot keeps `236LP`'s or `236HP`'s speed along its angle
    - The shot's sprite is turned to its flight; its hit box is not turned
    - A shot that leaves the screen through the top frees the next Soul Fist, as one that leaves sideways does
    - `63214P` (Vector Drain) is checked before it, and `41236P` still gives Soul Fist
    - [x] Her sprite aims before firing: in the swing, firing and recovery frames (sprites 577 to 581) her upper body is turned to the angle at the hip; the two wind-up frames and the two return frames stay as they are
      - The turned sprites (943 to 952) come from the recipe `data/sprites/char_03.txt`; `docs/SPRITE_TOOLS.md` says how they were made
  - [x] `j214P` Horizontal Aerial Soul Fist
    - [x] Same speeds as the grounded versions
    - [x] Rotate her aerial Soul Fist sprite to match the aim
      - Her whole sprite is turned 30 degrees while the move plays, about a point 40 dots above her feet: the arm of the aerial pose points about 30 degrees down, so this makes it level. She is upright again when the move ends, however it ends
    - Same damage, hit data, animation and timing as the aerial Soul Fist (startup 11, active 1, recovery 44)
  - [x] `236K` Soul Drain
    - Fires a Soul Fist with a slow startup that drains 25% meter from the opponent on hit
      - Startup 26 (the Soul Fist's 16 plus 10), active 1, recovery 35; same damage, hit data and shot speed as the Soul Fist of that strength
      - On a hit that is not blocked, the opponent's side loses 36 gauge points (a quarter of a level of 144), or what it has if that is less, and Morrigan's side gains what was taken, up to a full gauge. A blocked shot takes nothing
    - LK is horizontal and slow: `236LP`'s speed
    - [x] HK is horizontal and fast: `236HP`'s speed. Same pose, startup and recovery as LK
      - It was diagonal, at 45 degrees, until 2026-12-02. No command of hers fires the 45 degree Soul Drain now; the shot stays as the Mirror Image's twin of a grounded Soul Drain, of the same strength
      - The turned body sprites for it (953 to 957 of the recipe) and the animation that used them (21:21) are still in the data, unused
    - Ground only. `236KK` (Darkness Illusion) is checked before it; a Soul Fist or Soul Drain shot in flight stops another
  - [x] `j236K` Aerial Soul Drain
    - Not `j214K`: that command is Shell Kick, which stays
    - Same idea as the grounded one: startup 21 (the aerial Soul Fist's 11 plus 10), active 1, recovery 44, and the same drain
    - LK is diagonal: the aerial Soul Fist's shot and pose
    - HK is horizontal: the Horizontal Aerial Soul Fist's shot and body turn
    - On the aerial Soul Fist's rules: once a jump unless super jumping, and not close to the floor
  - [x] `22PP` Mirror Image (hyper)
    - [x] Costs 1 level
    - [x] The startup uses Morrigan's intro animation, except that Lilith moves to the opposite side of the opponent instead of merging with Morrigan
    - [x] When the hyper is manually cancelled or the meter reaches 0, Lilith merges with Morrigan, regardless of the state she is in (being hit, knocked down, guarding, etc.)
    - [x] Does NOT end if Morrigan is being hit; the meter drain continues as normal
    - Same idea as UMvC3 Morrigan's Astral Vision:
      - Morrigan gets a mirrored copy of herself, always on the opposite side of the opponent's character and at the same distance from it as she is
      - The copy is invulnerable
      - The copy repeats Morrigan's movement and attacks, except hypers, and its attacks deal the same damage
      - The copy's attacks build meter as Morrigan's do, Soul Drain's meter steal included
      - In UMvC3 it ends when Morrigan tags out or uses another hyper, or after 590 frames
    - UMvSC2 differences
      - [x] Does NOT end when Morrigan is tagged out: the meter drain stops, and continues when she tags back in
      - [x] No timer: it has to be cancelled manually with `22PP` on the ground
      - [x] The meter drains at a rate of 1 level every 10 seconds, until it reaches 0, which ends the install
      - [x] Using another hyper ends it as well
      - [x] Each Soul Fist costs 15% gauge units while the install is active
      - [x] The Mirror Image doesn't mirror the angle of a Soul Fist: it fires at the other one
        - `236LP`: the Mirror Image fires a Soul Fist at the 30 degree angle
        - `236HP`: the Mirror Image fires a Soul Fist at the 60 degree angle
        - `214LP`: the Mirror Image fires horizontally, at `236LP`'s speed
        - `214HP`: the Mirror Image fires horizontally, at `236HP`'s speed
        - Aerial Soul Fists, Soul Drains and Aerial Soul Drains follow the same inverted direction logic
    - As built (`src/pls03_mirror.c`, `include/pl03_mirror.h`)
      - The copy is not held at the edge of the screen or of the stage: when the same distance puts it off the screen or beyond the stage's wall it stands there. Its attacks still hit from there, and its shots fly in from off the screen
      - Lilith comes out of Morrigan and flies across to her place in 28 frames, the merge's flight the other way. The same at the start, after a tag-in and when training mode turns the state on
      - While it follows her the copy uses Morrigan's sprites and colours; Lilith's own sprites show only while she flies out of Morrigan and back into her
      - [x] The copy has a position box: the opponent is sandwiched between the two (ruling of 2026-12-02)
        - The copy is always as far beyond the opponent as she is before him, so its box touches him only when hers does. What it comes to: while the copy follows her, her body no longer shoves him. When she walks, dashes or jumps into him he stays where he is and she is held at contact, as against an opponent at a wall
        - The knock-back of her hits, launches, throws and his own movement move him as before, and when he walks into her she is pushed as before
        - Built as that rule in the push between the two point characters (`pl_push`, `src/pl_sub.c`; `pl03_mirror_push_hold`): he keeps only the share of a push that his own movement caused, and she takes the rest. Not while Lilith flies out or back
      - [x] The copy's own attacks deal damage only (ruling of 2026-12-02): its normals and Shadow Blade take the life their hit takes, with the hit's spark and sound, and nothing else. No hit stun, no hit stop, no push back, no launch, wall bounce or knockdown, and no change to the reaction he is already in. Example: with `5HK`, Morrigan's hit launches him and the copy's `5HK` only adds its damage
        - The copy's shots are the exception: its Soul Fists and Soul Drains hit as ordinary shots from his back, with their hit stun and push back, so they push him toward Morrigan
        - Guarded, a body attack of the copy takes its chip damage only: no block stun and no push
        - [x] A damage-only hit counts in the combo and steps the damage scaling (ruling of 2026-12-02). It is scaled at the step the combo is on when it lands, the step of Morrigan's own hit of that frame, and counted after: the pair deals twice her hit's damage, and the hits that follow are scaled two steps further
          - Measured: `623HP` alone hits 5 times for 12, 4, 4, 3, 3 (26); with the Mirror Image it is 10 hits, 12+12, 4+4, 3+3, 3+3, 1+1 (46). `623LP`: 16 alone, 16+16 and 2 hits with it
          - A guarded one is not counted. A lone hit of the copy on a free opponent counts 1 and the count ends on the next frame, as after any hit that leaves no stun
        - It builds gauge as before. One that takes the last of his life knocks him out the ordinary way
        - Built as a mark on the copy's body attacks (`mirror_mark` 3, `MIRROR_MARK_BODY`): `src/hit.c` skips the hit's stop and stun for it and `pl_damage_mirror` (`src/pl_dmg.c`) takes the life
      - The copy also copies her pose and place while she is hit or thrown about. It does not throw, and it does not strike during her hypers or her snapback
      - The snapback is not counted as a hyper: it does not end the install
      - The gauge does not drain during a hyper's freeze; outside it the drain is exact, 144 points in 600 frames
      - The 15% (22 points) is charged on the four Soul Fists (`236P`, `j236P`, `214P`, `j214P`), not on the Soul Drains; without the points she cannot fire
      - The copy's shot comes from its side with the swapped direction; the copy's body keeps her pose
      - Training mode has a character state for it (`MVC2_CS_MORRIGAN_MIRROR`, "MORRIGAN MIRROR" on the CHARACTERS page): on at no gauge cost, or off
      - Not in the move list yet: the list's generator does not see a command kept outside `src/s_pl03.c`

# Marvel

## Sentinel

- Fly/unfly
  - Assist calls during unfly mode costs an additional 25% gauge units
  - Fix the unfly glitch into a move that costs meter to maintain
  - Unfly mode is entered by the command 22+KK
  - Add a badge to signify that unfly is currently on
- HP/2HP
  - Fix the last active frame of the lasers being unblockable

## Magneto

- Hyper-grav
  - It shouldn't be techable or the projectiles should be much faster to balance it out
- Magnetic Blast
  - Add 3f airdash cancellable window 2f after the projectile has been launched

## Rogue

- New super that lets her choose which buff she has active: damage, speed
