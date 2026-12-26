# Cammy (24)

[11 items kept, 15 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Dropped (15): Killer Bee Assault invincibility (the victim is held, `dm_flag` 0 in `PL_CAUGHT`), the "KBA after an OTG combo misses unless a Cannon Drill comes first" trick (the opponent has landed: `pl_sp_catch_ck`, `src/pl_act.c`, refuses a victim in `STANCE_DOWN` whom no partner of hers floored; by design), the unreliable extra two LP hits of the 13-hit combo and the OTG after a Spin Drive Smasher into the corner (timing and spacing), Spin Drive Smasher popping thin opponents away (hit boxes), the hard ground Cannon Drill into KBA cancel (no cause given), Reverse Shaft Breaker putting the opponent in the corner (a throw property), the Cannon Spike and Cannon Revenge frame notes, the wiki's Hooligan input disagreement and throw notes, Joo's Cannon Spike OTG window, KBA second use in the air, Cammy alpha bounce, drain table, unavoidable knockdown and presence-box notes, KBA as a search move, the SRK claim that KBA from behind the opponent is unblockable (it is not: `guard_ck`, `src/pl_dmg.c:610-636`, has no side test, and System_1 himself doubts it in thread 8476), and the pointers for Juggernaut, Storm, Hulk and Rogue.

## Glitches

### 24-G1 Killer Bee Assault keeps diving at an off-screen target (the Cammy half of the Gambit glitch)
- What happens: when the other player has sent Gambit off the screen with the Gambit glitch (A2 snapback, then Cajun Strike at the left wall), Cammy's Killer Bee Assault "bounces up and down searching for Gambit until time ends" (arcade only, the sources say).
- How: Gambit glitch first (Gambit's page, code-flint.md "Gambit glitch"); Cammy's super against the off-screen Gambit.
- Sources: FAQ (Will Moose 2001, Gambit Glitch, lines 720-728); GameFAQs 22878 Heat Clarense notes; warganic oocities page "glitch 8"; web-official, web-community.
- Versions in the sources: arcade only (the Dreamcast is not stated to have it).
- Cause: `killerbee_wall` (`src/s_pl24.c:2305-2318`) ends the super only when Cammy's own `combo_cnt` is 0 (`killerbee_fall`); otherwise `killerbee_dir_ck` (`:2324-2358`) points the next dive at the target's position, wherever it is, and `killerbee_dive` (`:2237`) turns on the screen edges (`killerbee_ceil_ck`, `_floor_ck`, `_left_ck`, `_right_ck`). `combo_cnt` is cleared only when the victim reaches a neutral state (`combo_reset`, `src/combo.c:110-139`), which a victim stuck off the screen never does. There is no dive counter. The file has no `BUILD_DATE` block, so nothing in the source explains "arcade only". Confidence: medium for the mechanism, low for when it happens (it needs `combo_cnt` above 0, so Cammy must have hit him earlier in the same combo).
- In our build: the setup is gone (F4, 28-G1). Before, the setup yes, the loop not shown, round 1: P2 Gambit (A2 snapback, charged Cajun Strike to the left wall) flies off the top of the screen and stays gone; Cammy's Killer Bee Assault dives up toward him (y about 1000) and comes back down, ending after one cycle (`killerbee_fall`) because her `combo_cnt` is 0, which this setup could not raise; the loop needs `combo_cnt` above 0. The exit test is the same in every build.
- The mod today: Gambit comes off the wall and lands after an A2 snapback too (F4, [28-G1](28-gambit.md)). The super's own exit test is unchanged.
- Fix idea: end the super after a fixed number of dives without a hit (a counter in `PL24_LOCAL_W`, tested in `killerbee_wall`), or when the target is outside the screen's x range. Touches `src/s_pl24.c` only.
- Recommendation: **decide**: it only happens after the Gambit glitch, which is fixed (F4); the dive counter would be a cheap second guard.

## Unblockables and guard breaks

None documented. (The wiki: "Nothing unblockable".)

## Infinites and loops

### 24-I1 Corner semi-infinite: chain, super jump, Cannon Drill, Killer Bee Assault, dash in
- Loop: `C.L.kick, C.M.kick, C.F.Punch /\ SJ L.punch, SJ L.kick, SJ M.punch xx Cannon Drill xx Killer Bee Assault, Dash in, ...` repeated "until you screw up". A second guide: `launcher, SJ, LP, LK, MP, MK, HK Cannon Drill, Killer Bee Assault, dash-in, C.LK, C.HP, SJ, repeat`; the author "connected KBA 3 times in a row" once and estimates six may be possible.
- Conditions: corner only and the opponent must stay there; elsewhere twice in a row. Corner positioning helps in the second guide.
- Sources: GameFAQs 22878 Heat Clarense, lines 600-608; GameFAQs 8517 ABrea (lines 949-960, tested once by the author).
- What ends it in the original: the player's mistake; one gauge level per Killer Bee Assault.
- Against PDS: the hyper is not counted (`src/pl_pds.c:383`) but the three ground normals, three air normals and the Cannon Drill are, each cycle. Hit stun is cut from the 4th cycle and the opponent is free by about the 7th; the gauge bounds it earlier.
- Recommendation: **covered**.

### 24-I2 "One corner infinite" (unnamed)
- Loop: "Cammy has one corner infinite" and the author does not know it.
- Conditions: corner. Round 5 (6 attempts) did not reproduce it: ground light loops give 2 to 4 hits, and the guide's semi-infinite (c.LK, c.MK, c.HP launch, super jump, j.LP, j.LK, j.MP, Cannon Drill, Killer Bee Assault, dash in, again) lands one pass (200 to 116, 5 hits) but does not chain in this build's timing: the launcher is `2+HP`, the super jump cancel comes only 11 to 13 ticks after it, and P2 air-recovers before the Cannon Drill.
- Sources: GameFAQs 22878 Heat Clarense, lines 610-612.
- What ends it in the original: not stated.
- Against PDS: unknown loop; cannot be judged.
- Recommendation: **decide**: ask the user if a recipe exists.

### 24-I3 Killer Bee Assault repeat on an OTG (opponent does not roll)
- Loop: Killer Bee Assault (QCF+KK ground in the guide's notation), the opponent is slammed and does not roll, run up and OTG, then again. The 23-hit combo of GameFAQs 7669 Johmeriquai: "you can only link this combo twice, after the second Killer Bee Assault she cannot do another OTG combo".
- Conditions: the opponent does not roll.
- Sources: GameFAQs 22878 Heat Clarense, lines 503-509; GameFAQs 7669 Johmeriquai, lines 178-193 and 216-220.
- What ends it in the original: the roll, the two-OTG limit, the gauge.
- Against PDS: hypers are outside PDS, but each cycle needs the OTG normals and a launcher, which are counted; one OTG per combo is a system rule; one gauge level a cycle.
- Recommendation: **covered**.

### 24-I4 Aerial rave repeat (combo o2) and "the Cammy combo, OTG and repeat"
- Loop: `j.Jab > j.Fierce \/ d.s.Jab > s.Strong > c.Fierce /\ sj.Jab > sj.Strong XX Roundhouse Cannon Drill XX Killer Bee Assault`, then `(otg) d.c.Short > c.Fierce` to jump up and repeat; Heat Clarense: "she can OTG you and actually REPEAT it! ... ROLL AWAY!".
- Conditions: the opponent does not roll.
- Sources: GameFAQs 8167 afroshouji, lines 972-976 and 1020-1024; GameFAQs 22636 Heat Clarense, lines 921-931.
- What ends it in the original: the roll, the gauge.
- Against PDS: as I1.
- Recommendation: **covered**.

### 24-I5 FAQ Infinite 1: (Down+LP, Down+MP, Back+HK, /\ Cannon Drill)
- Loop: as written; what repeats is not stated. The GameFAQs Infinite FAQ summary lists Infinite 1 and 2 for Cammy (not opened).
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001, Cammy, lines 275-280).
- What ends it in the original: nothing stated.
- Against PDS: three normals and a special repeating: free by about the 7th cycle.
- Recommendation: **covered**.

### 24-I6 Suki-cancelled c.HK
- Loop: Cammy's c.HK (also Iron Man's s.HP, Magneto's s.HK, Jin's and Dhalsim's c.HK) "can be repeatedly Suki Cancelled allowing for infinite repetition"; many Meikyousisui videos use it.
- Conditions: needs the opponent held (stun lock); not stated.
- Sources: SRK thread 14348 (System_1, 2005-11, #2 and #4), not confirmed by others.
- What ends it in the original: nothing.
- Against PDS: the same normal repeated is counted once per use (`pl_pds_move_start` raises the action count each new move, `src/pl_pds.c:337-354`); the grounded hit stun is cut from the 4th use and ends at once from the 7th. Reverse beat gives the c.HK once a string, but a suki cancel starts a new action.
- Recommendation: **covered**.

### 24-I7 Spin Drive Smasher 23-hit combo OTG limit
- Loop: `Jump in LP, LP, (land) LP, LP, Spin Drive Smasher, dash in, (OTG) D+LK, D+HP, ... Cannon Drill (HK), Killer Bee Assault`, then start again.
- Conditions: the opponent on the ground; not in the corner after the Smasher.
- Sources: GameFAQs 7669 Johmeriquai, lines 178-193 and 221-223.
- What ends it in the original: two links at most, tech roll.
- Against PDS: counted normals and a Cannon Drill; one OTG per combo.
- Recommendation: **covered**.

## Quirks

### 24-Q1 Killer Bee Assault's last hit fails once the victim is not in a hit state
- What happens: "sometimes the super will connect with 3 or 4 hits, then the last hit will simply never hit"; Cammy ends in the miss animation and is punished. "Forgetting about this can cost you a character."
- How: Killer Bee Assault on a victim who is not in a juggle; or a victim that lands or recovers between dives.
- Sources: SuperCombo wiki, Cammy page; GameFAQs 7669 Johmeriquai (the Cannon Drill trick).
- Versions in the sources: not stated.
- Cause: every dive's hit has to pass `pl_sp_catch_ck` (`killerbee_hit_ck`, `src/s_pl24.c`; `src/pl_act.c`), which refuses a victim that is guarding, in `STANCE_DOWN` unless a partner of hers put him there (F37), not in `PL_DAMAGE`, or already caught; beside a partner's hyper combo the first four dives also go on when he lies. One failed hit sends her to `killerbee_fall`, then `killerbee_miss` with a long recovery. The fifth dive is the throw row `pl24_at_killerbee_last` (`killerbee_atck_set`) and asks only `pl_sp_catch_ck`. Confidence: high.
- In our build: yes.
- The mod today: nothing here; hyper hits are never counted by PDS, so PDS does not make the victim recover earlier. Manual air tech at PDS steps 3 and 5 can let a victim leave the juggle between dives, but only for moves that PDS counted earlier in the combo.
- Fix idea: none.
- Recommendation: **keep**: a design property of a hit-then-grab super.

### 24-Q2 Killer Bee Assault locks the camera on Cammy
- What happens: "screen locked to Cammy, a loose lock sustainable by many actions" (Joo).
- How: Killer Bee Assault.
- Sources: Joo 07_System sheet 2, AK item 95.
- Versions in the sources: not stated.
- Cause: the move sets camera modes 1/3 or 1/4, then 1/1 and 1/8 (`src/s_pl24.c:2148-2149,2191,2214`); `scr_excep_ck` (`src/scr.c:1319`) clears them only when the victim side is in `PL_DAMAGE`, or both sides are in the same state. The same mechanism as Charlie's air throw (21-Q1). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**.

## Port-only

- Killer Bee Assault lacks its invulnerability in the 2009 Xbox 360 release (SRK thread 75488, XBLA bug list, 2009).
