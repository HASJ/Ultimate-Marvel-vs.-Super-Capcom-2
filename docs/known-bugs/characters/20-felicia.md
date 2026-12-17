# Felicia (20)

[10 items kept, 12 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Dropped (12): the Strider/Doom trap counters (Hyper Sand Splash, Sand Sweeper: move properties), Neko Spike range cut (a version change of a property), wall clutch slide (a property, the wiki gives the same behaviour), Scratching Post "overlapping sprites" (the throw box), Ducking Fierce cannot be cancelled (a property), the "command throw in the air" oddity (`com_hellcat` is `COM_GROUND`, `src/s_pl20.c:46`; the claim is not in the code), low-health damage 112% (a damage modifier), limiter release impossible for Felicia (a property), the Felicia balloon table (Joo says "Not a bug"), Please Help Me as a constant-time knockdown that skips the down limiter (a property), the Joo "pattern 78 / Bulleta01" cell (Hood's loop, misaligned column), and the "Black Heart / Felicia08" cell (same).

## Glitches

### 20-G1 Please Help Me trap: one kitty holds the opponent forever
- What happens: Please Help Me grabs the opponent, but Felicia counts it as a miss and walks away free, while one kitty keeps holding the opponent in place. The opponent is frozen in limbo, cannot be hit, and the round does not end until time runs out. Mashing adds extra hits. Joo describes the same state: "on hit only one friend appears and freezes", and a point change (VA) then blows the victim straight up.
- How: repeat Please Help Me against an opponent who stands still (JMCrofts's clip: four supers in a row, the trap by the third; dummy Jill). Joo: summoned repeatedly, the dark flash ends right after it begins.
- Sources: web-community.md (EventHubs 9 Feb 2023 "Felicia strange MvC2 glitch", JMCrofts 1 Feb 2023); Joo 07_System sheet 2, AK item 96.
- Versions in the sources: not stated.
- Cause (candidate): the four kitties (`shl20_01_set` types 0 to 3, `src/s_pl20.c:2082-2085`) report to Felicia through one shared field, `lw->catch_flag`. The first kitty that catches sets it to 1 (`shl20_01_0_fly`, `src/shl20_01.c:342`). Any other kitty that hits the same victim in the same frame cannot catch (the victim is now `PL_CAUGHT`; `pl_sp_catch_ck`, `src/pl_act.c:944-958`, wants `PL_DAMAGE`), so it writes 2 over it (`src/shl20_01.c:334`). `help_check` (`src/s_pl20.c:2095-2118`) reads 2 and takes its `default:` branch: Felicia ends the flash state and goes to `help_miss` (`routine_3` 3), which waits for `catch_flag < 0` and then `pl_stand_ret`. But the first kitty is in `shl20_01_0_catch` (`src/shl20_01.c:401-419`): every frame it sets the master's `catch_flag = 1`, `catch_ng_timer = 2`, `push_ng_timer = 2`, and it moves on only when Felicia's `help_phase` becomes non-zero, which only `help_hold` and later steps set. Felicia is no longer in them, so `help_phase` stays 0 and the kitty never lets go. The victim's own routine, `pl_caught` (`src/pl_main.c:2233-2252`), keeps holding while the holder's `catch_flag` is refreshed each frame, so it stays in `PL_CAUGHT` with `dm_flag = 0` (`pl_ef_catch_set`, `src/pl_act.c:862-890`): Felicia "can't make contact". The only exits are `shl20_01_off_ck` (Felicia tagged out, `src/shl20_01.c:495`) and a later Please Help Me, whose `help_wait` resets `help_phase` to 0 and then runs the old kitty through the new move's phases. The throw escape (`pl_catch_escape`, `src/pl_act.c:589`) is skipped while the catcher has `hit_stop`. Confidence: medium (every link read; the same-frame double hit is not measured).
- In our build: not reproduced (rounds 1 to 4, about 18 runs), though the stale `catch_flag` -1 route is reached (the second Please Help Me reads -1, Felicia is free 1 tick later and only one new kitty is left): that kitty lands 21 units short of P2, who is at `routine_1` 0 when it arrives, and the trap needs him in hit stun at that moment. No way to put P2 in `PL_DAMAGE` at tick 381 was found: an assist called at the press hits him 45 ticks later, a shorter gap makes the old kitty exit earlier, and an assist cannot be called during her super (the game's rule, not run). No `BUILD_DATE` block; the mod does not touch these files.
- The mod today: nothing.
- Fix idea: in `shl20_01_0_fly`, do not overwrite a `catch_flag` of 1 (`if( lw->catch_flag != 1 ) lw->catch_flag = 2`). Also let a kitty in `catch`, `hit`, `keep` or `last` give up when Felicia is no longer in the move (`pl_w->pl_sp_type != pl20_sp_help` or `routine_3 < 4`): call `shl20_01_catch_end` and release the victim (`em->catch_type = 1`, as `shl20_01_0_last` does). Touches only `src/shl20_01.c` (types 1 to 3 have the same code at `src/shl20_01.c:520-1020`: check them too).
- Recommendation: **fix**: a real hold that never ends; the round hangs.

### 20-G2 Venom bug on Super Sand Splash into Please Help Me (Joo Felicia17)
- What happens: Joo's combo Felicia17 (sheet 004) is listed as using the Venom bug: Super Sand Splash > Please Help Me > LK HK > SJ > LP, pattern 57. The Venom bug is Joo's name for a family (a move loses its recovery, a super is interrupted, a second projectile appears). The workbook says nothing of how it works here.
- How: as the combo line reads.
- Sources: Joo sheet 004 Felicia17, bug list item 4; sheet 003 pattern 207 ("Venom throw bug").
- Versions in the sources: not stated.
- Cause: not found. The two moves share `help_main` and `ssand_*` (`src/s_pl20.c:2205-2330`); a candidate is the same kitty and flash handling as 20-G1 (a kitty from a super that is cut short). Confidence: not found.
- In our build: not recordable (rounds 3 and 4): the only source (Joo sheet 004, Felicia17, "Venom bug used") gives no input, team or Venom step. Round 3's guess (Super Sand Splash, DHC to Venom's web, a third 214+KK) never makes Felicia hyper again: `pl_delay_hyper_ck` calls only the first partner and refuses a fighter whose `hyper_bit` is set, and she has already done a hyper in the chain; the one way the code lets the same fighter hyper twice is the training menu's `delay_hyper_free` option (`pl_act_set`, `src/pl_act.c`), not the Venom bug.
- The mod today: nothing.
- Fix idea: none until the combo is run once with a trace.
- Recommendation: **decide**: needs one test run of the combo with a per-frame log of `catch_flag`, `help_phase` and the victim's `routine_1`.

## Unblockables and guard breaks

### 20-U1 DHC out of Please Help Me always hits (SRK sealhunta 2008)
- What happens: "if u DHC out of [Please Help Me], it will always hit, cuz the opponent just stays in block stun." The claim covers a DHC after the kitties were blocked.
- How: block-stun opponent, Please Help Me, DHC to another hyper.
- Sources: SRK 2008 thread (sealhunta, post #2, in srk-2.md).
- Versions in the sources: not stated.
- Cause: not found. A kitty that hits a guarding opponent is a miss (`pl_sp_catch_ck` returns 0 for `HR_GUARD`), so Felicia goes to `help_miss`; the DHC's flash then freezes the defender in `N_GUARD` and the 10 frames of hit stop after it (`hyper_ef_nml_move`, `src/hyper_ef.c:84-87`) mean he does not have to guard again but also cannot change his state. Whether the incoming hit is then blocked depends on the generic rule (see code-jasper.md "Unblockables from missing proximity guard"). I did not see anything Felicia-specific. Confidence: low.
- In our build: not reproduced (rounds 1 to 4, about 5 runs): with Iron Man's Proton Cannon or Strider's hyper as the DHC the defender is in guard (act 18) at the first hit and takes chip only. The DHC always comes during the flash, before any kitty arrives (k=129 to 135 against the flash's end at 120), so the page's case (a DHC after the kitties were blocked) is not reachable in this build; with P2 put in block stun before the flash (a blocked 2LK) every cannon hit is blocked. The SYS-U1 case (no guard on the first hits after a flash) did not come here.
- The mod today: nothing.
- Fix idea: the generic flash rule (system page).
- Recommendation: **decide**: part of the system question about DHC hits during a defender's guard stun.

## Infinites and loops

### 20-I1 Rolling Buckler infinite in the corner
- Loop: `s.Roundhouse XX Rolling Buckler XX Rolling Uppercut [1 hit] \/ ...` repeated; or `s.HK XX qcf+HP XX Press HP \/`; repeating part: s.HK, Rolling Buckler, Rolling Uppercut.
- Conditions: corner. The guide's o1 and o2 combos (190 and 189 hits, 143+ damage) add Please Help Me with `d.c.Short (otg)`.
- Sources: GameFAQs 8167 afroshouji lines 2157-2175 (Chocobo Combo Videos 1 and 2).
- What ends it in the original: nothing stated.
- Against PDS: s.HK (a normal, counted by its row) and Rolling Buckler (a special, counted by `pl20_sp_rolling`; the Uppercut is the same special) each repeat every cycle. Free uses 3; hit stun cuts on uses 4 to 6; freed on the 7th; shorter if the Buckler's knockdown is lost first (hard knockdown, refusal of air recovery).
- Recommendation: **covered**.

### 20-I2 Please Help Me after itself in the corner (100% damage)
- Loop: Please Help Me into itself ("can combo after itself in the corner, taking out 100%"); with `d.c.Short (otg)` between (o1: Switch to Felicia, Please Help Me [37 hits], OTG, Please Help Me...).
- Conditions: corner; meter for each use (one level each).
- Sources: GameFAQs 14578 ReCharredSigh lines 2763-2764; GameFAQs 8167 afroshouji (o1, o2); wiki Felicia page ("Help Me! loops"); Joo sheet 034 (constant-time knockdown).
- What ends it in the original: the gauge. Each Please Help Me costs a level, and the OTG short is limited once a combo.
- Against PDS: hyper hits are never counted (`pl_pds_on_hit` returns on `A_HYPER`, `src/pl_pds.c:383`), so PDS does nothing here. The OTG short is a normal, and the mod has one OTG per combo (see system.md, down limiter). The loop is therefore bounded by gauge.
- Recommendation: **keep**: a gauge-limited hyper combo, not an infinite. Re-check if any gauge refill appears in the loop.

### 20-I3 FAQ Infinite 1: (Launch, HP, HP)
- Loop: `(Launch, HP, HP)`; repeating part: the bracket.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001, Felicia).
- What ends it in the original: nothing stated.
- Against PDS: a launcher and two HPs counted by row each repeat; hit stun cut by the 4th cycle, free by about the 7th.
- Recommendation: **covered**.

### 20-I4 Joo Felicia18: (NJ, LP LP, MP(1 hit), MP, HP HP) xN, Sentinel in the corner
- Loop: as written, starts outside a combo ("cannot start from a combo").
- Conditions: Sentinel, corner.
- Sources: Joo sheet 004 loop table, pattern 151.
- What ends it in the original: not stated.
- Against PDS: LP, MP, HP repeat every cycle; same as I3.
- Recommendation: **covered**.

## Quirks

None documented.

## Port-only

None documented.
