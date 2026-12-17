# Juggernaut

- j.HP
  - [x] Ground bounce on hit, only against an airborne opponent (`bounce_rules[]` with `need_air`, `src/rules/bounce_rules.h`)
    - It counts as the combo's ground bounce
  - [x] Launch Angle 24 to 23, Knockback Power 5 to 11, and `NO_VEC` off
- j.HK
  - [x] Wall bounce on hit, against a grounded or an airborne opponent (`bounce_rules[]`)
    - It counts as one of the combo's wall bounces
  - [x] Launch Angle 24 to 27, Knockback Power 5 to 13, and `NO_VEC` off
  - [x] No longer ends an air combo (`AERIAL_FINISH` off)
- Juggernaut Headcrush (236PP)
  - [x] The charge's hits launch (reaction 2; they pushed the opponent back along the ground), and the finishing hit is a hard knockdown (reaction 21)
  - [x] Larger attack boxes: boxes 137 and 147 are bigger, and two frames of the charge have attack boxes of their own (boxes 238 and 239, frame rows 154 and 155)
  - [x] It picks up a downed opponent: a hit of the charge or the finishing hit on an opponent lying down stands them up into it, and the charge carries them along at Juggernaut's speed so that the next hit reaches (`pl_damage`, `src/pl_dmg.c`)
