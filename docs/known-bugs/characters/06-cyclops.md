# Cyclops (06)

[8 items kept, 13 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

## Glitches

### 06-G1 Super Optic Blast aims lower when Cyclops stands on the right
- What happens: the beam of the Super Optic Blast (the hyper Optic Blast with the aimed beam) starts on the opponent. With Cyclops on the right it fires down-left and hits a grounded opponent. With Cyclops on the left "it will not track" and fires straight right, so the guide aims down-right by hand at the start and circles the stick to carry the opponent up.
- How: the hyper with the opponent on the ground, from each side.
- Sources: GameFAQs 8167 afroshouji (combo o7).
- Versions in the sources: not stated.
- Cause: found. `super_start` (`src/s_pl06.c`) turned the bearing to the opponent into one of 16 beam steps by truncation, then mirrored it for a right-facing Cyclops (`disp_dir` 1):
  - `dir = ( caldir_pos_256( &pos[0], &pos[1] ) / 16 ) & 15 ; if( pl_w->disp_dir ) dir = ( 16 - dir ) & 15 ;`
  - `caldir_pos_256` (`src/o_sub1.c`) is a compass bearing, 0 up and 64 right, so east is step 4 and 16 bearing units are one step.
  - Facing left, an opponent 1 to 15 units below the horizontal truncates to one step down; facing right, the same angle truncates to the step under it on the compass and mirrors to straight ahead. Above the horizontal it is the same way round: facing right aims one step up, facing left straight ahead.
  - So the aim was biased one step (22.5 degrees) to the up side for a right-facing Cyclops and to the down side for a left-facing one. Confidence: high.
- In our build: fixed (F19). It showed whenever the opponent was higher or lower than the beam: he in the air or lying, or Cyclops himself in the air. The two sides then mostly differed by one step of `beam_dir`. With both on the ground a standing opponent is level with the beam and gave the same aim from both sides, also in the picture of round 1.
- The mod today: the bearing is mirrored first and then rounded to the nearest step (docs/balance/marvel/cyclops.md).
- Fix idea (done, with the mirror first, or the two sides still differ halfway between two steps): round to the nearest step. The stick still steers the beam after the first frame (`super_aim`, `src/s_pl06.c`).
- Recommendation: **fix**: a left-right asymmetry in one line of code. It changes the opening of a known combo (o7), so say so in the change.

### 06-G2 A snapback during Optic Blast desynchronises the beam (extra hits or lost hits)
- What happens: an Optic Blast met by a snapback done 1 to 3 frames before it connects: some of the snapped side's moves lose the frames where they hit, others get extra hits. One report counts "7 hits" from the two-hit Optic Blast, 4 to 5 when it was repeated with Cyclops as an assist.
- How: Cyclops LP Optic Blast (also as an assist); the other side snapbacks just before it lands.
- Sources: SRK thread 27552 (post 1, 2007-08-04); the trigger list in `code-flint.md`.
- Versions in the sources: not stated.
- Cause: found for the desync, not for the counts. The snapback flash stops the world for 44 frames and then gives the snapped side's fighters `hit_stop = 10` (`hyper_ef_nml_move`, `src/hyper_ef.c:84-104`). `hit_stop` is read only in the fighter's own move (`src/pl_main.c:312-320`), so the beam's head and trail (`src/shl06_01.c:239-409`) keep running and keep registering hit boxes for 10 frames while their owner is frozen. Mechanism confidence: medium. The hit counts: low. `code-flint.md` also asks whether the original puts the stop on the shots too, somewhere not found.
- In our build: yes, if the mod did not touch the hit stop at the end of the flash (not re-checked in this pass).
- The mod today: no rule about it.
- Fix idea: as `code-flint.md`: give the same `hit_stop` to the shots of a stopped fighter, or skip `hit_stop = 10` for a fighter that owns live shots. It changes every snapback against every shot. Do not change without a reference run.
- Recommendation: **keep** (the user, 2026-12-16): the snapback's kill frames stay (SYS-G10).

### 06-G3 Amingo bug: the rising kick falls forever
- What happens: Joo: the Gene Splice rising attack (623+P) "ends on touching the ground after the ascent, but if it never touches the ground it keeps falling for ever" (the Amingo bug, in his bug list).
- How: not stated; "its height depends on the attack". Punch presses during the rise add height.
- Sources: Joo's workbook (joo-system.md, Cyclops, items 9 and the bug list).
- Versions in the sources: not stated.
- Cause: candidate only. In `sp_gene`, `kick_rise` (`src/s_pl06.c:1607-1652`) has no floor test and one exit, the animation's mark 3 (`cg_type == 3`, `:1648-1651`, which also puts out the shot and moves to `kick_fall`). Each punch press during the rise adds 8 dots of speed (`:1634-1636`, up to `atck_level * 2 + 1` times). The floor test (`pl_land_ck`) is only in `kick_land` (`:1671-1688`). If the animation's mark 3 never comes before gravity (`acc.y` -1.2) has pulled him through the floor line, Cyclops keeps falling with nothing to stop him. What would make the mark late is not traced (a hit stop, the boost count). Confidence: low.
- In our build: the effect exists once the rise step is held (round 5, `set:66:p1.routine_2:1:0` every tick, also from tick 50 and 60): `kick_rise` has no floor test, so Cyclops rises, drops out of the picture and falls without end (y -113615 at tick 500). No natural route in 6 attempts (rounds 2 to 5): every boost taken (single presses, mashes, every press timing and hit stop, boosts at the wall, P2's hits in the rise), the kick as a cancel of a normal, the CPU as Cyclops and his own assist (which does not use the rising kick) left the rise through the animation's mark 3 (`routine_2` 1, 2, 3, 4, 0), fell and landed at y 0 in act 0 (`kick_land` ends on `pl_land_ck`); forced `cg_type`, `spd_y` and `hit_stop` writes do not lose the exit either, so what would make the mark late is not found.
- The mod today: nothing.
- Fix idea: add `if( pl_land_ck( pl_w ) )` handling to `kick_rise` and `kick_fall`, ending the move as `kick_land` does.
- Recommendation: **decide**: a cheap guard is safe in any case; a run (a rise with all the punch boosts, then a hit stop) shows whether it can be reached.

### 06-G4 A long combo that keeps both fighters off the screen
- What happens: a 56-hit Cyclops combo built on a bug Joo first saw in one of Mike Z's videos. Both characters stay off the screen for most of it; Joo built it "by starting low where it was visible and raising the height as hits were added". SRK also has a Storm and Cyclops-assist corner flying-screen lock (4 seconds with Storm off-screen).
- How: a combo of that kind; no string is given. The Storm case: launch with the Cyclops assist, sj.FP, fall behind the opponent, then FK, air dash up, LK, MP, FK, float.
- Sources: Capcom News (Joo, 2010-02-22); SRK thread of 2006-12-02 (post 1, Mixup, `srk-4.md`).
- Versions in the sources: not stated.
- Cause: not found. Candidates: the wall clamp `pl_wall_ck` (`src/pl_sub.c:1101`) is skipped while the target is in the flying screen (`src/pl_main.c:374`) and `pl_stage_end_ck` brings an off-screen fighter back later; the beams push the opponent up past the camera. No trace ties them to this combo. Confidence: not found.
- In our build: not reproduced (rounds 1 to 6; no recipe for the 56-hit string): the Flying Screen of the Storm and Cyclops-assist route exists in our build, but only away from the wall and for about a second. At mid-screen (`pos:-90:0`) Storm's 2HP, Cyclops's `A1`, a super jump and `LP, MP, HK` end in a blow-away (`dm_no` 2, 4 hits) that sets P2's `fly_screen_flag`, and the Flying Screen camera runs (`g.fly_cam` on 52 ticks); the flag lasts 64 ticks (1.1 s) at most and drops with P2's fall and wake-up, and nothing after the finisher keeps him up (Cyclops's beam does not hit the flying P2 again; Storm's dashes land no hit). In the corner (P2 from x 1000 on) the same chains give no flag at all: the fourth hit is the blow-away with `fly_screen_flag` 0, the mod's wall splat (`pl_wall_splat_on_damage`, `src/pl_bounce.c`: a hit that would start the flying screen with 96 units or less of scroll room left sticks the victim to the wall instead). `g.scr_excep` stays 0/0 with the flag set, so it is not that camera. The longest combos built were 3 to 4 hits (Cyclops has no launcher of her own, c.HP is not one); Joo's 56-hit string is not buildable. Forced (both fighters' `pos_y` held at 2200 for 80 ticks) the picture is empty for 80 ticks and the camera does not chase them; the hold alone gives the same, so it shows only what the write does.
- The mod today: PDS stops a combo of 56 counted hits at 22 uses (`system.md`, Property Deterioration), but hyper hits and holds are not limited, so a hyper-heavy string is not covered.
- Fix idea: none until a run shows the state.
- Recommendation: **decide**: a first-hand report with no recipe. See the final test list.

## Unblockables and guard breaks

### 06-U1 Guard breaks: jump roundhouse into Gene Splice into Mega Optic Blast; the anti-air assist into a launcher
- What happens: the opponent blocks in the air, then cannot guard again before landing, so the follow-up hits. The guides list "jumping roundhouse, Gene Splice into Mega Optic Blast", "the Cyclops or Capcom anti-air assist, launcher", and "Cyclops's is the same as Doom's, with another j.LK" (SRK, 2002).
- How: the opponent blocks at the peak of a jump (an air block counts as the one air action), then the attacker hits before the landing.
- Sources: GameFAQs 10987 Mazroth and 14578 ReCharredSigh (the guard-break rule of Derek Daniels, Dan Thompson and John Choi); SRK thread of 2002-09-19 (post 10, `srk-2.md`).
- Versions in the sources: not stated.
- Cause: the one-air-action rule (`jump_guard_ck`, the `code-jasper.md` "Unfly" and guard break notes). Confidence: high.
- In our build: no. `jump_guard_ck` (`src/pl_act.c:1041-1045`) always returns 1, and a jump attack or an air special no longer stops the air guard (`system.md`, Guard).
- The mod today: as above.
- Fix idea: none.
- Recommendation: **covered**.

## Infinites and loops

### 06-I1 FAQ Infinite 1: launch, super jump chain, launch again
- Loop: "Launch w/ Down/Forward+HK, /\, sj.LP, sj.LK, sj.MP, sj.Down+LK, sj.Down+MP, sj.Down+LK, sj.Down+MP, sj.Down+MK, \/ (Down/Forward+HK, /\, sj.LP, sj.MP, sj.Down+LK, sj.Down+MP, sj.Down+LK, sj.Down+MP, sj.Down+MK)". Repeating part: the second launch and the air string to sj.Down+MK.
- Conditions: not stated.
- Sources: the FAQ (Will Moose, 2001).
- What ends it in the original: nothing stated. The FAQ's other Cyclops entry says he "never incurs flying screen" because he uses no HP or HK in the air.
- Against PDS: covered. Every normal in the string is a counted use; the repeated sj.Down+LK and sj.Down+MP are their own 2nd and 4th use inside one string, the launcher the 2nd of the loop. From the 4th use of a move its hit stun is cut, so the string cannot be finished before the opponent can recover, and the 22nd use frees him. Reverse beat also allows each normal once per string.
- Recommendation: **covered**.

### 06-I2 Air club loop after the kick launch
- Loop: "he can kick you up into the air, then repeatedly club you with attacks as you fall back to Earth", then "oc.HK relaunch you, then jump back up and continue"; the reset is "pause, c.LK, LP reset". Repeating part: the club string, the relaunch and the jump.
- Conditions: the launch is Cyclops's kick; no assist in the text; "from 1/4 to 1/2 of your life".
- Sources: GameFAQs 24457 Vegita (SonSon Part 2); SuperCombo wiki lines on Cyclops' strengths.
- What ends it in the original: the guide says to block low against the resets.
- Against PDS: covered, as 06-I1. The relaunch is a counted use of the same move, so its hit stun and air-recovery properties go from the 4th time; the "pause, c.LK, LP reset" starts a new combo only if the opponent has really left hit stun, which PDS keeps short.
- Recommendation: **covered**.

### 06-I3 Assisted loops: Zangief ground assist, Dhalsim AAA d.HK, Psylocke AAA
- Loop: Zangief's ground assist (the lariat) lands, then Cyclops times his launch for "a free combo" or "the (frequent) infinite"; Dhalsim's anti-air launches with the flame, "d.HK OTG you, relaunch you, and perform his infinite from there"; Psylocke's AAA "starts up that infinite very easily".
- Conditions: the assist lands; no string is written beyond 06-I1's.
- Sources: GameFAQs 24457 Vegita (Part 2); 57829 Hayato FAQ ("a practical infinite").
- What ends it in the original: not stated.
- Against PDS: covered. The assists' hits and the d.HK OTG count as uses on the same victim (the table is per victim, `src/pl_pds.c:362`), so the relaunch loses its properties on the 4th time and the 22nd use frees him.
- Recommendation: **covered**.

## Quirks

None documented.

## Port-only

- Fighting Collection (2024): EventHubs (2024-07-26, Justin Wong's video) says "aerial infinites on cornered opponents (Storm, Cyclops) no longer work because the opponent is now more reliably spiked to the ground at the end of the combo string". Video commentary, not a patch note. Not our build.

## Dropped (for the record)

Ordinary move properties: the Super Optic Blast that pins the opponent at the top of the screen so its hit count varies; the down-forward HK and the j.HP that win trades ("priority"); Optic Sweep reflecting off the ground; a pursuit hit (a sweep, then Mega Optic Blast on the downed opponent) that cannot be blocked, which is how every hit on a downed fighter works, and the same "unblockable after a sweep" without a move named; Running Neckbreaker Drop, a designed unblockable (GameFAQs 9838 calls it the "Running Tackle (charge B, F + K)" and says "it is unblockable and is real handy for getting you out": it is the command throw `com_neckbreaker`, `src/s_pl06.c:59`). Joo's lists without a mechanism: cross-up capable normals, the crouch-miss list, the bounce and float rows. A table item of another character: Gambit's Royal Flush that misses about 10 hits by opponent size (Cyclops is only the partner it is cancelled from). System items: the suki cancel that repeats normals (the dash under Cyclops' s.HP sets the state; SRK thread 14348, an "advanced super jump cancel"), the support miss, the flying-screen rules. Titles with no content: the practical or undescribed infinite, "Cyclops Infinite Variations" and the X post (video titles only). Items where Cyclops is the victim or assist: Blackheart's and Cable's loops with the Cyclops uppercut assist, the Strider and Doom trap, Anakaris's curse with Cyclops AAA (see `04-anakaris.md`, I1), Anakaris's Idle Hands and Sarcophagus Holocaust against Cyclops's beams.
