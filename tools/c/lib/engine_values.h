/* engine_values: the numbers of the game's engine that the move runner and its tests assume, in one place.
 *
 * The runner models a fighter at full vital, a hit's damage scaling and Ryu as the defender (the Coil's drain and the
 * Bee's and Grav's hits are computed here, not by the engine). Each number below is a copy of one in the game's source;
 * the suite `engine_values` (tests/test_engine_values.c) reads the source and fails, naming the value, when a copy
 * differs. A change of VITAL_MAX in include/pl_work.h is then one edit here and a suite that says so, not a search for
 * every 200 of the library (the change of 2026-12-14, vital 144 to 200, took ten files of tools/c/lib and 29 in all). */
#ifndef MVC2TOOLS_ENGINE_VALUES_H
#define MVC2TOOLS_ENGINE_VALUES_H

/* VITAL_MAX, include/pl_work.h: a fighter's full vital */
#define ENGINE_VITAL_MAX 200
/* VITAL_PART( n ), include/pl_work.h: n points of the original game's 144 as the same share of the full vital */
#define ENGINE_VITAL_PART(n) ((n) * ENGINE_VITAL_MAX / 144)

/* rows 0 to 3 of vital_rate_tbl[][2], src/chrdef.c: the vital at or below which each damage rate applies, and the rate */
#define ENGINE_VITAL_RATE_ROWS {{ENGINE_VITAL_PART(19), 20}, {ENGINE_VITAL_PART(36), 24}, {999, 32}, {999, 32}}
/* dm_hit_rate_tbl[0], src/chrdef.c: the damage rate by the hits in a combo (32 is normal) */
#define ENGINE_DM_HIT_RATE_ROW0 \
    {0x20, 0x20, 0x20, 0x20, 0x1e, 0x1c, 0x1a, 0x18, 0x10, 0x0e, 0x0c, 0x0a, 0x08, 0x06, 0x04, 0x02, 0x01, 0x01, 0x01, 0x01}
/* def_rate_tbl[0], src/chrdef.c: Ryu's defence rate (32 is normal) */
#define ENGINE_DEF_RATE_RYU 0x20

#endif
