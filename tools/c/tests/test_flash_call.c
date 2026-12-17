/* test_flash_call: flash_call against the values of flash_call.py.
 *
 * Every expected value is in fc_cases.inc, which handoff/py/fc_cases.py writes while it runs move_editor.test_flash_call
 * once: each distinct call of flash_call the 40 Python tests make (directly, or through gen_movelists.build_page in
 * FlashRowTests), with the result line and the unknown_log lines lib/dump_fc.c prints for it (the printer the sweep and
 * the replay compare). A case's routines and tables come from the test's own text (csrc_parse_functions,
 * csrc_parse_tables) or from a file of the repo (move_catalog_src_load).
 *
 * Some answers pin source line numbers, which move when the source files gain or lose lines. Run with CT_REPIN=1 to
 * rewrite, in fc_cases.inc, the line numbers of every case whose answer differs from the file only in them (see
 * fixtures/line_pins.h); then build and run again (the compiled array still holds the old numbers). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "csrc.h"
#include "fixtures/dump_ct.h"
#include "fixtures/dump_fc.h"
#include "fixtures/line_pins.h"
#include "flash_call.h"
#include "move_catalog_src.h"
#include "test.h"
#include "util.h"

void suite_flash_call(void);

typedef struct {
    const char *path;        /* a file under the repo root, or NULL */
    const char *const *text; /* else the routines' text, in pieces ended by NULL */
} FcSrcCase;

typedef struct {
    const char *name; /* NULL ends a set */
    long long value;
} FcConst;

typedef struct {
    long long group, anim;
    const char *const *funcs; /* ended by NULL */
} FcStateCase;

typedef struct {
    int src;
    const FcStateCase *states;
    size_t n_states;
    int tables; /* 1: the source's tables, 0: None */
    int consts; /* an index of FC_CONSTS, -1: None */
    const char *const *want;
} FcCallCase;

#include "fc_cases.inc"

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static char *join(const char *const *parts)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; parts[i]; i++) sb_puts(&sb, parts[i]);
    return sb_take(&sb);
}

typedef struct {
    McSrc *file;   /* a file's source */
    StrMap funcs;  /* or the text's routines */
    StrMap tables; /* and its tables */
    bool loaded;
} LoadedSrc;

static void test_calls(void)
{
    LoadedSrc *srcs = calloc(N_OF(FC_SRCS), sizeof *srcs);
    StrMap consts[N_OF(FC_CONSTS)];
    StrBuf sb;
    LinePinsRepin repin;
    LinePinsStats lp_stats = {0};
    bool relativize_on = line_pins_env("CT_RELATIVIZE"), repin_flag = line_pins_env("CT_REPIN"),
         repin_asked = relativize_on || repin_flag, repin_on = repin_asked;
    calc_root_set(test_root());
    if (repin_on)
        repin_on = line_pins_repin_open(&repin, "flash_call", test_root(), "tools/c/tests/fc_cases.inc",
                                        "FC_CALL_CASES[] = {", N_OF(FC_CALL_CASES));
    for (size_t i = 0; i < N_OF(FC_CONSTS); i++) {
        smap_init(&consts[i]);
        for (const FcConst *c = FC_CONSTS[i]; c->name; c++) {
            SmapVal v;
            v.i = c->value;
            smap_set(&consts[i], c->name, v);
        }
    }
    sb_init(&sb);
    for (size_t i = 0; i < N_OF(FC_CALL_CASES); i++) {
        const FcCallCase *c = &FC_CALL_CASES[i];
        LoadedSrc *s = &srcs[c->src];
        const StrMap *funcs, *tables = NULL, *cm = c->consts >= 0 ? &consts[c->consts] : NULL;
        FcStateFuncs *sf = calloc(c->n_states, sizeof *sf);
        char *want = join(c->want);
        FcCall *r;
        char *rel;
        const char *got;
        if (!s->loaded) {
            s->loaded = true;
            if (FC_SRCS[c->src].path) {
                char *path = util_path_join(test_root(), FC_SRCS[c->src].path);
                s->file = move_catalog_src_load(path);
                if (!s->file) util_die("cannot read %s", path);
                free(path);
            } else {
                char *text = join(FC_SRCS[c->src].text);
                s->funcs = csrc_parse_functions(text);
                s->tables = csrc_parse_tables(text, NULL);
                free(text);
            }
        }
        funcs = s->file ? &s->file->funcs : &s->funcs;
        if (c->tables) tables = s->file ? &s->file->tables : &s->tables;
        for (size_t k = 0; k < c->n_states; k++) {
            sf[k].state.group = c->states[k].group;
            sf[k].state.anim = c->states[k].anim;
            for (const char *const *f = c->states[k].funcs; *f; f++) strlist_push(&sf[k].funcs, *f);
        }
        code_timing_log_clear();
        sb_clear(&sb);
        r = flash_call_find(funcs, sf, c->n_states, tables, cm);
        dump_fc_result(&sb, r);
        flash_call_free(r);
        dump_ct_log(&sb, 0);
        /* a row of a case on a file of src/ that holds relative numbers is compared in that form; the rest stay absolute */
        rel = FC_SRCS[c->src].path ? line_pins_relativize(sb.s, funcs, &lp_stats) : NULL;
        got = rel && line_pins_has_relative(want) ? rel : sb.s;
        if (repin_on) {
            if (relativize_on && rel && !strcmp(sb.s, want)) line_pins_repin_note(&repin, i, rel, want);
            else if (repin_flag) line_pins_repin_note(&repin, i, got, want);
        }
        if (strcmp(got, want)) {
            fprintf(stderr, "flash_call answer %zu differs (src %d %s)\n", i, c->src,
                    FC_SRCS[c->src].path ? FC_SRCS[c->src].path : "text");
            if (line_pins_same_but_lines(got, want))
                fprintf(stderr, "  only line numbers differ: CT_REPIN=1, rebuild, run again\n");
        }
        CHECK_STR_EQ(got, want);
        free(rel);
        for (size_t k = 0; k < c->n_states; k++) strlist_free(&sf[k].funcs);
        free(sf);
        free(want);
    }
    if (repin_asked) line_pins_repin_finish(&repin);
    if (relativize_on)
        fprintf(stderr,
                "flash_call: CT_RELATIVIZE: %zu numbers are relative now; left absolute: %zu outside their function, "
                "%zu with no function of the file before them\n",
                lp_stats.made, lp_stats.outside, lp_stats.other);
    code_timing_log_clear();
    flash_call_why_none_clear();
    code_timing_reader_caches_clear();
    for (size_t i = 0; i < N_OF(FC_SRCS); i++) {
        if (srcs[i].file) {
            move_catalog_src_free(srcs[i].file);
        } else if (srcs[i].loaded) {
            csrc_funcs_free(&srcs[i].funcs);
            csrc_tables_free(&srcs[i].tables);
        }
    }
    for (size_t i = 0; i < N_OF(FC_CONSTS); i++) smap_free(&consts[i]);
    free(srcs);
    sb_free(&sb);
}

void suite_flash_call(void)
{
    test_calls();
}
