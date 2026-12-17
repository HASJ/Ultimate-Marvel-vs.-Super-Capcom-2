# Ryu (00)

[7 items kept, 19 dropped as ordinary move properties, system-level items or false/vague claims. Sources: see ../sources.md]

## Glitches

### 00-G1 Multiple ground fireballs
- What happens: Ryu has two or more ground Hadoukens on screen at once, although the move is meant to allow one.
- How: not described by the sources. System_1 only names it in a list of glitches. From the code, the ways in are: (a) tag Ryu out while his fireball is still flying, then tag him back in, and throw another; (b) throw the ground Hadouken on a frame where Ryu is flagged as super jumping but is still in a ground stance. A third recipe, from a guide: `Jab Hadoken (D, DF, F+LP)`, then `Fierce Hadoken (D, DF, F, UF+HP)` while the first is still crossing the screen, with Ryu across the screen from the opponent; the second is the "ground to air" input ("Can also be done in the air!") and usually leads to a 2-hit combo. By the code that second fireball is the air Hadouken (type 1): `jhadou_ck` (`src/s_pl00.c:187-200`) never reads `shot_flag`, and the air fireball does not set it. So this is one ground and one air fireball (the tiger knee of 00-Q1), not two ground ones.
- Sources: SRK thread 14340 (System_1, 2005-11-11, post 3: "Ryu: multiple ground fireball glitch", named only, not confirmed); GameFAQs 9003 ReCharredSigh (lines 1980-1991, credited to Silent J, who calls it a glitch because "Ryu is not supposed to go into the air"; no version given).
- Versions in the sources: not stated.
- Cause: `shl00_00_init` (`src/shl00_00.c:82`) sets `shot_flag` for a ground fireball (`type` 0); `shl00_00_hit` (`:136`) and `shl00_00_out` (`:146`) clear it. `hadou_ck` (`src/s_pl00.c:134`) refuses the move only while `shot_flag` is set and the fighter is not in a super jump. The flag lives in Ryu's `tlocal`, and `pl_tlocal_init` (`src/pl_sub.c:443`, called for the fighter that comes in at `src/pl_team.c:673` active tag, `:808` counter-tag, and `src/pl_sub.c:421` `pl_change_set`) zeroes it. The old fireball keeps flying, so a new one is allowed. For (b): `act_sjump` (`src/pl_act.c:1797-1798`) sets `pl_stance = STANCE_STAND` and `sjump_flag = 1` at the start of a super jump, and `com_ok` (`src/pl_com.c:1843`) only refuses `COM_GROUND` in `STANCE_AIR`. Whether a command can be read in that frame is not proven. Confidence: medium for (a), low for (b)
- In our build: yes. No `BUILD_DATE` block on this path.
- The mod today: nothing. Counter-tag and active tag make (a) easier to reach than in the original. The mod's tag rules keep each partner's `tlocal` init as it was.
- Fix idea: count Ryu's live ground fireballs by scanning the shot list (`CHAIN_SHL`, same `master_w`, type 0) in `hadou_ck`, or move the flag out of `tlocal`. Touches only Ryu. Ken and Akuma use their own copies of the same pattern, so check them if this is fixed.
- Recommendation: **keep** (the user, 2026-12-16): Ryu is allowed several ground fireballs at once.

### 00-G2 Captain America and Ryu freeze (Final Justice, DHC into Shinkuu Hadouken)
- What happens: the opponent hangs in the air, frozen until time runs out.
- How: Captain America's Final Justice hits; as the body goes down from the first ram, cancel (DHC) into Ryu's Shinkuu Hadouken.
- Sources: GameFAQs 7546 JChristopher (his own discovery, "as of April 15, 2000", compared to the MvC Venom-Spider-Man freeze); the code note `code-garnet.md` "Final Justice glitch".
- Versions in the sources: the guide is the arcade guide; no version stated.
- Cause: `justice_em_land` (`src/s_pl0b.c:2242-2268`) zeroes the caught fighter's speed and acceleration (`:2257-2260`) while it is still `catch_type` 17 in the air and moves Captain America on a step. In the arcade build (`BUILD_DATE` below 20000412) the next step, `justice_strike`, starts one frame later; a DHC (`change_hyper`, `src/pl_team.c:1078`) in that frame sends Captain America out. `catch_ko_ck` (`src/pl_dmg.c:2532`) only lets go of `catch_type` 0 and 13, so the victim stays caught with no speed and no gravity. Ryu plays no part except being the partner. Confidence: medium (the path is read; the documented window is longer than the one frame the code explains).
- In our build: no, by the code. The Dreamcast build (`BUILD_DATE=20000529`) calls `justice_strike` in the same frame (`src/s_pl0b.c:2264-2266`), where `justice_hit_init` (`:2333`) turns the victim into `catch_type` 0, which `catch_ko_ck` releases.
- The mod today: nothing. The full entry belongs on Captain America's page.
- Fix idea: none needed for the Dreamcast build. For safety, `catch_ko_ck` could also release `catch_type` 17 and 18.
- Recommendation: **not in our build**: closed by the `BUILD_DATE >= 20000412` block. A test run of Final Justice into a DHC at several frames would settle whether another window is left.

### 00-G3 Venom bug on Shin Shoryuken (Joo pattern 207)
- What happens: Joo's workbook index says the Venom bug "removes a move's recovery or interrupts a super (... Ryu Shin Shoryuken ...) and spawns a second projectile". Pattern 207 ("Venom throw bug") lists Shin Shoryuken among its example moves; for Ruby Heart the cell reads "Ryu17".
- How: not stated. Pattern 207 note: "two projectiles; probably only release and throw-link uses".
- Sources: Joo workbook 02 index item 4 and combo pattern 207.
- Versions in the sources: not stated.
- Cause: not found. Nothing in Ryu's code (`src/s_pl00.c`) is involved. The likely source is Venom's web effect, which keeps running after Venom leaves (`pls0e_04_mash`, `src/pls0e_04.c:140-172`, see `code-garnet.md`). Details belong on Venom's page (`0e-venom.md`). Confidence: not found
- In our build: not reproduced (rounds 1 to 6): Venom is never free while Shin Shoryuken hits him, and no source gives Joo's input. The literal string (Psylocke's alpha hits Venom, then Shin Shoryuken) lands the whole hyper with no leftover state (`routine_1` 3, `dm_flag` -128, `catch_type` 0 throughout). The nearest state, Venom's Web DHC'd into Ryu's Shin Shoryuken, keeps the victim in the web (`catch_type` 6) until the hyper's first hit takes him out (`routine_1` 3), so the hyper is not interrupted (59 damage against 80 on a free P2 is the web's hits-taken rules). Round 6 (six sweeps, natural only) swept Venom's throw at every delay after the first hit, a mashed throw against the hyper's start, the spacing, Dan in place of Ryu and Psylocke's Beta and Gamma fields: P2's stun ends (`act_st` 1) only when the hyper has missed or is over, so a throw wins only against a whiffed hyper, the ordinary punish; the pattern's moment ("the flag is set when the stun ends") never falls inside the hyper's hits. The CPU as Venom gives no web or cocoon (the game crashes on CPU seeds 6, 10 and 19, a null pointer in `cmd_start`); forcing the victim free mid-hyper or `catch_type` 6 on a free P2 changes nothing. Nothing in Ryu's code touches Venom. `pls0e_04` has no `BUILD_DATE` block.
- The mod today: nothing.
- Fix idea: the fix is on the Venom side (stop the web effect when `catch_w` or the victim's state no longer match).
- Recommendation: **decide**: wait for the Venom page; a test run is needed to see what Joo meant for Shin Shoryuken.

## Unblockables and guard breaks

### 00-U1 Jump RK, pause, Shinkuu Hadouken (guard break)
- What happens: the opponent blocks a jump kick in the air, leaves block stun, and cannot block again before landing, so the Shinkuu Hadouken hits.
- How: "jump u RK, slight pause, shinku hadoken." (Akuma and Ken: "jump RK Hurricane Kick, launch".)
- Sources: SRK thread 14340 post 35 (System_1, 2002-09-22).
- Versions in the sources: not stated.
- Cause: the original air-guard gate; the one-air-action rule. The note in `code-jasper.md` ("Unfly") records the original `air_guard_cnt == 0` test. Confidence: high.
- In our build: no. `jump_guard_ck` (`src/pl_act.c:1041-1045`) always returns 1, so a defender whose air block ended can guard again.
- The mod today: no limit of one air guard per normal jump (section Guard of `docs/balance/system.md`).
- Fix idea: none.
- Recommendation: **covered**: the mod removed the rule.

## Infinites and loops

The 2001 FAQ lists no Ryu infinite and the SuperCombo page has none. The zachd.com list counts "Ryu 2" videos with no notation. Joo's final check names "Ryu half re-pick plus unlimited Hadouken re-pick" with no mechanism; a loop of Hadoukens would be capped by PDS (special moves share one count per `pl_sp_type`).

### 00-I1 Corner air Tatsumaki loop (ReCharredSigh's "Ryu's infinite combo")
- Loop: `D.C.Short, C.Fierce xx SJ.Jab, SJ.Strong (2 hits) > Roundhouse Tatsumaki Senpuukyaku (3 hits) xx S.Jab, C.Fierce xx SJ.Jab, SJ.Strong (2 hits) > Roundhouse Tatsumaki (3 hits)`, then back to `S.Jab`. Repeating part: `S.Jab, C.Fierce xx SJ, j.Jab, j.Strong, air Roundhouse Tatsumaki`.
- Conditions: corner. The j.Strong must hit twice; the Tatsumaki is done on the way down, about a quarter second after, with HK; the HK and the S.Jab are timed "almost perfectly". The author did not test it ("I'm pretty sure Ryu has an infinite").
- Sources: GameFAQs 9003 ReCharredSigh (lines 2020-2033).
- What ends it in the original: not stated.
- Against PDS: five counted uses a pass (S.Jab, C.Fierce, j.Jab, j.Strong and the air Tatsumaki, one special type `pl00_sp_jtatsu`; `pl_pds_on_hit`, `src/pl_pds.c:362`). The count clears only when the combo ends (`combo_reset`), which a loop that keeps the opponent in the air or in hit stun does not do. Each repeat deals 80% of the use before; the strongest property goes first, then the hit stun is cut, and by about the 7th pass the opponent is free (sooner for the move with a property to lose). Not run.
- Recommendation: **covered**: PDS ends it, and the loop is unconfirmed.

## Quirks

### 00-Q1 Several air Hadoukens out of a super jump
- What happens: Ryu can throw an air Hadouken as often as he likes in a super jump; a normal jump gives one. The air version also slows his fall.
- How: super jump, then the air Hadouken with a Tiger Knee input ([Tk]+P); repeat.
- Sources: SuperCombo wiki (Ryu, Hadoken); Joo sheets 028 and 029 ("several on screen", "cannot be released"); GameFAQs 7546 (jump HP in super jumps, not the same item); GameFAQs 9003 ReCharredSigh (a ground Hadouken then the tiger knee air one, see 00-G1).
- Versions in the sources: not stated.
- Cause: `jhadou_ck` (`src/s_pl00.c:187-200`) counts `jump_com_cnt` only when `sjump_flag` is clear and never looks at `shot_flag`; the air fireball (`shl00_00_set( pl_w, 1 )`, `src/s_pl00.c:1456`) is type 1 and does not set it. Confidence: high.
- In our build: yes.
- The mod today: nothing. Section "Air action limits" is not changed by the mod.
- Fix idea: none needed.
- Recommendation: **keep**: a known technique, limited by the super jump's own height, with no damage problem. Under PDS the repeats lose damage and properties after three free uses.

### 00-Q2 Shin Shoryuken re-seizes a downed opponent
- What happens: Joo's OTG sheet (026) puts Shin Shoryuken in the group that "forces a downed opponent back to a grounded hit".
- How: hit a downed opponent with the first part of the Shin Shoryuken.
- Sources: Joo workbook 02 sheet 026 (column 4); Joo cross-reference of 07_System.
- Versions in the sources: not stated.
- Cause: the move's rows are `0x58` to `0x5c` (`data/hit_dt00.c:131-135`; `shin_shouryu_init`, `src/s_pl00.c:1831`, starts with `0x59`, reaction 2, and `shin_shouryu_hit`, `:2020`, switches rows from the animation). Row `0x58` has reaction 6. In `dm_tbl` (`src/pl_dmg.c:164-173`) the downed row maps reactions 5 and 6 to `dm_hold`, as the standing rows do, while every other reaction goes to `dm_air`. So a hold-type hit is the one that is not turned into the lying-body reaction. Which row Joo's test saw is not known. Confidence: low
- In our build: yes.
- The mod today: PDS leaves holds as they are.
- Fix idea: none.
- Recommendation: **keep**: it is why the hyper reaches a downed body; no harm shown.

## Port-only

None documented.

## Dropped (for the record)

Ordinary move properties: Shin Shoryuken's brief invincibility against projectile supers; Ruby Heart's power-up raising Shin Shoryuken's damage (the code simply multiplies by `atck_plus` or `atck_pow`, `src/pl_dmg.c:584-587`; the "all of the life in some arcades" is not explained); Black Hayato then Shin Shoryuken (a normal DHC); no recovery on the landing of Shinkuu Tatsumaki; the Shinkuu Hadouken's full hit box in its low air version; Shinkuu Tatsumaki pulling the opponent in; Shin Shoryuken's hit count; Ryu gamma assist missing a crouching target; Joo's cross-up list; the Shinkuu Tatsumaki juggling an airborne opponent with no knock-away (GameFAQs 9003, a move property that the guide builds a combo on). Vague or system items: "glitched hurricane kick air combo" (GameFAQs 9003 later gives the method: `D.C.Short, C.Fierce xx SJ.Jab, SJ.Strong (2 hits) > air Roundhouse Tatsumaki (3 hits)`, about 60% on Zangief with a Shinkuu Hadouken added; Ryu's ground and air Tatsumaki rows both do 16 a hit, `data/hit_dt00.c:100-105`, rows `39` to `3e`, so it is a strong multi-hit move and no fault; Ken's air rows are the odd ones, see 27-G1); Tatsumaki damage on the ground (a guess about Sakura); negative edge (system rule, Ryu is only the example); low-altitude bug (Joo, per-move cells, not Ryu's); Joo's down-limiter cell "Morrigan27"; jumping HP to charge the super bar (not a combo); two unnamed zachd.com videos; "Ryu vs Storm" assist-hitbox unblockable (SRK 49698, a system item of Magneto's page); "c.lk hits Storm backwards" (SRK 49698, unconfirmed, one post).
