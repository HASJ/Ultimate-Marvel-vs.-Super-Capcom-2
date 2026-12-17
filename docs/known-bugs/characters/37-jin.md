# Jin (37)

[9 items kept (2 glitches, 2 unblockables and guard breaks, 4 infinites and loops, 1 quirk), 23 dropped as ordinary move properties, version differences with the first game, tests without a recipe or items that belong to other characters (the Dynamite hit count, armour hurtboxes and the assist's invincibility, Dynamite OTG charge, the Cyclone cancel hint, MvC1 combos that no longer link, Cyclone Kick hits, Cyclone cross-up, Cyclone's invincible victim, Blodia Punch's flying screen, Vulcan not mashable, Joo's barrel bug, the float sheets, the limiter-release test, the corpse note, the Saotome Crush drain bug, abnormal hurtbox, fire normals, the corner triple option, the 2MK/5MK/j.HP notes, no medium-into-heavy cancel, the Juggernaut team order, the team hyper whiff, the victory taunt repeated after the match), 1 port-only. Sources: see ../sources.md]

The taunt (37-I1) is the one real bug here. Its first sentence in the sources, "taunts usually deal no damage, the exceptions being Jin's and Chun-Li's", is a property: the hit exists, the loop is the bug.

## Glitches

### 37-G1 Saotome Shine starts at an unscaled vitality number (the sources disagree on the trigger)
- What happens: at low life as the last fighter he glows, becomes hard to launch and powers up once a round. The sources give three triggers and effects: "both partners KO'd and Jin at about 20% life, a significant increase in power, cannot be launched unless the launch starts with a combo" (guide 7337, "rage mode"); "last character on the team, low health, invincible for a bit, super armour until he dies; the exact range is unconfirmed" (wiki, "Saotome Shine", about 30%?); "super armour: cannot be launched by single hits" (guide 7478, "Golden Armour").
- How: lose the two partners and drop low.
- Sources: GameFAQs 7337 Bantam13, 7478 Mysterious M; SuperCombo wiki Jin ("Saotome Shine"); wiki Rogue's Power Drain table ("Super Armor: Jin in desperation mode").
- Versions in the sources: not stated.
- Cause: `pl37_main` (`src/s_pl37.c:267-286`) starts it when `vital_new <= 50`, the fighter has been KO'd twice on the side (`vs_sys_work.ko_cnt[pl_no] >= 2`), he is on the ground and free, and he is the point (`team_no` 0). The 50 is a literal. The original game's vital was 144, so 50 was 34.7% of the bar; this mod's `VITAL_MAX` is 200 (`include/pl_work.h:6-9`, `VITAL_PART( n )` scales the original numbers), so the same literal is 25%. Other low-life rules use `VITAL_PART` (`src/ef12.c:645`, `src/pl_com.c:1200`), Servbot's smoke literal 32 does not (see 3a-G3). The first guide's 20% and the wiki's 30% are guesses around the original 34.7%. Confidence: high for the literal and the scaling; the effect list of the sources was not read in the code.
- In our build: yes, shown in round 3: Jin at 50 of 200 vitality with `ko:1:2` goes into Saotome Shine at once, while at 69 (what a scaled `VITAL_PART( 50 )` would give) nothing starts; so the trigger is the literal 50 of the 200 bar, as 25% instead of the original 34.7%.
- The mod today: nothing (the literal predates VITAL_MAX).
- Fix idea: `if( pl_w->vital_new > VITAL_PART( 50 ) ) return ;` (69 on the 200 bar). Touches only Jin's trigger.
- Recommendation: **fix**: the user's own scaling rule (system.md, vitality) applies; the number was missed.

### 37-G2 Blodia Vulcan follows the screen view and has a random element (Joo)
- What happens: Joo's sheets: "affected by screen movement: when the opponent's off-screen HC moves the view to them, Vulcan follows"; "guides to a very high place if the opponent is visible"; listed under random-element moves.
- How: not given.
- Sources: Joo skill and system sheets (random element line 281; AD. Jin item 72; screen-view moves line 410).
- Versions in the sources: not stated.
- Cause: not found; the Vulcan's code (`sp_vulcan`, `src/s_pl37.c:1871`) was not read for the view reads. Confidence: not found.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until the case is known.
- Recommendation: **keep**: a design oddity with no recipe; ask for a test run only if the user wants the screen-view case measured.

## Unblockables and guard breaks

### 37-U1 Follow-ups after Blodia Punch (and after any knockdown) cannot be blocked
- What happens: "after a knockdown (or a launch that puts the victim on the ground), the follow-up attack is unblockable; the only way to avoid it is a rolling escape." Jin's Blodia Punch is one of six examples. The wiki adds that the Punch's final hit gives a flying screen (so no delayed hyper combo out) and its knockdown can still be hit and mashed out of.
- How: Blodia Punch, then a follow-up on the knockdown.
- Sources: GameFAQs 10193 swidly (John Malone); SuperCombo wiki Jin (Blodia Punch).
- Versions in the sources: not stated.
- Cause: a fighter on the ground in the down state cannot start a guard: guard entry is made from free acts only (`pl_guard_req_ck`, `src/pl_act.c:965-980`), not from `STANCE_DOWN`. A lead for the beam itself (not in the sources): the Blodia beam, once it hits, skips `hit_work_set` for 8 frames (`shl37_02_run`, `src/shl37_02.c:163-170`, `timer0 = 8`) at 20 dots a frame, so a defender behind a first victim (an opposing assist) sees no attack out for those frames (`em_atck_out_ck`, `src/pl_act.c:1083-1095`) and its pre-guard drops (`act_guard_hold`, `src/pl_main.c:1012-1080`). That would make the Punch unblockable on a point character standing behind a hit assist. It was read, not run. Confidence: high for the knockdown rule, low for the beam gap.
- In our build: yes (the rule), shown in round 1 for the hyper follow-up: Jin's Blodia Punch knocks Ryu down and he holds back from the moment he lies; the Blodia Vulcan's hits land as he gets up, since a downed fighter cannot start a guard (the Punch itself was blockable). The beam gap is unknown.
- The mod today: nothing. The mod gives a getting-up fighter and an incoming fighter 8 frames of auto guard, not a downed fighter (system.md, Guard).
- Fix idea: for the beam gap, keep the beam registered every frame (draw `hit_work_set` outside the 8-frame skip, with the re-arm moved elsewhere) or give the defender the guard for the gap. The knockdown rule is a design rule of the game, not a bug.
- Recommendation: **fix** (the user, 2026-12-16) (F28): the beam gap is closed, so the Blodia beam keeps its hit registered every frame and a defender behind a hit assist keeps its guard; one test run first to see the gap. A fighter lying down still cannot guard a hit on the ground, which is the game's rule for everybody; the mod already gives a getting-up fighter 8 frames of auto guard.

### 37-U2 Blodia Vulcan and Saotome Cyclone: unblockable against a super jump, and in the window after the flash
- What happens: the Vulcan "is UNBLOCKABLE if you're super jumping above him" (Hayato FAQ); it "will more than likely hit you if you super jump (might be a glitch)" and guard-breaks a normal jump (Heat Clarense); "there seems to be some frame of jumping animation where this move just cannot be blocked" as the opponent returns to the ground after a super jump (Mysterious M); a reader's "unblockable gatling gun super against a super-jumping opponent". For the Cyclone, "the first hitbox is post-flash unblockable; later frames can be blocked", and "it cannot be escaped by a super jump".
- How: Vulcan (QCB+PP) as a defender is above or landing from a super jump; Cyclone (QCF+LK+HK) in a delayed hyper combo. Two more lines from GameFAQs 7999: Jin, "although off screen, is considered to be in the same location as where he began the Hyper Combo", so the opponent "often finds himself blocking the wrong way when they land from a Super Jump"; and the Cyclone against a jumper crossing over: "They often block the wrong way, and I think that it may be unblockable in some situations!" (the author's belief, untested). Both fit the direction rule below (the defender's block key is read against Jin's work position, `pl_air_guard_req_ck`, `src/pl_act.c:985-996`), if his x stays near the start point while he is off screen; that was not read.
- Sources: GameFAQs 57829 Hayato FAQ, 8306 Joseph Christopher (reader letter), 23122 Heat Clarense, 7478 Mysterious M; GameFAQs 7999 Isao (lines 532-535 and 553-559); SuperCombo wiki Jin (Cyclone).
- Versions in the sources: not stated.
- Cause: two. The flash: the defender cannot start a guard during the freeze and the 10 frames of hit stop after it (see 34-U2). The air: `pl_air_guard_req_ck` (`src/pl_act.c:985-996`) picks the guard direction from `pos.x > target_w->pos.x`, while the hold that keeps it, `pl_guard_dir_ck` (`:1063-1078`), uses `>=`. With a jumper exactly above the target (equal x) the two disagree: the key that starts the guard is not the key that holds it, so the guard starts and is released, or never starts, on that frame; that fits "one frame of the jump animation where it cannot be blocked". Air guard also needs an ATK frame on a registered work (`em_atck_out_ck`), and fliers never air guard (`fly_flag`, `:990`). Confidence: medium for the flash; low for the equal-x hole (read, not run).
- In our build: yes for the flash, shown in round 3: Jin's own Saotome Cyclone against a Ryu who holds back only from inside the flash; he gets `hit_stop` 10 at the flash's end and cannot enter guard, the first hit takes him standing (act 0, then 32, 200 to 196) and the tornado carries him up, while with `guard:1` or back held from the start it is guarded. The air half is smaller than in the original, since `jump_guard_ck` always allows the air guard (`:1041-1045`, system.md Guard), but the direction mismatch is unchanged.
- The mod today: nothing for either.
- Fix idea: use `>=` in `pl_air_guard_req_ck` (one character, every fighter) and the system fix of 34-U2 for the flash. The air change touches every air guard.
- Recommendation: **fix** (the user, 2026-12-16) (F28): the equal-x case is closed by making `pl_air_guard_req_ck` use `>=` as `pl_guard_dir_ck` does, after the test run the item asks for. The flash case is kept (the user, 2026-12-17, with [SYS-U1](../system.md)): the Cyclone's first hit in the window after the flash stays unguardable.

## Infinites and loops

### 37-I1 Taunt loop: "Press Start once and mash like crazy"
- Loop: the FAQ's "Infinite 1: Press Start Button once and mash like crazy"; Joo lists "Jin taunt" in the opening of "bug combos". Jin's taunt "catches fire" and "will cause considerable damage if the opponent lands on you while you perform it" (guide 7337); the wiki: "if you mash he turns red and spawns a flaming hitbox on the back of his neck".
- Conditions: the FAQ gives none. Joo: the fastest result needs the input by frame 41, the command takes at least 106 frames. On our Dreamcast build the taunt is Start with LK (`pl_chouhatsu_ck`, `src/pl_com.c:1386-1389`); the arcade takes Start alone.
- Sources: FAQ (Will Moose, 2001, lines 381-382); GameFAQs 10322 Iceman (taunt exceptions), 7337 Bantam13; SuperCombo wiki Jin; Joo skill sheet (lines 325, 473); code-slate "Jin infinite 1 (taunt)".
- What ends it in the original: nothing but the player letting go.
- Cause: `chouhatsu_charge` (`src/s_pl37.c:2722-2769`): every 60 frames with 8 new attack-button presses he goes up a level (max 3); the 60-frame timer and the press count are reloaded whatever the level (`:2754-2755` sit outside the `charge_level < 3` branch), so at level 3 the taunt never ends while he keeps mashing. Level 3 is the animation `Char_Extra 7` (`data/char_37.c:2437-2471`), which carries an attack frame (box 75) and a `cg_type` on every 5-frame pass; each pass runs `HIT_RESET` (`:2729-2733`), re-arming the hit (`pl37_at_chouhatsu`, `data/hit_dt37.c:119`: damage 8, knock-off, hit stop 10) every time. Reaching level 3 takes about 3 seconds (3 runs of 60 frames).
- Against PDS: not limited. The use count steps only when an action starts (`act_st_set` -> `pl_pds_move_start`, `src/pl_pds.c:337`); the taunt is one action and the re-armed hits all carry the same action number (`pl_pds_on_hit`, `:438-442`), so every re-armed hit counts as the same use 1: full damage each time, no property stripped. This is the same hole as any move that re-arms inside one action.
- Whether it is a true infinite is not traced: the hit knocks the opponent off his feet with a push (power 8), so the victim may leave the box between hits except in a corner or against a held victim. A test run settles it.
- Recommendation: **fix**: move `press_cnt = 0` and `timer0 = 60` into the `charge_level < 3` branch and end the taunt after one pass at level 3, or make the re-armed hit count as a new PDS use. Touches only Jin's taunt (one test run to check the corner case).

### 37-I2 "Infinite 2" of the FAQ and the 5HP and 2LP semi-infinite
- Loop: "HP, (Down+LP, HP), after you are pushed away change to (Dash, Down+LP, HP)" (FAQ, lines 384-385); the wiki's "semi-infinite on a portion of the cast", with 5HP "vital to his semi-infinite with 2LP".
- Conditions: the victim pushes him away; the dash replaces the first step. The wiki does not list the cast.
- Sources: FAQ (Will Moose, 2001); SuperCombo wiki Jin.
- What ends it in the original: pushback and distance; nothing else is said.
- Against PDS: HP and 2LP are counted normal rows; after 3 free uses each repeat loses a property and deals 80% of the one before, the 22nd deals 1%. Not infinite.
- Recommendation: **covered**.

### 37-I3 Team infinite with Tron Bonne: tag Jin, HP, tag Tron Bonne, HK
- Loop: "Infinite 1: (Tag Jin, HP, Tag Tron Bonne, HK)" (FAQ, section IV, lines 617-622; the zachd.com list has "Jin + Tron" with no description).
- Conditions: a team tag; no corner or midscreen stated.
- Sources: FAQ (Will Moose, 2001, lines 107-109, 617-622).
- Against PDS: the tag-in hits count as uses of each attacker's own rows (the key includes the attacker's character, `pl_pds_on_hit` key at `src/pl_pds.c:425`), so two characters alternate two sets of counters, and the loop lasts about twice as long. Not infinite.
- Recommendation: **covered**; a test run is possible.

### 37-I4 Saotome Dynamite repeated
- Loop: "you can continue using the Dynamite if you hold down the punch button while whipping the joystick up and down quickly, a half-second delay between each" (7337); "I've also heard you can perform the move over and over ... I've yet to confirm" (7478).
- Conditions: not a combo; "safe haven if the first one misses".
- Sources: GameFAQs 7337 Bantam13, 7478 Mysterious M.
- Against PDS: each Dynamite is one use of the same special key; strips as above. The guide calls it a zoning tool, not a combo.
- Recommendation: **covered**.

## Port-only

### 37-P1 The sLP, sMP into Jin Tornado combo fails in a port
- What happens: the official port notes list "Jin's LP, MP, Cyclone hyper combos correctly (the port bug 'Jin sLP->sMP->Jin Tornado')".
- Sources: official port notes (web-official, line 50; the platform is not in the excerpt).
- In our build: not in our build as far as known (the chain table was not compared with it).
- Recommendation: **port-only**.

Pointer: Jin's Venom Web DHC freeze and the Cyclone-Psycho Crusher oddity are on Venom's and Vega's pages.
