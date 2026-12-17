# Doctor Doom (0f)

[8 items kept (1 glitch, 3 unblockables and guard breaks, 4 infinites and loops, 0 quirks), 24 dropped as ordinary move properties, system items, Joo table cells with no mechanism, or claims the sources call false. Sources: see ../sources.md]

## Glitches

### 0f-G1 Joo's "counter bug" moves the opponent (H Viper into a delayed Photon Array)
- What happens: Joo's combo Doom13 is "H Viper > the opponent moves because of the counter bug > delayed Photon Array". Joo's summary: the counter bug moves the opponent by a counter, which enables chases (Doom, Thanos). The family is one of Joo's "overflow or desync" bugs; the recipe is not in the workbook.
- How: not given.
- Sources: Joo (joo-skill-combo.md line 396 combo Doom13, line 508 summary; joo-system.md line 11 and line 115).
- Versions in the sources: not stated (Joo's 2010 data).
- Cause: not found. Confidence: not found. Nothing in `src/s_pl0f.c` names a counter shared with the opponent; the effect is probably a fighter's state value left behind by another move, as in Venom's family (see 0e-G9).
- In our build: not reproduced (rounds 3 to 5, 6 round-5 attempts; no recipe): read as P2's counter tag (round 3) the tag-in fighter is carried by the Array like any other; read as the Variable Counter (`com_vcounter`, `src/pl_com.c`) P2 goes to act 29, his partner appears (a Colossus point's counter shows Ken's hyper) and he takes the Array with his x unchanged (347 to 341) until the hit pushes him; a later Variable Counter only guards. The beam hit nothing in these jobs (P2 stayed at x 346, vitality 200), so the page's route has no beam hit to move him from. The Array hits a fighter put anywhere on the screen (forced `pos_x` 0 to 500), the game's CPU stands in the flash and does not guard or counter, forced `catch_type` 6 or a hidden P2 changes nothing, and a forced `routine_1` 2 with no catcher crashes the game. P2's pad is not read in Cable's flash and beam, so no jump comes out before the Array. Joo gives no input for the counter bug.
- The mod today: nothing known.
- Fix idea: none until the recipe is known.
- Recommendation: **decide**: no recipe. Ask whether to spend a test run on Joo's Doom13 combo; the effect is a chase, not a freeze.

## Unblockables and guard breaks

### 0f-U1 Crouching roundhouse (2HK, "c.HK") unblockable
- What happens: the move is unblockable "at certain ranges" (FAQ-era guides), "about 80% of the time" if no assist, shot or hit stun is already out (SRK 1861, Mike_Z), more often in the arcade than at home. It works only against a human: the training CPU always blocks it. It is "hit box" dependent for some characters (SRK 19936 "The UNBLOCKABLE": easier on Magneto and Psylocke than Storm and Tron). The wiki says "can become unblockable". On XBLA "the Doom UB is still intact" (SRK 75488, 2009).
- How: wavedash in, 2HK at the right range; roll after being hit (GameFAQs 22349). System_1 (SRK 2005) names it with unfly and Sentinel's unblockable as "obvious glitches that everyone knows about".
- Sources: GameFAQs 22349 (Jeff Chan [Atom Edge]); wiki Doctor_Doom; SRK thread 1861 "Doom's unblockable" (BshidoHEAT 2003, Mike_Z 2004, System_1 2005); SRK 19936 "The UNBLOCKABLE" (shoultzula, Magnetro, Mixah); SRK 22621 "Guard Breaks/unblockable/crossups" (Mixah 2008: "only cable, sentinel, and doom have an unblockable attack ... the game actually prevents you from blocking because it thinks there's nothing there"); SRK 14340 "MVC2 Glitch List" (System_1, 2005); SRK 75488 (Xbox 360/PS3 bug thread, 2009).
- Versions in the sources: arcade, Dreamcast; the 2009 Xbox 360 and DC reports say it still works.
- Cause: `pl0f_crouch_k_02` (`data/char_0f.c:755-766`, Char_Crouch_K 2): the first three frames (4+2+2 = 8 game frames) have `atck` = 0; only the fourth carries ATK with hit box 42. The light and medium versions (`pl0f_crouch_k_00`/`_01`, `:731-751`) have ATK from the first frame. A human fighter enters guard only if `em_atck_out_ck` (`src/pl_act.c:1083-1095`) sees ATK on a registered work of the other side; the guard entry is `pl_guard_req_ck` (`src/pl_act.c:960-976`). `guard_ck` (`src/pl_dmg.c:577-600`) refuses a defender who is not already in `N_GUARD`. Frame order: `all_work_move()` then `hit_ck0()` in the same frame (`src/s_play.c:376-378`), and `pl_list_set` (`src/pl_team.c:433-465`) starts with a different side each frame (`Sys->game_timer0 & 1`), so on half of the frames the defender moves before the attacker's flag is up and takes the hit. That fits the sources: "about 80% of the time", "not unblockable on slow speed" (the frame parity shifts), and the training CPU blocking always (it uses the hit row's range box, `src/em_ck.c:106-150`, not the ATK flag). Confidence: medium (data and rule found; the parity is read from the code, not measured).
- In our build: yes, shown in round 1: Ryu (P2) holds down-back from the first tick and Doom's 2HK from a gap of about 108 hits him anyway (200 to 187, knock-down); it came out in 3 of 3 passes, so the frame-parity half of the sources' "about 80%" was not seen. The data is not under a `BUILD_DATE` block.
- The mod today: nothing. `guard_prot_ck` starts only after a guarded hit; the 8-frame auto guard is only for landings and entries (`pl_entry_land_ck`).
- Fix idea: set `ATK` on the three startup frames of `pl0f_crouch_k_02` (data only, Doom only). Better, audit every animation whose first ATK frame carries a hit box (a script over `data/char_*.c`): Sentinel's 5HP may be the same kind (code-jasper.md could not explain it).
- Recommendation: **fix**: a one-row data change; the move stays a low sweep. The user may want to **keep** it as a technique (the sources call it a known "glitch used in everyday play"): choose before the fix.

### 0f-U2 Air Photon Array is unblockable after the flash
- What happens: "It's frame 4, but if the opponent is not blocking already by the freeze, it is post flash unblockable." Also DHCing out of the air version leaves the lasers out.
- How: air Photon Array (QCB or HCB-type input as `com_array`, `src/s_pl0f.c:53`: F, DF, D, DB, B + P) used when the opponent is not already in guard when the flash starts.
- Sources: wiki Doctor_Doom (sections 1 and 3).
- Versions in the sources: not stated.
- Cause: the general flash rule, not Doom's data. During the flash the opposing side does not run (`src/pl_main.c:211-216`), `hit_work_set` and `hit_ck0` register nothing (`src/hit.c:41, 282`), so the pre-guard test sees no attack; at the flash's end `hyper_ef_nml_move` gives every opposing fighter `hit_stop = 10` (`src/hyper_ef.c:84-87`), and `pl_move_fight` (`src/pl_main.c:337-346`) skips the fighter's act while `hit_stop` runs, so it cannot start a guard for 10 frames. A fast first hit (the air Array's lasers land in about 4 frames) arrives inside that window. Doom's Array is not special: it is the fastest of the hypers. From code-jasper.md ("Unblockables from missing proximity guard, and unblockable DHCs"). Confidence: high for the mechanism, medium for Doom's timing (not measured).
- In our build: yes, shown in round 1: Doom's air Photon Array (63214+PP) against a Ryu who does nothing in the flash and holds back from the tick it ends; the lasers hit anyway (200 to 145), and with Ryu holding back from the start the Array is blocked (chip only).
- The mod today: nothing (system.md's guard protection and auto guard do not apply after a flash).
- Fix idea: at the flash's end do not hold the defender's act for 10 frames, or give the defender `auto_guard_timer` frames when `game_stop` ends (the mod does this on landing already). Touches every hyper combo, DHC and throw done during the freeze.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the air Photon Array stays unblockable after the flash for a defender not already guarding. Doom is one of several users; kept here for the pointer.

### 0f-U3 Guard break: jumping jab into the df+roundhouse launcher (and the incoming j.LP)
- What happens: Doom guard-breaks a defender: "Jump jab, land, OC.RH, then start the infinite" (SRK 2002, System_1; Cyclops: "same as Doom's, plus another j.LK"); an incoming character is guard-broken by Doom's j.LP (SRK 2006, newplayer, tech_master); "Doom jumping jab then df+roundhouse launcher" (GameFAQs 10987, guard-break list); an air FP throw at very low altitude can relaunch (SRK 89090, techable).
- How: as written. More set-ups from guides: corner `J.Jab` at the peak, then Air Photon Array, or then `D.T.Roundhouse` (D.T. is down-toward; the Shoryuken.com list quoted in GameFAQs 9003). Against an incoming fighter (GameFAQs 9517): method 1, a jumping jab, needs the opponent in the corner and the jump to begin before the incoming fighter appears; method 2, be in Flight Mode before the incoming fighter pops out, fly low, throw a Fierce Beam Gun (the incoming blocks it as he arrives), wait until the whole beam finishes, pause a little, then throw Photon Array.
- Sources: GameFAQs 10987 (guard-break examples); SRK 202 "MVC2: Guard Breaks" (System_1, FOBio 2002); SRK 19936 (incoming guard breaks, posts 25, 26, 39); SRK 89090 "unfly" (Deth-Scyanyde); GameFAQs 9003 ReCharredSigh (lines 2810-2811, Shoryuken.com's list, as relayed); GameFAQs 9517 John "dragonkahn" Le (lines 378-389, the author's method, not stated as tested).
- Versions in the sources: not stated.
- Cause: the rule of one air action per normal jump: after an air attack `jump_atck_ck` (`src/pl_act.c:1051-1057`) refused the air guard, so a fighter who jumped and attacked could not guard until landing. The incoming one-air-guard case: an incoming fighter had no guard on landing. The rest is Doom's chain. Confidence: high (it is the guard rule the mod removed).
- In our build: no for the air-guard half (`jump_guard_ck` always returns 1, `src/pl_act.c:1041-1045`); no for the incoming half (`pl_entry_land_ck`, `src/pl_main.c:1187`, 8 frames of auto guard on the landing). The launcher into the corner infinite is 0f-I2.
- The mod today: covered by the Guard section of system.md ("No limit of one air guard per normal jump", "No unblockable incoming setups").
- Fix idea: none.
- Recommendation: **covered**: guard rules of the mod.

## Infinites and loops

### 0f-I1 Infinite 1 (FAQ): flight loop
- Loop: LK, MK, /\, sj.LK, sj.MP, sj.HK, fly, LK, MK, HK, fly, LK, MK, HK, fly(LK, HK, fly); repeating part: the bracketed `fly(LK, HK, fly)` (the FAQ marks nothing else).
- Conditions: not stated; flight.
- Sources: FAQ (Will Moose 2001, section "Doom", lines 329-333).
- What ends it in the original: nothing stated (the opponent's recovery or the flight timer, about 6.5 seconds).
- Against PDS: the repeat is two air normals (LK, HK), each a new use per loop. Free uses are 3 each; the fourth use cuts the hit stun, then the opponent can tech at once; the 22nd use frees. In practice the loop ends by the 7th pass. Flight (a special without a hit) is not counted. Reverse beat does not stop it (each fly restarts the string), PDS does.
- Recommendation: **covered**: PDS.

### 0f-I2 Corner flight infinite
- Loop: `Launcher, sj.lk, sj.mp, sj.hk, Flight (qcb+2k), [sj.lk, sj.mk, sj.hk, Flight] x2, [sj.lk, sj.hk, Flight] xINF` (GameFAQs 12007, Joseph Christopher); `launch, sj. lp, sj. lk, sj. mp, up+rh, [ff+lk, mp, up+hk]` repeat, at the top `[ff+lk, mk, down+rh]`, optionally `APA` and an air dash down for OTG (SRK 13962, System_1 2005); `launch, sj.lk, sj.mk, sj.hk xx fly. unfly. repeat... lk, hk xx fly, unfly` (SRK 89090, MadTitan 2010: Doom "does not need unfly"; its dive kick counts as a special); `launch, sj.LK, sj.LP, Dive Kick xx Fly, [F.LK, F.LP, Dive Kick xx Fly]` (SRK, Deth-Scyanyde 2010; the old version fails on Storm, Ryu, Cammy, Mega Man, Spiral). A fifth notation: `crouch (Short, Forward, Fierce), superjump (Jab, Short, Strong, Forward, Roundhouse xx Flight Cancel, Short, Roundhouse xx Flight Cancel, Short, Jab, Roundhouse xx Flight Cancel, and so on` (GameFAQs 9517 John "dragonkahn" Le, lines 409-412, corner), "Alternate cycles between Short-Roundhouse and Short-Jab-Roundhouse." Repeating part: `[sj.lk, sj.hk, Flight]` or `[f.LK, f.LP, Dive Kick xx Fly]` or `[sj.Short, sj.Roundhouse xx Flight Cancel]`.
- Conditions: corner; needs a launcher, flight, and for the dive-kick version the opponent's height ("once you get them high enough"). Not on every character.
- Sources: GameFAQs 9517 (dragonkahn, lines 409-412, notation without a test note); GameFAQs 12007, 14578 (ReCharredSigh, "his corner infinite", no notation); wiki Doctor_Doom ("corner only", "the most important use [of flight] is his corner infinite"); SRK 89090 "unfly" (MadTitan, Deth-Scyanyde), SRK 13962 "Doom Photon Array glitch/ Infinite" (System_1).
- What ends it in the original: nothing; the opponent's dizzy at best.
- Against PDS: a pass repeats `sj.lk`/`sj.hk` (or `f.LK`/`f.LP`/the dive kick), each one counted separately. Free uses 3; after that the strongest property is lost use by use; the opponent can air tech by about the 7th pass; the dive kick (a special) counts as its own move. The 22nd use deals 1% and frees. The dive kick's bounce or hard-knockdown property, if any, goes first. The "unfly" part (system: the stale `jump_atk_cnt`, `src/pl_act.c:1836-1841`) is a different item, written on the system page.
- Recommendation: **covered**: PDS ends it within about 7 passes. A test run on the corner loop would confirm.

### 0f-I3 Doom assist and Doom-on-point trap loops (Blackheart, Captain Commando)
- Loop: `J.Fierce with Doom until they super jump, then call Blackheart, super jump back and toss 2 Photon Shots, rinse and repeat` (GameFAQs 14578); `[SJ.Roundhouse -> air dash up/back (call CapCom) -> Flight, Photon Shot x2]` repeat (14578, from dragonkahn's FAQ); `Jump back hp, all day. If they sj, call BH and SJ hp, then fire photons` and `call Doom-b, NJ back [hp or hk] x2, SJ hp or hk, air dash back, hold towards, hp or hk, land, repeat` (SRK, Deathfist 2012: "They lose 20% health via guard damage every time you do this"). Repeating part: the whole string.
- Conditions: Doom on point with Blackheart or Captain Commando as the assist, or Doom as the Doom-B assist; the opponent guards. Escape named by the sources: Cammy, Iceman, a snapback.
- Sources: GameFAQs 14578; SRK 295 "MVC2 Lockdown Thread" (Deathfist 2012, post 21).
- What ends it in the original: the opponent's escape or a mistake; "Builds meter insanely fast and locks the opponent down".
- Against PDS: PDS counts hits that land on a fighter in a combo, not guarded hits. A blocked trap is not limited. Reverse beat and guard rules do not touch it either (the guard protection only starts after an overhead or low).
- Recommendation: **keep**: a block-string trap with counterplay, as the sources say, not an engine fault.

### 0f-I4 Joo's pattern 78: "chain, immediate second jump" (develops into an infinite)
- Loop: Joo's notation `78 チェーン＞即２段` (chain > immediate 2nd jump), "永パに発展" (develops into an infinite). Doom's cell: combo "Chun-Li24". Repeating part: not given.
- Conditions: not given (Joo warns the sheet's cells are shifted by one column). Round 5 (6 attempts) did not reproduce it: Doom's chain, jump cancel and immediate double jump (the `2+HK` launcher whiffs at the range tried, so no jump-cancel state is reached), air chains with an immediate double jump on an opponent held in the air, Chun-Li24 as written (LK, MK, a jump, `cc` 1 to 2: the string does not carry), Doom's flight version and forced loops on a pinned opponent (`cc` 3 at most) each end in an ordinary combo and a landing; holding the stale air-attack count `jump_atk_cnt` at 0 changes nothing.
- Sources: joo-skill-combo.md (pattern 78, line 321; summary line 524).
- What ends it in the original: not stated.
- Against PDS: unknown (the loop's moves are not named). Chains: reverse beat allows each normal once per string, and the "immediate second jump" loop repeats normals, so both rules apply.
- Recommendation: **decide**: no notation; add a test run only if the user wants every Joo infinite checked.

## Quirks

None documented.

## Port-only

None documented. (The 2009 report that "the Doom UB is still intact" on the Xbox 360 concerns the old item 0f-U1, not a port-only one.)
