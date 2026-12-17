# SonSon (14)

[5 items kept (3 glitches, 1 unblockable, 1 infinite, 0 quirks), 18 dropped as ordinary move properties, wiki move notes, crossups, win-pose loops or pointers to other characters' pages; 1 port-only. Sources: see ../sources.md]

## Glitches

### 14-G1 POW freeze: a DHC or super cancel during the fruit (the game freezes until time runs out)
- What happens: catch the opponent with POW (QCF+KK), then cancel into another super while she is eating the fruit: the game freezes until time runs out ("Arcade only; doesn't work on some UK and US machines"). The code note: the victim is parked hidden inside the fruit, and a DHC blows him out of a parked place with a wrong height, leaving a fighter that cannot recover.
- How: POW on the opponent; during the hold (the fruit phase), cancel into a super (warganic) or DHC out of it (code note).
- Sources: web-community.md glitch 1 (oocities warganic page); web-official.md lines 203, 240; Neoseeker summary (Ruby, SonSon freeze "Japanese arcade only"); code-onyx.md ("SonSon glitch (POW super DHC'd while eating fruit)", low-medium).
- Versions in the sources: arcade only; "Japanese arcade version only".
- Cause: partly found. `shl14_02_catch` (`src/shl14_02.c:220-245`) hides the victim (`em_w->disp_flag = 0`, `:225`) and parks his `pos.y`. The original line, `em_w->pos.y = pl_w->ground_y`, reads `pl_w` before it is assigned (`pl_w = ew->master_w` comes after): on the board that is whatever is on the stack. The port replaces it with `em_w->pos.y = 0.0f` under `#ifdef HOST_PORT` (`:229-233`). `shl14_02_master_ck` (`:504-512`) ends the shot when SonSon leaves `N_SUPER` but does not release the victim. The only release at a DHC is `catch_ko_ck` (`src/pl_dmg.c:2525-2533`, from `change_hyper`, `src/pl_team.c:1084`), which gives `dm_ko_set3` (`src/pl_dmg.c:2258-2272`): it sets `PL_DAMAGE`, `recover_ng_flag = 1`, `hit_stop = 1`, but not `disp_flag`. The note's second candidate: a stuck `hit_stop` on the victim (`pl_caught`, `src/pl_main.c:2217-2250`, keeps a held fighter while `hit_stop` or `change_req` is non-zero). Confidence: low-medium.
- In our build: the freeze exists once the victim's height at the catch is forced (round 5, `set:146:p2.pos_y:60000:12` after SonSon's POW catches Ryu at tick 144 and Ryu DHCs in at tick 157: a stand-in for the board's undefined `pl_w->ground_y` of `shl14_02_catch`, `src/shl14_02.c:229-233`): the Shinku Hadouken's hits take him and he is still falling at tick 900, the camera following him up to an empty screen; with 20000000 he is up to the end. No natural route in 6 attempts: the port parks the victim at y 0 under `HOST_PORT`; the DHC (delays 66 to 130; Jin, Sentinel and Magneto as the partner) only changes how he falls, `disp_flag` returns to 1 after each hyper and no victim stays hidden or in the air; a super cancel into SonSon's own hyper or an assist is not read during the POW; small forced heights (400, -300, 3000) land. The sources say Japanese arcade only, so a claim from the arcade is not ruled out.
- The mod today: nothing. Counter-tag is refused for a held fighter.
- Fix idea: in `shl14_02_master_ck`, if the victim is still `PL_CAUGHT` by this catch, set `em_w->disp_flag = 1` and `em_w->pos = ew->pos` before the shot ends; and set `disp_flag = 1` in `dm_ko_set3`. Affects every catch that `catch_ko_ck` releases (it covers only `catch_type` 0 and 13).
- Recommendation: **decide**: the freeze came from a board-only undefined read, which the port removed; the hidden-victim leftover is cheap to fix with the two lines above. Confirm with one test run (SonSon with two partners with hypers, POW, DHC during the fruit, log `disp_flag` and `pos.y` of the victim).

### 14-G2 POW cancelled into Ouroboros (or any DHC hyper): the camera rises, the opposing characters disappear
- What happens (Stefano, US arcade): after POW is cancelled into Strider's Ouroboros, "the camera rises as if a super jump happened and stays up; the opposing characters disappear, the 2P marker stays over the player's fighter"; the camera rises again in a hyper combo's charge. SonSon's gorilla hyper (En'Ou) keeps it level. The Pimp's variant: "Do Sonson's POW HC, then a Delayed Hyper Combo into anybody else's HC, and your opponent will be stuck (?)": it "doesn't seem to work on the Dreamcast version".
- How: POW, then a DHC into Strider's Ouroboros (or another hyper).
- Sources: GameFAQs 7603 (Kao Megura; the Pimp, lines 5975-5978; Stefano, lines 5980-5998).
- Versions in the sources: US arcade (Stefano); not Dreamcast (the Pimp). It worked across opponents, stages, assists and third partners on one machine, not on another.
- Cause: not found; the same family as 14-G1. The victim of POW has `disp_flag = 0` (`src/shl14_02.c:225`) and the catch sets the camera mode `scr_excep_set( pl_w, 1, 7 )` (`:240`); `change_hyper` clears the camera mode (`scr_excep_clr`, `src/pl_team.c:1085`) but the new hyper sets its own. A hidden victim fits "the opposing characters disappear"; the camera is not explained. Confidence: low.
- In our build: in part, shown in round 2: SonSon's POW catches Ryu and Strider DHCs into Ouroboros during the fruit; the camera rises with Ryu (blown high above the screen top, y 543) with Strider and SonSon left lying at the bottom, but the hyper's orbs then hit only twice and the camera comes back down, so it does not stay up, and Ryu does not disappear. The sources say not Dreamcast.
- The mod today: nothing.
- Fix idea: the 14-G1 fix (release and show the victim at a DHC).
- Recommendation: **decide**: arcade-only reports, one machine. A test run after the 14-G1 fix would show whether anything is left.

### 14-G3 POW against the Servbot team hyper: 100+ hits (Dreamcast only)
- The same glitch as [3a-G2](3a-servbot.md) on Servbot's page: one item, one fix.
- What happens: SonSon's QCF+KK (POW) from half a screen away, against P2 Servbot x3 (Alpha) doing the triple-team super: "SonSon's super does 100+ hits and a lot of damage."
- How: as written; the POW fruit meets the Servbot pieces as they arrive.
- Sources: code-onyx.md ("Servbot and SonSon glitch (Dreamcast only)", medium-low); the guide trigger it documents.
- Versions in the sources: Dreamcast only (the code note: the arcade build lacks the hit stop).
- Cause: `shl14_02_fly` (`src/shl14_02.c:161-186`): when the shot's hit struck a work that is not a player (`ew->em_w->chain_no != 0`, for example a Servbot piece), it clears `hit_flag`, sets `atck_no = pl14_at_pow`, calls `HIT_RESET( ew )` (which also adds to `atck_cnt`) and returns before moving, growing or `hit_work_set`. The fruit hangs in place and re-arms each frame. Our build is the Dreamcast one: `dm_w->hit_stop = hd->hit_stop` runs (`src/hit.c:209-210`, `BUILD_DATE >= 20000529`), so the opponent's body, once inside the fruit's box, is frozen by the hit stop of each hit and is hit again every frame. In the arcade build (20000225) the struck fighter gets no hit stop and walks out. Confidence: medium-low (the open point: whether the opponent and the piece overlap in the same frame; players are registered before shots, so `em_w` may be the player first).
- In our build: yes, shown in round 2 (the same glitch as 3a-G2): P2's three Servbots do their team hyper (Variable Combination), and SonSon's POW thrown from 300 units away keeps hitting the arriving pieces: 105 hits, the Servbot point loses 79 (200 to 121), against 1 hit and 5 vitality from 200 or 120 units (`BUILD_DATE=20000529`, `ports/CMakeLists.txt:750`).
- The mod today: nothing stops it; PDS never counts hyper hits; the damage table for hyper chains (`dm_calc`, `src/pl_dmg.c:542-580`, `hyper_chain_cnt`) scales it down but the 1-damage floor remains, so 100 hits still add up.
- Fix idea: in `shl14_02_fly`, when the hit is on a non-player, clear the hit and fall through to the movement code (do not `return`), or exclude `HIT_OBJ` pieces from the fruit's hit list. Touches how POW meets any other shot or effect (Sentinel drones, Morrigan's objects).
- Recommendation: **fix**: an early return in a shot, and a real Dreamcast-only damage exploit. One test run (SonSon vs Servbot x3, POW at half screen) would confirm the overlap.

## Unblockables and guard breaks

### 14-U1 A fast assist becomes unblockable if En'Ou (the "gorilla super", QCB+PP) is started just before it hits
- What happens: "Call a fast assist like Psylocke AAA, and just before Psy lands (before the AAA starts hitting) activate Sonson's Giant Gorilla super (qcb+PP). If you timed it right (and the opponent wasn't already in blockstun) the assist will be UNBLOCKABLE." Uses: a reset, a "ghetto guard break", a combo into the super at close range, DHC to Hyper Sentinel Force. The same works with Dhalsim's and B.B. Hood's supers. It needs assists that hit very fast after coming out (Psylocke, Cammy; Cyclops, Tron and Doom also work; Storm's and Anakaris's are too slow; Tron's timing is "VERY tight").
- How: assist call, then QCB+PP (`com_enou`, `src/s_pl14.c:69`) before the assist's first hit.
- Sources: SRK 12225 "Sonson and the unblockable AAA glitch" (System_1, 2005-06-06 and following posts); SRK 12061 "Using the super flash to make AAAs unblockable" (System_1, 2005: Dhalsim, SonSon, B.B. Hood supers listed); code-jasper.md (the flash and hit stop).
- Versions in the sources: not stated (a 2005 thread, DC and arcade play).
- Cause: the general post-flash rule. The assist has no ATK frames until just before its hit (the `em_atck_out_ck` pre-guard needs ATK, `src/pl_act.c:1083-1095`), so a defender holding back is not yet in `N_GUARD`; the super's flash freezes the opposing side (`src/pl_main.c:211-216`), and at the flash's end `hyper_ef_nml_move` gives each opposing fighter `hit_stop = 10` (`src/hyper_ef.c:84-87`), during which no act, so no guard, runs (`pl_move_fight`, `src/pl_main.c:337-346`). The assist's hit then lands on a defender who never entered guard. The poster's "objects continue moving during the flash" is `CHAIN_PLS_ST` and `CHAIN_SHL_ST` running during the freeze (`src/all_move.c:23-31`). Confidence: medium-high for the mechanism (code-jasper.md); medium that En'Ou's start has no ATK frames (not read).
- In our build: yes, shown in round 1: SonSon calls Psylocke (A1) and starts En'Ou (214+PP) 17 ticks later; Ryu holds back from the tick the flash ends and Psylocke's attack still hits him (200 to 193, the gorilla's hits to 186).
- The mod today: nothing. The auto guard is only for landings and entries; the guard protection only after a guarded hit.
- Fix idea: see 0f-U2 (do not hold the defender's act for 10 frames after a flash, or give auto guard after a flash).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the rule shared by every super that flashes with an assist on the screen; the SonSon page is one example.

## Infinites and loops

### 14-I1 SonSon's Sentinel infinite: j.HP, HK, LP, LK, LK, HP, HK (and Joo's Sonson20)
- Loop: GameFAQs 24457 (Vegita, SonSon Part 2, lines 557-577, 719): "If you successfully land a j.HP on Sentinel, then all you have to do is hit HK right before you land, then immediately jump up-towards again and hit LP, LK, LK, HP, HK" (the guide's summary line writes `[j.LP, LK, LK, HP, HK]`); it turns "any usage of the HSF into a possible infinite". Joo's `(NJ > LP LP MK > HP (3 hits) > HK > land) x N` against Sentinel (combo 151). Repeating part: the jump-in string.
- Conditions: Sentinel only ("It can only be done against Sentinel"); the j.HP must land; the LP, LK, LK must connect before his head; the HP at the apex; the HK before the ground. Corner or midscreen not stated.
- Sources: GameFAQs 24457; Joo (joo-skill-combo.md sheet 004, line 371).
- What ends it in the original: "assuming you DON'T combo into the Tenchi Tsuukan and then DHC"; nothing else stated.
- Against PDS: seven normals, each counted once per pass. Free uses are 3; from the 4th the hit stun is cut, the opponent can tech by about the 7th pass; the 22nd use frees. Reverse beat lets each normal be used once per string, so each pass must restart a string through the rejump. The HSF DHC (a hyper) is not counted but cannot repeat the loop.
- Recommendation: **covered**: PDS.

## Quirks

None documented. (Dropped, not quirks: Kingin no Hisago ignoring armour and being invincible while it holds, Doom's rocks passing through her; the Wall Climb holding the screen; the air dash moving the cloud sprite; the Ground Crawl cancelling into supers; the super's invincibility after it ends; POW holding her pose on block; En'Ou as Alpha or Gamma in a Variable Combination (it is `pl14_sp_enou_auto`, the automatic team version); HP Seiten Rengeki's back hit on airborne opponents, a crossup.)

## Port-only

- An unexplained SonSon "infinite combo glitch" video posted in the Xbox 360 era (SRK 87950, 2009-12 to 2010-01): no recipe, no cause; the thread disagrees on whether it was online only.
