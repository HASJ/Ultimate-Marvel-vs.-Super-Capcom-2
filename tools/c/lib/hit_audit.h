/* hit_audit: what decides a hit's outcome outside its hit row, found by reading the game's source.
 *
 * The move editor shows a hit as its hit row (HIT_DATA) plus the rule tables it edits. The game decides more than that
 * elsewhere, and this module finds those places by their shape, not by a list of moves, so a new move, table or
 * engine special case is found without a change here:
 *
 * - HA_CODE: a character's own code that writes one of the opponent's reaction fields (ground recovery, air recovery,
 *   reaction, launch angle and power, ...) through a pointer that is not the function's own work. Such a write runs
 *   only while the move's routine runs, so it is also what a cancel in the hit stop can lose.
 * - HA_ATTR: a character's code that gives the attack an attribute (ATR_*: freeze, knock away, knock-back by position,
 *   lift a downed opponent, ...) or the attacker's own direction (ATCK_DIR), each of which changes what the hit does.
 * - HA_TABLE: a row of any rule table whose rows start with a character and a hit row (a struct whose first two
 *   fields are pl_type and atck_no), in any file of src/.
 * - HA_ENGINE: a line outside the character's own files that names one of its hit rows (plXX_at_name): the engine's
 *   own special case for that hit.
 *
 * And, from dm_tbl (src/pl_dmg.c), what an opponent in each stance takes from a reaction, which differs for an
 * opponent in the air or lying down.
 *
 * A code or attribute finding is tied to the move's states through its function family (the function, the ones that
 * dispatch to it and the ones they reach), which the caller matches against an action's routine hints
 * (ActionEntry.routine_hints), and to hit rows through the atck_no values the family sets. */
#ifndef MVC2TOOLS_HIT_AUDIT_H
#define MVC2TOOLS_HIT_AUDIT_H

#include <stdbool.h>
#include <stdint.h>

#include "util.h"

typedef enum { HA_CODE, HA_ATTR, HA_TABLE, HA_ENGINE } HaKind;

typedef VEC(int64_t) HaInts;

typedef struct {
    HaKind kind;
    int64_t char_id;
    int64_t atck_no; /* HA_TABLE, HA_ENGINE: the hit row, -1 when its name is not a number the headers give */
    char *file;      /* "src/s_pl12.c" */
    int64_t line;
    char *what;      /* HA_CODE: the field; HA_ATTR: the attribute names; HA_TABLE: the table; HA_ENGINE: the row's name */
    char *text;      /* the source line; HA_TABLE: "column value, ..." and the row's comment */
    char *func;      /* HA_CODE, HA_ATTR: the function the line is in; else "" */
    StrList family;  /* HA_CODE, HA_ATTR: func, the functions of the same move and, for a shot's file, the file's stem */
    HaInts atcks;    /* HA_CODE, HA_ATTR: the hit rows the family's code sets (atck_no = ...) */
} HaItem;
typedef VEC(HaItem) HaItems;

typedef struct HitAudit HitAudit;

/* Reads every C file of src/ of the repository at root once: the rule tables, the engine lines and dm_tbl. */
HitAudit *hit_audit_new(const char *root);
void hit_audit_free(HitAudit *a);

/* One character's findings, in the order code, attributes, tables, engine. Read from its own files on the first call
 * and kept: the pointer is valid until hit_audit_free. */
const HaItems *hit_audit_char(HitAudit *a, int64_t char_id);

/* A table the move editor edits itself (bounce_rules, air_hit_rules): its rows are in the form already. */
bool hit_audit_table_edited(const char *table);

/* The item is about the hit row atck_no or about a state whose routine hints are `hints` (either may be absent:
 * atck_no < 0, hints NULL). */
bool hit_audit_item_applies(const HaItem *it, int64_t atck_no, const StrList *hints);

/* What a rule table's row does to its hit, by the table's name, for a reader that needs the outcome and not the
 * line (the move list's builder). A table found in the source that the list in hit_audit.c does not name is
 * HA_EFFECT_UNKNOWN: the hit_audit test fails until someone says there what the table does. */
typedef enum {
    HA_EFFECT_NONE,      /* nothing a move list shows, or a table its builder reads itself (bounce_rules, air_hit_rules) */
    HA_EFFECT_SOFT_DOWN, /* the hit launches without the air recovery (reaction 2): a soft knockdown */
    HA_EFFECT_HARD_DOWN, /* the hit's bounce ends in a hard knockdown */
    HA_EFFECT_GROUND_DOWN, /* a knockdown for an opponent on the ground, by the row's `down` (hit_audit_ground_down) */
    HA_EFFECT_UNKNOWN
} HaEffect;
HaEffect hit_audit_table_effect(const char *table);
/* The effects of the table rows of a character's hit row: the bit (1u << effect) of each. */
unsigned hit_audit_row_effects(HitAudit *a, int64_t char_id, int64_t atck_no);
/* The knockdown that the rows of a table with HA_EFFECT_GROUND_DOWN (ground_hit_rules) give the hit row's hit on an
 * opponent on the ground: 0 none, 1 soft, 2 hard. 0 as well when the two versions of the move (the rows' `level`)
 * differ: a caller that knows no version cannot say which it is. */
int hit_audit_ground_down(HitAudit *a, int64_t char_id, int64_t atck_no);

/* The audit reads the source without noting it in the input logs (lib/input_log.h): a caller that keeps a record of
 * what its result depends on notes here what hit_audit_row_effects of the character answers from: the files that hold
 * a table with an effect, and the character's header of row names. */
void hit_audit_note_inputs(const HitAudit *a, int64_t char_id);
/* The rule tables found in the source, each name once, in the order found. Appended to out. */
void hit_audit_tables(const HitAudit *a, StrList *out);

/* The audit of the repository at root: read on the first call and kept for the process, and read again when a file
 * that held a rule table has changed since (a table added to another file is seen by a new process only). Not to be
 * freed; a pointer from an earlier call may be gone after the next. */
HitAudit *hit_audit_shared(const char *root);

/* Where PDS (src/pl_pds.c) cannot do its work: a hit row that PDS counts (a row of a table whose name starts with
 * pds_, a test table left out) and whose move's own code writes what PDS takes from a hit step by step (the ground
 * recovery, the air recovery, the hit stun, the reaction). Such a write comes after the hit and puts the property
 * back. One line a write, for the hit row atck_no or for every row of the character (atck_no < 0); "" when there is
 * none. Malloc'ed. */
char *hit_audit_pds_conflicts(HitAudit *a, int64_t char_id, int64_t atck_no);

/* dm_tbl: the handler an opponent in stance (0 standing, 1 crouching, 2 in the air, 3 lying down) gets from reaction
 * dm_no; NULL when the table has no such entry. */
const char *hit_audit_handler(const HitAudit *a, int stance, int64_t dm_no);
/* The lowest reaction whose standing handler is `handler`, -1 when none. */
int64_t hit_audit_reaction_of(const HitAudit *a, const char *handler);

/* What the editor's readout shows for a hit row: one line a finding (the tables the editor edits left out), then one
 * line for each stance whose handler differs from the standing one. "" when there is nothing. Malloc'ed. */
char *hit_audit_row_text(HitAudit *a, int64_t char_id, int64_t atck_no, int64_t dm_no, const StrList *hints);

#endif
