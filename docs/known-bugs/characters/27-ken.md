# Ken (27)

[3 items kept, 7 dropped as ordinary move properties, port or unconfirmed online reports (Hadouken vanishes at long range, "super damage without meter" folded into 27-G1, Ken's palette turning blue, Ken invincible on the last input frame of 214+KK, invincibility to the jump's peak, Ken as an Iron Man corner assist, Ken's Hurricane Kick assist "glitch" folded into 27-G1). Sources: see ../sources.md]

His code is `src/s_pl27.c`; the shot is `src/shl27_00.c`; the rows are `data/hit_dt27.c`. No `BUILD_DATE` block is in his file. The mod's file for him is `docs/balance/capcom/ken.md`. The parts that matter here: "Air tatsu (j214K) has no landing recovery", the 6-way air dash, dash cancels out of specials, and a cap of three Hadoukens chained, which "ends the corner Hadouken loop".

## Glitches

### 27-G1 Air Hurricane Kick (j.QCB+K) does more damage than his Hyper Combos, and "ignores damage scaling"
- What happens: Ken's air Tatsumaki Senpuu Kyaku takes "more than half a health bar" in a short air combo and is said to do more than either of his Hyper Combos. As his assist it takes "around 1/10" of life per hit. Akuma "has the same glitch". Two guides say it "does not adhere to damage scaling", so an air combo without a hyper "can take off as much as 75%". One guide says Akuma and Ken can deal a super's damage without spending a bar.
- How: `launch and do j.lk, hk.hurrikane kick (qcb+hk)` (SRK 3649, australopitecus 2003). As an assist: call Ken and let the air kick hit.
- Sources: GameFAQs 7603 Kao Megura (gf-A, Ken/Gouki entry); 22349 and 22636 (gf-G: "ignores damage scaling", "1/10 per hit"); gf-H (assist "glitch"); gf-E (Akuma and Ken, no meter); SRK threads 3649 "Ken Glitch" and 14827 "Hurricane kick glitch" (2003-2006; #1 asks if the Xbox fixed it, #3 "doubts anything was changed").
- Versions in the sources: arcade and Dreamcast guides; the Xbox question is unanswered.
- Cause: found; it is data, not a scaling bypass. The air kick uses rows `0x3d` and `0x3e` of `hit_dt_27` (`atck_level + 61`, `src/s_pl27.c:1739, 1788`): damage 15 (light) and 17 (heavy) a hit, `K_M`, flags 0 (`data/hit_dt27.c:69-70`). The ground Tatsumaki uses `0x3a` and `0x3b`: 3 and 4 a hit (`hit_dt27.c:66-67`). Each spin loop re-arms the hit through the animation marks (`jtatsumaki_hit`, `s_pl27.c:1735-1743`), so one use makes several hits at 15 to 17. The scaling is applied: `dm_calc` reads `dm_hit_rate_tbl[0]` unless the row has `NO_SCALE` (`src/pl_dmg.c:553-558`), and these rows do not. The rate is 32/32 for the first four hits of a combo and then falls (`src/chrdef.c:124-126`: 30, 28, 26, 24, 16, 14, 12...). What the guides see is a base damage on every hit of a multi-hit move that equals a heavy normal's (13) and is four to five times the ground Tatsumaki's per hit, before the rate falls. As an assist it hits at the start of a combo, where the rate is still 32/32. Both facts are in the rows, which the mod never changed (the first commit of the file has the same rows). Confidence: high for the rows and the scaling path; medium for the hit count of one use (read from the animation, not run).
- In our build: yes, shown in round 1 for the single use: Ken's air Tatsumaki (214+HK) on a jumping Ryu does two hits of 17 (200 to 166, 17 percent of the bar for one move and no meter; rows 0x3d and 0x3e). The full launch combo of the source and a hyper for comparison were not recorded.
- The mod today: nothing changes the damage. Vital is 200 (up from 144), so one 15-damage hit is 7.5% of life, not 10%. PDS counts the air kick once per use, so a single use is untouched (`pl_pds_on_hit`, `src/pl_pds.c:362`); only a repeat in one combo deals 80% of the use before.
- Fix idea: if the user wants it lower, set rows `0x3d` and `0x3e` to a damage in line with the ground rows or a heavy normal. No code change, and the move editor can do it. It would also change Akuma only if his rows are the same (not read here).
- Recommendation: **decide**: the numbers are the original's, not a code error. Choose whether Ken's air kick stays a top-damage tool (the sources call it his best damage) or is brought down in balance. The "ignores scaling" claim itself is false.

## Unblockables and guard breaks

### 27-U1 Jump RK Hurricane Kick, then launch: guard break (one action per normal jump)
- What happens: "jump RK Hurricane Kick, launch" is listed as a guard break for Ryu, Akuma and Ken. The wider rule, repeated in several guides: after a block in a normal jump, the defender cannot block a follow-up before landing, so the follow-up hits. A GameFAQs entry says Ken is not the "invincible while moving" example.
- How: SRK thread 14340 post by System_1 (2002-09-22, in `srk-2.md:28`): "jump u RK, slight pause, shinku hadoken" (Ryu); "jump RK Hurricane Kick, launch" (Akuma/Ken). The Shoryuken.com list quoted in a guide gives Ken's: `J.Hurricane Kick / S.Jab, S.Strong --> Shin Ryuken` (a normal jump, the defender blocks, then the Shin Ryuken on the landing).
- Sources: GameFAQs gf-G (22349, quoted Shoryuken rule), gf-C (10193, "invincible while moving" excludes Ken); wiki System.txt guard-break section; SRK `srk-2.md:28`; GameFAQs 9003 ReCharredSigh (line 2815, Shoryuken.com's "Guard Crushes" list, not tested).
- Versions in the sources: not stated.
- Cause: found. The original `pl_guard_ok` asked `jump_atck_ck` and `air_guard_cnt`, so a fighter that air guarded once, or used a jump attack or air special, could not guard again until it landed. Now `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`). Confidence: high.
- In our build: no. The jump-state source of the guard break is gone.
- The mod today: `docs/balance/system.md` Guard: "No limit of one air guard per normal jump". What stays is that a defender with `guard_ng_timer` set or in `N_AIR_DASH` cannot guard (`pl_guard_ok`, `src/pl_act.c:1019-1028`); nothing here depends on Ken.
- Fix idea: none needed.
- Recommendation: **covered**: the mod removed the rule this guard break used.

## Infinites and loops

### 27-I1 Corner Tatsumaki infinite (Hurricane Infinite)
- Loop: `Jumping opponent in corner. j.Jab > j.Fierce XX Roundhouse Tatsumaki Senpuu Kyaku [2 hit] \/ /\ j.Jab > j.Fierce XX Roundhouse Tatsumaki Senpuu Kyaku [2 hit] ...` (gf-D 8167, afroshouji). The short form: `Jump LP > HP XX qcb + HK \/ /\ ...`. A third notation: `(In Corner) Jump in, LP, LP, LK Hurricane Kick, repeat. INFINITE!!` (9435 TBui). Repeating part: j.LP, j.HP (or j.LP, j.LP), air Tatsumaki (the HK version, two hits; the LK version in the third), land, rejump. In the third notation j.LP is used twice a pass, so PDS reaches its 4th use in the 2nd pass.
- Conditions: the opponent is jumping and cornered. Ken jumps toward him first, then straight up. It works only until Ken begins to slide out of range, and not on Kobun (the Servbot).
- Sources: GameFAQs 8167 afroshouji (lines 3898-3904, 3984-3989); 7566 Raw64life (lines 576-590, "Hurricane Infinite"); 9435 TBui (line 197, not stated as tested).
- What ends it in the original: nothing but range (Ken slides) and the opponent's size.
- Against PDS: the loop uses three moves, each counted per use on the victim: air j.LP, air j.HP and the air Tatsumaki (a special, grouped by `pl_sp_type`, `pl_pds_on_hit`, `src/pl_pds.c:389, 418-424`). The count clears only when the combo ends, which it does not here. Each repeat deals 80% of the last, and from the 4th use of a move it loses the strongest property it still has: these rows (`ZU | NO_VEC`) have no bounce or hard knockdown, so the steps go to the hit-stun cuts (3/4, 1/2, 1/4), then the end of the hit stun and a free air tech. So about the 7th loop frees the opponent; the 22nd use of any one move is the worst case. The mod's "air tatsu has no landing recovery" makes each loop faster, which does not change the count. Reverse beat is no help to the loop: each jump is a new string. Not run against this loop.
- Recommendation: **covered**: PDS ends it at about the 7th repeat. Worth one headless check if the user wants the number.

## Quirks
None documented.

## Port-only
- None documented. SRK 14827 asks whether the Xbox version fixed the Hurricane Kick damage; the replies doubt it, so it is not a port-only item.
