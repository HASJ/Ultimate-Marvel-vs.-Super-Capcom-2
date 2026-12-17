# Spiral (31)

[11 items kept (3 glitches, 2 unblockables, 5 infinites, 1 quirk), 9 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: Teleport Dance having no start-up and avoiding beams, and its placement by held button (a property: `tele_wait`, `src/s_pl31.c:1402-1424`); Dancing Sword and Alpha assist oddities (swords refresh to 6, a hit removes them all, the sword sequence in the assist, Zangief's 6th hit whiffing); Six-hand Grapple, Power and Speed Dance lengths and assist types (properties; the Dance glow is 600 frames, `s_pl31.c:1500`, the wiki says 12 seconds); the fierce grab being mashable and her snapback combo; the Ryu / Anakaris / Spiral partner-order DHC miss (team order, not a bug); the Ruby Heart barrel and Rogue Power Drain behaviours (those pages); Joo's Start-button and "Super Option" and "SpiralJK投げ" notes (no recipe or "unsure"); the Captain Commando / Spiral "throw glitch" (no detail); the sword loop with Zangief gamma on Silver Samurai is kept as 31-I4 and not repeated on his page beyond a pointer.

Code of the character: `src/s_pl31.c` (moves), `src/shl31_00.c`, `src/shl31_01.c` (swords). Metamorphose is `pl31_sp_metamor`; the "Maximum Speed" level 3 state is `lw->maxspeed_flag` (`s_pl31.c:1647`). PDS knows her dances as an install (`PDS_INST_SPIRAL_DANCE`, `src/pl_pds.c:206`) but `pds_exempt_installs` (`src/pl_pds.c:56`) lists only Hayato's field, so none of her dances exempts her moves from PDS.

## Glitches

### 31-G1 Spiral teleport: Metamorphose and jumping LP switch sides with Juggernaut
- What happens: after her level 3 super, jumping toward Juggernaut and pressing LP just before landing makes the two switch sides. The FAQ says it only works on Juggernaut; the warganic page describes the same teleport without naming him.
- How: Metamorphose (`QCB+LP+HP`), get close, jump toward Juggernaut, `j.LP` just before landing.
- Sources: FAQ (Will Moose 2001), "Spiral Teleport Glitch"; oocities warganic page, glitch 4; code-slate.md "Spiral teleport".
- Versions in the sources: Dreamcast and arcade.
- Cause: while `maxspeed_flag` is set every punch is a throw attempt: the jump punch frames (`Char_Super 5` and `6`, `data/char_31.c:1923-1941`) carry no attack box, only a throw reach (`frame_box31.c:100,109`), and `sp_punch_move` (`src/s_pl31.c:1866-1882`) tests `pl_catch_ck` and then `pl_catch_ck2`. `pl_catch_ck2` (`src/hit.c:306`) goes straight to `catch_ck` and skips the stance and down checks of `catch_stance_ck` (`hit.c:321`), so an airborne Spiral can grab a standing fighter. Juggernaut's catch box (`data/hit_29.c:247`, box 240) is the widest in the cast, so the reach overlaps while she is far from him or past his centre line. `catch_pos_set` (`src/pl_dm.c:40`) then moves him in front of her: the sides swap. Confidence: medium (read from the code and the box numbers, not run).
- In our build: yes (no `BUILD_DATE` block on this path), shown in round 1: Spiral's Metamorphose jumps toward Juggernaut and she presses LP above him (a throw attempt with the Metamorphose on): he is moved to her other side and they swap sides; it caught even with LP pressed early in the jump.
- The mod today: nothing.
- Fix idea: from code-slate.md: in `sp_punch_move` use `pl_catch_ck` only for an airborne Spiral, or require the victim's stance and side as `catch_stance_ck` does. Touches only her sped-up air punches. The same test would show whether Hulk, Sentinel or Colossus (wide catch boxes) also swap.
- Recommendation: **decide**: a position swap from a throw that should not reach is a bug, but players use it as a cross-up trick with a cost (a level 3 gauge); the user chooses to remove it or keep it for Juggernaut.

### 31-G2 Metamorphose stops grabbing at the very end of its timer
- What happens: at the last moment of the speed-up the punch stops grabbing.
- How: sped-up punch in the last frames of the 420.
- Sources: Joo `03_Skill2` sheet 033 "timed moves" (line 268; index item 11, line 514).
- Versions in the sources: not stated.
- Cause: `glow_maxspeed` (`src/s_pl31.c:397-411`) counts `glow_timer` (420, `s_pl31.c:1649`) down and, at 0, clears `maxspeed_flag`. A punch already started keeps its throw frames (`sp_punch_move` does not read `maxspeed_flag`, `s_pl31.c:1866`), so the code should still grab. The claim does not match. Confidence: low. The wiki says Metamorphose lasts 8 seconds; the code gives 7 (420 frames).
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until seen.
- Recommendation: **keep**: a timed-move edge with no harm; the wiki's 8 seconds against the code's 7 is a doc question, not a bug.

### 31-G3 Super flash before the teleport: she "stayed up there"
- What happens: Higher-Jin reports that Spiral activated a super flash before her teleport and "stayed up there": he could move and use normals; odd swords during the flash; Bison taking a long time to descend.
- How: not stated.
- Sources: SRK thread (#1 Higher-Jin, 2004-04-10).
- Versions in the sources: not stated.
- Cause: not found. `tele_in` (`s_pl31.c:1427-1437`) sets the air state and `jump_atk_cnt = JATK_ONE` when she ends above the ground; a flash that interrupts `tele_out` or `tele_wait` (`s_pl31.c:1389-1424`) while she is hidden (`disp_flag = 0`) would leave her state as it is. Confidence: not found.
- In our build: not as reported, shown in round 1: Spiral vanishes in her Teleport Dance and Ryu's Shinku Hadoken flash freezes the screen while she is hidden (or during the vanish); when it ends she comes back in the air above him, falls and is hit by the beam. She does not stay in the air or get control there: the flash only holds the teleport's timers.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: one anonymous report, no inputs; needs a test run (hyper DHC or counter during the teleport's hidden frames) or drop.

## Unblockables and guard breaks

### 31-U1 Metamorphose punches (level 3) cannot be guarded unless the defender is already guarding
- What happens: with Maximum Speed on, her punches in the air or on the ground are throw attempts; the wiki calls them unblockable. Joo writes that it "activates on first hit, then physical, so blockable". Hyper Metamorphose (the team version) is blockable and weaker.
- How: Metamorphose, then `P` (`HP` is slower with a little more reach).
- Sources: SuperCombo wiki Spiral page (sections 1 and 3); GameFAQs 7603 Kao Megura (line 499, designed); Joo item 83 (line 214); SRK thread (srk-4 #40 list).
- Versions in the sources: not stated.
- Cause: the punch frames have no attack flag: `Char_Super 5` and `6` (`data/char_31.c:1923-1941`) carry `atck = 0` on every frame, where her snapback frames carry `ATK` (`pl31_extra_02`, `char_31.c:1943`). The human's guard starts only if the other side has `ATK` on a frame in the hit list (`em_atck_out_ck`, `src/pl_act.c:1083-1095`, code-jasper.md), so a fighter standing and holding back is never put into `N_GUARD` by it. The throw then catches him (`catch_ck`, `src/hit.c:335-349`). A fighter already in `N_GUARD` or `N_AIR_GUARD` (guard stun from an earlier hit) cannot be caught (`hit.c:340-341`), which is Joo's "blockable". Confidence: high for the data and the check; the swing to "unblockable" depends on the defender not being in guard stun.
- In our build: yes.
- The mod today: nothing: the 8 frames of auto guard are for landings (`pl_entry_land_ck`), and guard protection needs a guarded first hit.
- Fix idea: give the throw frames `ATK` (a data change in `pl31_super_05` and `06`), as the code-jasper.md fix does for Doom's crouching HK. That makes a holding defender guard in time and the throw whiff on him, the way a normal throw does not whiff but is not guardable either; the user decides what "level 3 throw" should be.
- Recommendation: **keep**: a designed level 3 throw with a gauge cost and a short time; it cannot be a guard-break because a defender in guard stun is safe.

### 31-U2 Spiral knife guard break on a normal-jumping or incoming defender
- What happens: a thrown knife blocked in the air, then a launch when the guard stun ends: the one-air-action rule leaves no second block before landing.
- How: "Spiral knife, pause, launch" against a normal-jumping or incoming opponent. The Shoryuken.com list gives `Dancing Sword, C.Roundhouse` (a thrown sword in the air, then the launcher).
- Sources: GameFAQs 10987 Mazroth (lines 1432-1441); GameFAQs 9003 ReCharredSigh (line 2818, as relayed, not tested); SRK thread (#8 gbursine, 2002-09-19: expanding swords or one sword shot, the follow-up asked).
- Versions in the sources: not stated.
- Cause: the original gate `pl_guard_ok` asked `jump_guard_ck`, which needed `air_guard_cnt == 0` and both jump-attack nibbles (code-jasper.md). In this tree `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`) and the incoming fighter's landing gets 8 frames of auto guard (`pl_entry_land_ck`, `src/pl_main.c`). Confidence: high.
- In our build: no.
- The mod today: system.md, Guard: "No limit of one air guard per normal jump", "No unblockable incoming setups".
- Fix idea: none.
- Recommendation: **covered**: no limit of one air guard; auto guard on the incoming fighter's landing.

## Infinites and loops

### 31-I1 Speed Dance semi-infinite (`Speed Dance, [dash-in, s.lk, s.hk] xINF`) and the 28-hit sword loop
- Loop: Joseph Christopher: `Speed Dance (qcb+2k), [dash-in, s.lk, s.hk] xINF`; afroshouji: repeating Speed Dance sword hits, 28 hits (14 sets) before dizzy; SRK thread (#5 Augmint, 2004-01-18): in the corner with Sentinel drones `d+Lk and drones, d+mk, standing hk, speed up, dash in lk, hk, dash in lk, hk, repeat`; (#6 Banshee): anywhere `short-forward-fierce-DRONES XX speed up dash short-roundhouse-short roundhouse`; (#4 Pryde) `Speed up, lk, rh, call Doom, repeat`; repeating part: `dash-in, s.lk, s.hk`.
- Conditions: Speed Dance on (600 frames in the code, `s_pl31.c:1500`); corner for the drone version.
- Sources: GameFAQs 12007 Joseph Christopher (lines 745-748); GameFAQs 8167 afroshouji (lines 6924-6930); GameFAQs 24457 Vegita (lines 2517-2527); SRK thread "Speed Up infinite" (#5 Augmint, #6 Banshee, #4 Pryde, 2004-01); SRK thread 1175 (#2 gbursine, 2003-04-10: "no practical infinities, a semi-infinite with her speedup super").
- What ends it in the original: dizzy at 28 hits; the Dance timer.
- Against PDS: `s.LK` and `s.HK` (and the dash) once per loop each: free to the 3rd loop, hit stun cut from the 4th, the opponent freed at the 7th; sword hits of the Dance count as the use of their own move. Dizzy would end it earlier.
- Recommendation: **covered**: PDS.

### 31-I2 Kick Throw infinite (away from the corner)
- Loop: "the Kick Throw infinite is when Spiral performs a short AC, then does a Kick Throw away from the corner, relaunching you before you can land from the throw and doing it again"; another guide: `c.Roundhouse` launcher, super-jump `Jab, Short, Strong, Forward`, then the Leg Throw; Spiral lands first and can relaunch. Repeating part: short air combo, air kick throw, relaunch.
- Conditions: away from the corner; "learn to tech the throw as soon as you see it coming". The second guide says the throw "can't be rolled out of, but I think it is escapable" (credited to ShadowLady).
- Sources: GameFAQs 24457 Vegita (lines 2698-2701); GameFAQs 8319 Gotenks2000 (lines 243-246).
- What ends it in the original: the opponent's throw tech.
- Against PDS: the throw is not counted (a hold or throw keeps what it does; `pds_strip_set`, `src/pl_bounce.c:981-1008`; `catch_hit_set`, `src/pl_dmg.c:2277`, does not call `pl_pds_on_hit`), but the short air combo is: its normals lose their air recovery refusal from the 4th loop and the hit stun after, so the opponent can tech out of the combo part and the loop ends by about the 7th loop. Not tested.
- Recommendation: **covered**: the normals in the loop are counted; confirm with a test run (the throw is the repeating element, the air combo before it is what PDS cuts).

### 31-I3 Block-stun traps with Sentinel Ground, Sabretooth and Doom (permanent blockstun)
- Loop: Vegita: `Spiral can rush you, perform a standing HP for a few hits while calling Sentinel, throw 3 swords at you, load swords while Sentinel's drones are hitting, then rush you again`; b0x0rzkirb0: "she can pin you down, call Sentinel ... throw swords ... repeat ad nauseum"; Joseph Christopher: Dancing Swords, throw all, call Sabretooth after the second sword, "indefinitely", works on 24 of the 56; SRK thread 1175 (#2 gbursine): `1-jump 2-load swords (HCB+P) 3-throw swords (mash low punch) ... 4-rejump and throw swords going up, after the next load and throw, on the way down call sentinel assist`, and the close trap; SRK thread (Deathfist, 2012): the Spiral-Sabertooth long-distance trap "cannot be escaped except by push blocking" and "60 real seconds later he'll still be in block stun".
- Conditions: Sentinel Ground, Sabretooth projectile or Doom assist; the defender blocks.
- Sources: GameFAQs 24457 Vegita (lines 2566-2621); GameFAQs 57829 b0x0rzkirb0 (lines 3366-3371); GameFAQs 12007 and 8306 Joseph Christopher (lines 800-813, 1224-1229); SRK thread 1175; SRK thread (#21 Deathfist, 2012-12-03).
- What ends it in the original: Guard Cancel then super jump, an invincible Alpha Counter, Hyper En'ou with Guard Cancel, a timed pushblock then an invincible assist; the "alpha counter" escape (Christopher).
- Against PDS: not limited. PDS counts only hits that connect (`pl_pds_on_hit`, called after the guard check in `pl_damage`, `src/pl_dmg.c:281`); a blocked string is guard stun, not a combo. Each hit does chip (3 swords and 3 drones are 6 points a cycle). What the mod gives the defender: pushblock (unchanged) and the PBGC invincible start, and the Red Pushblock for a gauge level, which push every opposing fighter on screen away: the trap's point and assists leave range.
- Recommendation: **decide**: whether guard-stun traps need a rule; the user chooses (for example guard stun counting toward PDS, or a limit on chained guard stun). Needs a test run (Spiral against a dummy with Red Pushblock and PBGC available) before a fix.

### 31-I4 Air-dash sword loop with Zangief gamma on Silver Samurai (`Spiral01`, `Spiral08`)
- Loop: Joo `01_Combo` sheet 004 (lines 368-369): `｛Ｄ＞小Ｋ中Ｋ大Ｋ＞剣飛ばしＡ＞Ｄ＞小Ｋ中Ｋ大Ｐ＞剣飛ばしＡ＊４＋ザンギエフγ＞剣装備｝＊Ｎ`: air-dash chains, sword throw A x4 with Zangief gamma, equip, xN.
- Conditions: Silver Samurai (`Spiral01` pattern none; `Spiral08` corner, patterns 2, 166, 217 "can loop but cannot be generated").
- Sources: Joo `01_Combo` sheet 004.
- What ends it in the original: `xN`.
- Against PDS: LK, MK, HK and HP once or twice per loop plus the sword throw (a counted special) and the assist's moves: free to the 3rd loop, freed at the 7th. His Ice armor does not change that (see 2f-I3).
- Recommendation: **covered**: PDS.

### 31-I5 Team and archive notes (Spiral-Cable AHVB; Sentinel/Spiral `c.HP, call projectile assist, HSF`)
- Loop: Mazroth: Spiral-Cable AHVB chain ("alpha countering out isn't an option", jumping or pushblocking out do not work); Sentinel/Spiral `Crouching fierce, call Spiral projectile assist, HSF, repeat` (5 repetitions); zachd.com lists one Spiral video.
- Conditions: team set-ups with Cable or Sentinel.
- Sources: GameFAQs 10987 Mazroth (lines 1256-1259, 1315-1317); zachd.com (web-community.md line 315).
- What ends it in the original: 5 repetitions for Sentinel/Spiral.
- Against PDS: the hyper (AHVB, HSF) is never counted, the `c.HP` and the sword assist each are; a loop made only of hypers is not limited. Here a normal and an assist repeat with the hyper between, so PDS frees the opponent by about the 7th repeat (the hyper does not reset the count). Not tested.
- Recommendation: **covered**: PDS, with a note that hyper-only loops are not limited (see 31-I3 and 34-sentinel).

## Quirks

### 31-Q1 Neutral stick blocks everything (including cross-ups) inside her trap
- What happens: "if done correctly, you can leave the joystick in neutral and the person will block everything even if it's a crossup; it just has to be done very quickly."
- How: stay in guard stun in her trap; do not hold back.
- Sources: SRK thread 49698 (#29 Magnetro, 2008-11-07).
- Versions in the sources: not stated.
- Cause: a fighter in guard stun is kept in guard by `auto_guard_timer`: it is set to 8 while `guard_timer` runs (`src/pl_main.c:1173`) and `guard_ck` accepts `auto_guard_ck` (`src/pl_dmg.c:655`), so a hit within 8 frames of the last guarded one is guarded with no stick input. Confidence: medium.
- In our build: yes.
- The mod today: guard protection extends it for hit stops after an overhead, low or cross-up (`guard_prot_ck`).
- Fix idea: none.
- Recommendation: **keep**: the guard-stun auto guard is how every character plays; it is what makes the trap in 31-I3 feel permanent.

## Port-only
None documented.
