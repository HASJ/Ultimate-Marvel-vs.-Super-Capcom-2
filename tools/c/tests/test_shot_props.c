/* Tests of lib/shot_props: the speed assignments of every shot file of the cast (src/shlXX_YY.c, src/plsXX_YY.c; Abyss's
 * 18, 19 and 1a left out), on copies under test_tmp(). Each plain literal found is patched to another value, read back
 * with that value, patched back, and the file is byte equal to the original afterwards. A literal whose old value no
 * longer matches, and a value out of a float's range, are refused and write nothing. The count of literals, other
 * numbers, tables and computed lines is printed per file and in total. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git.h"
#include "calc_core.h"
#include "shot_props.h"
#include "test.h"
#include "util.h"

void suite_shot_props(void);

static bool abyss(const char *name)
{
    /* "shl18_00.c", "pls19_02.c" */
    return !strncmp(name + 3, "18", 2) || !strncmp(name + 3, "19", 2) || !strncmp(name + 3, "1a", 2);
}

static bool copy_file(const char *from, const char *to)
{
    size_t n;
    unsigned char *b = util_read_bytes(from, &n);
    bool ok = b && util_write_bytes(to, b, n);
    free(b);
    return ok;
}

static const ShotSpdSet *find_set(const ShotSpdSets *v, int axis, int64_t line)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].axis == axis && v->v[i].line == line) return &v->v[i];
    return NULL;
}

/* Every literal of the file to another value and back; the counts added to tot (literal, number, table, computed). */
static void round_trip(const char *root, const char *stem, size_t tot[4], size_t *files_with)
{
    char rel[96];
    snprintf(rel, sizeof rel, "src/%s.c", stem);
    char *path = backup_git_path_join(root, rel);
    size_t on;
    unsigned char *orig = util_read_bytes(path, &on);
    CHECK(orig != NULL);
    ShotSpdSets sets = {0};
    SrcPatchErr err = {0};
    bool ok = shot_props_read(root, stem, &sets, &err);
    CHECK(ok);
    if (!ok) {
        printf("  %s: %s\n", stem, err.msg ? err.msg : "?");
        src_patch_err_free(&err);
    }
    size_t c[4] = {0};
    for (size_t i = 0; i < sets.n; i++) {
        const ShotSpdSet *s = &sets.v[i];
        c[s->literal ? 0 : s->kind == SHOT_SPD_NUMBER ? 1 : s->kind == SHOT_SPD_TABLE ? 2 : 3]++;
        if (!s->literal) continue;
        double old = s->value, next = old + 1.0;
        int64_t line = s->line;
        int axis = s->axis;
        char *func = util_xstrdup(s->func);
        int64_t ord = s->ordinal;
        StrList w = {0};
        bool set = shot_props_set_speed(root, stem, func, axis, ord, old, next, &w, &err);
        if (!set) printf("  %s:%lld: %s\n", stem, (long long)line, err.msg ? err.msg : "?");
        CHECK(set);
        CHECK_INT_EQ(w.n, 1);
        src_patch_err_free(&err);
        ShotSpdSets again = {0};
        CHECK(shot_props_read(root, stem, &again, &err));
        const ShotSpdSet *a = find_set(&again, axis, line);
        CHECK(a && a->literal && (float)a->value == (float)next);
        CHECK(a && a->literal && a->ordinal == ord && !strcmp(a->func, func));
        double now = a && a->literal ? a->value : next;
        shot_props_sets_free(&again);
        set = shot_props_set_speed(root, stem, func, axis, ord, now, old, &w, &err);
        CHECK(set);
        src_patch_err_free(&err);
        size_t bn;
        unsigned char *back = util_read_bytes(path, &bn);
        bool same = back && bn == on && !memcmp(back, orig, on);
        if (!same) printf("  %s:%lld: not byte equal after the round trip\n", stem, (long long)line);
        CHECK(same);
        if (!same && back) util_write_bytes(path, orig, on); /* the next literal starts from the original */
        free(back);
        strlist_free(&w);
        free(func);
    }
    printf("  %-9s %zu literal, %zu other number, %zu table, %zu computed\n", stem, c[0], c[1], c[2], c[3]);
    for (int k = 0; k < 4; k++) tot[k] += c[k];
    if (c[0]) (*files_with)++;
    shot_props_sets_free(&sets);
    free(orig);
    free(path);
}

/* A stale old value and a value out of range are refused, name the file and line, and write nothing. */
static void refusals(const char *root, const char *stem)
{
    ShotSpdSets sets = {0};
    SrcPatchErr err = {0};
    CHECK(shot_props_read(root, stem, &sets, &err));
    const ShotSpdSet *s = NULL;
    for (size_t i = 0; i < sets.n && !s; i++)
        if (sets.v[i].literal) s = &sets.v[i];
    CHECK(s != NULL);
    if (!s) {
        shot_props_sets_free(&sets);
        return;
    }
    char rel[96], at[160];
    snprintf(rel, sizeof rel, "src/%s.c", stem);
    char *path = backup_git_path_join(root, rel);
    snprintf(at, sizeof at, "%s:%lld:", path, (long long)s->line);
    size_t on, bn;
    unsigned char *orig = util_read_bytes(path, &on);
    StrList w = {0};
    CHECK(!shot_props_set_speed(root, stem, s->func, s->axis, s->ordinal, s->value + 3.0, 1.0, &w, &err));
    CHECK(err.msg && strstr(err.msg, at) && strstr(err.msg, "not"));
    CHECK_INT_EQ(w.n, 0);
    src_patch_err_free(&err);
    CHECK(!shot_props_check_value(s, 1e39, &err));
    CHECK(err.msg && strstr(err.msg, "out of its range"));
    src_patch_err_free(&err);
    CHECK(!shot_props_set_speed(root, stem, s->func, s->axis, s->ordinal, s->value, NAN, &w, &err));
    src_patch_err_free(&err);
    CHECK(!shot_props_set_speed(root, stem, s->func, s->axis, s->ordinal + 1000, s->value, 1.0, &w, &err));
    CHECK(err.msg && strstr(err.msg, "any more"));
    src_patch_err_free(&err);
    unsigned char *back = util_read_bytes(path, &bn);
    CHECK(back && bn == on && !memcmp(back, orig, on));
    free(back);
    free(orig);
    free(path);
    strlist_free(&w);
    shot_props_sets_free(&sets);
}

/* The form of a new literal: a float keeps its decimals and its f, an integer stays one while whole, a sign comes and goes. */
static void forms(const char *root)
{
    char *dir = backup_git_path_join(root, "src");
    util_mkdirs(dir);
    char *path = backup_git_path_join(dir, "shlfe_00.c");
    const char *text = "void shlfe_00_move( PLAYER_WORK *ew )\r\n{\r\n\tew->spd.x = -DOT_X( 4.50f ) ;\r\n"
                       "\tew->spd.y = 0 ;\r\n\tew->spd.x = 2.142857f ; /* a comment */\r\n}\r\n";
    util_write_bytes(path, text, strlen(text));
    StrList w = {0};
    SrcPatchErr err = {0};
    CHECK(shot_props_set_speed(root, "shlfe_00", "shlfe_00_move", 0, 0, -4.5, 7.25, &w, &err));
    CHECK(shot_props_set_speed(root, "shlfe_00", "shlfe_00_move", 1, 0, 0.0, -3.0, &w, &err));
    CHECK(shot_props_set_speed(root, "shlfe_00", "shlfe_00_move", 0, 1, 2.142857, 2.5, &w, &err));
    char *got = (char *)util_read_bytes(path, &(size_t){0});
    CHECK_STR_EQ(got, "void shlfe_00_move( PLAYER_WORK *ew )\r\n{\r\n\tew->spd.x = DOT_X( 7.25f ) ;\r\n"
                      "\tew->spd.y = -3 ;\r\n\tew->spd.x = 2.500000f ; /* a comment */\r\n}\r\n"); /* the old literal's six decimals */
    free(got);
    CHECK(shot_props_set_speed(root, "shlfe_00", "shlfe_00_move", 1, 0, -3.0, 0.5, &w, &err));
    got = (char *)util_read_bytes(path, &(size_t){0});
    CHECK(got && strstr(got, "ew->spd.y = 0.5f ;"));
    free(got);
    src_patch_err_free(&err);
    strlist_free(&w);
    DeleteFileA(path);
    free(path);
    free(dir);
}

void suite_shot_props(void)
{
    calc_root_set(test_root());
    char *root = backup_git_path_join(test_tmp(), "shot_props");
    char *dst_src = backup_git_path_join(root, "src");
    char *src = backup_git_path_join(test_root(), "src");
    CHECK(util_mkdirs(dst_src));
    StrList all = {0};
    for (int k = 0; k < 2; k++) {
        StrList names = util_list_dir(src, k ? "pls*_*.c" : "shl*_*.c");
        for (size_t i = 0; i < names.n; i++) {
            const char *n = names.v[i];
            if (strlen(n) < 8 || n[5] != '_' || abyss(n)) continue;
            char *from = backup_git_path_join(src, n), *to = backup_git_path_join(dst_src, n);
            CHECK(copy_file(from, to));
            strlist_push(&all, n);
            free(from);
            free(to);
        }
        strlist_free(&names);
    }
    CHECK(all.n > 300);
    size_t tot[4] = {0}, files_with = 0;
    char *first = NULL; /* the first file with a literal */
    printf("shot_props: speed assignments per shot file\n");
    for (size_t i = 0; i < all.n; i++) {
        char *stem = util_xstrndup(all.v[i], strlen(all.v[i]) - 2);
        size_t before = files_with;
        round_trip(root, stem, tot, &files_with);
        if (!first && files_with > before) first = util_xstrdup(stem);
        free(stem);
    }
    printf("shot_props: %zu shot files, %zu with at least one literal; %zu literal lines, %zu other numbers, %zu tables, "
           "%zu computed\n",
           all.n, files_with, tot[0], tot[1], tot[2], tot[3]);
    CHECK(tot[0] > 0);
    CHECK(first != NULL);
    if (first) refusals(root, first);
    free(first);
    forms(root);
    strlist_free(&all);
    free(src);
    free(dst_src);
    free(root);
}
