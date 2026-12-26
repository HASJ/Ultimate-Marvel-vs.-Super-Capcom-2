# Sabretooth (2b)

[5 items kept, 5 dropped as unproven claims, other characters' items or system items (the Hyper Berserker Claw hit count "changing with Variable Combination order", no sequence given; Spiral's sword lockdown with his assist, on Spiral's page; the Venom Web DHC freeze that also froze his Hyper Birdie, a system item; Joo's Marrow sheet mark for Bone Burst on him; Joo's dizzy table row "36 hits, dizzy 54"). Sources: see ../sources.md]

His code is `src/s_pl2b.c`; the Birdie claws are `src/shl2b_00.c` (with `shl2b_01.c` and `pls2b_00.c`). None of these files has a `BUILD_DATE` block, so the arcade and Dreamcast builds are the same for him. What the mod changed of his is in `docs/balance/marvel/sabretooth.md`.

## Glitches

### 2b-G1 Birdie that does not fire, and a second Birdie out at once (Hyper Birdie started while a Birdie is out)
- What happens: Joo lists Hyper Birdie (`63214+KK`): "Birdie comes out but doesn't shoot". A Shoryuken thread says that with a Birdie still on screen and a team hyper (THC) started, Sabretooth can move while the Birdie is still there.
- How: Joo gives no set-up. The thread: do a Birdie of any strength, then the hyper while it is still on screen; the set-up is hard because the opponent has to block without escaping.
- Sources: Joo (system sheet, move anomaly list, item 489); SRK thread 12699 "Sabretooth Hyper Birdie Glitch" (Higher-Jin, 2005-07-12).
- Versions in the sources: not stated.
- Cause: found. The Birdie had one flag for all its claws, `birdie_flag` in his local work. `shl2b_00_init` sets it (`src/shl2b_00.c`) and the claw clears it only when it has left the screen (`shl2b_00_move`, `src/shl2b_00.c`). The two command checks refuse to start while it is set (`birdie_ck` and `hbirdie_ck`, `src/s_pl2b.c`), but the check for a hyper entered during another move or as a delayed hyper combo did not: `hbirdie_delay_ck` (`src/s_pl2b.c`) had no `birdie_flag` test, and `pl_delay_hyper_ck` (`src/pl_act.c`) calls it for the partner of a hyper in progress. The team hyper asks nothing either (`pl2b_sp_unison` and `pl2b_sp_gattai`, `src/s_pl2b.c`). So Hyper Birdie could start with a Birdie out. Two claw works then shared the one flag: the first to leave cleared it while the second was still out, and `hbirdie_move` (`src/s_pl2b.c`) ended the hyper when the flag was 0, so it could end, or Sabretooth get control, while a claw was still on screen. `pl_delay_hyper_ck` runs the partner's check only while that partner's `be_flag` is 0, so with Sabretooth as an assist the window is the ticks between the assist's exit and its Birdie's: the assist's `be_flag` is 0 5 ticks before its Birdie's (`birdie_flag` 0) in a lone call, and the DHC motion has to be read in that time (17 ticks at `pos:-285:285`, 5 at a 200 gap). I did not trace the "does not shoot" case. Confidence: high for both ways in (traced), none for the "does not shoot" case.
- In our build: fixed (F23). Shown in round 4 for the DHC route: Sabretooth's Beta assist throws a Birdie, Ryu's Shinkuu Hadoken follows, and a DHC into Hyper Birdie read in the last ticks before the assist's Birdie leaves makes a second Birdie with the first out (`birdie_flag` 1 at the DHC). The first leaves 5 ticks after the second is made and clears the shared flag; `hbirdie_move` reads 0, the hyper ends at once (its background goes, Sabretooth free 12 ticks later) while the second Birdie stays out and keeps firing. Without the assist the hyper holds its background to the end. A DHC read after the old Birdie's exit gave no early end (a 200 gap: the old one left 2 ticks after the flash, the new one was made 8 ticks after it). The thread's own set-up was matched later: Sabretooth throws a Birdie and starts the team hyper with it out; he was free while the hyper's Birdie was still there.
- The mod today: a DHC into Hyper Birdie is refused while a Birdie is out, and the hyper waits for its own claw (`hbirdie_w`, `include/pl2b_def.h`).
- Fix idea (done, with the hyper's own claw kept for the team hyper): add `if( PL2B_LW( pl_w )->birdie_flag ) return 0 ;` to `hbirdie_delay_ck`, as the other two checks have. If a second claw is wanted, count the claws instead of using one flag. Touches only his file.
- Recommendation: **fix**: a one-line guard that the two other checks already have; a test run (a Birdie out, then a delayed Hyper Birdie, with `birdie_flag` and the claw works logged) would show if it is what the sources saw.

## Unblockables and guard breaks

### 2b-U1 Berserker Claw X (`236+PP`) does not make the opponent block (Joo)
- What happens: Joo lists Sabretooth's `236+PP` among the supers whose start flash "doesn't cause the opponent to block", with Akuma, Anakaris, B.B. Hood, Dan, Dhalsim, Sonson, Zangief and the Sakuras. The first hit comes while the defender cannot start a guard.
- How: Joo gives no set-up. In the community's terms: a hyper after a hit or as a DHC, at close range, against an opponent who has not yet blocked.
- Sources: Joo (system sheet, item 487).
- Versions in the sources: not stated.
- Cause: found for the engine rule, not for Sabretooth in particular. A fighter guards only if already in the guard state (`N_GUARD`) when the hit is checked (`guard_ck`, `src/pl_dmg.c:616`), the state starts from the stick in an act's `pl_guard_req_ck` (`src/pl_act.c:965`), and the flash freezes the other side and then gives it 10 frames of hit stop that stop its acts, so a back pressed in that stretch is read only once the stop is over (`player_move`, `src/pl_main.c:205-219`; `hyper_ef_nml_move`, `src/hyper_ef.c:84-87`; `hit_ck0`, `src/hit.c:39-46`). A DHC'd partner keeps moving through the flash (`stop_move_flag`), so Berserker Claw X can reach its first hit before the defender may guard. The full path is in `code-jasper.md`, "Unblockables from missing proximity guard, and unblockable DHCs". Whether a back pressed on the last frames starts the guard in time depends on the defender (Zangief and Dhalsim guard on a press as late as the tick before the contact, Ryu and Ken do not); why is not found. Confidence: high for the rule, medium for Berserker Claw X, not found for the per-defender difference.
- In our build: yes, shown in round 5: Sabretooth on point, Berserker Claw X (`236+PP`) point blank at mid-screen against a Ryu who presses back at tick 97, one tick before the flash starts (the flash is tick 98 to 144): the back is not read, he stands (act 0) through the flash and the claw's four hits take him (act 32, vitality 200 to 153, `GUARDTRACE hit`). With the back held from tick 93 or earlier he is walking back (act 1) and picked up in guard (act 18) at the first contact, chip 1 point (the auto-guarding dummy of rounds 3 and 4 hid it). The DHC the page names is not needed, the point fighter's own claw does it; it is the engine rule applied to this super, the same as the Shockwave (2c-U1) and the Proton Cannon (SYS-U1), not particular to Sabretooth. It holds for Ryu and Ken as defenders (a back from tick 95 to the contact is hit), for a crouching Ryu, the game's Ryu (6 of 8 seeds) and a jump that has not left the ground at the flash, with the back read from the flash's end too. It stops at Zangief and Dhalsim, who guard on a back pressed as late as tick 153 (the contact is at 154; only 154 is hit), at an air-guarded jump started by tick 85, and after a DHC from Ryu's hyper (the defender is already in guard or hit stun).
- The mod today: `guard_prot_ck` (`src/pl_dmg.c:666`) guards for the hit stop's length only after a guarded first hit. The 8 frames of auto guard are given only on landing and entry. Nothing is given after a flash.
- Fix idea: the system fix of `code-jasper.md`: no hit stop that blocks the act for a defender who holds back when the flash ends, or auto guard for the frames after a flash. It touches every hyper.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): a system rule shared by all supers, chosen once (the unblockable DHC is a known technique).

## Infinites and loops

### 2b-I1 Corner throw, then c.LK, c.MK and Wild Fang juggles
- Loop: "his corner infinite, which involves throwing you, then repeatedly juggling you with C.LK, C.MK and the Wild Fang." Repeating part: c.LK, c.MK, Wild Fang.
- Conditions: corner. The throw starts it. No other limit is given.
- Sources: GameFAQs 57829 (b0x0rzkirb0).
- What ends it in the original: nothing is stated.
- Against PDS: three moves repeat. c.LK and c.MK are counted by `atck_no`, Wild Fang by its special type (`pl_pds_on_hit`, `src/pl_pds.c:362`). Each has 3 free uses and loses a property per use after that, and each repeat deals 80% of the one before. So the loop ends about the 7th round, and the 22nd use of any one frees the opponent. The throw is not counted, and the count clears only when the combo ends (`combo_reset`), which a juggle does not do. A knockdown from a throw gives no reset by itself.
- Recommendation: **covered**: PDS bounds it. Not run against him.

## Quirks

### 2b-Q1 Jump kicks do not use up the kick allowance of a normal jump (the "one chain exception")
- What happens: in a normal jump the other characters have one punch and one kick each (`JATK_ONE`, `include/pl_work.h:644`); `jump_punch` takes the punch (`src/s_pl2b.c:517`) but `jump_kick` (`:521-558`) never takes the kick (compare `src/s_pl00.c:543`). So Sabretooth can start a new kick string again and again in one normal jump, which the others cannot.
- How: normal jump, then any jump kick, again and again as each ends.
- Sources: SRK thread 20953 "Flying Screen questions" (System_1's question, TS's answer: "Sabretooth and some other characters are the same way, but I don't think there are more than 4 characters in the game altogether who can do it").
- Versions in the sources: not stated.
- Cause: found. The kick count is read by `jump_atck_ck` (`src/s_pl2b.c:467-471`) and by the air guard gate (`src/pl_act.c:1051-1056`) and is never decremented for his kicks. A search of every `s_pl*.c` for `jump_atk_cnt -= 0x10` finds the same gap in four files: Spider-Man (`s_pl0c.c`), Venom (`s_pl0e.c`), Sabretooth (`s_pl2b.c`) and Shuma-Gorath (`s_pl2d.c`), which matches the "no more than four" of the thread. Wolverine (`s_pl07.c`, `s_pl39.c`) has neither decrement and I did not check why (Abyss-only files are ignored). Confidence: high.
- In our build: yes, shown in round 1: Sabretooth does one normal jump and throws a jump kick (LK) and then a second jump kick in the same jump; the control with Ryu gets only the first (`MVC2_RBEAT_TRACE` shows two kick starts for Sabretooth and one for Ryu).
- The mod today: `jump_guard_ck` always returns 1, so the gap no longer touches the air guard; the reverse beat limits repeats of one normal inside a string, but a new string may start (`docs/HOW_THE_GAME_WORKS.md`, air strings).
- Fix idea: add `if( pl_w->jump_atk_cnt & JATK_K_MASK ) pl_w->jump_atk_cnt -= 0x10 ;` to `jump_kick`; the same line goes in the other three characters.
- Recommendation: **decide**: it is an engine quirk players know and use; the choice is whether the four characters keep it. Covers Spider-Man, Venom and Shuma-Gorath too.

### 2b-Q2 Weapon X Rush as a DHC comes out as Berserker Claw X
- What happens: DHC from M. Bison's Psycho Crusher into Sabretooth's Weapon X Rush (`623+PP`) gives Berserker Claw X (`236+PP`) instead. A reply says the motion has to be timed exactly, as with a V-Ryu in Alpha 3.
- How: Psycho Crusher, then the Weapon X Rush motion while the DHC is taken; "about three fireball motions" is the advice in the thread.
- Sources: SRK thread 45207 "New glitch: Can't DHC into Weapon X Rush?" (System_1, 2008-07-31; Cardo_P; xero15).
- Versions in the sources: not stated.
- Cause: found. A hyper entered during another hyper goes through `pl2b_delay_ck` (`src/s_pl2b.c`), which tried Berserker Claw X, then Hyper Birdie, then Weapon X Rush. The normal checks try Weapon X Rush first (`pl2b_com_ck`, `src/s_pl2b.c`). Both motions can match one stick history (`com_clawx` is down, down-forward, forward; `com_weapon` is forward, down, down-forward, `src/s_pl2b.c`), and the first check wins. Confidence: medium (the order is read from the code; the stick history of the thread is not).
- In our build: fixed (F23). Shown in round 1: Bison's Psycho Crusher, then in the DHC window the stick history 6,2,3,6 + PP (both 623 and 236 match): Sabretooth comes in with the ground Berserker Claw X (4-hit slashes) instead of the leaping Weapon X Rush, which a clean 623+PP gives.
- The mod today: `pl2b_delay_ck` asks Weapon X Rush first. A 236+PP done right after holding forward is the same stick history, so in a DHC it now gives Weapon X Rush too, as it can on the ground (docs/balance/marvel/sabretooth.md).
- Fix idea (done): put `weapon_delay_ck` first in `pl2b_delay_ck`, the order of `pl2b_com_ck`.
- Recommendation: **fix**: a one-line reorder with no side effect but a fair DHC input; a test run (the DHC with both motions in the buffer) would confirm it.

## Port-only
None documented.
