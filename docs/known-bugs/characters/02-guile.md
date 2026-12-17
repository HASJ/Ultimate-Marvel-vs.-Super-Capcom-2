# Guile (02)

[6 items kept, 14 dropped as ordinary move properties, claims or system items. Sources: see ../sources.md]

## Glitches

### 02-G1 Blade lock (stuck Somersault Strike blades after an A2 snapback) and the team hyper trick
- What happens: after a snapback by assist 2, a triple-team super leaves three of Guile's blades stuck on the screen. They damage the opponent on contact; the player can walk, jump, taunt, tag and block meanwhile. They give the opponent the suki state for as long as they stay.
- How: Guile on point with the Alpha (anti-air) assist; snapback with assist 2 (QCF + A2); then the triple-team super (A1 + A2). The "Guile team hyper (Somersault Strike) trick" that the SuperCombo summary says was patched out of the American Dreamcast version is, by the code, this same glitch.
- Sources: FAQ (Will Moose 2001, "Guiles Blade Lock Glitch"); oocities warganic page, glitch 7 (Gilley); SRK thread 14348 (suki state from the blades, "DC/arcade only", "doesn't work on some versions"); EventHubs/SuperCombo summaries; `code-flint.md` "Guile blade lock glitch".
- Versions in the sources: "DC/Arcade" (web); US Dreamcast patched, Japanese Dreamcast, Xbox 360 and PS3 still have it (summary); the FAQ gives none.
- Cause: `pl_snapback_ck` (`src/pl_com.c:1276-1287`) leaves the attacker's `atck_level` at 2 after an A2 snapback; the snapback move does not reset it. The team hyper (`pl02_sp_unison`, `pl02_sp_gattai`, `src/s_pl02.c:2458-2497`) starts the Somersault Strike without setting the level. `shl02_06_init` (`src/shl02_06.c:39-94`) copies `atck_level` and reads `shl02_06_spd[ew->atck_level]` (`:88-90`), a two-entry table: index 2 is past the end. The speed read is garbage (near zero is the likely case), so the crescents never leave the screen or reach the floor, and `shl02_06_move` (`:97-114`) never ends them. Confidence: high for the path, medium for the stuck speed (the bytes after the table were not read).
- In our build: no. `#if BUILD_DATE >= 20000412` blocks set `atck_level = 1` in `pl02_sp_unison` and `pl02_sp_gattai` (`src/s_pl02.c:2464-2466, 2485-2487`), in `strike_ck` (`:188-190`) and in `strike_delay_ck` (`:278-280`). The Dreamcast build is 20000529; the arcade build (20000225) lacks them. `ports/CMakeLists.txt` lines 730 and 750.
- The mod today: nothing; the original fix is the only thing that closes it.
- Fix idea: for any build, clamp the index in `shl02_06_init` (`lvl = ew->atck_level ? 1 : 0`) and in `smr_spd[atck_level]` (`src/s_pl02.c:1269, 1361, 2038`); better, have the snapback restore `atck_level`. The same stale 2 would also break Ruby Heart (`shl13_00.c`) and Gambit (`s_pl28.c:1593`); see `code-flint.md`.
- Recommendation: **not in our build**: closed by the `BUILD_DATE >= 20000412` blocks. Residual risk: a delayed Crossfire Assault (`crossfire_delay_ck`, `:264-270`) sets no level; whether a stale 2 can reach its crescent (`shl02_06_set( pl_w, 2 )`, `:2059`) was not traced. A test run (A2 snapback, then delayed Crossfire) would settle it.

### 02-G2 Persistent, stacking Flash Kick (Somersault Strike) projectiles
- What happens: the Flash Kick super's projectiles stay on screen at the bottom with active hit boxes; "repeating adds more, enough repetitions slow the game heavily".
- How: no trigger in the 2021 report; the 2025 report calls it "tricky to set up".
- Sources: EventHubs 2021-04-01 (Jmcrofts, "Persistent stacking Guile Flash Kicks"); EventHubs 2025-08-12 (Khanage's video).
- Versions in the sources: patched out of the Western Dreamcast release and the 2024 collection; present in the arcade and (by implication) Japanese Dreamcast versions. This is exactly the `BUILD_DATE` split of 02-G1.
- Cause: the same as 02-G1 (my reading; the notes did not link them): crescents with an out-of-range speed are never ended, and each strike spawns three more, which fills the work pool and slows the game. Confidence: low (the link is a reading, not a trace).
- In our build: no, for the same reason as 02-G1.
- The mod today: nothing.
- Fix idea: as 02-G1.
- Recommendation: **not in our build**: closed with 02-G1 by the `BUILD_DATE >= 20000412` blocks.

## Unblockables and guard breaks

None documented. Three claims were dropped (see the end).

## Infinites and loops

### 02-I1 Back-breaker, d+C, Launcher, repeated
- Loop: "do that with Guile's own grab move, (press D) which is a devastating back breaker ... Immediately hit them with a d+C, then Launcher. Repeat the whole button chain combo again and again until your opponent croaks."; repeating part: d+C, Launcher after the grab's knockdown.
- A second version, with crouching normals: `Crouching LK > crouching HP > jump LP > MP > Backbreaker > OTG crouching LK > crouching HP > repeat` (repeating part: the OTG crouching LK, crouching HP, the jump-in and the Backbreaker again). The author calls it "Admittedly an infinite" but does not use it, since "you can roll out of it".
- Conditions: aerial grab (D) to a knockdown, then d+C and a Launcher. Corner or midscreen not stated. The opponent can roll out before the OTG hits.
- Sources: GameFAQs 14001 bahmat (Arcade and Dreamcast move list, 2000), "possible infinity combo"; GameFAQs 7977 Mysterious M (lines 617-621, not tested by the author).
- What ends it in the original: the opponent rolling out before the d+C.
- Against PDS: d+C and the Launcher are normals counted per use on the victim; the throw itself is not counted. Three free loops, then the hit stun is cut (4th to 6th) and the 7th ends grounded hit stun at once. The air throw resets the OTG count (system rule), so only PDS limits it. The 22nd use frees the opponent in any case.
- Recommendation: **covered**: PDS ends it by about the 7th loop.

### 02-I2 Air throw and OTG relaunch
- Loop: "sj. WP, WK, WP, WK (short pause), f + RK, (otg) >>Somersault Strike"; repeat: "(otg) C.WK, C.FP will result in a re-launching."
- Conditions: after a super jump air combo; the air throw (f + RK) sets the opponent on the ground in front of Guile. Corner, midscreen and assists not stated.
- Sources: GameFAQs 7533 Dane Miner, combo 4a (not called an infinite).
- What ends it in the original: "until they break the air throw, or tech roll after hitting the ground."
- Against PDS: the air normals, c.WK and c.FP repeat and are counted; the throw is not. Same count as 02-I1.
- Recommendation: **covered**.

### 02-I3 Joo's loop Guile14 (corner Sentinel)
- Loop: "(↓小Ｐ←大Ｐ＞ソニック＞Ｄ＞ＮＪ＞小Ｐ↑中Ｋ大Ｐ)＊Ｎ" = (crouching LP, back+HP > Sonic Boom > air dash > NJ, LP, up-MK, HP) xN; stun value 150. Repeating part: the whole bracket.
- Conditions: the target is Sentinel in the corner (Joo's confirmed target).
- Sources: Joo's loop table (47 loops by 33 characters).
- What ends it in the original: not stated.
- Against PDS: crouching LP, back+HP, Sonic Boom (counted per `pl_sp_type`), and the air normals each repeat once per loop; with three free uses and the hit-stun cuts after, the loop breaks by the 7th pass. Reverse beat allows each normal once per string, and the air dash and jump start a new one.
- Recommendation: **covered**.

## Quirks

### 02-Q1 Crossfire Assault: a changed opponent frees Guile into a fall
- What happens: if the opponent dies or changes (tags) during the air Crossfire Assault, Guile can move while falling. Joo: "a move that depends on the flag set by a change in the opponent".
- How: air 236KK, then the opponent dies or tags.
- Sources: Joo (item 54, "U. Guile").
- Versions in the sources: not stated.
- Cause: `crossfire_catch` (`src/s_pl02.c:1924-1979`) compares `target_w->pl_type` with the type stored at the start (`lw->em_type`, `:1839`); on a difference it zeroes his speeds and calls `pl_jump_ret` (`:1931-1937`). Confidence: high. Note the test is by character type only: a KO that brings in the same character, or a tag to another copy of the same character, would not trigger it.
- In our build: yes. No `BUILD_DATE` block.
- The mod today: nothing. Counter-tag is refused while the fighter is held.
- Fix idea: none needed; also release `catch_w` here if it is still set.
- Recommendation: **keep**: a deliberate exit that stops Guile from hanging in the air.

## Port-only

None documented.

## Dropped (for the record)

Ordinary move properties: Crossfire Assault being blocked about a third of the time (its dash hit is blockable and only a hit that catches continues, `crossfire_dash`, `src/s_pl02.c:1879-1905`); Crouching Roundhouse's second kick (a changed property); the air throw that lets Guile keep attacking; the Somersault assist projectile; the air Somersault that cannot be charged; the kick throw that cannot be rolled out of (wiki, twice); Joo's low-altitude cells, Crossfire Assault sheet data and suck-in notes; cross-up on the alpha assist. Claims and system items: Iceman's assist beam after a jump-over (a cross-up with an assist); Sonic Hurricane after a ground combo "unblockable" (untested claim); Somersault Strike after the air backbreaker "unblockable" (an OTG hit, which is unblockable by the system rule). Pointers: Gambit's Cajun Strike sent off screen by Guile's anti-air assist (Gambit's page).
