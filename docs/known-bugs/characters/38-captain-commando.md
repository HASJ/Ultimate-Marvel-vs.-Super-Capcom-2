# Captain Commando (38)

[7 items kept (2 glitches, 1 unblockable and guard break, 3 infinites and loops, 1 quirk), 11 dropped as ordinary move properties, CPU-only habits or notes with no recipe (Captain Sword hitting once on a grounded opponent, Shou's hit missing at distance, the Sword phasing through opponents, Captain Storm rising high in Joo's sheet, Storm cancelled by a quick strike, the CPU launcher at point-blank, the early Sword cancel that gives the flying screen and loses the delayed hyper combo, Joo's lightning bounce and clash notes, the anti-air assist pointers for Storm and Dhalsim, the victory Captain Corridor repeated after the match), 0 port-only. The "Kick Throw glitch from MvC" line is the same item as 38-G1. Sources: see ../sources.md]

## Glitches

### 38-G1 Psycho Drain: the HK throw keeps draining while you mash
- What happens: "Captain Commando will continue to drain the life out of your opponent until you stop mashing. This will not work if your opponent counter mashes." (FAQ). The guides say "you can drain all of your opponent's life"; the wiki "up to 100%"; Joo "perpetual throw by lever mashing (unconfirmed)", 143 damage in his test, "limited to 32 damage in the Collection". Another guide says "he still has the Kick Throw glitch from MvC, only it is now also doable on a human opponent."
- How: throw with HK (sometimes HP, per one guide), then mash buttons and spin the stick.
- Sources: FAQ (Will Moose, 2001, "Psycho Drain Glitch", lines 709-716); GameFAQs 7603 Kao Megura (credit Mr. Ken Faced), 7272 Robert Iu (arcade); SuperCombo wiki Captain Commando (Throw, Kick); Joo system sheet 2 (item 79, data_mashing); code-slate "Captain Commando 'Psycho Drain'".
- Versions in the sources: the FAQ gives none; Robert Iu names the arcade. The code differs: the arcade build (`BUILD_DATE` 20000225) has no cap, ours (20000529) has one.
- Cause: the kick throw is `catch_no` 2 (`pl38_catch_ck`, `src/s_pl38.c:2065`; `pl38_catch_set`, `:2139-2158`). The hold `nml_k_catch_hold` (`:2380-2409`) takes 1 vital for each pass of its animation (`vital_add_dmg2( catch_w, -1 )`, `:2397`) and keeps going while `timer0` stays above 0; every press by the thrower raises `timer0` (`catch_renda_ck`) and every press by the victim zeroes it (`hold_renda_ck`, `:2393`), which is "stops when the victim counter-mashes". In the arcade build the mash count never stops; in ours `timer1 = 120` is loaded at the throw (`:2153-2155`) and counts down in the hold: the thrower's presses count only while it runs, and when it reaches 0 both timers are cleared and the throw ends (`:2385-2389`). So the drain is at most the passes made in 120 frames. Confidence: high. Open: the exact frames per pass (not measured).
- In our build: no for the endless drain (the 120-frame cap is the fix). The drain itself stays.
- The mod today: nothing changes the drain; the 1 vital per pass is on the 200 bar (about 0.5% each).
- Fix idea: none needed.
- Recommendation: **not in our build** (a cap exists); a measurement of the damage in 120 frames would settle the "all of the bar" claims.

### 38-G2 The anti-air assist hits twice when a hyper flash starts on the frame it hits
- What happens: if the hyper flash starts on exactly the frame an assist hits, that assist hits twice (double damage); the code note names Commando's anti-air assist.
- How: Commando's anti-air assist (Captain Kick, `pl_personal` 2) connects with a point, and a hyper flash starts on the same frame.
- Sources: code-jasper "Super Flash glitch".
- Versions in the sources: not stated.
- Cause: not found. The assist calls `pl38_sp_assist` (`src/s_pl38.c:2498-2516`), which sets the special for `pl_personal` 2 to `pl38_sp_kick` and enters `N_SPECIAL`; the kick is a multi-hit move (`sp_kick`, `:1768`). The flash empties the hit list and freezes the fighter (`src/hit.c:41, 282`), but how a second hit comes out of the same frame was not found. Confidence: not found (a candidate would be `HIT_RESET` re-arming the kick's hit on the first frame after the freeze; not read).
- In our build: not reproduced (rounds 1 to 5, 6 round-5 attempts): the flash swept one tick at a time across the kick's hit tick (P1's flash and P2's, Magneto's Shockwave, all three assist types, P2 standing, jumping or held 70 up): the hit either lands the tick before the flash or is moved to after it, one hit of 16 with `dm_hit_cnt` 1, never doubled; two Commando assists give two hits (16 and 12), each once. `hit_ck0` and `hit_work_set` do nothing while `game_stop` is set (`src/hit.c:41,282`), so no phase leaves the hit pending and registered together; the gate for a kick hitting again is the attacker's `hit_flag` (`hit_ck_side`, `src/hit.c:64`): cleared by hand it re-hits at once (four hits in 7 ticks), and the flash path does not clear it.
- The mod today: since 2026-12-25 the gamma assist is Hoover's missile (`sp_hoover`, `src/s_pl38.c`), so the kick is no assist any more.
- Fix idea: none until the cause is known.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G7](../system.md)): the assist's double hit on the flash frame stays.

## Unblockables and guard breaks

### 38-U1 Guard break after a blocked jump: anti-air assist, helper or Genity
- What happens: block a jump attack, then hit the defender as the block stun ends and the jumper has no air action left. The sources list "Cyclops/Commando anti-air assist, launcher" (ReCharredSigh), a helper (Strider, Jill or Captain Commando) as the blocker leaves block stun (Iceman: "an exploited glitch in the game engine"), and "snapping an opponent out and calling Genity as they come in can guard break them" (wiki).
- How: make the opponent block a jumping hit at the peak of a normal jump, wait for the block stun to end, call the assist (or Genity) and follow up.
- Sources: GameFAQs 14578 ReCharredSigh (credit Derek Daniels, Dan Thompson, John Choi, Shoryuken.com), 10322 Iceman; SuperCombo wiki Captain Commando (Strengths).
- Versions in the sources: not stated.
- Cause: the original "one air action" rule: a spent jump attack made `jump_guard_ck` refuse the air guard, and an incoming fighter could not guard in the first frames. The mod changed both: `jump_guard_ck` always returns 1 (`src/pl_act.c:1041-1045`) and an incoming fighter, a snapped-in one included, gets 8 frames of auto guard (`pl_entry_land_ck`, system.md, Guard). Confidence: high.
- In our build: no for the air action; the block stun itself stays.
- The mod today: covered by the air-guard and the incoming-guard rules.
- Fix idea: none.
- Recommendation: **covered**.

## Infinites and loops

### 38-I1 Captain Corridor cancelled into Captain Sword, repeated twice after the flying screen
- Loop: "beware of a captain corridor, because it WILL be cancelled into Captain Sword for big damage, plus the flying screen effect meaning he can actually repeat it twice since you're on the ground and he dashes in for an OTG" (Heat Clarense). The counter is to mash, which "will make your character get up faster"; "you can't roll after the flying screen effect".
- Conditions: the flying screen from the Corridor; the opponent on the ground; the Sword as the OTG.
- Sources: GameFAQs 22636, 22878 and 23122 Heat Clarense.
- What ends it in the original: the second pass (it is not called an infinite) and meter.
- Against PDS: the Corridor's hits are counted (kind 2, a special); the Sword is a hyper and never counted (`pl_pds_on_hit` skips `A_HYPER`, `src/pl_pds.c:383`), but it costs a level of meter each time. Bounded by meter.
- Recommendation: **keep**: a big-damage combo, not an infinite.

### 38-I2 Dash in, normals, flying mummy (QCF HK) on block, repeated
- Loop: "dash in - LP, LK, HK xx flying mummy (QCF+HK) ... if the person or computer blocks, dash in and repeat over and over" (8306 Joseph Christopher, Crowd-Pleasers); "there is no (or only a millisecond) of lag time".
- Conditions: the opponent blocks. No limit stated.
- Sources: GameFAQs 8306 Joseph Christopher.
- Against PDS: nothing, since only unguarded hits count; chip and guard damage limit it, and the opponent can push-block or jump. The mod's Commando changes (captain-commando.md) do not touch the mummy.
- Recommendation: **keep**: a block string, like 34-I3; a decision on block-stun traps is the user's.

### 38-I3 Spider-Man: Captain Fire, then Captain Corridor on his Hyper Jump (CPU only)
- Loop: "stand at the far end of the screen and fire a Captain Fire; this causes Spider-Man to block it and Hyper Jump towards you; move back one step and, the moment he lands, throw a Captain Corridor just before he recovers; repeat until Spiderman croaks." The guide: "do not try this against HUMAN foes".
- Conditions: the computer Spider-Man only.
- Sources: GameFAQs 14001 bahmat (the Abyss lines of the same guide are ignored).
- Against PDS: the Corridor is a counted special, so each repeat loses more; the computer's habit is not code to fix. A human does not do it.
- Recommendation: **keep**: CPU behaviour (the computer's answer table), no change for a human.

Doom with Commando as the assist ("SJ.Roundhouse, air dash up, call Commando, flight, two Photon Shots, repeat", ReCharredSigh, from dragonkahn's Doom FAQ) is on Doom's page.

## Quirks

### 38-Q1 Captain Storm's helpers strike from a random starting spot
- What happens: "the properties after the first Captain Storm can change randomly": the combos o2 and o6 of the guide work only in the right corner and fail or place the opponent out of the corner on the left.
- How: not given beyond the combos.
- Sources: GameFAQs 8167 afroshouji (lines 1289-1295; the author does not know the cause).
- Versions in the sources: not stated.
- Cause: each helper's strike picks a start offset out of four with `Rnd() & 3` (`shl38_01_atck_set`, `src/shl38_01.c:440-454`, table `shl38_01_atck_ofs`, rows by helper type), flips its x by the facing, and flies in from there: with the random pick, the helper's path and the hit's push change from run to run. Confidence: high for the random pick; the effect on each combo was not traced.
- In our build: yes.
- The mod today: nothing; captain-commando.md changes the Storm's rush (236KK) and the helper calls, not this table.
- Fix idea: none; if the randomness is unwanted, fix `Rnd() & 3` to one row.
- Recommendation: **keep**: part of the move; one random pick, the same in the original.

## Port-only

None documented.

Infinites other characters perform with Commando as the assist (Doom's trap, Dhalsim's air loop ending, Gambit's Trick Card, Strider's bird) are on those characters' pages.
