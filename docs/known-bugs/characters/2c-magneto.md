# Magneto (2c)

[22 items kept (3 glitches, 3 unblockables and guard breaks, 14 infinites and loops, 2 quirks), 16 dropped as ordinary move properties, other characters' or system items, tactics or vague claims (detached energy hitboxes on standing HP and the second crouching LP; Shockwave missing a downed opponent outside a two-frame window, an OTG rule of its hit rows; Hyper Grav doing nothing after a KO, which `shl2c_03_ck` wants: `if( !pl_w->target_w->vital_new ) return 0`, `src/shl2c_03.c:297-305`; the unrollable HK throw; the 1-frame c.LK opener and its hit on a jumping opponent, which are the First Attack glitch of the system page; the auto-block of a very early triangle jump, which is the landing auto guard; Maximum Spider as a cross-up, on Spider-Man's page; two supers at once with Iron Man; the Ruby Heart glitch loops, on Ruby Heart's page; the endless bounce of a snapback on an assist, on Storm's page; the "possibly an infinite", "about 6 infinites" and "seemingly an eternity" lines; the triangle-jump approach and fierce stall, which the guide calls tactics; Joo's item 64, an unclear Gravitation escape; his projectile assist hitting twice, one forum post; Sakura's jump-in loop, where Magneto is not shown to be the victim; a c.Roundhouse used as the second hit after an OTG, which sends the opponent in a high arc over his head so that Hyper Grav connects cleanly, GameFAQs 8016, a move property). The 2009 port's Tempest chip is under Port-only. Sources: see ../sources.md]

His code is `src/s_pl2c.c`; the shots are `src/shl2c_00.c` to `shl2c_03.c`, the effects `src/pls2c_00.c` to `pls2c_02.c`. None of these files has a `BUILD_DATE` block, so the arcade and Dreamcast builds are the same for him. The mod's changes to him are in `docs/balance/marvel/magneto.md` (Hyper Grav cannot be mashed out of and lasts its 64 frames, the held side may counter-tag, Beta assist is the HK version, 5HP bounces an airborne opponent off the wall). Where a rule of the mod bounds a loop below, it is named there.

## Glitches

### 2c-G1 Shockwave makes Sentinel's assist drones steerable
- What happens: with Magneto on point doing Magnetic Shockwave and Sentinel as first assist, the drones can reportedly be steered. The report says the super gives Sentinel the Flying Screen effect.
- How: Magneto on point, Sentinel assist 1, Shockwave as the drones appear.
- Sources: EventHubs, 2020-06-30 (web-community).
- Versions in the sources: not stated.
- Cause: the whole entry is on `34-sentinel.md`, item 34-G4. Nothing in `src/s_pl2c.c` writes a stick word for an assist. Confidence: not found.
- In our build: not as reported, shown in rounds 2 and 3: the drones' positions are the same tick for tick with the stick up, neutral and down, with or without Magneto's Shockwave, so neither the stick nor the Shockwave steers them; the drones fan out and climb by themselves as part of their normal flight. The page's steering is not reproduced.
- The mod today: nothing.
- Fix idea: the one on 34-G4 (the drones read the stick word only while the master is the point).
- Recommendation: **decide**: see 34-G4; one article and no cause, so a test run would be the next step.

### 2c-G2 Hyper Gravitation into Magnetic Tempest counts as a combo
- What happens: Hyper Grav is blockable once it appears, but if Tempest is entered as the magnets come out, the Tempest hits count as one combo with the Grav. A forum post says a player ("RowTron") "appeared to cancel a hypergrav with a hyper-grav tempest". A guide says the action stops but Hyper Grav keeps going.
- How: Hyper Grav as the launcher connects, Tempest command before Grav "even materializes". Timing limits from a guide: done too slowly the Hyper Gravs will not combo into the Tempest; done too quickly the Hyper Gravs do not form at all, though Magneto still says "Hyper Grav"; either strength of Grav works (the roundhouse one has more range); and an opponent who mashes buttons and shakes the stick fast enough after the Grav hits "can be released before Tempest hits" (stale in the mod, where the Grav cannot be mashed out of).
- Sources: GameFAQs 7346 (Lemur-X) and 10322 (Iceman); GameFAQs 8016 3pwood (lines 612-628, not stated as tested); SRK thread 6882 "Extended unfly?" (post #22, System_1); wiki (Magneto); `code-jasper.md` "Super Flash glitch".
- Versions in the sources: not stated.
- Cause: found in part, by reading the code, not by running it. Grav is a special: `grav_move` sets `cancel_timer = 16` the frame the four magnets are made (`shl2c_03_set`, `src/s_pl2c.c:775-781`). A hyper may cancel a special while `cancel_timer` is above zero (`sp_ok_hyper_ck`, `src/pl_com.c:1836-1853`), so Tempest can start inside that window. The magnets are works of their own (`CHAIN_SHL`, `src/shl2c_03.c`) and go on while Magneto is in the Tempest: `shl2c_03_ck` (`:297-305`) stops them only when his `routine_1` is not zero, and the Tempest keeps it at zero. A magnet that holds the opponent (`shl2c_03_fly`, `:193-215`) leaves him caught, and the Tempest's rocks then hit a caught fighter. The flash freezes the plain `CHAIN_SHL` works, so the magnets wait out the flash (`src/all_move.c:41-46`, as `code-jasper.md` lists). `code-jasper.md` could not find "projectiles advance" in this code, and neither could I. Confidence: medium for the cancel, not found for "four frames".
- In our build: yes.
- The mod today: Hyper Grav is now unmashable for its 64 frames, and the held side may counter-tag (`docs/balance/marvel/magneto.md`; `docs/balance/system.md`, Counter-tag). So the "unmashable" half of this combo is now the normal rule, and the old wiki line "the opponent can mash out of Hyper Grav" is no longer true.
- Fix idea: none needed. To close the cancel window, drop `cancel_timer = 16` at `src/s_pl2c.c:781`; that also removes Grav into Shockwave and Forcefield.
- Recommendation: **keep**: a staple of his, bounded by two bars of meter per use; the balance file already changed the Grav on purpose.

### 2c-G3 Ice Metal glitch: a snapback during Magneto's throw leaves an armoured fighter invisible
- What happens: Magneto throws Metal Zangief (or a Colossus with Super Armor, a Rogue with stolen Hyper Armor, a Silver Samurai in Touki Koori x3), and a snapback while the victim is held leaves him invisible until he stands a second time or another Zangief's SPD brings him back.
- How: ground or air P throw (`pl2c_catch`, `src/s_pl2c.c`), then a snapback while the victim is frozen.
- Sources: FAQ (Will Moose 2001, "Ice Metal Glitch"); GameFAQs 7603 (Kao Megura); EventHubs video report 2021-04-01; `code-flint.md` "Ice Metal glitch".
- Versions in the sources: not stated.
- Cause: the whole entry is on `09-iceman.md`, item 09-G1 (and `01-zangief.md`, 01-G1): `pl_damage` would take the armour branch for a hit on a fighter with `armor_flag` and put a `PL_CAUGHT` victim back to stand while the thrower still holds him (`src/pl_dmg.c`). But Magneto's throw leaves the victim `catch_type` 0, and `pl_move_fight` sets `dm_flag` to 0 for that on every frame of the hold (`pl_move_fight`, `src/pl_main.c`), so no snapback reaches the branch in the hold. Magneto's throw does not use Iceman's tint effect; his hold effect is `pls2c_02`. Round 5 recorded the glitch with the snapback after the throw was over and the victim in the thrown flight (`routine_1` 3), at the wall and with the armour, and there the snapback's hit does reach `pl_damage` (`routine_1` 3 is not `PL_CAUGHT`, so `dm_flag` is not zeroed) and takes the armour branch (`GUARDTRACE armor pl1 ... armor=1 via=flag`, the only armour line of the pass, 56 frames after the snapback's first active frame; `armor=0 via=-` on an unarmoured control); that branch did not put the victim back to stand here. He was hidden by the last step of `dm_snap_move` (SYS-G12). Confidence: high (traced).
- In our build: fixed (F6); it was shown in round 5 at the wall with the armour: Magneto throws an armoured Colossus (his Super Armor, `armor_flag` 1) and 100 ticks after the throw's input puts in the snapback (`236+A1`) while Colossus is still in the thrown flight (`routine_1` 3, act 31); the snapback takes him, from tick 255 `disp_flag` is 0 (flung to x 1464, then standing at x 1387 past the wall's 1245, `catch_type` stays 5), he is gone for 170 ticks, and no partner comes in (the HUD still shows him and Magneto stands alone). An unarmoured P2 (Strider, Ryu) is replaced as usual. The same at the left wall, and with Mecha Zangief (`armor_flag` 128, Iron Body) thrown by `6+HP` at the right wall (3 of 3 throw timings); not at mid-stage, where he is not flung past the wall and stays visible, and not with an unarmoured victim. The hold stays out of reach (`dm_flag` 0 each tick of the hold, `pl_move_fight`, `src/pl_main.c`; a partner's projectile passes through him, and forced past that gate it hits and frees him but he stays visible), and the snapback comes after Magneto's own throw is over; its hit takes the armour branch of 09-G1 (`GUARDTRACE armor ... via=flag`, none on the unarmoured control).
- The mod today: fixed, see [SYS-G12](../system.md).
- Fix idea: done (F6), in another way. It was: the one on 09-G1 (no armour branch for a snapback on a caught fighter; restore the colour and display flags there).
- Recommendation: **fix**: an invisible fighter is a real bug. One test run on 09-G1 settles both throwers.

## Unblockables and guard breaks

### 2c-U1 Shockwave "unblockable sometimes", and a Shockwave that hits a blocker after the assist is hit
- What happens: a video of the Shockwave being unblockable, with no mechanism given (SRK 49698, Magnetro). A second thread: with the opponent calling Psylocke and blocking, the Shockwave hits Psylocke first, then the blocking point character ("if your assist gets hit before the shock wave hits you, the shock wave hits you").
- How: Shockwave against an assist and a blocking point, or as a plain Shockwave against a defender who has not yet blocked.
- Sources: SRK thread 49698 "Unblockable Video Series" (Magnetro, post #17, 2008-11-06); SRK thread 527 "Mvc2: flying screen" (posts #3 Pryde and #4 System_1, 2003-01-11).
- Versions in the sources: not stated.
- Cause: a candidate. The only pre-guard is the animation's `ATK` byte on the other side's works (`em_atck_out_ck`, `src/pl_act.c:1083-1095`; `code-jasper.md`). Magneto's own frames carry `ATK` at the start (`pl2c_super_00` and `_01`, `data/char_2c.c:2639-2663`) and only `ATE`, which reads below 0x80, while the pillars rise (`pl2c_super_02`, `:2666-2694`); the pillars are shots with no `ATK` byte of their own, and no `hit_work_set` runs in the flash, so a defender who was not already guarding when the flash ends enters the guard late. That fits "sometimes" and the assist case (the point has just been hit or has no guard frame to carry over). I did not trace the assist case. Confidence: low.
- In our build: yes (no build difference), shown in round 3 for the plain Shockwave: a defender who presses back only during the flash is hit by the first pillar and takes the whole Shockwave (8 hits), while one already holding back guards it all with chip only; it is a timing window, not a flag on the move. The assist-first case was not reproduced.
- The mod today: `guard_prot_ck` (`src/pl_dmg.c:666`) guards from any side for the hit stop only after a guarded hit; the auto guard of 8 frames is given on landing and entry, not after a flash. Nothing else.
- Fix idea: the system fix of `code-jasper.md` (auto guard for the frames after a flash), or `ATK` on the pillar phase.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the same system choice as 2b-U1 and `code-jasper.md`; the Shockwave stays unblockable for a defender who was not already guarding when the flash ends.

### 2c-U2 Guard breaks: ROM, and `sj.lk sj.hk ad/df lk lk`
- What happens: the defender blocks in the air, then is hit before he can guard again. "Jump-blocking leaves the defender in trouble because the sequence guard-breaks." Another thread: "the `sj.lk sj.hk ad/df lk lk` is more reliable on push blockers"; no assist, because the assist's block stun lasts too long.
- How: super jump LK, air dash down-toward, d.LK, d.LK. Two more: the Shoryuken.com list's `SJ.Jab, AD.D.T.Short, S.Short, C.Fierce` (D.T. is down-toward), and a guide's assist version, `j.jab, Psylocke-a assist, OTG c.short-> c.roundhouse XX Hyper Grav...` ("she does allow for a rather nice guard break"), which contradicts the post above that no assist works because its block stun lasts too long.
- Sources: GameFAQs 24457 (Vegita, "Infinite #1"); SRK thread 22620 "Guard Breaks/unblockable/crossups" (posts #5 to #10, 2007); GameFAQs 9003 ReCharredSigh (line 2816, as relayed, not tested); GameFAQs 8016 3pwood (lines 1080-1081, not stated as tested).
- Versions in the sources: not stated.
- Cause: the rule that made it work, "one air guard per normal jump" and no guard after an air attack, is gone: `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`). What is left is a real gap between the hits, which is frame data. Confidence: high for the rule, not tested for this string.
- In our build: no for the rule-based break.
- The mod today: `docs/balance/system.md`, Guard: no limit of one air guard per jump; a jump attack or air special does not stop the air guard.
- Fix idea: none needed.
- Recommendation: **covered**: the rule is gone; a test of the ROM string against a blocking dummy would show any gap.

### 2c-U3 Wide hitboxes and cross-up cases (c.HK slide, s.HP in the corner, j.LP behind, c.LK on a point whose assist was hit)
- What happens: players call these unblockable or "a 50/50". The slide's c.HK at the start; s.HP on Sentinel in the corner, "really specific timing"; a meaty slide on Sentinel getting up; the landing or wake-up j.LP, which hits behind him; c.LK on Sentinel after the assist's hit box breaks (a video, "UBS-P1-Mag_Sent_CR.LK"); a corner cross-up on Sentinel while his sprite turns; "rom, land, dash to the other side, cr.lk" on a blocking Psylocke. J360's reading: his hit box is "so big for the fierce and roundhouse that his hitbox is on both sides".
- How: as listed.
- Sources: SRK thread 22621 "Guard Breaks/unblockable/crossups" (Mixah, J360, BeaTs, sealhunta, 2008-01); SRK 49698 "Unblockable Video Series" (Magnetro, BeaTs, 2008-11); SRK 4993 "Mag unblockable on sent?" (meaty slide, System_1, 2004-03-21); SRK 19936 "The UNBLOCKABLE" (KillerKai's corner cross-up on Sentinel, 2006-12-04, doubted by gouki10).
- Versions in the sources: not stated.
- Cause: the engine's guard rules, which these threads work out themselves and which `code-jasper.md` confirms: the defender must already be in the guard state when the hit is checked, and what puts him there is the `ATK` byte of an attacker's work (`em_atck_out_ck`, `src/pl_act.c:1083-1095`) and the stick direction against the attacker's position (`pl_guard_dir_ck`, `:1063`). A hit box that is on both sides, or that starts in the frame it hits, leaves no time or no right direction. When an assist's hit box is broken by the assist being hit, the point gets a new box with no startup, as eczangief guessed. None of it is a data error I can name. Confidence: medium for the rule, low for each case.
- In our build: yes.
- The mod today: `guard_prot_ck` (`src/pl_dmg.c:666`): after a guarded overhead, low or cross-up the defender is guarded from any side for the hit stop; it does not help a defender who was not blocking.
- Fix idea: none case by case. The system choice is the one of 2c-U1.
- Recommendation: **keep**: part of his identity and not a code defect; whether to give the unprepared defender an auto guard is a system question.

## Infinites and loops

### 2c-I1 ROM infinite
- Loop: "Magneto knocks you down towards the ground, then performs d.LK, d.LK to juggle you. He then superjumps back up and performs another LK, LK, before airdashing back down again and hitting another d.LK, d.LK. Repeat." Repeating part: super jump, j.LK, j.LK, air dash down-toward, j.d.LK, j.d.LK.
- Conditions: no corner; a knockdown or juggle starts it. SRK 88486: it drops the opponent unless the air dash down-forward comes at once after `sj.hk`; `sj up lk (1 or 2) -> ad df lk, lk` (1 LK brings the opponent closer to the ground, 2 pops him higher).
- Sources: GameFAQs 24457 (Vegita, "Infinite #1 - the ROM Infinite", created for the player ROM); SRK thread 88486 "Ironman unfly and magneto rom infinite" (posts #1 and #2, 2009); SRK 760 "Slide infinite" (posts #25, #27, #29 System_1, 2003); SRK 929 "All MvC2 infinites" (`sj.lk sj.lk ad lk,lk`, post #9 System_1, 2003-03-14); wiki (Magneto).
- What ends it in the original: nothing; Magneto chooses a reset.
- Against PDS: j.LK and j.d.LK are two uses of each per cycle (`pl_pds_on_hit`, `src/pl_pds.c:362`), 3 free each. The 4th use of each loses its strongest property (the refusal of air recovery first), then the hit stun is cut, so the opponent drops out of the loop by about its 3rd or 4th cycle, and the 22nd use frees him. The count clears only when the combo ends (`combo_reset`).
- Recommendation: **covered**: PDS bounds it. Not run against him.

### 2c-I2 Deus infinite
- Loop: `sj.HK xx ad/df HK, sj.HK xx ad/df HK...`; variant `sj.HK xx ad/df, LK, HK over and over`; j.HP may replace j.HK or LK to touch down sooner. Repeating part: super jump HK, air dash down-forward or down-away, HK.
- Conditions: hard on Sentinel, fine on short characters; no assist.
- Sources: GameFAQs 24457 (Vegita, "Infinite #2: The Deus Infinite", from Duc Do's Sentinel).
- What ends it in the original: nothing stated; the guide suggests LP Seiten Rengeki when Magneto is above the defender.
- Against PDS: j.HK (and the LK of the variant) repeat once or twice a cycle; 3 free uses, then a property goes at each use. About the 4th cycle ends it; the 22nd use frees him.
- Recommendation: **covered**: PDS bounds it.

### 2c-I3 Slide infinite (c.LK, c.HK, super jump cancel, air dash down)
- Loop: `c.LK, c.HK xx sj, ad db/df/d + lk (whiff), land, c.LK, c.HK` repeat; the guide: "c.HK, superjump cancel, airdash down with a LK to tap you". Repeating part: c.LK, c.HK, super jump cancel, air dash down, LK, land.
- Conditions: no corner; c.HK has to connect. `ad d` works on some characters (Zangief, Tron, Cable, Captain America, Blackheart) per one poster and on nearly anyone per three others; hard on Servbot and Roll, where `c.lk, c.hk` back and forth is used. Starters: a landed Psylocke anti-air assist ("Any landed Psylocke equals a free infinite", GameFAQs 57829; SRK 760), `c.lk, c.lk + Psylocke AAA, c.lk, c.hk`, `c.lk, c.hp + Tron, sj.hp, ad d, whiff ad.lk, c.hk`, the HK throw in the corner, a Rogue anti-air assist (`cr.lk + assist, cr.lk, assist hits, cr.lk, cr.hk`, SRK 95048, unconfirmed). It rests on the juggle state: a juggle does not count toward the OTG limit (wiki, System page), and the whiffed LK lets him land first so the c.LK catches the opponent at one frame of vulnerability, so he cannot roll. A variant after a roundhouse throw, with a whiffed `sj.jab` in place of the LK: `Throw with roundhouse, dash forward, OTG [c.short-> c.roundhouse XX Super Jump, Immediately air dash down, sj.jab (whiffs), \/ ]` (GameFAQs 8016, credited to Warganic).
- Sources: GameFAQs 24457 (Vegita, "Infinite #3: The Slide Infinite", the hardest universal one); GameFAQs 8016 3pwood (lines 827-828); SRK 760 "Slide infinite" (posts #1 to #40, System_1, eks, The_Chief, 2003); SRK 95048 (post #7, Cee_Dizzy, 2010); GameFAQs 57829; wiki (Magneto, System).
- What ends it in the original: none stated; he can trip and restart it.
- Against PDS: c.LK and c.HK once each per cycle. c.HK is the trip, which has a knockdown property, so PDS takes the knockdown from it at the 4th use, and the opponent can recover instead of being juggled; c.LK follows at the 4th use. About the 5th to 7th cycle ends it; the 22nd use frees him.
- Recommendation: **covered**: PDS bounds it. A test run of a full loop against a dummy would show the real cycle count.

### 2c-I4 LP, LK, MP, MK, Hyper Grav, Tempest, flight, repeat
- Loop: `LP, LK, MP, MK, Hypo-Grab, immediate Magnetic Tempest, then before the opponent [lands] LP, LK, Flight, LP, LK, MP, MK, ..so on.` Repeating part: air chain, Hyper Grav, Tempest, flight, air chain.
- Conditions: air combo and flight; no corner or assist.
- Sources: GameFAQs 7457 (Gophn, 7-1-00); see 2c-G2 for the Grav into Tempest.
- What ends it in the original: nothing stated, but each round costs two hyper levels, so the meter ends it unless he gains the meter back.
- Against PDS: hyper hits are never counted (`pl_pds_on_hit`, `src/pl_pds.c:383`); the four normals are, and have 3 free uses each. The meter is the real limit, and the Grav now holds for a fixed 64 frames.
- Recommendation: **covered**: bounded by the cost, and by PDS on the normals; keep if the user wants meter-fed loops left alone.

### 2c-I5 d.LK, HK trip, Hyper Grav repeat
- Loop: "If u do a ducking LK, HK (trip), then Hyper Grab, (can repeat this to do infinite)". Repeating part: d.LK, HK trip, Hyper Grav.
- Conditions: not stated; "devised by Alex".
- Sources: GameFAQs 7457 (Gophn, 12-9-00).
- What ends it in the original: nothing stated; a hyper level per round.
- Against PDS: the hyper is not counted; the d.LK and HK are, so the trip loses its knockdown and then its hit stun. The meter bounds it first.
- Recommendation: **covered**: bounded by the cost and PDS.

### 2c-I6 j.LP, j.down+LK, pause, j.MP, j.MK, land, repeat
- Loop: `(j.LP, j.down + LK, pause, j.MP, j.MK, land, repeat)`; repeating part the same.
- Conditions: "nearly any position"; precise execution.
- Sources: GameFAQs 22349 (Jeff Chan/Atom Edge).
- What ends it in the original: nothing stated.
- Against PDS: four normals once each per cycle (each its own `atck_no`): 3 free uses, then a property per use. The 7th cycle at the latest, sooner for the one with a property to lose. Reverse beat does not matter: each is a new string after landing.
- Recommendation: **covered**: PDS bounds it.

### 2c-I7 Dead-body juggle (c.LK, tri-jump j.HK, dash under, repeat)
- Loop: after the point character is KO'd: `dash c.LK [dash s.LP c.HK, sj. addf LK] (repeat)`; `{c.hk, sj cancel ad/df, sj. hk} repeat`; `c.lk, tri jump rh, dash under c.lk, tri jump rh`; `c.lk, tri-jump rh, standing jab, then dash under and repeat`. Repeating part: a low hit on the body, then a jump-in on it, each time it lies on the ground.
- Conditions: one partner still alive; a big body (Sentinel, Juggernaut, Hulk, Blackheart) and a very fast dash, which is why Magneto is named; the dead body carried to the corner by changing sides. Round 4 found the body untouchable in the corner in our build: a KO'd body that has touched the wall gets `catch_ng_timer` 2 every tick (`src/pl_dm.c:300` and `:937`, `wall_hit_flag`), `pl_move_fight` turns that into `dm_flag` 0 (`src/pl_main.c:360`), and it stays so through the landing, the slide and the lying wait. At the wall `wall_hit_flag` comes within the first ticks; no c.LK or j.HK (28 and 16 passes) hit it again. In mid-stage it stays hittable until it reaches the screen edge: an assist (Cable's alpha) hit it in the flight (combo count 2 to 4) and, in round 5, Magneto's own jump-in HK pressed 4 ticks after the assist's KO hit connected once (combo count 3 against 2 without it, the body flung to a peak of 767); no second hit came from his air dash, flight or second assist (9 passes). At the wall the lying body is out of every normal's reach even with the gate forced open (`catch_ng_timer` 0, `dm_flag` -128): the KO's pushback keeps Magneto 77 to 250 away and no normal touches it (the c.LK mash and eight other normals). Round 6 (about 1,470 swept passes, no `set:`) found no third Magneto hit: his jump-in HK is slower than the body's flight (the 25-tick hit stop of the HK, then a recovery that lasts until the body is 300 to 400 away), and every second action starts too late or reaches nothing: a second jump or double jump and HK, the flight (`214+KK`: he rises straight up whatever is held), an air dash, a hyper on the body (Magnetic Tempest, EM Disruptor), Magneto killing the body himself (the c.LK's KO freeze holds him in act 20 from tick 41 to 147 and the body is gone), and a second assist (Strider's A2) as the second hitter; `dm_hit_cnt` never reaches 4. The corner loops of the sources do not run in this build; the two lines carry no `BUILD_DATE` or `TARGET_DC` guard.
- Sources: SRK 16482 "Dead body combos?" (posts #2, #4, #6, #10, #11, 2006); SRK 19789 "Can anyone list mvc2 glitches?" (posts #3 to #6, 2006); SRK 8461 "Can Cable do a deadbody infinite?"; wiki (System, "Dead Body"); `code-jasper.md` "Dead Body glitch".
- What ends it in the original: nothing; each relaunch restarts the 60-frame wait before the next fighter comes in.
- Against PDS: PDS does not apply. The body's landing runs `combo_reset` (`src/pl_act.c:1965`, `src/pl_main.c:1451`), which calls `pl_pds_combo_reset`, so no use count builds up across the loop, and the body has no vital to lose.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G1](../system.md) and [SYS-I1](../system.md)): the dead-body juggle stays for every character. It is the one infinite on this page that PDS cannot stop.

### 2c-I8 Suki cancel repeats of s.HK and c.HK
- Loop: "Magneto's s.HK (1 hit) or c.HK ... can be repeatedly Suki Cancelled allowing infinite repetition"; after the Ruby Heart glitch `s.hk; s.hk (1hit) sj u/b ... press s.hk again`. Repeating part: the normal, a super jump cancel that does not jump, the same normal.
- Conditions: the suki cancel (a super jump cancel that has the stick released before the jump); on his own as a block string or on a stuck opponent.
- Sources: SRK 14348 "Suki cancel" (posts #2 and #4, System_1, 2005); SRK 19957 "Suki glitch and canceling help please" (tech_master, Green, 2006).
- What ends it in the original: nothing stated; a guarded string has no limit, as in any game.
- Against PDS: a guarded hit is not counted, so a block string is unbounded as before; a string that hits is counted per use (3 free, then the properties go).
- Recommendation: **keep**: pressure on a blocking opponent, not a combo; PDS bounds it where it hits. The Ruby Heart half is on `13-ruby-heart.md`.

### 2c-I9 HK throw on landing, repeated (corner)
- Loop: "yes, a third a throw; it works since you opponent won't have the time and height to pull out a jab"; in the corner the opponent bounces and "CAN'T escape while bouncing". Repeating part: the HK throw, land, the HK throw.
- Conditions: landing timing in the corner. Not called an infinite by the guide. Round 5 (9 runs) recorded a repeated air HK throw at the wall, in either corner and on a heavy victim (Zangief too): Magneto's `6+HK` in a jump catches Ryu three times in a row (ticks 28, 200 and 373, each right after his next jump with Ryu in the air), but Ryu has to jump at each wake-up (`p2on:wake#N:1:8`); a Ryu who stays on the ground is never thrown again (the ground `6+HK` is a plain HK, the ground throw is `6+HP`, `catch_stance_ck`), and one who jumps only at the first wake-up is thrown twice. The game's own CPU as the victim never jumped at the wake-up (4 seeds: it stands, guards, crouches or throws a fireball), so no second throw came. The cap of two throws (`catch_cnt` >= 2 in `catch_ck`, `src/hit.c`) never comes into play: the wake-up (act 17) clears the count between throws.
- Sources: GameFAQs 14433 (Gen2000, lines 210-214) and 12007 (Joseph Christopher, "UNROLLABLE" and the corner bounce).
- What ends it in the original: nothing stated.
- Against PDS: throws are not counted (`pl_pds_on_hit` takes hits, not catches), so PDS does not apply. The mod's own bounce and wall rules apply to the release (`catch_bounce_rules[]`, `docs/balance/system.md`), and round 5 followed it: the thrown opponent is thrown again in the air only if he jumps at his wake-up.
- Recommendation: **decide**: the claim is thin; a test run (corner HK throw, then the throw again on the landing, for a few rounds) would show if it repeats. If it does, the guard is a repeated-throw rule, not PDS.

### 2c-I10 Air dash down-forward loop: sj.short, sj.forward, j.jab, j.df+short, j.strong
- Loop: `c.fierce /\ sj.roundhouse XX air dash (diagonally down and forward), sj.short-> sj.forward \/, [(jump) j.jab-> j.df+short-> j.strong]`; repeating part: the bracket (jump, j.jab, j.df+short, j.strong, land).
- Conditions: not stated; credited to Warganic. Distinct from 2c-I6.
- Sources: GameFAQs 8016 3pwood (lines 816-817), not stated as tested.
- What ends it in the original: nothing stated.
- Against PDS: three air normals, one use each a pass; 3 free passes, then a property goes at each use (the air recovery refusal first), then the hit stun is cut; about the 7th pass at the latest. Reverse beat gives each normal once per jump string, and every pass starts a new jump.
- Recommendation: **covered**: PDS bounds it.

### 2c-I11 Corner super jump loop with sj.df+short and an air dash
- Loop: `(opponent in a corner) [Super Jump and hit your opponent on the way up with a sj.df+short XX air dash (diagonally down and forward), sj.df+short-> sj.forward \/]`; repeating part: the bracket.
- Conditions: corner; credited to Warganic.
- Sources: GameFAQs 8016 3pwood (lines 819-821), not stated as tested.
- What ends it in the original: nothing stated.
- Against PDS: sj.df+short twice and sj.forward once a pass, so the 4th use of sj.df+short comes in the 2nd pass; about the 4th to 7th pass ends it.
- Recommendation: **covered**: PDS bounds it.

### 2c-I12 Hyper Grav, dash, s.fierce xx Hyper Grav (Blackheart, corner)
- Loop: `(highly character specific. confirmed so far: Blackheart) (opponent in corner) Hyper Grav, [dash forward, s.fierce XX Hyper Grav]`; repeating part: the bracket.
- Conditions: corner; confirmed on Blackheart only (credited to Warganic).
- Sources: GameFAQs 8016 3pwood (lines 823-825).
- What ends it in the original: the gauge, since each Hyper Grav costs a hyper level.
- Against PDS: the Grav is a hyper (never counted, `src/pl_pds.c:383`); s.fierce is counted once a pass. The gauge bounds it first, and the Grav now holds for a fixed 64 frames, so the mod changed the link (`docs/balance/marvel/magneto.md`). Not run.
- Recommendation: **covered**: bounded by the gauge and by PDS on s.fierce. Needs a test run only if the user wants the Blackheart link checked after the Grav change.

### 2c-I13 s.jab, s.strong, air chain loop
- Loop: `s.jab-> s.strong [/\ sj.jab-> sj.short-> sj.strong, sj.df+short-> sj.strong-> sj.forward \/]`; repeating part: the bracket (super jump, five air normals, land).
- Conditions: not stated; credited to Warganic.
- Sources: GameFAQs 8016 3pwood (lines 830-831).
- What ends it in the original: nothing stated.
- Against PDS: sj.strong is used twice a pass, so its 4th use comes in the 2nd pass; the others by the 4th. About the 4th pass ends it. Reverse beat allows each normal once per string; the super jump starts a new one each pass.
- Recommendation: **covered**: PDS bounds it.

### 2c-I14 Kobun loop: OTG c.short, c.roundhouse repeated (Servbot only)
- Loop: `(highly character specific. confirmed so far: Kobun[Servbot]) c.fierce /\ sj.roundhouse XX air dash (df) sj.df+short-> sj.roundhouse \/ [OTG c.short-> c.roundhouse]`; repeating part: the OTG bracket.
- Conditions: Servbot as the victim (credited to Warganic).
- Sources: GameFAQs 8016 3pwood (lines 833-835).
- What ends it in the original: nothing stated; the ground bracket needs the victim to stay down and be hit again, which the slide loop of 2c-I3 does too.
- Against PDS: c.short and c.roundhouse once a pass: 3 free uses, then c.roundhouse (a trip with a knockdown property) loses it first at the 4th, and the OTG relaunch stops; about the 5th to 7th pass. The one-OTG rule of the combo is the system's (SYS-I4).
- Recommendation: **covered**: PDS bounds it.

## Quirks

### 2c-Q1 Unfly mode (Magneto is one of the flyers), and extended unfly
- What happens: after a hit that knocks him from the air but not onto his back, he can use normals, specials, supers and blocks after his flight ends, again and again. Extended unfly: using up the allowance by flying and de-flying, then a LK, FP string in flight gives it again (SRK 2004, Magnegro).
- How: SRK thread 27 "MvC2: Unfly Mode Explanation" lists Magneto with Sentinel, Iron Man, War Machine, Doom, Storm, Dhalsim, Bison and Morrigan; thread 6882 gives the extended version.
- Sources: SRK 27 (#8, #15, #26); SRK 6882 "Extended unfly?" (posts #2, #8, #16, #17, #27, 2004 to 2005); `code-jasper.md` "Unfly".
- Versions in the sources: not stated.
- Cause: found. `act_air_recover` (`src/pl_act.c`) set `jump_atk_cnt = -1` and the flight start and end do not reset it (`fly_init` and `fly_end`, `src/s_pl2c.c`; `fly_end` ends in `pl_jump_ret`). The full entry is on `34-sentinel.md`, item 34-G1, and `2a-storm.md`, 2a-Q2. Confidence: high for the flag.
- In our build: fixed (F11). Before: yes for the attack half, shown in round 2: Magneto jumps, P2 Ryu's Shoryuken hits him out of the air, he air recovers, throws a jump kick, flies (214+KK), cancels the flight and throws a second jump kick in the same air time, which the control without the hit does not get (jump_atk_cnt -1); the "extended unfly" half was not tried (no recipe); the air-guard half is gone (`jump_guard_ck`).
- The mod today: the store is gone, an air recovery or the recovery out of a hold gives one punch and one kick (`act_air_recover`, `src/pl_act.c`; `caught_blow_fix_fly`, `caught_slam_hard_fly`, `caught_shock_fly`, `src/pl_main.c`); unfly is a move, 22+KK (`src/pl_unfly.c`; [system.md](../../balance/system.md), Unfly). The guard half went earlier (`jump_guard_ck`, `src/pl_act.c`).
- Fix idea: done (F11).
- Recommendation: **fix** (the user, 2026-12-16): the unfly glitch is removed from every flier, and unfly becomes a move of its own: 22+KK enters it and it spends meter to stay on (F11, [SYS-Q2](../system.md)). The user, 2026-12-22: 22+KK takes off, in half the frames of the normal flight.

### 2c-Q2 Resets into a Tempest that cannot be mashed or rolled out of
- What happens: a reset (an assist hit, a dash under the opponent as he lands) followed by a Tempest that the opponent cannot mash, roll or block out of. The posters: "the only resets capable are either in the corner or with that TP unmashable"; with Doom the rocks "lift the opponent while the Tempest connects"; the rocks "follow you up" if you jump late.
- How: `c.hp, sj.hk, ad.df, lk lk, land, jump, lk + assist, lk xx tempest`; "call out assist then dash underneath them to the opposite side and do 2 crouching jab kicks then tempest"; with Psylocke, Iron Man, Storm, Sentinel, Doom, Cyclops, Tron or Cable assists.
- Sources: SRK 1557 "Magnus resets into unmashable assists" (posts #1, #2, #4, #5, #10, #12, #17, #18, #21, 2003); SRK 34910 "Glitch?" (RisunoMeijin #11, 2008-01-19).
- Versions in the sources: not stated.
- Cause: not a defect I can point to. The Tempest throws a random shot every 2 frames for 96 frames (`tempest_move`, `shl2c_01_set`, `src/s_pl2c.c:863-882`), so it fills the screen for a long time and its first hits come in the flash's 10 frames of hit stop; a defender who was not guarding has no way in (the rule of 2c-U1). What the posters call "unmashable" is the opponent being in hit stun when it starts. The mod's 8 frames of auto guard on landing (`pl_entry_land_ck`, `src/pl_main.c`) give a landing fighter a block in the window where the resets happen. Confidence: low.
- In our build: yes, with the 8-frame auto guard on landing only.
- The mod today: the auto guard of 8 frames on landing; Tempest itself is unchanged.
- Fix idea: none.
- Recommendation: **keep**: a technique, not a bug; the auto guard of the mod already trims the landing resets.

## Port-only
- 2009 Xbox 360 and PS3 patch (2009-10-28): Magneto's Tempest chip damage "random again" after the port had broken it (EventHubs 2009-10-28). A port bug, not an original glitch.
- 2009 Xbox 360 release: wrong recovery of the secondary moves (j.d.mk using j.mk's timing; Psylocke, Magneto, Cyclops, Chun-Li combos affected), and frame drops in Magneto's wavedash and triangle jump with an assist call (SRK thread, XBLA report).
