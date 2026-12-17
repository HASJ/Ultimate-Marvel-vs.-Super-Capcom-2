# B.B. Hood (1f)

[12 items kept, 15 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Dropped (15): Cool Hunting "60 hits" (a claim, no steps), the invincible crawl (a move property), Cruel Hunting hurting less when the target crouches and Cheer & Fire into Hunting against small characters (hit boxes), Beautiful Memory's "hard" DHC window (it needs the opponent in a hit reaction: `pl_sp_catch_ck`, `src/pl_act.c:942`, by design), 5MP/5HP/j.HP notes, "no invincible anti-air, 5% more damage", one missile on screen (`shot_flag`, `missile_ck`, `src/s_pl1f.c:229`), Smile & Missile set-up distances, the mine that repops a grounded opponent, the land mine animation, Joo's move-property flags, Hyper Apple For You "unblockable" (it is a grab: `apple_grab`, `src/s_pl1f.c:1632`; a command grab is unblockable by design), the victory walk-in HK (not a combo), the Gamma Crush note (Hulk's page), and the Hayato/Zangief/Hood freeze talk of SRK thread 4451 (it is the Venom/Hood glitch again).

## Glitches

### 1f-G1 Venom Web into Beautiful Memory (and the Venom/Hood family)
- What happens: Venom's Web hyper, then a DHC into Hood's Beautiful Memory: the opponent is held by two owners, glitches, freezes, goes invisible or stays at zero health. Many variants (Graveyard, Slow Death, Mega Man, Cable freeze, Storm zombie state).
- How: Venom QCF+PP, DHC to HCF+KK before the web's bites start. Details and variants are on Venom's page.
- Sources: FAQ (Will Moose 2001, "B.B.Hood and Venom Glitch"); SRK thread 4451 "B.B.Hood glitch" and thread 11113; GameFAQs 8306 Crowd-Pleasers; web-community (zachd glitch 11); wiki Tiers (banned by Romneto and Fight Kingdom).
- Versions in the sources: Dreamcast and arcade ("works on Dreamcast and Arcade", Dj_Clayface 2004).
- Cause: the Hood half is `memory_dash` (`src/s_pl1f.c:1247-1264`), which calls `pl_sp_catch_set` on a victim that Venom's web effect still owns; the victim has two owners. code-garnet.md covers it ("partly found"). Full chain on the Venom page `0e-venom.md`. Confidence: medium.
- In our build: yes, the code is the same (no `BUILD_DATE` block), shown in round 2 (the 0e-G1 run): Venom's Web over Ryu, DHC into B.B. Hood's Beautiful Memory; from tick 281 Ryu is free (r1 0, walking and jumping) while Hood's Memory goes on pinning and hitting him (200 to 189): the two-owner state. Not frozen, invisible or at zero life.
- The mod today: nothing.
- Fix idea: on Venom's page (end the web effect's claim when another fighter catches the victim). Hood needs no change.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md) and [0e-G1](0e-venom.md)): the Venom/Hood family stays; the zero-health states it leads to are closed on Venom's page (0e-G2, F2).

### 1f-G2 Hood and Hayato/Zangief team, "get people stuck above the screen"
- What happens: the same two-owner state as 1f-G1 with a different first super (Hayato's super, then Beautiful Memory or Hyper Apple For You). SRK thread 4451, posts #8, #9 (BB_Hood 2004).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md), 1f-G1 and [0e-G1](0e-venom.md)): the two-owner state with Hayato's or Zangief's super stays.

## Unblockables and guard breaks

### 1f-U1 Hunting, Memory and Apple flash that gives the opponent no time to block (Joo's 1/4 chance)
- What happens: Joo's DHC table says Hyper Apple For You's start (41236+KK) does not make the opponent block, and Cool Hunting (236+PP) has "a 1/4th chance of unblockable flash; THC (triple hyper combo) as well". "A defect/oddity."
- How: do the super while the opponent is not already in guard. For a DHC into Hunting or Memory the incoming hyper's start-up runs inside the flash.
- Sources: Joo data_dhctimes (via zachd); SRK thread 3 (System_1 2005, supers without block frames: "BB Hood qcb+KK").
- Versions in the sources: not stated.
- Cause: a fighter guards only from `N_GUARD`, which `pl_guard_req_ck` (`src/pl_act.c:965-980`) enters only while the other side has a work with the ATK flag (`em_atck_out_ck`, `src/pl_act.c:1083`). Apple's start animation `pl1f_catch_11` (`data/char_1f.c:2024`) has `atck` 0 on every frame, so the opponent never sees an attack coming. Memory's `pl1f_catch_03` and Hunting's `pl1f_super_08` carry ATK from frame 0, so the pre-guard exists but only for the 1 or 2 frames before the freeze: `hunting_init` -> `hunting_flash` (`src/s_pl1f.c:1483-1514`). Which side moves first alternates each frame (`pl_list_set`, `src/pl_team.c:432`), so the defender sees the flag on one parity and not the other (the "1/4" would be two such coin flips; not measured). During the flash the other side does not run (`player_move`, `src/pl_main.c:211`), and the flash end gives it 10 frames of hit stop (`hyper_ef_nml_move`, `src/hyper_ef.c:84-87`). See code-jasper.md "Unblockables from missing proximity guard". Confidence: medium for the mechanism, low for the 1/4 figure.
- In our build: yes for Hyper Apple For You, shown in round 2: used point blank on a Ryu holding back the whole time, Hood's start has no guard cue and he is caught and hit anyway (200 to 181; the grab itself cannot be blocked). Not for Cool Hunting (236+PP): guarded with chip only in rounds 1 and 2 against the same held back; the 1/4 chance cannot be given by input, and Memory was not run.
- The mod today: nothing. `guard_prot_ck` starts only after a guarded hit; the 8 frames of auto guard (`pl_entry_land_ck`) are given only on landing.
- Fix idea: system-wide, not Hood's: at the end of the flash give the defender a guard check (or a few frames of auto guard) when it holds back. Apple needs no change (it is a grab).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the system question "may a hyper hit a defender who was not yet guarding when the flash began?" is answered yes. Hood adds no case of its own except Apple, which is a grab anyway.

## Infinites and loops

### 1f-I1 Smile & Missile in the corner (Mike Z.)
- Loop: opponent in corner, j.Roundhouse, Fierce Smile & Missile (Joudan) with a back slide and charge between each; repeating part: Fierce Smile & Missile.
- Conditions: corner, in the air, no assist. Gets harder each repeat because the explosion's pop-up is low. A second guide: after launching the opponent in the corner, fire the Fierce High Missile and immediately charge back for the next one; "You have to be very quick on the charge"; easier on light characters such as Chun-Li.
- Sources: GameFAQs 8167 afroshouji, guide lines 663-669 and 815-818 (credit Mike Z. Combo Video #3); GameFAQs 8260 MHall (lines 692-698, not stated as tested).
- What ends it in the original: nothing; the player's execution.
- Against PDS: each missile is a use of the same special (`pl1f_sp_missile`, `pl_pds_on_hit`, `src/pl_pds.c:418-425`; a shot counts for its owner's special). Free uses 3, hit stun cut on uses 4 to 6, freed on 7; damage 100, 80, 64... The three strengths and the jump version are different `pl_sp_type`s (`missile`, `happy`, `missile_j`), so mixing them gives each its own count (at most about 3 x 6 uses before the opponent is free).
- Recommendation: **covered**: PDS ends it.

### 1f-I2 FAQ Infinite 1: j.Back/Down+HK, (Forward+HP)
- Loop: `j.Back/Down+HK \/,(Forward+HP)`; repeating part: the air HK and the ground HP.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001, B.B.Hood).
- What ends it in the original: nothing.
- Against PDS: both are normals counted per `atck_no`; the same normal repeats every cycle, so its 4th use cuts hit stun and the loop breaks by about the 7th cycle.
- Recommendation: **covered**.

### 1f-I3 FAQ Infinite 2: dj.LK, dj.MP, dj.LK, dj.MP, dj.MK
- Loop: `(/\, dj.LK, dj.MP, dj.LK, dj.MP, dj.MK \/)`; repeating part: the whole double-jump string.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing.
- Against PDS: three normals counted per row; they repeat each cycle, so hit stun is cut by the 4th cycle and the opponent is free by about the 7th. Reverse beat gives the air normals once per jump string; the loop needs a new jump each cycle.
- Recommendation: **covered**.

### 1f-I4 FAQ Infinite 3 (big characters, corner)
- Loop: `In corner, Dash, LK, MK, /\, sj.LP, sj.LK, sj.HK, \/, walk forward (LP, MP, Down+MK)`; repeating part: from the dash.
- Conditions: corner, "only works on big characters".
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing.
- Against PDS: six or more normals repeat each cycle; each is counted per row. Hit stun cut from the 4th cycle; free by about the 7th.
- Recommendation: **covered**.

### 1f-I5 Joo Bulleta07 (NJ, LK MK HK) xN
- Loop: `(NJ > LK MK HK) x N` on a corner Juggernaut (sheet 004); repeating part: normal jump and the three air normals.
- Conditions: corner, Juggernaut.
- Sources: Joo sheet 004.
- What ends it in the original: nothing stated.
- Against PDS: LK, MK and HK each repeat every cycle; same count as I3.
- Recommendation: **covered**.

### 1f-I6 Joo pattern 78: chain > immediate second jump (EX column Bulleta)
- Loop: chain, then an immediate second jump; "develops into an infinite". No notation.
- Conditions: not stated.
- Sources: Joo sheet 003, pattern 78.
- What ends it in the original: not stated.
- Against PDS: the chain's normals repeat per cycle, so they are counted; a loop that lands the opponent between repeats would not clear the count (`combo_reset` only when the combo ends).
- Recommendation: **covered** (cannot be checked more without a recipe).

### 1f-I7 Team infinites (Hood + Magneto; Hood + Hayato + Magneto)
- Loop: video names only (zachd.com), no notation. The performer is not stated; Magneto's and Hayato's loops are on their pages.
- Conditions: team.
- Sources: web-community.md (zachd list).
- What ends it in the original: not stated.
- Against PDS: Magneto's loops repeat his own moves, which PDS counts; Hood only supplies an assist. Judged on Magneto's page.
- Recommendation: **covered** (see `2c-magneto.md`).

### 1f-I8 Jumping jab loop on tall characters (unconfirmed)
- Loop: `Jumping Jab, Strong, pause, Jab, Short, Forward, land`, repeated; repeating part: the whole string.
- Conditions: the author "is unable to confirm this combo" and thought it might work only on tall characters such as Blackheart and Sentinel. A rumour.
- Sources: GameFAQs 8260 MHall (lines 700-704).
- What ends it in the original: not stated.
- Against PDS: j.Jab twice, j.Strong, j.Short and j.Forward once a pass: the 4th use of j.Jab comes in the 2nd pass; free by about the 4th pass. Reverse beat allows each normal once per string, so the second j.Jab only comes after the pause, as a new action.
- Recommendation: **covered**: PDS ends it; the claim is unconfirmed.

### 1f-I9 Double jump roundhouse loop on big characters (unconfirmed)
- Loop: launch, send the opponent downward with `j.RH`, connect a second `j.RH` while he falls, land, then jump into `Jab, Forward, Roundhouse` again and again.
- Conditions: "This only seems to work against 'big' characters" such as Juggernaut. Not confirmed.
- Sources: GameFAQs 8260 MHall (lines 706-714).
- What ends it in the original: not stated.
- Against PDS: j.RH is used twice a pass, so its 4th use comes in the 2nd pass; j.Jab, j.Forward once. About the 3rd or 4th pass ends it.
- Recommendation: **covered**: PDS ends it; the claim is unconfirmed.

## Quirks

### 1f-Q1 Iceman takes no chip damage from Hood's shots
- What happens: when Iceman blocks Smile & Missile, Happy & Missile, Cheer & Fire, Cool Hunting or Hyper Apple For You he loses no life. The guide lists it as a glitch and calls it ridiculous; it is not limited to "energy" attacks.
- How: Iceman blocks any of these.
- Sources: GameFAQs 7603 Kao Megura, lines 1694-1756.
- Versions in the sources: not stated.
- Cause: `guard_ef_set` returns at once for a defender of type `PL_ICEMAN` hit by anything with `HIT_SHOT` (`src/pl_dmg.c:1311`). Hood's missile, flame, hyper shots and dishes are all set with `HIT_ON | HIT_SHOT` (`src/shl1f_00.c:70,183`, `shl1f_01.c:75`, `shl1f_02.c:57`, `shl1f_03.c:233`). It is a rule written for Iceman, so it is meant. Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none needed; to remove, drop the line.
- Recommendation: **keep**: a deliberate Iceman rule (all shots), Iceman's page owns the choice.

## Port-only

None documented.
