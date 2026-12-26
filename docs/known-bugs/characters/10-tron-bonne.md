# Tron Bonne (10)

[7 items kept (1 glitch, 0 unblockables, 5 infinites and loops, 1 quirk), 17 dropped as ordinary move properties, assist data, advice with no mechanism, Joo table cells, or pointers to other characters' pages. Sources: see ../sources.md]

## Glitches

### 10-G1 Lunch Rush: Servbots run past without hitting; only the first of two opponents is hit
- What happens: in the arcade version the Servbots of Lunch Rush "sometimes run past without hitting" the opponent; the poster says the PS2 version fixed it but then cannot hit two people at once. The wiki: a Lunch Rush against two opponents hits both with the gun and sends them flying, but the rush damages only the first character the Kobuns hit.
- How: not given (one SRK post and one wiki line).
- Sources: SRK 7623 "Glitch?" (New_Era_Outlaw, 2004-09-26); wiki Tron_Bonne (Lunch Rush entry).
- Versions in the sources: arcade (SRK); PS2 differs. No `BUILD_DATE` block in Tron's files (`src/s_pl10.c`, `src/shl10_03.c`, `src/pls10_*.c`, `data/*10*.c`).
- Cause: not found. The Servbots are 40 effects (`shl10_03_set`, `src/shl10_03.c:25-43`, table `shl10_03_atck_tbl` at `:18-24`), each with its own hit box registered by `hit_work_set` (`:128`, `:152`) while it runs; each hit row (`data/hit_dt10.c` rows 33 to 36 and 3e) is a hyper hit of 1 damage. Whether a Servbot misses depends on the target's position and hit state when it passes, and on the 10-frame hit-stop rules; nothing in the file selects "the first character only". Confidence: not found.
- In our build: not as reported, shown in round 2: Ryu and his A1 assist Strider both in front of Tron when the flash ends; the Lunch Rush gun launches both and the Servbots then hit the point fighter (the counter reaches 35 to 37 hits, 200 to 157) while Strider is thrown clear, so whether they would have hit him is not shown. The "run past without hitting" did not show with one or two targets. No `BUILD_DATE` block in Tron's files.
- The mod today: nothing known.
- Fix idea: none until a run shows a miss.
- Recommendation: **decide**: one report from an arcade-only claim. Needs a test run (Lunch Rush against a jumping or recovering dummy) before the user decides.

## Unblockables and guard breaks

None documented. (Joo's "Lunch Rush = unavoidable" is a knockdown table row, not an unblockable.)

## Infinites and loops

### 10-I1 Shiki Dan / Kobun Launcher infinite
- Loop: `Jab Shiki Dan, Jab Kobun Launcher XX Jab Shiki Dan, Jab Kobun Launcher XX Jab Shiki Dan, ...` (qcf + LP, f,d,df + LP XX qcf + LP, f,d,df + LP XX ...); repeating part: Jab Shiki Dan, Jab Kobun Launcher. Shiki Dan is the Beacon Bomb (`pl10_sp_beacon`, row `0x3f`, `src/s_pl10.c`: Tron and the claw that catches); the Kobun Launcher is `pl10_sp_kobun` (row `0x31`, 15 damage).
- A second notation: `Beacon Bomb (D, Dt, T+LP), Kobun Launch (T, D, Dt+LP), Beacon Bomb, Kobun Launch, etc.` ("Tron's infinite is actually quite easy!").
- Conditions: easier in the corner, but can carry the opponent anywhere; Tron stands about a character's distance away. The second guide says the target must be "kinda big (not too big though)" and must be hit by the first hit.
- Sources: GameFAQs 8167 (afroshouji, lines 7260-7264 and 7339-7347, Mike Z. Combo Video #6); GameFAQs 9406 Artemis (lines 576-584, not stated as tested).
- What ends it in the original: nothing is stated.
- Against PDS: both moves are specials, each counted once per use and by special type (`pl_pds_on_hit`, `src/pl_pds.c:362-457`, kind 2). Each repeat deals 80% of the use before. After 3 free uses of the Kobun Launcher its hit stun is cut to 3/4, 1/2, 1/4, then ends at once, so the opponent is out of hit stun before the claw can catch him (`catch_hit_ck` needs `PL_DAMAGE`, `src/s_pl10.c:2650-2662`); the claw's hold itself keeps what it does, but it cannot start. The loop ends by about the 7th pass. The 22nd use deals 1% and frees.
- Recommendation: **covered**: PDS. A run on the corner loop would confirm that the claw's hold does not carry the combo.

### 10-I2 Joo's Tron08: Servbot Launcher loop on a corner Captain Commando
- Loop: `(H Servbot Launcher > HK > command shot) x N`, corner, opponent Captain Commando (Joo combo numbers 7, 166, 217; "can loop but cannot be generated"). Repeating part: the three moves.
- Conditions: corner; Captain Commando only.
- Sources: Joo (joo-skill-combo.md line 375, summary line 524).
- What ends it in the original: Joo says it cannot be set up in play ("can loop but cannot be generated").
- Against PDS: the Kobun Launcher and the command shot (the Beacon) are counted as in 10-I1; HK too. Ends by about the 7th pass.
- Recommendation: **covered**: PDS.

### 10-I3 "Tron's Flying Screen infinite" (video title only) and the "2 infinites" count
- Loop: none given. web-community.md lists a video named "Dc1: Tron's Flying Screen infinite"; a search summary of a GameFAQs infinite list counts 2 for Tron Bonne.
- Conditions: not given. Round 5 (6 attempts) did not reproduce it: the Beacon Bomb and Kobun Launcher loop (10-I1, in both orders and timed by events), 10-I4's air throw, 10-I2's corner Servbot Launcher loop on Captain Commando and 10-I5's corner loop with Psylocke's assist give a combo count of 1 or 2, the Bomb's claw holding P2 about 180 ticks; `g.scr_excep` stays 0/0 (the fight camera) in every run, even with P2 pinned in the air, so no Flying Screen camera appeared.
- Sources: web-community.md (video list, line 225; count, line 315).
- What ends it in the original: not given.
- Against PDS: unknown, the loop is not known. One of the two counted is probably 10-I1.
- Recommendation: **decide**: nothing to check without the video's content. Drop unless the user can name the video.

### 10-I4 Air throw semi-infinite (J.LK, J.HK, S.LP, C.HP, SJ, JP, LK, MP, Air Throw)
- Loop: `J.Lk, J.Hk, S.Lp, C.Hp, Sj, Jp, Lk, Mp, Air Throw (you land first), C.Hp, Sj`, repeated; repeating part: `C.HP, SJ, JP, LK, MP, Air Throw`.
- Conditions: the opponent must be hit by the first hit; "you will land first", and the hit count may change "depending on how fast they fall". The author calls it a semi-infinite.
- Sources: GameFAQs 9406 Artemis (lines 585-592), the author's own list, not stated as tested.
- What ends it in the original: nothing stated; the opponent's air tech out of the throw.
- Against PDS: C.HP, JP, LK and MP are one counted use each a pass; the air throw is not counted (`catch_hit_set` does not call `pl_pds_on_hit`). The count clears only when the combo ends (`combo_reset`, `src/combo.c:113`). 3 free passes, then a property goes at each use (C.HP, a launcher, loses its launch first), the hit stun is cut, and by about the 7th pass the opponent is free. Not run.
- Recommendation: **covered**: PDS ends it.

### 10-I5 "Medium Infinite" with Psylocke's anti-air assist (corner)
- Loop: `C.WK, S.MP, Psylocke AAA, C.FP, launcher, super jump, LP, LK, LP, LK, F+HP (throw), land, C.FP, SJ straight up, LP, LK, LP, LK, throw, QCF+P`; the guide's title: "Medium Infinite- [opponent in corner] (Have Psylocke's anti air)". Repeating part: `C.FP, SJ, LP, LK, LP, LK, throw, land` (the author gives no marker).
- Conditions: corner; Psylocke as the assist.
- Sources: GameFAQs 8529 Darkgohan45 (lines 215-219), not stated as tested.
- What ends it in the original: nothing stated; the notation ends in a super.
- Against PDS: LP and LK are used twice a pass, so their 4th use comes in the 2nd pass; the throw is not counted. The loop ends by about the 3rd or 4th pass.
- Recommendation: **covered**: PDS ends it.

## Quirks

### 10-Q1 Lunch Rush always comes out in a team hyper, but needs the gun to hit alone or after a DHC
- What happens: the wiki says both "the rush comes out even if the gun misses" and "if the gun misses, the Kobuns do not come out and the recovery is horrible; it can only be DHC'd within a very small window". Both are true: the first is the Hyper Lunch Rush of the triple team.
- How: Lunch Rush (D, DF, F + 2P) on point or by DHC: the Kobuns come out only if the gun hit. In a team hyper combo (`team_type` 4 or 5) they always come out.
- Sources: wiki Tron_Bonne ("Lunch Rush", "Hyper Lunch Rush" entries, the page contradicts itself).
- Versions in the sources: not stated.
- Cause: `lunch_hit_wait` (`src/s_pl10.c`): `if( catch_hit_ck( pl_w ) || pl_w->team_type == 4 || pl_w->team_type == 5 ) routine_2 ++` (the Servbots are fired in `lunch_shot`), `else if( pl_w->cg_type != 1 ) routine_2 += 2` (skips them). `catch_hit_ck` (same file) needs `PL_DAMAGE`, no guard, the opponent on point, alive, and not down unless a partner of hers put him there (F37). `team_type` 5 is set on the partners of a team hyper (`src/pl_team.c:451`). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: by design, and the contradiction in the wiki is only about the two modes.

## Port-only

None documented.
