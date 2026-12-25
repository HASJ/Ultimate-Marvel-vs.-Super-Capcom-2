# Hayato

- [x] Plasma Combo's knock away (the chained attack of hit row `0x4a`, `pl12_at_chain_11`, `src/s_pl12.c`)
  - [x] A hard knockdown on the hit itself, against a standing, crouching or airborne opponent, in both versions: the rows of `ground_hit_rules[]` in `src/rules/ground_hit_rules.h` and `air_hit_rules[]` in `src/rules/air_hit_rules.h` (the user, 2026-12-14). The stock game took the ground recovery only in the routine of the chain's next attack (`chain08_atck`), so the knock away alone ended soft
- [x] Plasma Field (214KK) is an exempt install for PDS: while it runs his moves lose no property to PDS's steps; their uses still count and their damage still falls (`pds_exempt_installs`, `src/rules/pds_exempt_installs.h`). The 1% damage floor still ends hitstun.
- Third heavy punch's rush
  - [x] A hit on an object always starts the follow-up, as a hit on a point fighter does: before, it depended on what was in memory near the object (`rush_init`, `src/s_pl12.c`)
- [x] Black Hayato (LP, HP, 4, LK, HK): entered with less than 3 levels, it changes nothing in the move under way. It used to turn the punch into a kick (`black_ck`, `src/s_pl12.c`)
- [x] Plasma Field in the air without gauge no longer costs him the jump's attacks and air special (`field_ck`, `src/s_pl12.c`)
