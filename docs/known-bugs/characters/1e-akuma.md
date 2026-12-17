# Akuma (1e)

[8 items kept, 15 dropped as ordinary move properties, original-game rules the mod replaced, other characters' items, tricks or notes with no content. Sources: see ../sources.md]

Move names: Tatsumaki Zankuukyaku (qcb+K, ground and air), Zankuu Hadouken (air qcf+P), Gou Hadouken, Gou Shouryuuken (and the 22P misogi follow-up), Ashura Senkuu (warp), Jigoku Guruma (command throw), Messatsu Gou Hadou, Messatsu Gou Shouryuu, Messatsu Gou Rasen, Tenma Gou Zankuu, Shun Goku Satsu (hypers). Joo writes Akuma as Gouki. His code is `src/s_pl1e.c`, hit rows `data/hit_dt1e.c`; Ken's air tatsu has the same structure (`src/s_pl27.c`, `data/hit_dt27.c`), so the one item below covers both. The balance doc is `docs/balance/capcom/akuma.md`.

Dropped (15): Delayed Hyper Combo of five levels with zero damage (a trick of the DHC rules: the Shun Goku flash only supplies the timing); push-blocking the Shun Goku before he arrives (a guess, not reproduced, and pushblock is a system rule); Ashura Senkuu passing through hyper flashes (not called a bug, no consequence listed); Tatsumaki into an OTG with HK, the Zankuu Hadouken once per normal jump (move properties); the air fireball super and the Tenma Gou Zankuu falling out (a spacing property); Jigoku Guruma with no whiff animation (move property); the assist left behind with a hurtbox (the chaos-bug system item of Joo's support list); Shun Goku not applying or releasing the one-hit limiter (Joo's original rule, replaced by PDS, which never counts `A_HYPER` hits, `src/pl_pds.c:383`); 15 hits in the barrel state (the hit counter: `combo_add( em, pl_w, 14 )`, `src/s_pl1e.c:2724`); Gouki turns black with the gravitation bug (a visual state of another character's bug); the Messatsu Gou Shouryuu OTG window of 3 frames (a measurement); Joo's patterns 34 and 171 with "Gouki08" and "Gouki07" in the Servbot column (other characters' cells); the stamina tier "137%" (a stat); the zachd.com video entries (no content).

## Glitches

### 1e-G1 The air Tatsumaki Zankuukyaku does more damage than a Hyper Combo (shared with Ken)
- What happens: "mid-air Tatsumaki kicks do much more damage than the character's Hyper Combos when not used at the end of a big combo" (Ken's Senpuu Kyaku and Gouki's Zankuu Kyaku). SRK 2003: "launch and do j.LK, HK, hurricane kick (qcb+HK)" takes more than half a life bar (Ken). The gf-G guide: Ken's Air Hurricane Kick "does not adhere to damage scaling" and one air combo "can take off as much as 75% of an opponent's health bar". 8306 (Joseph Christopher): "he and Ken now has a bug that enables them to deal a super's damage without even using up a single energy bar" (read here as the same item). The wiki's "air tatsu glitch": an extremely high amount of damage after a launcher, no meter.
- How: launcher, then j.LK or j.LP to position, then the air Tatsumaki (qcb+K) at the opponent.
- Sources: gf-A-glitches (Ken and Gouki, lines 9-12); gf-G-glitches (lines 7-13, 224-235); gf-E-glitches (8306, line 500); srk-4 ("Ken Glitch", "Hurricane kick glitch", lines 139-152); wiki-chars-1 (Akuma, line 13).
- Versions in the sources: not stated. The SRK thread asks whether the Xbox port fixed it (nobody knew).
- Cause: not found. The air Tatsumaki is one move that hits again and again: `jtatsumaki_hit` (`src/s_pl1e.c:1936`, `src/s_pl27.c:1735`) runs `HIT_RESET` each time the animation passes a hit marker (`cg_type > 0`), with the row `atck_no = atck_level + 61` (rows 0x3d and 0x3e: Akuma 14 and 17 damage, Ken 15 and 17; `A_SPECIAL`; `hit_flag` is 0, not `NO_SCALE`). Each rehit is a separate hit, counted by `combo_hit2` (`src/combo.c:79`, `dm_hit_cnt` goes up by one) and scaled by `dm_hit_rate_tbl[0]` in `dm_calc` (`src/pl_dmg.c:544-575`: 32, 32, 32, 32, 30, 28 ... down to 1 at the 17th hit), so the code scales it like any hit. The damage is large because of how many hits one air Tatsumaki makes (number of hit markers in its animation, 1 or 3 spins by strength: `timer0 = atck_level * 2 + 1`) times 14 to 17 each at full scale early in the combo. Why the sources say it ignores scaling is not found in the code; the two ways it could be real here are the hit count of the move (not read from the animation tables) and a damage scale that is still near 32 when the move starts early in the combo. Confidence: low.
- In our build: yes, shown in round 5 with a super-jump launcher: Akuma at the wall, 2+HP, `2,8` pressed 8 ticks after it (7 to 9 ticks works), j.LK, then the air Tatsumaki HK (214+HK) with P2 high above: the launcher takes 13, the j.LK 4, and the two spins that connect 17 and 15, 49 lost in all (the move itself 32) with no meter, against 41 for the hyper (236+PP) on the same placement; at mid-stage 34 (one spin). Ken's same route takes 25 to 32, below his hyper (46). The earlier rounds' 32 to 36 were the ground Tatsumaki (their jump was pressed inside the launcher's recovery and dropped), whose spins hit for 5, 5 and 4. "Ignores scaling" is not the cause: rows 0x3d and 0x3e (14 to 17 damage) are far above the 5 of the ground version's hits.
- The mod today: PDS counts the air Tatsumaki as one use per action (kind 2, `pl_sp_type`, all strengths share one count), so a repeat of the move in the same combo deals 80% of the last use and loses properties (`src/pl_pds.c`); reverse beat does not touch a special. A single use is not reduced by PDS.
- Fix idea: none until measured; if the damage is too high, lower rows 0x3d and 0x3e (Akuma) and 0x3d and 0x3e (Ken) with the move editor, or give the move an own scaling step.
- Recommendation: **decide**: needs a test run (Akuma and Ken, launcher > j.LK > air Tatsumaki HK on a dummy; log the hit rows and `RBEAT` lines with `MVC2_RBEAT_TRACE`, which print `before` and `after` for each hit; compare the total with a Hyper Combo).

### 1e-G2 Tatsumaki and other moves repeat forever or freeze with the Venom/Valletta bug
- What happens: Joo: "Tatsumaki: underground movement possible with Venom/Valletta bug. Various moves: with the Venom/Valletta bug, repeat the motion forever or freeze, so Akuma's actions are counter-managed." SRK 2004 (BB_Hood): after Hood's downward throw, "you can do a hurricane kick with Ryu or Akuma and they will keep spinning" (not confirmed by others).
- How: no recipe in the notes (the Venom and B.B. Hood state, then Akuma's Tatsumaki).
- Sources: joo-system sheet 2, item 71 (lines 188-189); srk-2 (line 134).
- Versions in the sources: not stated.
- Cause: the same family as the Hood and Venom glitch of `code-garnet.md` (a stale web effect releases a fighter into `PL_NORM` in the middle of a held state; the special started in that state keeps its `routine_2` and timers). For Akuma the part that "freezes" or repeats is the Tatsumaki's spin counter (`timer0`, `src/s_pl1e.c:1997-2010`: the spin ends when `cg_type < 0` and `timer0` runs out): a caught fighter whose animation or `cg_type` events stop would stay in the spin. Confidence: low for the move part; medium that the trigger is the shared stale-effect release.
- In our build: yes, shown in round 2: Venom's Web into B.B. Hood's Beautiful Memory with P2 as Akuma; released from the web while Hood's sequence still pins him, a Tatsumaki (214+HK) starts (act 21) and never ends: he lies in a heap next to Hood, unmoving, to the end of the 880-tick pass (all four start ticks, 258 to 282). He does not spin or move underground. The Hood and Venom glitch it rests on (0e-G1) is not closed.
- The mod today: nothing.
- Fix idea: the web-release fix of `code-garnet.md` removes the trigger for all characters at once.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md)): it follows the Hood and Venom glitch (see `17-cable.md`, 17-G2), which stays; Akuma's Tatsumaki in that state stays with it.

## Unblockables and guard breaks

None documented. (The 2002 SRK line "jump RK Hurricane Kick, launch" under guard break for Akuma and Ken, srk-2 line 28, is the air Tatsumaki on a guarding opponent; it is dropped: no break is described and in the mod `jump_guard_ck` always guards in the air, `src/pl_act.c:1041`.)

## Infinites and loops

### 1e-I1 FAQ Infinite 1: j.LP, j.MP, j.LK, down, re-jump straight up
- Loop: "(j.LP, j.MP, j.LK, \/ re-jump straight up)" (Will Moose 2001); the Ken section's Infinite 1 says "See Akuma 1". Repeating part: the whole group.
- Conditions: not stated.
- Sources: MvC2 glitches and infinites.txt lines 17-19, 219-224, 389-394.
- What ends it in the original: not stated.
- Against PDS: three air normals per pass; each normal is one use; the 4th use loses its properties and the 7th frees the opponent; reverse beat allows each normal once per string.
- Recommendation: **covered**.

### 1e-I2 FAQ Infinite 2: KK, d.LK (OTG), MP, HK, (LP, MP, HK)
- Loop: "KK, Down+LK(OTG), MP, HK, (LP, MP, HK)"; the bracketed group is the repeat.
- Conditions: not stated.
- Sources: MvC2 glitches and infinites.txt lines 226-227.
- What ends it in the original: not stated.
- Against PDS: the group repeats three normals; 4th use loses properties, 7th frees; the OTG hit is counted as a use too.
- Recommendation: **covered**.

### 1e-I3 Tatsumaki Zankuukyaku loop: j.LP > j.HP xx j.HK Tatsumaki (2 hit), toward then straight up, corner
- Loop: "Jumping opponent in corner. j.Jab > j.Fierce XX Roundhouse Tatsumaki Zankuu Kyaku [2 hit] \/ /\ ... etc" (8167 afroshouji); the Fandom wiki: "Akuma Tatsumaki Zankuukyaku infinite (nerfed in a patch)".
- Conditions: the opponent is jumping, in the corner; jump toward the opponent first, then straight up "until (and only if) Gouki starts to slide out of range".
- Sources: gf-D-infinites lines 93-98 (2411-2417, 2469-2474); web-official (Fandom, lines 183-186).
- What ends it in the original: Akuma sliding out of range; the Fandom page says a patch nerfed it (no version).
- Against PDS: j.LP, j.HP and the air Tatsumaki (one count for all strengths) are one use each per pass; 4th use loses properties, 7th frees. The Tatsumaki also costs the jump's one special (`jump_com_cnt`), and `akuma.md` records that the jump cancel gives it back for the tiger-kneed version.
- Recommendation: **covered**.

### 1e-I4 Gouki13: (c.LP, c.HK > SJGC > whiffed LP > air dash) xN (crouching Cable)
- Loop: Joo: "(↓小Ｐ大Ｋ＞ＳＪＧＣ＞小Ｐ(空)＞Ｄ)＊Ｎ" (pattern 189); the target is crouching Cable.
- Conditions: crouching Cable only.
- Sources: joo-skill-combo lines 339, 355; see also `17-cable.md` (the pointer).
- What ends it in the original: not stated.
- Against PDS: c.LP and c.HK are one use each per pass; c.HK's knockdown is lost first, the 7th use frees; the whiffed LP and the air dash hit nothing.
- Recommendation: **covered**.

### 1e-I5 Joo's dizzy example: 3HP > Rogue anti-air assist > Messatsu Gou Rasen > (d.LP MP HK) x9 > d.LP MP
- Loop: "(d.LP MP HK) x9" in a 39-hit combo that ends only in dizzy (55).
- Conditions: a Rogue anti-air assist in the combo.
- Sources: joo-system Sheet 5 (line 457) and Sheet 6 (line 458).
- What ends it in the original: dizzy.
- Against PDS: three normals nine times: the 4th use of each loses properties, the 7th frees the opponent, long before nine passes; reverse beat allows each normal once per string; the Messatsu hit is a hyper and is not counted.
- Recommendation: **covered**.

## Quirks

### 1e-Q1 The opponent cannot be hit for 48 frames after the Shun Goku Satsu
- What happens: Joo: after the last hit an OTG leaves the opponent invulnerable for a fixed time after Akuma's recovery ends ("ラスト一発後、追い討ちすると豪鬼の硬直が解けてから一定時間相手が無敵になる").
- How: Shun Goku Satsu (the last hit), then an OTG follow-up.
- Sources: joo-system (line 414).
- Versions in the sources: not stated.
- Cause: `shungoku_end` (`src/s_pl1e.c:2737-2745`) counts the 64 frames of Akuma's recovery and, when they end, sets `pl_w->target_w->catch_ng_timer = 48`. `pl_main` clears `dm_flag` for a fighter with `catch_ng_timer` (`src/pl_main.c:394`), so the target cannot be hit or thrown for 48 more frames, whatever follow-up was made before. It is set on every Shun Goku Satsu, not only after an OTG.
- In our build: yes, as the code reads (not run).
- The mod today: nothing. It is a deliberate set in the move, with no note in `akuma.md`.
- Fix idea: none; if wanted, shorten the 48 or drop the line.
- Recommendation: **keep**: the original behaviour, small, and it is a fair price for a 3-level hyper; add one line to `docs/balance/capcom/akuma.md` if the user wants it listed.

## Port-only

- Xbox, PS2 (2005-2006 SRK thread): whether the Ken and Akuma hurricane kick glitch was fixed on the Xbox version; nobody knew (srk-4, lines 139-141). On PS2 you "get nailed when you counter out your point character". Not researched.
