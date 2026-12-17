/* Reverse beat on the Gauge, Cancels & Other tab: every character uses the percent its original chain gives
 * (RBEAT_DEFAULT_PCT less RBEAT_CHAIN_STEP_PCT per normal short of six, src/pl_com.c; 65 for Ryu) unless
 * an override row of rbeat_rules[] (between REVERSE_BEAT_BEGIN and REVERSE_BEAT_END) says otherwise. The editor
 * loads the default and the rows, the switches write or remove the character's row, and the save rewrites the
 * marked region only (c_data_save_rbeat_rules, the writer the Save and Test in Game use), into a copy of the real
 * src/pl_com.c that is then read back. The cancel rules' save (c_data_save_cancel_rules) is checked on a copy of their own
 * file, src/rules/cancel_rules.h: it keeps the file's line ends, so only its CANCEL_RULES region changes. */
#include "app_test.h"
#include "c_data.h"
#include "src_regions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_app_rbeat(void);

#define REQUIRE(cond)              \
    do {                           \
        bool ok = (cond);          \
        CHECK(ok);                 \
        if (!ok) {                 \
            app_test_shared_end(); \
            return;                \
        }                          \
    } while (0)

static ptrdiff_t row_of(const App *app, int64_t char_id)
{
    for (size_t i = 0; i < app->rbeat_rules.n; i++)
        if (app->rbeat_rules.v[i].pl_type == char_id) return (ptrdiff_t)i;
    return -1;
}

/* the file's raw bytes (no newline translation), NUL-terminated */
static char *read_raw(const char *path)
{
    size_t n;
    unsigned char *b = util_read_bytes(path, &n);
    if (!b) return NULL;
    char *s = malloc(n + 1);
    memcpy(s, b, n);
    s[n] = 0;
    free(b);
    return s;
}

/* the bytes of the file before the begin marker and from the end marker on */
static bool outside_markers(const char *text, const char *begin, const char *end, size_t *head, const char **tail)
{
    const char *b = strstr(text, begin), *e = strstr(text, end);
    if (!b || !e || e < b) return false;
    *head = (size_t)(b - text);
    *tail = e;
    return true;
}

static bool outside_region(const char *text, size_t *head, const char **tail)
{
    return outside_markers(text, "/* REVERSE_BEAT_BEGIN */", "/* REVERSE_BEAT_END */", head, tail);
}

/* The scratch root of a test: a copy of every source file of the table of files (src_regions.h) under the TEMP folder.
 * The rows of each table are in the file of its region (src_region_path). */
static char *scratch_root(const App *app, const char *name)
{
    const char *tmp = getenv("TEMP");
    char *root = util_path_join(tmp ? tmp : ".", name);
    for (int f = 0; f < SRC_FILE_COUNT; f++) {
        char *from = util_path_join(app->repo_root, src_files[f].slash), *to = util_path_join(root, src_files[f].slash);
        char *dir = util_xstrdup(to), *cut = strrchr(dir, '/');
        char *text = read_raw(from);
        if (cut) {
            *cut = 0;
            util_mkdirs(dir);
        }
        if (text) util_write_bytes(to, text, strlen(text));
        free(text);
        free(dir);
        free(to);
        free(from);
    }
    return root;
}

static void scratch_remove(const char *root)
{
    for (int f = 0; f < SRC_FILE_COUNT; f++) {
        char *to = util_path_join(root, src_files[f].slash);
        DeleteFileA(to);
        free(to);
    }
    char *rules = util_path_join(root, "src/rules"), *src = util_path_join(root, "src");
    RemoveDirectoryA(rules);
    RemoveDirectoryA(src);
    RemoveDirectoryA(root);
    free(rules);
    free(src);
}

/* Saves the editor's rows into root's file of the reverse beat table and reads them back. */
static bool save_and_reread(App *app, const char *root, RbeatVec *back)
{
    if (!c_data_save_rbeat_rules(root, app->rbeat_rules.v, app->rbeat_rules.n)) return false;
    *back = (RbeatVec){0};
    c_data_parse_rbeat_rules(root, back);
    return true;
}

static void test_reverse_beat_default_override_and_save(void)
{
    App *app = app_test_shared_get(0);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;

    /* the scratch root: a copy of the real source files; the reverse beat rows and the cancel rows are in files of their own */
    char *root = scratch_root(app, "mvc2_rbeat_test");
    char *file = util_path_join(root, src_region_path(SRC_REGION_REVERSE_BEAT));
    char *orig = read_raw(file);
    REQUIRE(orig != NULL);
    char *rules_file = util_path_join(root, src_region_path(SRC_REGION_CANCEL_RULES));
    char *rules_orig = read_raw(rules_file);
    REQUIRE(rules_orig != NULL);

    /* load: the default (Ryu chains three normals: 80 - 3 * 5), and no row for Ryu */
    CHECK_INT_EQ(app->rbeat_default, 65);
    REQUIRE(row_of(app, 0) < 0);
    app_sync_cancel_to_ui(app);
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_rbeat_default), 1);
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_rbeat_on), 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_pct), "65");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_status), "Reverse beat: the default by its chain (on, 65%; jump 65%, super jump 80%)");
    size_t undo_base = app->undo_stack.n;

    /* the default's own value writes no row */
    app_on_rbeat_changed(app);
    CHECK(row_of(app, 0) < 0);
    CHECK(!app->rbeat_dirty);

    /* the percent: an override row */
    tkc_var_set_int(tk, app->var_rbeat_pct, 70);
    app_on_rbeat_changed(app);
    ptrdiff_t i = row_of(app, 0);
    REQUIRE(i >= 0);
    CHECK_INT_EQ(app->rbeat_rules.v[i].pct, 70);
    CHECK(app->rbeat_dirty);
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_rbeat_default), 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_status), "Reverse beat: this character's override (on, 70%)");

    /* off: the row's percent is 0, the spin shows the default */
    tkc_var_set_int(tk, app->var_rbeat_on, 0);
    app_on_rbeat_changed(app);
    i = row_of(app, 0);
    REQUIRE(i >= 0);
    CHECK_INT_EQ(app->rbeat_rules.v[i].pct, 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_pct), "65");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_status), "Reverse beat: this character's override (off)");

    /* save the off row, read it back; the rest of the file is unchanged */
    RbeatVec back;
    REQUIRE(save_and_reread(app, root, &back));
    CHECK_INT_EQ(back.n, 1);
    if (back.n == 1) {
        CHECK_INT_EQ(back.v[0].pl_type, 0);
        CHECK_INT_EQ(back.v[0].pct, 0);
        CHECK_STR_EQ(back.v[0].comment, "Ryu reverse beat");
    }
    c_data_rbeat_rules_free(&back);
    char *saved = read_raw(file);
    REQUIRE(saved != NULL);
    size_t head0, head1;
    const char *tail0, *tail1;
    REQUIRE(outside_region(orig, &head0, &tail0) && outside_region(saved, &head1, &tail1));
    CHECK_INT_EQ(head1, head0);
    CHECK(!memcmp(saved, orig, head0));
    CHECK_STR_EQ(tail1, tail0);
    CHECK(strstr(saved, "\t{ PL_RYU            , 0 },\t/* Ryu reverse beat */\n") != NULL);
    free(saved);

    /* on again from the default percent, then 100 */
    tkc_var_set_int(tk, app->var_rbeat_on, 1);
    tkc_var_set_int(tk, app->var_rbeat_pct, 100);
    app_on_rbeat_changed(app);
    i = row_of(app, 0);
    REQUIRE(i >= 0);
    CHECK_INT_EQ(app->rbeat_rules.v[i].pct, 100);
    REQUIRE(save_and_reread(app, root, &back));
    CHECK(back.n == 1 && back.v[0].pct == 100);
    c_data_rbeat_rules_free(&back);

    /* Use Default removes the row: the save gives back the original file, byte for byte */
    tkc_var_set_int(tk, app->var_rbeat_default, 1);
    app_on_rbeat_default_changed(app);
    CHECK(row_of(app, 0) < 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_status), "Reverse beat: the default by its chain (on, 65%; jump 65%, super jump 80%)");
    REQUIRE(save_and_reread(app, root, &back));
    CHECK_INT_EQ(back.n, 0);
    c_data_rbeat_rules_free(&back);
    saved = read_raw(file);
    CHECK(saved && !strcmp(saved, orig));
    free(saved);

    /* the cancel rules' save (c_data_save_cancel_rules) keeps the file's line ends too: with a row left out, only
       the CANCEL_RULES region changes. Restoring all rows preserves their values. */
    REQUIRE(app->cancel_rules.n > 0);
    REQUIRE(c_data_save_cancel_rules(root, app->cancel_rules.v, app->cancel_rules.n - 1));
    saved = read_raw(rules_file);
    REQUIRE(saved != NULL);
    REQUIRE(outside_markers(rules_orig, "/* CANCEL_RULES_BEGIN */", "/* CANCEL_RULES_END */", &head0, &tail0)
            && outside_markers(saved, "/* CANCEL_RULES_BEGIN */", "/* CANCEL_RULES_END */", &head1, &tail1));
    CHECK_INT_EQ(head1, head0);
    CHECK(!memcmp(saved, rules_orig, head0));
    CHECK_STR_EQ(tail1, tail0);
    CHECK(strcmp(saved, rules_orig) != 0);
    CHECK((strchr(saved, '\r') != NULL) == (strchr(rules_orig, '\r') != NULL));
    free(saved);
    saved = read_raw(file); /* the cancel rules' file is the only one it writes: the reverse beat's is as that save left it */
    CHECK(saved && !strcmp(saved, orig));
    free(saved);
    REQUIRE(c_data_save_cancel_rules(root, app->cancel_rules.v, app->cancel_rules.n));
    CancelVec restored = {0};
    c_data_parse_cancel_rules(root, &restored);
    CHECK_INT_EQ(restored.n, app->cancel_rules.n);
    for (size_t k = 0; k < restored.n && k < app->cancel_rules.n; k++) {
        const CancelRule *expected = &app->cancel_rules.v[k];
        const CancelRule *actual = &restored.v[k];
        CHECK_INT_EQ(actual->pl_type, expected->pl_type);
        CHECK_INT_EQ(actual->act_kind, expected->act_kind);
        CHECK_INT_EQ(actual->move_id, expected->move_id);
        CHECK_INT_EQ(actual->flags, expected->flags);
        CHECK_INT_EQ(actual->vers, expected->vers);
        CHECK_STR_EQ(actual->comment, expected->comment);
    }
    c_data_cancel_rules_free(&restored);

    /* Use Default off writes the row the switches show */
    tkc_var_set_int(tk, app->var_rbeat_default, 0);
    app_on_rbeat_default_changed(app);
    i = row_of(app, 0);
    CHECK(i >= 0 && app->rbeat_rules.v[i].pct == 65);

    /* undo walks back to the loaded state, clean */
    CHECK_INT_EQ(app->undo_stack.n - undo_base, 5);
    while (app->undo_stack.n > undo_base) app_undo(app);
    CHECK(row_of(app, 0) < 0);
    CHECK(!app->rbeat_dirty);
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_rbeat_default), 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_rbeat_status), "Reverse beat: the default by its chain (on, 65%; jump 65%, super jump 80%)");

    scratch_remove(root);
    free(rules_file);
    free(rules_orig);
    free(file);
    free(root);
    free(orig);
    app_test_shared_end();
}

/* Chains on or off (chain_off_rules[], CHAIN_RULES_BEGIN/END) and the "from" limits of the selected normal
 * (nml_from_rules[], NML_FROM_RULES_BEGIN/END) on the same tab: the switch and the Add/Remove From buttons write or
 * remove rows, undo walks back to the loaded state, and the saves rewrite their region only, into a copy of the real
 * src/pl_com.c that is then read back. */
static void test_chains_and_from_limits(void)
{
    App *app = app_test_shared_get(0);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    int64_t keep_atck = app->current_atck_no;
    bool keep_no_hit = app->no_active_hit_data;

    char *root = scratch_root(app, "mvc2_chain_from_test");
    char *chain_file = util_path_join(root, src_region_path(SRC_REGION_CHAIN_RULES));
    char *chain_orig = read_raw(chain_file);
    REQUIRE(chain_orig != NULL);
    char *from_file = util_path_join(root, src_region_path(SRC_REGION_NML_FROM_RULES));
    char *from_orig = read_raw(from_file);
    REQUIRE(from_orig != NULL);

    /* load: both tables ship empty */
    CHECK_INT_EQ(app->chain_off_rules.n, 0);
    CHECK_INT_EQ(app->from_rules.n, 0);
    app->no_active_hit_data = false;
    app->current_atck_no = 0x02; /* Ryu's 5HP */
    app_sync_cancel_to_ui(app);
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_chains_on), 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_from_status), "From limits of 5HP: none (any normal may cancel into it)");
    size_t undo_base = app->undo_stack.n;

    /* chains off: a row for Ryu; on again: no row */
    tkc_var_set_int(tk, app->var_chains_on, 0);
    app_on_chains_changed(app);
    REQUIRE(app->chain_off_rules.n == 1);
    CHECK_INT_EQ(app->chain_off_rules.v[0].pl_type, 0);
    CHECK_STR_EQ(app->chain_off_rules.v[0].comment, "Ryu chains off");
    CHECK(app->chain_dirty);
    REQUIRE(c_data_save_chain_off_rules(root, app->chain_off_rules.v, app->chain_off_rules.n));
    char *saved = read_raw(chain_file);
    REQUIRE(saved != NULL);
    size_t head0, head1;
    const char *tail0, *tail1;
    REQUIRE(outside_markers(chain_orig, "/* CHAIN_RULES_BEGIN */", "/* CHAIN_RULES_END */", &head0, &tail0) &&
            outside_markers(saved, "/* CHAIN_RULES_BEGIN */", "/* CHAIN_RULES_END */", &head1, &tail1));
    CHECK_INT_EQ(head1, head0);
    CHECK(!memcmp(saved, chain_orig, head0));
    CHECK_STR_EQ(tail1, tail0);
    CHECK(strstr(saved, "\t{ PL_RYU },\t/* Ryu chains off */\n") != NULL);
    free(saved);
    ChainOffVec co = {0};
    c_data_parse_chain_off_rules(root, &co);
    CHECK(co.n == 1 && co.v[0].pl_type == 0);
    c_data_chain_off_rules_free(&co);

    /* from limits of 5HP: 5MP, then 2MP; 5HP is the neutral and back classes (forward is Ryu's 6HP) */
    tkc_var_set(tk, app->var_from_src, "5MP");
    app_on_from_add(app);
    tkc_var_set(tk, app->var_from_src, "2MP");
    app_on_from_add(app);
    app_on_from_add(app); /* already there: no row, no undo step */
    REQUIRE(app->from_rules.n == 2);
    CHECK(app->from_rules.v[0].pl_type == 0 && app->from_rules.v[0].tgt == 2 && app->from_rules.v[0].dirs == 0x05 &&
          app->from_rules.v[0].src == 0x01);
    CHECK_INT_EQ(app->from_rules.v[1].src, 0x07);
    CHECK_STR_EQ(app->from_rules.v[0].comment, "Ryu 5HP from 5MP");
    CHECK(app->from_dirty);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_from_status), "From limits of 5HP: only from 5MP, 2MP");
    tkc_var_set(tk, app->var_from_src, "5MP");
    app_on_from_remove(app);
    REQUIRE(app->from_rules.n == 1);
    CHECK_INT_EQ(app->from_rules.v[0].src, 0x07);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_from_status), "From limits of 5HP: only from 2MP");

    /* the second hit of 6HP selects the command normal: its row is the stand HP target in the forward class */
    app->current_atck_no = 0x13;
    tkc_var_set(tk, app->var_from_src, "5MP");
    app_on_from_add(app);
    REQUIRE(app->from_rules.n == 2);
    CHECK(app->from_rules.v[1].tgt == 2 && app->from_rules.v[1].dirs == 0x02 && app->from_rules.v[1].src == 0x01);

    /* the save writes both rows in the region only; read back they are the editor's rows */
    REQUIRE(c_data_save_nml_from_rules(root, app->from_rules.v, app->from_rules.n));
    saved = read_raw(from_file);
    REQUIRE(saved != NULL);
    REQUIRE(outside_markers(saved, "/* NML_FROM_RULES_BEGIN */", "/* NML_FROM_RULES_END */", &head1, &tail1));
    CHECK(strstr(saved, "\t{ PL_RYU, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_N | NML_DIR_B, 0x07 },\t/* Ryu 5HP from 2MP */\n") != NULL);
    CHECK(strstr(saved, "NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F, 0x01 },") != NULL);
    CHECK((strchr(saved, '\r') != NULL) == (strchr(from_orig, '\r') != NULL));
    free(saved);
    NmlFromVec fr = {0};
    c_data_parse_nml_from_rules(root, &fr);
    CHECK(fr.n == 2 && fr.v[0].src == 0x07 && fr.v[0].dirs == 0x05 && fr.v[1].dirs == 0x02);
    c_data_nml_from_rules_free(&fr);

    /* undo walks back to the loaded state, clean: chains off, two adds, a remove, an add */
    CHECK_INT_EQ(app->undo_stack.n - undo_base, 5);
    while (app->undo_stack.n > undo_base) app_undo(app);
    CHECK_INT_EQ(app->chain_off_rules.n, 0);
    CHECK_INT_EQ(app->from_rules.n, 0);
    CHECK(!app->chain_dirty && !app->from_dirty);
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_chains_on), 1);

    /* the empty tables give back the original file, byte for byte */
    REQUIRE(c_data_save_chain_off_rules(root, NULL, 0) && c_data_save_nml_from_rules(root, NULL, 0));
    saved = read_raw(chain_file);
    CHECK(saved && !strcmp(saved, chain_orig));
    free(saved);
    saved = read_raw(from_file);
    CHECK(saved && !strcmp(saved, from_orig));
    free(saved);

    app->current_atck_no = keep_atck;
    app->no_active_hit_data = keep_no_hit;
    scratch_remove(root);
    free(chain_file);
    free(chain_orig);
    free(from_file);
    free(from_orig);
    free(root);
    app_test_shared_end();
}

void suite_app_rbeat(void)
{
    test_reverse_beat_default_override_and_save();
    test_chains_and_from_limits();
    app_test_shared_close();
}
