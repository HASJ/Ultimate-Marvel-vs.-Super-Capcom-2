/* test_engine_values: the engine's numbers that lib/engine_values.h copies, against the game's source.
 *
 * VITAL_MAX is read from include/pl_work.h (code_timing_parse_defines, as routine_run_effects_hit_work_defines reads
 * hit_work.h) and rows 0 to 3 of vital_rate_tbl, row 0 of dm_hit_rate_tbl and def_rate_tbl[0] from src/chrdef.c
 * (csrc_parse_int_tables), with VITAL_PART( n ) evaluated as n * VITAL_MAX / 144 on the VITAL_MAX read. Each difference is
 * written on stderr with the value's name, the source's number and the table's. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "csrc.h"
#include "engine_values.h"
#include "test.h"
#include "util.h"

void suite_engine_values(void);

/* The text of a file of the repo with its comments stripped; dies when it cannot be read. */
static char *stripped_file(const char *rel)
{
    char *path = util_path_join(test_root(), rel), *raw = util_read_text(path), *stripped;
    if (!raw) util_die("engine_values: cannot read %s", path);
    stripped = csrc_strip_comments(raw);
    free(raw);
    free(path);
    return stripped;
}

/* One entry of a table as a number: `0x20`, `999`, or `VITAL_PART( n )` with the VITAL_MAX read from the header. False
 * when it is none of those. */
static bool eval_entry(const char *text, long long vital_max, long long *out)
{
    char *end;
    if (!strncmp(text, "VITAL_PART(", 11)) {
        long long n = strtoll(text + 11, &end, 0);
        while (*end == ' ') end++;
        if (*end != ')' || end[1]) return false;
        *out = n * vital_max / 144;
        return true;
    }
    *out = strtoll(text, &end, 0);
    return *text && !*end;
}

/* Row `row` of the table `name` of chrdef.c as n numbers (a one-dimensional table is one row: row 0, read as its first
 * n entries); false, with a message, when the table, the row or an entry is not there. */
static bool table_row(const StrMap *tables, const char *name, size_t row, long long vital_max, long long *out, size_t n)
{
    const CItem *t = NULL, *r;
    SmapVal v;
    if (smap_get(tables, name, &v)) t = v.p;
    if (!t || row >= t->n) {
        fprintf(stderr, "engine_values: src/chrdef.c has no table %s with a row %zu\n", name, row);
        return false;
    }
    r = &t->items[row];
    if (!r->n) { /* a one-dimensional table: the entries are the table's own */
        r = t;
        if (row) return false;
    }
    if (r->n < n) {
        fprintf(stderr, "engine_values: src/chrdef.c %s row %zu has %zu entries, %zu are expected\n", name, row, r->n, n);
        return false;
    }
    for (size_t i = 0; i < n; i++)
        if (!r->items[i].text || !eval_entry(r->items[i].text, vital_max, &out[i])) {
            fprintf(stderr, "engine_values: src/chrdef.c %s row %zu entry %zu is not a number or VITAL_PART\n", name, row, i);
            return false;
        }
    return true;
}

static void check_value(const char *name, long long source, long long copy)
{
    if (source != copy)
        fprintf(stderr, "engine_values: %s is %lld in the source and %lld in tools/c/lib/engine_values.h\n", name, source,
                copy);
    CHECK(source == copy);
}

static void test_engine_values(void)
{
    static const int16_t vital_rate[4][2] = ENGINE_VITAL_RATE_ROWS;
    static const uint8_t dm_row0[20] = ENGINE_DM_HIT_RATE_ROW0;
    char *header = stripped_file("include/pl_work.h"), *chrdef = stripped_file("src/chrdef.c");
    StrMap defs = code_timing_parse_defines(header), tables = csrc_parse_int_tables(chrdef);
    SmapVal v;
    long long vital_max = 0, row[20];
    char name[64];
    if (smap_get(&defs, "VITAL_MAX", &v)) vital_max = v.i;
    else fprintf(stderr, "engine_values: include/pl_work.h has no VITAL_MAX\n");
    check_value("VITAL_MAX", vital_max, ENGINE_VITAL_MAX);
    for (size_t r = 0; r < 4; r++) {
        bool ok = table_row(&tables, "vital_rate_tbl", r, vital_max, row, 2);
        CHECK(ok);
        for (size_t c = 0; ok && c < 2; c++) {
            snprintf(name, sizeof name, "vital_rate_tbl[%zu][%zu]", r, c);
            check_value(name, row[c], vital_rate[r][c]);
        }
    }
    if (table_row(&tables, "dm_hit_rate_tbl", 0, vital_max, row, 20)) {
        for (size_t c = 0; c < 20; c++) {
            snprintf(name, sizeof name, "dm_hit_rate_tbl[0][%zu]", c);
            check_value(name, row[c], dm_row0[c]);
        }
    } else {
        CHECK(0 && "dm_hit_rate_tbl row 0");
    }
    if (table_row(&tables, "def_rate_tbl", 0, vital_max, row, 1)) check_value("def_rate_tbl[0]", row[0], ENGINE_DEF_RATE_RYU);
    else CHECK(0 && "def_rate_tbl row 0");
    csrc_int_tables_free(&tables);
    smap_free(&defs);
    free(chrdef);
    free(header);
}

void suite_engine_values(void)
{
    test_engine_values();
}
