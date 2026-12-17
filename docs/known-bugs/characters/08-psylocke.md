# Psylocke (08)

[15 items kept, 17 dropped as ordinary move properties, tables or false claims. Sources: see ../sources.md]

Her code is `src/s_pl08.c`, with the Psy-Blast in `src/shl08_00.c` and the Kocho-Gakure blades in `src/shl08_01.c`. The file has no `BUILD_DATE` block, so the arcade and Dreamcast builds are the same for everything below. The mod has no balance file for her.

## Glitches

### 08-G1 Her flip kicks (4HK, 6HK) count as grounded in mid-air
- What happens: Psylocke's 6HK (the hop) and 4HK (the back flip, "Vanity Flip") carry her high off the floor while the game still treats her as standing. Consequences the sources give: a Variable Combination (PA+PB) can be done in the air, "she'll do her HC in mid-air" (the other characters attack from the ground); 6HK "is not an overhead" and "she is considered grounded for the whole animation" (wiki); 4HK can be cancelled into specials on its startup. By the code she also cannot be thrown while she is high.
- How: GameFAQs 7603: do the back-step kick (`b + HK`) or the forward hop (`f + HK`), then the Variable Combination (PA+PB, two punches) while she is in the air, with Psylocke as Beta or Gamma. Joo: after 6HK she is "the only character who can VC in the air without a special action".
- Sources: GameFAQs 7603 (Kao Megura, credited to Chris MacDonald); Joo system sheet F item 13; SuperCombo wiki (Psylocke: 6HK and 4HK, "considered grounded for the whole animation").
- Versions in the sources: not stated.
- Cause: `src/s_pl08.c:520-544` (`stand_kick`, case 2): the 4HK and 6HK set `pos.y`, `spd.y` and `acc.y` by hand and never `pl_stance = STANCE_AIR`; `stand_kick_move` (`s_pl08.c:776-859`) keeps `pl_stance` as it was. `pl_v_combi_ck` refuses the call only on `pl_stance == STANCE_AIR` (`src/pl_com.c:988`), so the VC is accepted high up. A throw needs the target to be in the thrower's stance class: `catch_stance_ck` (`src/hit.c:321-333`) asks an air thrower for an air target and a ground thrower for `em->pos.y < em->ground_y + 15`, so a standing-class fighter high up is out of reach of both. Confidence: high for the stance and the VC, medium for the throw.
- In our build: yes, shown in round 1: Psylocke's 6HK hop (about 75 units up) into the Variable Combination (A1+A2): the hyper flash comes out with her in mid-air (y 72.9).
- The mod today: the mod's reverse beat treats her 4HK and 6HK as ground command normals (`rbeat_cmd_nmls`, `src/pl_com.c:722-723`); nothing else touches the stance.
- Fix idea: set `STANCE_AIR` for the part of the flip that is off the ground (and back to `STANCE_STAND` at the landing, `s_pl08.c:810-829`), or add `pos.y > ground_y` to the test in `pl_v_combi_ck`. The first changes the throw, guard and overhead rules for these two moves too.
- Recommendation: **decide**: the air VC is a known Psylocke tool and the unthrowable flip is a real hole; the user chooses whether the flip should become a true air state.

### 08-G2 War Machine stuck "flashing in the corner" after a Psy-Blast in the air
- What happens: air to air, Psylocke throws a Psy-Blast and War Machine "sticks up in the corner flashing like Psy does after her projectile, in the blocking position. 4 seconds later he drops".
- How: one report, no steps.
- Sources: SRK thread 17054 "Psylocke/Weapon X, air to air" (ParryPerson 2006-06-12).
- Versions in the sources: not stated.
- Cause: not found. The blast's hit is an ordinary shot hit (`shl08_00_fly`, `src/shl08_00.c:133-160`); War Machine's own flight state is not read here. Confidence: not found.
- In our build: the hang exists once P2's hit stop is forced (round 5, `seton:guard:1:p2.hit_stop:200:1`, written once a tick after his first guard): War Machine, super-jumped into the corner holding back, air-guards the Psy-Blast (act 19) and hangs there motionless for 224 ticks (3.7 s; the report says 4 seconds), then drops; the pose does not flash. No natural route in 7 attempts: the air guard ends when he lands (8 to 48 ticks of air guard, then the ground; Psylocke's blast and her blast assists, the CPU as P2, the wall hover, all three blast strengths); `guard_timer` held every tick keeps the pose 59 ticks, no gravity alone floats him after the guard, all three held keep it to the end (`act_air_guard_hold`, `src/pl_main.c`), and a forced `armor_flag` changes nothing. What natural state would set a hit stop that long on a guarding fighter was not found.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: one report of a stuck War Machine; needs a run (War Machine flying, Psylocke air blast). Belongs on War Machine's page if it exists.

## Unblockables and guard breaks

### 08-U1 Her anti-air assist can be made unblockable by a super flash
- What happens: call the Psylocke assist, then start a super that freezes the screen (Sonson's Giant Gorilla, B.B. Hood, Dhalsim, Dan) just before she lands; the assist hits a defender who cannot start to block. Psylocke and Cammy are named as the easiest because they hit fast; Storm and Anakaris are too slow.
- How: SRK, System_1 2005-06-06: call Psylocke AAA, and just before she lands, before the assist starts hitting, `qcb + PP` for Sonson. The defender must not already be in guard.
- Sources: SRK thread (srk-2, System_1 2005-06-06 and 2005-06-19); srk-3 (a tested copy in training, Psylocke AAA then Dhalsim `qcf + KK`).
- Versions in the sources: Dreamcast-era forum (2005).
- Cause: the key move is the super flash, not Psylocke. During a flash the other side does not run and the defender gets 10 frames of hit stop when it ends: `player_move` (`src/pl_main.c:211-216`), `hyper_ef_nml_move` (`src/hyper_ef.c:84-87`). A fighter cannot enter guard in that time. See `code-jasper.md`, section "Unblockables from missing proximity guard, and unblockable DHCs" (confidence high for the mechanism). Psylocke's assist matters only because it reaches the defender inside that window.
- In our build: yes, shown in round 2: Sonson calls the Psylocke assist (Psy-Blade, alpha) at a P2 holding back and starts the Giant Gorilla (214+PP) just before she hits; when the flash ends the Psy-Blade lands, P2 is knocked down (r1 3) and never starts a guard. The same assist alone, or with the flash 4 ticks later, is guarded (chip only).
- The mod today: the 8 frames of auto guard (`pl_entry_land_ck`) are only for incoming fighters and getting up; guard protection (`guard_prot_ck`) starts only after a guarded hit. Neither helps here.
- Fix idea: the system fix of `code-jasper.md` (give the defender auto guard when the flash ends, or no hit stop block on guard); it affects every flash.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): a system unblockable that stays; here only as the assist that uses it best.

## Infinites and loops

### 08-I1 FAQ infinite 1: super jump chain from crouching normals
- Loop: `Down+LK, Down+MK, Down+HP(/\, sj.LP, sj.HP, sj.LP, sj.LK, sj.MP, sj.HP, sj.LP, sj.MP, sj.HP, sj.LP, sj.MP \/, Down+HP)`; repeating part: from the super jump to the landing and the next `Down+HP`.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing stated.
- Against PDS: every normal in the bracket repeats each time round (sj.LP three times, sj.HP twice, sj.MP twice a pass). The 4th use of one of them cuts its hit stun, so the second or third pass ends it. Reverse beat also allows each normal once per string, so the pass needs the jump to start a new string.
- Recommendation: **covered**.

### 08-I2 FAQ infinite 2: jump chain with re-jump
- Loop: `(j.LP, j.MP, j.Up+HK, \/, re-jump)`; repeating part: the whole bracket.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001); the ender is the same as Joo's Psylocke01.
- What ends it in the original: nothing stated.
- Against PDS: j.LP, j.MP and j.8HK each get a use per pass; j.8HK (the bouncing kick) loses its bounce first, then the loop loses hit stun. About the 7th pass at most.
- Recommendation: **covered**.

### 08-I3 Joo's "Psylocke01": NJ, LP MP HP, up-HK, xN
- Loop: `｛ＮＪ＞小Ｐ中Ｐ大Ｐ↑大Ｋ(１ＨＩＴ)｝＊Ｎ`; repeating part: neutral jump, LP, MP, HP, up-HK (1 hit).
- Conditions: heavy characters; pattern 40 ("not much point if you have an air dash").
- Sources: Joo's loop table.
- What ends it in the original: nothing stated.
- Against PDS: as 08-I2. Covered.
- Recommendation: **covered**.

### 08-I4 Joo's dizzy example: J.HP HP > (J.LP LP MP HK HP) x9
- Loop: Joo dummy sheet 5; 51 hits, dizzy at 51. Repeating part: J.LP LP MP HK HP.
- Conditions: not stated.
- Sources: Joo system dummy sheets 5 and 6.
- What ends it in the original: the dizzy (about 49 to 55 hits).
- Against PDS: five moves, each repeated, so the 4th pass cuts hit stun and the 7th frees the opponent; the 9-pass example does not reach the end of the original loop under PDS. The mod also refills stun at the end of a combo, so a dizzy needs fewer repeats of hits in one combo.
- Recommendation: **covered**.

### 08-I5 Psylocke vs standing Sentinel: jump-in loops
- Loop: SRK 947 (System_1 2003-03-12 and Naslectronical 2003-03-13, confirmed by a second poster 2003-03-16): corner, "jump in hp, hk, lk, lk over and over"; and anywhere: "jump in hp, hk, land, [j.lk, j.lk, j.hp, j.hk] repeat brackets". Also SRK (Crono_Mashitoka 2003-03-12): `j.lk, j.mk, j.fp, j.fk ~ repeat` on Sentinel (Storm, Psylocke, Magneto, Strider).
- Conditions: standing Sentinel (the 947 thread: "not against a standing Sentinel" for the `up+HK` bounce).
- Sources: SRK threads 947 and the 2003 Sentinel thread.
- What ends it in the original: nothing stated.
- Against PDS: j.LK, j.HP and j.HK repeat inside each pass; the loop loses hit stun by the 4th pass of a given move and frees the opponent by the 7th.
- Recommendation: **covered**.

### 08-I6 Psylocke vs Juggernaut: `lp, d hp, lp, p.shot, lp, lp, p.shot, lp`
- Loop: System_1 2003-03-12 (thread 947), repeat the string; works "only on Juggernaut".
- Conditions: Juggernaut only.
- Sources: SRK thread 947.
- What ends it in the original: nothing stated.
- Against PDS: LP is used 4 times a pass, so the 4th LP of the first pass already cuts hit stun. Psy-Blast counts as one move (`pl_pds_on_hit`, `src/pl_pds.c:362`) and also repeats. Ends within the first two or three passes.
- Recommendation: **covered**.

### 08-I7 "The infamous air combo", ducking kick, repeat
- Loop: GameFAQs 7750 (Mysterious M, "Don'ts" list): "Get trapped in the infamous air combo, land, ducking kick, air combo deal. Dash backwards to break the chain, or roll."
- Conditions: described from the defender's side; no steps. A video list at zachd.com has "Psylocke 4" (one "sent only") and one Sentinel-only entry with no notation.
- Sources: GameFAQs 7750; zachd.com infinite list.
- What ends it in the original: the defender's back dash or roll.
- Against PDS: the loop is made of the same normals, so PDS limits it as above. The air combo needs a launcher between passes (ducking kick), which is a move PDS also counts.
- Recommendation: **covered**.

Other characters' loops start from her assist (Magneto, Cyclops, War Machine, Iron Man, Chun-Li, Sakura, Shuma-Gorath) and are on their pages. Her assist is on the banned list in several tournaments; that is a rule, not a bug.

## Quirks

### 08-Q1 More than one Psy-Blast on the screen
- What happens: she can fire the next Psy-Blast the instant the attack box of the first is gone, while its end animation still plays; with an LP-type hit on the floor first, two can be on screen.
- How: Joo system sheet F item 13 and sheet 6; skill sheet 028 ("several on screen").
- Sources: Joo's Unabridged MvC2 Data.
- Versions in the sources: not stated.
- Cause: `shl08_00_set` sets `lw->shot_flag = 1` (`src/shl08_00.c:21`) and `blast_ck` refuses a new blast while it is set (`src/s_pl08.c:177`), but `shl08_00_end_init` clears it at the start of the end animation (`shl08_00.c:206`) and `shl08_00_free` clears it again (`shl08_00.c:226`) even if a newer blast is flying. Confidence: high.
- In our build: yes.
- The mod today: nothing. PDS counts each blast as one use of the same move.
- Fix idea: clear `shot_flag` only in `shl08_00_free` and only when no newer blast of hers exists; it would slow her zoning.
- Recommendation: **keep**: a documented technique; PDS limits any loop made from it.

### 08-Q2 Kocho-Gakure in a super jump puts her back in a normal jump
- What happens: the hyper "Butterfly Hide" in a super jump ends with her in a normal jump, so she can call an assist or block again.
- How: wiki ("If performing this move during a super jump, you'll be put into a normal jump state and can call an assist").
- Sources: SuperCombo wiki (Psylocke; System page list of moves that return to a normal jump).
- Versions in the sources: not stated.
- Cause: `butterfly_end` (`src/s_pl08.c:1673-1680`) clears `sjump_flag` and `sjump_cnt`, adds one to `jump_com_cnt`, and calls `pl_jump_ret`. Confidence: high.
- In our build: yes.
- The mod today: the mod removed the limit of one air guard per normal jump (`jump_guard_ck`), so the guard half is moot; the assist half stays.
- Fix idea: none needed.
- Recommendation: **keep**: it costs a super bar.

### 08-Q3 Vanity Flip counts as an aerial rave
- What happens: Vanity Flip (`b + HK`) after a ground chain, or after a jump LP, counts as an aerial rave "for some reason".
- How: GameFAQs 7603; chains such as LP, LK, MP, MK, then `b + HK`.
- Sources: GameFAQs 7603 (Kao Megura).
- Versions in the sources: not stated (Japanese Dreamcast).
- Cause: probably the same flag as 08-G1: the flip is a ground normal in the air, and the original chain tables give 4HK its own entry (`hp_tbl[3]`, `s_pl08.c:62`). Not traced. Confidence: low.
- In our build: unknown.
- The mod today: reverse beat makes 4HK usable once per string.
- Fix idea: with 08-G1.
- Recommendation: **keep**: nothing wrong shown.

### 08-Q4 The Psy-Blast passes projectile-destroying attacks
- What happens: it goes through attacks that normally destroy projectiles, for example Anakaris's Pharaoh Cobra Blow.
- How: fire the blast into the Cobra Blow.
- Sources: GameFAQs 7603; Joo's projectile clash sheet lists "VS サイブラ" with no result.
- Versions in the sources: not stated.
- Cause: not found. The blast carries `HIT_ON | HIT_SHOT` (`src/shl08_00.c:48-49`); how a shot is cancelled by an attack is not in the files read. Confidence: not found.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a property of one pair of moves.

### 08-Q5 Psy-Blade sends a corpse straight up
- What happens: Joo's bug list item 12: "Omega coil and Psy-Blade spin send a corpse straight up".
- How: a KO'd body hit by Psy-Blade.
- Sources: Joo's Unabridged MvC2 Data, sheet 031 and bug list item 12.
- Versions in the sources: not stated.
- Cause: not found. The hit rows of the spin are in `data/hit_dt08.c`; the dead-body relaunch is the shared KO branch (`pl_damage`, `src/pl_dmg.c:296-318`, see `code-jasper.md`, "Dead Body glitch"). Confidence: not found.
- In our build: yes, shown in round 6: P2 (Ryu, 3 vitality, `noheal`) at the right wall (`pos:1174:1245`), Psylocke's Psy-Blade (`236+HK`) 20 ticks after the start: the first hit is the KO (tick 29, `ko_flag` set), the blade's second hit lands on the body (`dm_hit_cnt` 2, `hit_stop` 4) and carries it straight up beside the wall (x 1242 to 1246, y 236), the same in both passes; with `pos:600:700` the KO body is carried up the same way (x 697 to 700, y 236). It is not peculiar to a corpse: a live fighter in the same corner is carried the same way (y up to 236) and the dead-body launch of any other hit goes higher (y 552); the earlier "launched away instead (y 411)" results came from `close_in`'s placement, which differs by a tenth of a unit between runs. With the KO on a later hit the KO's own launch takes the body away and the blade does not reach it, nor does Psylocke's blade assist (round 5).
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: only a cosmetic angle unless it interacts with the dead-body loop; the Dead Body glitch is a system page item.

## Port-only

None documented.
