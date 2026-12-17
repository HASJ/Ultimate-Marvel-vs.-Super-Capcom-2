# Venom (0e)

[10 items kept (9 glitches, 1 unblockable, 0 infinites, 0 quirks), 8 dropped as ordinary move properties, false claims or notes with no mechanism; 2 port-only items. Sources: see ../sources.md]

Common cause of 0e-G1 to 0e-G7: Venom's web grabs the victim with `catch_type` 12, then 6 (`shl0e_01_catch`, `src/shl0e_01.c:131-141`; `pls0e_04_grab_init`, `src/pls0e_04.c:71-103`). The grab effect `pls0e_04_mash` (`src/pls0e_04.c:141-172`) works on `em = pl_w->catch_w` with `pl_w` = Venom. It never checks that Venom is still in the web move, that `em->catch_w == pl_w`, or that `em` is still `PL_CAUGHT` with `catch_type` 6. Its timer (`timer0 = 40`, minus 7 per mash) ends in `pl_stand_ret( em )` (`:165`), which sets the victim to `PL_NORM`. A DHC out of Venom does not stop it: `catch_ko_ck` (`src/pl_dmg.c:2525-2533`, called from `change_hyper`, `src/pl_team.c:1084`) frees only `catch_type` 0 or 13 holds, and nothing ever clears `Venom->catch_w` (it is written only in `src/pl_act.c:800-934`). The web effect runs in `CHAIN_PLS`, after the fighters, and does not run during a hyper freeze (`src/all_move.c:19-34`). None of this code sits under a `BUILD_DATE` block: it is the same in our Dreamcast build (20000529) and in the arcade build (20000225).

## Glitches

### 0e-G1 Web DHC into B.B. Hood's Beautiful Memory (the "B.B. Hood and Venom glitch", with its seven versions)
- What happens: the web victim is freed by Venom's stale effect while Hood's Memory still holds it. The victim is `PL_NORM`, can act, and is visible again, while Hood's sequence still pins its position and applies its hits. Players report many effects of it: the victim falls from above the screen and cannot move until hit ("Frozen in Time"); it can be pushed but not hit; no freeze unless the opponent's special is heard, then it dashes about and does a ground special in the air; the background stays frozen in the super animation; slow motion; the opponent tags out and the combo counter keeps rising until he tags back in; a leftover sprite after two DHCs by the opponent; Cable's Time Flip freezes him and the background stays in the hyper animation.
- How: Venom QCF+PP (web), DHC into B.B. Hood HCF+KK (`com_memory`, `src/s_pl1f.c:38`) before Venom's first bite, while the opponent is still in the web. The page of KDX lists seven versions (V1 walks in the air; V2 Venom as the victim, near P2's corner, hangs then falls; V3 repeats a 236PP-type move and freezes, "freezes the machine" if time runs out; V4 hop dash before Hood's downward throw, frozen in the air until a button; V5 and V7 refer to an infinite section not read; V6 a contact special during the downward throw).
- Sources: FAQ (Will Moose 2001, "B.B.Hood and Venom Glitch"); SRK thread 4451 (Dj_Clayface, 2004, "Hyper Apple/Beautiful Memory glitch": works on Dreamcast and Arcade; "if the opponent switches during the glitch, anything done to him/her will be a combo") and thread 11113 (Demon_Dash, 2007); GameFAQs 8306 Crowd-Pleasers (Akuma Hokoru, reader reports); web-community.md glitch 11 (KDX, oocities warganic page); web-official.md; Jmcrofts glitch video via EventHubs 2021 (Storm, see 0e-G2).
- Versions in the sources: DC and Arcade (web pages; Dj_Clayface: "Dreamcast and Arcade, I don't know about Xbox or PS2"). The FAQ gives none.
- Cause: the common cause above. Order inside the frame: `memory_dash` (`src/s_pl1f.c:1245-1292`) hits the web victim (a `PL_CAUGHT` type 6 fighter takes hits: `src/pl_main.c:394` zeroes `dm_flag` only for `catch_type` 0), `pl_sp_catch_ck` (`src/pl_act.c:942`) sees `PL_DAMAGE`, `pl_sp_catch_set` (`:831`) makes it `PL_CAUGHT` type 0 with `catch_w` = Hood. Venom's effect then sees `PL_CAUGHT`, not the `PL_DAMAGE` frame that would end it cleanly (`pls0e_04.c:144`). `memory_catch`/`memory_jump`/`memory_fall` (`:1324-1457`) call `catch_damage` (`src/pl_dmg.c:2466`) on the victim wherever it is, never checking `PL_CAUGHT`. After at most about 40 un-frozen frames the effect calls `pl_stand_ret( em )`. The released fighter keeps the second capture's leftovers (`catch_cnt`, `ukemi_flag = 120`, `recover_timer`, `escape_timer`), which would explain the odd results (hangs in the air, frozen until hit, ground special in the air). The many reader effects are not each traced. Confidence: medium (static trace, never run; the frame order of Hood's catch against the victim's own reaction is not proven).
- In our build: yes, shown in round 1: Venom's Web catches Ryu, Venom is DHC'd into B.B. Hood's Beautiful Memory, and from tick 258 Ryu is back in the normal state (r1 0, walking, jumping) while Hood's sequence still hits him (197 to 189 over 140 ticks): the freed-but-still-hit version, without a total freeze.
- The mod today: nothing. PDS never counts hyper hits. The mod's counter-tag rule refuses a fighter in a capture, but a victim freed to `PL_NORM` is not in one.
- Fix idea: in `pls0e_04_grab_move` (`src/pls0e_04.c:109`) end the effect (routine_0 = 2, no `pl_stand_ret`) when `pl_w->catch_w != em || em->catch_w != pl_w || em->routine_1 != PL_CAUGHT || em->catch_type != 6`, or when Venom is no longer in `act_st == N_SUPER` with `pl_sp_type == pl0e_sp_web`. Also make `catch_ko_ck` free `catch_type` 6 and 12, or clear Venom's web effect in `change_hyper`. Touches every DHC out of a web hold (today it leaves the victim held).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md)): the web's stale effect stays, so the web DHC into Hood's Memory keeps freeing the victim while Hood still holds it. The zero-health states it leads to are closed separately (0e-G2 and F2).

### 0e-G2 Graveyard: the killed character stays alive at zero health ("Life After Death", Storm zombie, M. Bison version)
- What happens: the victim dies during Hood's Memory, stays on screen and keeps fighting with an empty life bar. Variants: the KO sound plays and the character moves freely (Storm, near KO, graphical stutters); he tags out and "dies off screen" but the life-bar space stays; the 2025 article says it works "with M. Bison" and the opponent stays alive at zero health.
- How: nearly dead opponent; Bison's Beta assist called; Venom's web; DHC into Hood's HCF+KK (FAQ "Grave Yard Glitch"). Storm version: web on a near-KO Storm, DHC into Hood.
- Sources: FAQ (Will Moose, "Grave Yard Glitch"); GameFAQs 8306 (Akuma Hokoru, "Life After Death"); SRK thread 44893 (a CPU Venom/Anakaris interaction that left a player at zero health but alive, not reproduced); web-community.md (Jmcrofts video, EventHubs 2021); web-official.md (EventHubs 2025-08-12, Khanage video; Neoseeker summary).
- Versions in the sources: not stated.
- Cause: the last Memory hits go through `catch_damage` -> `catch_hit_set` -> `dm_life_take` (`src/pl_dmg.c:2449-2455`, `2281-2297`) onto a fighter the stale effect already set to `PL_NORM`. Vital reaches 0, `ko_flag = 0xff` and `dm_ko_req` run (KO counter, KO effect), but nothing moves the fighter to `N_DOWN`. A KO is carried out only by the fighter's own `act_down` (`src/pl_main.c:1434-1478`: `pl_appear_set`, `change_req = 2`, then `change_next`, `src/pl_team.c:952-986`). `ko_ck` (`src/vs_sys.c:225-246`) sums team vital; `pl_change_ck` (`src/pl_com.c:1181-1235`) checks the partner's vital; no command check reads own vital. Confidence: medium for "stays standing"; low for Bison's part (not found; two untested ideas: the assist's hit changes the timing, or the second fighter on screen changes `team_no` bookkeeping in `change_hyper`, `src/pl_team.c:1101-1108`).
- In our build: yes, shown in round 2: Ryu at 1 vitality (no-KO rule off), Venom's Web and a DHC into B.B. Hood's Beautiful Memory; the last hits take him to 0 (tick 520) and he is not knocked out: he gets up with an empty bar and acts for the 350 ticks left. The `team_ko_set` code in `src/pl_dmg.c` is a home rule for shared vital and does not catch it.
- The mod today: nothing. Vital is 200 for all and does not change the path.
- Fix idea: a safety net in `pl_main`: any fighter with `routine_1 == PL_NORM`, `vital_new == 0` and `ko_flag` is put through `dm_ko_set3` (the blow a throw KO gets). Together with 0e-G1's fix. It also covers other stale-release bugs.
- Recommendation: **fix**: a dead fighter that fights on can decide a match.

### 0e-G3 Slow Death
- What happens: after the glitch kills a character, P2 tags the dead character out and the next one is killed the same way; the game becomes very slow and graphics vanish.
- How: Venom and B.B. Hood; kill with 0e-G2; P2 tags out the dead point; repeat (FAQ).
- Sources: FAQ (Will Moose, "Slow Death Glitch").
- Versions in the sources: not stated.
- Cause: first half explained (tagging out a dead standing point is allowed: `pl_change_ck` has no own-vital test). The slowdown is not found. KO slow motion is `hyper_ef_ko_*` (`src/hyper_ef.c:218-238`, `SLOW_HALF` for 64 frames, only when `vital_new == 0 && team_no == 0`) and does not stay on. Round 3 saw the second kill leave the dead fighter lying in `N_DOWN` with a growing pile of one effect's works (about 32 of `ef` 0501), and the work pool emptying (`work_rest_cnt` 173 down to 3 or 4 and staying there), so no new effect can come out; `slow_bit` stays 0, so no slowdown was seen. Whether the real game's slowdown follows from the empty pool is not shown. Confidence: low for the slowdown, high for the pool.
- In our build: yes for the second kill and the pool: shown in round 3 (Strider killed the same way after Ryu is tagged out, the screen filling with his effect sprites); the slowdown itself was not seen.
- The mod today: nothing.
- Fix idea: the 0e-G2 safety net removes the precondition.
- Recommendation: **fix**: by 0e-G2; **decide** nothing else. Needs a test run with the work-pool count and `slow_bit` logged if it still shows after 0e-G2.

### 0e-G4 Mega Man glitch (the charged Buster comes out after Mega Man's death)
- What happens: P2 Mega Man holds HP (charge); after the Venom/Hood kill, the charge hits as many times as he charged.
- How: P1 Venom and Hood; P2 Mega Man charges HP; P1 takes him to low vital, then uses the glitch to kill him (FAQ "Megaman Glitch").
- Sources: FAQ (Will Moose, lines 767-775).
- Versions in the sources: not stated.
- Cause: a consequence of 0e-G2. Mega Man stands at vital 0 in `PL_NORM`, so `pl1c_com_ck` (`src/s_pl1c.c:466`) runs and `buster_ck` (`:481-492`, `com_buster[]` at `:54`) releases the held HP. `sp_ok_common_ck` (`src/pl_com.c:1862-1884`) does not test `vital_new` or `ko_flag`. `shl1c_01_set` (`src/shl1c_01.c:19`) uses `lw->charge_lv` as the hit count (`obj_flag`). `pls1c_02_move` (`src/pls1c_02.c:154-159`) stops the glow on death but keeps `charge_lv`. Confidence: medium-high for the chain.
- In our build: yes (follows 0e-G2), shown in round 2: Mega Man at 1 vitality charging HP, webbed by Venom and DHC'd into Hood's Beautiful Memory; the last hits take him to 0 (tick 519) without a knock-out, he lets go of the charge, the charged Buster fires (tick 525) and hits Hood 4 times while he stands with an empty bar.
- The mod today: nothing.
- Fix idea: 0e-G2's safety net; or `sp_ok_common_ck` returns 0 when `pl_w->vital_new <= 0` (check that no code relies on a dead fighter acting, for example the SonSon/Servbot armour code in `dm_ko_req`).
- Recommendation: **fix**: by 0e-G2.

### 0e-G5 Web DHC into Strider's Ragnarok (the opponent can move)
- What happens: the opponent moves while Ragnarok continues.
- How: Venom web; while the opponent is still in the web, DHC into Strider's F,D,DF+PP (also written 623 PP).
- Sources: FAQ (Will Moose, "Venom and Strider Glitch"); SRK thread 4921 (Dj_Clayface, 2004: "the opponent could move during the glitch"; System_1 doubted it was a glitch); web-community.md glitch 9 (Vegita Golden Ooharazu).
- Versions in the sources: DC/Arcade (web pages).
- Cause: same as 0e-G1. `ragnarok_dash` (`src/s_pl05.c:3125-3162`) uses `pl_sp_catch_ck` and `pl_sp_catch_set` like Memory; Venom's stale effect later calls `pl_stand_ret( em )` on the fighter Strider holds. Open: "can move" may be only `disp_flag = 0` hiding the victim, but the code says `PL_NORM`, so it accepts inputs. Confidence: medium.
- In our build: yes, shown in round 1: Venom's Web catches Ryu and Venom is DHC'd into Strider's Ragnarok (623+PP); the web lets Ryu go and he is in the normal state for about 57 ticks (279 to 336) while Ragnarok still runs, until a hit lands.
- The mod today: nothing.
- Fix idea: 0e-G1 point (a).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md) and 0e-G1): the opponent keeps moving during the Ragnarok after a web DHC.

### 0e-G6 Upside Down: Omega Red's Coil on a webbed victim
- What happens: Coil takes the webbed character; he is released in mid-air and stays upside down until the standing frame or flight.
- How: Venom and Omega Red (Alpha assist, Coil); call the assist, Venom's web from full screen; P2 holds up, then does any move (FAQ). SRK thread 9265 (System_1, 2004, Dreamcast): "once the web comes off P2 can attack or do specials and they will come out upside down". SRK thread 44893 (2008, DC): the web can be applied while the assist's hit pushes the target; Omega Red's Coil leaves the target webbed, flung, upside down.
- Sources: FAQ (Will Moose, "Upside Down Glitch"); SRK 9265, 44893.
- Versions in the sources: Dreamcast (SRK 9265, 44893).
- Cause: `shl30_01_catch_pos` (`src/shl30_01.c:1547-1590`) calls `catch_pos_set` (`src/pl_dm.c:40-70`), which writes the victim's `rot[2]` (`:69`), and the Coil's chase and throw phases have no `PL_CAUGHT` check (only the hold phase has, `shl30_01_head_hold`, `:770-780`). The web's `pl_stand_ret` frees the victim while the Coil still writes. Only `pl_act_set` (`src/pl_act.c:1545`), `pl_damage` (`:374`) and the caught-init functions clear `rot[2]`; `pl_jump_ret`/`pl_jump_ret2` (`:113-143`) do not. Confidence: low-medium (hypothesis; the Coil's later phases `:1100-1300` not traced).
- In our build: the double catch yes, shown in round 1: Omega Red's alpha assist (Coil) called 4 ticks before Venom's Web; both hold Ryu, he is tumbled sideways and his height goes below the floor line (y down to -64) before they let him fall. Not shown: a lasting upside-down pose; he is up at once after the release, so the page's last step (`rot[2]` left set) did not happen in this run.
- The mod today: nothing.
- Fix idea: stop calling `shl30_01_catch_pos` when the victim is not `PL_CAUGHT` by this Coil; and clear `rot[2]` and `rot_ofs_y` in `pl_jump_ret2` (cheap, cures any stale rotation).
- Recommendation: **fix**: small and local; the `rot[2]` clear is harmless.

### 0e-G7 Web with other catchers and DHCs (Iron Man assist, Jin Cyclone, Anakaris, Spider-Man and Magneto capture assists)
- What happens: the same family as 0e-G1 with other partners. Iron Man's Alpha assist (Repulsor Blast) called before the web: Venom falls out of his super and the opponent wobbles in the air until the blast leaves. Web DHC into Jin's Cyclone: Jin carries the webbed fighter, drops him, finishes frozen; during it the opponent's actions (triple team, attacks, snapbacks) come out twice, and a second triple team can be called; switching in the glitch gives "fusion" and an invisible state. Anakaris ground assist (`F+HP` throw during the hold phase): the assist hits while the victim still becomes webbed; the victim falls webbed then lands unwebbed. Spider-Man or Magneto capture assist with `F,HP`: listed by title only.
- How: as written above.
- Sources: SRK thread 11113 (Demon_Dash, 2007, Iron Man); SRK thread 9263 (System_1, 2004, Jin, Dreamcast); SRK thread 44893 (2008, Anakaris, Dreamcast); SRK thread 11645 "Venom glitch Partners" (title and one line only).
- Versions in the sources: Dreamcast for Jin and Anakaris; not stated otherwise.
- Cause: the same stale pointer. A catch or hit by a second source while the web effect is in its hold phase (`pls0e_04_hold`, `:127-136`, which has no `PL_DAMAGE` test) or after Venom has left lets the effect release or hide the victim (`disp_flag = 0` every frame in `pls0e_04_mash`, `:154`) under another owner. Confidence: low (each partner not traced).
- In our build: yes, shown in round 6 for the Jin Cyclone: Venom's web (`236+PP`) catches Ryu and cocoons him; Jin's DHC (`236+KK`) pressed 74 to 102 ticks after the web's input puts Jin's Cyclone on the field while the web's hold is on; the web lets go at tick 275 (`routine_1` 0) and Ryu, free, presses A1+A2 18 ticks later (`p2on:release:18:A1+A2`) and does his variable combination inside the Cyclone, with Jin's hyper (`act_st` 29) running to tick 551 and the Cyclone's own catch (`catch_type` 15) on him from tick 404: his assist calls come out 3 times and 3 times against 2 and 2 in neutral, and a counter tag (`TAG1`) in the same window also comes out (Jin's DHC 82 to 102 ticks after the web). Pressed in the hit stun after a later DHC (106 ticks and over) nothing is read: a fighter in hit stun or `PL_CAUGHT` does not read his pad in this build (the CPU neither). Not seen: a second triple team, a fusion, the invisible state. Iron Man's assist cannot be called during the web's hyper (`act_st` 29), only before it, and then his blast hits first or the web catches him after it, ending as without the assist; Anakaris (beta, gamma), Spider-Man (gamma) and Magneto (beta) capture assists double-catch him or add a hit, never leaving him visible and unmoving, hidden past the web or free in a held state. A forced `p2.catch_type` 0 in the web's hold (the gate the page names) crashes the game (the stale pointer of 0e-G1), so nothing can be recorded from it.
- The mod today: nothing.
- Fix idea: 0e-G1's fix; test each partner after it.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md) and 0e-G1): the web with other catchers and DHCs stays as it is.

### 0e-G8 Venom throw bug (P throw: victim free after a "cocoon")
- What happens: the punch throw looks as if the cocoon attached, but the victim can move freely, is in state N and can be thrown again (Joo, "ベノム投げバグ"). It uses the "hit stun ended" flag; the victim goes through the same processing as the web's first hit. Joo's combos use it on Chun-Li, Vega, Ruby, Black Heart and others to leave two projectiles on screen.
- How: not given beyond the throw's timing (Joo's sheet 2, "M. Venom", item 27; Combo sheet, pattern 207).
- Sources: Joo (joo-system.md Sheet 2 item 27 and the bug list; joo-skill-combo.md pattern 207); Neoseeker summary of a Venom "Spider-Man freeze" (see web-community.md).
- Versions in the sources: not stated (Joo's 2010 data).
- Cause: not found. A candidate: `nml_p_move` (`src/s_pl0e.c:2233-2262`) sets `pls0e_04_set( pl_w, em, 0 )` after `catch_damage`; `pls0e_04_hold` (`src/pls0e_04.c:127-136`) has no `PL_DAMAGE` or `PL_CAUGHT` test before `em->disp_flag = 0; pl_char_set( em, Char_Stand, 0 )`, so a victim whose hit stun ends in the animation phase is left standing and hidden. Round 4 found the way in: `pls0e_04_grab_init` sets `catch_type` 6 (`src/pls0e_04.c:93`), and `pl_move_fight` zeroes `dm_flag` for a `PL_CAUGHT` fighter only while `catch_type` is 0 (`src/pl_main.c:394`), so the victim can be hit during the hold phase. A hit there takes him to `PL_DAMAGE`; `pls0e_04_hold` still ends with `em->disp_flag = 0` and `pl_char_set( em, Char_Stand, 0 )`, and `pls0e_04_mash` keeps `disp_flag` 0 until its timer ends and then calls `pl_stand_ret`. Confidence: medium for this route, low for Joo's own.
- In our build: shown in round 4 for a second hit, not for the plain throw: `6+HP` with Ryu's alpha assist pressed 5 to 9 ticks after the throw lands the assist's hit in the 4 ticks of the hold phase; he flies hidden (`disp_flag` 0, up to y 1147) for 41 ticks and comes back free in the air (`routine_1` 0, act 3) when the cocoon's timer ends. An assist 10 to 14 ticks after the throw lands after the hold and the mash phase takes the hit as normal (he is visible and falls); one before the throw never reaches him. This is a victim freed by a second hit, not Joo's "free, in state N, throwable"; with no second hit the cocoon runs normally and lets him go standing beside Venom.
- The mod today: nothing.
- Fix idea: the same guard as 0e-G1 in `pls0e_04_hold` and `_mash`.
- Recommendation: **decide**: one author's claim with no recipe. Check with a test run (frame data of the P throw's hold phase) before deciding to fix.

### 0e-G9 Joo's "Venom bug" family (counter overflows on other characters)
- What happens: a state that makes other moves misbehave: recovery removed, a second projectile (Black Heart Inferno, Hulk Gamma Wave, Dan Hissho Buraiken, Ryu Shin Shoryuken), Silver Samurai shuriken duplicated, Iceman's Arctic Attack endless ("some counter has overrun"), Akuma moves repeat or freeze, Beat Plane turns into Rush form, many shots of a 236PP.
- How: no recipe in the sources. The name suggests Venom's web glitch (0e-G1) as the way to reach the state.
- Sources: Joo (joo-system.md lines 11, 88-91, 189, 199, 413, 503; joo-skill-combo.md lines 23, 73-81, 207, 311, 323-327, 507, 510).
- Versions in the sources: not stated.
- Cause: not found. Confidence: not found.
- In our build: not reproduced (rounds 1 to 5, 6 round-5 attempts; no recipe): no source gives the state, so six hypotheses were built from what the page says happens and none showed a second projectile, a removed recovery or an interrupted super: 0e-G8's state (a victim hit in the cocoon, free with `catch_type` 6 left on his work) on Ryu and on Chun-Li throws one air Hadouken, not several; Dan's Hissho Buraiken and Black Heart's Inferno last the same ticks against Venom as against Ryu; a victim freed while the cocoon hides him throws one invisible Hadouken; Hulk's Gamma Wave against the CPU as Venom differs only by when it hits. The only Venom-side state seen is the stale `catch_type` 6 after a hold, which no move of Dan, Black Heart, Hulk or Ryu reads.
- The mod today: nothing.
- Fix idea: none until the recipe is known; 0e-G1 and 0e-G8 are the likely entries.
- Recommendation: **decide**: cannot be fixed without a recipe; 0e-G1 stays (kept, SYS-G3), so check whether any of Joo's effects is its own (needs a test run with Joo's pattern 207).

## Unblockables and guard breaks

### 0e-U1 Guard break: jumping roundhouse, then down-toward fierce
- What happens: the defender blocks `J.Roundhouse` in the air, then cannot guard again before `D.T.Fierce` (down-toward + HP) hits.
- How: `J.Roundhouse / D.T.Fierce` (the Shoryuken.com list quoted in a guide).
- Sources: GameFAQs 9003 ReCharredSigh (line 2822, as relayed, not tested).
- Versions in the sources: not stated.
- Cause: the original one-air-action rule: a block in a normal jump spent the air guard until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`). Confidence: high for the rule, not tested for this string.
- In our build: no for the rule-based break. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`).
- The mod today: system.md, Guard: no limit of one air guard per normal jump.
- Fix idea: none.
- Recommendation: **covered**: the rule is gone.

## Infinites and loops

None documented. (Dropped: the taunt repeated after a win, and an MvC1 semi-infinite air combo "no longer" possible. Dhalsim's two infinites that "only work on Venom and Iceman" are the Dhalsim page's items.)

## Quirks

None documented. (Dropped as ordinary move properties: Web Throw's rotation damage is the mash bonus, `catch_renda_ck` giving `pl0e_at_webthrow_renda`, `src/s_pl0e.c:1193-1194, 1225-1227`; Venom Web cancelled into Tron's Lunch Rush is a DHC; Joo's Venom Fang "overlapping the last hit" and Death Bite limiter notes have no glitch; the SRK "Venom/Roll glitch" thread gives no explanation.)

## Port-only
- Collection v1.0.2 (2024): control lost when a Cross-Over Assist hit lands on the same frame as Venom's P special throw; fixed in that patch (web-official.md, EventHubs 2024-09-27).
- A "Venom freeze glitch" used online in the 2024 collection (rumour, no trigger; theouterhaven.net 2024-09). May be 0e-G1 or 0e-G5.
