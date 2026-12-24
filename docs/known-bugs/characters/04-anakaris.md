# Anakaris (04)

[5 items kept, 24 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

## Glitches

None documented. (The sources call several things glitches: Idle Hands' invulnerability and "no collision point", the coffins that cross cancel shots, the Asp Rush start that destroys assists, the Pharaoh Illusion hit in the head. Each is an ordinary property, see the end of the page.)

## Unblockables and guard breaks

### 04-U1 Mummy Wrap (Idle Hands): a long grab that ignores what is between
- What happens: the qcf+P grab reaches about 1/4 screen (LP) to almost 3/4 (HP). It hits whatever stands between Anakaris and the hands, it cannot be blocked, it grabs ground to ground and air to air, and a crouching opponent is missed.
- How: qcf+P on the ground or in the air; the button sets the range.
- Sources: GameFAQs 14138 EasternPinoy; 7325 Lemur-X ("unblockable, but can be countered with a blow to his distanced fists"); 7727 Mysterious M; SRK thread 4535 and the "unblockables" list (srk-4, post 40).
- Versions in the sources: not stated.
- Cause: it is a command throw, not a hit. `mummy_init` (`src/s_pl04.c:1369-1392`) gives the hands `spd.z` 160 dots (DOT_X(208) with `atck_level` set); `mummy_catch` (`:1405-1423`) skips a crouching target and calls `pl_catch_ck` (`src/hit.c:291-303`), which tests only the catch box of `target_w` through `catch_stance_ck`. No object, shot or fighter in between is looked at, and a throw has no guard. Confidence: high.
- In our build: yes, as in the original.
- The mod today: no rule touches it; a throw is not blocked, and PDS counts the hits of the throw as one use of the move.
- Fix idea: none.
- Recommendation: **keep**: a throw's range and a throw's nature, not a fault. A "bypass the target in front" design change would be a rebalance, not a fix.

### 04-U2 Cobra Strike after a wake-up seems unblockable (CPU)
- What happens: a CPU Anakaris' Cobra Strike after `c.lk, c.lk, c.hk` on a waking opponent sometimes cannot be blocked; "depending on how far away from him I am". Sentinel could block it, Magneto often could not. The poster saw the block animation play behind the fighter at times.
- How: not given; a CPU observation, no human confirmation.
- Sources: SRK thread 4535 "Anakaris unblockable?" (posts 1 to 5, 2004-02-21 to 2008-08-03).
- Versions in the sources: not stated.
- Cause: not found. The Cobra Blow is an ordinary hit row (`pl_w->atck_level + 52`, `sp_cobra`, `src/s_pl04.c:1314-1330`, rows 0x34 to 0x37 of `data/hit_dt04.c`). "Block animation behind" fits a fighter that faces away from Anakaris, which the opponent-side `pl_dir_set` can do at close range; this is the cross-up family (`digest/system.md`, the facing item), not a trace of this move. Confidence: not found.
- In our build: not reproduced (rounds 1 to 6): the Cobra Blow is an ordinary blockable hit (rows 0x34 to 0x37). A P2 who holds back through the wake-up guards it at every timing (the Cobra pressed 20 to 125 ticks after the c.HK, standing and crouching, at other distances, for Sentinel and Magneto, also after a juggle by Ken's assist); with Anakaris crossing over the lying P2 it does not reach him. It connects only on P2's first free tick (`catch_ng_timer` 1 to 0, `dm_flag` 0 to 0x80) against a defender who starts to press back on that very tick (`p2on:wake:0:h:4:40`, the Cobra pressed 45 to 64 ticks after the c.HK): an ordinary meaty, nothing in it needs the wake-up, the character or the distance. The report is the CPU's own non-guarding: the game's CPU as the victim guarded none of 18 Cobra inputs even on his feet (9 hits, and 20 hits in 210 round-6 passes), and the CPU as Anakaris landed no Cobra after a wake-up. A forced `guard_ng_timer` on P2 also makes it connect on a back-holding P2.
- The mod today: nothing specific.
- Fix idea: none until it is shown.
- Recommendation: **decide**: one unconfirmed CPU claim. A run with a human-held dummy at the same spacing settles it (see the test list in my final report).

## Infinites and loops

### 04-I1 The curse reset (the "worshiper" infinite)
- Loop: launch Anakaris's opponent (the launcher `pl04_upper`, or a Pyramid Smash), call an anti-air assist, `sj.HP` or `sj.HK` into Royal Judgement (air qcf+K) so the opponent becomes a doll; the doll lands and the combo is over; hit the doll again with a fresh launch and repeat. The guides write it as "c.HP + Dhalsim AA, sj.HK, Worshiper" and give "Dhalsim AA, Iron Man AA, Colossus AAA, Cyclops AAA, Juggernaut's punch in the corner, Zangief's ground assist in the corner after Mummy Wrap". Repeating part: the launch, the jump and the curse.
- Conditions: an anti-air assist that hits fast ("not all assists can provide him with what he needs"; Dhalsim and Sonson as Y are named for a team); the target is a point fighter (a partner is only knocked away, see below); the curse must not hit a fighter already a doll.
- Sources: SRK thread 9226 posts 2, 4, 6 (2004 to 2006: "Best thing about the worshiper is that it RESETS the damage ... about 3 reps"); GameFAQs 24938 Vegita ("Infinite-Reset", "after 3-4 times, that character is toast"); 57829 Hayato FAQ; 14138 EasternPinoy ("damage is reset every time, and it's no longer part of the initial combo"); SuperCombo wiki (Anakaris, "Cursed loops"; the competitive team note "doll infinite with your anti-air assist").
- What ends it in the original: nothing in the move. The guides' only answers are to avoid the setup and not to be caught. Against the assists named, the hits before the curse are few and the curse lands the combo's end, so the game's damage scaling never builds up.
- Against PDS: limited since F18: the uses of each move and the spent bounces last until the doll form ends (`pl_mod_combo_reset`, `src/pl_mod.c`). Before, the mod's code showed why it was not:
  - The curse landing ends the combo. `dm_curse_fly` (`src/pl_dm.c`) calls `combo_reset` when the doll lands (`src/combo.c`), which zeroes the victim's `dm_hit_cnt`, `combo_dm_cnt` and refills `stun_cnt`, called `pl_bounce_combo_reset` and `pl_pds_combo_reset` (`src/pl_pds.c`: every PDS count, strip and step of the victim went to 0).
  - The curse reaction itself is exempt from PDS's steps (`docs/balance/system.md`, "Freeze, shock, dizzy crumple and curse reactions are exempt"), so the hit that starts the reset loses nothing.
  - Each cycle was therefore a new combo: three free uses of every move, full damage. The loop was as open as in the original.
  - Two things still cut it: a hit on the doll before it lands (the doll's `dm_no` changes and no reset runs) and `dm_curse`'s `team_no` test (`src/pl_dmg.c`), which turns the curse into a plain knock-away on a partner.
- Fix idea (done, in `pl_mod_combo_reset`): keep the PDS counts (and the bounce record) through the curse. In `dm_curse_fly` (`src/pl_dm.c`) end the combo for the counter and the stun but do not call `pl_pds_combo_reset` and `pl_bounce_combo_reset` there; clear them when the doll form ends (`dm_curse_move`, `src/pl_dm.c`, the `timer0` run-out). The cycle's launchers and normals then run into PDS' steps in the second pass. A simpler alternative is a short ban on a second curse on the same victim.
- Recommendation: **fix**: this is the one named infinite of Anakaris and PDS leaves it intact. The same reading for a reset in another character's reaction (a throw that ends the combo) is worth checking on its own pages.

## Quirks

### 04-Q1 Air stall: unlimited air specials in a super jump
- What happens: in a super jump Anakaris can chain coffins, cobras, Royal Judgement and Mummy Drop one after the other, each one stopping his fall, so he stays up "almost indefinitely". Against Magneto the guide says the coffin stall holds until the second coffin gets past. The Coffin Drop in the air "slows his falling considerably".
- How: super jump, then repeat an air special (qcf+K, qcf+P, d,d+P).
- Sources: GameFAQs 14138 EasternPinoy ("all specials can be done in the air infinitely", "not a combo"); 24938 Vegita Part 3.
- Versions in the sources: Dreamcast pages; no build stated.
- Cause: `jump_com_cnt` limits an air special to one per normal jump, but every command check skips it when `sjump_flag` is set (`coffin_ck`, `judgement_ck`, `cobra_ck`, `mummy_ck` and the hypers, `src/s_pl04.c`). Each special starts with `spd.y = 0` (`sp_coffin`, `src/s_pl04.c`; the same in the others) and nothing moved him until it ended, so he did not fall at all while it ran; the ending `pl_jump_ret` does not clear `sjump_flag`. Confidence: high (measured: eight Royal Judgements in one super jump, all at the same height).
- In our build: limited (F27). Shown in round 1: after a super jump Anakaris casts three Royal Judgements one after the other and stays at the top of the screen (y 654 for 220 ticks) until the last one ends and he falls; the mod did not limit it then.
- The mod today: the first three air specials of a jump hold him still, and from the fourth on he sinks 4 dots a frame (`pl04_sp_atck`, `src/s_pl04.c`). The mod's Super Hop adds more time in the air. The air guard rule (`jump_guard_ck`) is not part of this.
- Fix idea (not taken: the user keeps the stall): count the air special in a super jump too: drop the `!sjump_flag` test, or give the super jump two. The same test is at the same place in Zangief's Lariat and the other characters that keep a store of air actions, so decide it once for the cast.
- Recommendation: **fix** (the user, 2026-12-16): the air stall stays, but from his fourth air special in one super jump he falls faster (F27); the speed is to be set by trying it.

### 04-Q2 A doll cannot be thrown
- What happens: "the Miira Drop won't hit someone transformed via the Ouke no Sabaki". Nothing throws a doll: Anakaris's own Mummy Drop, and any other grab.
- How: Royal Judgement, then a grab against the doll.
- Sources: GameFAQs 7603 Kao Megura (observed); SuperCombo wiki (the doll "can't block but can perform limited movement").
- Versions in the sources: not stated.
- Cause: the doll's frame box is a fixed record, `dm_14_box = { 0, 0, 0, 251, 0, 0, 0, 0 }` (`src/pl_dm.c:1135`): no attack box, one body box, `catch_box` 0, so no throw box can be tested against it (`catch_ck`, `src/hit.c`). Confidence: medium (the throw test was not read to the end).
- In our build: yes.
- The mod today: nothing.
- Fix idea: give the doll a catch box if throws on it are wanted.
- Recommendation: **keep**: it costs nothing and adds a limit to the doll's use.

## Port-only

- Fighting Collection (2024): Screen Rant says the update removed "Anakaris's infinite, only in training mode". It does not say which. The mod's I1 is the infinite by every other source. Not our build.

## Dropped (for the record)

Ordinary move properties: Idle Hands' invulnerability while it holds (every thrower is untouchable while in `PL_CATCH`, `src/pl_main.c:370`); "no collision point between hands and body" (the hands are a throw, not a shot); the crossing coffins of Sarcophagus Holocaust that stop shots and their damage in the corner; Pharaoh Illusion's start hitting some characters, the launch of its coffin, and its flight; Asp Rush that destroys assists at its start and stops shots; Pharaoh Magic's coffin blocked by a Hyper Armor fighter; the curse passing Hail Storm; Mummy Drop's invisible arm; Cobra Blow taking the hit in a shot trade; no normal throws; 125% damage at very low life; a doll that cannot block; the super jump cancel and cornered launcher side switch (the SJ cancel is the mod's own rule now); the "dual Super Cobra Rush" rumour (the author could not repeat it). Items of the system: the support miss that makes Anakaris a wall, the supers that do not force a block, the SonSon Super Monkey DHC into Pharaoh Illusion (all three on `digest/system.md`). Joo's single-line cells with no mechanism: 236P that looks like a vanish, Pharaoh Illusion losing its recovery, the short big-punch hit stun, a long-range cancel-before-hit, the "abnormal" hurtbox. Joo's loop "Nash01, 19" and the mash list belong to Nash and the flying screen. The zachd.com video list (two names, no content).
