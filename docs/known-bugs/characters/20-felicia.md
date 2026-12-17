# Felicia (20)

[10 items kept, 12 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Dropped (12): the Strider/Doom trap counters (Hyper Sand Splash, Sand Sweeper: move properties), Neko Spike range cut (a version change of a property), wall clutch slide (a property, the wiki gives the same behaviour), Scratching Post "overlapping sprites" (the throw box), Ducking Fierce cannot be cancelled (a property), the "command throw in the air" oddity (`com_hellcat` is `COM_GROUND`, `src/s_pl20.c:46`; the claim is not in the code), low-health damage 112% (a damage modifier), limiter release impossible for Felicia (a property), the Felicia balloon table (Joo says "Not a bug"), Please Help Me as a constant-time knockdown that skips the down limiter (a property), the Joo "pattern 78 / Bulleta01" cell (Hood's loop, misaligned column), and the "Black Heart / Felicia08" cell (same).

## Glitches

### 20-G1 Please Help Me trap: one kitty holds the opponent forever
- What happens: Please Help Me grabs the opponent, but Felicia counts it as a miss and walks away free, while one kitty keeps holding the opponent in place. The opponent is frozen in limbo, cannot be hit, and the round does not end until time runs out. Mashing adds extra hits. Joo describes the same state: "on hit only one friend appears and freezes", and a point change (VA) then blows the victim straight up.
- How: repeat Please Help Me against an opponent who stands still (JMCrofts's clip: four supers in a row, the trap by the third; dummy Jill). Joo: summoned repeatedly, the dark flash ends right after it begins.
- Sources: web-community.md (EventHubs 9 Feb 2023 "Felicia strange MvC2 glitch", JMCrofts 1 Feb 2023); Joo 07_System sheet 2, AK item 96.
- Versions in the sources: not stated.
- Cause (candidate): the four kitties (`shl20_01_set` types 0 to 3, `src/s_pl20.c:2082-2085`) report to Felicia through one shared field, `lw->catch_flag`. The first kitty that catches sets it to 1 (`shl20_01_0_fly`, `src/shl20_01.c:342`). The same kitty (type 0) writes 2 instead when its hit is not a catch (`src/shl20_01.c:331-335`: `pl_sp_catch_ck`, `src/pl_act.c:944-958`, wants `PL_DAMAGE`, so a guarding victim is refused; also a kitty with `dir` set or one off the screen); the other three kitties only read the field (`src/shl20_01.c:576, 739, 902`), and only the type 0 kitty ever hit in rounds 3 and 5, so two kitties writing in one frame was not seen. `help_check` (`src/s_pl20.c:2095-2118`) reads 2 and takes its `default:` branch: Felicia ends the flash state and goes to `help_miss` (`routine_3` 3), which waits for `catch_flag < 0` and then `pl_stand_ret`. But the first kitty is in `shl20_01_0_catch` (`src/shl20_01.c:401-419`): every frame it sets the master's `catch_flag = 1`, `catch_ng_timer = 2`, `push_ng_timer = 2`, and it moves on only when Felicia's `help_phase` becomes non-zero, which only `help_hold` and later steps set. Felicia is no longer in them, so `help_phase` stays 0 and the kitty never lets go. The victim's own routine, `pl_caught` (`src/pl_main.c:2233-2252`), keeps holding while the holder's `catch_flag` is refreshed each frame, so it stays in `PL_CAUGHT` with `dm_flag = 0` (`pl_ef_catch_set`, `src/pl_act.c:862-890`): Felicia "can't make contact". The only exits are `shl20_01_off_ck` (Felicia tagged out, `src/shl20_01.c:495`) and a later Please Help Me, whose `help_wait` resets `help_phase` to 0 and then runs the old kitty through the new move's phases. The throw escape (`pl_catch_escape`, `src/pl_act.c:589`) is skipped while the catcher has `hit_stop`. A stale -1 written by an old kitty (`src/shl20_01.c:396`, when it leaves the screen) after `help_wait` zeroed `catch_flag` (`src/s_pl20.c:2073`) gives the same end state (round 5 follow-up). Confidence: medium (every link read; the end state is shown with a forced `catch_flag`, round 5).
- In our build: the trap exists once `catch_flag` is forced (round 5, `p1.lw+8:1` written 255 on ticks 151 and 152, the two after the first kitty catches P2): Felicia takes `help_check`'s miss branch, is free at tick 153 and walks away while one kitty holds P2 (`routine_1` 2, act 31, `dm_flag` 0) to the end of the pass (tick 800); a forced 2 leaves her stuck in her super (act 29) with P2 held to tick 500. The page's cause is not what the code does: only the type 0 kitty (`shl20_01_0_fly`) hits and writes `catch_flag`, and a guarded hit makes it write 2 with no catch. No natural route in rounds 5 and 6: an assist cannot be called inside her second super, P2's buttons do not break the hold (only Felicia's own mash lengthens it, `help_mash`), the CPU as P2 gave the usual catch or, once, a guarded second super (`catch_flag` 2, Felicia free and no kitty holding anyone; the game crashes on CPU seeds 6 and 12), and the one natural source of a stale value is a leftover kitty: with the second Please Help Me pressed 225 to 229 ticks after the first, the old type 0 kitty, frozen by the new flash, writes -1 at tick 358 after `help_wait` has zeroed `catch_flag`, so Felicia takes the miss branch and is free with the new kitty in flight. Round 6 (about 700 swept passes: P2's air and ground tech, P2 jumping over the first kitty, the wall, other P2 characters, the spacing) reached that stale -1 in every pass where the old kitty holds P2 through the second flash, but never a P2 on his feet when the new kitty lands (tick 386 to 390): the old catch's throw is held by the freeze until tick 359 and the lying that follows is 32 ticks in every variant; a P2 who jumps over the first kitty closes the window (the second super's zero clears the -1 before the second kitty catches him). No `BUILD_DATE` block; the mod does not touch these files.
- The mod today: nothing.
- Fix idea: in `shl20_01_0_fly`, do not overwrite a `catch_flag` of 1 (`if( lw->catch_flag != 1 ) lw->catch_flag = 2`). Also let a kitty in `catch`, `hit`, `keep` or `last` give up when Felicia is no longer in the move (`pl_w->pl_sp_type != pl20_sp_help` or `routine_3 < 4`): call `shl20_01_catch_end` and release the victim (`em->catch_type = 1`, as `shl20_01_0_last` does). Touches only `src/shl20_01.c` (types 1 to 3 have the same code at `src/shl20_01.c:520-1020`: check them too).
- Recommendation: **fix**: a real hold that never ends; the round hangs.

### 20-G2 Venom bug on Super Sand Splash into Please Help Me (Joo Felicia17)
- What happens: Joo's combo Felicia17 (sheet 004) is listed as using the Venom bug: Super Sand Splash > Please Help Me > LK HK > SJ > LP, pattern 57. The Venom bug is Joo's name for a family (a move loses its recovery, a super is interrupted, a second projectile appears). The workbook says nothing of how it works here.
- How: as the combo line reads.
- Sources: Joo sheet 004 Felicia17, bug list item 4; sheet 003 pattern 207 ("Venom throw bug").
- Versions in the sources: not stated.
- Cause: not found. The two moves share `help_main` and `ssand_*` (`src/s_pl20.c:2205-2330`); a candidate is the same kitty and flash handling as 20-G1 (a kitty from a super that is cut short). Confidence: not found.
- In our build: the string exists once Super Sand Splash's recovery is cut (round 5, `act_st` 0 and `routine_2` 0 written at tick 120, 45 ticks after the first hyper starts): Please Help Me (214+KK at tick 125) comes out at once and its kitties catch P2 while he is still in the sand's hit stun, Sand Splash into Please Help Me as one string, P2 200 to 145. No natural route in 7 attempts: a new chain rewrites `hyper_bit` to the fighter alone (`act_st_set`, `src/pl_act.c:1473`, `team_type` not 6), so once she is free she can do a second hyper after the first on her own, but a second hyper pressed while she is free and P2 is still in hit stun is not taken (with or without Venom's Web DHC'd into the Sand Splash): the one that comes out starts after P2 has landed. Venom's Web DHC followed by a tag back and a second Felicia hyper never came out (`pl_delay_hyper_ck` calls only the first partner and refuses a fighter whose `hyper_bit` is set, `src/pl_act.c:2069`); the training menu's `delay_hyper_free` option also lets the same fighter hyper twice, which is not the Venom bug. No Venom state was reached; the only source (Joo sheet 004, Felicia17) gives no input, team or Venom step.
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
- In our build: the DHC that always hits exists once two fields are forced (round 5): Felicia's `delay_flag` 1 and `delay_timer` 20 from tick 120 for 100 ticks (the window of a DHC after the kitties were blocked, which `help_check`'s miss branch closes with `delay_flag` 0, `src/s_pl20.c:2095-2118`) and P2's `act_st` 0 for 3 ticks at the first hit; then Iron Man's delayed Proton Cannon (236+PP, 90 ticks after the super) hits a P2 who blocked the kitties (200 to 162, 30 hits). No natural route in 6 attempts: the DHC always comes during the flash, before any kitty arrives (tick 129 to 135 against the flash's end at 120), a late DHC after the kitties were blocked does not come (the window is shut for good), and with the window forced open the cannon's hits are all blocked, chip only (200 to 185): he is hit only when his guard is out of `N_GUARD` at the cannon's first hit, and nothing Felicia-specific keeps him in block stun. With P2 put in block stun before the flash (a blocked 2LK) every cannon hit is blocked. The SYS-U1 case (no guard on the first hits after a flash) did not come here.
- The mod today: nothing.
- Fix idea: the generic flash rule (system page).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): part of the system question about DHC hits after the flash; nothing Felicia-specific changes.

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
