# Hayato (12)

[6 items kept (1 glitch, 0 unblockables, 4 infinites and loops, 1 quirk), 19 dropped as ordinary move properties, input quirks, wiki oddities, Joo table cells with no mechanism, the Fierce Guren cross-under note, Anakaris's infinite on Hayato (04-anakaris), or pointers to other characters' pages. Sources: see ../sources.md]

## Glitches

### 12-G1 Plasma Lock: the Level 3 cancel under 3 bars freezes Hayato on the last Plasma Combo punch
- What happens: with fewer than 3 super bars, Hayato does the Plasma Combo (B+LP, LP, LP, LP) and cancels it into Black Hayato's command (LP, HP, Back, LK, HK). He stays in the last LP frame until he super jumps, and can be hit. Web sources call it a freeze: the opponent freezes too in positions that cannot be super-jump cancelled "but tag still works"; a CPU opponent that blocks stays blocking until time runs out. Joo writes the same condition as "Ura Rasetsu-zan [裏羅刹斬] below 3 bars freezes the game at any time in the Plasma Combo regardless of the motion" (the notes do not say it is the same move; the 3-bar condition matches).
- How: gauge level 0 to 2; B+LP, LP, LP, LP; during the last punch's cancel window enter LP, HP, Back, LK, HK ("you must NOT have enough super bar for it to work").
- Sources: SRK 4895 "Hayato Glitch" (2004-03-14); web-community.md glitch 5 (Brian "Littledragon" Jin, oocities warganic page); web-official.md list; Joo (joo-system.md section S. Hayato item 45, bug list line 507); code-onyx.md ("Hayato Plasma Lock glitch", high confidence).
- Versions in the sources: DC and Arcade (web pages).
- Cause: `black_ck` (`src/s_pl12.c`) called `com_sw_set` (`src/pl_com.c`) before the gauge test. The sequence's last button (HK) sets `atck_pk = 1`, `atck_level = 1`; then `if( *pl_w->gauge_level < 3 ) return 0`. The punch chain continues, but `nml_move` (`src/s_pl12.c`) now takes the kick branch, and `stand_kick_move` (`src/s_pl12.c`) has cases only for `nml_no` 3, 4, 2, 0 and 1. The chain's later punches have a larger `nml_no` (5 to 12, the chain tables `ex_tbl_04` to `ex_tbl_0d`, `src/s_pl12.c`), so no `pl_char_move` runs and the frame never advances. `act_nml_atck` (`src/pl_main.c`) still lets a super jump or a hit out. With reverse beat a press after the hit cancels the punch into a normal, so the command has to be finished before the last punch hits (its first LP is the one that starts that punch). Then he froze until something hit him: shown in a test build with the Plasma Combos (F34) and without F13. Every other Hayato hyper test the gauge first. Confidence: high (shown in a run with the natural combo).
- In our build: fixed (F13). The 76-tick pose of round 1 (animation 0802) was his ordinary 5HK, which the HK of the command starts as a chain, not the freeze.
- The mod today: `black_ck` tests the gauge before it writes. The Plasma Field exemption and the hard knockdown (docs/balance/capcom/hayato.md) do not touch it.
- Fix idea (done): move `if( *pl_w->gauge_level < 3 ) return 0 ;` above `com_sw_set` in `black_ck`. The same order was in Guile's `sonic_ck` (`src/s_pl02.c`), where a refused Sonic Boom took the second kick's hit from his 2HK, and in Charlie's `moonsault_ck` (`src/s_pl21.c`), where it did nothing visible; both are changed too.
- Recommendation: **fix**: a two-line change, and it freezes the player on a normal combo input.

## Unblockables and guard breaks

None documented. (Dropped: "Azn Mandoo unblockable after an aerial Plasma Field" is a hit on an opponent who is knocked down and cannot block, and the author's own condition is that he does not roll; Joo's "JK-throw = unavoidable" lines are knockdown table rows.)

## Infinites and loops

### 12-I1 Plasma Field: unlimited supers and unlimited Plasma Combos for about 8 seconds
- Loop: `Launcher, A, C, A, C, end with a Plasma Field` then throw "Supers till the cows come home" (GameFAQs 14001); "unlimited Plasma combos" after the hyper combo connects (GameFAQs 22636); "your infinite supply of chi", the guide's "infinity super" (GameFAQs 7546). Repeating part: Black Hayato and the other hypers, or the Plasma Combo's button strings, while the blue flash lasts.
- Conditions: the Plasma Field (QCB+KK, `com_field`, also in the air) must hit. For the flash he cannot use the Plasma Field, Variable Attack or Variable Combination again, cannot DHC while the timer shows, cannot switch out by himself (Joo); a Variable Counter switches him out and ends it. Corner or midscreen: not stated.
- Sources: GameFAQs 7409 (Johnny Foodmaster, "either version (DC or Arcade)"), 7603 (Kao Megura), 14001 (bahmat), 22636 (Heat Clarense), 7546 (JChristopher); wiki Hayato ("free supers for about 8 seconds"); Joo (section S. Hayato item 48).
- What ends it in the original: the timer above the super meter.
- Against PDS: the mod made the Plasma Field an exempt install (`pds_exempt_installs`, `src/rules/pds_exempt_installs.h`, `PDS_INST_HAYATO_FIELD`): while it runs his moves keep every property, but their uses still count and damage still falls 80% per repeat; the 22nd use deals 1% and frees the opponent. Hyper combo hits are never counted (`pl_pds_on_hit`, `src/pl_pds.c`), so a string of hypers is limited only by the hyper combo damage table. Every Plasma Combo starts with 4LP or 4HP, and each of the two frees the opponent on its 22nd use, so it repeats at most 21 times from each start; the slam that ends the longer ones is of the hyper kind and is not counted. Hypers are free of PDS. From the arrival of reverse beat to F34 the Plasma Combos could not be done.
- Recommendation: **keep**: the install is the move's design and the mod already chose to exempt it. Whether repeated hypers need a limit is the user's balance call.

### 12-I2 Joo's Hayato08: LP Plasma x N (Roll)
- Loop: `LP Plasma x N` (Joo combo 3); repeating part: the LP Plasma Combo.
- Conditions: Roll only.
- Sources: Joo (joo-skill-combo.md sheet 004, line 377).
- What ends it in the original: nothing stated.
- Against PDS: each string's hits are counted per move. Its first hit, 4LP, is free for 5 uses, has its hit stun cut on the 6th to 8th and frees the opponent on the 9th, so the loop ends by the 9th pass. In our build it does not link: Roll is free before the next 4LP can hit (in the corner, no assist). Reverse beat limits each normal once per string.
- Recommendation: **covered**: PDS.

### 12-I3 Joo's Hayato14: (NJ, LK MK HP, land) x N (Sentinel)
- Loop: `(NJ > LK MK HP > land) x N` (Joo combo 151); repeating part: the jump-in string.
- Conditions: Sentinel only (a large target).
- Sources: Joo (joo-skill-combo.md sheet 004, line 378).
- What ends it in the original: nothing stated.
- Against PDS: air normals counted per use; ends by about the 7th pass.
- Recommendation: **covered**: PDS.

### 12-I4 Joo's Hayato15: (HK, SJGC) x N, and the "Hayato HK infinite"
- Loop: `(HK > SJGC) x N` (Joo, no target, no combo number); Joo's dizzy experiment: "Hayato HK infinite" lasts about 52 to 55 hits (range 46 to 61, once 62) before dizzy. Repeating part: HK.
- Conditions: not stated.
- Sources: Joo (joo-skill-combo.md line 379; joo-system.md sheet 6, line 458).
- What ends it in the original: the dizzy meter (about 54 hits; the stun count refills when the combo ends in our build).
- Against PDS: HK is one move: 3 free uses, hit stun cut over the next three, ended at the 7th, 1% and freed at the 22nd. Far below the 54-hit dizzy. Outside the Plasma Field only.
- Recommendation: **covered**: PDS (inside the Plasma Field the exemption lets it run to the 22nd use).

## Quirks

### 12-Q1 The Plasma Combo's last hit: an extra LP makes the knockdown unavoidable; hit 5's knockdown is unrollable
- What happens: Joo: after the chain, "an additional LP pressed before down avoidance is established makes the knockdown unavoidable, no matter whether the last hit connects", even if the avoid command was set before; delaying still gives unavoidable; a quickly rising opponent can counter in the last hit's motion. The wiki: "the knockdown this move applies is unrollable, so if you press LP again for Hit 6, it'll combo"; hit 6 hitting OTG gives a forced roll and corner carry midscreen; the air throw's knockdown is also unrollable.
- How: Plasma Combo, then one more LP.
- Sources: Joo (joo-system.md section S. Hayato item 46, bug list line 509); wiki Hayato (section 1).
- Versions in the sources: not stated.
- Cause: found in the mod's notes, not by this research: the stock game gave the ground recovery lock only in the routine of the chain's next attack (`chain08_atck`, `src/s_pl12.c:1748`), on each frame while it ran. The knock-away hit (row `0x4a`, `pl12_at_chain_11`) alone ended in a soft knockdown. Confidence: high (the mod's own rule comment, `src/pl_bounce.c:232, 240`).
- In our build: no for the extra-LP dependence: `ground_hit_rules[]` (`src/rules/ground_hit_rules.h`) and `air_hit_rules[]` (`src/rules/air_hit_rules.h`) give row `0x4a` a hard knockdown on the hit itself.
- The mod today: covered (docs/balance/capcom/hayato.md, Plasma Combo's knock away, 2026-12-14).
- Fix idea: none.
- Recommendation: **covered**: the mod's rule. The corner-carry OTG from hit 6 is unchanged and not a bug.

## Port-only

None documented.
