/* Tests of the same-key check of lib/rule_rows (rule_rows_dups): in a table where the first row that matches decides, two
 * rows with the same key leave the second one dead, and a union merge of two branches' rows keeps both; rbeat_chain_len is
 * indexed by pl_type, so its rows must follow the types in order. The suite runs the check on the repository's own tables
 * (no finding is allowed) and on scratch roots built to hold each kind of finding. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rule_rows.h"
#include "test.h"
#include "util.h"

void suite_rule_keys(void);

static void write_at(const char *root, const char *rel, const char *text)
{
    char *path = util_path_join(root, rel), *dir = util_xstrdup(path), *cut = strrchr(dir, '/');
    if (strrchr(dir, '\\') > cut) cut = strrchr(dir, '\\');
    if (cut) {
        *cut = '\0';
        if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    }
    if (!util_write_bytes(path, text, strlen(text))) util_die("cannot write %s", path);
    free(dir);
    free(path);
}

static size_t findings_with(const StrList *l, const char *table)
{
    size_t n = 0;
    char head[64];
    snprintf(head, sizeof head, "%s: ", table);
    for (size_t i = 0; i < l->n; i++)
        if (util_startswith(l->v[i], head) && !strstr(l->v[i], "not found")) n++;
    return n;
}

static void test_the_trees_own_tables_have_no_same_key_row(void)
{
    StrList found = {0};
    size_t n = rule_rows_dups(test_root(), &found);
    for (size_t i = 0; i < found.n; i++) fprintf(stderr, "rule_keys: %s\n", found.v[i]);
    CHECK_INT_EQ(n, 0);
    strlist_free(&found);
}

static void test_each_kind_of_finding_is_found(void)
{
    char *root = util_path_join(test_tmp(), "rule_keys_root");
    write_at(root, "src/pl_com.c",
             "static const Uint8 rbeat_chain_len[][3] = {\n\t{ 3, 3, 6 },\t/* 00 Ryu */\n\t{ 2, 2, 3 },\t/* 02 Guile */\n\t{ 3, 3, 6 },\t/* 01 Zangief */\n} ;\n"
             "static const RBEAT_RULE rbeat_rules[] = {\n\t{ PL_RYU, 50 },\n\t{ PL_KEN, 60 },\n\t{ PL_RYU, 70 },\n\t{ 0xff, 0 },\n} ;\n");
    write_at(root, "src/pl_bounce.c",
             "static const BOUNCE_RULE bounce_rules[] = {\n\t{ PL_KEN, ATCK_STAND_HK, 1, BOUNCE_PROP_WALL, 1, 6.5f },\n"
             "\t{ PL_KEN, 0x16, 0, BOUNCE_PROP_WALL, 1, 6.5f },\n"      /* 0x16: its own key, not a finding if ATCK_STAND_HK is another */
             "\t{ PL_KEN, ATCK_STAND_HK, 1, BOUNCE_PROP_GROUND, 1, 2.0f },\n} ;\n"
             "static const HIT_RULE air_hit_rules[] = {\n\t{ PL_AKUMA, 0x15, 0, 2, 0xff, 0xff },\n\t{ PL_AKUMA, 0x15, 2, 1, 0xff, 0xff },\n"
             "\t{ PL_HAYATO, 0x4a, 0, 2, 0xff, 0xff },\n\t{ PL_HAYATO, 0x4a, 1, 2, 0xff, 0xff },\n\t{ 0xff, 0xff, 0, 0, 0xff, 0xff }\n} ;\n");
    StrList found = {0};
    size_t n = rule_rows_dups(root, &found);
    CHECK_INT_EQ(findings_with(&found, "rbeat_chain_len"), 2); /* rows 1 and 2 are out of order */
    CHECK_INT_EQ(findings_with(&found, "rbeat_rules"), 1);     /* PL_RYU twice */
    CHECK(findings_with(&found, "bounce_rules") >= 1);         /* the same move and opponent twice */
    CHECK_INT_EQ(findings_with(&found, "air_hit_rules"), 1);   /* light and both: Akuma; light and heavy of Hayato are two keys */
    CHECK(n >= 5);
    strlist_free(&found);
    free(root);
}

void suite_rule_keys(void)
{
    test_the_trees_own_tables_have_no_same_key_row();
    test_each_kind_of_finding_is_found();
}
