/*
 * training_measure_fmt.h  The names the measuring harness and the job writers share (C7).
 *
 * The harness (training_measure.c) reads a job file and writes a results file; the tools (tools/c/lib: the generator
 * gen_movelists, the page readers, the override editor) write the first and read the second. Every name both sides must
 * agree on is here once: the two magic lines, the field order of a RES row, the setup tokens of a JOB line, the form ids
 * of `form:`, the status of a job whose setup the harness refuses, and training_measure_setup_check, which tells a
 * setup that holds a token the harness does not read.
 *
 * The header includes nothing from the port: the tools include it too (tools/c/CMakeLists.txt). It lives in
 * ports/port/training, not ports/port/include, so the game id (which hashes the latter) does not move with it.
 *
 * A new setup token is one macro and one row of training_measure_setup_tokens below, and the harness reads it through
 * the macro (tm_setup_has and tm_setup_int in training_measure.c), never through a literal.
 */

#ifndef MVC2_TRAINING_MEASURE_FMT_H
#define MVC2_TRAINING_MEASURE_FMT_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ---- the files ---- */

/* The first line of a job file (JOB / CHAR lines follow) and of a results file (RES lines follow). */
#define TM_MAGIC_JOB "MVC2MJOB 1"
#define TM_MAGIC_RES "MVC2MRES 1"

/* A JOB line: JOB <move_id> <sec> <input> <guard> <setup>, tab separated, under a CHAR <hex> <name> line. The setup field
   holds TM_SETUP_MAX bytes and a terminating zero (a longer setup is not a measurable setup). */
#define TM_SETUP_FIELD 112
#define TM_SETUP_MAX (TM_SETUP_FIELD - 1)

/* A RES row, tab separated: the tag, then twelve values. A reader pads a short row (a file written before air and down
   existed) with empty values. */
enum {
    TM_RES_TAG,      /* "RES" */
    TM_RES_CHAR,     /* the character id, two hex digits */
    TM_RES_MOVE,     /* the job's move id */
    TM_RES_STATUS,   /* OK, SKIP, ... TM_STATUS_BAD_SETUP; any status but OK leaves the generator's own row */
    TM_RES_ST,       /* startup; "-" when not measured */
    TM_RES_ACT,      /* active frames */
    TM_RES_ACT_HITS, /* the hits of the active frames */
    TM_RES_REC,      /* recovery */
    TM_RES_HIT,      /* advantage on hit */
    TM_RES_BLK,      /* advantage on block */
    TM_RES_NOTE,     /* comma separated notes */
    TM_RES_AIR,      /* the outcome against an airborne P2; empty when not tried */
    TM_RES_DOWN,     /* the outcome against a P2 lying down; empty when not tried */
    TM_RES_FIELDS    /* the number of fields of a whole row, the tag included */
};
#define TM_RES_ROW_FORMAT "RES\t%02x\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n"

/* The status of a job whose setup holds a token the harness does not read, or is too long (training_measure_setup_check):
   the job is not measured, and the row says why in its note. */
#define TM_STATUS_BAD_SETUP "BAD_SETUP"

/* ---- the setup tokens ---- */

/* Tokens with no value. */
#define TM_TOK_CLOSE "close" /* the placement default (P2 on the right wall side); no code asks for it */
#define TM_TOK_MID "mid"
#define TM_TOK_LEFT "left"
#define TM_TOK_GAUGE_OFF "gauge_off"
#define TM_TOK_SWAP "swap"
#define TM_TOK_CLOSE_IN "close_in"
#define TM_TOK_CONTROL_ENTRY "control_entry"
#define TM_TOK_NON_ATTACK "non_attack"
#define TM_TOK_CONTACT_MOVE "contact_move"
#define TM_TOK_POINT_BLANK "point_blank"
#define TM_TOK_SKIP "skip"
#define TM_TOK_PROBE "probe"
#define TM_TOK_NO_IDLE "no_idle"

/* Tokens that take a value after the colon (the colon is part of the name). */
#define TM_TOK_GAUGE "gauge:"
#define TM_TOK_CS "cs:"
#define TM_TOK_DASH_AT "dash_at:"
#define TM_TOK_DASH_AGAIN "dash_again:"
#define TM_TOK_P2 "p2:"
#define TM_TOK_GAP "gap:"
#define TM_TOK_CHARGE_BACK "charge_back:"
#define TM_TOK_CHARGE_DOWN "charge_down:"
#define TM_TOK_AIR "air:"
#define TM_TOK_AIR_FWD "air_fwd:"
#define TM_TOK_CONTROL_PHASE "control_phase:"
#define TM_TOK_TAIL "tail:"
#define TM_TOK_GUARD "guard:"
#define TM_TOK_RANGE "range:"
#define TM_TOK_PRE "pre:"
#define TM_TOK_FORM "form:"
#define TM_TOK_DUMMY "dummy:"
#define TM_TOK_P2TAG "p2tag:"
#define TM_TOK_P2MASH "p2mash:"
#define TM_TOK_P2PBGC "p2pbgc:"
#define TM_TOK_P2AT "p2at:"

/* The words some values take. */
#define TM_RANGE_WORD_NEAR "near" /* range:near */
#define TM_RANGE_WORD_FAR "far"   /* range:far */
#define TM_PRE_WAIT_ACT "wait_act" /* pre:<input>|wait_act */
#define TM_FORM_DARK "dark"       /* form:dark: Sakura's dark form (421+LK at gauge level 3) */

/* The form ids `form:` takes, and what the generator may write: a character's other forms (Zangief's mecha, Juggernaut's
   giant) are entered through their own `pre:` token, and the harness knows no form of that name. */
static inline int training_measure_form_known(const char* id, size_t n) {
    return n == strlen(TM_FORM_DARK) && strncmp(id, TM_FORM_DARK, n) == 0;
}

typedef struct TM_SETUP_TOKEN {
    const char* name; /* a name that ends in ':' takes a value after it */
} TM_SETUP_TOKEN;

static inline const TM_SETUP_TOKEN* training_measure_setup_tokens(size_t* n) {
    static const TM_SETUP_TOKEN tokens[] = {
        { TM_TOK_CLOSE },       { TM_TOK_MID },          { TM_TOK_LEFT },        { TM_TOK_GAUGE_OFF },     { TM_TOK_SWAP },
        { TM_TOK_CLOSE_IN },    { TM_TOK_CONTROL_ENTRY }, { TM_TOK_NON_ATTACK },  { TM_TOK_CONTACT_MOVE },   { TM_TOK_POINT_BLANK },
        { TM_TOK_SKIP },        { TM_TOK_PROBE },        { TM_TOK_NO_IDLE },     { TM_TOK_GAUGE },         { TM_TOK_CS },
        { TM_TOK_DASH_AT },     { TM_TOK_DASH_AGAIN },   { TM_TOK_P2 },          { TM_TOK_GAP },           { TM_TOK_CHARGE_BACK },
        { TM_TOK_CHARGE_DOWN }, { TM_TOK_AIR },          { TM_TOK_AIR_FWD },     { TM_TOK_CONTROL_PHASE }, { TM_TOK_TAIL },
        { TM_TOK_GUARD },       { TM_TOK_RANGE },        { TM_TOK_PRE },         { TM_TOK_FORM },          { TM_TOK_DUMMY },
        { TM_TOK_P2TAG },       { TM_TOK_P2MASH },       { TM_TOK_P2PBGC },      { TM_TOK_P2AT },
    };
    *n = sizeof tokens / sizeof tokens[0];
    return tokens;
}

/* Checks a setup text: comma separated tokens, each in the table, each value token with a value, a form from
   training_measure_form_known and a range of near or far, and no more than TM_SETUP_MAX bytes. Returns 1 when the setup
   can be measured; otherwise 0, with the reason (the first unknown token, a missing value or the length) in `why`. An
   empty setup is fine. */
static inline int training_measure_setup_check(const char* setup, char* why, size_t why_n) {
    size_t count, i, len = strlen(setup);
    const TM_SETUP_TOKEN* tokens = training_measure_setup_tokens(&count);
    const char* p = setup;

    if (len > TM_SETUP_MAX) {
        snprintf(why, why_n, "setup is %u bytes, a job's setup holds %d", (unsigned)len, TM_SETUP_MAX);
        return 0;
    }
    if (len == 0) {
        return 1;
    }
    for (;;) {
        size_t n = strcspn(p, ",");
        int known = 0;

        for (i = 0; i < count && !known; i++) {
            size_t tl = strlen(tokens[i].name);
            if (tokens[i].name[tl - 1] == ':') {
                if (n >= tl && strncmp(p, tokens[i].name, tl) == 0) {
                    const char* v = p + tl;
                    size_t vn = n - tl;
                    if (vn == 0) {
                        snprintf(why, why_n, "setup token %s has no value", tokens[i].name);
                        return 0;
                    }
                    if (strcmp(tokens[i].name, TM_TOK_FORM) == 0 && !training_measure_form_known(v, vn)) {
                        snprintf(why, why_n, "unknown form %.*s (known: " TM_FORM_DARK ")", (int)vn, v);
                        return 0;
                    }
                    if (strcmp(tokens[i].name, TM_TOK_RANGE) == 0 &&
                        !((vn == strlen(TM_RANGE_WORD_NEAR) && strncmp(v, TM_RANGE_WORD_NEAR, vn) == 0) ||
                          (vn == strlen(TM_RANGE_WORD_FAR) && strncmp(v, TM_RANGE_WORD_FAR, vn) == 0))) {
                        snprintf(why, why_n, "unknown range %.*s (near or far)", (int)vn, v);
                        return 0;
                    }
                    known = 1;
                }
            } else if (n == tl && strncmp(p, tokens[i].name, tl) == 0) {
                known = 1;
            }
        }
        if (!known) {
            if (n == 0) {
                snprintf(why, why_n, "empty setup token");
            } else {
                snprintf(why, why_n, "unknown setup token %.*s", (int)n, p);
            }
            return 0;
        }
        if (p[n] == 0) {
            return 1;
        }
        p += n + 1;
    }
}

#endif
