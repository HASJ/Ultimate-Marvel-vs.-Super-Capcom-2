/* Tests of lib/src_regions: the table of the game source files and marked regions the tools read and write, against the
 * repository's own source. Name-anchored: no line number and no value is pinned. Every file of the table exists, every
 * marker of a row occurs exactly once in its file with its begin before its end, and the table's regexes find the
 * region; a region renamed or moved in the source without its row fails here, by name. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pyre.h"
#include "src_regions.h"
#include "test.h"
#include "util.h"

void suite_src_regions(void);

static char *read_text_of(const char *rel)
{
    char *path = util_path_join(test_root(), rel);
    size_t n = 0;
    unsigned char *b = util_read_bytes(path, &n);
    free(path);
    if (!b) return NULL;
    char *s = util_xstrndup((const char *)b, n);
    free(b);
    return s;
}

/* how many times text holds the marker as the source writes it (the name as a comment, one space inside each bracket),
 * and where the first is (NULL: none) */
static size_t count_marker(const char *text, const char *name, const char **first)
{
    char want[96];
    size_t n = 0;
    snprintf(want, sizeof want, "/* %s */", name);
    *first = NULL;
    for (const char *p = strstr(text, want); p; p = strstr(p + 1, want)) {
        if (!*first) *first = p;
        n++;
    }
    return n;
}

static void test_the_four_files_exist_and_agree_in_both_spellings(void)
{
    for (int f = 0; f < SRC_FILE_COUNT; f++) {
        char *path = util_path_join(test_root(), src_files[f].slash);
        CHECK(util_file_exists(path));
        free(path);
        char *back = util_replace(src_files[f].slash, "/", "\\");
        CHECK_STR_EQ(back, src_files[f].back);
        free(back);
    }
    CHECK_STR_EQ(src_files[SRC_FILE_ACT].slash, "src/pl_act.c"); /* Save's order */
    CHECK_STR_EQ(src_files[SRC_FILE_BOUNCE].slash, "src/pl_bounce.c");
    CHECK_STR_EQ(src_files[SRC_FILE_COM].slash, "src/pl_com.c");
    CHECK_STR_EQ(src_files[SRC_FILE_PDS].slash, "src/pl_pds.c");
}

static void test_every_marker_is_in_its_file_once_and_in_order(void)
{
    for (int i = 0; i < SRC_REGION_COUNT; i++) {
        const SrcRegion *r = &src_regions[i];
        CHECK_STR_EQ(src_region_path((SrcRegionId)i), src_files[r->file].slash);
        char *text = read_text_of(src_region_path((SrcRegionId)i));
        CHECK(text != NULL);
        if (!text) continue;
        if (!r->begin) { /* no markers: the file is all the row says */
            CHECK(!r->end && !r->re3 && !r->re1);
            free(text);
            continue;
        }
        const char *b, *e;
        size_t nb = count_marker(text, r->begin, &b), ne = count_marker(text, r->end, &e);
        if (nb != 1 || ne != 1 || !(b < e)) fprintf(stderr, "src_regions: row %d (%s, in %s)\n", i, r->begin, src_region_path((SrcRegionId)i));
        CHECK_INT_EQ(nb, 1);
        CHECK_INT_EQ(ne, 1);
        CHECK(b && e && b < e);
        /* the table's regexes find the region the markers bound, with the text between in the last group */
        PyReMatch *m3 = pyre_search(pyre_cached(r->re3, PYRE_S), text, 0, PYRE_END);
        PyReMatch *m1 = pyre_search(pyre_cached(r->re1, PYRE_S), text, 0, PYRE_END);
        CHECK(m3 != NULL && m1 != NULL);
        if (m3) pyre_match_free(m3);
        if (m1) pyre_match_free(m1);
        free(text);
    }
}

static void test_the_unmarked_rows_have_their_pattern_in_their_file(void)
{
    char *bounce = read_text_of(src_region_path(SRC_REGION_BOUNCE_RULES_DECL));
    CHECK(bounce && strstr(bounce, "bounce_rules"));
    free(bounce);
    char *act = read_text_of(src_region_path(SRC_REGION_GAUGE_TBL));
    CHECK(act && strstr(act, "atck_gauge_tbl"));
    CHECK(act && strstr(act, "pl_gauge_add"));
    CHECK_STR_EQ(src_region_path(SRC_REGION_GAUGE_ADD), src_region_path(SRC_REGION_GAUGE_TBL));
    free(act);
}

void suite_src_regions(void)
{
    test_the_four_files_exist_and_agree_in_both_spellings();
    test_every_marker_is_in_its_file_once_and_in_order();
    test_the_unmarked_rows_have_their_pattern_in_their_file();
}
