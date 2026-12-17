# Captain America (0b)

[5 items kept, 9 dropped as ordinary move properties, tables or false claims. Sources: see ../sources.md]

His code is `src/s_pl0b.c`, with the shield in `src/shl0b_00.c`. The only `BUILD_DATE` block in it is the Final Justice one (`s_pl0b.c:2264`, item 0b-G1). The mod has no balance file for him, and `docs/balance/system.md` does not name him.

## Glitches

### 0b-G1 Final Justice: a hyper cancel after the first hit leaves the opponent hanging in the air
- What happens: the opponent stays in "suspended animation" in mid-air, "frozen til time runs out". The FAQ and a fan page compare it with the MvC1 Venom and Spider-Man freeze. The guide author says to use it only against the computer. Joo calls it "a hang" and describes the same state: the opponent is fixed at one height for 1 frame, and if the move ends in that frame the opponent cannot move and the move cannot end.
- How: the FAQ: "Do a Final Justice DHC into another super after the initial hit and as they are falling towards his waist." The guide (Ryu's Shinkuu Hadouken, found April 2000) cancels as the body goes down from the first ram.
- Sources: FAQ (Will Moose 2001, "Final Justice Glitch"); warganic fan page, glitch 6 (MEGAmorphG); GameFAQs 7546 (JChristopher); Joo's system sheet, item 12 and the glossary ("Captain America Final Justice hang").
- Versions in the sources: the fan page says DC and arcade; the FAQ, the guide and Joo do not say.
- Cause: found as a candidate (confidence low, `code-garnet.md`). `justice_dash` (`src/s_pl0b.c:2179-2201`) sets the victim to `catch_type = 17` in the air. `justice_em_land` (`2242-2268`), run every frame of the carry, waits until the victim has fallen to a height above the floor, then zeroes the victim's speed and acceleration. Type 17 runs `caught_blow_fly` (`src/pl_main.c:2309`), which neither moves nor lands a victim that is in the air with no speed. Only Captain America's next step, `justice_hit_init` (`s_pl0b.c:2328`), takes the victim over (`pl_ef_catch_set`). The hyper cancel (`change_hyper`, `src/pl_team.c:1078`) removes him in between, and `catch_ko_ck` (`src/pl_dmg.c:2525-2533`) frees only victims of catch type 0 or 13, so a type 17 victim stays `PL_CAUGHT` with `catch_w` pointing at a fighter that is gone. The hole is one frame wide, not the "falling towards his waist" window the sources describe; another path may exist. Joo's text (a 1-frame fix at a height, then "the punch has not begun") fits the frame the candidate finds.
- In our build: not as read. The Dreamcast build (`BUILD_DATE=20000529`) calls `justice_strike` on the same frame as the zeroing (`s_pl0b.c:2264-2266`), so there is no frame between the freeze and the take-over. The arcade build (`20000225`) has that frame. The comment in the code says the next step starts on the landing frame "from the European disc on", so this was fixed after the first discs. The sources cannot tell us which disc they used.
- The mod today: nothing changes this. The mod's hyper cancel rules do not look at catch types.
- Fix idea: in `catch_ko_ck` (or in `change_hyper`) also release a victim of catch type 17 or 18 whose catcher leaves, and give it gravity again. It touches every hyper cancel out of a throw.
- Recommendation: **decide**: the code reads as not in our build; a test run settles it (Final Justice, then a hyper cancel on the landing frame; read the victim's `catch_type`, speed, `routine_1`). If the Dreamcast build also hangs, the candidate is wrong or incomplete.

## Unblockables and guard breaks

None documented.

## Infinites and loops

None documented. No source lists a combo infinite for him: the SuperCombo wiki page has none, Joo's 47 loops do not include him, and GameFAQs 8167's table says "no". Infinites other characters do on him are on their own pages (Nash's Joo loop needs a crouching Captain America and is on Nash's page; Dan's photo rumour is on `23-dan.md`).

## Quirks

### 0b-Q1 Hyper Charging Star takes every hit, supers included, while he holds the shield
- What happens: "It grants invincibilty to anything, and I do mean ANYTHING, even most Supers." At close range supers do nothing to him; at the end of the screen the author's super cancels theirs with no block damage. A blocked Hyper Charging Star "pushes Cap away from you". The wiki says only the startup and the forward direction are invincible and that the dash can pass projectiles "if you have your shield".
- How: block an attack, then do the Hyper Charging Star (down, down-forward, forward, kick: `qcf+K`; `s_pl0b.c:68`); it "can be brought out from a block".
- Sources: GameFAQs 14001 (bahmat); SuperCombo wiki, Captain America; Joo's system sheet, item 11.
- Versions in the sources: not stated.
- Cause: found (confidence high). While the shield is in his hand and the dash runs, `hcharge_dash_guard` sets `guard_flag = -1` (`s_pl0b.c:2837-2841`). `pl_damage` asks `pl0b_shield_guard_ck` before anything else (`src/pl_dmg.c:219-223`); with flag -1 it accepts any hit, hypers included, divides his speed by 2 (or sets it to 5 when it is already slow) and takes the `armor_guard` path (`s_pl0b.c:3398-3419`): no damage, no reaction. Without the shield (`shield_st` not 0) the check returns 0 and he is hit as anyone is, so the wiki's "if you have your shield" is right and the guide's "anything" holds only with it. `pl0b_main` clears the flag as soon as he is out of the move (`s_pl0b.c:301-311`), which matches Joo's "as long as the motion continues". It runs before the guard and PDS code, so neither sees these hits.
- In our build: yes.
- The mod today: nothing. PDS does not count a hit that the shield takes.
- Fix idea: none needed; the shield's absorb is written on purpose (the comment says it works "as the armour does in s_pl22").
- Recommendation: **keep**: it is the move's design; only the guide's wording is too wide.

### 0b-Q2 Charging Star with the shield takes non-hyper hits and passes shots
- What happens: the Charging Star's guard lasts as long as the dash motion continues; with the shield it goes through projectiles (wiki).
- How: Charging Star (`qcf+K`) with the shield in his hand.
- Sources: Joo's system sheet, item 11; SuperCombo wiki.
- Versions in the sources: not stated.
- Cause: found (confidence high). `charge_dash_guard` sets `guard_flag = 1` (`s_pl0b.c:1797-1801`); `pl0b_shield_guard_ck` then returns 0 for hyper hits (`A_HYPER`, line 3406) and divides his speed by 4 for the others. Same function and same exit as 0b-Q1.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**.

### 0b-Q3 Hyper Stars & Stripes may cross up underneath the opponent mid-juggle
- What happens: "The Hyper Stars & Stripes may sometimes cross-up underneath the opponent in the middle of the juggle at the second loop", so the opponent lands behind him and can counter.
- How: not stated; the guide's combo o4.
- Sources: GameFAQs 8167 (afroshouji).
- Versions in the sources: not stated.
- Cause: not found. His fall (`stars_fall`, `s_pl0b.c:1553-1575`) moves by fixed tables with no check against where the opponent is, and `pl_dir_set` turns him only by position at the start. Round 4 agrees: `stars_rise` and `stars_fall` read only their tables and `disp_dir`, never the opponent's x, and `pl_stand_ret` (called when the landing animation ends) turns him back to face P2. The cross-up is where P2 is, not a rule in the move. Confidence: medium.
- In our build: yes, shown in round 4 with P2 held in the air off the wall (`pos:-100:-40:40`, Hyper Stars & Stripes, 623+PP): hits carry P2 forward, Captain America passes him once he leaves the ground, lands about 170 beyond him and turns round, so P2 lands behind him. This is not the guide's corner combo: in the corner the wall holds P2 and he lands on his own side (rounds 3 and 4).
- The mod today: nothing.
- Fix idea: none until a run shows where the facing flips.
- Recommendation: **decide**: needs a test run (the o4 combo; log the opponent's side at the second loop).

### 0b-Q4 Bison's Psycho Crusher against an assist Captain America: the shield moves and hits nothing
- What happens: "call captain america then do a psycho crusher right when captain america throws the shield and you'll see the shield will be the only moving thing that won't even hit the opponent."
- How: call Captain America as an assist; Bison's Psycho Crusher at the moment of the shield throw.
- Sources: SRK thread 14340, post 5 (System_1, 2005-11-11).
- Versions in the sources: not stated. One player's post, not confirmed by anyone.
- Cause: not found. The post may mean the hyper, whose freeze would stop everything but the shield; not traced (confidence not found).
- In our build: yes, shown in round 2: Captain America's alpha assist (Shield Slash) and Bison's Psycho Crusher 24 ticks later, as the shield is thrown: the flash freezes the screen and the shield flies past the crusher and hits nothing (only the crusher's 6-point steps); called 0, 14 or 34 ticks apart the shield does hit. The cause is still not found.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: needs a test run, and the Bison page (`26-m-bison.md`) may hold the same post.

## Port-only

None documented.
