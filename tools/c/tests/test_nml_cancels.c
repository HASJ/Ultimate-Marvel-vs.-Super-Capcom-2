/* Tests of lib/nml_cancels (tools/move_editor/nml_cancels.py): the cases of tools/move_editor/test_nml_cancels.py, with
 * the Python's literals: EncodingTests (2), ReadWriteTests (9), NormalsTests (5) and NamesTests (6).
 *
 * temp_repo is the Python's helper: a copy under <build>/test_tmp/nml_cancels/<case> of the files src_stage.stage_files
 * lists that the readers here use (src/s_plXX.c, src/pl_com.c, src/chrdef.c, include/pl_def.h) and the row file of the rule region
 * (src/rules/nml_cancel_rules.h), plus every
 * include/plXX_def.h: the Python's extract_command_normals reads the move names from the headers of its own repo, the
 * C's from the root it is given, so the copy gives the C the headers the Python reads. Its rule region is emptied, as
 * the Python empties it. The real src/ and include/ are only read.
 *
 * The six StageTests stay in Python: they run src_stage.SrcStage and src_stage.stage_files, which have no C port
 * yet. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git.h"
#include "nml_cancels.h"
#include "pyre.h"
#include "src_regions.h"
#include "test.h"
#include "util.h"

void suite_nml_cancels(void);

#define RYU 0x00
#define KEN 0x01
#define ANY NML_CANCELS_DIR_ANY
#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

/* the test's _REGION */
#define REGION "(/\\*\\s*NML_CANCEL_RULES_BEGIN\\s*\\*/).*?(/\\*\\s*NML_CANCEL_RULES_END\\s*\\*/)"

static StrList W;     /* the files set_rules wrote */
static SrcPatchErr E; /* its error */

/* ---- files ---- */

static void rm_tree(const char *dir)
{
    char pat[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            char sub[MAX_PATH * 2];
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                rm_tree(sub);
            } else {
                SetFileAttributesA(sub, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(sub);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

static char *join3(const char *a, const char *b, const char *c)
{
    char *p = backup_git_path_join(a, b), *q = backup_git_path_join(p, c);
    free(p);
    return q;
}

static char *read_file(const char *path)
{
    size_t n;
    char *b = (char *)util_read_bytes(path, &n);
    if (!b) util_die("cannot read %s", path);
    return b;
}

static void put_file(const char *path, const char *text)
{
    if (!util_write_bytes(path, text, strlen(text))) util_die("cannot write %s", path);
}

static void copy_rel(const char *root, const char *dir, const char *name)
{
    char *from = join3(test_root(), dir, name), *to = join3(root, dir, name);
    if (util_file_exists(from)) {
        size_t n;
        unsigned char *b = util_read_bytes(from, &n);
        if (!b || !util_write_bytes(to, b, n)) util_die("cannot copy %s", from);
        free(b);
    }
    free(from);
    free(to);
}

/* the text of the file the rule region is in (src/rules/nml_cancel_rules.h) as the test reads it: read_text, so "\r\n" is "\n" */
static char *rows_text(const char *root)
{
    char *path = backup_git_path_join(root, src_region_path(SRC_REGION_NML_CANCEL_RULES)), *raw = read_file(path), *text = util_replace(raw, "\r\n", "\n");
    free(raw);
    free(path);
    return text;
}

/* temp_repo(char_id, empty=True, crlf) */
static char *temp_repo(const char *name, int char_id, bool crlf)
{
    static const char *const SRC[] = {"pl_com.c", "chrdef.c"};
    char *base = backup_git_path_join(test_tmp(), "nml_cancels"), *root = backup_git_path_join(base, name);
    char *sd = backup_git_path_join(root, "src"), *id = backup_git_path_join(root, "include");
    char *real_inc = backup_git_path_join(test_root(), "include"), file_name[32], *path, *text, *body;
    StrList hs;
    PyReMatch *m;
    StrBuf sb;
    free(base);
    rm_tree(root);
    if (!util_mkdirs(sd) || !util_mkdirs(id)) util_die("cannot create %s", root);
    snprintf(file_name, sizeof file_name, "s_pl%02x.c", char_id);
    copy_rel(root, "src", file_name);
    for (size_t i = 0; i < N_OF(SRC); i++) copy_rel(root, "src", SRC[i]);
    {
        char *rd = join3(root, "src", "rules");
        if (!util_mkdirs(rd)) util_die("cannot create %s", rd);
        free(rd);
    }
    copy_rel(root, "src/rules", "nml_cancel_rules.h"); /* the rows of the region (src_region_path) */
    hs = util_list_dir(real_inc, "pl*_def.h"); /* plXX_def.h and pl_def.h */
    for (size_t i = 0; i < hs.n; i++) copy_rel(root, "include", hs.v[i]);
    strlist_free(&hs);
    text = rows_text(root);
    m = pyre_search(pyre_cached(REGION, PYRE_S), text, 0, PYRE_END);
    if (!m) util_die("the file of the rule region has no rule region");
    sb_init(&sb);
    sb_putn(&sb, text, (size_t)pyre_m_start(m, 0));
    sb_putn(&sb, text + pyre_m_start(m, 1), (size_t)(pyre_m_end(m, 1) - pyre_m_start(m, 1)));
    sb_puts(&sb, "\n\t");
    sb_putn(&sb, text + pyre_m_start(m, 2), (size_t)(pyre_m_end(m, 2) - pyre_m_start(m, 2)));
    sb_puts(&sb, text + pyre_m_end(m, 0));
    pyre_match_free(m);
    body = sb_take(&sb);
    if (crlf) {
        char *c = util_replace(body, "\n", "\r\n");
        free(body);
        body = c;
    }
    path = backup_git_path_join(root, src_region_path(SRC_REGION_NML_CANCEL_RULES));
    put_file(path, body);
    free(path);
    free(body);
    free(text);
    free(real_inc);
    free(sd);
    free(id);
    return root;
}

/* ---- calls ---- */

static NmlRule rule(int64_t src, int64_t tgt, int64_t dirs)
{
    NmlRule r = {src, tgt, dirs, NULL};
    return r;
}

/* set_rules, which must succeed; the number of files written */
static size_t set(const char *root, int64_t char_id, const NmlRule *rules, size_t n)
{
    bool ok = nml_cancels_set_rules(root, char_id, rules, n, &W, &E);
    CHECK(ok);
    if (!ok) {
        fprintf(stderr, "set_rules: %s: %s\n", E.type, E.msg);
        src_patch_err_free(&E);
    }
    return W.n;
}

static NmlRuleMap read_rules(const char *root)
{
    NmlRuleMap m;
    bool ok = nml_cancels_read_rules(root, &m, &E);
    CHECK(ok);
    if (!ok) src_patch_err_free(&E);
    return m;
}

static const NmlNormal *find(const NmlNormalVec *ns, const char *name)
{
    const NmlNormal *n = NULL;
    for (size_t i = 0; i < ns->n; i++) /* {n.name: n}: the later normal of a name */
        if (!strcmp(ns->v[i].name, name)) n = &ns->v[i];
    return n;
}

static void check_nos(const NmlNormal *n, const int64_t *want, size_t n_want)
{
    CHECK(n != NULL);
    if (!n) return;
    CHECK_INT_EQ(n->atck_nos.n, n_want);
    for (size_t i = 0; i < n_want && i < n->atck_nos.n; i++) CHECK_INT_EQ(n->atck_nos.v[i], want[i]);
}

static void finish(char *root)
{
    rm_tree(root);
    free(root);
}

/* ---- EncodingTests ---- */

static void test_encoding(void)
{
    char *path = join3(test_root(), "src", "pl_com.c"), *text = read_file(path);
    char *hpath = join3(test_root(), "include", "pl_def.h"), *hdr = read_file(hpath);
    StrMap defs, stance;
    PyReIter *it;
    PyReMatch *m;
    SmapVal v;
    smap_init(&defs);
    smap_init(&stance);
    it = pyre_finditer(pyre_cached("#define\\s+(NML_\\w+)\\s+(0x[0-9a-fA-F]+|\\d+)\\b", 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it))) {
        char *k = pyre_m_group(m, 1), *x = pyre_m_group(m, 2);
        int64_t n = 0;
        CHECK(util_py_int(x, 0, &n));
        smap_set(&defs, k, smap_val_i(n));
        free(k);
        free(x);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    it = pyre_finditer(pyre_cached("#define\\s+(STANCE_\\w+)\\s+(\\d+)", 0), hdr, 0, PYRE_END);
    while ((m = pyre_iter_next(it))) {
        char *k = pyre_m_group(m, 1), *x = pyre_m_group(m, 2);
        int64_t n = 0;
        CHECK(util_py_int(x, 10, &n));
        smap_set(&stance, k, smap_val_i(n));
        free(k);
        free(x);
        pyre_match_free(m);
    }
    pyre_iter_free(it);

    /* test_01_macros_match_the_c_source */
    for (int i = 0; i < 3; i++) {
        const char *sym = nml_cancels_stance_syms[i];
        char pat[96], key[48];
        PyReMatch *r;
        snprintf(pat, sizeof pat, "#define\\s+%s\\s+STANCE_", sym);
        r = pyre_search(pyre_cached(pat, 0), text, 0, PYRE_END);
        CHECK(r != NULL);
        pyre_match_free(r);
        snprintf(key, sizeof key, "STANCE_%s", sym + 4);
        CHECK(smap_get(&stance, key, &v) && v.i == i);
    }
    for (int i = 0; i < 2; i++) CHECK(smap_get(&defs, nml_cancels_pk_syms[i], &v) && v.i == i);
    for (int i = 0; i < 3; i++) CHECK(smap_get(&defs, nml_cancels_level_syms[i], &v) && v.i == i);
    for (int i = 0; i < 5; i++)
        CHECK(smap_get(&defs, nml_cancels_dir_syms[i].sym, &v) && v.i == nml_cancels_dir_syms[i].bit);
    CHECK(smap_get(&defs, "NML_DIR_ANY", &v) && v.i == NML_CANCELS_DIR_ANY);

    /* test_02_tgt_is_the_shared_atck_no */
    {
        int64_t want = 0;
        for (int s = 0; s < 3; s++)
            for (int p = 0; p < 2; p++)
                for (int l = 0; l < 3; l++, want++) {
                    int64_t a, b, c;
                    CHECK_INT_EQ(nml_cancels_tgt_value(s, p, l), want);
                    nml_cancels_tgt_parts(want, &a, &b, &c);
                    CHECK(a == s && b == p && c == l);
                }
    }
    smap_free(&defs);
    smap_free(&stance);
    free(text);
    free(hdr);
    free(path);
    free(hpath);
}

/* ---- ReadWriteTests ---- */

static void test_read_write(void)
{
    char *root;
    NmlRuleMap got;
    const NmlRuleVec *rv;

    /* test_01_empty_region_reads_nothing */
    root = temp_repo("rw01", RYU, false);
    got = read_rules(root);
    CHECK_INT_EQ(got.n, 0);
    nml_cancels_rule_map_free(&got);
    finish(root);

    /* test_02_round_trip */
    root = temp_repo("rw02", RYU, false);
    {
        NmlRule rules[3];
        char *text;
        rules[0] = rule(0x12, nml_cancels_tgt_value(1, 0, 2), ANY);
        rules[1] = rule(0x12, nml_cancels_tgt_value(1, 1, 2), NML_CANCELS_DIR_N | NML_CANCELS_DIR_B);
        rules[2] = rule(0x13, nml_cancels_tgt_value(1, 0, 2), ANY);
        CHECK_INT_EQ(set(root, RYU, rules, 3), 1);
        if (W.n) {
            const char *b = strrchr(W.v[0], '\\');
            CHECK_STR_EQ(b ? b + 1 : W.v[0], "nml_cancel_rules.h");
        }
        got = read_rules(root);
        rv = nml_cancels_rules_of(&got, RYU);
        CHECK(rv && rv->n == 3);
        for (size_t i = 0; rv && i < rv->n && i < 3; i++)
            CHECK(rv->v[i].src == rules[i].src && rv->v[i].tgt == rules[i].tgt && rv->v[i].dirs == rules[i].dirs);
        nml_cancels_rule_map_free(&got);
        text = rows_text(root);
        CHECK(strstr(text, "{ PL_RYU, 0x12, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_ANY },") != NULL);
        CHECK(strstr(text, "NML_DIR_N | NML_DIR_B") != NULL);
        free(text);
    }
    finish(root);

    /* test_03_other_characters_rows_are_kept */
    root = temp_repo("rw03", RYU, false);
    {
        NmlRule a = rule(0x00, 8, ANY), b = rule(0x02, 11, NML_CANCELS_DIR_F), c = rule(0x01, 9, ANY);
        set(root, RYU, &a, 1);
        set(root, KEN, &b, 1);
        set(root, RYU, &c, 1); /* replaces Ryu's, keeps Ken's */
        got = read_rules(root);
        rv = nml_cancels_rules_of(&got, RYU);
        CHECK(rv && rv->n == 1 && rv->v[0].src == 0x01 && rv->v[0].tgt == 9);
        rv = nml_cancels_rules_of(&got, KEN);
        CHECK(rv && rv->n == 1 && rv->v[0].src == 0x02 && rv->v[0].tgt == 11 && rv->v[0].dirs == NML_CANCELS_DIR_F);
        nml_cancels_rule_map_free(&got);
    }
    finish(root);

    /* test_04_clearing_a_character_removes_only_their_rows */
    root = temp_repo("rw04", RYU, false);
    {
        NmlRule a = rule(0x00, 8, ANY), b = rule(0x02, 11, ANY);
        set(root, RYU, &a, 1);
        set(root, KEN, &b, 1);
        set(root, RYU, NULL, 0);
        got = read_rules(root);
        CHECK(got.n == 1 && got.v[0].pl_type == KEN);
        nml_cancels_rule_map_free(&got);
        set(root, KEN, NULL, 0);
        got = read_rules(root);
        CHECK_INT_EQ(got.n, 0);
        nml_cancels_rule_map_free(&got);
    }
    finish(root);

    /* test_05_no_change_writes_nothing */
    root = temp_repo("rw05", RYU, false);
    {
        NmlRule a = rule(0x00, 8, ANY);
        CHECK_INT_EQ(set(root, RYU, NULL, 0), 0);
        set(root, RYU, &a, 1);
        CHECK_INT_EQ(set(root, RYU, &a, 1), 0);
    }
    finish(root);

    /* test_06_a_rule_with_no_direction_is_dropped */
    root = temp_repo("rw06", RYU, false);
    {
        NmlRule a = rule(0x00, 8, 0);
        set(root, RYU, &a, 1);
        got = read_rules(root);
        CHECK_INT_EQ(got.n, 0);
        nml_cancels_rule_map_free(&got);
    }
    finish(root);

    /* test_07_only_the_region_changes_and_the_terminator_stays */
    root = temp_repo("rw07", RYU, false);
    {
        NmlRule a = rule(0x00, 8, ANY);
        char *before = rows_text(root), *after, *cb, *ca;
        set(root, RYU, &a, 1);
        after = rows_text(root);
        cb = pyre_sub(pyre_cached(REGION, PYRE_S), "", before, 0);
        ca = pyre_sub(pyre_cached(REGION, PYRE_S), "", after, 0);
        CHECK_STR_EQ(cb, ca);
        {
            char *engine_path = join3(root, "src", "pl_com.c"), *engine = read_file(engine_path);
            CHECK(strstr(engine, "{ 0xff") != NULL); /* the terminator is in the table's own file, after the include */
            free(engine);
            free(engine_path);
        }
        free(before);
        free(after);
        free(cb);
        free(ca);
    }
    finish(root);

    /* test_08_missing_markers_is_a_clear_error: write_text writes "\r\n" on Windows */
    root = temp_repo("rw08", RYU, false);
    {
        NmlRule a = rule(0, 8, ANY);
        char *path = backup_git_path_join(root, src_region_path(SRC_REGION_NML_CANCEL_RULES)), *text = rows_text(root);
        char *x = util_replace(text, "NML_CANCEL_RULES_BEGIN", "X"), *crlf = util_replace(x, "\n", "\r\n");
        put_file(path, crlf);
        CHECK(!nml_cancels_set_rules(root, RYU, &a, 1, &W, &E));
        CHECK(E.type && !strcmp(E.type, "SrcPatchError"));
        CHECK_STR_EQ(E.msg, "src/rules/nml_cancel_rules.h has no NML_CANCEL_RULES_BEGIN / NML_CANCEL_RULES_END region");
        CHECK_INT_EQ(W.n, 0);
        src_patch_err_free(&E);
        free(path);
        free(text);
        free(x);
        free(crlf);
    }
    finish(root);

    /* test_09_crlf_files_keep_crlf */
    root = temp_repo("rw09", RYU, true);
    {
        NmlRule a = rule(0x00, 8, ANY);
        char *path = backup_git_path_join(root, src_region_path(SRC_REGION_NML_CANCEL_RULES)), *raw, *rest;
        set(root, RYU, &a, 1);
        raw = read_file(path);
        rest = util_replace(raw, "\r\n", "");
        CHECK(strchr(rest, '\n') == NULL);
        got = read_rules(root);
        rv = nml_cancels_rules_of(&got, RYU);
        CHECK(rv && rv->n == 1);
        nml_cancels_rule_map_free(&got);
        free(raw);
        free(rest);
        free(path);
    }
    finish(root);
}

/* ---- NormalsTests ---- */

static void test_normals(void)
{
    char *root = temp_repo("normals", RYU, false);
    NmlNormalVec ns = nml_cancels_normals(root, RYU);
    const NmlNormal *n;
    size_t plain = 0;

    /* test_01_the_eighteen_plain_normals_are_listed */
    for (size_t i = 0; i < ns.n; i++) {
        if (ns.v[i].command) continue;
        CHECK(ns.v[i].atck_nos.n == 1 && ns.v[i].atck_nos.v[0] == (int64_t)plain);
        CHECK_INT_EQ(nml_cancels_normal_tgt(&ns.v[i]), plain);
        plain++;
    }
    CHECK_INT_EQ(plain, 18);

    /* test_02_ryu_command_normals */
    {
        static const int64_t hp[] = {0x12, 0x13}, hk[] = {0x14};
        check_nos(find(&ns, "6+HP"), hp, 2);
        n = find(&ns, "6+HP");
        CHECK(n && n->command);
        CHECK(n && nml_cancels_normal_tgt(n) == nml_cancels_tgt_value(0, 0, 2));
        check_nos(find(&ns, "6+HK"), hk, 1);
    }

    /* test_03_a_command_normal_takes_its_direction_from_the_plain_one */
    n = find(&ns, "6+HP");
    CHECK(n && n->dirs == NML_CANCELS_DIR_F);
    n = find(&ns, "5HP");
    CHECK(n && n->dirs == (NML_CANCELS_DIR_N | NML_CANCELS_DIR_B));
    n = find(&ns, "5LP");
    CHECK(n && n->dirs == NML_CANCELS_GROUND_DIRS);

    /* test_04_jump_normals_tell_up_and_down_apart */
    n = find(&ns, "j.LP");
    CHECK(n && n->dirs == NML_CANCELS_DIR_ANY);
    n = find(&ns, "j.8MK");
    CHECK(n && n->dirs == NML_CANCELS_DIR_U);
    n = find(&ns, "j.MK");
    CHECK(n && n->dirs == (NML_CANCELS_DIR_ANY & ~NML_CANCELS_DIR_U));
    nml_cancels_normals_free(&ns);
    finish(root);

    /* test_05_every_character_lists_without_error */
    for (int cid = 0; cid < 0x3B; cid++) {
        char name[16];
        bool unique = true;
        snprintf(name, sizeof name, "every_%02x", cid);
        root = temp_repo(name, cid, false);
        ns = nml_cancels_normals(root, cid);
        finish(root);
        CHECK(ns.n >= 18);
        for (size_t i = 0; i < ns.n; i++)
            for (size_t k = i + 1; k < ns.n; k++)
                if (!strcmp(ns.v[i].name, ns.v[k].name)) unique = false;
        if (!unique) fprintf(stderr, "nml_cancels: %02x: duplicate names\n", cid);
        CHECK(unique);
        nml_cancels_normals_free(&ns);
    }
}

/* ---- NamesTests ---- */

static bool from_names(const char *root, int64_t src, const char *const *names, size_t n, NmlRuleVec *out)
{
    NmlAllowed a = {src, names, n};
    return nml_cancels_rules_from_names(root, RYU, &a, 1, out, &E);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void test_names(void)
{
    char *root = temp_repo("names", RYU, false);
    NmlRuleVec rules;

    /* test_01_rules_from_names */
    {
        static const char *const names[] = {"2HP", "2HK"};
        CHECK(from_names(root, 0x00, names, 2, &rules));
        CHECK_INT_EQ(rules.n, 2);
        if (rules.n == 2) {
            CHECK(rules.v[0].src == 0 && rules.v[0].tgt == 8 && rules.v[0].dirs == NML_CANCELS_GROUND_DIRS);
            CHECK(rules.v[1].src == 0 && rules.v[1].tgt == 11 && rules.v[1].dirs == NML_CANCELS_GROUND_DIRS);
        }
        nml_cancels_rules_free(&rules);
    }

    /* test_02_a_multi_hit_source_gets_a_rule_per_hit */
    {
        static const char *const names[] = {"2HP"};
        int64_t srcs[2] = {-1, -1};
        CHECK(from_names(root, 0x12, names, 1, &rules));
        CHECK_INT_EQ(rules.n, 2);
        for (size_t i = 0; i < rules.n && i < 2; i++) srcs[i] = rules.v[i].src;
        if (srcs[0] > srcs[1]) {
            int64_t t = srcs[0];
            srcs[0] = srcs[1];
            srcs[1] = t;
        }
        CHECK(srcs[0] == 0x12 && srcs[1] == 0x13);
        nml_cancels_rules_free(&rules);
    }

    /* test_03_plain_and_command_names_of_one_target_merge */
    {
        static const char *const names[] = {"5HP", "6+HP"};
        CHECK(from_names(root, 0x00, names, 2, &rules));
        CHECK_INT_EQ(rules.n, 1);
        if (rules.n == 1) {
            CHECK_INT_EQ(rules.v[0].tgt, nml_cancels_tgt_value(0, 0, 2));
            CHECK_INT_EQ(rules.v[0].dirs, NML_CANCELS_GROUND_DIRS);
        }
        nml_cancels_rules_free(&rules);
    }

    /* test_04_names_for_is_the_inverse */
    {
        static const char *const names[] = {"5HP", "6+HP", "2HK"};
        const char *want[] = {"5HP", "6+HP", "2HK"};
        StrList all = {0};
        CHECK(from_names(root, 0x00, names, 3, &rules));
        for (size_t i = 0; i < rules.n; i++) {
            StrList got = nml_cancels_names_for(root, RYU, &rules.v[i]);
            for (size_t k = 0; k < got.n; k++) strlist_push(&all, got.v[k]);
            strlist_free(&got);
        }
        qsort(all.v, all.n, sizeof *all.v, cmp_str);
        qsort(want, 3, sizeof *want, cmp_str);
        CHECK_INT_EQ(all.n, 3);
        for (size_t i = 0; i < all.n && i < 3; i++) CHECK_STR_EQ(all.v[i], want[i]);
        strlist_free(&all);
        nml_cancels_rules_free(&rules);
    }

    /* test_05_unknown_name_raises */
    {
        static const char *const names[] = {"9ZZ"};
        CHECK(!from_names(root, 0x00, names, 1, &rules));
        CHECK(E.type && !strcmp(E.type, "SrcPatchError"));
        CHECK_INT_EQ(rules.n, 0);
        src_patch_err_free(&E);
    }

    /* test_06_light_and_medium_together_warn */
    {
        NmlRule two[2];
        StrList w;
        two[0] = rule(0, nml_cancels_tgt_value(1, 0, 0), ANY);
        two[1] = rule(0, nml_cancels_tgt_value(1, 0, 1), ANY);
        CHECK(nml_cancels_warnings(root, RYU, two, 2, &w, &E));
        CHECK_INT_EQ(w.n, 1);
        strlist_free(&w);
        CHECK(nml_cancels_warnings(root, RYU, two, 1, &w, &E));
        CHECK_INT_EQ(w.n, 0);
        strlist_free(&w);
    }
    finish(root);
}

void suite_nml_cancels(void)
{
    test_encoding();
    test_read_write();
    test_normals();
    test_names();
    strlist_free(&W);
}
