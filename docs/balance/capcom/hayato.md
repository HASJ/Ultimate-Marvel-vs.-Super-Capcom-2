# Hayato

- [x] Plasma Combos (4LP, LP, LP, LP; 4LP, LP, LP, HK, LP, LP; 4LP, LP, HP, HK, LP, LP; 4HP, LP, HP, HP, HP; 4HP, LP, HP, LK, HP; the later presses standing or crouching) come out again (the user, 2026-12-22: "give the priority to the plasma combos but still allow other chain/rebeat cancels"): since reverse beat they had turned into ordinary punches and kicks (`chain_step`, `src/pl_act.c`)
  - [x] A button that is the next step gives that step, also when another button is pressed in the same hit stop. Every other press gives what reverse beat gives, out of the middle of a combo and into the start of one
  - [x] The combo itself brings no reverse beat penalty
  - [x] The first time in a combo that he cancels out of a step into anything but the next step (a normal, a special, a hyper), his next three hits do 100%: neither the combo's scaling nor the reverse beat penalty (the user, 2026-12-24: "leaving a plasma combo raises the scaling back to 100% for the next three hits"). PDS still cuts a repeated move, and after the three hits scaling and penalty go on as the combo stands: the cancel out of the step counts for the penalty as any other, by the step's button (`pl_chain_leave_ck`, `pl_full_hit_ck`, `src/pl_act.c`; `dm_calc`, `src/pl_dmg.c`)
  - [x] The slam that ends the longer four cannot be cancelled, as in the original game
- [x] Plasma Combo's knock away (the chained attack of hit row `0x4a`, `pl12_at_chain_11`, `src/s_pl12.c`)
  - [x] A hard knockdown on the hit itself, against a standing, crouching or airborne opponent, in both versions: the rows of `ground_hit_rules[]` in `src/rules/ground_hit_rules.h` and `air_hit_rules[]` in `src/rules/air_hit_rules.h` (the user, 2026-12-14). The stock game took the ground recovery only in the routine of the chain's next attack (`chain08_atck`), so the knock away alone ended soft
- [x] Plasma Field (214KK) is an exempt install for PDS: while it runs his moves lose no property to PDS's steps; their uses still count and their damage still falls (`pds_exempt_installs`, `src/rules/pds_exempt_installs.h`). The 1% damage floor still ends hitstun.
- Third heavy punch's rush
  - [x] A hit on an object always starts the follow-up, as a hit on a point fighter does: before, it depended on what was in memory near the object (`rush_init`, `src/s_pl12.c`)
- [x] Black Hayato (LP, HP, 4, LK, HK): entered with less than 3 levels, it changes nothing in the move under way. It used to turn the punch into a kick (`black_ck`, `src/s_pl12.c`)
- [x] Plasma Field in the air without gauge no longer costs him the jump's attacks and air special (`field_ck`, `src/s_pl12.c`)
