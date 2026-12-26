# Ground and air survey

Which moves of each character have a ground and an air version in one catalog move, so in one entry of the move editor's tree. Each such entry is split into a Ground and an Air branch, each with its own strip (`state_groups_split_branches` in `tools/c/lib/state_groups_branch.c`). One file per character; Abyss (18-1a) is out of scope.

How a state's version is found, from the game's code:

1. the stance the catalog's stance walks gave it (`McState.stance`: the move's code tests `pl_stance` or starts `routine_2` from it), else
2. the routines that play it: the move dispatches its two versions through a jump table of two routines `{ X, jX }` or `{ X_ground, X_air }` (also `X_gnd` or `X_stand`; `sp_illusion_jmp = { illusion, jillusion }`, Iron Man's `bomb_jmp = { bomb_ground, bomb_air }`), indexed by the `type` or `routine_2` its command check or the move sets from `pl_stance`. A routine only X reaches is ground, one only jX reaches is air, one both reach (a shared fall or landing) is both. A state no rule places goes into both strips.

An entry is split when its strip has a ground-only state and an air-only state of the move's own groups (21 and up): an air-only common state alone, such as the jump fall `01:09` Rogue's Power Drain ends in when she is in the air, is no air version.

"Air states the entry does not list" are the states the air routines set with `pl_char_set( pl_w, Char_X, n )` that the entry lacks. A form whose command check cannot start the air version lists none of those states while another form of the move does (Mecha Zangief's Lariats: `mecha_lariat_ck` refuses the air and keeps `routine_2` at 0); its air version is the other form's, so nothing is reported for it. "Air versions with an entry of their own" are air versions the code keeps as a move of their own (`sp_jhadou` beside `sp_hadou`): those entries were never mixed and stay as they are.

Rewrite it with `MVC2_TEST_RUN=1 MVC2_GROUND_AIR_SURVEY=docs/movelists/ground_air_survey tools/c/build/move_editor_tests.exe ground_air_survey` from the repository root.

| Character | Split entries | Missing air states | Own air entries |
|---|---|---|---|
| [00 Ryu](char_00.md) | Shinkuu Hadouken | - | 2 |
| [01 Zangief](char_01.md) | Double Lariat [Zangief], Quick Double Lariat [Zangief] | - | 0 |
| [02 Guile](char_02.md) | - | - | 1 |
| [03 Morrigan](char_03.md) | Soul Fist, Shadow Blade, Darkness Illusion | - | 1 |
| [04 Anakaris](char_04.md) | Coffin Dance, Cobra Blow, Mummy Drop, Pharaoh Magic, Coffin Fall | - | 0 |
| [05 Strider Hiryu](char_05.md) | Formation B (Send Robot) | - | 1 |
| [06 Cyclops](char_06.md) | Optic Blast, Super Optic Blast, Mega Optic Blast | - | 0 |
| [07 Wolverine](char_07.md) | Drill Claw | - | 0 |
| [08 Psylocke](char_08.md) | Psy-Blast | - | 0 |
| [09 Iceman](char_09.md) | Arctic Attack | - | 1 |
| [0A Rogue](char_0a.md) | - | - | 0 |
| [0B Captain America](char_0b.md) | Shield Slash | - | 0 |
| [0C Spider-Man](char_0c.md) | Web Ball, Web Swing, Maximum Spider | - | 0 |
| [0D Hulk](char_0d.md) | Gamma Charge | - | 0 |
| [0E Venom](char_0e.md) | - | - | 0 |
| [0F Doctor Doom](char_0f.md) | Plasma Beam, Photon Shot, Photon Array | - | 0 |
| [10 Tron Bonne](char_10.md) | Bonne Strike | - | 0 |
| [11 Jill](char_11.md) | Charging Stars, Hyper Charging Stars | - | 0 |
| [12 Hayato](char_12.md) | Plasma Field | - | 0 |
| [13 Ruby Heart](char_13.md) | - | - | 0 |
| [14 SonSon](char_14.md) | Shienbu, Fuusetsu Zan, Seiten Rengeki, Tenchi Tsuukan | - | 0 |
| [15 Amingo](char_15.md) | - | - | 0 |
| [16 Marrow](char_16.md) | Bone-merang | - | 0 |
| [17 Cable](char_17.md) | Viper Beam, Electrap, Hyper Viper Beam | - | 0 |
| [1B Chun-Li](char_1b.md) | - | - | 0 |
| [1C Mega Man](char_1c.md) | Mega Buster (charged), Hyper Mega Man | - | 0 |
| [1D Roll](char_1d.md) | Roll Buster, Flowers, Hyper Roll | - | 0 |
| [1E Akuma](char_1e.md) | - | - | 1 |
| [1F B.B. Hood](char_1f.md) | - | - | 0 |
| [20 Felicia](char_20.md) | Delta Kick | - | 0 |
| [21 Charlie](char_21.md) | - | - | 0 |
| [22 Sakura](char_22.md) | - | - | 5 |
| [23 Dan](char_23.md) | - | - | 2 |
| [24 Cammy](char_24.md) | - | - | 0 |
| [25 Dhalsim](char_25.md) | Yoga Fire, Yoga Inferno in the air | - | 1 |
| [26 M. Bison](char_26.md) | Double Knee Press, Psycho Crusher | - | 0 |
| [27 Ken](char_27.md) | - | - | 3 |
| [28 Gambit](char_28.md) | Kinetic Card | - | 0 |
| [29 Juggernaut](char_29.md) | - | - | 0 |
| [2A Storm](char_2a.md) | - | - | 0 |
| [2B Sabretooth](char_2b.md) | - | - | 0 |
| [2C Magneto](char_2c.md) | - | - | 0 |
| [2D Shuma-Gorath](char_2d.md) | - | - | 0 |
| [2E War Machine](char_2e.md) | Shoulder Cannon, Smart Bomb | - | 0 |
| [2F Silver Samurai](char_2f.md) | Cho-Shuriken | - | 1 |
| [30 Omega Red](char_30.md) | - | - | 2 |
| [31 Spiral](char_31.md) | - | - | 0 |
| [32 Colossus](char_32.md) | Giant Swing | - | 0 |
| [33 Iron Man](char_33.md) | Unibeam, Smart Bomb | - | 0 |
| [34 Sentinel](char_34.md) | - | - | 0 |
| [35 Blackheart](char_35.md) | Judgement Day | - | 0 |
| [36 Thanos](char_36.md) | - | - | 0 |
| [37 Jin](char_37.md) | - | - | 0 |
| [38 Captain Commando](char_38.md) | Captain Fire | - | 0 |
| [39 Wolverine (Bone)](char_39.md) | Drill Claw | - | 0 |
| [3A Servbot](char_3a.md) | - | - | 0 |
