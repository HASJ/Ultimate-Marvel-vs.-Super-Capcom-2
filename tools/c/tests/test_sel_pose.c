/* test_sel_pose: the former tools/test_sel_pose.py (deleted after bd9d7e3), the check of src/sel_pose.c (the select preview's taunt and win pose table)
 * against the character data, one C test for each of its six tests with the same messages. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pyre.h"
#include "test.h"
#include "util.h"

void suite_sel_pose(void);

#define MAX_ROWS 128
#define MAX_LISTED 64

typedef struct {
    int64_t listed[MAX_LISTED];
    size_t nlisted;
    int64_t id;
    char *group;
    int64_t no, n;
    size_t nwins; /* wins = listed[:n] */
    char *tail;
} SelRow;

static SelRow rows[MAX_ROWS];
static size_t nrows;

/* GROUP_TABLE: src/sel_pose.c writes the groups as X (Char_Extra), S (Char_Special), W (Char_Win) and N (no taunt) */
static const char *group_table(const char *g)
{
    if (!strcmp(g, "X")) return "extra";
    if (!strcmp(g, "S")) return "special";
    if (!strcmp(g, "W")) return "win";
    return NULL;
}

static char *read_rel(const char *rel)
{
    char *path = util_path_join(test_root(), rel);
    char *t = util_read_text(path);
    if (!t) util_die("test_sel_pose: cannot read %s", path);
    free(path);
    return t;
}

static int64_t to_int(const char *s, int base)
{
    int64_t v = 0;
    if (!util_py_int(s, base, &v)) util_die("test_sel_pose: int(%s)", s);
    return v;
}

static void read_rows(void)
{
    char *src = read_rel("src/sel_pose.c");
    PyRe *row = pyre_cached("/\\*\\s*0x([0-9a-f]{2})\\s*\\*/\\s*\\{\\s*(\\w+)\\s*,\\s*(-?\\d+)\\s*,\\s*(\\d+)\\s*,\\s*\\{([^}]*)\\}\\s*\\}\\s*,(.*)", 0);
    char *line = src;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        PyReMatch *m;
        if (nl) *nl = 0;
        m = pyre_search(row, line, 0, PYRE_END);
        if (m && nrows < MAX_ROWS) {
            SelRow *r = &rows[nrows++];
            char *g1 = pyre_m_group(m, 1), *g3 = pyre_m_group(m, 3), *g4 = pyre_m_group(m, 4), *g5 = pyre_m_group(m, 5);
            StrBuf flat;
            StrList parts;
            sb_init(&flat);
            for (const char *c = g5; *c; c++)
                if (*c != ' ') sb_putc(&flat, *c);
            parts = util_py_split(flat.s ? flat.s : "", ",");
            memset(r, 0, sizeof *r);
            for (size_t i = 0; i < parts.n; i++)
                if (parts.v[i][0] && r->nlisted < MAX_LISTED) r->listed[r->nlisted++] = to_int(parts.v[i], 10);
            r->id = to_int(g1, 16);
            r->group = pyre_m_group(m, 2);
            r->no = to_int(g3, 10);
            r->n = to_int(g4, 10);
            /* a row with no wins is padded with a single 0 that the count ignores: listed[:n] */
            r->nwins = r->n < 0 ? 0 : (size_t)r->n < r->nlisted ? (size_t)r->n : r->nlisted;
            r->tail = pyre_m_group(m, 6);
            strlist_free(&parts);
            sb_free(&flat);
            free(g1);
            free(g3);
            free(g4);
            free(g5);
        }
        if (m) pyre_match_free(m);
        line = nl ? nl + 1 : NULL;
    }
    free(src);
}

/* _anim_table(nn, name): the entries of plNN_<name>_tbl in data/char_NN.c, as source tokens; *found false for None */
static StrList anim_table(int64_t id, const char *name, bool *found)
{
    char rel[32], pat[96];
    char *raw, *src;
    PyReMatch *m;
    StrList out = {0};
    snprintf(rel, sizeof rel, "data/char_%02x.c", (int)id);
    raw = read_rel(rel);
    src = pyre_sub(pyre_cached("/\\*.*?\\*/", PYRE_S), "", raw, 0);
    snprintf(pat, sizeof pat, "pl%02x_%s_tbl\\[\\]\\s*=\\s*\\{([^}]*)\\}", (int)id, name);
    m = pyre_search(pyre_cached(pat, 0), src, 0, PYRE_END);
    *found = m != NULL;
    if (m) {
        char *body = pyre_m_group(m, 1);
        StrList parts = util_py_split(body, ",");
        for (size_t i = 0; i < parts.n; i++) {
            char *t = util_py_strip(parts.v[i]);
            if (t[0]) strlist_push(&out, t);
            free(t);
        }
        strlist_free(&parts);
        free(body);
        pyre_match_free(m);
    }
    free(src);
    free(raw);
    return out;
}

static bool present(int64_t id, const char *name, int64_t idx)
{
    bool found, ok;
    StrList tbl = anim_table(id, name, &found);
    ok = found && idx >= 0 && idx < (int64_t)tbl.n && strcmp(tbl.v[idx], "0") != 0;
    strlist_free(&tbl);
    return ok;
}

static void fail_msg(const SelRow *r, const char *what) { fprintf(stderr, "  char %02x: %s\n", (int)r->id, what); }

static void test_table_has_all_59_rows(void)
{
    bool ok = nrows == 0x3b;
    for (size_t i = 0; ok && i < nrows; i++) ok = rows[i].id == (int64_t)i;
    CHECK(ok);
}

static void test_win_count_matches_list(void)
{
    for (size_t i = 0; i < nrows; i++) {
        const SelRow *r = &rows[i];
        if (r->n != (int64_t)r->nwins) fail_msg(r, "count is more than the numbers listed");
        CHECK_INT_EQ(r->n, (int64_t)r->nwins);
        if (r->nlisted > 6) fail_msg(r, "the row holds 6 wins");
        CHECK(r->nlisted <= 6);
        if (r->n) {
            if (r->n != (int64_t)r->nlisted) fail_msg(r, "numbers listed beyond the count");
            CHECK_INT_EQ(r->n, (int64_t)r->nlisted);
        }
    }
}

static void test_taunt_exists_in_character_data(void)
{
    for (size_t i = 0; i < nrows; i++) {
        const SelRow *r = &rows[i];
        const char *name;
        if (!strcmp(r->group, "N")) continue;
        name = group_table(r->group);
        if (!name) fail_msg(r, "group not in GROUP_TABLE");
        CHECK(name != NULL);
        if (!name) continue;
        if (!present(r->id, name, r->no)) fprintf(stderr, "  char %02x: %s %lld is not in the character's data\n", (int)r->id, r->group, (long long)r->no);
        CHECK(present(r->id, name, r->no));
    }
}

static void test_wins_exist_in_character_data(void)
{
    for (size_t i = 0; i < nrows; i++) {
        const SelRow *r = &rows[i];
        bool repeated = false;
        for (size_t a = 0; a < r->nwins; a++)
            for (size_t b = a + 1; b < r->nwins; b++)
                if (r->listed[a] == r->listed[b]) repeated = true;
        if (repeated) fail_msg(r, "repeated win");
        CHECK(!repeated);
        for (size_t a = 0; a < r->nwins; a++) {
            bool ok = present(r->id, "win", r->listed[a]);
            if (!ok) fprintf(stderr, "  char %02x: Char_Win %lld is not in the data\n", (int)r->id, (long long)r->listed[a]);
            CHECK(ok);
        }
    }
}

static void test_row_without_taunt_says_why(void)
{
    for (size_t i = 0; i < nrows; i++)
        if (!strcmp(rows[i].group, "N")) CHECK(strstr(rows[i].tail, "no taunt:") != NULL);
}

static void test_row_without_win_says_why(void)
{
    for (size_t i = 0; i < nrows; i++)
        if (rows[i].n == 0) CHECK(strstr(rows[i].tail, "no win:") != NULL);
}

void suite_sel_pose(void)
{
    read_rows();
    test_table_has_all_59_rows();
    test_win_count_matches_list();
    test_taunt_exists_in_character_data();
    test_wins_exist_in_character_data();
    test_row_without_taunt_says_why();
    test_row_without_win_says_why();
    for (size_t i = 0; i < nrows; i++) {
        free(rows[i].group);
        free(rows[i].tail);
    }
    nrows = 0;
}
