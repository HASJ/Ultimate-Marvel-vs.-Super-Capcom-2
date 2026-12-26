# Known bugs, glitches and infinites

The catalog of Marvel vs. Capcom 2's documented bugs, glitches, infinites and unblockables, checked against this repository's code, to be fixed in v0.6.90, before v0.7 starts (the user, 2026-12-16; Beads epic `mvc2-naomi-dc-0cra`).

- [system.md](system.md): the items that belong to no one character (the dead body, the switch glitch, the super flash, snapbacks, assists, unfly), the causes several character glitches share, the rules that bound endless combos in this build, the differences between versions and the tournament rules.
- [characters/](characters/): one page per character, named as in [source_map/characters](../source_map/characters/). Wolverine's bone-claw version is on [07-wolverine.md](characters/07-wolverine.md). Abyss is out of scope and has no page.
- [sources.md](sources.md): where the items come from and what could not be reached.

## How to read an item

Each item has an ID: the character's id and a letter, `G` glitch, `U` unblockable or guard break, `I` infinite or loop, `Q` quirk (an engine oddity players use as a technique), then a number; the system's are `SYS-...`. IDs do not change once given. Each item says what happens and how, who documented it, which versions have it, the code that causes it with the triage's confidence (high, medium, low), whether the Dreamcast build the PC port plays has it, what the mod's rules already do to it, a fix idea, and a recommendation:

- **fix**: a real bug, or a loop PDS does not stop. Listed below, grouped by the change that fixes them.
- **decide**: the user chooses: keep a technique players value or remove it, or run a test first because the code alone does not settle it.
- **covered**: the mod already removed it. Most are infinites that repeat a move PDS counts: a move used a fourth time in one combo starts losing hit stun, and the opponent is freed by about its seventh use. The roadmap's intent asks for loops of at most five repeats; PDS allows about seven uses of one move.
- **keep**: a quirk or technique that harms no one.
- **not in our build**: closed in the Dreamcast build (`BUILD_DATE=20000529`) or never in this code.

No item was settled by running the game. Items that need a run say so.

## Summary

| Page | Glitches | Unblockables | Infinites | Quirks | Fix | Decide | Covered | Keep | Other |
|---|---|---|---|---|---|---|---|---|---|
| [Ryu (00)](characters/00-ryu.md) | 3 | 1 | 1 | 2 | 0 | 1 | 2 | 3 | 1 |
| [Zangief (01)](characters/01-zangief.md) | 2 | 1 | 2 | 4 | 2 | 0 | 3 | 4 | 0 |
| [Guile (02)](characters/02-guile.md) | 2 | 0 | 3 | 1 | 0 | 0 | 3 | 1 | 2 |
| [Morrigan (03)](characters/03-morrigan.md) | 2 | 1 | 5 | 1 | 1 | 1 | 7 | 0 | 0 |
| [Anakaris (04)](characters/04-anakaris.md) | 0 | 2 | 1 | 2 | 2 | 1 | 0 | 2 | 0 |
| [Strider Hiryu (05)](characters/05-strider-hiryu.md) | 1 | 2 | 3 | 0 | 0 | 1 | 4 | 1 | 0 |
| [Cyclops (06)](characters/06-cyclops.md) | 4 | 1 | 3 | 0 | 1 | 2 | 4 | 1 | 0 |
| [Wolverine (07) and Wolverine with bone claws (39)](characters/07-wolverine.md) | 4 | 0 | 6 | 2 | 0 | 4 | 5 | 3 | 0 |
| [Psylocke (08)](characters/08-psylocke.md) | 2 | 1 | 7 | 5 | 0 | 3 | 7 | 5 | 0 |
| [Iceman (09)](characters/09-iceman.md) | 2 | 0 | 2 | 5 | 1 | 1 | 2 | 5 | 0 |
| [Rogue (0a)](characters/0a-rogue.md) | 3 | 0 | 5 | 2 | 1 | 3 | 5 | 1 | 0 |
| [Captain America (0b)](characters/0b-captain-america.md) | 1 | 0 | 0 | 4 | 0 | 3 | 0 | 2 | 0 |
| [Spider-Man (0c)](characters/0c-spider-man.md) | 3 | 0 | 0 | 0 | 1 | 2 | 0 | 0 | 0 |
| [Hulk (0d)](characters/0d-hulk.md) | 1 | 0 | 2 | 1 | 0 | 2 | 2 | 0 | 0 |
| [Venom (0e)](characters/0e-venom.md) | 9 | 1 | 0 | 0 | 4 | 2 | 1 | 3 | 0 |
| [Doctor Doom (0f)](characters/0f-doctor-doom.md) | 1 | 3 | 4 | 0 | 1 | 2 | 3 | 2 | 0 |
| [Tron Bonne (10)](characters/10-tron-bonne.md) | 1 | 0 | 5 | 1 | 0 | 2 | 4 | 1 | 0 |
| [Jill (11)](characters/11-jill.md) | 1 | 2 | 3 | 1 | 0 | 2 | 4 | 1 | 0 |
| [Hayato (12)](characters/12-hayato.md) | 1 | 0 | 4 | 1 | 1 | 0 | 4 | 1 | 0 |
| [Ruby Heart (13)](characters/13-ruby-heart.md) | 3 | 2 | 3 | 1 | 2 | 1 | 3 | 3 | 0 |
| [SonSon (14)](characters/14-sonson.md) | 3 | 1 | 1 | 0 | 1 | 2 | 1 | 1 | 0 |
| [Amingo (15)](characters/15-amingo.md) | 3 | 0 | 6 | 2 | 0 | 4 | 6 | 1 | 0 |
| [Marrow (16)](characters/16-marrow.md) | 1 | 0 | 1 | 0 | 0 | 1 | 1 | 0 | 0 |
| [Cable (17)](characters/17-cable.md) | 4 | 2 | 6 | 3 | 2 | 2 | 4 | 7 | 0 |
| [Chun-Li (1b)](characters/1b-chun-li.md) | 1 | 2 | 4 | 1 | 0 | 1 | 5 | 2 | 0 |
| [Mega Man (1c)](characters/1c-mega-man.md) | 4 | 1 | 4 | 0 | 1 | 3 | 5 | 0 | 0 |
| [Roll (1d)](characters/1d-roll.md) | 4 | 0 | 3 | 0 | 0 | 4 | 3 | 0 | 0 |
| [Akuma (1e)](characters/1e-akuma.md) | 2 | 0 | 5 | 1 | 0 | 1 | 5 | 2 | 0 |
| [B.B. Hood (1f)](characters/1f-b-b-hood.md) | 2 | 1 | 9 | 1 | 0 | 0 | 9 | 4 | 0 |
| [Felicia (20)](characters/20-felicia.md) | 2 | 1 | 4 | 0 | 1 | 1 | 3 | 2 | 0 |
| [Charlie (21)](characters/21-charlie.md) | 0 | 0 | 4 | 1 | 0 | 0 | 4 | 1 | 0 |
| [Sakura (22)](characters/22-sakura.md) | 0 | 2 | 8 | 2 | 1 | 0 | 9 | 2 | 0 |
| [Dan (23)](characters/23-dan.md) | 1 | 1 | 4 | 2 | 0 | 1 | 3 | 4 | 0 |
| [Cammy (24)](characters/24-cammy.md) | 1 | 0 | 7 | 2 | 0 | 2 | 6 | 2 | 0 |
| [Dhalsim (25)](characters/25-dhalsim.md) | 2 | 1 | 3 | 3 | 2 | 1 | 3 | 3 | 0 |
| [M. Bison (26)](characters/26-m-bison.md) | 2 | 2 | 2 | 2 | 2 | 3 | 1 | 2 | 0 |
| [Ken (27)](characters/27-ken.md) | 1 | 1 | 1 | 0 | 0 | 1 | 2 | 0 | 0 |
| [Gambit (28)](characters/28-gambit.md) | 2 | 1 | 2 | 0 | 2 | 0 | 1 | 2 | 0 |
| [Juggernaut (29)](characters/29-juggernaut.md) | 1 | 2 | 1 | 1 | 0 | 0 | 1 | 4 | 0 |
| [Storm (2a)](characters/2a-storm.md) | 1 | 1 | 4 | 2 | 1 | 0 | 4 | 3 | 0 |
| [Sabretooth (2b)](characters/2b-sabretooth.md) | 1 | 1 | 1 | 2 | 2 | 1 | 1 | 1 | 0 |
| [Magneto (2c)](characters/2c-magneto.md) | 3 | 3 | 14 | 2 | 2 | 2 | 12 | 6 | 0 |
| [Shuma-Gorath (2d)](characters/2d-shuma-gorath.md) | 5 | 2 | 3 | 1 | 2 | 4 | 2 | 3 | 0 |
| [War Machine (2e)](characters/2e-war-machine.md) | 2 | 0 | 5 | 2 | 1 | 0 | 6 | 2 | 0 |
| [Silver Samurai (2f)](characters/2f-silver-samurai.md) | 3 | 1 | 3 | 3 | 1 | 2 | 3 | 4 | 0 |
| [Omega Red (30)](characters/30-omega-red.md) | 4 | 0 | 6 | 1 | 1 | 6 | 3 | 1 | 0 |
| [Spiral (31)](characters/31-spiral.md) | 3 | 2 | 5 | 1 | 0 | 3 | 5 | 3 | 0 |
| [Colossus (32)](characters/32-colossus.md) | 4 | 0 | 0 | 1 | 1 | 1 | 0 | 3 | 0 |
| [Iron Man (33)](characters/33-iron-man.md) | 1 | 2 | 5 | 1 | 1 | 0 | 6 | 2 | 0 |
| [Sentinel (34)](characters/34-sentinel.md) | 4 | 3 | 3 | 2 | 4 | 3 | 3 | 2 | 0 |
| [Blackheart (35)](characters/35-blackheart.md) | 0 | 2 | 5 | 2 | 0 | 0 | 7 | 2 | 0 |
| [Thanos (36)](characters/36-thanos.md) | 2 | 1 | 2 | 0 | 0 | 1 | 2 | 2 | 0 |
| [Jin (37)](characters/37-jin.md) | 2 | 2 | 4 | 0 | 4 | 0 | 3 | 1 | 0 |
| [Captain Commando (38)](characters/38-captain-commando.md) | 2 | 1 | 3 | 1 | 0 | 0 | 1 | 5 | 1 |
| [Servbot (3a)](characters/3a-servbot.md) | 5 | 0 | 1 | 2 | 3 | 3 | 1 | 1 | 0 |
| [Game system (rules shared by all characters)](system.md) | 12 | 4 | 5 | 7 | 6 | 1 | 2 | 19 | 0 |
| **Total** | 136 | 60 | 203 | 84 | 58 | 87 | 196 | 138 | 4 |

## The fixes

Each group is one change, or a few changes in one place, and closes every item listed with it. The causes are on the items' pages and in [system.md](system.md), Shared causes. The fix numbers do not change when a group is dropped, so F1, F3, F7 and F29 are missing from the list.

- [x] **F2. A fighter left standing at vital 0** ([SYS-G2](system.md)): nothing sends a standing fighter at 0 into the KO, so it keeps acting (Graveyard, Slow Death, the dead Mega Man's Buster). A safety net in `pl_move_fight`: [0e-G2](characters/0e-venom.md), [0e-G3](characters/0e-venom.md), [0e-G4](characters/0e-venom.md), [1c-G1](characters/1c-mega-man.md), [26-G1](characters/26-m-bison.md). Bead 0cra.3, issue #463.
- [x] **F4. The A2 snapback leaves `atck_level` at 2** ([SYS-G4](system.md)): tables of two entries are then read at index 2 (Gambit's Cajun Strike flies off screen; Ruby Heart's ghost): [28-G1](characters/28-gambit.md), [13-G1](characters/13-ruby-heart.md). Bead 0cra.5, issue #461.
- [x] **F5. The variable counter tests only slot 1** ([SYS-G5](system.md), the Alpha Counter glitch). Bead 0cra.6, issue #460.
- [x] **F6. A hit on an armoured fighter in a throw's freeze or bounce leaves it invisible or crashes the game** ([SYS-G12](system.md), the Ice Metal glitch): the armour branch of `pl_damage`: [01-G1](characters/01-zangief.md), [09-G1](characters/09-iceman.md), [2c-G3](characters/2c-magneto.md), [2f-G1](characters/2f-silver-samurai.md), [32-G4](characters/32-colossus.md). Bead 0cra.7, issue #459.
- [x] **F8. Startup frames without the attack flag cannot be pre-guarded** ([SYS-U2](system.md)): a data audit of the animations: [0f-U1](characters/0f-doctor-doom.md) (Doom's 2HK), [22-U1](characters/22-sakura.md) (the change to Dark Sakura), [25-U1](characters/25-dhalsim.md) (Yoga Strike, which made an assist timed on it unblockable), [34-U1](characters/34-sentinel.md) (Sentinel's crouching laser), and Anakaris's Coffin Fall, found by the audit. Bead 0cra.9, issue #457.
- [x] **F9. Two captures share one fighter's catch fields** (Cable's Timelock): the grenade read its victim through Cable's `catch_w`, which a capture assist overwrites: [17-G1](characters/17-cable.md), [0c-G1](characters/0c-spider-man.md). Bead 0cra.10, issue #456.
- [x] **F10. A rotation left on a released fighter** (upside down): clear it on the air release, and stop Omega Red's Coil from placing a fighter it no longer holds: [0e-G6](characters/0e-venom.md), [30-G1](characters/30-omega-red.md), [17-G3](characters/17-cable.md). Bead 0cra.11, issue #455.
- [x] **F11. Unfly becomes a move for every flier** ([SYS-Q2](system.md), [34-G1](characters/34-sentinel.md); the user, 2026-12-16; done): the glitch is removed (`act_air_recover` stops filling the jump-attack counters, which also takes Morrigan's Shell Pierce use, [03-Q1](characters/03-morrigan.md); hers becomes part of her character, F31), and every flier gets unfly as a move: 22+KK takes off in half the time of the normal flight with unfly on, in a flight it only turns it on, and it spends meter to stay on, as [Sentinel's balance doc](../balance/marvel/sentinel.md) planned (a badge while it is on, 25% more gauge for an assist call during it). The fliers with a flight mode: Doctor Doom, Dhalsim (Yoga Float), M. Bison, Storm, Magneto, War Machine, Iron Man and Sentinel; check that 22+KK is free in each one's commands. Pages: [26-Q2](characters/26-m-bison.md), [2a-Q2](characters/2a-storm.md), [2c-Q1](characters/2c-magneto.md), [2e-Q1](characters/2e-war-machine.md), [33-Q1](characters/33-iron-man.md). Bead 0cra.12, issue #454.
- [x] **F12. Sentinel's flight state**: the blue flame stayed after a DHC chain ([34-G2](characters/34-sentinel.md)); the flight timer cut a hyper in progress ([34-G3](characters/34-sentinel.md)). Bead 0cra.13, issue #453.
- [x] **F13. A hyper check that writes before it tests the gauge**: Hayato's Plasma Lock ([12-G1](characters/12-hayato.md)); the same order was in Guile's Sonic Boom and Charlie's Moonsault Slash. Bead 0cra.14, issue #452.
- [x] **F14. Ruby Heart's Start button glitch**: two unmasked reads of the stick ([13-G2](characters/13-ruby-heart.md)). Bead 0cra.15, issue #451.
- [x] **F15. SonSon's POW fruit re-hits when it strikes a fighter and an object together** (100+ hits against the Servbot team hyper): [14-G3](characters/14-sonson.md), [3a-G2](characters/3a-servbot.md). Bead 0cra.16, issue #450.
- [x] **F16. Gambit's Royal Flush loop count can go stale** when its effect cannot be made (the "999 hit" glitch with the Servbot team hyper, cause low): [3a-G1](characters/3a-servbot.md); [28-G2](characters/28-gambit.md) is the same glitch. Bead 0cra.17, issue #449.
- [x] **F17. Zangief falls below the floor** when the last grab of his Final or Ultimate Atomic Buster misses: [01-G2](characters/01-zangief.md). Bead 0cra.18, issue #448.
- [x] **F18. Anakaris's curse clears PDS**, so the curse loop is endless: [04-I1](characters/04-anakaris.md). Bead 0cra.19, issue #447.
- [x] **F19. Cyclops's Super Optic Blast aims one step lower from the right side**: [06-G1](characters/06-cyclops.md). Bead 0cra.20, issue #446.
- [x] **F20. A grab hyper is lost when an assist hits between its hit and its hold** (Good Night Sugar and ten other moves of the 22 files that use `pl_sp_catch_ck`): [0a-G2](characters/0a-rogue.md). Bead 0cra.21, issue #445.
- [x] **F21. Dan's Premium Sign hits are marked as hyper combo hits**: [23-G1](characters/23-dan.md). Kept as it is (the user, 2026-12-16): no fix. Bead 0cra.22, issue #444, closed.
- [x] **F22. Dhalsim freezes when a Yoga Flame or Yoga Blast flame ends early**: [25-G2](characters/25-dhalsim.md). Bead 0cra.23, issue #443.
- [x] **F23. Sabretooth's Birdie checks**: a Hyper Birdie while a Birdie is out ([2b-G1](characters/2b-sabretooth.md)); a DHC into Weapon X Rush came out as Berserker Claw X ([2b-Q2](characters/2b-sabretooth.md)). Bead 0cra.24, issue #442.
- [x] **F24. Vital numbers the 200 bar did not scale**: Jin's Saotome Shine started at 25% instead of the original 34.7% ([37-G1](characters/37-jin.md)); Servbot's damage smoke ([3a-G5](characters/3a-servbot.md)). Both are the mod's own; an audit of the literal vital numbers in the code found one more, in a row of `vital_rate_tbl` (`src/chrdef.c`) that nothing reads. Bead 0cra.25, issue #441.
- [x] **F25. Jin's taunt loop**: the level-3 taunt re-armed its hit as long as the player mashed, inside one use PDS never counts again: [37-I1](characters/37-jin.md). Bead 0cra.26, issue #440.
- [x] **F26. Felicia's Please Help Me holds the opponent forever**: a kitty left from the use before overwrites the new one's catch flag: [20-G1](characters/20-felicia.md). Bead 0cra.27, issue #439.
- [x] **F27. Anakaris falls faster from his fourth air special in a super jump** ([04-Q1](characters/04-anakaris.md); the user, 2026-12-16): the air stall stays, but from the fourth air special in one super jump his fall speeds up; the speed is set by trying it (4 dots a frame). Bead 0cra.30, issue #470.
- [x] **F28. Jin's Blodia beam gap and the Vulcan guard against a jumper** ([37-U1](characters/37-jin.md), [37-U2](characters/37-jin.md); the user, 2026-12-16): the beam keeps its hit registered every frame, so a defender behind a hit assist keeps its guard; the air guard picks its direction with `>=`, as the hold does; the flash case is kept (SYS-U1). A test run first for each. A downed fighter still cannot guard a hit on the ground, the game's rule for everybody. Bead 0cra.31, issue #469.
- [x] **F30. Snapback juggles fall faster as the same move repeats** ([SYS-I3](system.md); the user, 2026-12-16): the rule is for snapback juggles only. The snapback juggles and the double snap stay, but the victim falls a little faster each time the attacker repeats the same move, and its fall goes back to normal when the attacker does something else. A new rule next to PDS (25% a repeat). Bead 0cra.33, issue #467.
- [x] **F31. Morrigan keeps attacking after a Shell Pierce, as part of her character** ([03-Q1](characters/03-morrigan.md); the user, 2026-12-16): F11 takes away her Shell Pierce unfly; instead, after a Shell Pierce she can keep attacking in the air (lp, lk, 2HK, lp, Soul Fist) in any jump, with no air recovery needed, no meter and no limit: after a Shell Pierce her air attacks are not counted (the user, 2026-12-16). Bead 0cra.34, issue #471.
- [x] **F32. Mystic Stare's eyes keep their fuse when Shuma leaves, and stay glued to an opposing assist** ([2d-U1](characters/2d-shuma-gorath.md); the user, 2026-12-17 and 2026-12-21): a tag, a DHC or a Variable Counter no longer makes the stuck eyes explode at once (`shl2d_00_keep` set their timers to 1 on `N_CHANGE`); they stay for their normal fuse (`shl2d_00_fly`: 120 frames since `v0.6.86.12.0`, 480 before), so the incoming hyper no longer meets a victim in the explosion's hit stun. The eyes Shuma places as an assist keep their normal duration too and no longer explode when they stick. Eyes that stick to an opposing assist no longer explode either: they stay glued to that character after the assist leaves, their timer ticks only while that character is the point, and otherwise only another Mystic Stare that hits it sets them off (the user, 2026-12-21). The explosion itself stays unblockable. A test run of each route first. Bead 0cra.42, issue #489.
- [x] **F33. Mystic Stare's eyes never explode while their victim is held** ([2d-Q1](characters/2d-shuma-gorath.md); the user, 2026-12-17): if the fuse runs out during a hold or a throw, by anyone, the eyes wait and explode 1 frame after the hold ends; `shl2d_00_keep` did not look at the victim, and Shuma's own throw took the eyes off. In the same function as F32; the assist's eyes follow the same rule. A test run of each hold first. Bead 0cra.43, issue #490.
- [x] **F39. Unfly drains one gauge level every 5 seconds** ([SYS-Q2](system.md); the user, 2026-12-24): F11 gave the move a level every 10 seconds. `UNFLY_DRAIN_FRAMES` (`include/pl_unfly.h`) is 300, 600 before; a hit still ends unfly. Bead 0cra.50.
- [x] **F36. Sho's shuriken can be guarded at point blank, called in the air or on the ground** (the user, 2026-12-24; found by F8's check): Captain Commando's air 22+LP hit an opponent who had held back all along, and so did the ground 22+LP with Commando's back to the wall and a large or a crouching opponent right in front of him. Sho's wind-up was not in the list a defender reads (`em_atck_out_ck`, `src/pl_act.c`), and the shuriken reaches a close opponent as it leaves the hand or one or two frames later. Now his throw pose counts as an attack on both calls (`shl38_00_shuriken_move`, `src/shl38_00.c`); its damage, speed and timing and the other helpers are unchanged. Bead 0cra.47.
- [x] **F38. Shuma-Gorath: Mystic Stare with LP+HP, and only a hit on him takes his eyes off** (the user, 2026-12-24): `[4]6LP+HP` is a third Mystic Stare, whose eyes fly on until they leave the screen or meet something, with HP's speed, start-up and damage (`stare_ck`, `stare_second_ck`, `src/s_pl2d.c`; `shl2d_00_fly`, `src/shl2d_00.c`). Chaos Dimension no longer takes off the stuck eyes, nor his own throw those in flight (`shl2d_00_keep`, `shl2d_00_fly`); a hit, a throw or a hold on him, or his KO, still takes off both. F32 and F33 stay as they are. Bead 0cra.49.
- [x] **F34. Hayato's Plasma Combos come out again** ([12-I1](characters/12-hayato.md), [12-I2](characters/12-hayato.md); the user, 2026-12-22: "give the priority to the plasma combos but still allow other chain/rebeat cancels"): where the button pressed is the next step of a Plasma Combo, that step comes out; every other press cancels as reverse beat allows. Reverse beat dropped every chain level above 2. After F13, or the Plasma Lock ([12-G1](characters/12-hayato.md)) returns with them. Bead 0cra.45, issue #588.
- [x] **F35. A refused command changes nothing, for the rest of the cast** (found with F13; the user, 2026-12-22: "fix everything"): a command refused for the gauge, a shot still out or the moment spent the jump's one air special (Akuma, Cable, Colossus, Dhalsim, Doctor Doom, Hayato, Iron Man, Magneto, Ruby Heart, Silver Samurai, SonSon, Spider-Man, War Machine) or changed the move under way (Storm's Lightning Attack, everyone's snapback). No item of the catalog describes it. Bead 0cra.46.
- [x] **F37. Grab hypers pick up an opponent the assist has floored** (the user, 2026-12-24: "grab hypers: yes"; found by F20): a hyper whose hit becomes a hold takes an opponent on the floor when a partner's hit put him there. Whom the attacker floored himself is still not taken, nor does a grab special take one. Bead 0cra.48.
- [x] **F40. Leaving a Plasma Combo gives Hayato three hits at 100%** (the user, 2026-12-24: "leaving a plasma combo raises the scaling back to 100% for the next three hits"): once a combo, when he cancels out of a step into anything but the next step; the combo's scaling and the 65% are both lifted, PDS is not. On top of F34. Bead 0cra.51.

Dropped (the user, 2026-12-17: the system bugs SYS-G1, SYS-G3, SYS-G7, SYS-G11, SYS-U1 and SYS-I1 are kept):

- F1 (bead 0cra.2, issue #464): holds and shots outlive their owner after a DHC or a tag ([SYS-G3](system.md)), beads closed.
- F3 (0cra.4, #462): the dead body glitch ([SYS-G1](system.md), [SYS-I1](system.md)), beads closed.
- F7 (0cra.8, #458): hits during or just after the super flash cannot be guarded ([SYS-U1](system.md)), beads closed.
- F29 (0cra.32, #468): an assist hits twice when a hyper flash starts on its hit frame ([SYS-G7](system.md)), beads closed.

## Decisions for the user

The user's rulings of 2026-12-16 and 2026-12-17 are written into each item's Recommendation line:

- [x] Unfly: removed from every flier and made a move, 22+KK, that takes off faster and spends meter to stay on (F11).
- [x] The switch glitch and the first-attack glitch: kept ([SYS-Q1](system.md)).
- [x] Juggernaut's power-up through a tag: kept ([SYS-G6](system.md), [29-G1](characters/29-juggernaut.md)).
- [x] The double snap and the snapback's kill frames: kept ([SYS-Q3](system.md), [SYS-G10](system.md), [06-G2](characters/06-cyclops.md)).
- [x] Snapback juggles: kept, with a faster fall while the same move repeats (F30; [SYS-I3](system.md), [2a-G1](characters/2a-storm.md)).
- [x] The dead body: kept, hittable after the KO as today ([SYS-G1](system.md), [SYS-I1](system.md), [2c-I7](characters/2c-magneto.md); the user, 2026-12-17; F3 dropped).
- [x] Dan's Premium Sign: kept as it is (F21, [23-G1](characters/23-dan.md)).
- [x] Ryu may have several ground fireballs at once ([00-G1](characters/00-ryu.md)).
- [x] Anakaris's air stall: he falls faster from his fourth air special in a super jump (F27, [04-Q1](characters/04-anakaris.md)).
- [x] Strider and Doom's trap, kept ([05-I1](characters/05-strider-hiryu.md)); Iceman takes no chip from shots, kept ([09-Q1](characters/09-iceman.md)).
- [x] Thanos's Gauntlet Reality after a delayed hyper combo stays unblockable ([36-U1](characters/36-thanos.md)).
- [x] Jin's Blodia Punch follow-ups and the Vulcan and Cyclone: fixed (F28, [37-U1](characters/37-jin.md), [37-U2](characters/37-jin.md)).
- [x] Captain Commando's assist that hits twice on the flash: kept ([38-G2](characters/38-captain-commando.md), [SYS-G7](system.md); the user, 2026-12-17; F29 dropped).
- [x] Morrigan's Shell Pierce follow-up becomes part of her character, with no air recovery, no meter and no limit (F31, [03-Q1](characters/03-morrigan.md)).
- [x] Shuma-Gorath's Mystic Stare: the eyes stay for their normal duration and are not set off by Shuma's tag, DHC or Variable Counter, nor at once when Shuma's assist puts them on (F32, [2d-U1](characters/2d-shuma-gorath.md); the user, 2026-12-17).
- [x] Shuma-Gorath's Mystic Stare on an opposing assist: the eyes "should also stop exploding. they stay glued to the assist even after they move away and should only explode if hit by mystic stare again or when they become the point but their timer runs as normally. the timer only ticks if they have become point characters, never as an assist" (F32, [2d-U1](characters/2d-shuma-gorath.md); the user, 2026-12-21).
- [x] Shuma-Gorath's Mystic Stare during a hold: the eyes never explode while their victim is held, and go off 1 frame after the hold ends (F33, [2d-Q1](characters/2d-shuma-gorath.md); the user, 2026-12-17).
- [x] Dhalsim's Yoga Float counts as a flight and takes the 22+KK unfly (F11).
- [x] Jin's 37-U1 is the beam gap only; a downed fighter still cannot guard a hit on the ground (F28).
- [x] F30's faster fall is for snapback juggles only.
- [x] The step's version: v0.6.90.
- [x] Kept (the user, 2026-12-17): holds and shots outliving their owner after a DHC or a tag ([SYS-G3](system.md)), with the Venom, Hood, Cable and Thanos items that rest on it: [0e-G1](characters/0e-venom.md), [0e-G5](characters/0e-venom.md), [0e-G7](characters/0e-venom.md), [1f-G1](characters/1f-b-b-hood.md), [1f-G2](characters/1f-b-b-hood.md), [17-G2](characters/17-cable.md), [36-G1](characters/36-thanos.md), and [1e-G2](characters/1e-akuma.md), the Akuma case that follows the Hood and Venom glitch (F1 dropped).
- [x] Kept (the user, 2026-12-17): hits in and just after the super flash stay unguardable for a defender not already guarding ([SYS-U1](system.md)), with the flash unblockables [08-U1](characters/08-psylocke.md), [0f-U2](characters/0f-doctor-doom.md), [13-U1](characters/13-ruby-heart.md), [14-U1](characters/14-sonson.md), [17-U1](characters/17-cable.md), [1f-U1](characters/1f-b-b-hood.md), [20-U1](characters/20-felicia.md), [23-U1](characters/23-dan.md), [29-U1](characters/29-juggernaut.md), [2b-U1](characters/2b-sabretooth.md), [2c-U1](characters/2c-magneto.md), [2d-U2](characters/2d-shuma-gorath.md), [2f-U1](characters/2f-silver-samurai.md), [33-U1](characters/33-iron-man.md), [34-U2](characters/34-sentinel.md), the flash case of [37-U2](characters/37-jin.md) (its equal-x case stays F28) and [36-U1](characters/36-thanos.md) (F7 dropped).
- [x] Kept (the user, 2026-12-17): the triple assist ([SYS-G11](system.md)).
- [x] Hayato's Plasma Combos: "give the priority to the plasma combos but still allow other chain/rebeat cancels" (F34; the user, 2026-12-22).
- [x] Leaving a Plasma Combo: the next three hits do 100%, once a combo (F40; the user, 2026-12-24).
- [x] A grab hyper picks up an opponent the assist has just floored (F37; the user, 2026-12-24).

Still open, by page (the items marked **decide**):

- [?] The items that need a test run before anything is decided (each says so).

- [?] [Ryu (00)](characters/00-ryu.md): 00-G3 Venom bug on Shin Shoryuken (Joo pattern 207)
- [?] [Morrigan (03)](characters/03-morrigan.md): 03-G1 Off-screen glitches (Variable Combination arc; Vernier Dash after an air block)
- [?] [Anakaris (04)](characters/04-anakaris.md): 04-U2 Cobra Strike after a wake-up seems unblockable (CPU)
- [?] [Strider Hiryu (05)](characters/05-strider-hiryu.md): 05-U2 Unconfirmed: c.HK after the flying screen, and the orb walk-under
- [?] [Cyclops (06)](characters/06-cyclops.md): 06-G3 Amingo bug: the rising kick falls forever; 06-G4 A long combo that keeps both fighters off the screen
- [?] [Wolverine (07) and Wolverine with bone claws (39)](characters/07-wolverine.md): 07-G1 Bone Weapon X catches an assist and carries on; 07-G2 Bone Weapon X repeats itself (unreproduced report); 07-G3 Air throw freezes both fighters (after a Thanos capture assist, or on an incoming fighter); 07-G4 623KK: a freeze makes him rise endlessly
- [?] [Psylocke (08)](characters/08-psylocke.md): 08-G1 Her flip kicks (4HK, 6HK) count as grounded in mid-air; 08-G2 War Machine stuck "flashing in the corner" after a Psy-Blast in the air; 08-Q5 Psy-Blade sends a corpse straight up
- [?] [Iceman (09)](characters/09-iceman.md): 09-G2 Arctic Attack under the "Venom bug": endless ice
- [?] [Rogue (0a)](characters/0a-rogue.md): 0a-G1 Rogue teleport: s.MK after d.LP, d.MP puts her on the opponent's far side; 0a-G3 The "drain bug": the drained state changes how moves behave; 0a-Q1 The stolen-move checks in her code can never be true
- [?] [Captain America (0b)](characters/0b-captain-america.md): 0b-G1 Final Justice: a hyper cancel after the first hit leaves the opponent hanging in the air; 0b-Q3 Hyper Stars & Stripes may cross up underneath the opponent mid-juggle; 0b-Q4 Bison's Psycho Crusher against an assist Captain America: the shield moves and hits nothing
- [?] [Spider-Man (0c)](characters/0c-spider-man.md): 0c-G2 Web Swing freezes if its chain never shows; 0c-G3 Turn-around bug: the main's facing flips at fixed intervals after a chain hit and a Spider-Man swing
- [?] [Hulk (0d)](characters/0d-hulk.md): 0d-G1 Double Gamma Crush: the Crush hits twice when an assist holds the opponent in the air; 0d-Q1 An unmashable Gamma Crush: the meteor hits before the victim lands
- [?] [Venom (0e)](characters/0e-venom.md): 0e-G8 Venom throw bug (P throw: victim free after a "cocoon"); 0e-G9 Joo's "Venom bug" family (counter overflows on other characters)
- [?] [Doctor Doom (0f)](characters/0f-doctor-doom.md): 0f-G1 Joo's "counter bug" moves the opponent (H Viper into a delayed Photon Array); 0f-I4 Joo's pattern 78: "chain, immediate second jump" (develops into an infinite)
- [?] [Tron Bonne (10)](characters/10-tron-bonne.md): 10-G1 Lunch Rush: Servbots run past without hitting; only the first of two opponents is hit; 10-I3 "Tron's Flying Screen infinite" (video title only) and the "2 infinites" count
- [?] [Jill (11)](characters/11-jill.md): 11-G1 Tyrant Escape: the hand waits forever for a victim who does not fall; a freed victim freezes in the air; 11-U1 The zombies are unblockable unless the opponent is already guarding
- [?] [Ruby Heart (13)](characters/13-ruby-heart.md): 13-G3 Joo's barrel bug and low-altitude bug (hitting the partner with Ruby's barrel or chain)
- [?] [SonSon (14)](characters/14-sonson.md): 14-G1 POW freeze: a DHC or super cancel during the fruit (the game freezes until time runs out); 14-G2 POW cancelled into Ouroboros (or any DHC hyper): the camera rises, the opposing characters disappear
- [?] [Amingo (15)](characters/15-amingo.md): 15-G1 Law of Plants underground with the "Zangief bug"; 15-G2 "Amingo bug" (named family, shown on Cyclops); 15-G3 Barrel state: Amingo's normals and 214P do damage 0; 15-Q2 d.HK as a swap blow-off attacker
- [?] [Marrow (16)](characters/16-marrow.md): 16-G1 Two Bone-merangs at once ("chaos bug")
- [?] [Cable (17)](characters/17-cable.md): 17-G4 Time Flip clone copies Cable's own motion; 17-Q3 Facing-flip (振り向き) in combos
- [?] [Chun-Li (1b)](characters/1b-chun-li.md): 1b-G1 Senretsukyaku: the hits break and the opponent can guard the rest
- [?] [Mega Man (1c)](characters/1c-mega-man.md): 1c-G2 Leaf Shield near death: the life bar goes and the shots never stop (2022 clip); 1c-G3 Leaf Shield and body hit at the same time make a corpse; 1c-G4 "Rush" glitch and bug flight (Venom bug)
- [?] [Roll (1d)](characters/1d-roll.md): 1d-G1 One-hit-limiter state is lost with Cable alpha and the bug; 1d-G2 Drain bug shown for Rockman as "Roll04"; 1d-G3 Two projectiles on screen (Joo's pattern 171, "Roll05"); 1d-G4 Beat Plane "Rush" with the Venom bug, bug flight (Roll11, Roll12) and the Leaf Shield corpse
- [?] [Akuma (1e)](characters/1e-akuma.md): 1e-G1 The air Tatsumaki Zankuukyaku does more damage than a Hyper Combo (shared with Ken)
- [?] [Felicia (20)](characters/20-felicia.md): 20-G2 Venom bug on Super Sand Splash into Please Help Me (Joo Felicia17)
- [?] [Dan (23)](characters/23-dan.md): 23-Q2 Otoko Michi leaves Dan at 1 life
- [?] [Cammy (24)](characters/24-cammy.md): 24-G1 Killer Bee Assault keeps diving at an off-screen target (the Cammy half of the Gambit glitch); 24-I2 "One corner infinite" (unnamed)
- [?] [Dhalsim (25)](characters/25-dhalsim.md): 25-G1 Yoga Teleport resets every air counter, so he can teleport and air dash forever
- [?] [M. Bison (26)](characters/26-m-bison.md): 26-G2 Knee Press Nightmare cancelled from the slide misses, then does one huge hit; Joo: 236+KK "sprite gets stuck"; 26-U1 Psycho Field as an assist can guard-break if the opponent pushblocks it; 26-I2 Exploding-orb hyper juggled in the corner "infinitely"
- [?] [Ken (27)](characters/27-ken.md): 27-G1 Air Hurricane Kick (j.QCB+K) does more damage than his Hyper Combos, and "ignores damage scaling"
- [x] [Gambit (28)](characters/28-gambit.md): 28-G2 Servbot and Gambit "999 hit" glitch: Royal Flush keeps repeating until a DHC (Dreamcast only): fixed with F16
- [?] [Sabretooth (2b)](characters/2b-sabretooth.md): 2b-Q1 Jump kicks do not use up the kick allowance of a normal jump (the "one chain exception")
- [?] [Magneto (2c)](characters/2c-magneto.md): 2c-G1 Shockwave makes Sentinel's assist drones steerable; 2c-I9 HK throw on landing, repeated (corner)
- [?] [Shuma-Gorath (2d)](characters/2d-shuma-gorath.md): 2d-G1 Chaos bug: cross and support states after a Chaos Dimension and a tag; 2d-G2 Chaos Dimension: forced motion, a repeated hyper, blow-up on a point change; 2d-G5 Frozen-pose hurtbox; 2d-I2 Corner infinite on Sentinel
- [?] [Silver Samurai (2f)](characters/2f-silver-samurai.md): 2f-G3 Venom bug and shuriken duplication; shuriken loses hits; 2f-Q3 Cannot be thrown while crouching
- [?] [Omega Red (30)](characters/30-omega-red.md): 30-G2 Air hyper and `236K` freeze when the coil does not hit; 30-G3 DHC out of the Carbonadium Smasher hold: Omega Red vanishes, the opponent spins up; 30-G4 Alpha assist: screen lock release and reversed facing or blow direction; 30-I3 Coil drain and throw loop (vertical coil, upward throw, repeat); 30-I4 Theoretical infinite on big characters; 30-I6 "Orange Omega Red / Doom" corner trap
- [?] [Spiral (31)](characters/31-spiral.md): 31-G1 Spiral teleport: Metamorphose and jumping LP switch sides with Juggernaut; 31-G3 Super flash before the teleport: she "stayed up there"; 31-I3 Block-stun traps with Sentinel Ground, Sabretooth and Doom (permanent blockstun)
- [?] [Colossus (32)](characters/32-colossus.md): 32-G2 Variable Counter: the hitbox vanishes under the counter bug
- [?] [Sentinel (34)](characters/34-sentinel.md): 34-G4 Magneto's Shockwave makes Sentinel's assist drones steerable; 34-I3 Drone traps in block stun (with Blackheart, Wolverine, Doom, Spiral); 34-Q2 The air throw's hand and a start value outside the screen edge (Joo)
- [?] [Thanos (36)](characters/36-thanos.md): 36-G2 Counter bug: a chase after a counter (Joo's "Thanos15")
- [?] [Servbot (3a)](characters/3a-servbot.md): 3a-G3 The "Servbot alpha bug" and the "Servbot corpse bug": too many pieces break other things (Joo); 3a-G4 The Kobun pieces negate other characters' projectiles and beams (Dreamcast); 3a-Q2 Beta Chuushoku Rush keeps "running" in place after it hits the wall
- [?] [Game system (rules shared by all characters)](system.md): SYS-G9 A hyper combo with no gauge (skipping the flash)
