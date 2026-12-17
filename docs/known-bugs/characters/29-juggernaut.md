# Juggernaut (29)

[5 items kept, 6 dropped as ordinary move properties or claims with no recipe ("glitched Juggernaut" in three guides, "glitched Headcrush" after a Chun-Li expansion hit (rollable, doubted by its own thread), a Juggernaut-led Variable Combination doing half damage, mashing for Headcrush hits (a designed counter), Tron-assist 95% to 100% route (a combo), Sakura's jump-in loop being easy on his size). Sources: see ../sources.md]

His code is `src/s_pl29.c`, with the rocks in `src/shl29_00.c`. No `BUILD_DATE` block is in his files. The mod's file for him is `docs/balance/marvel/juggernaut.md`: j.HP and j.HK bounces, and the Headcrush (the charge's hits launch, larger boxes, and it picks up a downed opponent in `pl_damage`, `src/pl_dmg.c:343-352`). None of it touches the items below.

## Glitches

### 29-G1 Cyttorak Power-Up (DP+PP) stays on after a tag-out, for every hit he or his assist does
- What happens: the power-up should end with his next hit or when his move ends. If he tags out while it still flashes, he and his assist hits keep the bonus for the rest of the match, until he uses the power-up again and spends it. The wiki calls it "the glitch" and lists damage columns for it (Headcrush 58 normal, 63 power-up, 87 with the glitch). The FAQ says his assists "do twice as much damage. Which is 33% of their life". Safe follow-ups after the power-up: a tag, an alpha counter, an assist call, or a DHC right after a Headcrush (SRK 1525, Gammadynamite 2003-12-20). Doing the power-up again without a switch loses it. Ruby Heart's power-up assist "does not add any more power" (SRK, Bootknocka and System_1).
- How: Cyttorak Power-Up (DP+PP, 623 PP), then tag out while he is still flashing. The wiki says: "If Juggernaut isn't flashing when he leaves the screen then the glitch probably wasn't executed correctly". A whiffed hard normal, a snapback, or a whiffed launcher before the tag keeps the flash (SRK, Mike_Z 2004). Measured size, from one guide: two bars, standing LP 7 normal and 10 glitched, MP 10 and 15, HP 17 and 25; four bars, MP 20 and 30, HP 34 and 51: about 1.5 times, "30% to 50% more damage" after the switch; its author's theory is that a glitched assist "is injured more" (taking more hits). The Dan guide (7816) says the only answer is to "snapback his big butt out the second he's tagged in" (a counter, untested).
- Sources: FAQ (Will Moose 2001, "Power Up Glitch"); GameFAQs 13957 "Schemes" (lines 283-292, 333-342, 422, 429, the author's table) and 7816 Matt DelGiudice (lines 2622-2624); wiki (Juggernaut page); GameFAQs gf-A, gf-C, gf-E (12007), gf-F, gf-G; SRK 1525 "Power up!?" (2003-2004), 4423 "jug glitch" (2004-2006), 38754 "Glitch cons?" (2008), 74178 "Experiencing any bugs in MVC2?" (2009) and 19789 "Can anyone list mvc2 glitches" (2006); web-community; web-official (Evo 2010 rulebook allows it; Fight Kingdom 2025 and Romneto's Mid Tier rules ban it; Mixtapes allow it).
- Versions in the sources: arcade and Dreamcast. SRK says it was removed from the Xbox version and works on PS2 and most arcade versions. The 2024 Collection removed it at launch (Justin Wong, 2024-07-26) and brought it back in v1.0.2 as the Ex Settings option "Keep effects on tag" (on for ranked play). The sources disagree on the 2009 PS3 and Xbox 360 releases.
- Cause: found. `powerup_init` sets `atck_pow = 48` (`src/s_pl29.c:967`), and `dm_calc` multiplies every hit of that fighter by `atck_pow / 32` (`src/pl_dmg.c:584`; `atck_pow` is read first, `atck_plus`, Ruby Heart's boost, only in the `else`, which is why her assist adds nothing). The normal clean-up is in `pl29_main` (`s_pl29.c:224-255`): label `off:` clears `atck_pow` when the move ends (`cg_atck_flag` has no attack frame), and `on:` clears it when the hit connects (`pw_used = -1`). `pl29_main` runs these only when `LW->pw_on` or `LW->pw_set` is set (`s_pl29.c:231-233`). When a fighter tags out, `change_tag` calls `pl_change_set( nw, pl_w )` (`src/pl_team.c:908`), whose second argument is the outgoing fighter, and `pl_tlocal_init` zeroes his local work (`src/pl_sub.c:421, 443-451`; Juggernaut's table has no `TBL_TLOCAL_INIT` entry (`pl29_tbl_set`, `src/s_pl29.c:56-80`)). `pw_on`, `pw_set` and `pw_used` go to 0, but `atck_pow` is a field of the fighter, not of the local work, and `pl_change_out` (`pl_sub.c:457-489`) clears `atck_plus` but not `atck_pow`. From then on `pl29_main` takes the early return and never clears it. The same path serves an assist leaving, a DHC (`change_hyper`, `pl_team.c:1124`) and a snapback (`change_snap`, `pl_team.c:1202`), as the SRK list says. The factor is 48/32 = 1.5 in the code, where the FAQ and wiki say twice; another factor (assist damage, `atck_plus`) is not traced. Confidence: high for the stale state; high for the size of the bonus (the guide's measured 1.5 matches 48/32).
- In our build: yes.
- The mod today: nothing removes it. PDS knows a Juggernaut power-up install (`PDS_INST_JUGGERNAUT_POWERUP`, `src/pl_pds.c:196-197`) but it is read from `pw_on`, which is 0 after the tag-out, and it is not on the exempt list (`pds_exempt_installs` holds only Hayato's Plasma Field). Vital 200 makes the 1.5 factor weigh less (the same damage is a smaller share).
- Fix idea: the smallest is in `pl29_main`: clear `atck_pow` whenever `!pw_on && !pw_set`, before the early return. Or give him a `TBL_TLOCAL_INIT` that also zeroes `atck_pow`. Or clear `atck_pow` in `pl_change_out` for everyone (check the other users of the field first: `src/s_pl01.c:466-471` Zangief, `s_pl07.c:342` Wolverine, `s_pl0a.c:3459, 3505` Rogue; not Juggernaut's). To keep it as a rule instead: define it (for example 1.5 for a number of seconds) and write it in `docs/balance/marvel/juggernaut.md`.
- Recommendation: **keep** (the user, 2026-12-16): the power-up stays on through a tag, as in the original.

## Unblockables and guard breaks

### 29-U1 Triple-team Headcrush (THC) can be unblockable
- What happens: with Juggernaut as an assist (his Headcrush as the third hyper of a triple-team), "THC Headcrush has a chance to be unblockable as long as your opponent isn't already in blockstun and you are relatively close". The wiki gives the cause as the hit arriving "before the super freeze signals that the opponent can block", and "frame skip is what ultimately decides if the Headcrush will connect". SRK (gouki10 2008): a super "that doesn't let you block, then DHC into instant supers like Headcrush (when it's close), Proton Cannon". It is also called unmashable.
- How: a DHC or THC into Headcrush at close range, against an opponent who is not already blocking.
- Sources: wiki (Juggernaut section "Unblockable THC"); SRK 36828 "Unblockable DHCs?" (gouki10 2008-02-18, Mixah 2008-02-21); `code-jasper.md` "Unblockables from missing proximity guard, and unblockable DHCs".
- Versions in the sources: not stated.
- Cause: found for the family; not read for his own rows. A human defender can only block if he is already in `N_GUARD` when the hit check runs, and he enters it only on a frame where the attacker's work has the `ATK` flag (`guard_ck`, `src/pl_dmg.c:610`, `pl_guard_req_ck`, `em_atck_out_ck`, `src/pl_act.c:1083`). During the flash the defender's side does not run (`player_move`, `src/pl_main.c:211-216`) and no hit is checked (`hit_ck0`, `src/hit.c:39-46`). At its end every opposing fighter gets 10 frames of hit stop (`hyper_ef_nml_move`, `src/hyper_ef.c:84-87`), which also blocks the guard act (`pl_move_fight`, `src/pl_main.c:337-346`). A DHC partner keeps running through the flash (`stop_move_flag = 0xff`), so its fast first hit lands before the defender can start to guard. A charge that reaches close targets at once, like Headcrush, hits in that window. Confidence: high for the mechanism, medium for Headcrush's own timing.
- In our build: yes, shown in round 2: the triple-team super (A1+A2) with Juggernaut and Strider, point blank, against a Ryu who holds back by hand from 23 ticks after the flash began: Juggernaut's Headcrush hits him at once (200 to 198 and a long combo), while with back held from the first tick it is guarded for the whole super (chip 17). So it is unblockable when the defender was not already guarding as the flash started.
- The mod today: nothing. The auto guard (8 frames) is only given on a landing or an entry, and the guard protection starts only after a guarded hit (`src/pl_dmg.c:666`).
- Fix idea: system-level: give the defender an auto guard for the frames after a flash ends (as the mod already does after a landing), or drop the 10-frame hit stop's block on the guard act. It touches every DHC and delayed hyper, not Juggernaut alone (see `code-jasper.md`, fix idea).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the family stays at system level. Juggernaut's page only records that his Headcrush is one of the hypers it reaches.

### 29-U2 Guard break: corner jumping roundhouse, then jumping Headcrush
- What happens: the defender blocks `J.Roundhouse` at the peak in the corner, then cannot guard again before the air Headcrush hits.
- How: `(corner) J.Roundhouse (peak), J.Headcrush` (the Shoryuken.com list quoted in a guide).
- Sources: GameFAQs 9003 ReCharredSigh (line 2814, as relayed, not tested).
- Versions in the sources: not stated.
- Cause: the original one-air-action rule: a block in a normal jump spent the air guard until landing (`jump_guard_ck` before the mod; `jump_atck_ck`, `src/pl_act.c:1051-1057`). Confidence: high for the rule, not tested for this string.
- In our build: no for the rule-based break. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`). A real gap between the two hits is frame data and would still hit a defender who has not re-entered guard.
- The mod today: system.md, Guard: no limit of one air guard per normal jump.
- Fix idea: none.
- Recommendation: **covered**: the rule is gone.

## Infinites and loops

### 29-I1 Headcrush repeated as he recovers, against a blocker
- Loop: `qcf + PP, tap buttons rapidly`; "do another one right as you recover" (GameFAQs 7603 Kao Megura, lines 6113-6119; found by Paul Wright). Repeating part: Headcrush, again at the end of its recovery.
- Conditions: the opponent gets up and blocks. The guide says it does "lots of block damage and even forc[es] a character out of block stun" and goes on "for a really long time". It does not say corner, assist or flight.
- Sources: GameFAQs 7603 (gf-A-infinites).
- What ends it in the original: nothing stated; each Headcrush costs a gauge level, so the gauge ends it.
- Against PDS: PDS never counts a hyper's hits (`pl_pds_on_hit`, `src/pl_pds.c:383`) and never counts guarded hits. So PDS does nothing here. The gauge (one level a Headcrush, at most three levels) bounds it, so it is a chip-damage pressure loop, not an infinite.
- Recommendation: **keep**: bounded by the gauge. The mod's Headcrush changes (launching charge, pick-up of a downed opponent) do not change a blocked loop.

## Quirks

### 29-Q1 A power-up kept after a whiffed punch (Dreamcast)
- What happens: SRK (N-Ken 2009): "I whiffed a fierce punch and he was still powered up." BeaTs: "there is a certain punch in the DC where he won't lose PUM IIRC". N-Ken thinks it may only be the animation.
- How: after the power-up, whiff one punch.
- Sources: SRK thread 74178 (`srk-1.md:29`); SRK 1525 (the conditions Mike_Z lists: it ends when a hit lands or a move finishes).
- Versions in the sources: Dreamcast.
- Cause: a candidate only. `pl29_main` ends the power-up when the move's animation has no attack frame left (`cg_atck_flag & CG_ATCK_ALL`, `src/s_pl29.c:238-240`). A punch whose animation keeps the attack flag through its recovery would not end it on a whiff. Not read frame by frame. Confidence: low.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until the animation is read.
- Recommendation: **keep**: it hurts nothing beyond what 29-G1 already does. If 29-G1 is fixed or limited, check this at the same time.

## Port-only
- 2024 Collection (v1.0.0, launch): the power-up glitch was removed. v1.0.2 restored it as the Ex Settings option "Keep effects on tag". 2009 PS3 and Xbox 360: sources disagree on whether it works. See 29-G1.
