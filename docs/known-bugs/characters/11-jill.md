# Jill (11)

[7 items kept (1 glitch, 2 unblockables and guard breaks, 3 infinites and loops, 1 quirk), 22 dropped as ordinary move properties, luck-dependent combos, hearsay, Joo table cells with no mechanism, or pointers to other characters' pages. Sources: see ../sources.md]

## Glitches

### 11-G1 Tyrant Escape: the hand waits forever for a victim who does not fall; a freed victim freezes in the air
- What happens (Joo, "Jill Tyrant stuck victim"): after the first hit the Tyrant punches only when the victim has fallen to a certain height; it "waits forever until they fall". After 3 punches (the counter's start value) Tyrant roars and leaves. If the victim is made able to move while being punched, "the victim's action freezes them: stops twitching in the air just above the ground, still in hit stun".
- How: not given beyond Tyrant Escape (hyper, `com_tyrant`: D, DB, B + K, `src/s_pl11.c:58`).
- Sources: Joo (joo-system.md section N. Jill item 29 line 109; bug list line 507).
- Versions in the sources: not stated (Joo's 2010 data).
- Cause: the three punch waits have no timer. `shl11_03_b_near_wait` (`src/shl11_03.c:303-327`), `shl11_03_b_far_wait` (`:374-399`) and `shl11_03_b_last_wait` (`:445-470`) advance only when `em->spd.y <= 0 && em->pos.y <= em->ground_y + 128` (dots), and leave early only by `shl11_03_team_ck`. A held victim whose speed or height never meets that test (a victim whose air speed was zeroed, or one freed from the hold while Tyrant still has `catch_w`) keeps the hand in the wait. The hand's other states do have timers (`shl11_03_b_throw_wait` `timer0 = 120` then `shl11_03_fail`, `:537-550`). "Freed and frozen" matches a victim released from `PL_CAUGHT` by a second effect (the Venom family, 0e-G1) while the hand still writes his position through `shl11_03_held`. Confidence: medium (the waits' test is read and shown with a forced victim in round 5; how a victim is freed in play was not found).
- In our build: the wait with no end exists once the victim is held up (round 5, forced: Tyrant Escape catches P2 at tick 128 and throws him up; from tick 200 his `pos_y` 300, `spd_y` 0, `routine_1` 0, `pos_x` -120 and `spd_x` 0 are written every tick): the hand goes to its far wait (`shl11_03_b_far_wait`, hand `routine_1` 6) at tick 225 and stays to the end of the pass (tick 420), with P2 hanging free in the jumping pose at y 299. A `spd_y` of 5 held alone keeps the hand in `b_near_wait` to the end (the victim rises off the screen); a pinned height alone does not. No natural route in rounds 5 and 6: the hand's catch needs a victim in hit stun on the ground, so a launched or airborne victim (Jill's own launcher, one held in the air, the web victim) is not taken (the hand reaches and goes), the CPU never leaves the hand and the plain Tyrant's waits end by themselves. Round 6 (12 runs, 79 passes) tried a victim killed in the hold (the throw wait lasts 90 ticks instead of 45 and ends by itself; the last fighter's KO ends the round), an assist hitting while the hand holds (its hits land before or after the hold), a hand that arrives from a DHC (it reaches a standing P2 and ends, or runs the plain sequence), other bodies (Sentinel, Dhalsim, Hulk) and P2 pressing everything in the hold (the sequence is the plain one to the tick). Rounds 1 to 4: the web victim is pulled to Venom, too close for the hand, and the web lets him go at tick 275 as without it; at the wall the hand takes him and he is released like the plain Tyrant's.
- The mod today: nothing. Counter-tag is refused for a held fighter (system.md, Counter-tag).
- Fix idea: give each wait a timeout like `b_throw_wait` (call `shl11_03_fail` when it runs out) and end the hand when `em->routine_1 != PL_CAUGHT`.
- Recommendation: **decide**: one author's claim with no recipe. A test run of Tyrant against a dummy that is hit by an assist or counter-tagged during the punches would confirm.

## Unblockables and guard breaks

### 11-U1 The zombies are unblockable unless the opponent is already guarding
- What happens: "Both zombies are unblockable, unless you're already in a blocking animation." If the defender is already in guard when the zombie arrives, he blocks it and it falls back; a throw from across the screen can put him in guard. The wiki: the Flame Zombie explosion is unblockable; "unblockable zombie sequences" and "unblockable reset sequences" are her most infamous tools; zombie cancelled from the 2HK slide punishes rolls. The DC guide says "definitely unblockable" on Dreamcast; the arcade question (the flaming zombie as an overhead) is open.
- How: Zombie Escape (`com_zombie`: D, DB, B + K, `src/s_pl11.c:53`: LK is the Grab Zombie, HK the Flame Zombie). Two more facts from GameFAQs 7886: Jill can hit her own LK zombie with an attack, and it then falls to the ground and stays there for a while (it disappears if left too long) and grabs the opponent's leg if he walks over it; if an assist hits the zombie instead, the zombie dies. A set-up credited to Kao Megura (Japanese Dreamcast): `Zombie Call (flaming), Summon Dog, Summon Crow`, with Jill standing at the end of the screen, the dog called when the zombie is mid-screen, then the crow; the guide says that if the dog is blocked, the unblockable zombie hits while the defender is still in block stun after the dog. That last claim does not match the code as read: a defender still in `N_GUARD` blocks the zombie (`guard_ck`), so it can only hold if the dog's guard stun has ended by then and the defender has not re-entered guard; a test run would settle it.
- Sources: GameFAQs 7603 (Kao Megura, "unblockable by quirk"); GameFAQs 7713 (LordWyndia); GameFAQs 7886 Aya Brea (lines 588-603 and 1056-1071, not stated as tested); wiki Jill (sections 1, 3, 4).
- Versions in the sources: Dreamcast (the guide); arcade unclear.
- Cause: the zombie's flying animation has no ATK flag. A fighter enters guard only if `em_atck_out_ck` (`src/pl_act.c:1083-1095`) sees ATK (`cg_atck_flag >= 0x80`) on a work of the other side; `pl_guard_req_ck` (`:960-976`) needs it, and `guard_ck` (`src/pl_dmg.c:577-600`) refuses a fighter not already in `N_GUARD`. The Grab Zombie is `shl11_01` type 0: it starts with `shl11_01_leave` (`src/shl11_01.c:501-510`, `Char_Effect 9`) and runs `shl11_01_a_seek` (`:182-`) with its hit box registered by `hit_work_set` (`:260`), but `pl11_effect_09` (`data/char_11.c:1474-1489`) has `0` in the atck byte on all 12 frames; the Flame Zombie's `shl11_01_c_init` uses `pl11_effect_32` (`:2268-2282`), also no ATK. The dog and the crow (`pl11_effect_00` to `_08`) carry ATK and are blockable. The hit row `pl11_at_zombie` (`data/hit_dt11.c` row 32) is `A_SPECIAL`, guardable once the defender is in guard. Confidence: high.
- In our build: yes (data, no `BUILD_DATE` block), shown in round 1 for the Grab Zombie (214+LK) only: Ryu crouches holding down-back the whole time and is grabbed anyway (200 to 198), because the zombie has no attack flag and he never enters the guard state; the Flame Zombie and the dog/crow set-up were not recorded.
- The mod today: nothing in the code. `docs/balance/capcom/jill.md` lists, as an open item `[]`, "Fire zombie is unblockable against airborne enemies" (so the mod's plan treats the fire zombie's unblockability as a feature, limited to airborne targets).
- Fix idea: set `ATK` on the frames of `pl11_effect_09` and `pl11_effect_32` that the zombie flies in on (data only). To keep the planned air-only rule, set it on the Grab Zombie only, and write the air-only rule for the Flame Zombie as a check in `shl11_01_c_move` (hit row flag `A_GUARD_NG` against `STANCE_AIR`).
- Recommendation: **decide**: the data makes both zombies unblockable on the ground; the roadmap wants only the fire zombie unblockable, and only against airborne enemies. Choose which, then fix.

### 11-U2 Guard breaks from the one-air-action rule (jump HP then helper; Grenade Launcher in the corner; Crow Escape on an incoming fighter)
- What happens: a normal jump gives one action; if the opponent blocks a jumping attack, leaves guard stun and lands, he is open to Jill's helper (Strider, Jill, Captain Commando named); the wiki: the Grenade Launcher HP, on point or as an assist, "creates a guard break scenario in the corner"; Crow Escape is "good for guard breaks on incoming".
- How: as written. The Shoryuken.com list quoted in GameFAQs 9003 adds `(corner) Bird, C.Fierce`.
- Sources: GameFAQs 10322 (Iceman guide, "Guard breaking is an engine exploit"); wiki Jill (sections 3 and 4); GameFAQs 9003 ReCharredSigh (line 2813, as relayed, not tested).
- Versions in the sources: not stated.
- Cause: the original rule that an air attack or air special spent the fighter's air guard until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`), and an incoming fighter having no guard on landing.
- In our build: no. `jump_guard_ck` (`src/pl_act.c:1041-1045`) returns 1 always, and `pl_entry_land_ck` (`src/pl_main.c:1353`) gives 8 frames of auto guard to an incoming fighter on landing.
- The mod today: system.md, Guard ("No limit of one air guard per normal jump"; "No unblockable incoming setups").
- Fix idea: none.
- Recommendation: **covered**: the mod's guard rules. (Open: the corner Grenade Launcher set-up also works by plain block stun; that is a trap, not a guard break.)

## Infinites and loops

### 11-I1 Joo's Jill04 (corner Servbot)
- Loop: `{small CQC-A > crouching LK > air dash > LP crouching MP} * N` (combo number 4); repeating part: Close Fighting A (Jill's standing LP), cLK, air dash, LP, cMP.
- Conditions: corner; Servbot only.
- Sources: Joo (joo-skill-combo.md sheet 004, line 362).
- What ends it in the original: nothing stated.
- Against PDS: five normals, each counted once per pass. Free uses 3; the 4th use of each cuts hit stun, the 7th ends it; reverse beat allows each normal once per string, so every pass must start a new string (jump and landing do). PDS ends it by about the 7th pass.
- Recommendation: **covered**: PDS.

### 11-I2 Joo's Jill05 (zombie set-up, then crouching LP x N, corner Roll)
- Loop: `small K zombie > J x4 > crouching HP > SJ > LP HP > zombie hit > land > crouching LP *N > crouching MP HK LP crouching HK > crouching LK` (combo numbers 8, 38, 55); repeating part: crouching LP.
- Conditions: corner; Roll only; needs the zombie to carry her.
- Sources: Joo (joo-skill-combo.md sheet 004, line 363).
- What ends it in the original: nothing stated.
- Against PDS: a repeated crouching LP. Free uses 3; then hit stun 3/4, 1/2, 1/4, then ends at once, so the link breaks by the 7th hit. The zombie's hold is not repeated.
- Recommendation: **covered**: PDS.

### 11-I3 Joo's Jill20 (Shuma-Gorath, "can loop but cannot be generated") and the "permanent set-up" Jill12
- Loop: `(zombie > NJ > small K big P > D > small P big P > D > small K medium K big K) *N` (combo numbers 171, 217). Jill12 appears in Joo's list of "permanent set-up" combos (pattern 1093: a hit or an effect late in the combo; Tyrant + Spider-Man is the example); the sheet does not describe Jill12.
- Conditions: Shuma-Gorath only; Joo's tag 217: can loop but cannot be generated.
- Sources: Joo (joo-skill-combo.md line 364, line 524, line 431).
- What ends it in the original: Joo says it cannot be set up in play.
- Against PDS: the zombie is a special counted once per use (it loses its hold last: holds keep what they do, but each use deals 80% of the use before); the normals are counted as in 11-I1. Ends by about the 7th pass.
- Recommendation: **covered**: PDS. Jill12 is not described: **decide** only if the user wants Joo's pattern 1093 checked.

## Quirks

### 11-Q1 Charging Stars HP always comes out when charging
- What happens: "Hold HP to charge, the HP always comes out when charging unless it was cancelled into or negative edge was used. Just a weird quirk of the move." The charge: 2 hits uncharged, hits added after about 3 seconds, 26 hits at most (about 45 seconds). The LP version comes out at once.
- How: QCF + HP (`com_stars`, `src/s_pl11.c:54`), then hold HP.
- Sources: wiki Jill (section 1).
- Versions in the sources: not stated.
- Cause: `stars_ck` (`src/s_pl11.c:200-231`): for `atck_level` 0 (LP) it starts the move and returns 1; for the strong versions it only starts the charge (`lw->charge_flag = 1`, `pls11_00_set( pl_w, 13, 0 )`) and returns 0, so the button press falls through to the normal attack (standing or crouching HP) as well. Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a documented technique (the normal comes out and the charge builds behind it).

## Port-only

None documented. (Jill's ending appearance in the home versions only, GameFAQs 59185, is not a bug.)
