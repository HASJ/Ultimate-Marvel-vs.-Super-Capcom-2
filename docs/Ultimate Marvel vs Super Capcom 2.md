Checklists marked with...

- `[/]` are insatisfactory and need further refinement
- `[]` are currently open
- `[x]` mean they are completed
- `[-]` mean they are not a priority right now

# Conventions

- This document uses numerical/numpad notations
- A1 = Assist 1
- A2 = Assist 2
- AS = Assist 1 or Assist 2

# Intent

- Buff rather than nerf
- Unique characteristics shouldn't be nerfed, such as Sentinel's lasers doing chip damage, unless they cause a game breaking bug
- Remove infinites, preference is for dynamic combos
  - Tentatively, loops shouldn't repeat more than five times, albeit there could be exceptions

# Roadmap

| Version | Contents |
|---|---|
| 0.5 | Current build: the changes made so far to the character select and the system (see v0.5) |
| 0.6 | Training mode modernization, plus each character's movelist |
| 0.6.50 | The move editor, movelist and related tools ported from Python to C |
| 0.6.70 | Speed and optimization research |
| 0.6.90 | The game's documented bugs, glitches and infinites fixed (see [known-bugs/](known-bugs/README.md)) |
| 0.7 | All characters modified |
| 0.8 | All assists rebalanced |
| 0.9 | A hidden new assist type: custom, which allows players to set even jumping moves as assists; all remaining Python tools ported to C; netplay on GekkoNet alone |
| 0.9.50 | PDS, the property deterioration system: the anti-infinite rule and the combo's damage rule |
| 1.0 | The game's UI/UX completely redone, with the options, such as netplay and graphical options, integrated; gated on the Linux port |
| 1.1 | Versus CPU improvements and survival mode |
| 1.2 | Netplay and leaderboards server online |
| 1.5 | An adaptable AI that learns the game (at the earliest) |

Items that belong to no version yet are under Unscheduled.

# v0.5: Current build

## Character Select

- [x] Faster start
- [x] Faster menus
- [x] Faster transitions
- [x] Faster assist select menu animation
- [x] After selecting a character holding a button automatically selects the assist
  - LP = Alpha assist
  - LK = Beta assist
  - HP = Gamma assist
- [x] Display the highlighted character standing animation instead of a frozen sprite
- [x] Display chosen character palette
- [x] After confirming a character, the displayed character plays its taunt and then a random win pose
- [x] Ability to undo a character select with the LK button from the assist select menu
- [x] Assist select menu redesigned so the character preview stays visible above it
  - [x] The three assist types are one horizontal hexagonal plate near the bottom corner of each side, split by a vertical line between assist types
    - The player 1 plate is near the bottom left corner and the player 2 plate near the bottom right corner
    - The plate can overlap part of the character globe
    - Order is Alpha, Beta, Gamma from left to right for both players
  - [x] Each section shows the assist's move name and type symbol
    - The color of the Alpha, Beta and Gamma pillar bases is kept under their sections
  - [x] Left/Right and Up/Down both change the selected assist
  - [x] The border highlighter follows the shape of the selected section
  - [x] "ASSIST TYPE SELECT" is a single horizontal line on the plate's base
  - [x] The grid background and the TYPE caption beside the pillars are gone
  - [x] The speed select menu is unchanged
- [x] Fix the character preview turning into garbled sprites after a second player joins during the character select
- [-] Team presets

## System

The system changes made so far are written up, as the game plays them, in [balance/system.md](balance/system.md).

Order of work for the open system changes (set 2026-12-04; they come before v0.7, whose character changes will come
from trying the characters in training mode):

- P0: measure Juggernaut's Headcrush (v0.6, Frame data in the move list; done 2026-12-04), assist calls during throws (done 2026-12-04), remove
  unblockable incoming setups and guard breaks (done 2026-12-04)
- P1: pushblock investigation (done 2026-12-04), reverse beat (prototype on Strider, then every character, done 2026-12-04), dash momentum (done 2026-12-04), free movement before the round starts (done 2026-12-04)
- P2: the counter-tag costing 100% gauge units during the first 10 seconds (done 2026-12-04)
- P3: the wall bounce infinites fix (done 2026-12-04)

- [/] Add ground and wall bounces
  - [x] Bounces are triggered by specific moves or specific hits in certain conditions
  - Needs refinement
    - Define what "refinement" is with a proper plan of action
      - [/] Animation and sound effects are lacking
  - [x] (P3) Fix the wall bounce infinites. Wall-bounce hits wear off within a combo, including forced wall bounces.
    - First wall contact rebounds.
    - Second wall contact drops the victim straight into a soft knockdown.
    - Later wall-bounce hits follow their knockback into a soft knockdown. Normal wall limits apply without a wall-hit reaction.
    - Training displays up to two wall contacts as `WB`. The count resets when the combo ends.
    - The v0.9.50 PDS also takes the bounce off a counted move that is repeated in a combo (see
      "PDS, the property deterioration system")
- Movement
  - [x] (P1) Dashes keep their forward momentum when cancelled with `2` (or `3`), so a wave dash (dash, `2` to cancel
    it, dash again) keeps moving forward. The dash's speed at the cancel carries on, slowing evenly to a stop in 20
    frames, through the crouch, the stand-up and the start-up of the next dash. Blackheart's step dash has no speed to
    carry and still stops
    - [x] Dash momentum is cancelled with a `1` input instead: the fighter stops at once
- Opening gambit
  - [x] (P1) After their entrances, point fighters can walk, dash on the ground or in the air, jump, crouch and hold
    guard during the READY and FIGHT calls. Combat commands, super jumps and flight unlock when the fight begins.
  - [] Allow assist calls but assists will only attack after the fight start announcement
  - [] Calling an assist at the wrong time will cause the assist to stay on the screen for double the duration
  - [] The assist can be active tagged into even if they don't attack
  - [] Assists called before the announcement or tagged out point characters that are hit within three seconds of the fight announcement have their cooldowns multiplied by three
- Combo restrictions
  - [-] Combos cannot kill a character if the combo started with the opponent at +33% health
  - [?] Instead of an outright limit, damage scaling might be better

  - Only Heavy characters should be able to bypass this rule
    - Juggernaut
    - Hulk
    - Zangief
    - Blackheart
    - Colossus
    - Thanos

- [x] Allow superjump to be executed with LK+HK
  - [x] It should share the new dash leniency
- [x] Make airdashes (LP+HP) more lenient and consistent
- [x] Make the `F` key into a dash button. Not a LP+HP macro but straight Dash button.
- [x] Make the `V` key into a super jump button. Not a LK+HK macro but straight Super Jump button
- [x] Super Hop
  - [x] Control superjump height by pressing or holding `1`, `2` or `3` while rising, easing the rise to a stop over 5 frames while keeping superjump maneuverability
  - [x] Works on air jumps and wall jumps chained from a superjump
  - [x] 2 second cooldown, counted from the landing after a hop; a tag-in clears it
- [x] Allow calling both assists in one combo
- [x] Allow calling both assists at the same time but increase their cooldown
- [x] Allow calling assists after a superjump during a combo
- [x] (P0) Remove unblockable incoming setups/guard breaks
  - The one air guard per normal jump was removed earlier, in `cbfa5ad6` (`air_guard_cnt` no longer refuses a second air guard)
  - In the air, back alone guards every hit: the overhead/low test is for the ground only (`guard_ck`, `src/pl_dmg.c`)
  - A fighter that jumps in (the incoming or snapped-in fighter of `change_in`, and the counter tag's air entry) and
    holds back or is in an air guard gets 8 frames of auto guard on its landing frame (`entry_land`, `pl_entry_land_ck`
    in `src/pl_main.c`)
  - Guard protection: when the first hit of a guard string (guarded with no guard stun under way) is an overhead, a low or
    a crossup, the defender guards every hit in all directions for that hit's hit stop (`guard_prot_timer`,
    `guard_prot_set` and `guard_prot_ck` in `src/pl_dmg.c`); hits guarded while it runs don't restart it
  - A jump attack or an air special no longer stops the fighter from air guarding later in the same normal jump
    (`jump_guard_ck`, `src/pl_act.c`); the training dummy's incoming guard follows the same rule
- [-] Increase damage scaling
  - Touches of Death should not happen unless the player spends a lot of resources
- [/] Active tag
  - [x] Pressing an assist button while the assist character is on the screen cancels whatever that character is doing, cosmetically the guard cancel effect appears on the character that is being tagged in and switches control to that character
  - [x] The entry spark is blue: the same spark as a variable counter's, tinted, without its green ring
  - [x] Once the previously on point character goes into neutral state, it will be vulnerable and stay on the screen for 2 seconds then leave
  - [x] Characters that were actively tagged out will remain on lockout for 2 more seconds, they can be called one more time as assists if the opponent is still in a combo, but cannot be actively tagged back in
  - [x] If both assists were called, only one can be actively tagged in
  - [x] If still in a combo and the unused assist is called, they can be actively tagged into
  - [x] Costs 50% gauge units
- Assists
  - [x] Allow assist calls during special moves
    - Costs 25% gauge units
  - [/] Allow assist calls during super jump
    - [x] During a combo, at no cost (`partner_ck`, `src/pl_com.c`)
    - [] Outside a combo, for 25% gauge units: not in the code, which still refuses the call
  - [x] Allow assist calls during flying screen
  - [x] Extra assists
    - [x] Characters can use all their assists besides the one selected
    - [x] Up+Assist or Down+Assist determine which extra assist is getting called
    - [x] Extra assists costs 25% gauge units
    - Any other input is just the selected assist that do not cost gauge units
- [x] Counter-tag
  - [x] Costs 250% gauge units from frame 600 onward and in later rounds
    - [x] (P2) Costs 100% gauge units on frames 0–599, starting when players get control in the opening round
  - [x] Activated by tagging while the point character is getting hit
    - [x] Not while it is held by a throw or any other capture, through the hold and the float or fall after it until it recovers
    - [x] Except Hyper Grav: from the magnet's hit through the hold and the drag, the held point's side may counter-tag (paid as usual). The partner comes in and is the point; the held fighter stays caught and is dragged toward Magneto until the magnets let go, then leaves as a tagged-out point does once it recovers. The magnets never vanish early (bead 4ja; bug 3bj)
    - [x] Hyper Grav's hold cannot be mashed out of: it always lasts its full 64 frames (other holds keep their mashing)
  - [x] The point character is still vulnerable and it is up to the player to protect them
  - [x] Each team member has one counter-tag available per match
  - [x] On activation, the whole game freezes for 13 frames with the screen's colors inverted (the inversion lasts exactly the freeze)
    - Buttons pressed during the freeze are kept (the stick is not): they come out on the first frame after it, so the attacker's next chain link, special or jump cancel still happens and the combo is not broken. A button held through the freeze is not counted twice
    - The camera does not move during the freeze
  - [x] The tagged partner is out of play for 20 frames after the freeze ends: off screen behind the point character, hidden, and it cannot be hit, thrown or pushed. The camera does not chase it meanwhile (it stays on the tagged-out point character)
  - [x] It then walks in from the screen edge behind the point character: its forward dash animation at its own walking speed, facing the opponent, stopping about a body width short of the opponent's point; the camera still does not chase it. It cannot be hit or thrown (or pushed) until 40 frames after the activation: the first 7 frames of the walk-in; from frame 40 on it can be hit and thrown while it is still walking in (a hit puts it in the ordinary damage state and nothing of the entry is left)
  - [x] During the walk-in the partner may block, jump and super jump, and nothing else: no attacks, specials, hypers, throws, dashes or partner calls and tags. A block is the game's own guard (back held while the opponent has an attack out; in the air, an air guard); an up input starts a normal jump and a super jump input a super jump (ground entry only; the jump and super jump entries can only air guard). Doing one ends the walk-in, but until frame 50 the partner still cannot attack, use specials, throw or call partners (buttons kept from the freeze or held through the walk-in come out no sooner), and it stays unhittable until frame 40
  - [x] The partner has full control 50 frames after the activation (13 freeze, 20 away, 17 walking in): standing on the ground (ground), or falling from the jump or super jump it came in on (a jump comes down gently from 192 to 140 dots, a super jump from 320 to 270)
  - [x] The counter-tag's entry spark is red: the same spark as a variable counter's, tinted, without its green ring
  - [x] The team cannot counter-tag again for 180 frames after the partner has control
  - [x] Characters can come from three positions:
    - Ground (DownBack + Tag): walks in along the ground
    - Incoming height (Back + Tag)
    - Superjump height (UpBack + Tag)
- [x] (P1) Pushblock
  - [x] How it works is written down in `HOW_THE_GAME_WORKS.md`, Pushblock (read from the code, 2026-12-04)
  - [x] Pushblock guard cancel (PBGC), which players found, stays as it is. How it works is written down in
    `HOW_THE_GAME_WORKS.md`, Pushblock guard cancel (read from the code, 2026-12-15)
- [x] (P1) PBGC for more characters (the user, 2026-12-15): today it turns into a punish only for characters with an
  invincible move that cancels fast into a hyper combo, such as Cable's Psimitar into the air Hyper Viper Beam. Find a
  way for the rest of the cast. How it works is written down in `HOW_THE_GAME_WORKS.md`, Pushblock guard cancel, The
  PBGC frames
  - [x] Invincible frames at a PBGC (the user, 2026-12-15)
  - [x] On the first move started after the PBGC: 6 frames from that move's own first frame, in which nothing hits or
    throws the fighter
  - [x] A fixed window of 10 frames: the push's last frame and the 9 after it
- [x] (P1) Red Pushblock, or Red Advancing Guard (the user, 2026-12-15): a pushblock powered by the gauge, against
  extremely oppressive situations that are hard or impossible to escape, which testing alone cannot foresee because
  players are very shrewd at breaking a game. How it works is written down in `HOW_THE_GAME_WORKS.md`, Red Pushblock
  - [x] LP+HP and a kick (LK or HK) pressed together, where an ordinary pushblock could be asked for
  - [x] Costs 1 gauge level
  - [x] Pushes every opposing fighter on screen, the point and its assists, not only the one whose blow was blocked
  - [x] Pushes twice as far as the ordinary pushblock over the same 28 updates: about 707 world units on the ground,
    270 in the air
    - The screen's edge still stops a fighter: against a cornered defender the point is driven to the far edge,
      about 570 units away, where the ordinary push moves him 353 (measured 2026-12-15)
  - [x] The training dummy's `PUSHBLOCK` option has `RED`
  - Not ruled (the supervisor's reading until the user says otherwise):
    - Without a full gauge level the chord gives the ordinary pushblock
    - Each opponent is pushed away from the defender, by where it stands, not behind its own facing as the ordinary
      push does, so a crossup assist goes the right way
    - The guard wave is red
- [x] Allow assist calling during throws
  - [x] The thrower can call an assist during a ground or air throw for 25% of a gauge level.
  - [x] Up or Down + Assist adds the usual 25% extra-assist cost.
  - [x] Once the thrower can active tag again, a second press tags in the on-screen assist for the usual 50%.
- [x] (P1) Reverse beat (moved from v0.7 on 2026-12-04; prototype on Strider done 2026-12-04, every character since
  the same day): cancel a heavier normal into a lighter one, after Melty Blood's Reverse Beat (not in the original game)
  - Example string: 2LK > 2HK > 2MK > 5LP > 5HP > 2MP, which gives Medium normals more use
  - [x] Each normal can be used only once per string, in any order. Since 2026-12-04 every character has it (the
    user: "you can make it a universal system"): a ground string may cancel any of the character's ground normals into
    any other not used in it, heavier into lighter too, on hit or block, at the game's usual chain timing. A light
    button gives what the chain table gives when it gives anything, so every chain of the original game is unchanged;
    otherwise it gives the medium if a light of that kind (punch or kick) is already in the string, else the light.
    Forward or back does not make a plain normal a new one (5LP then 6LP is refused); a listed command normal is its
    own: `rbeat_cmd_nmls[]` (rows in `src/rules/rbeat_cmd_nmls.h`) lists every character's ground command normals (37 rows over 22 characters, Abyss left
    out), such as Ryu's 6HP and 6HK or Strider's 3HK. A command normal may follow the plain normal of its button and
    the other way round, and in a string it may be cancelled on hit or block even where its frames forbid a cancel,
    so Strider's 2HK > 3HK > 5LP works. Plain normals keep their no-cancel frames. Inputs that give the same move are
    one use (the user): B.B. Hood's 6HP and 4HP are one hop attack, so either one uses both. Her 1LK and 1MK are her
    plain 2LK and 2MK in the code, so they share those normals' use; only her 1HK is a move of its own. Rows that give
    the same move can share a group number (`grp`). A command normal that leaves the ground (Guile's 4HK, and his 4LK
    once it has risen) may, on hit or block, be cancelled into an air normal not yet used in the string (the user),
    with the 80% after it when it is lighter than the hop kick on hit: 5HK > 4HK > j.HK, and 4HK > j.LK takes the
    penalty. No ground normal follows it while he is in the air. After that air normal, air reverse beat applies.
    Guile's 4HK moves him back without rising (the hop is only in its pictures), so its air normal plays at
    ground height and short ones miss after 5HK > 4HK. Specials, hypers and jump cancels are unchanged.
  - [x] Air strings rebeat too (the user: "air chains should also rebeat"), in every jump (normal jump, super jump,
    flight, air dashes): any unused air normal may follow on hit or block, heavier into lighter too, a lighter one on
    hit gives the 80%, and an `rbeat_rules[]` row of 0 turns it off in the air as well. A light button gives what the
    air chain table gives, then the medium once an air light of that kind is in the string. Up or down does not make a
    plain air normal a new one; air command normals are their own (60 rows over 26 characters in `rbeat_cmd_nmls[]`,
    matched by the move they give, such as Ryu's j.8HK, Cyclops's j.2 normals, Anakaris's j.2K and j.6K). The jump
    attack count is unchanged: it still limits starting a string in a normal jump, while the used marks limit repeats
    inside it; the marks end on landing. Every character already had air chains in both jumps, so no jump gets chains
    it lacked. An air normal that lands inside its move (Zangief's j.8MP) keeps its chain table. The four diagonals
    whose button tests forward first are their own move (the user): Zangief's and Colossus's j.9HP and j.3HP give
    their j.6HP, Chun-Li's j.9HK her j.6HK; each is one use with the forward input, after its button's plain normal
    and the other way round.
  - [x] On trial (bead ntd, the user may reverse it if it does not feel good): in a reverse-beat string, ground or
    air, a press that gives a normal already used is dropped and the next button pressed with it is tried (HK, then
    HP, LK, LP). A press made during a hit's freeze is held until the next normal starts, so before this a used one
    blocked the cancel the player wanted until the normal ended: j.HP, then HP and LP pressed in its freeze, now gives
    j.LP. `RBEAT_DROP_USED` in `src/pl_act.c` at 0 turns it off.
  - [x] Hits after a reverse beat get a damage scaling penalty, so rebeat combos deal less than standard routes. A
    cancel into a lighter normal on hit makes every later hit of that combo do a percent of its damage (after the
    game's own scaling), until the combo ends.
  - [x] The penalty follows the character's original chain (the user, 2026-12-14): the fewer normals the game let it
    chain, the more reverse beat gives it, so the heavier the penalty. `rbeat_chain_len[]` (`src/pl_com.c`, its rows in `src/rules/rbeat_chain_len.h`) holds the
    longest ground chain each character's original table allows; a full six-normal chain (LP > LK > MP > MK > HP > HK)
    gives `RBEAT_DEFAULT_PCT` (80%), and each normal short of six takes `RBEAT_CHAIN_STEP_PCT` (5) more off: 80% for
    the six-normal chain (Strider, Morrigan, Ken, Chun-Li, Iron Man...), 75% for five (the same without HP > HK:
    Wolverine, Anakaris, Cyclops, Marrow, B.B. Hood), 65% for light > medium > heavy (Ryu, Akuma, Captain America...),
    60% for light into medium or heavy only (Magneto, Zangief, Hulk, Sentinel...).
  - [x] Air strings are free of the ground chain's scaling unless their own air chain is limited too (the user,
    2026-12-14): `rbeat_chain_len[]` also holds each character's chain in a normal jump and in a super jump (the table
    its own code picks with `sjump_flag`), and an air string takes its jump's percent. Magneto chains all six in the
    air (80%) though his ground chain is two (60%); Ryu chains three in a normal jump (65%) and six in a super jump
    (80%). Guile's hop (4LK, 4HK) into an air normal reads the normal jump's chain. Silver Samurai with the lightning
    element on (Toki-Rai) chains through his super jump's tables on the ground and in both jumps, so his reverse beat
    is 80% there (the user, 2026-12-14); without it, 60% on the ground and in a normal jump.
  - [x] Per character, set through the move editor: `rbeat_rules[]` in `src/pl_com.c` (its rows in `src/rules/rbeat_rules.h`), next to the cancel rules, holds
    override rows (a percent, or 0 for off); it is empty, so every character uses the percent its chain gives. The editor's Gauge,
    Cancels & Other tab shows whether the character uses the default or an override and edits the override (Use
    Default, Reverse Beat, Damage after one).
  - [x] Chains on or off per character, set through the move editor (Chains switch on the same tab): a row of
    `chain_off_rules[]` in `src/pl_com.c` (its rows in `src/rules/chain_off_rules.h`) turns the character's chain tables off, on the ground and in the air, so
    only reverse beat and the normal-cancel rules link its normals; a target combo that only the chain table gave is
    lost. The table is empty, so every character keeps its chains.
  - [x] "From" limits in the normal-cancel rules: a row of `nml_from_rules[]` in `src/pl_com.c` (its rows in `src/rules/nml_from_rules.h`) lets a target normal be
    cancelled into only from the listed source moves, on every cancel path (chains, reverse beat, normal-cancel rules);
    a start from neutral is never limited. The editor's tab lists the selected normal's from limits and adds or removes
    a source (Add From, Remove From). The table is empty.
  - [ ] Per-character fine tuning (which characters keep it, which normals, the penalty): deferred to the open beta.
  - Builds on v0.6's per-move normal cancel rules (the Cancels section of the editor's Gauge, Cancels & Other tab), which track the normals already used in a string
- [x] Super Hop
  - The Move Editor's Character tab edits each character's minimum stop height, frames to stop the rise, steering,
    and sideways speed limits. The steering and limits default to that character's super jump values.
  - [x] Super Hop can be turned off per character in the Move Editor's Character tab ("Allowed (1) or off (0)", beside
    the minimum stop height): with 0 the character's super jump with down held stays a plain super jump. Every
    character starts with it on.

# v0.6: Training mode modernization and movelists

Main purpose: balance tuning for the mod. Learning tools for players come later.

- Design: [2026-11-19-v0.6-training-mode-design.md](superpowers/specs/2026-11-19-v0.6-training-mode-design.md)
- The tools live in the PC port's overlay, Dreamcast mode only. The dummy is a scripted controller that presses player 2's buttons
- Order: save states and speed, displays, dummy, movelists (session recording was second, removed 2026-12-04)
- Status (2026-11-26): the move editor work, the frame-data mismatch rounds and netplay's one replay file per match are
  done. The mismatch list is down to 594 rows, 316 of them real disagreements: 236 have their cause written down and 80
  are open (see Frame data in the move list). v0.7 items come after
- Native options (Dreamcast training menu, `src/pl_sw.c`): dummy mode, stance, guard, air recovery, dummy change, damage display, delayed hyper free, mash level, damage level, game speed and auto gauge
- [x] Game speed
  - 10% to 100% in 10% steps, alongside the native Normal, Turbo and Turbo 2
  - Native speeds are set in `vs_rule_set` (`src/vs_sys.c`)
  - [x] Frame advance: pause and step one frame at a time
- [x] Save states
  - [x] Multiple slots
  - [x] Position reset, instant: reset + `4`/`6` puts the dummy's back to that wall with the player close in front, `2` the center; holding the reset button swaps them; reset alone repeats the last one; the background music plays on through a reset
  - [x] Pad position reset: Start + `4`/`6`/`2`, no repeat; Start alone still pauses, on release
  - [x] 16 slots
  - [-] Load a save state from any replay frame: removed with session recording on 2026-12-04 (it worked only in
    session playback; versus replays are not training, so they are not sources)
- [-] Session recording: removed on 2026-12-04 (the user: an unnecessary feature). Training is no longer recorded:
  no `.mvc2t` files, notes hotkey, build archive, `--play-session`, `--session-verify` or `--session-check`
- [x] Replays
  - [x] Playback speeds: Left/Right held rewinds/plays forward at 1x (LP 1.5x, HP 3x, LP+HP 5x), slow motion with
    `-`/`=` (10%, 25%, 50%), a frame back with `,`; in the replay viewer
  - [x] Dated, and grouped into sets in the replay list (the same two players, less than 30 minutes between matches)
    - [x] Kept in folders by set: `replays/<P1> vs <P2>/<date_time>_<id>/`, older files moved in when the list opens
    - [x] The list shows sets (date, players, matches, score); Enter opens a set's matches
  - [x] A chapter at each match's start and a subchapter at each KO, recorded in the file
  - [x] Local versus from the menu is recorded, one file per match (Dreamcast), with one boot per versus session
    - [x] The options and each side's WIN/LOSE/DRAW record carry into every match and its file
    - [x] Leaving a versus session starts the game normally to the mode menu: card, clock, unlocks and saving back
  - [x] After a console versus fight, each player answers REMATCH, CHARACTER SELECT or QUIT above their gauge
    - Both REMATCH: same teams and stage, no select; one REMATCH: that side keeps its team and picks assists only
  - [x] SELECT at the local versus select enters a player's name or player ID, kept in the local replays
  - [-] Synced replays: a local replay's player ID that exists on the server is assigned to that account
    - Deferred 2026-11-21: uploads have no sign-in, so anyone could attach replays to anyone's ID, and waiting for
      the owner to confirm could leave a replay never saved. To be decided later
  - [x] Replays check the game's own state, the same on any build of the exe
    - Fixed 2026-12-04: drawing a frame wrote the training menu's tab and row counts into the checked state, so versus replays failed their checks from frame 764; the menu now writes them only in training
  - [x] Replays open at the first match's fight, not at the select
  - [-] Older replays play on newer builds of the mod
    - Deferred 2026-11-22 until v0.9: v0.7 and v0.8 change every character and assist, so recordings go out of date
      daily until then. A recording already re-simulates on the build that made it, since the game is deterministic
  - [x] Netplay: one file per match, each its own rollback session over the one connection (both peers reload the kept
    boot state between matches)
    - [x] A match that ends early (disconnect, quit mid-fight, program closing) or desynced is kept and flagged
      (`EARLY`, `DESYNC` in the replay list), with no winner when early
    - [x] QUIT after the fight and a disconnect return both players to the netplay screen, not the mode menu
    - [x] Names are exchanged (Host and Guest when none); the server's IDs, names and ratings are used when present
    - Not checked here: the Go server (no toolchain), a real network, the netplay screen by eye
- [x] Recordings ([plan](superpowers/plans/2026-11-21-v0.6-dummy.md))
  - [x] 8 slots (`Ctrl+[` / `Ctrl+]` to select, `Ctrl+R` swaps P1 onto the dummy to record, `Ctrl+P` plays/stops)
  - [x] Playback in a loop, at random or weighted (`ONCE`, `LOOP`, `RANDOM`, `WEIGHTED` with per-slot weights 0–10)
  - [x] Playback triggers: `MANUAL`, `ON BLOCK`, `ON HIT`, `ON WAKEUP`, and `ON TECH`
  - [x] Playback as a reversal: the recording starts on the first actionable frame after the dummy recovers from hit stun, block stun or a knockdown (with early motion pre-buffering via `stun_remain`)
  - [x] Playback timing: "at the time of recording" (`AS RECORDED`) plays every frame as recorded, lead-in and slow gaps included; "instantly" (`INSTANT`) erases the lead-in so the move comes out at once, as if buffered
  - [x] Record assist calls, active tags and DHCs (inputs are normalized to a right-facing dummy and flipped on playback by `pl_dir`)
  - [x] Export and import recording files (`recordings/slot_1.mvc2d`..`slot_8.mvc2d` with `MVC2DREC` header and FNV-1a checksum)
- [x] Dummy ([plan](superpowers/plans/2026-11-21-v0.6-dummy.md); `F1 -> TRAINING DUMMY >`, `Ctrl+G` toggles guard)
  - [x] Guard like a human: hold one direction (`STAND`, `CROUCH`, `AUTO`, `AFTER HIT STAND`, `AFTER HIT CROUCH`), bypassing the native `dummy_guard`/`pl_sw_copy` overrides so unblockable setups and crossups can be tested
  - [x] Air (`FORWARD`, `BACK`, `RANDOM`) and ground (`ROLL`, `RANDOM`) tech direction
  - [x] Incoming character option: `BLOCK`, `ROLL`, or `ATTACK`
  - [x] Pushblock (`INSTANT`, `LATE`, `RANDOM`) and Variable Counter (`A1`, `A2`, `RANDOM`)
  - [x] Call assists: which partner (`A1`, `A2`, `RANDOM`), which type (`DEFAULT`, `ALPHA`, `BETA`, `GAMMA`), and when (`ALWAYS`, `ON BLOCK`, `ON HIT`, `RANDOM`)
- [x] Displays
  - [x] Hitbox and hurtbox viewer, also in replays
  - [x] Frame meter, with rows for each point character and up to two on-screen assists per side (since both assists can be called at once), and super freezes marked
    - [x] The meter records only frames that change frame data (an attack, stun, hitstop, super freeze, a projectile in flight, a jump's take-off, or a landing, shown as its own kind after an air attack's recovery and not counted in it) and holds the last sequence while everyone is idle; the first recorded frame after that clears the rows and starts a new sequence (a landing never does: its frames are appended to the held sequence), and the startup/active/recovery/advantage numbers stay until a new move replaces them
  - [x] Input display with facing-relative directional arrows instead of numbers, a frame count per input, and direction + button inputs within 3 frames merged only with the latest direction onto a single line
  - [x] Readouts: combo damage, damage scaling, red health, assist cooldowns and gauge costs
    - [x] Mod rules: bounces used (`GB`/`WB`), active-tag and counter-tag lockouts, counter-tags left (`CT`); anti-TOD floor readout `[-]` deferred until anti-TOD is implemented
- [x] Character-specific settings (`F1 -> TRAINING DUMMY >` sub-page `CHARACTERS (3/3)`)
  - [x] Ruby Heart's γ buff: type (`ATK UP`, `DEF UP`, `SPD UP`, `ARMOR`), level and timer
  - [x] Unfly on or off (the eight characters with a flight mode)
  - [x] Rogue's stolen buff (`ATK`, `DEF`, `SPD`, `ARMOR`, `HEAL`, `METER`, `H.ARMOR`, `S.ARMOR`, `ALL UP`)
  - [x] Strider's Ouroboros
  - [x] Wolverine's Berserker Charge
  - [x] Juggernaut's Power Up
  - [x] Silver Samurai's install hyper (`FIRE`, `ICE`, `THUNDER`)
  - [x] Zangief's Mech mode
  - [x] Colossus's Armored mode
  - [x] Spiral's install hyper (`POWER`, `SPEED`, `MAXSPEED`)
  - [-] More characters as discovered
- [-] Combo trials, lessons and missions
  - Stored as data files, so the community can write, record from training mode and share them
  - To be uploaded, trials have to be validated by manual execution before being accepted.
- [x] Text in any language on the port's screens (training notes, player names, the netplay menu, the playback list), typed with the keyboard or an IME
  - Non-ASCII characters are drawn with GNU Unifont; accented Latin letters are as tall as the overlays' 5 by 7 ASCII letters
  - Arabic and the Indic scripts are drawn unshaped, and emoji show as a replacement mark
  - Not covered: the game's own text (pictures in its textures). Offered, not decided: the Dreamcast network screens' Shift-JIS font could take Unifont
- [x] Extra buttons, stage 1 (port controls screen): [2026-11-20-v0.6-extra-buttons.md](superpowers/plans/2026-11-20-v0.6-extra-buttons.md)
  - [x] L1, R1, L2, R2, L3, R3 and Select on a pad, and 7 matching keys, each assigned one action
  - [x] Actions: LP, LK, HP, HK, A1, A2, Up+A1, Down+A1, Up+A2, Down+A2, Dash, Superjump, the two-button shortcuts (LP+HP, LK+HK, LP+LK, HP+HK, A1+A2) and taunt
- [x] Character movelists (Ctrl+5 or Ctrl+M in a training fight, or `F1 -> TRAINING DISPLAYS >` -> `MOVELIST`): [2026-11-22-v0.6-movelists.md](superpowers/plans/2026-11-22-v0.6-movelists.md)
  - [x] Generated from the move editor's move catalog for every character: 59 `movelists/char_XX.ml` pages, with `docs/movelists/*.txt` copies, by `tools/gen_movelists.py`
  - [x] Frame data in the move list: computed from the character data first, then measured in-game (`tools/measure_movelists.py`), with a list of moves where the two disagree (`docs/movelists/mismatches.md`)
    - Measured: 1644 of the 1780 rows of the 56 playable characters (`[M]`). The rest keep their computed timing, marked `[C]` or `[-]`: 100 moves with no static timing (air and ground throws, charge and beam placeholder normals, moves whose command is never checked), 33 chained normals the harness could not prove (below), Sakura's Shun Goku Satsu, which does not start in its pass, Strider's Formation C with HK, whose pass shows no attack box, and Dhalsim's far 2MK, which comes out as the near one
    - 594 rows are in the list (2026-11-26, down from 719), and 316 of them are real disagreements: a measured row with a column where `[C]` and `[M]` both hold a number and the numbers differ. `docs/movelists/mismatch_triage.md` sorts them into 13 buckets and gives 236 of them their cause, with the source lines that prove it (`docs/movelists/mismatch_causes.json`). 77 of those depend on the situation of the measurement (the distance, the height, where a shot meets the opponent), so no single number is right; the other 159 are rules of the game that the generator does not model yet. 80 rows are open: read and not explained. A measured row whose column still shows the computed number names it in its Properties (`Calc:Rec`)
    - [x] The generator runs a move's own C routines tick by tick (`tools/move_editor/routine_run.py`, with float positions for jumps and landings and with the move's shots and effects), reads the call that starts a hyper combo's freeze (`flash_call.py`), the hits a routine re-arms (`rearm.py`) and a shot's own hit (`shot_hit.py`), and the catalog gives a move with two versions two rows. The rules of the game found on the way are in `docs/HOW_THE_GAME_WORKS.md` (hit stop, how a frame line is stepped, what ends a move, hitting more than once, push-back)
    - [/] Computed startup versus the game (Ryu's j.LK 8 against 4, his chained j.MK 10 against 7): the game does not delay jump attacks
      - [x] Some characters' code plays another animation for a plain normal (Ryu's j.LK is group 20 anim 3, not group 12 anim 0), so `[C]` timed the wrong one: `[C]` now follows the code's pick (`extract_plain_normals`), 18 of the 27 changed rows match `[M]`
      - [x] Most medium chain rows (MP/MK after a light) measured the light normal's startup, not the chain move's: the chained move's first hitbox comes out during the light normal's hitstop, so the harness (`ports/port/training/training_measure.c`) never saw it go active. The harness now follows the chained animation (Felicia's 5MK 4 to 6); remeasured, 1537 to 1514 mismatches. Air chains that keep the light's state still can't be timed this way
      - [x] Animation rows with a frame count of 0 are skipped by the game (`pl_char_move`), so `[C]` no longer counts them as a frame or splits an active run on them (3 fewer mismatches)
      - [/] Air chains: the harness follows the chained air normal, and 81 of the 110 chained j.MP / j.MK rows are measured. The game takes a chain only on a new press (`pl_nml_atck_ck` reads `pl_now_lvbt`, the press's first tick, `src/pl_sub.c:782`, or `pl_stop_now`, a press made during the hitstop, `src/pl_main.c:240`), and the harness's last retry held the button down, so it never chained. It now lets go, presses once in the light normal's hitstop, and tries six more straight-up jumps: 23 more rows are measured (11 of the 12 ground rows that were unproven, 12 air rows), and 14 measured chain rows now read their block or hit advantage from the chained normal itself. 2 stay unproven (`RANGE_UNPROVEN`): Dhalsim's far j.MP (below) and Jin's 2MK, which hops back out of reach (`src/s_pl37.c:828-842`). The other 31 air rows (j.MP / j.MK of 21 characters) had a light normal that reaches a standing Ryu only on the last frame of the fall (Zangief's j.LP touches his torso at y = -2, `src/hit.c:226` `hit_box_ck` on the boxes in the trace), so P1 has landed before the second press, or that passes over his head. They now measure against an airborne dummy (`p2:8`, the last resort of `tm_air_dummy_chain`): all 31 get the chained normal's startup (equal to the computed one on every row), their active frames, recovery, hit and block advantage stay the generator's, and the note says `air_dummy` (Charlie's j.MK also `chain_whiffed`: the light normal's hit knocks P2 out of its reach, so its startup is the animation's first box without a contact)
    - [x] The frame meter's advantage restarts on each new hit or block stun, so a blocked string reads the last hit's advantage (Ryu's 5MK on block read -28, -10 with the fix). Blackheart's 5MP, Juggernaut's 5MK and 2MP and Rogue's 2MP read wrong the same way
    - [x] Mecha Zangief's lariats and giant Son Son's normals are measured in their form; Cable's Crackdown is measured at point-blank
    - [x] The generator reads the move's C routines (`tools/move_editor/code_timing.py`): the init routine's first step, the animation flag that spawns a projectile, and the states entered when the animation before them runs out. Where the code cannot be read it answers nothing, and a move's override cites the source lines instead (`spawn`, `busy_timer`)
    - [x] A move that stays active until it lands (a dive kick) lists no active frames, with a note on the page
    - [/] Leftover rows: 89 of the 325 real disagreements have no cause yet (ledger of 2026-12-04; Morrigan, Strider and Psylocke added rows since 2026-11-26). The last round (round 9) ended here: its lanes fixed the rows whose rule could be read from the code, and 17 rows left the list only because their block value is now a blank (the blocked run of the move's routine meets a test it cannot follow) instead of a wrong number. Each was read once and not explained; they are the rows with an empty Cause cell in `docs/movelists/mismatch_triage/`. Not started: the rules the cause entries call fixable (a shot's own attack row, shots that re-arm on a fixed count, `pl_frame_jump` during the hyper combo freeze, a button read that is 0 when nothing is pressed), about twenty rows to measure again (a charge held too short, a press too early in the jump, a pass that ends before the move). Juggernaut's Headcrush is measured (2026-12-04): the hard knockdown was already read as `HKD`, but the charge reaches P2 from every gap, so no pass whiffed it and the row kept the computed active and recovery; its job now has the setup token `contact_move`, which reads the contact pass on the move's own clock (startup 6, active 39 from the close gap with no extra presses, recovery 44, the same from every gap)
    - [x] Dhalsim's near and far rows are measured with the dummy placed for each (`range:near` / `range:far`). Two stay computed: far 2MK (the near animation comes out) and far j.MP (unproven: the chained far j.MP never comes out)
    - [x] Silver Samurai's 5MK measured -25 on block against a computed -13: the blocked 5LK pushes him out of reach and the chained 5MK whiffs, and the meter counted the whiff. A chain's hit and block are now only read when the chained attack itself touches P2, after a retry with the fighters pressed together and the second press made in the light normal's hitstop; otherwise they stay computed (`chain_whiffed`). Silver Samurai's 5MK keeps the computed -13 (it cannot reach a blocking opponent from a 5LK)
  - [x] Full pages (`[FULL]`) for all 56 playable characters: traits, assists with their team hyper, command normals, Invuln and Armor, and Strider's wall follow-ups; every measurable move has an in-game `[M]` measurement with 0 TIMEOUT rows and two NO_ATTACK rows (Sakura's Shun Goku Satsu does not start in its pass; Strider's Formation C with HK shows no attack box)
  - [x] The 3 unselectable Abyss forms (18, 19, 1a) keep the automatic `[C]` pages
- [x] Move editor (`tools/move_editor/`): [layout spec](superpowers/specs/2026-11-22-move-editor-layout.md)
  - [x] Layout C: every animation in the browser, each move one entry with all of its states (one strip since 2026-12-01), a searchable move tree, hover help on every control, light and dark themes, and the V14 polish
  - [x] Keyboard control, parts 1 and 2
  - [x] Character workspace: each character's movement (air jumps, air dashes) and Super Hop (on or off, minimum stop height, frames to stop the rise, steering)
  - [x] Per-move normal-into-normal cancel rules, read and staged in the Gauge, Cancels & Other tab
  - [x] A plain normal's timing follows the animation the character's code plays (2026-11-23)
  - [x] Done 2026-11-23:
    - [x] Form palettes: Mecha Zangief's, giant Son Son's and burning Jin's moves show that form's palette, as Dark Sakura's already do. Zangief's Double Lariat and Quick Lariat get Mecha entries, like the Flying Powerbomb
    - [x] Strider's 3+HK slide loads all of its frames
    - [x] Throws grouped and named per move, not split frame by frame under "other throw animations", for the whole cast. Animations the code picks by table, timer or random number go to their throw; leftovers no code reaches are listed as such, with a note when they copy a played animation; characters with no throw code call theirs unused
    - [x] Dhalsim's normals get a near and a far row, in the editor and in the movelist
  - [x] Done 2026-11-24:
    - [x] The forms keep every value they do not show: strength level 0x40 (Hulk's and Chun-Li's heavy punches, some hypers) has a name, and unnamed values and unshown bits survive an edit
    - [x] New fields: a frame's draw priority and shadow, the turned lift of a held animation, and each character's defence rate
  - [x] Done 2026-12-01:
    - [x] One animation strip per move, for the whole cast: a move opens every animation state the character plays for it, in order, with a line between states, and one strip per version (LP, HP) when it has versions. The tree no longer lists those sequences as rows (Strider's 3+HK slide is one entry with its hit row); a projectile or effect keeps its own `fx` row and strip
    - [x] Strider's Formations are named for what they call: A is the tiger (LK) or the bird (HK), B the robot, C the bomb
  - [x] Done 2026-12-02:
    - [x] A move with a ground and an air version in one move (Morrigan's Darkness Illusion and Shadow Blade, and the others listed in `docs/movelists/ground_air_survey/`) has a Ground and an Air branch under its tree entry, each with a strip of its own states; air versions the game keeps as moves of their own (Ken's) stay separate entries
- Not planned: AI ghost opponents, fully produced tutorials and Modern controls
- Move behavior changes the move editor cannot make, such as Akuma's j236LK(4) as a hitgrab, are character code for v0.7

# v0.6.50: The tools ported to C

The mod's movelist generator, calculator, editor and supporting tools now run in C. The former Python generator and test suite spent most of their time stepping through the game's C routines.

- Rules of the port
  - C11, built with the port's compiler (`C:/msys64/mingw32/bin/gcc.exe`). No C++ and no new Python
  - The programs live in `tools/c/`, a CMake project of its own that uses the port's cmake and gcc
  - A Python tool is removed only when its C program writes the same output, byte for byte, for all 59 characters: the pages, the `.ml` files, the jobs file and the mismatch report
  - The tests are ported with the tool they test, and the whole run has a time goal: minutes, not an hour
  - The remaining Python tools, including those that came with the decompilation and the ports (such as `ports/port/tools/gen_host.py`), are deferred to v0.9
- [x] The calculator's core, where the time goes
  - [x] The reader of the game's C source and data (`csrc.py`, `c_data.py`, `pl_dat.py`)
  - [x] The routine run (`routine_run.py`, `routine_run_float.py`, `routine_run_effects.py`) and `code_timing.py`
- [x] The frame data built on it: `frame_data.py`, `rearm.py`, `shot_hit.py`, `flash_call.py`, `state_groups.py`, `throw_states.py`, `move_catalog.py`
- [x] The movelist generator (`gen_movelists.py`): pages, `.ml` files, the jobs file and the mismatch report
- [x] The measurement runner and the report tools (`measure_movelists.py`, `mismatch_triage.py`)
- [x] The tests (`test_movelists.py` and the `move_editor/test_*.py` modules of the calculator), with one generation shared by the tests that read the pages
- [x] The C move editor in `tools/c/editor/` replaced the Python editor. `move_editor.bat` starts the C executable.
  - [x] The data layer the editor saves through (`editor_data.py`, `override_edit.py`, `src_patch.py`, `nml_cancels.py`, `char_props.py`) is rewritten with it. `backup_git.py` is ported already (`backup_tool`)
  - The cutover removed the Python editor and its imported calculator and generator modules. The existing move override data remains in `tools/move_editor/move_overrides/`.
  - Declined on 2026-12-04 (`mvc2-naomi-dc-zrd`): the countdown display in Preview whole move is enough
    - Add a control like Legion's spinboxes that writes a code countdown value back to the move's C source.
    - Show the same amber countdown marks from **Preview whole move** on the dock's timeline strip. Abyss IDs `18`, `19` and `1a` are out of scope.
- [x] The small tools: `tools/version.py`, `ports/port/tools/gen_filter_weights.py`, the netplay tests and the PowerShell art scripts

# v0.6.70: Speed and optimization research

Deferred from v0.6.50 on 2026-11-26: it came after the tools and the move editor were in C. Measured on 2026-12-02 (before) and 2026-12-03 (after) on the same machine; the numbers, the method and what was dropped are in [the design's Baseline and After sections](superpowers/specs/2026-12-01-v0.6.70-speed-design.md) and in Beads `mvc2-naomi-dc-gcw`. The generated pages and the measured rows did not change.

- [x] Timing: `MVC2_TIMING` records how long each step of the editor, the generator and the measure takes, both test runners print each suite's seconds, and `move_editor_bench` loads characters without a window
- [x] Move editor start-up loads only the character it shows: 3.76 s to 2.47 s
- [x] Character switch
  - [x] Recently opened characters are kept, each checked against its files before it is shown again: a switch back takes 0.31 s instead of 1.54 s
  - [x] The Character and Assists & Timers panels keep the widgets the next character also has: a switch to a new character takes 0.67 s instead of 0.92 s
  - [x] A kept character keeps its copy of the source files (the source stage)
  - Dropped: caching the repeated source parses of a load. Measured at under 5% of a switch
- [x] Measure & Update for one character: 176.6 s to 12.8 s
  - [x] Only the characters whose inputs changed are generated again (each page has a stamp of the files, folders and values it was built from)
  - [x] The game runs the measure with sound emulation off (26.3 s to 8.0 s; all 59 characters measured once, every row equal)
- [x] Tests: both runners run their suites in parallel hidden processes (`tools_c_tests` 601.8 s to 262.6 s, `move_editor_tests` 700.1 s to 358.4 s), and the pages suites build their pages with a parallel generation
- [x] Full generation builds the pages in 4 processes: 72.8 s to 41.2 s. Charlie's page (character `21`) alone takes 29 s and bounds the run

# v0.6.90: The documented bugs, glitches and infinites fixed

The user, 2026-12-16: the game's documented bugs, glitches and infinites are fixed before v0.7 starts for real. The catalog is [known-bugs/](known-bugs/README.md): 483 items from GameFAQs, the SuperCombo wiki, the Shoryuken forum archive, Joo's data and fan sites, each checked against the code; the fixes are grouped there as F1 to F40. Beads epic `mvc2-naomi-dc-0cra`.

- [x] The version number of this step: v0.6.90 (the user, 2026-12-16)
- [x] Every fix merged as v0.6.90 on 2026-12-26 (the user). The whole cast measured on the merged code: no move's measured numbers changed through the fixes
- [x] Research: the catalog, with each item's cause in the code, whether the Dreamcast build has it and what the mod's rules already do to it
- [x] The fixes F1 to F40 of [known-bugs/README.md](known-bugs/README.md), The fixes, except F1, F3, F7 and F29 (dropped, the user, 2026-12-17: the system bugs SYS-G1, SYS-G3, SYS-G7, SYS-G11, SYS-U1 and SYS-I1 are kept); F21 is kept as it is; F34 to F40 came from what the work on the first ones found and from the user's rulings of 2026-12-22 and 2026-12-24 (each fix's bead and issue stand in its line there)
- [/] The items marked decide (known-bugs/README.md, Decisions for the user; bead 0cra.28, issue #438): the user ruled on unfly, the switch glitch, Juggernaut, the snapbacks and eleven more on 2026-12-16, and on the dead body, holds and shots that outlive their owner, the unguardable hits after the super flash, the triple assist and Shuma-Gorath's Mystic Stare (F32, F33) on 2026-12-17; 88 are still open
- [ ] The rest of the Shoryuken board's threads read for anything the catalog lacks (about 380 threads named after infinites, loops and tricks; bead 0cra.29, issue #465)

# v0.7: All characters modified
- [] Wall/Ground Bounce
  - [] Limit a move's number of "bounce knockdowns" — the hits that launch the enemies after the first ground/wall bounce that knockdown the victims down instead of bounce them
- [] Move Editor
  - [x] Some moves have different hitboxes in different animation frames, such as Juggernaut's j.HP. Find a way to edit those hitboxes' properties together or independently
    - Together: with several frames selected on the frame strip, a drag, the keys and the box form change the box on every selected frame as one undo step ("Edit Selected Frames Together")
    - Independently: an edit of one frame changes only that frame, because a box row that other frames share is cloned first ("Clone Shared on Edit")
- Assist calls during throws and the reverse beat prototype moved to the v0.5 system changes on 2026-12-04
- [] Every character gets their planned changes
  - The ideas come from trying the characters in training mode
  - The changes are tracked per character in [balance/](balance/README.md), one file each

# v0.8: All assists rebalanced

- [] Rebalance the assists of every character (α/β/γ)

# v0.9: Hidden custom assist type, remaining tools ported to C and netplay on GekkoNet

- [] A hidden new assist type: custom
  - Players can set any move as the assist, even jumping moves
- [] Complete the conversion of every remaining Python tool to C (25 tracked scripts as of 2026-11-28)
  - [] PSP and port utilities: `ports/port/psp/divzero_as.py` and `ports/port/tools/{fmac,gen_host,hostdiff,psp_order,psp_samples,psp_snd0}.py`
  - [] Fightcade replay tools: `ports/tools/fcreplay/{fcrun,fcspec,fcstat,flyreplay,mkreplay,scrd,syms}.py`
  - [] Automated testing and diagnostics: `ports/tools/hunt/{battery,cpu,hunt,idle,menu,report,roster,sheet}.py`
  - [] Sound tracing: `ports/tools/sndtrace.py`
  - [] Character packing and ROM tools: `tools/{chrpack,mvc2rom}.py`
  - Use C11; preserve existing command-line interfaces, data formats, outputs and supported workflows. Port and run the tests, check output parity where applicable, and update build rules, launchers and documentation before deleting the obsolete Python implementations.
  - Completion requires no remaining tracked Python scripts or Python dependency in the repository's tool workflows; verify all affected native and cross-host build paths.
- [] Netplay on GekkoNet alone: what the mod built on GGPO moves onto upstream's GekkoNet session (`ports/port/net/net_play.c`), then GGPO is removed
  - Why (assessed 2026-12-04): GGPO's packets are neither encrypted nor checked against a hostile peer, it builds for Windows alone, and pond3r/ggpo is no longer maintained. GekkoNet came with upstream's netplay: encrypted, hardened against a hostile peer, built for Windows, Linux and the MiSTer, and kept up to date by upstream. Two sessions also mean two savestates to keep complete (bead 0ng fixed the same gap in both)
  - [] Replays: one `.mvc2r` per match, recorded from the frames GekkoNet confirms (its advance event marks the inputs that are still predicted)
  - [] Match series: the barrier between matches, each match its own session and seed, the players' IDs and names
  - [] Spectating, on GekkoNet's spectator session
  - [] The netplay screen (`net_ui.c`) and the `umvsc2://` links start a GekkoNet session, through room codes
  - [] Tests: `net_match_check`, `test_netplay_match` and `test_netplay_e2e` run on GekkoNet, with `MVC2_NET_STRESS` in place of GGPO's synctest
  - [] One savestate for rollback: `naomi_state.c` saves everything `savestate.c` saves for GGPO's rollback
  - [] Remove `ports/third_party/ggpo`, `ggpo_glue.c`, GGPO's part of `net_transport.c` and its build rules; the callers of `ggpo_glue_is_active` use `netplay_session_active`

# v0.9.50: PDS, the property deterioration system

- [x] PDS (property deterioration system): the anti-infinite rule and the combo's damage rule, as one system
  - Designed on 2026-12-01, after BlazBlue's Same Move Proration; named and ruled further by the user on 2026-12-14, when the work started
  - Purpose: end infinites without limiting combo routes. A counted move that is repeated in one combo loses its properties step by step until it stops comboing. The combo has to end: damage scaling alone lets a player loop to a time-out win
  - [x] PDS counts every non-hyper hit row by default. The move editor adds exempt rows to `pds_rules` in `src/pl_pds.c` (its rows are in `src/rules/pds_rules.h`). The list starts empty.
  - [x] A use counts once per move, not once per hit
  - [x] Special moves and their shots share a count by special type. Normals and assists use the hit row. The editor can share or split groups and override free uses in `pds_move_opts` (`src/rules/pds_move_opts.h`).
  - [x] Damage is a property too, and it deteriorates on every use: each repeat of a counted move in a combo deals 80% of the one before (100, 80, 64, 51...), from the second use on. The game's own combo scaling (`dm_hit_rate_tbl`) and the other rates still apply
  - [x] A counted move keeps its other properties for its first three uses in a combo. Three is the default
  - [x] From the fourth use on, each use takes away the strongest property the move still has. The engine derives the steps from the move's own properties:
    1. A ground or wall bounce, forced or not, is lost. The move keeps its own knockdown
    2. A hard knockdown becomes a soft knockdown
    3. A hit with no air tech becomes techable
    4. Techable hit stun gets shorter, for three uses
    5. Grounded hitstun ends immediately. In the air the opponent can tech immediately or wait.
    - A move starts at the first step that applies to it: a plain air normal starts at step 4
    - Example: a forced ground bounce with a soft knockdown bounces on uses 1 to 3, gives a soft knockdown on the 4th and techable hit stun on the 5th, less hit stun on the 6th, 7th and 8th, and stops comboing on the 9th
    - Step 4 on a standing push-back has its own code: its hit stun is the length of the animation, which is stepped faster
  - [x] Freeze, shock, dizzy crumple and curse reactions are exempt from the steps for now (the steps touch only the launches and the push-back)
  - [x] Hyper combos are exempt from counting and all steps.
  - [x] Installs on a list of exempt installs (Hayato's, for example) are exempt from the steps while they last. Uses made during an exempt install are counted
    - The list is apart from the hyper mark (`A_HYPER` on a hit), which also changes a hit's damage scaling, gauge and guard
    - The list is `pds_exempt_installs` (`src/pl_pds.c`, its rows in `src/rules/pds_exempt_installs.h`); it ships with Hayato's Plasma Field alone. The engine reads ten installs (`PDS_INST_...`, `include/pl_pds.h`), which are the ones that can be listed
    - During an exempt install each repeat still deals 80% of the one before, and the damage floor still frees the opponent (the supervisor's reading, not ruled)
  - [x] The move editor saves move exemptions, group and free-use overrides, and the exempt install list in `src/pl_pds.c`.
  - [x] Every character's vital is 200, up from 144 (`VITAL_MAX`). The heals keep their point values. The characters' own vital limits keep their share of the bar (`VITAL_PART`)
  - [x] Training display: under the combat readouts, a row for each counted move the combo has used: its group, its uses, the damage percent of the latest use, its step and what that use lost. The rows stay until the next combo uses a counted move
    - The move is named by its group number: the engine has no move names
  - [x] Move editor: properties set per strength of one move, such as a soft knockdown on the light version and a hard one on the heavy, or a different knock-back power or launch angle. Against an opponent in the air: the "Against an Airborne Opponent" block (knockdown, launch angle and power per version, `air_hit_rules` in `src/rules/air_hit_rules.h`), shown in blue on the canvas, where the arrow's tip can be dragged. Against a grounded opponent: the "Against a Grounded Opponent" block (`ground_hit_rules`, the same fields per version), named on the canvas. The move list reads each version's own knockdown
  - [x] The floor: a use whose damage would go under 1% (the 22nd) frees the opponent at once, as step 5 does (the user, 2026-12-14)
  - [x] A counted move can have its own number of free uses in place of the three (the user, 2026-12-14; the table's `free_uses`, set by the move editor)
  - [x] The original game's stun count stays as the backstop for loops with no counted move. It refills when the combo ends, and still 60 frames after a hit as in the original (the user, 2026-12-14)
  - [x] Air recovery follows the usual automatic timing before deterioration and on S1, the first hitstun cut. It always uses neutral recovery, even with a direction held (`pds_strip_is_auto`, `pl_pds_tech_fly_ck`).
  - [x] At step 3, S2, S3 and step 5, press LP, LK, HP or HK to recover when the bar fills. Hold any of the eight directions to steer or leave the stick neutral for normal recovery. S1 takes precedence over an earlier step 3.
  - [x] A small translucent hitstun bar under the hit counter shows TECH OK when ready and D-TECH OK when direction is available (`ef12_bar_draw`, `src/ef12_bar.c`).
  - [x] The hit counter's number turns grey for a combo the victim could have teched out of by hand: a hit landed while its manual air tech was open (`missed` in `pl_pds_on_hit` and `pl_pds_combo_techable`, `src/pl_pds.c`; drawn by `ef12_disp`, `src/ef12.c`, with a grey copy of the counter's colour texture that `obj_col_grey_make`, `src/tex_load.c`, loads after dm00's on the port; the Dreamcast build dims the counter's colour instead). The grey stays until the next combo's count starts. A "?" after HIT, in HIT's colour (dm00's object 43), fades in from invisible over the 120 frames (`EF12_ASK_FRAMES`) the combo goes on after it turned grey, and holds where it got to once the combo ends. A hit while the recovery is still automatic (before deterioration, or S1) does not count.
  - Not decided:
    - Nothing at the moment
  - Out of scope: touch of death combos through hyper combos and DHCs, which the steps do not reach (hypers are exempt). See "Increase damage scaling" in v0.5
  - The telemetry flag "the same move sequence repeating" (Unscheduled) is how loops with no counted move are found

# v1.0: UI/UX and options

- [] Redo the game's UI/UX completely
- [] Integrate the options into the new UI, such as netplay and graphical options
- [] Integrate character movelists into the game's UI, accessible in Arcade, Local Versus, and Training mode
- [] Extra buttons, stage 2: the game's own button config assigns actions to the extra buttons (deferred from v0.6)
  - The Dreamcast pad's 7 spare digital bits (C, Z, D, second D-pad) can carry the 7 buttons into the game; Z and C act as A1 and A2 today
  - The VMU save holds `key_config[2][6]`, so the new buttons need their own saved block
  - The option screen's button page is a 3D pad model; the pause menu's text button config is the easier place
  - If the game does the mapping, the netplay input and `.mvc2r` formats must grow (16-bit input has about 3 free bits)
- [] Update the text textures

## Release gate: the Linux port

v1.0 does not ship until the mod runs natively on Linux (`mvc2-naomi-dc-dzr`). Today the Windows build is the only one: on any
other target the build stops (`ports/CMakeLists.txt`), `port/sys` has coroutines and division by zero for Windows x86 and
32-bit ARM only, and training, savestates, netplay, replays and the patch loader are compiled for Windows alone.

- [] Try the Windows build under Wine and Proton first: the division-by-zero handler and the savestates (`GetWriteWatch`) are the parts at risk
- [] The plain game on 32-bit x86 Linux: coroutines on an `mmap` stack (after `coro_arm.c`), a SIGFPE division-by-zero handler (after `divzero_win32.c`), the build's Windows-only check lifted
- [] Training mode and savestates: the Windows branches of `port/training` get a POSIX side; the RAM's changed pages tracked through `mprotect` and a signal, or the RAM copied whole, in place of `GetWriteWatch`
- [] Netplay, replays and patches: GekkoNet's netplay already builds for Linux (GGPO goes in v0.9); libcurl in place of WinHTTP (`http_client.c`), a Unix socket and a `.desktop` handler for the `mvc2://` links (`uri_ipc.c`), `dlopen` and a `.so` for the patch loader (`patch_dll.c`), the patch signer built for the host
- [] Packaging: an AppImage or a tarball that carries its own 32-bit SDL3
- [] Cross-play with Windows players
  - The patch id hashes the compiled game, so a Linux build never matches a Windows one: the server's same-patch rule needs an id that does not depend on the platform
  - The maths library's results (glibc against msvcrt) must not desync a match

## Graphics

- [x] Test texture filters (see [graphics-test-results.md](graphics-test-results.md))
  - [x] Bilinear
  - [x] Cubic
  - [x] xBR
  - [x] NNEDI3
  - [x] ArtCNN
- [x] Higher resolution rendering of 3D elements (see [graphics-test-results.md](graphics-test-results.md))
- [x] 16:9 Aspect ratio support (see [graphics-test-results.md](graphics-test-results.md))

# v1.1: Versus CPU improvements and survival mode

- [-] VS CPU with a chosen opponent and difficulty
  - [-] Improve the CPU opponent's AI
    - [] The game's CPU system revamped: the computer's side plays by the human's rules
      - Today the computer's side (`cpu_flag`) cannot use active tag, extra assists or counter-tag, skips the stick motions of special moves, and deals and takes 75% damage at every level of play (`src/pl_com.c`, `src/pl_dmg.c`)
      - [] It can use every mechanic a player can
      - [] It deals and takes full damage: the 75% goes
      - [] Its inputs go through the stick, as a player's do
      - [] The part that decides what to press can be replaced. Today's script lists are dropped: a policy generated from each character's measured moves plays, and the adaptable AI of v1.5 later
      - Arcade keeps its level of play climbing with the time a fight lasts
    - [] Utilize match telemetry to improve the AI
      - [] Use player's character combos
      - [] Common situations that the players find themselves in and attempted solutions the AI could replicate
- [] Survival mode

# v1.2: Netplay and leaderboards server online

## Netplay

- [] Training mode waiting room
  - Places a Ranked or Casual queue once started, player selects
- [] Simulated input delay in training, matching the ping tiers
- [] Online co-op training in private lobbies
- [] Matchmaking
  - Goal: fast matches with a small player base. One queue, few hard filters, and a search that widens quickly
  - [] Fix: a pending match that one player never accepts stays pending forever (`tryMatchQueueLocked` in `netplay-server/internal/lobby/lobby.go`)
    - Pending matches time out after 5 seconds, and the player who accepted goes back into the queue with their original join time
  - [] Replace the accept button with a ping probe
    - Both clients hole-punch and ping each other for about a second
    - If the ping is within both players' filters, the match starts with no button press
    - If not, both players requeue and that pair is skipped for a few minutes
  - [] One central matcher every 250 ms instead of one per connected client
    - Scores every candidate pair on rating gap, ping and wait time, and pairs the best first
    - Can form several matches per tick
  - [] Search widens over time on rating and ping
  - [] Matchmaking uses ping, not region. Regional divisions are only for points and leaderboards
  - [] Rematches reuse the open connection instead of searching again
  - [] Found player info
    - [] If Ranked match, player name displayed only after entering the Versus/Loading screen
      - The server's `match_found` message currently sends both names right away
    - [] Ethernet / Wi-Fi detector
    - [] Ping display
      - 5 tiers
        - Ping displayed in colors from green to red
        1. 0-64 ms (Optimal)
        2. 65-120 ms (Great)
        3. 121-180 ms (Good)
        4. 181-230 ms (Risky/Depends)
        5. +231 ms (More often than not, it'll be a bad experience)
      - [] Colorblind-safe: show the ping number or a bar count next to the color
- [] Ranked match format
  - First to 3 wins
  - [] Between games, players choose:
    - Rematch
    - The loser can change characters
    - The winner can only change their selected assist types
  - [] Once the set has a winner, if both players select rematch, they are moved to a casual lobby
  - [] Disconnects and rage-quits
    - [] The player who stopped responding gets the loss
    - [] Repeat quitters get increasing timeouts
      | Tier | Timeout | Disconnects allowed before the next tier | Clean time per stacked disconnect to reset to no timeout (7x the timeout) |
      |---|---|---|---|
      | 1 | 5 minutes | 4 | 35 minutes |
      | 2 | 10 minutes | 3 | 70 minutes |
      | 3 | 30 minutes | 2 | 3.5 hours |
      | 4 | 1 hour | 1 | 7 hours |
      | 5 | 3 hours | 1 | 21 hours |
      | 6 | 6 hours | 1 | 42 hours |
      | 7 | 12 hours | 1 | 3.5 days |
      | 8 | 24 hours | - | 7 days |
      - Disconnects stack inside a tier and reset the clean-time counter: with 1 minute left to erase one 5-minute disconnect, a second disconnect means 2 x 35 = 70 minutes of clean time are now needed
      - Once the clean time is reached, the player goes straight back to no timeout, not down one tier
      - Reaching the 24-hour tier takes 7 days to go back to no timeout
      - [] Badges while on a timeout tier
        - Tier 2: Unstable Connection
        - Tier 3 and above: Ragequitter
    - [] Connection broken between the players while both still reach the server
      - No result and no penalty, unless it repeats
      - After 3 such breaks within a rolling 2-day window, the player who is the common denominator across the different opponents is assumed to be doing it on purpose, and the breaks count as disconnects for that player
    - [] Desyncs
      - [] Detected by comparing the game state hash on both sides
      - [] Both players are asked whether they want a rematch
        - If both say yes, the set continues from where it stopped with the same score (for example, game 2 of a ranked first to 3)
        - If not, both players return to the netplay menu and the set counts as a no contest, with no effect on either player's rating
- [] Patch distribution
  - The server only matches players on the same patch, so every patch splits the queue until everyone updates
  - [] Auto-updater, or at least a "new patch available" prompt
  - [] In-game patch notes
- [] Blocking and reporting
  - [] Players can mute, block and report other players
  - [] Blocked players are never matched with each other
- [x] Lobbies
  - [] Ranked and Casual
  - [] Should show all public available lobbies
  - [] Split between Ranked and Casual
  - [] Sorted by ping (ascending order, lower ping shows first)
  - [] Can be filtered by Rank
  - [] Player Rank is only displayed once the match has already started
  - [x] Private lobbies
- [/] Leaderboards/ladder
  - [] Top 10 challenges (ranks 14-17, per regional division)
    - Players in ranks 14-17 must defend their position at least once every 7 days, otherwise they are moved to rank 13
      - A week with no challenges counts as defended
    - Rank 13 players can challenge a rank 14 player once a week
    - Rank 14 players can challenge a player in ranks 15, 16 or 17 once a week
    - Players in ranks 14-17 can decline a given player's challenge only once per month
    - If the rank 17 player loses to a rank 14 challenger, they are knocked down to rank 16, and so on down the ladder
    - When a rank 13 challenger beats a rank 14 player, the two players swap places
    - A challenger who loses gets a 💢 next to their player name for two days
  - [] Placement for new players
    - Rating uses Glicko-2 as the server already does (start at 1500, rating deviation 350)
    - The rank is hidden for the first 10 sets, shown as "Placement 1/10" and so on
    - The first rank shown is capped at rank 9
  - Regional divisions
    - Players can change regions
      - [] One region change every 30 days, so players can't move to a weak region to take ranks 14-17
    - Regions have separate points
    - North America
      - United States
        - East Coast
        - Middle America
        - West Coast
    - Central America
    - South America
      - Brazil
        - South
        - Southeast
        - North
        - Northeast
        - Northwest
    - North Africa
    - South Africa
    - Europe
    - Asia
    - Russia
    - China
    - South-east Asia
    - Middle-east
    - Oceania
  - [] 17 ranks
    - Every rank has a Capcom name and a Marvel name, and the player chooses which franchise's names their rank shows
      - Everyone, including opponents, sees a player's rank under the franchise that player chose
    - Names climb from street level to cosmic
    - Rank 14 is reserved for places 4-10 of each regional division
    - Ranks 15-17 are reserved for the top three players of each regional division and tell the series' origin story
    1. Rank 1
       - Capcom: Saikyo-ryu Student (Dan's style)
       - Marvel: Great Lakes Avenger (Marvel's joke team)
    2. Rank 2
       - Capcom: Servbot (Mega Man Legends)
       - Marvel: Doombot (Doctor Doom)
    3. Rank 3
       - Capcom: Shadaloo Soldier (Street Fighter)
       - Marvel: Hand Ninja (Daredevil, Wolverine)
    4. Rank 4
       - Capcom: Mad Gear Brawler (Final Fight)
       - Marvel: Hell's Kitchen Brawler (Daredevil)
    5. Rank 5
       - Capcom: Bushinryu Disciple (Guy's school)
       - Marvel: Danger Room Recruit (X-Men)
    6. Rank 6
       - Capcom: Street Fighter (Street Fighter)
       - Marvel: Hero for Hire (Luke Cage and Iron Fist)
    7. Rank 7
       - Capcom: Tyrant (Resident Evil)
       - Marvel: Weapon X (Wolverine)
    8. Rank 8
       - Capcom: Darkhunter (Darkstalkers, Donovan's title)
       - Marvel: Midnight Son (Blade, Ghost Rider)
    9. Rank 9
       - Capcom: Commando (Captain Commando)
       - Marvel: Avenger (Avengers)
    10. Rank 10
        - Capcom: Special A-Class Strider (Strider)
        - Marvel: Level 10 S.H.I.E.L.D. Agent (Nick Fury's clearance)
    11. Rank 11
        - Capcom: Dark Messiah (Darkstalkers, Jedah's title)
        - Marvel: Herald of Galactus (Silver Surfer)
    12. Rank 12
        - Capcom: Raging Demon (Street Fighter)
        - Marvel: Sorcerer Supreme (Doctor Strange)
    13. Rank 13
        - Capcom: Abyss (MvC2's final boss)
        - Marvel: Phoenix Force (X-Men)
    14. Rank 14, places 4-13 of the region
        - Capcom: New Age Hero (Marvel vs. Capcom 2: New Age of Heroes)
        - Marvel: Punisher (Capcom's 1993 The Punisher beat 'em up)
    15. Rank 15, 3rd place of the region
        - Capcom: Night Warrior (Night Warriors: Darkstalkers' Revenge)
        - Marvel: Child of the Atom (X-Men: Children of the Atom)
    16. Rank 16, 2nd place of the region
        - Capcom: World Warrior (Street Fighter II: The World Warrior)
        - Marvel: Super Hero (Marvel Super Heroes)
    17. Rank 17, 1st place of the region
        - Capcom: Ansatsuken Master (Street Fighter)
        - Marvel: X-Man (X-Men vs. Street Fighter)

      - Each rank has 5 subdivisions (except ranks 14-17)
        1. Entry
        2. Mainstay
        3. Going Up
        4. No Looking Back
        5. Promotion (invisible, this is used to more frequently match up players in the same subdivision but about to be promoted)
- [x] Rollback
  - [x] Replays
    - [x] Patch retrocompatibility
    - [x] Replay takeover
    - [x] Replay database
      - [x] Match search
        - [x] Filter by characters, who won, player, rating, assist, patch

# v1.5: Adaptable AI

Moved from v0.8.50 on 2026-12-03: v1.5 at the earliest.

- [] An adaptable AI that learns the game itself
  - [] Learns how to combo
  - [] Finds new combos
  - [] Invents new strategies for teams whose assists are picked at random
  - [] Plays well enough to compete at a high level
- It plays through the CPU system revamped in v1.1
- [] Before it: the game made as fast as it can be, for faster training
  - Measured on 2026-12-03 in a headless versus fight: the game's step takes 0.23 ms a frame and drawing 8.7 ms

# Unscheduled

## Game

- [] Last-character comebacks: Phoenix Force and Psycho Power
  - Designed on 2026-12-05 as an alternative to MvC3's X-Factor, which was strong enough that some characters were built to take advantage of losing partners
  - [] Only a team with one character alive can activate either. LP+LK+HP+HK activates both, and the situation picks which: Phoenix Force while the activating character is in block or hit stun, Psycho Power while the opponent is. When both are in hit stun, or neither is in stun, it is Phoenix Force
  - [] Each costs 4 levels of the gauge
  - [] One or the other, once per match
  - [] Phoenix Force
    - [] The character bursts with a flaming circle around it: 13 frames of startup, 7 active, 54 of recovery
      - [] Invincible for the first 10 frames of startup
      - [] An opponent hit by the burst is pushed back, at most to midscreen distance. No damage is dealt
      - [] After a hit, a force field around the character keeps the opponent from coming any closer, from any angle, for the whole recovery
      - [] The burst can be blocked and evaded. After a block or a whiff there is no force field, and the opponent may come closer
    - [] One of the dead partners, chosen at random, comes back with 25% of full health and no red health
  - [] Psycho Power
    - [] A laughing dark purple Shadaloo skull appears behind the activating character for 3 seconds
      - [] While the skull is visible, the opponent alone moves 20% slower, their hit stun and block stun included. Longer combos are accepted: the slow-motion lasts only 3 seconds
    - [] 15% more damage and speed for 20 seconds
      - [] The damage bonus applies before damage scaling
      - [] The speed bonus makes attacks faster too, which changes frame data while it lasts. The character becomes harder to control: that is the point of Psycho Power
    - [] Each dead partner can be called as an assist three times
      - [] A plain call brings the assist type picked at character select
      - [] Extra assists (Up or Down + Assist) cost no gauge while Psycho Power lasts, and each one uses up one of the three calls
      - [] Dead assists can be hit, and a hit uses up a call
      - [] A snapback can hit a dead assist: the assist leaves the screen at once, and the last character comes back in as if incoming
- [] Color/palette editor
  - Check feasibility of editing special moves' effects
- [] Classic/Ultimate ruleset toggle
  - [-] Support for the unmodded game will be added eventually
  - [-] Ranked and tournaments allow Classic, kept separate from Ultimate: separate queue, ratings, leaderboards and tournament records
- [-] Controls follow the player
  - Button layout is saved to the account and loads on login with the 6-input arcade password, so tournament players get their layout on any setup
  - [-] SOCD settings for leverless controllers

## Telemetry

Purpose: understand trends and catch bugs and exploits that escape testing. The data must make sense on its own or be readable by an AI model.

- Covers online matches and local versus
- [] Telemetry comes from replays, not from logging during play
  - A replay analyzer re-runs each `.mvc2r` replay headless under its patch's game DLL and writes the events
  - New detectors can be run on old matches
- [] Local versus matches save a replay and upload it
  - Local versus has no logged-in players, so these matches feed trends but not ratings or match history
  - [] Opt-out: uploads are on by default and can be turned off in the options menu
  - [] Without an internet connection, replays are kept and uploaded silently once a connection is available, with no prompts or error messages
- [] Client-only reports: crashes, desyncs (state hash mismatch), stub hits from `mvc2.log`, ping and rollback counts, input device type
- [] Event format
  - One JSON object per line
  - Names instead of IDs (`Sentinel 2HP`, not `0x1a/0x23`)
  - Every event is stamped with its patch
  - [] Data dictionary describing every field
- [] Events: hits, combos, damage, assist calls, active tags, counter-tags, bounces, anti-TOD triggers, deaths and timeouts
- [] Exploit flags
  - The same move sequence repeating (infinites)
  - A hit landing while the defender held the correct guard direction (unblockables)
  - Very high damage for very few resources
  - A character stuck in one state too long, or out of bounds

## Tournament Mode

Purpose: keep track of tournament matches for posterity.

- [] Before each match, the game asks for:
  - Tournament name
  - Stage of the match: pools, top 128, top 64, top 32, top 24, top 16, top 8, winner's quarters, loser's quarters, winner's semis, loser's semis, winner's finals, loser's finals, grand finals
  - Player names, for offline matches
    - Players can log in with their 6-input arcade password, so placements reach their account
    - Players who don't log in play as guests under their typed name and can't earn badges
- [] Date and time are assigned automatically
- [] Stream output: player names, scores and stage written to text files that OBS can read
- [] Every match saves a replay tagged with the tournament, stage and players
  - [] Replays are stored and uploaded once a connection is available, since many venues have no reliable internet
  - [] Replay database search can filter by tournament
- [] Placements are worked out from the stages (double elimination)
  - 1st: grand finals winner
  - 2nd: grand finals loser
  - 3rd: loser's finals loser
  - Top 8: anyone who played a winner's/loser's quarters or later stage
- [] Badges
  - Awarded for top 8, 3rd, 2nd and 1st placements, and last 5 days
  - Other players can see which tournament a badge came from and find its matches
  - The badge shown is the player's highest placement
  - If a player has several concurrent placements, their profile lists the other tournaments
- [] Badge trust checks
  - [] Replay check: suspicious matches are flagged and don't count
    - Players losing without fighting, near-zero or apathetic inputs, never blocking, walking into attacks, rounds ending too fast to be real
    - Uses the telemetry replay analyzer
  - [] Size and consistency check
    - A tournament awards 1st, 2nd and 3rd badges only if at least 8 distinct accounts played in it
    - Top 8 badges need at least 12 distinct accounts, so not every entrant of a small tournament gets one
    - Those accounts need some ranked match history, so fresh alt accounts don't count
    - Stages must follow a valid bracket order: no grand finals without a loser's finals before it
  - [] Optional start.gg or Challonge link
    - Both have public APIs (start.gg GraphQL, Challonge REST)
    - Fills in the stage and player names from the bracket and reads official placements
    - Badges from linked tournaments get a "verified" mark
