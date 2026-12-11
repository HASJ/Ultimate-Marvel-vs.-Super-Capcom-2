/* shot_props: a shot file's speed assignments in the game's C source (src/shlXX_YY.c, src/plsXX_YY.c): found, called a
 * number, a table or computed, and patched when one is a plain literal.
 *
 * shot_props_speed_sets lists the places of a shot file that write its speed, ew->spd.x and ew->spd.y (include/pl_work.h
 * PLAYER_WORK.spd, a VEC3 of floats), from the routines routine_run_shot_src reads (the repository's file, its macros
 * expanded): each a number (numbers, DOT_X / DOT_Y, signs and arithmetic only), a table (a value read through a const
 * pointer or from a table of the file, a local name followed to its assignments) or computed, with its line and, for a
 * followed local name, the line it gets its value on. The Projectiles tab of the move editor shows them.
 *
 * shot_props_read reads the file under a root (the repository or the editor's staged mirror) and marks the places that
 * are one plain literal: "ew->spd.x = N ;", "= -N ;", "= DOT_X( N ) ;" or "= -DOT_X( N ) ;" (DOT_Y for y), N a decimal
 * number with an optional point and an optional f suffix, or a hex integer. Such a place is named by its function and
 * its ordinal among that function's plain assignments of the same axis, so that an edit elsewhere in the file does not
 * move it; its value is in its own unit: dots when wrapped in DOT_X / DOT_Y (include/player.h), else game units.
 *
 * shot_props_set_speed writes a new value into one such literal through src_patch's file helpers (bytes in, only the
 * sign and the number replaced, line endings kept). The literal found there must still have the old value; a mismatch or
 * a place that is gone is a SrcPatchError that names the file and the line, and nothing is written. A value equal to the
 * literal's own keeps its text; another is written in the literal's form (an integer stays an integer when the value is
 * whole, a float gets its point and its f). */
#ifndef MVC2TOOLS_SHOT_PROPS_H
#define MVC2TOOLS_SHOT_PROPS_H

#include <stdbool.h>
#include <stdint.h>

#include "src_patch.h"
#include "util.h"

typedef enum { SHOT_SPD_NUMBER, SHOT_SPD_TABLE, SHOT_SPD_COMPUTED } ShotSpdKind;

/* One place that writes the speed on one axis. */
typedef struct {
    int axis;          /* 0 x, 1 y */
    int64_t line, via; /* the file line; via: the line a followed local name gets its value on (0 none) */
    ShotSpdKind kind;
    /* set by shot_props_read */
    bool literal;    /* one plain literal: the line can be edited */
    char *func;      /* the function holding the line (malloc'ed; NULL when not literal) */
    int64_t ordinal; /* among the function's plain assignments of ew->spd on this axis, from 0 */
    double value;    /* the literal's value with its sign, in its own unit */
    bool dots;       /* DOT_X( N ) / DOT_Y( N ): the unit is dots, else game units */
    bool is_int;     /* written as an integer (no point, no f) */
    char *rhs;       /* the right side as written (malloc'ed; NULL when not literal) */
} ShotSpdSet;
typedef VEC(ShotSpdSet) ShotSpdSets;

void shot_props_sets_free(ShotSpdSets *v);

/* The places of the shot file stem that write ew->spd.x and ew->spd.y, in the order the routines are parsed; out is
 * cleared first. False when the repository has no such file. */
bool shot_props_speed_sets(const char *stem, ShotSpdSets *out);

/* shot_props_speed_sets, then the literals of the file under root marked. False with *err when the file cannot be read
 * (or the repository has no such file). */
bool shot_props_read(const char *root, const char *stem, ShotSpdSets *out, SrcPatchErr *err);

/* Game units in one dot on the axis (include/player.h DOT_X, DOT_Y) */
double shot_props_dot_scale(int axis);

/* A value the literal can take: finite, and inside a float once in game units. False with *err (a SrcPatchError) that
 * says why. */
bool shot_props_check_value(const ShotSpdSet *s, double value, SrcPatchErr *err);

/* The literal's new text for value, in the form of the one at s (malloc'ed): "7.0f", "-DOT_X( 7.0f )" is written as
 * its sign and number only, so this gives the number: "7.0f" or "7". */
char *shot_props_format(const ShotSpdSet *s, double value);

/* Writes value into the literal at (func, axis, ordinal) of src/<stem>.c under root; old_value is the value the caller
 * read there. *written is cleared first and holds the file when it changed. */
bool shot_props_set_speed(const char *root, const char *stem, const char *func, int axis, int64_t ordinal,
                          double old_value, double value, StrList *written, SrcPatchErr *err);

/* The shot files of one character under root: src/shlXX_*.c and src/plsXX_*.c, repo-relative, sorted. */
StrList shot_props_files_for(const char *root, int64_t char_id);

#endif
