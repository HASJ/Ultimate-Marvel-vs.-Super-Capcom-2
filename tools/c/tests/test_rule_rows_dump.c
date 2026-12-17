/* Tests of lib/rule_rows: the dump of what the tools read of the mod's 17 rule tables, which proves that a move of a table's
 * rows into a file of their own (src/rules/NAME.h, item C1) changes nothing the tools see.
 *
 * Without MVC2_RULE_ROWS_BASELINE the suite dumps the repository's tree, checks that every one of the 17 tables was found and
 * that a table read through its `#include "rules/NAME.h"` is the table written in place (a scratch root). With
 * MVC2_RULE_ROWS_BASELINE=DIR (a folder made earlier by `rule_rows_dump --out DIR` on the tree before the change) it also
 * compares each file of the dump with the baseline's, byte for byte, and names each file that differs.
 *
 * The suite ends with its report: the results first (the same on every run of one tree), then the run metadata. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rule_rows.h"
#include "test.h"
#include "util.h"

void suite_rule_rows_dump(void);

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

static char *read_all(const char *dir, const char *name)
{
    char *path = util_path_join(dir, name), *s = util_read_text(path);
    free(path);
    return s;
}

static size_t g_compared, g_differ;
static StrList g_differing;

/* a table written in place and the same table with its rows in an include file read the same, comments and all */
static void test_a_spliced_table_reads_as_one_written_in_place(void)
{
    char *root = util_path_join(test_tmp(), "rule_rows_splice");
    char *a = util_path_join(root, "a"), *b = util_path_join(root, "b");
    const char *rows = "\t{ PL_KEN, 1, 0, 0x06 },\t/* Ken sp Hadouken */\n\t{ PL_STRIDER, 0, ATCK_STAND_HP, 0x01 },\n";
    char *inplace = util_xmalloc(strlen(rows) + 400), *spliced = util_xmalloc(400);
    sprintf(inplace, "static const CANCEL_RULE cancel_rules[] = {\n/* CANCEL_RULES_BEGIN */\n%s/* CANCEL_RULES_END */\n\t{ 0xff, 0, 0, 0 },\n} ;\n", rows);
    sprintf(spliced, "static const CANCEL_RULE cancel_rules[] = {\n#include \"rules/cancel_rules.h\"\n\t{ 0xff, 0, 0, 0 },\n} ;\n");
    write_at(a, "src/pl_com.c", inplace);
    write_at(b, "src/pl_com.c", spliced);
    char *inc = util_xmalloc(strlen(rows) + 100);
    sprintf(inc, "/* CANCEL_RULES_BEGIN */\n%s/* CANCEL_RULES_END */\n", rows);
    write_at(b, "src/rules/cancel_rules.h", inc);
    RuleRows ra, rb;
    CHECK(rule_rows_read(a, RULE_CANCEL_RULES, &ra));
    CHECK(rule_rows_read(b, RULE_CANCEL_RULES, &rb));
    CHECK_INT_EQ(ra.n, 3);
    CHECK_INT_EQ(rb.n, ra.n);
    for (size_t i = 0; i < ra.n && i < rb.n; i++) {
        CHECK_STR_EQ(ra.v[i].text, rb.v[i].text);
        CHECK_STR_EQ(ra.v[i].comment, rb.v[i].comment);
    }
    if (ra.n >= 3) {
        CHECK_STR_EQ(ra.v[0].text, "{ PL_KEN, 1, 0, 0x06 }");
        CHECK_STR_EQ(ra.v[0].comment, "Ken sp Hadouken");
        CHECK_STR_EQ(ra.v[2].text, "{ 0xff, 0, 0, 0 }");
    }
    rule_rows_free(&ra);
    rule_rows_free(&rb);
    CHECK(!rule_rows_read(a, RULE_BOUNCE_RULES, &ra)); /* no such file: not found */
    free(inc);
    free(inplace);
    free(spliced);
    free(a);
    free(b);
    free(root);
}

static void test_every_table_of_the_tree_is_found_and_dumped(void)
{
    char *dir = util_path_join(test_tmp(), "rule_rows_dump_out"), *err = NULL;
    CHECK(rule_rows_dump(test_root(), dir, &err));
    free(err);
    for (int i = 0; i < RULE_COUNT; i++) {
        char name[96];
        snprintf(name, sizeof name, "%s.txt", rule_tables[i].name);
        char *text = read_all(dir, name);
        CHECK(text != NULL);
        CHECK(text && strncmp(text, "# not found", 11) != 0);
        free(text);
    }
    const char *base = getenv("MVC2_RULE_ROWS_BASELINE");
    if (base && *base) {
        StrList files = util_list_dir(base, "*.txt");
        CHECK(files.n >= (size_t)RULE_COUNT);
        for (size_t i = 0; i < files.n; i++) {
            char *want = read_all(base, files.v[i]), *got = read_all(dir, files.v[i]);
            g_compared++;
            if (!want || !got || strcmp(want, got)) {
                g_differ++;
                strlist_push(&g_differing, files.v[i]);
            }
            CHECK(want && got && !strcmp(want, got));
            free(want);
            free(got);
        }
        strlist_free(&files);
    }
    free(dir);
}

void suite_rule_rows_dump(void)
{
    clock_t t0 = clock();
    test_a_spliced_table_reads_as_one_written_in_place();
    test_every_table_of_the_tree_is_found_and_dumped();
    const char *base = getenv("MVC2_RULE_ROWS_BASELINE");
    printf("== rule_rows_dump: results ==\n");
    printf("tables dumped: %d\n", (int)RULE_COUNT);
    printf("baseline: %s\n", base && *base ? "compared" : "none given (MVC2_RULE_ROWS_BASELINE)");
    printf("files compared: %zu, different: %zu\n", g_compared, g_differ);
    for (size_t i = 0; i < g_differing.n; i++) printf("  differs: %s\n", g_differing.v[i]);
    printf("== rule_rows_dump: run metadata ==\n");
    printf("root: %s\nbaseline folder: %s\nms: %ld\n", test_root(), base && *base ? base : "-",
           (long)((clock() - t0) * 1000 / CLOCKS_PER_SEC));
    strlist_free(&g_differing);
}
