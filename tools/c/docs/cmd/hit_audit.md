# hit_audit

Paths in this page are relative to `tools/c`.

- `hit_audit [--root DIR] [ID ...]` lists what decides a hit's outcome outside its hit row, found in the game's source by its shape and not from a list of moves (`lib/hit_audit.h`).
  Four kinds:
  `code`,
  a character's own code that writes one of the opponent's reaction fields (`ukemi_flag`, `recover_ng_flag`, `dm_no`, `dm_dir`, `dm_lv`, `recover_timer`, `dm_recover_time`, `dm_down_time`, `down_hit_flag`, `down_lift_flag`, `fly_screen_flag`) through a pointer that is not the function's own work;
  `attribute`, code that gives the attack an `ATR_*` attribute or `ATCK_DIR`; `table`, a row of any table in `src/` whose row type starts with `pl_type` and `atck_no`; `engine`, a line outside the character's own files that names one of its hit rows (`plXX_at_name`).
  With ids (hex) it prints each finding of those characters with its file and line, the hit rows its function family sets and the states that family plays; without one, a count per character (Abyss left out).
  A code or attribute finding is tied to a move through its function family: the function, the functions that dispatch to it (three levels up, a dispatcher of more than 12 functions left out) and what those reach (a function more than 4 others share left out).
  The move editor shows the same findings for the hit row on show ("Also Decided Outside This Hit Row", Knockback & Bounce tab), with what an opponent in the air or lying down takes from the reaction (`dm_tbl`, `src/pl_dmg.c`).
  It reads the source only: it does not run the game, so it says where an outcome can be decided, not what the outcome is.
  It has no Python original.
  The move list's builder takes the rule tables from it:
  `hit_audit_table_effect` says by a table's name what its rows do to a hit (`soft_down_rules`: the launch without the air recovery; `hard_down_rules`: the bounce ends in a hard knockdown; the others nothing a move list shows, or a table the builder reads itself as the move editor does:
  `bounce_rules`, `air_hit_rules` and `ground_hit_rules`, through `c_data_parse_bounce_rules`),
  and `gen_build_page` and `gen_build_refill` (`lib/gen_build_rows.c`) put the resulting reactions in use (`frame_data_reactions_use`, `lib/frame_data.h`) while they build rows, so the on-hit column,
  the assist details and the properties are what the game makes of the hit on a standing opponent and not only its hit row:
  a bounce that needs no airborne opponent, and a row of `soft_down_rules`, read `KD`; with a row of `hard_down_rules` the bounce reads `HKD`;
  a knockdown of `ground_hit_rules` reads `KD` or, hard, `HKD` where the hit's reaction ends lying down,
  for the row's version (`c_data_ground_down`; the reactions in use hold the light version's in `dm` and the heavy one's in `dm_heavy`, and `frame_data_reactions_version` says which a row is built with);
  a knockdown that `air_hit_rules` gives against an airborne opponent is the property `Soft KD vs Air` or `Hard KD vs Air` of the row's version.
  The version is the row's own level or, without one, the one its input's last button gives (`row_rule_level`, `lib/gen_build_rows.c`: LP, LK, MP and MK light, HP and HK heavy, as the game sets `atck_level`), so a normal reads its button's rule.
  A row whose input names no single button reads the light rule on hit and names both in its properties where they differ (`Hard KD (H)`).
  The move editor edits both tables in its Knockback & Bounce tab ("Against an Airborne Opponent", "Against a Grounded Opponent"; `editor/app_hit_data.c`), and `c_data_save_bounce_rules` writes each between its two marks in `src/pl_bounce.c`.
  A bounce that only an opponent in the air takes (`need_air`) is the property `Ground Bounce vs Air` or `Wall Bounce vs Air`.
  A rule table found in the source that the list in `lib/hit_audit.c` does not name is `HA_EFFECT_UNKNOWN`, and the suite `hit_audit` fails until the list says what it does.
  The audit's scan of `src/` is not noted in the input logs; `hit_audit_note_inputs` notes the files that hold a table with an effect and the character's header of row names, so a page's stamp depends on those and not on every source file.
  `hit_audit_shared(root)` keeps one audit per root for the process and reads it again when a file that held a rule table has changed.
  `hit_audit_pds_conflicts` names every hit row that PDS counts (a non-hyper row outside the `pds_rules` exemption list) while the move's own code writes what PDS takes from a hit (`ukemi_flag`, `recover_ng_flag`, `recover_timer`, `dm_recover_time`, `dm_no`):
  such a write comes after the hit and puts the property back, so PDS cannot take it.
  The program prints these after its counts and exits with 1 when there is one, the editor's readout shows the line for the hit row on show, and the suite `hit_audit` fails on any outside reviewed scripted catches and holds.
  The 20 move-code writes of that day were reviewed on 2026-12-14:
  Wolverine's and Bone Wolverine's Weapon X, Captain America's Final Justice (3), Shuma-Gorath's catches (4), Captain Commando's Captain Storm, Blackheart's demon hold (4) and Akuma's hold of the air Messatsu Gou Rasen and his follow-up's take-over (3) are scripted catches,
  holds and finishes that the player cannot cancel and that are not a hit's properties:
  they stay in code.
  Hayato's write (`chain08_atck`, the stock game's: the ground recovery of an opponent his chained knock away had sent off, taken each frame while the chain's next attack ran) became a rule on the user's word the same day:
  hit row `0x4a` is a hard knockdown in `ground_hit_rules` and `air_hit_rules`, and the write is gone.
