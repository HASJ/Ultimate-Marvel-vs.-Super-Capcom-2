# Sentinel (34)

[12 items kept (4 glitches, 3 unblockables and guard breaks, 3 infinites and loops, 2 quirks), 14 dropped as ordinary move properties (flight cannot block, flight rules and timer, HSF cannot be used while the drones are out, the pointing stance, HSF OTG wave count, super armour, 75% damage, hurtbox and knockdown-type notes, flying screen on air normals, the limiter-release OTG rule), a post-match toy loop and two unsourced "has an infinite" lines. Sources: see ../sources.md]

## Glitches

### 34-G1 Unfly mode (and pseudo unfly, extended unfly, ReFly)
- What happens: after Sentinel is hit in the air by something that rights him (an air reset, a launcher, a soft knockdown), he keeps the full allowance of air attacks and air guards through flight cancels, landings and super jumps. After a flight cancel he can then attack, block and fly again instead of falling helpless. The sources call the combos built on it "unfly combos", "FastFly" and "ReFly" (up to about 60% on the wiki, "50 hit" and "70+ hit" videos on SRK).
- How: get hit in the air by a move that does not put him on his back (SRK: "eat a beam or an assist", an AA, a launcher; not a flying-screen fierce or a sweep); land or super jump; fly (QCB+KK); cancel (press KK again or the timer); attack or block. A normal jump ends it. Variants: "pseudo/artificial unfly" (SRK 1572, 31043): normal jump or two ground normals, then fly without doing air normals, then unfly: one more action, no hit needed. "Extended unfly" (SRK 6882, 4337, 91989): after the state runs out, ending a flight string with LK or LP then FP gives one more unfly. The sources give the state about "4 to 5 reps" (SRK) or "14 to 15 unfly hits" (code note and the wiki-style summaries).
- Sources: code-jasper "Unfly"; docs `Sentinel Unfly glitch explanation.md`; JMCrofts video via EventHubs, 23 Oct 2024 ("Unfly that lets the character act"); GameFAQs 24457 Vegita ("Unfly Mode for Sentinel"); GameFAQs 23122 Storm guide; Joo sheet 10 ("flight release"); SRK threads 27 "Unfly Mode Explanation", 834 "Fast Fly & Unfly", 6882 "Extended unfly?", 4005 "Sent fake unfly", 1572 "Artificial unfly mode", 31043 "Unfly mode w/o it being activated?", 91989 "Unlimited unfly mode?", 4122, 1825 "Why UnFly Works", 598 "Unfly Combos"; wiki Sentinel ("FastFly and ReFly").
- Versions in the sources: not stated; no `#ifdef` on the code path.
- Cause: the flag is `PLAYER_WORK.jump_atk_cnt` (`include/pl_work.h:187`; `JATK_ONE` = 0x11). `act_air_recover` (`src/pl_act.c:1832-1841`) writes -1 (15 punches and 15 kicks) and `sjump_flag = 1`; it is entered from the hit reactions (`src/pl_dm.c:340, 403, 519, 988`), from the PDS tech (`pl_pds_tech_fly_ck`, `src/pl_pds.c:687, 726`) and the hold recoveries write -1 too (`src/pl_main.c:2384, 2619, 3049`). `flight_init` (`src/s_pl34.c:1415-1437`) never touches `jump_atk_cnt`, nor do `flight_end`, `pl_land_ck` or `act_sjump`. `flight_end` -> `pl_jump_ret` -> `pl_jump_ret2` (`src/pl_act.c:114-126`) makes him an ordinary jumper again (`N_JUMP_AIR`), where `jump_atck_ck` (`src/pl_act.c:1051-1057`) and Sentinel's own per-button gate (`src/s_pl34.c:517-521`) read the nibbles. Each air punch takes one from the low nibble and each air kick one from the high nibble (`s_pl34.c:558, 589`); that is the "14 to 15 hits" (attacks started, not hits landed). An air chain cancel refills an empty nibble to one (`pl_act.c:256`), which is the "extended unfly" of SRK. The pseudo unfly follows from the same rule: flight spends nothing, so a jump left unspent (0x11) still has one action after the cancel. Ends: normal jump (`act_jump`, `pl_act.c:1622`), air jump (`:528`), wall jump (`pl_main.c:1337`), `pl_air_set` (`:1443`), roll (`:1982`), tag-ins (`pl_tag.c:446, 334`), a throw release (`pl_act.c:690`). The hard-knockdown exit of the sources is not in the code (a hard knockdown skips `N_AIR_RECOVER`, so it only fails to refill the flag). The "4 to 5 reps" of SRK are not a number in the code. Confidence: high for flag, count and exits; medium for why the plain fall is helpless; low for the hard-knockdown exit (not found).
- In our build: yes.
- The mod today: the air-guard half is gone (`jump_guard_ck` returns 1, `src/pl_act.c:1041-1045`; system.md, Guard). The air-attack half is unchanged, so unfly still gives air normals and specials after a flight cancel. The mod adds routes to the state: the PDS manual tech enters `N_AIR_RECOVER`. Training has a toggle that sets the flag (`MVC2_CS_SENTINEL_UNFLY`, `src/dc/training_api.c:1101`). `docs/balance/marvel/sentinel.md` plans the change (an unfly move entered by 22+KK that costs meter to keep, assist calls in it at +25%, a badge); none of it is in the code (`grep -i unfly src` finds only the training toggle).
- Fix idea: smallest: write `JATK_ONE` instead of -1 in `act_air_recover` (it also sets `sjump_flag`, which already lets the recovered fighter attack; the nibbles matter only after `sjump_flag` drops). That changes every character that recovers and then falls without a jump (flyers, Storm, Magneto, Doom, Iron Man). To keep unfly as a technique: the planned move in sentinel.md, with the cost charged in `flight_end` or on entry.
- Recommendation: **fix** (the user, 2026-12-16): the glitch is removed and unfly becomes the 22+KK move that spends meter to stay on, as his [balance doc](../../balance/marvel/sentinel.md) planned; every flier gets the same move (F11, [SYS-Q2](../system.md)).

### 34-G2 Blue flame stays after a DHC chain or after winning in flight
- What happens: Sentinel keeps the blue flight palette on his thrusters and moves (also Plasma Storm) when he is not flying, into the next round. Snapback, flying again, or a normal jump brings the normal colour back (SRK, web-community). The FAQ says "for the rest of the game".
- How: fly (QCB+KK); Hard Drive or the air super (QCF+PP); DHC into the next character's super, DHC back into Sentinel (FAQ; SRK 4304 Dj_Clayface). In the runs a DHC back was refused; the blue flame showed on Sentinel's assist (A2) called after the DHC chain, not on a tag-in or a normal jump. Second report: win while flying: "then the next round starts, and sentinel has a blue flame" (SRK 17054 Mixah, 2006).
- Sources: FAQ (Will Moose 2001, "Sentinel Blue Flame Glitch"); web-community (Gary Lam glitch 10; oocities page); web-official (DC/Arcade, on the list); SRK 4304 "Sent blue flame glitch?", SRK 17054 "Random Sentinel glitch"; code-onyx "Sentinel blue flame glitch".
- Versions in the sources: DC and arcade (web-official); the FAQ gives none.
- Cause: the colour is palette line 3 set by `flight_color` (`src/s_pl34.c:2099-2103`: `color_flag = 1; ef_color_set( pl_w, 3, 2, 1 )`). It is put back only by `pl_color_set( pl_w, PC_DEFAULT )` and only behind `lw->color_flag`: in `pl34_main` (`s_pl34.c:343-348`), `flight_end` (`:1452-1465`) and the t_kick moves. Every other reset (`pl_color_set( pl_w, 1 )`: hit, tag-out, round start) copies only `col_cnt` lines, and `col_cnt_tbl[52]` is 2 (`src/pl_data_tbl.c:156-160`), so line 3 is never restored. `color_flag` lives in `tlocal`, which `pl34_tlocal_init` wipes (`s_pl34.c:2108-2115`) on `pl_change_set` (`src/pl_sub.c:421`), `act_win` (`src/pl_act.c:1934`), `dm_curse` and the tag paths. After a wipe the flag is 0 and the palette is still blue, so nothing clears it. Win path (read from the code, not run): `act_win` wipes `color_flag` at once, `pl_round_end_clr` clears `fly_flag` (`src/vs_sys.c:313`), the next round restores two lines. DHC path: `change_hyper` (`src/pl_team.c:482-532`) does not clear `fly_flag` (the counter and active tag paths do, `src/pl_tag.c:415, 555`), but its `pl_change_set( nw, pl_w )` runs `pl_tlocal_init` on the fighter who leaves (`src/pl_sub.c:418`), so `pl34_tlocal_init` wipes `color_flag` and `fly_timer` at the DHC tick while `fly_flag` stays 1 and the palette stays blue (seen in a run). The "freeze and stuck flight mode vs the CPU" report (SRK 17054) fits the same wipe: `fly_timer` becomes 0 and `--lw->fly_timer` wraps (Sint16), so the flight never times out until `pl_round_end_clr`. Confidence: high for the DHC path (seen in a run); medium for the win path (read, not run); low for the freeze.
- In our build: yes (no `#ifdef`), shown in round 3 for the DHC half: after the flight and a DHC chain, the rocket fist of Sentinel's assist burns blue-white where a normal one is yellow. The win-in-flight half was not run.
- The mod today: nothing.
- Fix idea: in `pl34_tlocal_init`, call `pl_color_set( pl_w, PC_DEFAULT )` before the `memset` when `color_flag` is set, or drop the `color_flag` gate and restore line 3 whenever `fly_flag` is 0. Only Sentinel is touched.
- Recommendation: **fix**: a visible stale palette with no gameplay value; a small change.

### 34-G3 The flight timer cuts a hyper combo in progress
- What happens: "Sentinel stops attacking in the Hard Drive when the Hikou runs out": the air Hard Drive ends when the 900-frame flight time runs out; the same does not happen to other fliers. Joo: when flight ends "the normal in progress is forcibly cancelled".
- How: fly, wait until the timer is nearly out, then Hard Drive (QCF+PP in the air) (GameFAQs 7603 Kao Megura, credit Chris MacDonald, "tested").
- Sources: GameFAQs 7603 Kao Megura; Joo sheet 10 right column.
- Versions in the sources: not stated.
- Cause: `pl34_main` counts `lw->fly_timer` down from 900 (`s_pl34.c:349-353`): `if( !--lw->fly_timer ){ if( pl_w->act_st == N_SPECIAL ) lw->fly_timer = 1 ; else flight_end( pl_w, lw ) ; }`. Only `N_SPECIAL` defers the end. The Hard Drive is `N_SUPER` (`hdrive_ck`, `s_pl34.c:148`), so `flight_end` runs in the middle of it and `pl_jump_ret` replaces the act. The same line cuts a flying normal (`N_NML_ATCK`). The gauge was spent at the flash (see 34-Q1). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: defer on `N_SUPER` too: `if( act_st == N_SPECIAL || act_st == N_SUPER ) fly_timer = 1`. Touches only Sentinel's flight end.
- Recommendation: **fix**: a hyper paid for and cut by a timer is a bug, not a technique.

### 34-G4 Magneto's Shockwave makes Sentinel's assist drones steerable
- What happens: the light drones of Sentinel as an assist normally fly straight; with Magneto on point doing Magnetic Shockwave and Sentinel as the first assist the player can steer them. The article says the super gives Sentinel the "Flying Screen" effect; Anotak reportedly found no other character or assist that does it.
- How: Magneto on point, Shockwave, Sentinel assist 1 (Sentinel Force).
- Sources: EventHubs, 30 Jun 2020, "Magneto Shockwave steers Sentinel's assist drones" (web-community).
- Versions in the sources: not stated.
- Cause: the light drone reads its master's stick word every frame into a 16-frame history and moves up or down by it (`shl34_01_fly`, `src/shl34_01.c:144-148`: `lw->hist[lw->wr] = pl_w->pl_sw_new`, bits 0x2000 and 0x1000). `pl_sw_new` is refreshed only for the point (`pl_sw_set` under `if( !pl_w->team_no )`, `src/pl_main.c:259-261`), so an assist's word is a stale value. Which path gives the assist a live stick word during Shockwave was not found (nothing in `src/s_pl2c.c` writes it). Confidence: not found (the stale-word read is the lead).
- In our build: unknown.
- The mod today: nothing.
- Fix idea: have the drones read the stick word only while the master is the point (or from a copy kept at the call).
- Recommendation: **decide**: one report, one article, and no cause. Ask whether to spend a test run on Shockwave plus the Sentinel assist.

## Unblockables and guard breaks

### 34-U1 The laser (HP and crouching HP) is unblockable on some defenders, and hits twice at random
- What happens: Sentinel's mouth laser (standing and crouching HP, "5HP", "c.FP", "Mouthbeam") cannot be blocked by a human defender who is falling, landing or arriving while the beam's tail is still on screen. The guides say the second hit is the unblockable one ("if an opponent lands on only the second hit, it is unblockable"), that the beam "hits twice randomly", and that he can follow with Rocket Punch xx HSF. The CPU blocks it.
- How: time the crouching HP so the bulk misses and the last part of the beam touches the defender as it lands: against a super jumper near the peak, an incoming character after a KO, an opponent falling off a Blackheart or Cyclops assist, or after a corner combo (`... Rocket Punch, pause, j.FP, j.HK` then c.HP "so the laser hits right as it disappears"). Air dashers, Storm and Cable (j.HP xx AHVB) can escape. The "5HP cannot be blocked: no proximity guard box" line of the code note is the same item.
- Sources: GameFAQs 24457 Vegita (Mouthbeam "recently discovered ... UNBLOCKABLE"); GameFAQs 14138 EasternPinoy ("one button projectile beams which can be unblockable"); wiki Sentinel (crouching HP "2nd hit unblockable ... in certain contexts"; "stomp ... then hitting the next character coming in with an unblockable"); code-jasper "Unblockables from missing proximity guard"; SRK threads 11716 "Corner combo to unblockable timing", 4103 "Sentinel unblockables", 27545 "Avoiding Sentinels unblockable w/ Magneto", 1016 "Sentinel fast and unfly", 4198, 18361, 22621, "c.HP unblockable" (SRK 2006, Mixah, System_1: "the hitbox lasts on the screen longer than the game thinks it's there").
- Versions in the sources: not stated (DC and arcade era threads).
- Cause: a human fighter enters guard only if `em_atck_out_ck` (`src/pl_act.c:1083-1095`) sees an ATK frame on a work the other side registered in the last frame; `act_guard_hold` leaves guard when `pl_guard_dir_ck` stops seeing one (`src/pl_main.c:1052`); the computer uses `range_box` instead (`src/em_ck.c:106-150`), which fits "only against humans". The beam's parts register in the hit check only on odd frames (`shl34_03_part_move`, `src/shl34_03.c:~197`: `if( Sys->game_timer0 & 1 ) hit_work_set( ew )`) while `hlw->b > 0`. The crouching version lacks the code that closes the hit phase: `pl34_stand_p_03` starts with prm 127 (`data/char_34.c:~700`), which `shl34_03_wait` reads to set `b = -1`; `pl34_crouch_p_03` (`data/char_34.c:~821`) has prm 0 and a single ATE frame (no ATK). So while the crouching beam retracts, its parts still hit (`b` stays 1) while the fighter's own frame has no ATK and the parts are in the list on alternate frames only: the pre-guard can drop on the frame before a hit, the "twitching in and out of block animation" SRK describes. The standing beam: the code note found no cause ("NOT explained"; `pl34_stand_p_02` has ATK from frame 0). The double hit: the code lets one part hit once (`hlw->b = -1`, `shl34_03.c:~178`), so the second hit has no cause found. Confidence: low for the exact frame; medium that the crouching retraction is where it lives; not found for the double hit.
- In our build: yes for a defender falling or landing. The incoming-fighter case is covered by 8 frames of auto guard (`pl_entry_land_ck`, system.md Guard), but a jumper or super jumper coming down is not.
- The mod today: `docs/balance/marvel/sentinel.md` lists "HP/2HP: fix the last active frame of the lasers being unblockable" as a plan; the code is unchanged.
- Fix idea: give `pl34_crouch_p_03` the 127 code on its first frame (the hit phase then closes with the retraction), and keep the parts in the hit list on every frame (drop the `game_timer0 & 1` gate or keep the head registered). If the cause is the pre-guard flicker, make `em_atck_out_ck` keep a beam work as "attack out" for the frames it is not in the list. Touches only Sentinel's two lasers.
- Recommendation: **fix**: already on the user's list; a test run (guard trace on a falling dummy, `MVC2_GUARD_TRACE=1`) would settle the frame.

### 34-U2 A hit that lands in the window after a super flash (drones into Hail Storm)
- What happens: Sentinel's drones (Sentinel Force) followed by Plasma Storm, DHC into Hail Storm just before the drones arrive: the defender, who was not yet blocking, is hit by the drones. "If you freeze the screen any projectile 1 frame before it hits it makes that projectile unblockable" (RisunoMeijin); others say it works only on a defender who is not already blocking. The sources also call it a guard break.
- How: `sent qcf+lk xx qcf+pp DHC hail storm` (SRK 39681, 2008, with a video).
- Sources: SRK 39681 "Sentinel drones into Hail Storm" (System_1, Mixah, RisunoMeijin); code-jasper "unblockable DHCs".
- Versions in the sources: DC and arcade era; not stated.
- Cause: during the flash the opposing side does not run and nothing is registered (`player_move`, `src/pl_main.c:187-192`; `hit_work_set` and `hit_ck0` skip while `game_stop`, `src/hit.c:41, 282`), then every opposing fighter gets `hit_stop = 10` (`hyper_ef_nml_move`, `src/hyper_ef.c:84-87`), and a fighter in hit stop does not run its act (`pl_move_fight`, `src/pl_main.c:313-322`): the defender cannot start a guard for the flash plus 10 frames. A defender already in `N_GUARD` stays guarded (`guard_ck`, `src/pl_dmg.c:577-600`). A DHC partner keeps running through the freeze (`stop_move_flag`, `hforce_init`, `src/s_pl34.c:1524-1529`), so the drones reach him sooner. Confidence: medium (the freeze half is read in full; the drone timing was not measured).
- In our build: yes. `guard_prot_ck` starts only after a guarded hit; the 8-frame auto guard is given only on landing, entry and get-up.
- The mod today: nothing.
- Fix idea (system level): give the defender a guard window when the flash ends (`auto_guard_timer` for a few frames, as landing does), or do not apply `hit_stop = 10` to a fighter holding back. Touches every hyper combo.
- Recommendation: **decide**: a system choice shared with every post-flash unblockable (Jin's Cyclone, Thanos 36-U1, Iron Man's Proton Cannon). See the system digest.

### 34-U3 Air guard breaks (drones, jump block, unfly)
- What happens: block a jump attack, then hit the defender when the block stun ends and the jumper has no air action left: drones (`lk sent drones (GB) c.hp, rp, HSF`), `s.hk (block) xx Rocket Punch (whiff) xx HSF`, a Rocket Punch after a corner `sj.LK, fly, sj.LK+Commando`, and "Sentinel can be guard broken after unflying". Against an incoming fighter in the corner (GameFAQs 9658): "activate the Swarm even before he comes onto the screen", hit at the peak of his entry, then use a standing Roundhouse after he blocks to launch him before he lands. The guides say guard breaks are "far from inescapable" (push-block on the way in, or take the hit).
- How: as written in the sources.
- Sources: GameFAQs 10987 Mazroth (guard-break lists); GameFAQs 9658 dragonkahn (lines 353-359, not stated as tested); SRK 4 threads of 2003 (System_1), 27 "Unfly Mode Explanation" (#20-25); wiki Sentinel.
- Versions in the sources: DC and arcade.
- Cause: the original rule that a normal jump gives one air action, read by the old air guard (`pl_guard_ok` -> `jump_atck_ck`, see 34-G1). Confidence: high.
- In our build: no, as far as the air action goes.
- The mod today: `jump_guard_ck` always returns 1 (`src/pl_act.c:1041-1045`): a jump attack or an air special no longer stops an air guard, and the 8-frame auto guard covers incoming fighters. What stays is the block stun itself (the defender cannot move while stunned) and the flash window of 34-U2.
- Fix idea: none needed.
- Recommendation: **covered**: removed by the mod's air-guard rule.

## Infinites and loops

### 34-I1 Normal, Rocket Punch, Hyper Sentinel Force, repeated (the "semi-infinite")
- Loop: "Rocket Punch xx HSF, s. fierce xx Rocket Punch, HSF, repeat from s. Fierce as needed" (Iceman 10322); "Fierce rocket punch xx HSF, standing fierce, fierce rocket punch xx HSF...repeat" (Mazroth 10987); "fierce mouthbeam xx Rocket Punch xx Hyper Sentinel Force, repeat" (Atom Edge 22349); "HP, Rocket Punch (HP), Super Rocket Fists, then repeat" (Gophn 7457); "Drone Super >> C.FP >> Rocket Punch >> Drone Super..." (Dane Miner 7533); "HP xx Rocket Punch xx HSF" (Vegita 24457); wiki "[Hp] XX Rocket Punch ... loops into itself on hit". Repeating part: a normal (HP or c.HP), Rocket Punch, then a hyper (HSF, Hard Drive, Sentinel Force super), again.
- Conditions: the HSF cancel must come "the MOMENT that the rocket punch makes contact" (Mazroth); on a point character it is a combo, on an unguarded assist "until the assist dies or he runs out of meter" (Atom Edge). Corner not required. Each pass costs one gauge level for the hyper.
- Sources: GameFAQs 10322 Iceman, 10987 Mazroth, 14578 ReCharredSigh, 22349 Atom Edge, 24457 Vegita, 57829 Hayato FAQ, 22878 Cammy guide, 23122 Storm guide, 7457 Gophn, 7533 Dane Miner; wiki Sentinel.
- What ends it in the original: meter ("It sucks a lot of meter"); damage scaling ("After the first 2 repetitions, damage scales way down", Mazroth).
- Against PDS: the normal and the Rocket Punch are counted per use (kind 1 by hit row, kind 2 by `pl_sp_type`); the hyper's hits are never counted (`pl_pds_on_hit` returns on `A_HYPER`). After 3 free uses each repeat loses a property (hit stun cut to 3/4, 1/2, 1/4), so the opponent is freed at about the 7th pass at the latest, and the normal and punch deal 80% of the use before. The pass count is also capped by meter (at most 5 hypers, one level each). So it is a short, costly loop, not infinite.
- Recommendation: **covered**: PDS plus meter end it; nothing to add.

### 34-I2 Fly, unfly and refly loops
- Loop: `launch lk, ff, lk, hp, unfly lk repeat` up to "~53 hits until dizzy on Doom, also Juggernaut/Magneto" (SRK 91989 FaRS13, 2010); `launch, sj, lk, lk, fly, lk, lk, unfly, lk, fly...` (SRK 5415); `launch, sj., sj.[lp, lk XX ff], (f.[lk, hp XX uf], uf.[lk XX ff]) repeat` (SRK 2990); `j.LK unfly, fly (repeat)` as a dead-body loop (SRK 2006); "Even without unfly mode, you can unfly and refly ad infinitum until you drop too low and hit the ground" (SRK 14409); the "50-hit" extended-unfly video of Demise.
- Conditions: unfly mode (34-G1) or a fast-fly string; a launched or hit-stunned opponent; "doesn't work on Storm: too slow" is the reverse claim for her own flight.
- Sources: SRK 91989, 5415, 2990, 14409, 6882, 17054; GameFAQs 24457 Vegita; wiki Sentinel.
- What ends it in the original: falling too low; unfly counts running out (34-G1); dizzy.
- Against PDS: every flight normal is a counted use (kind 1, per hit row). Each row keeps 3 free uses, then loses properties, and the 22nd use deals 1% and frees the opponent. A loop that alternates LK and HP has two counters, so it lasts a little longer, about 7 uses of each at the most before the opponent can tech. Air resets by PDS also hand the opponent an air recovery. Not infinite.
- Recommendation: **covered**: PDS bounds it; 34-G1 changes how long he can stay in the air.

### 34-I3 Drone traps in block stun (with Blackheart, Wolverine, Doom, Spiral)
- Loop: "Ducking hp+BH, guided drones, dhp, fly, deactivate, repeat" (SRK 6882 thread of 2012, Deathfist); "press sent's hp laser + BH assist, call sent's lk drones, then hp laser then call lk drones and repeat" (System_1, 2002); "Crouching fierce, HSF, crouching fierce, call Blackheart, short drones, repeat. ... escapable, though difficult" (Mazroth 10987); "attack a few times while calling drones, and do a mashed berserker barrage" (with Wolverine, SRK 2012); Spiral swords with Sentinel drones (SRK 4 threads).
- Conditions: the opponent is blocking; Blackheart, Wolverine or Doom assist.
- Sources: GameFAQs 10987 Mazroth; SRK 49 (Deathfist 2012), 2002 trap threads; Spiral threads.
- What ends it in the original: push-block, super jump twice (Sentinel follows with the flying HP), Cable, Strider's teleport, alpha counter; chip damage ("they lose 20% health via guard damage").
- Against PDS: PDS counts only unguarded hits (`pl_pds_on_hit`: "a hit not guarded"), so a block-stun loop is not limited by it. Guard damage and chip limit it.
- Recommendation: **decide**: the user should decide whether block-stun traps are in the scope of "infinites" (PDS does not touch them); the original escapes still exist in our build.

## Quirks

### 34-Q1 The gauge is paid at the flash, so a hyper that is cut before it is free
- What happens: "Gauge is spent when each part of a move lights up": for Hyper Sentinel Force the moment the fingertip flashes. "By skipping this flash action an HC can be used without spending gauge." Joo gives no recipe.
- How: not given.
- Sources: Joo system sheet (line 45).
- Versions in the sources: not stated.
- Cause: the cost is `pl_gauge_sub` inside `pl_hyper_flash` (`src/pl_sub.c:1449`), called by `pl_hyper_start` (`:1408`) from the animation's code (`hforce_wait`, `src/s_pl34.c:~1562`). A hyper that is interrupted before that frame (a hit on the startup, a tag) has paid nothing. Confidence: high for the rule; the recipe is not given.
- In our build: yes (a rule of every hyper).
- The mod today: nothing.
- Fix idea: none; charging at the command would change every hyper.
- Recommendation: **keep**: a rule shared by every hyper, a cut hyper is not a gain in play (the startup is vulnerable).

### 34-Q2 The air throw's hand and a start value outside the screen edge (Joo)
- What happens: "the throw is a hand travelling from the start point until contact with the screen edge, then explodes; bugs if the starting value is outside the screen edge", and the explosion erases projectiles on screen, including body-attached ones.
- How: not given.
- Sources: Joo system sheet AK item 88.
- Versions in the sources: not stated.
- Cause: not found. The hand is `shl34_00` dir 1 (`src/shl34_00.c`), not read for the edge case. Confidence: not found.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until the case is known.
- Recommendation: **decide**: no recipe; spend a test run only if the user wants the edge case measured.

## Port-only

None documented.

Infinites that other characters perform on Sentinel (Strider, Storm, Psylocke, Magneto, Ken, Chun-Li, Rogue, SonSon, Cable, Spiral, Amingo, Shuma-Gorath) are on those characters' pages.
