# Chun-Li (1b)

[8 items kept, 21 dropped as ordinary move properties, false claims or system items. Sources: see ../sources.md]

Move names: Kikouken (QCF+P), Tenshoukyaku (the rising kick), Kikoushou (hyper, QCF+PP, "expansion" as an assist), Senretsukyaku (hyper, QCF+KK, "Sen Retsu Kyaku"), Hazan Tenshou Kyaku (hyper), Hyakuretsukyaku (hyakuretsu, tap K), Shichisei Ranka (air hyper). Files: `src/s_pl1b.c`, `src/shl1b_00.c`, `data/hit_dt1b.c` (rows in `include/pl1b_def.h`). No balance file exists for her.

Dropped (21): the taunt that does 1 damage and cannot kill (`pl1b_at_chouhatsu`, row 56 of `data/hit_dt1b.c`: damage 1 and the `NO_KO` flag, a designed property; the "Gomen ne" of Joo's sheet is the same taunt); the anti-air assist knocking the opponent to the top of the screen; one air dash or one wall bounce a jump (`pl_wall_jump_ck`, `src/pl_act.c:547`); the triangle jump pointer (see `16-marrow.md`); the Senretsukyaku limiter notes and Hyakuretsu "after a limiter release" (Joo, system limiter rules); Joo's pattern 23 "cancel before the hit still shows the attack box" (a system item the mod already treats as the kara cancel, system.md "Inputs and movement"); Hyakuretsu cancel marks; the Kikoushou assist as an overhead and its OTG and headcrush claims (assist properties, SRK 8477 doubted by its own thread); the "CCC" remark and the win-pose taunt "repeat" (not loops); Joo's property tables and "unclear" cells; the MvC1 limiter note; the "Dan18" cell; the 14-hit juggle quote.

## Glitches

### 1b-G1 Senretsukyaku: the hits break and the opponent can guard the rest
- What happens: "sometimes the hits can be interrupted in the middle by guarding, around the 20th to 23rd hit; the opponent can guard the rest". The wiki adds that an opponent who was on the ground when hit counts as grounded until the final kick, and that the super is "extremely hard to combo into" except from c.HK.
- How: combo o1 of GameFAQs 8167, with the kick buttons mashed so the super lasts longer. In round 3: crouching HK knocks the opponent down, Senretsukyaku (QCF+KK) cancelled out of it, the light kick mashed for the whole move (a mash that gave 20 kicks never broke), against a defender set to guard after the first hit.
- Sources: gf-D-glitches 8167 afroshouji (lines 1398-1401), gf-D-infinites (line 253); wiki Chun-Li Super Moves.
- Versions in the sources: not stated.
- Cause: not found. The hits are the kicks of her own animation (`senretsu_kick` sets `atck_no` from `cg_flag1` each cue, `src/s_pl1b.c:1586-1612`) with row 45 (`A_HYPER`, `NO_ZU`, hit stop 1, `data/hit_dt1b.c:112`). A victim is unguardable only while it is in `PL_DAMAGE` (`guard_ng_ck`, `src/pl_dmg.c:719`); if the gap between two kicks is longer than the victim's hit stun the victim returns to neutral and can guard the rest. The gap depends on the victim's reaction (a grounded victim is "grounded" in hit stun, a short one). Round 3 did not find a gap between kicks: the victim, knocked down by the crouching HK, left the hit state (`routine_1` 3 to 0, the combo counter reset) at the 27th hit, the same tick whatever the air-tech option, so it is the knocked-down victim's own timeout while the kicks still come; the guard option then decides, guarding (air guard, then standing guard, vitality unchanged for the rest of the kicks) or recovering and getting up. Confidence: medium for this path, not found for why the timeout is shorter than the move.
- In our build: yes, shown in round 3 (the break comes at the 27th hit, not the 20th to 23rd, and needs the longer, mashed move). No `BUILD_DATE` branch in `s_pl1b.c`.
- The mod today: hyper hits are not counted by PDS (`pl_pds_on_hit`), and `guard_prot_ck` only helps a defender who already guarded.
- Fix idea: none until a trace says which kick leaves the gap; then lengthen that kick's hit stun or the stance of the victim.
- Recommendation: **decide**: needs a test run (Senretsukyaku on a grounded victim, log `routine_1` of the victim per frame).

## Unblockables and guard breaks

### 1b-U1 Down-back + HK flip crosses up at close range
- What happens: Chun-Li's DB+HK flip "will automatically cross up the opponent if the two are close together", so a blocking opponent is hit from behind.
- How: DB+HK close to the opponent. Two guides call cross-ups "virtually unblockable" and say it "may not work every time".
- Sources: gf-C-glitches 10193 (swidly, John Malone, lines 39-43, 521-525); gf-1-glitches; system digest "Cross-up confusion at close range".
- Versions in the sources: Dreamcast.
- Cause: the guard state is entered by `pl_guard_req_ck` from the stick and the opponent's side at that moment (`src/pl_act.c:960-976`); `guard_ck` (`src/pl_dmg.c:603`) tests only the state and the high/low type, not which side the hit comes from, so a turn of the attacker over the defender breaks the guard in the turn-around frames (the engine's own timing). Confidence: low (the path of the turn is not read).
- In our build: yes.
- The mod today: guard protection (`guard_prot_ck`, `src/pl_dmg.c:633`) starts only after a guarded first hit that was a cross-up; a first hit that connects is not stopped.
- Fix idea: none; a cross-up is a technique.
- Recommendation: **keep**: the sources themselves call it a technique.

### 1b-U2 Air dash jab guard breaks, with an Anakaris or Blackheart assist
- What happens: three set-ups from one guide (GameFAQs 11297 Stuc2k): (a) air dash low to the ground, throw a jab, and when the guard "lets up" use Hazan Tenshou Kyaku (`DPM + KK`, a hyper) as soon as Chun-Li lands, which also hits tag-ins; (b) when someone jumps in, call Anakaris, then `DB.HK` ("Anakaris should nail their defense and Chun Li will most often land on them"); (c) a jab in the air, call Blackheart after the double jump, then a triple jump and a dash at the opponent on the way down.
- How: as written; "swift hands" for (a).
- Sources: GameFAQs 11297 Stuc2k (lines 252-256, 496-503, 563-566), not stated as tested.
- Versions in the sources: not stated.
- Cause: (a) and (c) are the original one-air-action rule: a block in a normal jump spent the air guard until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`), and an incoming tag-in was a normal jump too. (b) is an assist's block stun followed by the DB+HK cross-up of 1b-U1. Confidence: high for the rule, not tested for the strings.
- In our build: no for the rule-based breaks. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`) and `pl_entry_land_ck` (`src/pl_main.c:1187`) gives an incoming fighter 8 frames of auto guard on landing. The cross-up of (b) stays (1b-U1), and so does the Hazan Tenshou Kyaku flash rule (SYS-U1).
- The mod today: system.md, Guard: "No limit of one air guard per normal jump"; "No unblockable incoming setups".
- Fix idea: none.
- Recommendation: **covered**: the rule is gone; the cross-up half is the technique of 1b-U1.

## Infinites and loops

### 1b-I1 FAQ Infinite 1: j.LP, j.LK, j.HP, j.HK, down, re-jump
- Loop: FAQ (Will Moose 2001): "(j.LP, j.LK, j.HP, j.HK, \/, re-jump straight up)". Repeating part not given.
- Conditions: not stated. Chun-Li's wall jump and air dash are one per jump.
- Sources: MvC2 glitches and infinites.txt lines 284-289.
- What ends it in the original: not stated.
- Against PDS: four air normals, each once per string by reverse beat; PDS counts each: j.LP, j.LK, j.HP and j.HK all reach 7 uses on the 7th pass, and the knockdown properties of j.HK go first (4th use). The ARC FAQ (8167, line 273) marks Chun-Li "no" for infinite.
- Recommendation: **covered**: PDS ends it by about the 7th pass.

### 1b-I2 Launch, A, C, A, C, d+C stomp, A, C, A, C repeated
- Loop: GameFAQs 14001 bahmat (lines 2036-2039): "after launching, A, C, A, C, d+C (the old d+MK stomp which keeps your foes in the air) then A, C, A, C, again. Repeat as far as you can." The guide got at most 13 hits before dropping it.
- Conditions: after a launcher, in the air.
- Sources: gf-B-infinites 14001 (lines 21-27).
- What ends it in the original: the player's timing (not called an infinite).
- Against PDS: the head stomp (`pl1b_at_jdown_hk`) and the air normals are one use each per pass; the stomp has no knockdown to lose first, so the 4th use cuts hit stun and the 7th frees.
- Recommendation: **covered**.

### 1b-I3 Rejump air combo on Sentinel, and the jump-dash-LK-LK-HK loop on big characters
- Loop: wiki (Advanced Strategy): "She has an infinite on Sentinel and can rejump in her air combo to continue it" and "Infinite (big characters only): (Jump, xx dash, J LK, J LK, J HK, repeat)". The wiki says the 360/PS3 versions changed the timing. Also the zachd.com list (four Chun-Li videos, unseen) and an unnamed "Shom" infinite off a Psylocke assist (video only; the SRK combo is "launcher, sj.lk, d+hk, dash, j.lk, j.hk").
- Conditions: big characters (Sentinel); an assist for the Shom version.
- Sources: wiki-chars-1 lines 324, 335-341; web-community; srk-1 line 30 (Shin-Chan, BeaTs).
- What ends it in the original: nothing stated.
- Against PDS: j.LK is used twice a pass, so its 7th use comes on the 4th pass; j.HK, the stomp and the dash cancel follow. The mod's dash button (LP+HP) is a separate input but a dash does not clear PDS.
- Recommendation: **covered**: PDS ends it; the original's timing is not needed.

### 1b-I4 Hyakuretsu kick xN (Joo Chun-Li13 and Chun-Li14)
- Loop: Joo's loop table: "百列*N" (Hyakuretsu kick repeated) on a floating character at the corner (Chun-Li13, pattern 218) and on H-armour characters (Chun-Li14, pattern 225).
- Conditions: a floating character in the corner; or an armoured character.
- Sources: joo-skill-combo lines 373-374; joo-skill-combo pattern 78 (chain > immediate second jump, Chun-Li24, line 321) and Joo's dizzy list (Chun-Li 51 hits, joo-system line 457).
- What ends it in the original: the dizzy (Joo gives 51 hits to dizzy) for the measured loop; nothing stated for the others.
- Against PDS: Hyakuretsu (`pl1b_sp_hyakuretsu`, row 4d, `A_SPECIAL`) is one use per pass; the special has a launch (`BU_O`) that is lost first (4th use); 7th use frees. The 51-hit loop is also stopped by the stun count (it refills when the combo ends, system.md).
- Recommendation: **covered**.

## Quirks

### 1b-Q1 Head stomp (air d+HK) refreshes the air attack and special counters
- What happens: the stomp can be repeated on the opponent, and each one gives her a fresh air attack and a fresh air special (the wiki says it "resets your jump assist counter" so an assist can be called again; the General Info says it must hit).
- How: air d+HK, on the opponent or a guard.
- Sources: wiki Chun-Li, Normal Moves and General Info (assist tricks).
- Versions in the sources: not stated.
- Cause: `lever_atck2_fall` waits for `hit_flag` (a hit or a guard), then `lever_atck2_bound` sets `jump_atk_cnt = JATK_ONE` and `jump_com_cnt = 0` when the bounce ends (`src/s_pl1b.c:835-880`). `jump_atck_ck` (`src/pl_act.c:1049`) reads both. `partner_ck` has no counter per jump (`src/pl_com.c:1010-1107`), so the "assist counter" of the wiki is the air action counter or no longer exists in the mod. Confidence: high for the counters, not found for the assist count.
- In our build: yes.
- The mod today: assists can be called in any jump and at any time (system.md "Assists"), so the extra call is not a difference.
- Fix idea: none.
- Recommendation: **keep**: a deliberate bounce move. Check it again if PDS needs a count of stomps: it is counted per use.

## Port-only

- XBLA/PS3 (2009): Chun-Li's "shom" combo broken (the dash after the stomp) and j.d.MK using the wrong recovery; the wall bounce affected by the screen width. Sources: srk-3 lines 4 and 164 (thread 75488), srk-1 line 30. The wiki says the 360 and PS3 versions changed the timing of her infinite.
