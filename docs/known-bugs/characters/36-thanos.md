# Thanos (36)

[5 items kept (2 glitches, 1 unblockable, 2 infinites and loops, 0 quirks; the counter bug is counted among the glitches), 9 dropped as ordinary move properties or items with no recipe (Gauntlet Power "unblockable in a combo", the clash delaying its impact, no air throw, 3HP input priority, the bubble's limiter release, Tackle and light hits doing 0 damage, the infinite run, "semi-infinite" and "an infinite" named with no steps), 1 port-only. Sources: see ../sources.md]

## Glitches

### 36-G1 Power Gem ball stays stuck to him after a delayed hyper combo ("Powerball glitch")
- What happens: the ball does not leave his hand. It stays on him when he tags back in, and he can launch it later on point or as an assist (LP, the shoulder tackle or the back dash release it). "These can also be stored up." While stuck it is not hittable and does no damage.
- How: Thanos's QCF+PP hyper (Power Gem, "Gauntlet Power"), and delayed hyper combo into another character's hyper "before the ball leaves his hand", a window of 3 to 4 frames, "very very quickly" (wiki).
- Sources: FAQ (Will Moose, 2001, "Powerball Glitch"); GameFAQs 57829 Hayato FAQ; SuperCombo wiki Thanos ("Fun Stuff"); web-community (glitch 14, credit HellBorn86; web-official lists it for DC and arcade); Joo system sheet ("236+PP: the ball gets stuck to Thanos"); code-onyx "Thanos Powerball glitch".
- Versions in the sources: DC and arcade (web-official, web-community); the others do not say.
- Cause: `power_start` creates the ball (`shl36_00_set`, `src/s_pl36.c:1141`) and plays Char_Super 12; the ball is released only by the animation: its third frame has `cg_type` 0x80 (`data/char_36.c:2019-2027`), 5 frames after the ball exists (3 + 2), which is the "3 to 4 frame" window. The ball's grow routine (`shl36_00_head_grow`, `src/shl36_00.c:203-243`) ends only in two cases: Thanos is not in `routine_1 == 0` (hit, caught, thrown: `:211`), or Thanos's animation code goes negative (`cg_type < 0`: the launch, `:215`). Otherwise it follows `shl36_00_ofs[cg_type]` each frame (`:233-242`), with no check that the master is still in the Power Gem or even on the field. A delayed hyper combo (`change_hyper`, `src/pl_team.c:1078-1124`) replaces his animation before the release frame, so the ball is parked in grow state. When Thanos comes back, any animation whose frames carry a negative `cg_type` (the steps of the tackle and the back dash, the LP frame) fires the launch branch, which is what the web-community entry says. In grow state the ball never calls `hit_work_set` (`shl36_00.c:326-330` is the fly state), so it is neither hittable nor damaging. `shl36_00_ofs[5]` has no range check (`:26-32`); the offsets for `cg_type` 0 is {0,0}, the fighter's own origin, which is "his pants". Confidence: high for the mechanism; the stored-up stacking (several balls) was not read.
- In our build: yes (no `#ifdef`), shown in round 1: Thanos's Power Gem and, right after its flash, a DHC into Ken's Shippuu Jinraikyaku; the big orange ball is not launched, it hangs where Thanos stood (growing) while Ken's hyper plays and goes when Ken's hyper ends. His later return and launch were not recorded.
- The mod today: nothing; no rule of system.md touches his shots on a delayed hyper combo.
- Fix idea: end the ball when the master is no longer in the move: in `shl36_00_head_grow`, `if( pl_w->routine_1 || !pl_w->be_flag || pl_w->act_st != N_SUPER || pl_w->pl_sp_type != pl36_sp_power ) shl36_00_end( ew, pl_w )`, and clamp `no` to 0..4. A ball cut off by a DHC then vanishes, as it already does when Thanos is hit. Touches only Thanos's ball.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md)): the Power Gem ball keeps waiting for a release frame that a delayed hyper combo cuts off; the local cure in the Fix idea stays an option.

### 36-G2 Counter bug: a chase after a counter (Joo's "Thanos15")
- What happens: "the opponent is moved by a counter, enabling chases (Doom, Thanos)." Joo's combo table marks "SJ > 大P > bubble ... Titan Crush" with a counter-bug chase.
- How: not given beyond the combo's notation.
- Sources: Joo combo table (lines 396 and 508).
- Versions in the sources: not stated.
- Cause: not found. "Counter" here is the counter-hit position, not a code term; no code was matched to it. Confidence: not found.
- In our build: not reproduced (rounds 3 to 5, 6 round-5 attempts; no recipe): the sources name no variable, input or move for the counter bug (the page gives only the notation `SJ > HP > bubble ... Titan Crush`). Read as the jump HP, the Death Sphere (`236+K`) as the bubble and Titan Crush (`236+P`), only the jump HP hits, the Sphere and Titan Crush never connect, and nothing moves P2 out of a hit (his x moves only inside the hit); P2's own counter tag after the first hit swaps his partner in with a jump of the point slot's `pos_x` and no chase state; the Alpha Counter after a guarded HP is an ordinary one (act 18 to 20, its own lunge), and nothing is left for the watch to read.
- The mod today: nothing.
- Fix idea: none until a recipe is known.
- Recommendation: **decide**: one source, no recipe. A test run is only worth it if the user has the exact input.

## Unblockables and guard breaks

### 36-U1 Gauntlet Reality (QCB+PP, written "214+PP") after a delayed hyper combo is unblockable at some distances
- What happens: a delayed hyper combo into a hyper cannot be blocked on its first hit at some distances ("Iron Man's Proton Cannon at all distances, Thanos 214+PP"). The defender cannot enter guard during the hyper's freeze; the partner that is delayed in keeps running through it.
- How: point character hyper (blocked), then delayed hyper combo into Thanos's QCB+PP against a defender in guard (code note's test plan).
- Sources: code-jasper "Unblockables from missing proximity guard, and unblockable DHCs"; the original list of unblockable DHCs.
- Versions in the sources: none; no `#ifdef` on the code path.
- Cause: the same as 34-U2: during the flash the opposing side does not run (`src/pl_main.c:187-192`; the hit list is empty while `game_stop`, `src/hit.c:41, 282`), every opposing fighter then gets `hit_stop = 10` (`src/hyper_ef.c:84-87`) and cannot start a guard (`pl_guard_req_ck`, `src/pl_act.c:960-976`, needs a free act); a defender already in `N_GUARD` stays guarded (`guard_ck`, `src/pl_dmg.c:577-600`). The delayed partner runs through the freeze (`stop_move_flag`). Gauntlet Reality, `com_reality` (`s_pl36.c:60`), is a hyper like the others, so the Thanos case follows from the general rule; nothing special to him was found. Confidence: high for the freeze, medium that Reality has a distance where its first hit lands inside the window.
- In our build: yes.
- The mod today: nothing.
- Fix idea: the system fix of 34-U2 (a short guard window at the end of the flash). Nothing character-specific.
- Recommendation: **keep** (the user, 2026-12-16): it stays unblockable (with [SYS-U1](../system.md), kept 2026-12-17).

## Infinites and loops

### 36-I1 Death Sphere (bubble) loop: HK, Death Sphere, repeat
- Loop: "HK, Death Sphere, HK, Death Sphere ... until tired or the opponent says 'stop being cheap'" (RAW64life, "Wine Killer"); "d.b + Roundhouse XX short Death Sphere" repeated (afroshouji, credit J. Christopher, edited by Michael Charlton); the "bubble infinite" of the Strider, Cammy and Storm guides (Heat Clarense). Joo measured "105 hits for 53" (to dizzy).
- Conditions: the guides give no corner or midscreen condition; the bubble traps the victim "helpless for 3 seconds", and the victim can mash out ("they can mash out, so be quick!").
- Sources: GameFAQs 7474 RAW64life, 8167 afroshouji, 22636 / 22878 / 23122 Heat Clarense; Joo system sheet; wiki Thanos.
- What ends it in the original: mashing out of the bubble; meter does not matter.
- Against PDS: the HK is a counted normal (kind 1, by hit row), Death Sphere is a counted special (kind 2); after 3 free uses each repeat strips a property, so the HK's hit stun is cut and the sphere, a travelling shot, no longer arrives while the victim is still in stun; the 22nd use deals 1%. The bubble's hold keeps what it does (a hold is not touched by the strip, system.md), so a single sphere still traps. Not infinite after about 7 passes.
- Recommendation: **covered**: PDS cuts it at the HK. A test run (HK into Death Sphere against the dummy, shots) would confirm where it breaks.

### 36-I2 "Infinite 1" in the original FAQ: j.HK, then dash, back+HK, LK
- Loop: "j.HK \/ (Dash, Back+HK, LK)" (Will Moose, 2001); no conditions or limits are given.
- Sources: FAQ (lines 561-562).
- Against PDS: j.HK and back+HK are counted rows; the LK is a counted row. The same strip applies. Not infinite.
- Recommendation: **covered**.

## Port-only

### 36-P1 Attacks did not come out in a team hyper with Thanos as the partner
- What happens: the official patch v1.0.2 notes say "Fixed an issue that caused attacks to not come out during Cross-Over Combination when Thanos is your partner."
- Sources: official MvC2 patch notes v1.0.2.
- In our build: not in our build as far as known (the notes belong to the remaster; the cause was not looked for). Thanos's team hyper picks `pl36_sp_power`, `pl36_sp_reality` or `pl36_sp_space` (`src/s_pl36.c:1570-1581`).
- Recommendation: **port-only**.

Infinites other characters perform on Thanos (Strider and Doom trap, Amingo's bubble push, Cable's grenade on a capture assist, the Maximum Spider chain with Spiral and Spider-Man) are on those characters' pages.
