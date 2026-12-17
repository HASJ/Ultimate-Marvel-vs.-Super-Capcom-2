# Gambit (28)

[5 items kept, 6 dropped as ordinary move properties or reports with no recipe (a too-fast second s.Short becomes s.Forward; Kinetic Card hurting Zangief "for some reason", which does not come from the defence table, where Zangief takes 28/32 of damage, `def_rate_tbl`, `src/chrdef.c:147`; Trick Card from the ground after a dash; 236/214+KK faster full screen; Sakura's jump-in infinite on Gambit, which is Sakura's; the "runaway" and "disappears" mentions, folded into 28-G1). Sources: see ../sources.md]

His code is `src/s_pl28.c`, with the cards and Royal Flush in `src/shl28_00.c` and the Cajun Explosion in `src/shl28_01.c`. No `BUILD_DATE` block is in his files: the arcade and Dreamcast builds are the same for what follows. There is no file for him in `docs/balance/`, so the mod has changed nothing of his.

## Glitches

### 28-G1 Cajun Strike after an A2 snapback to the left wall: Gambit flies straight up and never lands
- What happens: Gambit leaves the screen going up and stays gone. The match has to run to time over. The FAQ: "Only Bisons and Spirals teleports will take you where he is". The Cammy Lock On super bounces while looking for him (arcade only, a fan page). It is "banned from play in most tournaments", and a rule set forfeits the round.
- How: Gambit does the snapback with the second assist button (A2; it does not have to hit), then Cajun Strike (charge down, then up+kick) toward the left wall. If he first goes right, hold left. Variants in the sources: one guide says a helper's attack during the strike can send him off too; others only say "Gambit disappears", "runaway glitch".
- Sources: FAQ (Will Moose 2001, "Gambit Glitch"); GameFAQs 7603 Kao Megura (Gambit entry); 14578 ReCharredSigh (lines 3399-3404, "runaway glitch"); web-community (oocities warganic glitch 8; board "A glitch with gambit that I never figured out"; Infil 2017); SRK 3509 "Gambit Royal Flush Glitch", 91519 "Gambit Combos and Glitch" and a 2006 "Flying glitch" thread (`srk-4.md:96`); `code-flint.md` "Gambit glitch".
- Versions in the sources: arcade and Dreamcast. SRK says it "can't be done on the ps2 version"; the 2009 producer statement and SuperCombo say it is fixed on Xbox 360 and PS3. Those fixes are the ports' own.
- Cause: found, and I read the bytes. `pl_snapback_ck` stores the snapback's side in the attacker's `atck_level`: 1 for A1, 2 for A2 (`src/pl_com.c:1366-1377`). Nothing in Gambit's snapback resets it (`snapback_init`, `src/s_pl28.c:2140-2155`). Cajun Strike's start `strike_ck` refreshes it only when cancelled out of crouching HP (`s_pl28.c:281-290`). At the wall, `strike_wall` reads the throw direction from a four-byte table by `atck_level`, plus 2 when `disp_dir` is set: `static const Uint8 strike_dir[4] = { 18, 20, 14, 12 }` (`s_pl28.c:1559`, read at `1593-1594`). The wall jump ends by flipping `pl_dir`, so at the LEFT wall `disp_dir` becomes 1 and the index is 2 + 2 = 4, one past the table. In the shipped port build (`ports/build-dist/mvc2dc.exe`, section `.rdata`, symbol `_strike_dir` at `0xc66f2a`) the bytes are `12 14 0e 0c 00 00 00 00`: index 4 reads 0. `dir_move` turns `dir` into an angle `((40 - dir) & 31) << 11` (`src/o_sub1.c:222-231`); for 0 that is 8 << 11 = 0x4000, a quarter turn, straight up, and `strike_fall` moves him by 2000 units that way every frame (about 34 dots a frame) until `pl_land_ck`, which never comes (`s_pl28.c:1601-1608`). At the right wall `disp_dir` is 0 and the index is `[2]` = 14: in range. With A1 the level is 1: `[3]` = 12 at the left wall, in range. That matches every report: A2 only, left wall only, "flies straight up". Confidence: high. The out-of-bounds byte depends on the layout of each build; in the arcade program it may be a different byte, but the sources say it also flies there.
- In our build: yes, shown in round 1: Gambit (on the right, facing left) does the A2 snapback (236+A2) and then a charged Cajun Strike toward the left wall; he reaches the wall, turns straight up and leaves the screen for good (y 6000 and rising over 300 ticks), the camera on an empty stage with the off-screen arrow. The mod does not stop it.
- The mod today: nothing. No rule touches `atck_level`, the snapback or the strike.
- Fix idea: the smallest: index with the strength only: `strike_dir[( pl_w->atck_level ? 1 : 0 ) + ( pl_w->disp_dir ? 2 : 0 )]` at `s_pl28.c:1593-1594`. It changes nothing for A1 or a normal strike. A cleaner general fix: set `atck_level` back in `snapback_init`, or keep the snapback's choice in a field of its own (`pl_snapback_ck`), as `code-flint.md` says, because the same stale 2 can reach other readers of `atck_level` (the cards and slash use it: `s_pl28.c:1210-1213, 1280, 1345`). It would affect only Gambit.
- Recommendation: **fix**: a one-line out-of-range read that removes a fighter from the round and that tournaments ban.

### 28-G2 Servbot and Gambit "999 hit" glitch: Royal Flush keeps repeating until a DHC (Dreamcast only)
- The same glitch as [3a-G1](3a-servbot.md) on Servbot's page: one item, one fix.
- What happens: Gambit's Royal Flush (QCF+PP) does not end. It "keeps doing the super until you DHC". The second form (SRK 3509): during the partner's triple-team super, call an assist and do Royal Flush while the flash is on; if the assist takes the hit, Gambit "continues throwing cards until characters are gone". The hit count runs to 999.
- How: the FAQ: Gambit with a big assist that appears in front of him. Player 2 picks three Servbots with the Alpha assist, calls the assist, then does the triple-team super. Gambit does QCF+PP.
- Sources: FAQ (Will Moose 2001, "Servbot and Gambit 999 hit Glitch"); SRK 3509 (posts #2, #5-7, 2003-12 to 2004-02); `code-onyx.md` "Servbot and Gambit 999 hit glitch".
- Versions in the sources: the FAQ says it works "only on the Dreamcast version".
- Cause: found in a run (the candidate below, with a different source of the stale value). Royal Flush has no hit counter. It ends after `timer1` loops of its animation, and `royal_wait` sets `timer1 = 3` only if the effect `shl28_00_set( pl_w, 2 )` was made (`src/s_pl28.c:1697-1701`). If the work pool is full, the effect is not made, `timer1` keeps whatever Gambit's last move left, and a large stale value means many loops (`royal_move`, `s_pl28.c:1717-1724`); `delay_timer = 2` every frame keeps the DHC window open. `timer1` is a signed 16-bit field (`include/pl_work.h:58`), so a stale 0 or negative ends it after one loop, and the match with the report needs a large positive stale value. Three Servbots' Lunch Rush make over 120 pieces (`src/shl3a_01.c`), enough to press the 256-work pool (`src/hit_work.c`). What leaves a large `timer1` on Gambit is found: his own moves leave it 0 or negative, but being launched leaves 255, because `dm_buttobi_fly` sets `timer1 = 0xff` when the blow starts to fall (`src/pl_dm.c:331-332`) and the Royal Flush's start does not clear it. With no free work the Royal Flush then needs 255 loops of its animation (about 6000 frames) to run out, while `delay_timer` stays 2. Confidence: medium (seen in a run with the pool emptied by the test harness).
- In our build: yes, shown in round 3 with the pool emptied by the test harness: Gambit launched by a Shoryuken, landing and doing the Royal Flush with no free work stays in the pose with the blue background and no cards for the rest of the pass (`timer1` counts down from 255 one step per animation loop); with one free work it ends after about 215 frames. A pool filled by the game (the Servbots' Lunch Rush) was not tried. The only difference between the Dreamcast and arcade builds on this path is the hit-stop line in `hit_data_set` (`src/hit.c:208-213`, `BUILD_DATE >= 20000529`); the port builds the Dreamcast one. The sources' "Dreamcast only" fits that line, but it is not shown to matter for Gambit.
- The mod today: the mod lets assists be called during specials and throws, so more works can be on screen than in the original.
- Fix idea: in `royal_wait` set `pl_w->timer1 = 3` before the call, not inside `if( ew )`. It is a hardening. Check first that the stale value is the cause (log `timer1`, `work_rest_cnt` and the return of `shl28_00_set` at `royal_wait` in the described set-up).
- Recommendation: **decide**: the hardening above fixes the run's case; a pool filled by the Servbot Alpha triple team is still to be tried.

## Unblockables and guard breaks

### 28-U1 Jab Kinetic Card "creates a guard break"
- What happens: a combo guide says the Jab Kinetic Card "can be guarded; however, it also creates a Guard Break. If it hits, you can Super Cancel into the Royal Flush".
- How: not stated beyond the combo (combo 16 of the guide).
- Sources: GameFAQs 8167 afroshouji (gf-D, lines 2400-2402).
- Versions in the sources: not stated.
- Cause: not read. The text is the one-air-guard-per-jump kind of guard break, which comes from the jump state of the defender. `jump_guard_ck` is gone in the mod (`src/pl_act.c:1041`). Confidence: low.
- In our build: no, if it is the jump-state kind.
- The mod today: `docs/balance/system.md` Guard: "No limit of one air guard per normal jump".
- Fix idea: none.
- Recommendation: **covered**: the one rule it would rest on was removed.

## Infinites and loops

### 28-I1 "His infinite" and "eternity combo" (name only)
- Loop: no notation in any source. Robert Iu (GameFAQs 7272): Gambit "plays pretty much the same, without his infinite of course" (about his Marvel vs. Capcom 1 form). Sir 0rion (7702) asks about an "eternity combo". Repeating part: not stated.
- Conditions: not stated.
- Sources: GameFAQs 7272 (gf-C, line 1085); 7702 (gf-J, lines 1041-1042).
- What ends it in the original: not stated.
- Against PDS: cannot be judged without a loop.
- Recommendation: **keep**: nothing to test; no recipe exists in the sources.

### 28-I2 c.LK + Tron assist, then "pigeon strike" twice, in the corner (a block lock)
- Loop: `c.lk+tron, pigeon strike, pigeon strike [repeat]` in the corner ("pigeon strike" is the poster's word, taken here as Cajun Strike) (SRK 94313, ATLien 2010-03-11, who says "i can't really be sure"). MadTitan (#28) doubts it: a defender who holds up while blocking leaves his feet before Gambit's LK lands.
- Conditions: corner, a Tron Bonne projectile assist, a blocking opponent.
- Sources: SRK thread 94313 (`srk-1.md:10`).
- What ends it in the original: the defender jumping or a pushblock.
- Against PDS: PDS counts only unguarded hits (`pl_pds_on_hit` runs after the guard test in `pl_damage`, `src/pl_dmg.c:279-282`). A block lock is not touched by it. The mod's assist lock-out (`pl_assist_out_lockout`: both assists called at once wait 180 frames) paces the Tron call.
- Recommendation: **keep**: a doubted, unconfirmed lock that costs Gambit his whole position each time.

## Quirks
None documented.

## Port-only
- Cajun Strike glitch after an A2 snapback: fixed in the 2009 Xbox 360 and PS3 releases (producer statement; SuperCombo summary). The glitch itself is in the original, see 28-G1.
