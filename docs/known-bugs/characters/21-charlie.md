# Charlie (21)

[5 items kept, 8 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Names merged: Charlie, Nash. The original FAQ has no Charlie entry. The Shoryuken notes name Charlie only in a Sonic Boom/flying-screen question (srk-1, 2007) that has no answer, so nothing was added from them.

Dropped (8): opponents rolling out of the grab follow-up (a player-side counter), Somersault Justice's OTG icon and 3-frame window (a property of the move), Sonic Break mash for more booms (a mash property), Nash beta assist crossing up and missing a crouching Black Heart (assist box), Crossfire Blitz stopping after the first hit and "cannot be released" (Joo, UNSURE; a property), Sonic Boom/Sonic Break non-down conversion and the down HK blow-away (property flags), "no limiter-release character can follow Somersault Justice" (a limit on follow-ups), and Rogue's Power Drain list (Rogue's page).

## Glitches

None documented.

## Unblockables and guard breaks

None documented.

## Infinites and loops

### 21-I1 Air grab, d+C, Launcher (same as Guile)
- Loop: air grab (B for Charlie) to a knockdown, then d+C, then Launcher, repeating the chain "again and again until your opponent croaks".
- Conditions: no corner or distance condition is given. Better players "roll out from underneath you before you throw that d+C".
- Sources: GameFAQs 14001 bahmat, line 2951 (Charlie, "the same infinity combo possibilities") and lines 2893-2898 (Guile).
- What ends it in the original: the opponent rolling out of the knockdown, or the player missing the timing.
- Against PDS: the air throw itself is not counted (a throw goes through `catch_damage`, not `pl_pds_on_hit`, `src/pl_pds.c:362`). The d+C and the Launcher are normals, counted by row: free for 3 uses, then hit stun is cut and the Launcher loses its air launch, so by about the 7th cycle the opponent is not launched or can tech at once. The count clears only when the victim reaches neutral (`combo_reset`, `src/combo.c:110-126`); a knockdown that is rolled out of clears it, which is the same case as the original's escape.
- Recommendation: **covered**: PDS cuts the two counted hits; a throw does not clear the combo.

### 21-I2 Throw loop (wiki, no notation; a guide gives the steps)
- Loop: "Also has a nice throw loop." No steps on the wiki. GameFAQs 12846: an OTG `Forward+HK` throw with `c.LK, c.HP` starts a throw loop, "you can only do two throws before you can't do any more"; it can be tech-hit or rolled out of. Reported as taking about two thirds of Cable's life in Dreamcast training. Repeating part: the throw, `c.LK, c.HP`, the throw again, at most twice.
- Conditions: the first guide: not stated. The second: the victim must not tech hit or roll out.
- Sources: SuperCombo wiki, Charlie page, section 2; GameFAQs 12846 Nyu-bomber (lines 303-307), tested on the Dreamcast.
- What ends it in the original: the limit of two throws a combo (`catch_ck` refuses a victim with `catch_cnt >= 2`, `src/hit.c:340`; the count is kept while the victim stays in a combo state, `src/pl_main.c:405-414`), or the victim's tech hit or roll.
- Against PDS: a loop made only of throws is outside PDS (no `pl_pds_on_hit` for a throw), but the throw limit above ends it at two throws, and `c.LK`, `c.HP` are counted per use. The mod keeps the limit.
- Recommendation: **covered**: the game's own two-throw limit ends it (not PDS); the damage is large (two thirds of a life in training) but bounded.

### 21-I3 Joo Nash01 and Nash19: air dash + Anakaris gamma, Sonic Booms, Sonic Break, xN
- Loop: `(D+Anakaris gamma > HP > LP Sonic > D > ... > Sonic Break) xN`: eight Sonic Boom links ending in Sonic Break, repeated.
- Conditions: crouching Captain America (Joo's confirmed target). Joo calls it "basic combo".
- Sources: Joo sheet 004 loop table.
- What ends it in the original: not stated.
- Against PDS: Sonic Boom and Sonic Break are specials counted by their `pl_sp_type`; the HP is a normal. Eight links per cycle means the Sonic Boom reaches its 4th use inside the first cycle, so hit stun is cut at once and the loop does not survive a second cycle. The assist hits count under the assist's own rows.
- Recommendation: **covered**.

### 21-I4 Air throw loop: C.SK, C.FP, jump, air combo, air throw
- Loop: `Dash-in, C.SK > C.FP /\ JP > SK > SP > (slight pause) F+FP (air throw) \/ C.SK...`, repeated; repeating part: `C.SK > C.FP, jump JP > SK > SP, pause, F+FP air throw, land`.
- Conditions: a slight pause after `SP`, as if inserting `FK`; hold forward during the whole air combo; the corner keeps the sides from switching; ends if the opponent rolls or tech-hits the throw. The author usually plays it and says so.
- Sources: GameFAQs 9837 The Jack Of Clubs (lines 250-253 and 380-397), tested by the author.
- What ends it in the original: the opponent's roll or tech hit out of the throw.
- Against PDS: C.SK, C.FP, JP, SK and SP are one counted use each a pass; the air throw is not counted and `catch_hit_set` (`src/pl_dmg.c:2277`) does not call `combo_reset`. 3 free passes, then the hit stun is cut and the opponent can air tech; free by about the 7th pass. Not run.
- Recommendation: **covered**: PDS ends it. A test run would confirm that the throw does not clear the use count.

## Quirks

### 21-Q1 Air throw locks the camera on the opponent
- What happens: after Charlie's air throw the screen stays locked on the opponent, and OTG attacks keep the lock going (Joo, item 91).
- How: air throw, then OTG hits.
- Sources: Joo 07_System sheet 2, AK item 91.
- Versions in the sources: not stated.
- Cause: the throw sets the camera modes with `scr_excep_set( pl_w, 5, 5 )` (`jump_p_set`, `src/s_pl21.c:2067-2068`; the ground throws do the same at 2038 and 2053). The modes are cleared by `scr_excep_ck` (`src/scr.c:1319-1349`) only when both fighters are in the same state: while the thrower is in `PL_NORM` and the victim is in `PL_DAMAGE` (an OTG juggle), `routine_1` differs and it returns 0, so the camera mode stays until the combo ends. Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none needed.
- Recommendation: **keep**: a camera mode that a combo holds; it hurts nothing.

## Port-only

None documented.
