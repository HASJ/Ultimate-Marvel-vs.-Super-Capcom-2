# shot_props

Paths in this page are relative to `tools/c`.

- `shot_props`: a shot file's speed assignments (`ew->spd.x`, `ew->spd.y` in `src/shlXX_YY.c` and `src/plsXX_YY.c`), each called a number, a table or computed (the Projectiles tab's Speed part);
  the ones that are one plain literal are named by their function and their place among its assignments of the axis,
  and `shot_props_set_speed` writes a new value into one through `src_patch`'s file helpers (only the sign and the number change; a value equal to the literal's keeps its text, another keeps its form: an integer while whole, a float with the literal's count of decimals and its f),
  refusing a literal whose value is not the one read, with the file and the line.
  The suite `shot_props` runs every literal of the cast's 351 shot files (Abyss left out) to another value and back on copies, byte equal afterwards, and prints the counts per file (148 files have at least one literal; 859 literal lines, 118 other numbers, 6 tables, 1412 computed).
