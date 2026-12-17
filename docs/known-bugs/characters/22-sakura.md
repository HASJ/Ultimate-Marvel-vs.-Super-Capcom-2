# Sakura (22)

[12 items kept, 17 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Names merged: Sakura, Sakura Kasugano, Dark Sakura, Hiyakeshita Sakura (a second character id in one guide; the same loops).

Dropped (17): Tatsumaki damage on the ground (a damage value), Ashura Senkuu moving through supers and the Ashura Warp "runaway" (invincible teleport; strategy), LK Shunpuu Kyaku hopping a ducking small character (a hit-box height), the ducking LK "OTG effect" (a property), the win pose that depends on a taunt hit (trivia), the taunt hit on a target with no life (a damage rule), Shun Goku Satsu and air Hadoken and Haru Ichiban not releasing the down limiter (the down limiter is not named anywhere in the code, so no cause can be given; Joo's data points), Joo's unavoidable and constant-time knockdown list, Joo's assist notes, the wiki's Dark Sakura move notes and input inconsistencies, the team hyper whiffs (the system rule "assist type decides the team hyper"), Sakura in the home endings, Morrigan's Variable Combination and Gouki's Shun Goku Satsu pointers (their pages), and "Dark Sakura Raging Demon is unblockable" (it is a grab: `shungoku_dash` uses `pl_catch_ck`, `src/s_pl22.c:1286`).

## Glitches

None documented.

## Unblockables and guard breaks

### 22-U1 Shun Goku Satsu and the Dark transformation start without a guard cue
- What happens: Joo's DHC table lists "Sakura 421+LK" (Shun Goku Satsu), "D.Sakura 421+LK" and "D.Sakura LP-LP-6-LK-HP" (the transformation) among supers whose start "does not force the opponent to block". Shoryuken thread (System_1, 2005) turns this into a trick: call a fast assist, and just before it lands start one of these supers; the assist cannot be blocked ("Sakura rdp+LK, Raging Demon" are on the list of supers that work).
- How: assist call, then the super just before the assist's hit.
- Sources: Joo data_dhctimes (via zachd); SRK thread 3 (System_1, posts #1, #10, #11, 2005-05/06, tested in training, "timing can fail").
- Versions in the sources: not stated.
- Cause: a defender enters `N_GUARD` only when the other side has a work with the ATK flag out (`pl_guard_req_ck`, `src/pl_act.c:965-980`; `em_atck_out_ck`, `:1083-1095`). The animation of the super's start has `atck` 0 on every frame: `pl22_super_18` (Shun Goku Satsu, `data/char_22.c:3289`, 8 game frames before the flash frame that has `cg_type`) and `pl22_super_19` (the transformation, `data/char_22.c:3325`). Her other supers (`pl22_super_01`, `_09`, `_12`, `_15`) carry ATK from frame 0. Then `pl_hyper_start` (`src/pl_sub.c:1408`) freezes the defender for the flash and gives it 10 frames of hit stop after it (`src/hyper_ef.c:84-87`), in which it cannot start a guard (`src/pl_main.c:337-346`). A fast assist whose own ATK flag appears one frame before it hits therefore lands on a defender who never entered guard. Confidence: high for the data and the mechanism, medium for the exploit (which side moves first alternates, `pl_list_set`, `src/pl_team.c:432`; not measured).
- In our build: yes (no `BUILD_DATE` block on these), shown in round 1 for the Dark Sakura change (421+LK): the Ryu assist (A1) is called, the super follows 4 frames later and the assist's attack lands a full hit (20) on the auto-guarding dummy; with the super 7 or more ticks later the same assist is guarded (chip 2). Shun Goku Satsu was not tried.
- The mod today: nothing (the 8 frames of auto guard exist only on landing or entry, `pl_entry_land_ck`).
- Fix idea: put the ATK flag on the start frames of `pl22_super_18` and `pl22_super_19` (`data/char_22.c`), as the other four supers have. Touches only those two animations. Better: the system fix of the flash (a guard check when the freeze ends), see Hood's 1f-U1 and Dhalsim's 25-U1.
- Recommendation: **fix**: the data fix is two animations; it removes the one reason the trick works for her.

### 22-U2 Guard-break corner infinite (Sakura, and Dark Sakura)
- What happens: "she even has a guard-break corner infinite, as well as Dark Sakura mode." No notation, no steps.
- How: not stated.
- Sources: GameFAQs 57829 b0x0rzkirb0 (Hayato FAQ), lines 2977-2978.
- Versions in the sources: not stated.
- Cause: unknown without steps. The known guard breaks of this kind came from the one-air-guard-per-jump rule (a jump-in string while the defender cannot air guard twice). Confidence: not found.
- In our build: probably not.
- The mod today: `jump_guard_ck` always returns 1 (`src/pl_act.c:1041-1045`), so an air guard is allowed again after every guard; the 8 frames of auto guard on landing and `guard_prot_ck` (`src/pl_dmg.c:633`) also apply.
- Fix idea: none.
- Recommendation: **covered**, if the loop is the jump-in guard break. Ask the user for the steps if it matters.

## Infinites and loops

### 22-I1 Jump-in string into Shunpuu Kyaku in the corner (Kasugano and Hiyakeshita)
- Loop: `Jumping opponent in corner. j.Jab > j.Short > j.Fierce XX Shunpuu Kyaku [2 hit] \/ /\ ...` (also `Jump LP > LK > HP XX qcb+HK`); repeating part: the string and the special.
- Conditions: opponent in the air, in the corner.
- Sources: GameFAQs 8167 afroshouji, lines 5492-5497 and 5602-5607.
- What ends it in the original: nothing stated.
- Against PDS: three normals and one special, each repeats every cycle; the Shunpuu Kyaku (`pl22_sp_shunpu`) reaches its 4th use in the 4th cycle and loses its properties first (knockdown, refusal of air recovery), then hit stun is cut; the opponent is free by about the 7th cycle.
- Recommendation: **covered**.

### 22-I2 "Sakura's infinite": J.Jab, J.Short, J.Fierce, J.Short, rejump, repeat
- Loop: `J.Jab, J.Short, J.Fierce, J.Short \/ (rejump straight up and repeat)`; the second J.Short may be an air Shunpuu Kyaku.
- Conditions: opponent cornered; late hits so she lands on the 2nd J.Short. "You build meter insanely quickly".
- Sources: GameFAQs 14578 ReCharredSigh, lines 1645-1654 (from the Sakura FAQ or the Will Moose FAQ).
- What ends it in the original: nothing stated.
- Against PDS: four normals counted by row repeat every cycle; reverse beat gives each once per string, and each cycle is a new jump, so it is allowed; PDS cuts hit stun from the 4th cycle and frees the opponent by about the 7th.
- Recommendation: **covered**.

### 22-I3 FAQ Infinite 1: (j.LP, j.LK, j.HP, j.LK, \/, re-jump straight up)
- Loop: as written.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001, Sakura, lines 507-512).
- What ends it in the original: nothing stated.
- Against PDS: same as I2.
- Recommendation: **covered**.

### 22-I4 Edwin Chow 2.7: jump LP, LK, HP, LK Shunpuu Kyaku in the corner
- Loop: `jump LP, jump LK, jump HP, (still in air) LK Shunpuu Kyaku, repeat`.
- Conditions: opponent trapped in the corner, in the air.
- Sources: GameFAQs 7494 Edwin Chow, lines 374-375.
- What ends it in the original: nothing stated.
- Against PDS: same as I1.
- Recommendation: **covered**.

### 22-I5 Shououken juggle repeat (Edwin Chow)
- Loop: `standing LK, LK, (S.Jump) LP, LK, LK, LK-Shunpuu Kyaku, HP air-throw, (land) dashing-ducking LK (OTG), ducking HP, (S.Jump) LP, LP, LP-Shououken, repeat`.
- Conditions: the opponent must not recovery-roll.
- Sources: GameFAQs 7494 Edwin Chow, lines 339-347.
- What ends it in the original: the opponent's roll.
- Against PDS: the air throw is not counted but the OTG LK, the ducking HP, the three LPs and the Shououken are. The OTG is once per combo in the mod's rules except that a throw resets it (see 22-Q2), and a throw is capped at two per combo. PDS cuts the counted hits by about the 4th cycle.
- Recommendation: **covered**.

### 22-I6 Tatsu infinite (wiki)
- Loop: "She can do the shoto tatsu infinite." No notation.
- Conditions: not stated.
- Sources: SuperCombo wiki, Sakura page.
- What ends it in the original: not stated.
- Against PDS: the tatsu is one special (`pl22_sp_shunpu`, a multi-hit counted once per use); it is the repeating part of any such loop, so PDS ends it by the 7th use.
- Recommendation: **covered**.

### 22-I7 Joo Sakura01 and Sakura02: (NJ, LP MK HP > Shunpukyaku) xN
- Loop: `{NJ > LP MK HP > Shunpukyaku} xN`; Sakura02 starts with the Psylocke alpha assist.
- Conditions: Sentinel (Joo's confirmed target); patterns 2, 151, 40.
- Sources: Joo sheet 004 loop table.
- What ends it in the original: not stated.
- Against PDS: three normals and one special per cycle: the same as I1.
- Recommendation: **covered**.

### 22-I8 Chain > immediate second jump (Joo pattern 78)
- Loop: chain then immediate second jump, "develops into an infinite"; Sakura's cell reads "Psylocke13" (the sheet's columns may be shifted).
- Conditions: not stated.
- Sources: Joo sheet 003, pattern 78.
- What ends it in the original: not stated.
- Against PDS: the chain's normals repeat per cycle and are counted; cannot be checked further without a recipe.
- Recommendation: **covered**.

## Quirks

### 22-Q1 Midare Zakura gets full hits on Hyper Armor, and with an assist connected
- What happens: an auto-combo super normally stops early on a Hyper Armor defender; Midare Zakura (qcf+KK) does all its hits. The note on partner assists says the other auto-combo supers "will only cause one hit if used when a partner assist connects", but Sakura's works.
- How: Midare Zakura on a Hyper Armor user, or on a point fighter while the assist connects.
- Sources: GameFAQs 7603 Kao Megura, lines 2987-2990 and 5307-5310; GameFAQs 7494 Edwin Chow, lines 180-184 and 251-255 (note by KronoVortx).
- Versions in the sources: not stated.
- Cause: `midare_run` (`src/s_pl22.c:2152-2199`) takes its "blocked or missed" branch only when `hit_flag & HR_GUARD` or the target is not a fighter (`em_w->chain_no`, line 2169). Armor is `HR_ARMOR`, which it never tests (compare Ryu's and others' hypers, which test it: `src/s_pl1e.c`, `src/s_pl20.c`), so it falls into the carry branch (line 2179): the target's hit stop is set to 20 and its x follows Sakura each frame (`midare_hit`, line 2202). An assist is a fighter work (`chain_no` 0) and is carried the same way. Confidence: high for armor, medium for the assist (no test that excludes an assist was found).
- In our build: yes.
- The mod today: nothing.
- Fix idea: none needed; to match the other supers add `HR_ARMOR` to the test on line 2169.
- Recommendation: **keep**: a property players use; no harm.

### 22-Q2 A throw resets the one-OTG rule: the "uncombo"
- What happens: a throw in a combo lets another OTG hit land; up to two throws fit in one combo. Sakura's air Fierce throw, D.Roundhouse (OTG), then a throw again; finishers Midare Zakura or Shinkuu Hadoken.
- How: air P-throw, D.Roundhouse, throw again.
- Sources: GameFAQs 14578 ReCharredSigh, lines 1714-1741 (credit JChensor).
- Versions in the sources: not stated.
- Cause: the cap of two throws is `em->catch_cnt >= 2` in the throw's hit check (`src/hit.c:340`); `catch_cnt` rises in each throw release (`src/pl_main.c:1976` and following) and is cleared when the defender leaves the listed acts (`src/pl_main.c:405-414`). The OTG rule's own code was not read (the down limiter has no name in the source). Confidence: high for the cap, not found for the OTG reset.
- In our build: yes.
- The mod today: PDS does not count throws (`pl_pds_on_hit` is not called for a catch), but it counts the OTG normals and the finishers.
- Fix idea: none needed.
- Recommendation: **keep**: bounded to two throws; the counted hits between them fall under PDS.

## Port-only

None documented.
