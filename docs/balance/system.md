# Battle system

The changes this mod has made to the rules every character plays by. What one character alone got is in that character's file ([README.md](README.md) lists them). The system changes still planned are in [the roadmap](../Ultimate%20Marvel%20vs%20Super%20Capcom%202.md), and how each rule works in the code is in [HOW_THE_GAME_WORKS.md](../HOW_THE_GAME_WORKS.md).

- Markers: `[x]` done, `[/]` done but not satisfactory yet, `[]` open, `[-]` not a priority now
- Gauge costs are in points. A level is 144 points, so 25% is 36, 50% is 72, 100% is 144 and 250% is 360
- [x] F1 > SYSTEM selects life bars, hyper meter and clock independently. Chrome Circuit is the default. Classic keeps the original gauge. Chrome Circuit, Panel Break and After Hours show five glass cells of 144 points each, filled by one body of liquid (`hud_meter_draw`, `ports/port/nl/fight_hud_meter.c`): in each cell it runs along the floor, rises to the top and spills into the next. Its colour is the level's: azure, teal, green, gold and orange for 0 to 4. A gain pours in: a stream falls to what lies in the cell, up to 5 updates in an empty one, and then 15% of what is left comes in an update, at least 0.4 points. The last quarter of a cell turns the colour to the next level's. A spend drops the liquid at once (`hud_liquid_step`, `src/bg_hud.c`) and its colour follows over 10 updates (`hud_colour_step`, `src/bg_hud.c`). After a spend the red trail flashes, holds for 8 updates and drains over 40, or until a refill catches it (`hud_meter_step`, `src/bg_hud.c`). The liquid, the fire and its smoke go on in hit stop and in a hyper combo's freeze and stand still while the fight is paused. At five levels the meter burns (`hud_fire_draw`, `ports/port/nl/fight_hud_fire.c`): the fire catches along the bar in 28 updates. Once meter is spent from five levels it dies in 24, keeping the colour it burned in: its tongues sink, cool from their tips down to dark red and go out into smoke, while the purple aura sinks back into the bar, lets a few last drops go and smokes too (`hud_fire_step` and `hud_smoke_set`, `src/bg_hud.c`; `hud_smoke_draw`, `ports/port/nl/fight_hud_smoke.c`). The smoke is lit by the dying glow at first, with a few last embers in it, then grey, a little warm after the orange fire and a little cool after the aura; it rises, spreads and wears through, and nothing is left of it 104 updates after the spend at the latest. It comes only from where the fire had caught, no two spends smoke alike, and a spend from less than five levels does not smoke; nor does one within 12 updates of the fire catching, whose flames are still too small. Panel Break draws it in flat tones with loose ink strokes, each drawing held and then changed whole, and from 45 updates on, when much wears away between two, the old one goes out under the new over three updates. The meter remembers the last two spends that smoke (`hud_meter_smoke`, `src/bg_hud.c`), so a bar that fills up and is spent again smokes over what is still there. While both are still up, which takes two refills within 104 updates, and when the fire had caught again less than 24 updates after the last smoke began, or loses less than 18 points (a drain) while smoke is up, a dying fire goes out into the smoke that is there. The fire is Psycho Power's purple aura while the opponent's point fighter is in hit or block stun and the side's own is not, and orange, for Phoenix Force, at any other time, neutral and both in stun included (`hud_stun_ck`, `src/bg_hud.c`). The aura is no fire but a lava lamp gone wild (`hud_aura_draw`, `ports/port/nl/fight_hud_aura.c`): heavy violet masses swell out of the bar, neck, part and float, tendrils wind up between them, and balls, specks and lumps of all sizes rise, hop, run together and split. It moves calmly, loops nowhere, is another on each side, stands at most 32 pixels above the cells, and is see-through, so that a fighter's feet can be read behind it. Panel Break has the same liquid in the same motion, cel shaded in flat tones with a gloss and a dark outline. The orange flames rise over 24 updates and the colour, which turns over 16 by way of red, waits until they are half way, so they climb before it turns; in the first quarter of the turn the aura takes the flames' own shapes over (`hud_fire_heat`, `ports/port/nl/fight_hud_fire.c`), and then it swells and rounds them off into its own. On the way back the aura sinks first, and in the last quarter of the turn the orange flames come back out of it at their calm height (`kindle`, `ports/port/nl/fight_hud_fire.c`). Either way takes about 28 updates; a gap in a string makes the height dip, and once it is fully up one of fewer than 12 updates leaves the purple alone, while after a short first hit a shorter one starts to turn it back (`hud_fire_colour_step`, `src/bg_hud.c`). Both run without a fire too, so a bar that fills up in its owner's combo catches in purple. The fire, the aura and the smoke are a display only: they change nothing in the fight. In those three looks a life bar has the arcade bar's colours: the assist type picked at the select at the end by the clock, pink for Alpha, green for Beta and blue for Gamma, running to yellow where the health ends (`bar_fill`, `ports/port/nl/fight_hud.c`), so there is no letter beside a partner's name; an extra assist's own type still spreads over the bar while it is out. The bar drains to its end by the clock, a point in Chrome Circuit and Panel Break, half a circle in After Hours: at 0 health it is empty, above 0 at least 4 pixels of it stay lit (`health`, `ports/port/nl/fight_hud.c`). The portrait beside each life bar is the face from the fighter's painting (`assets/portraits/cutin/life.json`) in the colours worn, over the assist type's flat red, green or blue, and fills its window in the frame (`portrait`, `ports/port/nl/fight_hud.c`); without the paintings' files it is the game's own small picture.
- [x] F1 > SYSTEM selects the character select: Classic (the default), Ribbon, Globe, Spread or Reels, and for the last four a theme (Chrome Circuit, Panel Break, After Hours, or as the life bars). It takes effect the next time a select opens. Each player's cursor moves by the layout of their own screen, in netplay too (`sel_look_step`, `src/sel_look.c`); steps, timing, unlocks and what can be chosen are the same in all five. The new screens show the whole painting in the chosen colour, all three members and their poses (`host_select`, `ports/port/nl/select_draw.c`)
- A second is 60 frames
- None of the new mechanics is used by a computer-controlled side

## Inputs and movement

- [x] Dash with LP+HP on the ground or in the air, super jump with LK+HK, or tag with LP+LK for the first partner or HP+HK for the second
  - [x] Press either button first and hold it until the other lands. By default the presses can be up to 3 frames apart (50 ms). A button held longer won't count toward the pair (`action_pair_ck`, `src/pl_com.c`)
  - [x] In the move editor, **Build → Button Timing…** sets the maximum gap for all characters from 0 (same frame) to 3 frames. Choosing a value saves it to `include/button_timing.h`. Use **Build → Rebuild EXE** to apply it. Counter-tags and dashes during READY keep their own timing
  - For a quick LP → LK chain, release LP before pressing LK. Holding LP and adding LK during startup can tag instead. Once the normal hits or is blocked, staggered presses won't cancel it into a tag
- [x] Charge moves: `3` and `9` count as the `6` of a `[4]6` move, so `[1]3`, `[4]3`, `[1]9` and `[4]9` with the button do it as `[4]6` does (`com_tame_lever`, `src/pl_com.c`)
  - Rolling on from `3` or `9` to `6` gives the button its full time from the `6` (`com_tame_sw`)
  - With the charge ready, `3` and the button give the special instead of the crouching or down-forward attack, as they do after `6`
  - `9` still jumps: a ground move needs the button on the same frame as the `9` or up to 3 frames after it, before the fighter leaves the ground. Unlike with `6` and `3`, the button may land together with the direction
- [x] Charge moves: a `[2]8` move takes `[1]`, `[2]` or `[3]` charged, then `7`, `8` or `9` (`com_tame_lever`)
  - Where one button has a `[4]6` and a `[2]8` move (Hulk's kicks; Jin's, Servbot's and Shuma-Gorath's punches), `[1]9` gives the `[2]8` one once both charges are ready (Shuma-Gorath's Mystic Ray needs 51 frames, the Stare 40) (`pl0d_com_ck`, `src/s_pl0d.c`; `pl1f_com_ck`, `src/s_pl1f.c`; `pl2d_com_ck`, `src/s_pl2d.c`; `pl37_com_ck`, `src/s_pl37.c`)
- [x] PC port: a Dash button (`F`) and a Super Jump button (`V`) of their own, not macros of the two-button shortcuts. The extra buttons of a pad can be given the same two actions
  - Ken's dash cancels out of specials and hypers take the Dash button only, never LP+HP (`capcom/ken.md`)
- [x] A normal can kara cancel into a dash, air dash or super jump during startup, before it hits or is blocked. The early cancel window follows the Button Timing setting (`pl_nml_atck_kara_ok`, `src/pl_main.c`)
  - Morrigan's 6HK is the one normal without it
- [x] A refused command changes nothing. A command is refused when the gauge is empty, its shot is still out or the moment is wrong; the move and the jump under way then go on as if it had not been pressed, and the special of the same motion or the button's own attack comes out where it can. It used to spend the jump's one air special, with every attack left in the jump, or to change the strength of the move under way
  - For everyone, a snapback without gauge (`pl_snapback_ck`, `src/pl_com.c`)
  - The rest is in the characters' files: Akuma, Cable, Colossus, Dhalsim, Doctor Doom, Guile, Hayato, Iron Man, Magneto, Ruby Heart, Silver Samurai, SonSon, Spider-Man, Storm and War Machine; also the computer's M. Bison while he flies
- [x] The camera follows a fighter above the ceiling, so a move that rises from the top of a super jump (Strider's LP Excalibur) stays on the screen. It used to stop 700 units lower (`EYE_TOP`, `include/scr.h`; `scr_y_limit`, `src/scr.c`)
  - The ceiling is where it was: how high a flyer goes and how high a move can start are unchanged (`stage_top`)
  - What drops in from the screen's top edge starts from the higher edge while the camera is up there
  - In training, the grid keeps going by at the usual speed past the ceiling, as if the room had no top (`training_dome_get`, `src/dc/training_dome.c`). It used to stand still on the screen, so a climb up there looked like no movement
- [x] No guard during an air dash. The guard is back on the frame the dash ends
- [x] Dash momentum: a forward dash cancelled with `2` or `3` keeps its speed and slows evenly to a stop in 20 frames, through the crouch, the stand-up and the start-up of the next dash. So a wave dash (dash, `2`, dash, `2`...) moves forward on every frame (`pl_dash_slide_set`, `src/pl_act.c`)
  - [x] Cancelled with `1`, the fighter stops at once
  - The same for every character. Blackheart's step dash has no speed to carry and still stops. Back dashes are unchanged
- [x] Super Hop: holding `1`, `2` or `3` for 5 frames in a row while rising in a super jump eases the rise to a stop over 5 frames. The jump keeps a super jump's steering (`pl_hop_ck`, `src/pl_sub.c`)
  - [x] Works again on each air jump and wall jump chained from a super jump
  - [x] Only once the fighter is 28 dots above the ground
  - [x] 2 second cooldown, counted from the landing after a hop. A tag-in clears it
  - [x] A hit landed in the super jump (not a guarded one) locks the hop until the next rise, the landing, a hit taken or a tag-in, so holding down during an air combo does not stop it
  - [x] Per character, set in the move editor's Character tab: on or off, the minimum height, the frames the stop takes, the steering and the sideways speed limits. Every character has it on, with the same values, and steers a hop as its super jump
  - Not in a normal jump, and not in Felicia's own wall jump

## Round start

- [x] After the entrances, the point fighters can walk, crouch, jump, hold guard and dash on the ground or in the air during the READY and FIGHT calls. Attacks, specials, super jumps and flight unlock when the fight begins (`CTRL_READY`)
- [x] Every round start and every training restart clear the mod's per-fighter state: the hop, dash slide, reverse beat, PDS and PBGC fields of the fighter, from `hop_stop_cnt` to the end of `PLAYER_WORK` (`pl_mod_fighter_init` in `src/pl_mod.c`, called by `pl_work_set` in `src/pl_sub.c`). A leftover timer no longer crosses a restart. A tag or an assist does not clear them

## Guard

- [x] No limit of one air guard per normal jump
- [x] A jump attack or an air special no longer stops the fighter from air guarding later in the same normal jump (`jump_guard_ck`, `src/pl_act.c`)
- [x] In the air, back alone guards every hit. Overheads and lows are a matter of the ground only (`guard_ck`, `src/pl_dmg.c`)
- [x] In the air, a fighter at exactly the same x as the opponent guards with right: the same key starts the guard and keeps it. Left started a guard that only right could keep, so it was dropped again and again, and right started none (`pl_air_guard_req_ck`, `src/pl_act.c`)
- [x] No unblockable incoming setups: a fighter that jumps in (the incoming one, a snapped-in one, the counter-tag's air entries) gets 8 frames of auto guard on its landing frame when it lands holding left or right, or out of an air guard (`pl_entry_land_ck`, `src/pl_main.c`)
- [x] Guard protection: when the first hit of a guard string is an overhead, a low or a crossup, the defender guards every hit from every side and height for that hit's hit stop (`guard_prot_ck`, `src/pl_dmg.c`)
  - Hits guarded while it runs do not start it again
  - A hit taken by the auto guard never starts it
- Pushblock is unchanged, pushblock guard cancel (PBGC) included. How both work is written down in HOW_THE_GAME_WORKS.md, Pushblock
- [x] PBGC frames: when a pushblock ends with guard stun left from a blow guarded during the push, the first move started in the next 10 frames (the push's last frame included) is invincible, to hits and throws, for its first 6 frames (`pbgc_action_ck`, `guard_back_tick`, `src/pl_pbgc.c`)
  - A move is a normal, a command normal, a special, a hyper combo, a throw, a jump, a super jump or a dash; guarding, walking and crouching leave the window open, and being hit or thrown closes it
  - The hit stun bar by the opponent's combo count shows it in violet: it fills during a push that will end in a PBGC and reads PBGC OK in the window
- [x] Red Pushblock (Red Advancing Guard): LP+HP and a kick, where a pushblock could be asked for, costs a gauge level (144), paid when the push starts; with less it is an ordinary pushblock (`guard_back_start`, `src/pl_pbgc.c`)
  - It pushes every opposing fighter on screen, the point and its assists, away from the defender, twice as far as a pushblock: about 707 units on the ground and 270 in the air, over the pushblock's 28 frames
  - The screen's edge still stops a fighter: a cornered defender's Red Pushblock drives the point to the far edge, about 570 units away
  - Its guard wave is red
- [x] The variable counter is refused when the partner it asks for may not come in yet (after a snapback, a double assist call or an active tag), and works when only the other partner waits. It looked at the first partner alone: asking for a waiting second partner took the point off the screen with nobody coming in (`vcounter_ck`, `src/pl_com.c`)

## Assists

- [x] A drop starts at a random point inside the called assist's remaining life and spreads across the bar over 32 frames. The metal frame starts taking on the called type's color after 5 frames (Alpha pink, Beta green, Gamma sky blue), including Up and Down calls. They fade back over 32 frames when the assist leaves or takes point (`gauge_col_set`, `gauge_bloom_draw`, `src/gauge.c`)
- [x] Both assists can be called in one combo
- [x] An assist's hit does not undo a grab: a move that turns its hit into a hold (Weapon X, Good Night Sugar, Crossfire Blitz, Lunch Rush and the others) still takes the opponent when the assist hits between the move's hit and the hold. It ended there as a miss (`pl_sp_catch_ck`, `pl_mate_hit_ck`, `src/pl_act.c`; `catch_hit_ck`, `src/s_pl10.c`)
  - [x] A hyper combo's grab also takes an opponent on the floor when a partner's hit put him there, before the hyper's hit or between it and the hold (the user, 2026-12-24): he is held as if he had stood. Not one whom the attacker himself floored, and no grab of a special move (`pl_floor_catch_ck`, `src/pl_act.c`; `floor_no`, written by `dm_data_set`, `src/pl_dmg.c`). Cammy's Killer Bee Assault takes him up with any of her dives, the last one, the throw's, too (`killerbee_hit_ck`, `src/s_pl24.c`)
- [x] Both assists can be called at the same time. Each then waits at least 3 seconds (180 frames) after it leaves before it can be called again (`pl_assist_out_lockout`, `src/pl_tag.c`)
- [/] Calls during a super jump
  - [x] During a combo, at no cost (`partner_ck`, `src/pl_com.c`)
  - [] Outside a combo, for 25%: not in the code, which still refuses the call
- [x] Calls during a special move, for 25%
- [x] Calls are allowed even when the caller is near or above the top of the screen (`sp_ok_common_ck` skips the `stage_top` check when `allow_fly_screen` is set, and `assist_ok_ck` drops it for `N_SPECIAL`; `src/pl_com.c`)
- [x] Calls during the flying screen
- [x] Assists do not stop their moves when pushed off-screen by a flying screen (`pl_stage_end_ck` skips `team_type == 8`, `src/pl_sub.c`)
- [x] Calls during the caller's own ground or air throw, for 25%. The fighter being thrown cannot call
- [x] Extra assists: Up or Down + Assist calls one of the partner's two other assist types, for 25% more
  - Up gives the first of the other two in the order Alpha, Beta, Gamma, and Down the last
  - The stick is read on the press and for two frames after it, not while the call waits
  - Any other input calls the type picked at the character select, at no cost
- [x] Calls while the caller has unfly on, for 25% more (`UNFLY_ASSIST_COST`, `include/pl_unfly.h`; `partner_ck`, `src/pl_com.c`)
- The costs add up: an extra assist called during a special or a throw is 50%, and 75% with unfly on
- [x] The items that heal or power up (Ruby Heart's power-up, Amingo's bite, SonSon's peach, Servbot's pieces) meet fighters only. An effect with a body, such as a team-mate's Mystic Smash after-images or Rocket Punch fists, no longer takes one and leaves no one with it (`hit_ck_side`, `src/hit.c`)

## Active tag

- [/] Pressing an assist button while that partner is on the screen as an assist hands the control to it, whatever it is doing
  - [x] Costs 50%
  - [x] The point has to be free: not hit, thrown, knocked down, dizzy, tagging or in guard stun, and not while the opponent is in the flying screen. The partner has to be on the screen, unhurt and not leaving
  - [x] The entry spark is blue: the variable counter's spark, tinted, without its green ring
  - [x] The fighter that was on point stays on the screen, and can be hit, for 2 seconds after it reaches neutral. Then it leaves
  - [x] After leaving, it is locked out for 2 more seconds. If the combo is still going it can be called once more as an assist, but not actively tagged back in
  - [x] With both assists called, only one of them can be actively tagged in
  - [x] An assist called later in the same combo can be actively tagged into
  - [x] During a throw: once the thrower can active tag again, a second press tags in the assist it called, for the usual 50%
  - [x] Delayed Assist Tag (DAT)
    - [x] After an active tag or a super tag, press the same assist button again to return control to the previous point while that fighter is still on screen and eligible for an active tag. Each active tag or super tag allows one return (`active_tag_kind`, `change_super_tag`, `src/pl_tag.c`)
    - [x] A counter tag opens no return: the fighter that was hit cannot be tagged back in while it is still on the screen (`active_tag_kind` refuses a fighter in `counter_tag_out_pending`, `src/pl_tag.c`)
    - [x] A press during the point fighter's own super flash is kept until play resumes. The previous point must still be eligible when the flash ends (`pl_active_tag_flash_input`, `src/pl_tag.c`)
    - [x] Returning control costs another 50% meter (`change_active_tag`, `src/pl_tag.c`)
    - [x] The assist that gives control back stays vulnerable on screen for 4 seconds after reaching neutral, 2 seconds longer than an ordinary active tag (`pl_active_tag_out_frames`, `src/pl_tag.c`)
  - [x] Pressed in the point's own hyper combo or snapback before its flash, an active tag or a DAT waits for the flash to be over, as a super tag does (`pl_active_tag_apply`, `src/pl_tag.c`)
  - [x] Super tag: pressing a partner's assist button in the middle of the point's hyper combo, while that partner is off the screen, brings the partner in as the point (`pl_super_tag_ck`, `src/pl_tag.c`, asked from `pl_wait_com_ck`, `src/pl_act.c`)
    - [x] Costs 100%, on top of what the hyper combo cost: not possible with less (`SUPER_TAG_COST`, `change_super_tag`, `src/pl_tag.c`)
    - [x] A press before the hyper combo's own flash, on the frame it starts or during it is kept until the flash is over, as for a Delayed Assist Tag (`hyper_flash_coming_ck`, `pl_active_tag_apply`, `pl_active_tag_flash_input`, `src/pl_tag.c`). The hyper combo therefore always flashes and is paid for before the super tag, and the conditions below are checked again then: with a gauge that pays the hyper combo alone, the tag does not happen. The same goes for a snapback, and for an active tag into a partner on the screen
      - [x] A move that is hit before its flash, or ends without one, drops the press. A press waits at most 90 frames of play for the flash (`HYPER_FLASH_WAIT`, `src/pl_tag.c`)
      - [x] The teleports and rolls that run as hyper combos but cost nothing and never flash (Strider's Warp and Vajra, Psylocke's Ninjutsu, Sakura's Ashura Senkuu, Dhalsim's Yoga Teleport, M. Bison's Warp, Ken's roll, Spiral's Teleport Dance: `hyper_flash_none_ck`, `src/pl_tag.c`) keep no press: the tag comes at once. So it does in the grab that a powered-up heavy attack of Shuma-Gorath's makes after his Chaos Dimension (`power_catch`, `src/s_pl2d.c`) and in the throw that a sped-up punch of Spiral's makes after her Metamorphose (`sp_catch_set`, `src/s_pl31.c`): the hyper combo has flashed and been paid for before them
    - [x] A dead partner's button calls the other partner. Both assist buttons together are the team hyper combo's, not a super tag
    - [x] The point has to be free as for an active tag (not while the opponent is in the flying screen) and in a hyper combo of its own, not a team hyper combo. The partner has to be alive, off the screen, not waiting out an assist or tag lockout, not already called, and not actively tagged out in the same combo (`super_tag_ok`, `src/pl_tag.c`). A partner already on the screen as an assist is an active tag, as before
    - [x] The whole game freezes for 6 frames (`SUPER_TAG_FREEZE`, `include/pl_tag.h`: half the counter tag's) with the camera still and the screen's colours not inverted. Buttons pressed during the freeze are kept as in the counter tag's. The incoming fighter's portrait shows during the freeze (see the counter tag's entry)
    - [x] The partner then runs in from the screen edge behind the point, in view, with its dash animation at twice its walking speed (`SUPER_TAG_RUN_SPEED`, `src/pl_tag.c`), and has full control standing 20 frames after the freeze (`SUPER_TAG_RUN`, `include/pl_tag.h`). It reuses the counter tag's entry (`tag_partner_enter`, `act_change_counter_tag`, `pl_counter_tag_partner_frame`, `src/pl_tag.c`)
      - [x] It can be hit, thrown and pushed from the first frame: the counter tag's invulnerability does not apply (`pl_counter_tag_invuln_ck`, `src/pl_tag.c`). A hit ends the lock
      - [x] Until the control it cannot attack, use specials, throw or call partners. It may block, jump and super jump, which end the run
      - [x] The camera stays on the old point while the partner runs in
    - [x] The old point finishes its hyper combo as a non-point (Spider-Man's Maximum Spider and Cammy's Killer Bee Assault go on for as long as the side's combo lasts: `pl_combo_on_ck`, `src/pl_tag.c`; and Cammy's dives go on when a teammate hits the opponent too, or knocks them down with a hyper combo, while it runs and after it in the combo in which that teammate was tagged out, where a dive that hits a lying opponent whom no teammate floored otherwise ends hers: `killerbee_hit_ck`, `src/s_pl24.c`), then stays on the screen vulnerable for 2 seconds after reaching neutral and leaves, locked out for 2 more seconds, as after an active tag (`change_super_tag`, `src/pl_tag.c`). If its move has a second flash, that one stops the fight for its whole length too, though the fighter is no longer the point (`game_stop_ck`, `src/all_move.c`). It cannot be actively tagged back in the same combo, except by the one Delayed Assist Tag return the super tag opens, as an active tag does (`change_super_tag`, `src/pl_tag.c`). The combo count goes on with the new point
    - [x] It does not use up the counter tag's once-a-match allowance for the partner and does not start the counter tag's wait. The entry spark is the active tag's blue, or gold in a Gold Tag
    - [x] Gold Tag: a super tag out of a hyper combo whose assist button is pressed in one of the first three frames after the hyper combo's flash costs 50% instead of 100%, and its spark is gold (`gold_tag_ck`, `GOLD_TAG_COST`, `GOLD_TAG_FRAMES`, `src/pl_tag.c`)
      - [x] The three frames are the first three displayed frames after the flash. They pass also while the other side stops the game: a press made in them during a tag freeze of the other side's (its counter tag or super tag) is carried out after the freeze as a Gold Tag, and one made after them is an ordinary super tag, however long the stop was (`gold_tag_count`, `src/pl_tag.c`). The extra game step that turbo runs in some frames reads no pad and does not count as a frame, so the window is as long at every speed
      - [x] It has to be a press of that frame, never a kept one: an assist button pressed before the flash or during it makes an ordinary super tag (100%, blue), so mashing through the flash gives no Gold Tag, even when the gauge did not pay the ordinary one (`gold_tag_lost`, `src/pl_tag.c`). A button held down through the flash is no press; one that was down before the hyper combo began, let go in the flash and pressed again in the three frames is one. From the fourth frame on the super tag is an ordinary one
      - [x] With the hyper combo paid, half a bar is enough for a Gold Tag and not for an ordinary super tag (`super_tag_ok`, `src/pl_tag.c`)
      - [x] Not out of a snapback, whose flash opens no window (`pl_gold_tag_set` is called for the hyper combos' flashes alone, `src/pl_sub.c`). In a hyper combo with two flashes each one opens a window
      - [x] In a delayed hyper combo the window follows the delayed one's own flash. But the partner it replaced is still leaving the screen for about 20 frames then, and no super tag is possible until it has left, so out of a delayed hyper combo only an ordinary super tag can be done (`super_tag_ok`, `src/pl_tag.c`)
      - [x] Everything else is the super tag's: a dead partner's button calls the other partner, the freeze, the run, the portrait, the return and the lockouts. Active tags, Delayed Assist Tags, counter tags and team hyper combos have no Gold Tag

## Counter-tag

- [x] Tagging while the point fighter is being hit brings the partner in, and the fighter that was hit stays in the combo for the player to protect
  - [x] Back + LP+LK for the first partner, Back + HP+HK for the second. The stick picks where the partner comes from
    - DownBack: along the ground
    - Back: at the incoming height
    - UpBack: at super jump height
  - [x] Costs 250%
    - [x] 100% during the first 10 seconds (600 frames) of the opening round, counted from the moment the players get control
  - [x] Each team member can be counter-tagged in once a match
  - [x] The team cannot counter-tag again for 180 frames after the partner has control
  - [x] Not while the fighter is held by a throw or any other capture, through the hold and the float or fall after it until it recovers. Not while the opponent's point is in the flying screen or a hyper's freeze
    - [x] Except Magneto's Hyper Grav: from the magnet's hit through the hold and the drag, the held side may counter-tag. The partner comes in and is the point. The held fighter stays caught until the magnets let go, then leaves as any tagged-out point does
    - [x] Hyper Grav's hold cannot be mashed out of: it always lasts its 64 frames
- [x] The entry, counted from the activation (`COUNTER_TAG_*`, `include/pl_tag.h`)
  - [x] Frames 0 to 12: the whole game freezes with the screen's colours inverted. The camera stands still
    - Buttons pressed during the freeze are kept (the stick is not) and come out on the first frame after it, so the attacker's next chain link, special or jump cancel still happens. A button held through the freeze is not counted twice
    - The incoming fighter's own portrait, the picture the game shows beside a hyper combo's flash, shows on its player's side of the screen for the freeze, a third of the screen's height, with the slanted edge it has toward the middle, and fades out over its last frames (`pl_tag_portrait_show`, `src/pl_tag.c`). It is the first picture of the fighter's picture file (`PLxx_FAC.BIN`, read with the fighter when the fight loads and kept in its data buffer), put into the texture the hyper flash's picture uses (`pl_pic_send`, `src/sel_sub.c`), so it costs no memory and no file read. The desktop port shows the fighter's shouting drawing in its place, in the colours he wears (`nl_painting_draw`, `ports/port/nl/nl_painting.c`), and in those colours over the inverted screen (`nl_painting_turned`, the same file). It shows the same picture for the incoming fighter of a variable counter, for as long as the counter's stop lasts (`counter_picture`, `ports/port/game/disp_host.c`); the stop, its length and the fight are as without it. The super tag shows it too
  - [x] Frames 13 to 32: the partner is away, off the screen behind the point, hidden, and it cannot be hit, thrown or pushed
  - [x] Frames 33 to 49: it walks in from the edge of the screen with its forward dash animation at its own walking speed, and stops about a body width short of the opponent's point. The air entries fall in: from 192 dots to 140 at the incoming height, from 320 to 270 at super jump height
    - It may block, jump and super jump (the air entries: air guard only), and nothing else
    - It cannot be hit or thrown until frame 40. From then on a hit is an ordinary hit
  - [x] Frame 50: full control
  - [x] The camera stays on the fighter that was tagged out until the partner is in
  - [x] The entry spark is red: the variable counter's spark, tinted, without its green ring

## Snapback

- [x] A snapback with the second assist button leaves nothing behind for the next moves. The button is kept in a field of its own (`snap_no`; `pl_snapback_ck`, `src/pl_com.c`), and the snapback is its heavy version with either button. It used to stay in the strength of the next move: Gambit's Cajun Strike flew off the top of the screen from the left wall, and Ruby Heart's ghost stayed on the screen for good, with no new ghost for her and an opponent who could not walk back

## Vital and stun

- [x] Every character's vital is 200, up from 144 (`VITAL_MAX`, `include/pl_work.h`). What the game reads against the vital, such as the rates that change at low vital, keeps the same share of it (`VITAL_PART`)
- [x] The stun count is full again when the combo on the fighter ends. The refill 60 frames after the last hit stays (`combo_reset`, `src/combo.c`)
- [x] A fighter knocked out on their feet falls and is replaced like any other. A hold that no longer had them could take the last point (Venom's web into B.B. Hood's Beautiful Memory), and they then stood at 0 and fought on (`pl_stand_ko_ck`, `src/pl_main.c`)
- [x] When the first partner is dead and the second is not, the second comes in. The game only looked at the first: nobody came in and the effects ran out (`change_next`, `src/pl_team.c`)

## Bounces and knockdowns

- [/] Ground bounces and wall bounces, given to single hits by a table: `bounce_rules[]` in `src/pl_bounce.c`, its rows in `src/rules/bounce_rules.h`, edited in the move editor
  - [x] A row names a character's hit and gives it a ground bounce, a wall bounce or a forced one of either. It can ask for an airborne opponent, set the height of the rebound and keep the hit from starting the flying screen
  - [x] One ground bounce a combo for each fighter. A forced ground bounce bounces again
    - [x] A later hit of the move whose ground bounce is in flight bounces again, so a move of several hits keeps its bounce (`gb_keep`, `src/pl_bounce.c`)
  - [x] Wall bounces wear off within a combo, forced ones too
    - The first wall contact rebounds
    - The second drops the opponent from the wall into a soft knockdown
    - Later wall-bounce hits follow their knock-back into a soft knockdown, with no wall-hit reaction
  - [x] A bounce is spent only when the opponent bounces: a launch that lands before the wall, or is interrupted, spends nothing
  - [x] A bounce ends in a soft knockdown: no air recovery on the way, and the ground recovery when the opponent lands
  - [x] `hard_down_rules[]` (rows in `src/rules/hard_down_rules.h`): a bounce that ends in a hard knockdown, and that can drive the opponent to the floor faster than the usual 5 dots a frame
  - [x] `launch_rules[]` (rows in `src/rules/launch_rules.h`): the speed a wall-bounce hit throws the opponent at, when the hit's own knock-back is weaker. The opponent bounces only if the arc reaches the wall
  - [x] `soft_down_rules[]` (rows in `src/rules/soft_down_rules.h`): a hit that keeps its own launch and ends in a soft knockdown, with no bounce
  - [x] `catch_bounce_rules[]` (rows in `src/rules/catch_bounce_rules.h`): a throw whose release bounces the opponent
  - [x] `air_hit_rules[]` (rows in `src/rules/air_hit_rules.h`) and `ground_hit_rules[]` (rows in `src/rules/ground_hit_rules.h`): what a hit does to an opponent in the air, or standing or crouching, where that differs from its hit row: a soft or hard knockdown, and the launch angle and power. A row is for the light version of the move, the heavy one or both. An opponent lying down takes neither (`hit_rule_find`, `src/pl_bounce.c`)
    - The rows: Akuma's light dive (in the air, hard), Hayato's chained knock away (both tables, hard), the last hit of Captain Commando's Captain Sword (both tables, hard) and Shuma-Gorath's Mystic Stare eyes in flight (in the air, a launch of their own)
  - [x] A knockdown of a fixed length (`EX_DOWN_LOCK`, `include/pl_data.h`): a hit row with it keeps the opponent on the floor for the whole of its down time (`sleep_time`), and mashing does not shorten it (`pl_renda_ck`, `src/pl_sub.c`). With reaction 21 there is no recovery in the air or on the floor either
    - The opponent can be hit while they lie there, once, as after any knockdown; a hit that picks them up starts from standing
    - With `EX_DOWN_HEAVY` too, only a hyper combo or a hit with `EX_LIFT_HEAVY` picks them up; Shuma-Gorath's j.2HK is the one move that has it (the user, 2026-12-26; `down_lift_ck`, `src/pl_dmg.c`)
    - The next hit's own knockdown replaces it. PDS takes the length away together with the hard knockdown (`pl_bounce_on_damage_pre`, `src/pl_bounce.c`)
    - The rows: Shuma-Gorath's Hyper Mystic Ray and the explosion of his Mystic Stare eyes, 60 frames each, and his j.2HK, 90 frames
  - [x] Not on snapbacks, dizzies, holds and the training sandbag reaction
  - [x] Training shows the combo's spent bounces as `GB` and `WB`
  - [/] The animation and the sound effects are lacking
    - [x] The spinning opponent flies head first: the body is turned to the way it moves and follows the path as it bends, up a rise and down a fall (`pl_bounce_turn`, `src/pl_bounce.c`)
      - On the flight to the wall, the fall to the floor and the rise and fall after a ground bounce. The rebound off the wall and the drop from it keep their own upright poses
      - The hit, push and catch boxes are not turned
- [x] A hit that armour takes ends the reaction a throw left the fighter in: frozen by Iceman's or Magneto's punch throw, bouncing or on the wall, he is let go on that hit, standing, falling or on the floor, with his armour (`pl_damage`, `src/pl_dmg.c`). A snapback there made him invisible for the rest of the round, and a light attack could crash the game
  - [x] Venom's web (`6HP`) shows him again at once when his armour takes a hit in it (`pls0e_04_mash`, `src/pls0e_04.c`)
- [x] A fighter who goes back to the jump is upright: a throw's or a hold's turn no longer stays on him until he lands, his air specials and hyper combos included (`jump_ret_set`, `src/pl_act.c`)

## Wall splat

- [/] Wall splat: next to a stage end, where there is no room for the flying screen, a hit that would start it sticks the opponent to the wall instead (`pl_wall_splat_on_damage`, `src/pl_bounce.c`)
  - [x] Every hit that starts the flying screen: an air combo's finisher, and a hit row with the flying screen (Juggernaut Punch). At either stage end; elsewhere the flying screen is as before
  - [x] "Next to the corner" is: the screen can scroll at most 96 units further toward that side (`WALL_SPLAT_ROOM`)
  - [x] The opponent flies to the wall, stays stuck for 16 frames, then slides down slowly: from half a dot a frame, faster by 0.03 a frame, up to 3 dots a frame. A victim struck standing in the corner is drawn 48 dots up the wall first
  - [x] Any hit during it continues the combo as an ordinary hit
  - [x] Not hit, the opponent lands in a hard knockdown: 20 frames lying down, no ground recovery
  - [x] None of the flying screen's limits: specials, hypers and assist calls work
  - [x] The opponent can counter tag at any time, from the hit on
  - [x] The stuck opponent is drawn in the knockdown's lying pose stood upright, back to the wall, with the hit boxes of an upright body
  - [x] Nobody gets between the stuck opponent and the wall (the user, 2026-12-22; `pl_wall_splat_front_ck`, `src/pl_bounce.c`): at any height, and in a move that goes through bodies, the attacker and the assists stop in front of them, where the two bodies would touch. The opponent counts as the screen's edge for them. One already past that line when the opponent sticks is moved out, 16 dots a frame
    - Not held: a fighter in a throw or let through the screen's edge (coming in, leaving, Strider's Vajra while it is out of sight), shots, and Morrigan's Mirror Image double, which stands on the far side by design
  - [x] A grid of light on the wall behind the opponent, which follows them down and goes out when the splat ends (`src/wall_grid.c`)
  - [x] Only the point is splatted: an assist flies as before
  - [x] Once a combo for each fighter (`WALL_SPLAT_PER_COMBO`; the user, 2026-12-15): a second such hit in the same combo starts the flying screen as before
  - [x] A throw whose release starts the flying screen is a wall splat too (the user, 2026-12-15; `pl_wall_splat_on_catch_release`): Hulk's Gamma Tornado, Spider-Man's Web Throw. Those two fling the opponent behind the thrower, so they splat when the thrower has his back to the wall
  - [x] The next move to hit after the splat deals more (the user, 2026-12-15; `pl_wall_splat_dmg_pct`): the damage percent the combo leaves each of its hits (combo scaling, reverse beat penalty and PDS together) is raised to a step
    - Over 80%: 110%
    - 50% to 80%: 80%
    - 30% to under 50%: 50%
    - Under 30%: 30%
    - It lasts that one move, every hit of it, whoever's it is (the point's or an assist's). The next move's hits are scaled as the combo stands by then; the move's own hits have counted in it
    - [x] The step is worked out for each hit of the move (the user, 2026-12-15), so a long hyper goes down the steps as its hits pile up (Proton Cannon after a 4-hit combo: 110, then 80, 50 and 30)
    - [?] Heavy hits (`WALL_SPLAT_HEAVY`; asked for by the user on 2026-12-15 as an automatic system for moves that deal most of their damage on the last hit, the rule itself is a proposal): a hit whose row damage is at least twice the average of the move's hits before it gets the step the move's first hit got, when that is the higher one. The game works it out as the hits land, so no move is listed by hand
      - Akuma's Messatsu Gou Rasen (eleven hits of 4, then 16) after a 3-hit combo: its light hits get 110% and then 80%, its last hit 110% in place of 80% (17 damage in place of 12)
      - Ken's Shouryuu Reppa (10, six of 3, 8, three of 3, 16): its 8 and its 16 are heavy. Against an opponent on the wall only its first three hits connected in the tests, at any timing tried, so the rule did not come into play there
      - Captain Commando's Captain Sword (four hits of 2, then 36): its last hit is heavy by these numbers. Not shown in a combo: no combo of his tried splatted before the Sword
      - A move of equal hits (Proton Cannon) has no heavy hit
      - Not covered: several strong hits in a row at the end. Each one raises the average, so the third of three equal strong hits is no longer twice it
      - To decide: the measure (twice the average so far) and what a heavy hit gets (the first hit's step)
    - [?] A hit at exactly 80% stays at 80%: "above 80%" was read as it says. Kept at 80% for now (the user, 2026-12-15)
  - [ ] Wall splats given to single moves (Ryu's HK against an airborne opponent). Captain Sword needs none: its last hit starts the flying screen, so in the corner it is a wall splat already (measured 2026-12-15: the opponent sticks 6 frames after the hit and is on the floor 59 frames later)
  - [ ] Training does not count the combo's wall splat beside `GB` and `WB`

## Chains, cancels and reverse beat

- [x] Reverse beat, for every character: a string may cancel any normal into any other not yet used in it, heavier into lighter too, on hit or block, at the game's usual chain timing (`pl_nml_atck_ck`, `src/pl_act.c`)
  - [x] On the ground and in the air, in every jump (normal jump, super jump, flight, air dash)
  - [x] Each normal once a string. Forward or back does not make a plain normal a new one, nor up or down in the air. A command normal is a normal of its own (`rbeat_cmd_nmls[]` in `src/pl_com.c`, its rows in `src/rules/rbeat_cmd_nmls.h`), and in a string it cancels on hit or block even where its frames forbid a cancel
  - [x] Every chain of the original game still works: a light button gives what the chain table gives, else the medium once a light of that kind is in the string
    - [x] A step of a character's own chain (a level above the heavy: Hayato's Plasma Combos) comes before any reverse beat, brings no penalty, and is not one of the normals counted once a string: its chain starts with a command normal, which is (`chain_step`, `src/pl_act.c`)
      - [x] Leaving such a chain for any other attack, once a combo: the next three hits of that fighter do 100%, without the combo's scaling and the reverse beat penalty (`pl_chain_leave_ck`, `src/pl_act.c`)
  - [x] Damage penalty: after a cancel into a lighter normal on hit, every later hit of that combo does a percent of its damage, after the game's own scaling: 80% for a character whose original chain has all six normals, 5% less per normal short of six (75% for five, 65% for light > medium > heavy, 60% for light into medium or heavy only; an air string reads its own jump's chain, normal jump or super jump, so it is free of the ground chain's scaling unless the air chain is limited too; `RBEAT_DEFAULT_PCT`, `RBEAT_CHAIN_STEP_PCT`, `rbeat_chain_len[]`, its rows in `src/rules/rbeat_chain_len.h`)
  - [x] A ground command normal that leaves the ground (Guile's 4LK and 4HK) cancels into an air normal not yet used
  - [x] On trial: a press that would give a normal already used is dropped, and the next button held with it is tried (`RBEAT_DROP_USED`)
  - [x] Per character in the move editor: the penalty's percent, or off (`rbeat_rules[]` in `src/pl_com.c`, its rows in `src/rules/rbeat_rules.h`, written by `c_data_save_rbeat_rules`). The table is empty, so everyone has the percent their chain gives
- [x] Chains can be turned off per character in the move editor (`chain_off_rules[]` in `src/pl_com.c`, its rows in `src/rules/chain_off_rules.h`, written by `c_data_save_chain_off_rules`). The table is empty
- [x] Normal-into-normal cancel rules per move (`nml_cancel_rules[]` in `src/pl_com.c`, its rows in `src/rules/nml_cancel_rules.h`): a normal with at least one row cancels only into the normals its rows list, in place of its chain table. The table is empty
  - [x] A normal can be used once a string, so a rule cannot loop A into B into A
- [x] From limits (`nml_from_rules[]` in `src/pl_com.c`, its rows in `src/rules/nml_from_rules.h`, written by `c_data_save_nml_from_rules`): a normal with at least one row can be cancelled into only from the moves its rows list, on every cancel path. A start from neutral is never limited. The table is empty
- [x] Jump, special and hyper cancels given to single moves by a table: `cancel_rules[]` in `src/pl_com.c`, its rows in `src/rules/cancel_rules.h` (included between the table's braces; `c_data_save_cancel_rules` writes that file), edited in the move editor
  - [x] A row names a normal or a special move and what it cancels into: a jump, special moves, hyper combos
  - [x] A special's row counts for all its strengths, or for the ones the row names
  - [x] A jump cancel gives a normal jump on `8` and a super jump on a super jump input
  - [x] A super jump cancel (bit `0x08`, `CANCEL_SJUMP` in `src/pl_com.c`) gives only the super jump: a super jump input cancels the move once it has hit (not on guard or whiff), kept through the hitstop as the jump cancel's is, and `8` alone gives nothing (`pl_sjump_set`, `pl_cancel_jump_ck`, `src/pl_com.c`). The move editor has no checkbox for it and keeps it when another box of the move is changed
  - [x] A normal's row counts only while that normal is out

## Unfly

- [x] The unfly glitch is gone: an air recovery, or the recovery out of a hold, no longer leaves 15 punches and 15 kicks behind (`act_air_recover`, `src/pl_act.c`; `caught_blow_fix_fly`, `caught_slam_hard_fly`, `caught_shock_fly`, `src/pl_main.c`). A recovered fighter still attacks freely until it lands, flies or dives
- [x] Unfly is a move of every character with a flight mode: Doctor Doom, Dhalsim (Yoga Float), M. Bison, Storm, Magneto, War Machine, Iron Man and Sentinel (`src/pl_unfly.c`)
  - `22+KK` takes off in half the time of the normal flight (`214+KK`), to the same height, with unfly on. It works on the ground and in the air, wherever a special may start, with the stick still down when the kicks are pressed

    | Start-up in frames | Doctor Doom | Dhalsim | M. Bison | Storm | Magneto | War Machine | Iron Man | Sentinel |
    |---|---|---|---|---|---|---|---|---|
    | `214+KK` | 14 | 20 | 20 | 37 | 24 | 13 | 10 | 16 |
    | `22+KK` | 7 | 10 | 10 | 18 | 12 | 6 | 5 | 8 |

  - In a flight `22+KK` only turns unfly on. With unfly on, `22+KK` only turns it off, on the ground, in a jump or in a flight
  - `214+KK` is the normal flight, with unfly on or off: it takes off and ends a flight as before
  - While it is on, air normals are not counted: in any jump, after any flight cancel, through landings and super jumps
  - One air special a normal jump, and no normals after it or after an air guard, as without it
  - It takes one gauge level every 300 frames, 5 seconds (`UNFLY_DRAIN_FRAMES`, `include/pl_unfly.h`; the user, 2026-12-24: it was 600), a point at a time. It needs at least one point to start. It does not drain during the opponent's hyper combo freeze
  - It ends with `22+KK` again, with the gauge empty, when the character is hit, thrown or held, at a KO, when the character leaves the point, and at the round's end. A guarded or armoured hit does not end it
  - A hit or a throw in the take-off ends it, and unfly, as it ends the normal one. Nothing cancels the take-off but an active tag; Sentinel can also leave his by a new press of a button or of the stick, after 3 frames at the earliest (after 7 in the normal flight)
  - A badge, UNFLY, shows above the side's hyper meter while it is on (`ef12_badge_draw`, `src/ef12_bar.c`)
  - In training it can be turned on from the CHARACTERS page (`MVC2_CS_UNFLY`), without a take-off. With the gauge set to infinite it does not drain
  - The computer does not use it

## PDS: property deterioration

- [x] PDS, the property deterioration system, against infinites and loops: a move used again in one combo deals less and loses its properties, the strongest first (`src/pl_pds.c`)
  - [x] Counted once per use of a move, not per hit, on the fighter taking the combo. The count clears when the combo ends, but not at the landing of a doll of Anakaris's curse, which ends the combo and keeps the count and the spent bounces until the doll form ends (`pl_mod_combo_reset`, `src/pl_mod.c`). Versions of a move can share one count. A hyper combo's hits are never counted (`pl_pds_on_hit`)
  - [x] Each repeat deals 80% of the use before: 100, 80, 64, 51... after every other damage rate, at least 1 (`PDS_DMG_PCT`, `pl_pds_dmg`)
  - [x] Past its free uses, each use loses the strongest property the hit still has (`pds_strip_set`, `src/pl_bounce.c`):
    1. Its ground or wall bounce
    2. Its hard knockdown: the knockdown is soft
    3. Its refusal of the air recovery: the opponent can recover in the air
    4. Its hit stun, cut to 3/4, 1/2 and 1/4 over three uses (Ryu's 5HP on a standing Ryu: 20 frames, then 15, 10 and 5)
    5. Grounded hitstun ends immediately. In the air the opponent can tech immediately or wait.
    - [x] Free uses: 5 for a normal or command normal (`PDS_FREE_USES_NML`, `include/pl_pds.h`; the attacker's `act_st` is `N_NML_ATCK` or `N_CMD_ATCK` when it hits, `pl_pds_on_hit`), 3 for a special move, its shots and an assist (`PDS_FREE_USES`), or the move's own number (`pds_move_opts`)
    - Only launches, push-backs and bounces are touched. A freeze, a shock, a dizzy, a curse, a snapback, a hold or a knock-out keeps what it does
  - [x] The floor: a use whose damage would go under 1% (the 22nd) deals 1% and frees the opponent at once, whatever the move's free uses
  - [x] Exempt installs: while the attacker is in one, its moves lose no property. The uses still count and the damage still falls, so the steps come at once when the install ends (`pds_exempt_installs` in `src/pl_pds.c`, its rows in `src/rules/pds_exempt_installs.h`). The list has Hayato's Plasma Field
  - [x] Training's combat readouts list the combo's counted moves under the attacker's: uses, damage percent, step and what the latest use lost
  - [x] PDS counts every non-hyper hit row by default. The move editor adds exempt rows to `pds_rules` in `src/pl_pds.c` (its rows are in `src/rules/pds_rules.h`). The list starts empty.
  - [x] Air recovery follows the usual automatic timing before deterioration and on S1, the first hitstun cut. It always uses neutral recovery, even with a direction held (`pds_strip_is_auto`, `pl_pds_tech_fly_ck`).
  - [x] At step 3, S2, S3 and step 5, press LP, LK, HP or HK to recover when the bar fills. Hold any of the eight directions to steer or leave the stick neutral for normal recovery. S1 takes precedence over an earlier step 3.
  - [x] A small translucent hitstun bar under the hit counter shows TECH OK when ready and D-TECH OK when direction is available (`ef12_bar_draw`, `src/ef12_bar.c`).
  - [x] The hit counter's number turns grey for a combo the victim could have teched out of by hand: a hit landed while its manual air tech was open (`missed` in `pl_pds_on_hit` and `pl_pds_combo_techable`, `src/pl_pds.c`; drawn by `ef12_disp`, `src/ef12.c`, with a grey copy of the counter's colour texture that `obj_col_grey_make`, `src/tex_load.c`, loads after dm00's on the port; the Dreamcast build dims the counter's colour instead). The grey stays until the next combo's count starts. A "?" after HIT, in HIT's colour (dm00's object 43), fades in from invisible over the 120 frames (`EF12_ASK_FRAMES`) the combo goes on after it turned grey, and holds where it got to once the combo ends. A hit while the recovery is still automatic (before deterioration, or S1) does not count.
- [x] Snapback juggles fall faster as the same move repeats (the user, 2026-12-16; `pds_snap_hit`, `src/pl_pds.c`, and `dm_blow_move`, `src/pl_dmg.c`)
  - [x] Each repeat in a row of the move that hit last adds 25% to the pull that brings the victim down (`PDS_SNAP_FALL`, `include/pl_pds.h`): after one repeat the fall is 11% shorter, after two 18%, after three 24%, after four 29%. The launch, the rise and the height stay. The fall after an air recovery counts too
  - [x] Any other move that hits sets the fall back to normal: a normal, a special, an assist or a hyper combo. The same move is what PDS counts as one; two hits of one use are not a repeat
  - [x] Only in a snapback juggle: the combo on a fighter a snapback has hit and who stays (the assist of a double snap, or a team's last fighter), or on a partner while his point is being sent off the screen. It ends with the combo. While the point is still off the screen waiting for his partner to leave, it goes on over the end of the combo: the partner recovers in the air between the hits, and PDS starts again each time
  - The snapback's own flight and the time the next fighter takes to come in are unchanged

## Hit properties

New fields of a hit row (`include/pl_data.h`), set in the move editor. All are off on every row unless a character's file says otherwise.

- [x] Extra Hit Stun (`stun_add`): the frames a grounded opponent's hit reaction is held on its last frame. Blocks, air hits and throws do not read it
- [x] Pull on Grounded Hit/Block (`EX_PULL`): the hit draws a grounded opponent toward the attacker instead of pushing them away, on a hit that slides them along the ground and on a grounded guard
  - The pull stops where the two bodies meet, so it never shoves the attacker
  - Half as strong on a guard
  - At the wall the attacker is not pushed back
  - Pushblock still pushes the attacker away, and an air guard is not pulled
- [x] A knockdown of a fixed length (`EX_DOWN_LOCK`): in Bounces and knockdowns. The move editor has no box of its own for it, only the byte's

## Projectiles

- [x] Durability of a shot: a shot that calls `shot_clash_absorb_n` (`src/hit.c`, declared in `include/hit_work.h`) takes its collisions with other projectiles or objects, up to a count it names, and flies on, with its flags cleared so it can still hit a fighter. The collision after the last one it can take ends it as every shot ended at its first. Every other shot ends at its first collision as before
  - [x] One collision (`shot_clash_absorb`, which is `shot_clash_absorb_n` for one): Morrigan's Soul Fist (`shl03_00_clash`, `src/shl03_00.c`) and Shuma-Gorath's Mystic Stare eyes (`shl2d_00_fly`, `src/shl2d_00.c`) take the first collision and the second ends them
  - [x] Up to five collisions, and the hit grows with them: Ken's Hadouken, ground and air (`shl27_00_clash`, `src/shl27_00.c`), takes five and the sixth ends it. Its caller asks for `grow`: each projectile taken adds 50% of the hit's base damage to the hit the shot then deals to a fighter, 1.5x after one, 2x after two, up to 3.5x after five (`shot_clash_dmg_mul`, `src/hit.c`, read by `dm_calc`, `src/pl_dmg.c`, so a guarded hit's chip damage rises with it too). The rate multiplies only that shot's hit, before the combo's scaling (it is not in the attacker's `atck_pow`)
  - A hit on a fighter, a guard, armour, or a fighter and a projectile touched in the same frame end the shot as before, whatever the count (`SHOT_CLASH_BODY`, set by `hit_set`, `src/hit.c`)
  - Counted once per projectile: the shot keeps the pool slot and `ef_no` of each projectile it took, the last in `unk_1c4` (`include/pl_work.h`, with the count) and the ones before it in its own `clash_key` (`include/pl_work.h`), and `hit_ck_side` does not test those pairs again (`shot_clash_done`, `src/hit.c`), so a projectile that overlaps the shot for many frames, or that is still flying after the shot has taken others, is one collision, and it is struck, and struck back, once, as when the shot ended. Two projectiles touching it in one frame are two collisions (the hit and the struck-by flags each name one)
  - What the other projectile does is unchanged, the rules of its own routine: Magneto's EM Disruptor spark ends when it touches a shot, a Ryu Hadouken ends at a clash. Two shots that both take collisions take each other (a Soul Fist and a Ken Hadouken, two Ken Hadoukens): each uses one of its collisions on the other and both fly on

## Punish

- [x] PUNISH: a hit that starts a combo on a point fighter who is in the recovery of his own attack puts the word PUNISH on the front words, on the hitter's side, where the combo count and the other words go, and counts a punish for the hitter's side (`pl_punish_hit`, `src/pl_punish.c`; the word is `ef12_ck_punish`, `src/ef12.c`)
  - [x] The point's normals, command normals, specials, hyper combos and assist calls count, whether they hit, whiff or meet a guard. Recovery covers `ATE` frames and the unmarked tail of the same move after its first `ATK` or `ATE` (`pl_punish_phase`, `src/pl_punish.c`). Strider's Excalibur still owns its fall and landing, so both count. An ordinary landing after the attack has ended and a whiffed throw do not
  - [x] Only the first hit of a combo counts: the defender is not in hit stun and the hitter has no combo yet. Later hits of the combo, and a hit on a fighter who is standing, walking, crouching or guarding, are not punishes. A throw that catches him counts as a hit (`pl_catch_set`, `pl_sp_catch_set`, `pl_ef_catch_set`, `src/pl_act.c`)
  - [x] A hit on a fighter in the startup or the active frames of his attack is a counter hit. It is counted per side and given to the host (`get_punish_info`), with no word on screen. A hit is never both
  - [x] A fighter's move phase (none, startup, active, recovery), the recovery's frames so far and left, whether he is invincible and for how long, and whether the move under way is risky (a recovery of 20 frames or more, `PUNISH_RISKY_MIN`, `include/pl_punish.h`: Ken's jab is 8, his standing HP 16, his Shoryuken 21 to 27) are read by the host in the training API's `get_punish_info`
  - Limits: the frames left count the current run of `ATE` in the animation. Code can cut it short or hold a frame. On an unmarked tail only this frame is certain, so the count is 1 and a long recovery can reach the risk threshold only as it runs. A later animation can also hide risk until it starts (Tatsumaki). A fighter who throws a shot reads startup and then recovery because the shot is the attacker

## Planned

- The open system changes are in the roadmap
