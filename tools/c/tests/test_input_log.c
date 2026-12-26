/* Tests of input_log and gen_stamp: the log of what a build reads, and the stamps written from it.
 *
 * The cold/warm cases are the point of the module. A page built in a process that has built another page reads fewer
 * files, because the caches of parsed sources answer from memory; the log must still list every file the page depends
 * on, so the set of one page built cold (every cache cleared) must equal the set of the same page built after Ryu's. */
#include <stdio.h>
#include <string.h>

#include "c_data.h"
#include "calc_core.h"
#include "char_props.h"
#include "code_timing_priv.h"
#include "frame_data.h"
#include "gen_build.h"
#include "gen_build_timing.h"
#include "gen_stamp.h"
#include "input_log.h"
#include "pages_shared.h"
#include "repo_values.h"
#include "proc.h"
#include "test.h"
#include "util.h"

#include <windows.h> /* last: it defines hyper and other names the project headers use */

void suite_input_log(void);

static char *tmp_path(const char *name)
{
    char *dir = util_path_join(test_tmp(), "input_log");
    char *p;
    util_mkdirs(dir);
    p = util_path_join(dir, name);
    free(dir);
    return p;
}

static void write_file(const char *path, const char *text)
{
    CHECK(util_write_bytes(path, text, strlen(text)));
}

/* Gives the file a last write time of "seconds" after its current one, so that a rewrite is seen as one even when the
 * clock has not moved. */
static void bump_time(const char *path, int seconds)
{
    HANDLE h = CreateFileA(path, GENERIC_READ | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    FILETIME ft;
    ULARGE_INTEGER u;
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h == INVALID_HANDLE_VALUE) return;
    GetFileTime(h, NULL, NULL, &ft);
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart += (unsigned long long)seconds * 10000000ULL;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SetFileTime(h, NULL, NULL, &ft);
    CloseHandle(h);
}

static InputLog *log_of_files(const char *const *paths, size_t n)
{
    InputLog *log = input_log_new();
    input_log_push(log);
    for (size_t i = 0; i < n; i++) input_log_note_file(paths[i]);
    input_log_pop();
    return log;
}

static void test_normalised_dedup(void)
{
    char *a = tmp_path("dedup.txt");
    char *back = util_xstrdup(a), *upper_drive = util_xstrdup(a), *dotted;
    StrBuf sb;
    InputLog *log = input_log_new();
    for (char *p = back; *p; p++)
        if (*p == '/') *p = '\\';
    if (upper_drive[1] == ':') upper_drive[0] = (char)(upper_drive[0] & ~0x20);
    sb_init(&sb);
    sb_printf(&sb, "%s/input_log/../input_log/dedup.txt", test_tmp());
    dotted = sb_take(&sb);
    write_file(a, "x");
    input_log_push(log);
    input_log_note_file(a);
    input_log_note_file(back);
    input_log_note_file(upper_drive);
    input_log_note_file(dotted);
    input_log_pop();
    CHECK_INT_EQ(input_log_file_count(log), 1);
    if (input_log_file_count(log) == 1) {
        const char *p = input_log_file_at(log, 0);
        CHECK(strchr(p, '\\') == NULL);
        CHECK(p[1] == ':' ? (p[0] >= 'a' && p[0] <= 'z') : 1);
        CHECK(strstr(p, "..") == NULL);
    }
    {
        InputLog *two = input_log_new();
        input_log_push(two);
        input_log_note_file("zz_after.txt");
        input_log_note_file("aa_before.txt");
        input_log_pop();
        CHECK_INT_EQ(input_log_file_count(two), 2);
        CHECK(strcmp(input_log_file_at(two, 0), input_log_file_at(two, 1)) < 0); /* sorted */
        input_log_free(two);
    }
    input_log_free(log);
    free(dotted);
    free(upper_drive);
    free(back);
    free(a);
}

static void test_stack_and_inactive(void)
{
    InputLog *outer = input_log_new(), *inner = input_log_new();
    CHECK(!input_log_active());
    input_log_note_file("nothing_listens.txt"); /* no log: a no-op */
    input_log_push(outer);
    input_log_note_file("one.txt");
    input_log_push(inner);
    CHECK(input_log_active());
    input_log_note_file("two.txt");
    input_log_pop();
    input_log_note_file("three.txt");
    input_log_pop();
    CHECK(!input_log_active());
    CHECK_INT_EQ(input_log_file_count(outer), 3);
    CHECK_INT_EQ(input_log_file_count(inner), 1);
    {
        InputLog *into = input_log_new();
        input_log_merge(into, inner);
        input_log_merge(into, outer);
        CHECK_INT_EQ(input_log_file_count(into), 3);
        input_log_free(into);
    }
    input_log_free(outer);
    input_log_free(inner);
}

static void test_util_hooks(void)
{
    char *dir = tmp_path("hooks"), *f = util_path_join(dir, "a.c"), *missing = util_path_join(dir, "nope.c");
    InputLog *log = input_log_new();
    size_t n;
    char *t;
    util_mkdirs(dir);
    write_file(f, "int a;\n");
    input_log_push(log);
    t = util_read_text(f);
    free(t);
    CHECK(util_read_bytes(missing, &n) == NULL);
    {
        StrList names = util_list_dir(dir, "*.c");
        CHECK_INT_EQ(names.n, 1);
        strlist_free(&names);
    }
    input_log_pop();
    CHECK_INT_EQ(input_log_file_count(log), 2); /* the read file and the missing one */
    CHECK_INT_EQ(input_log_dir_count(log), 1);
    input_log_free(log);
    free(missing);
    free(f);
    free(dir);
}

static void test_stamp_files(void)
{
    char *a = tmp_path("stamp_a.txt"), *b = tmp_path("stamp_b.txt"), *stamp = tmp_path("two_files.stamp");
    const char *paths[2];
    InputLog *log, *back;
    write_file(a, "aaaa");
    write_file(b, "bbbb");
    paths[0] = a;
    paths[1] = b;
    log = log_of_files(paths, 2);
    CHECK(gen_stamp_write(stamp, log));
    CHECK(gen_stamp_current(stamp));
    back = input_log_new();
    CHECK(gen_stamp_read(stamp, back));
    CHECK_INT_EQ(input_log_file_count(back), 2);
    input_log_free(back);

    write_file(b, "cccc"); /* same size, new content */
    bump_time(b, 5);
    CHECK(!gen_stamp_current(stamp));
    input_log_free(log); /* a stamp keeps the state the log saw, so a build of the new state takes a new log */
    log = log_of_files(paths, 2);
    CHECK(gen_stamp_write(stamp, log));
    CHECK(gen_stamp_current(stamp));

    remove(b);
    CHECK(!gen_stamp_current(stamp));
    input_log_free(log);
    log = log_of_files(paths, 2);
    CHECK(gen_stamp_write(stamp, log)); /* a missing file is a state too */
    CHECK(gen_stamp_current(stamp));
    write_file(b, "dddd"); /* and its appearing is a change */
    CHECK(!gen_stamp_current(stamp));

    remove(stamp);
    CHECK(!gen_stamp_current(stamp)); /* no stamp */
    input_log_free(log);
    free(stamp);
    free(b);
    free(a);
}

/* A stamp claims the state a file had when the build first noted it, not the state at the end of the run: a file edited
 * between (a new size, or the same size with a new time) makes the stamp not current, also through merge and capture/replay. */
static void test_stamp_first_state(void)
{
    char *a = tmp_path("first_a.txt"), *b = tmp_path("first_b.txt"), *stamp = tmp_path("first.stamp");
    char *out = tmp_path("first_out.txt");
    const char *paths[1];
    InputLog *log;
    write_file(a, "aaaa");
    write_file(b, "bbbb");
    paths[0] = a;
    log = log_of_files(paths, 1);
    write_file(a, "aaaaaaaa"); /* edited after the note, before the stamp is written */
    CHECK(gen_stamp_write(stamp, log));
    CHECK(!gen_stamp_current(stamp));
    input_log_free(log);

    write_file(a, "aaaa");
    log = log_of_files(paths, 1);
    write_file(a, "aaab"); /* the same size: the time tells */
    bump_time(a, 5);
    CHECK(gen_stamp_write(stamp, log));
    CHECK(!gen_stamp_current(stamp));
    input_log_free(log);

    /* through a merge and through a capture that is replayed: the state of the first note travels */
    {
        InputLog *outer = input_log_new(), *capture, *again = input_log_new();
        StrMap table;
        smap_init(&table);
        write_file(a, "aaaa");
        input_log_push(outer);
        capture = input_log_capture_begin();
        input_log_note_file(a);
        input_log_capture_end(&table, "k", capture);
        input_log_pop();
        write_file(a, "aaaaaaaa");
        input_log_push(again);
        input_log_capture_replay(&table, "k"); /* the hit comes after the edit, with the state of the fill */
        input_log_pop();
        CHECK(gen_stamp_write(stamp, again));
        CHECK(!gen_stamp_current(stamp));
        {
            InputLog *into = input_log_new();
            input_log_merge(into, outer);
            CHECK(gen_stamp_write(stamp, into));
            CHECK(!gen_stamp_current(stamp));
            input_log_free(into);
        }
        input_log_capture_table_free(&table);
        input_log_free(again);
        input_log_free(outer);
    }

    /* an output noted after its write takes the state after it, even when a read of it was noted before */
    write_file(out, "one");
    log = input_log_new();
    input_log_push(log);
    input_log_note_file(out);
    write_file(out, "two and more");
    input_log_note_written(out);
    input_log_pop();
    CHECK(gen_stamp_write(stamp, log));
    CHECK(gen_stamp_current(stamp));
    write_file(out, "changed after");
    CHECK(!gen_stamp_current(stamp));
    input_log_free(log);

    /* the state read back from a stamp is the state written */
    write_file(b, "bbbb");
    paths[0] = b;
    log = log_of_files(paths, 1);
    CHECK(gen_stamp_write(stamp, log));
    {
        InputLog *back = input_log_new();
        long long s1, s2;
        unsigned long long t1, t2;
        char *norm = input_log_normalize(b);
        CHECK(gen_stamp_read(stamp, back));
        CHECK(input_log_file_recorded(log, norm, &s1, &t1));
        CHECK(input_log_file_recorded(back, norm, &s2, &t2));
        CHECK(s1 == s2 && t1 == t2 && s1 == 4);
        free(norm);
        input_log_free(back);
    }
    input_log_free(log);
    free(out);
    free(stamp);
    free(b);
    free(a);
}

/* A cache of a file that is filled, then hit after the file was edited: the hit notes the state of the first read of the file (the
 * fill), so the stamp of the build that used the cached data is not current. (frame_data_assist_offsets keeps src/chrdef.c's table for the life
 * of the process, per repository root.) */
static void test_stamp_cache_hit(void)
{
    char *root = tmp_path("cache_hit_repo"), *src_dir = util_path_join(root, "src"), *chrdef = util_path_join(src_dir, "chrdef.c");
    char *stamp = tmp_path("cache_hit.stamp");
    InputLog *fill = input_log_new(), *hit = input_log_new(), *later = input_log_new();
    const IntVec *ofs;
    util_mkdirs(src_dir);
    write_file(chrdef, "int change_in_ofs_tbl[2][3] = { 1, 2, 3, 4, 5, 6 };\n");
    input_log_push(fill);
    ofs = frame_data_assist_offsets(root); /* fills the cache: reads the file */
    CHECK_INT_EQ(ofs->n, 6);
    input_log_pop();
    CHECK(gen_stamp_write(stamp, fill));
    CHECK(gen_stamp_current(stamp));

    write_file(chrdef, "int change_in_ofs_tbl[2][3] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };\n"); /* edited after the fill (a new size) */
    input_log_push(hit);
    ofs = frame_data_assist_offsets(root); /* a hit: still the six numbers */
    CHECK_INT_EQ(ofs->n, 6);
    input_log_pop();
    CHECK_INT_EQ(input_log_file_count(hit), 1);
    CHECK(gen_stamp_write(stamp, hit));
    CHECK(!gen_stamp_current(stamp)); /* the page built from the cached text is stale */

    /* the first read wins: a fresh read after the edit stamps the old state too, and so does a hit after that read, which
     * must not take the new state for the cached text */
    {
        InputLog *scratch = input_log_new();
        char *text;
        input_log_push(scratch);
        text = util_read_text(chrdef);
        input_log_pop();
        free(text);
        CHECK(gen_stamp_write(stamp, scratch));
        CHECK(!gen_stamp_current(stamp));
        input_log_free(scratch);
    }
    input_log_push(later);
    (void)frame_data_assist_offsets(root);
    input_log_pop();
    CHECK(gen_stamp_write(stamp, later));
    CHECK(!gen_stamp_current(stamp));

    /* a cache filled with no log pushed has its state too */
    {
        char *root2 = tmp_path("cache_hit_repo2"), *src2 = util_path_join(root2, "src"), *chrdef2 = util_path_join(src2, "chrdef.c");
        InputLog *log2 = input_log_new();
        util_mkdirs(src2);
        write_file(chrdef2, "int change_in_ofs_tbl[1][3] = { 1, 2, 3 };\n");
        CHECK_INT_EQ(frame_data_assist_offsets(root2)->n, 3); /* no log pushed */
        write_file(chrdef2, "int change_in_ofs_tbl[1][3] = { 1, 2, 3, 4 };\n");
        input_log_push(log2);
        CHECK_INT_EQ(frame_data_assist_offsets(root2)->n, 3);
        input_log_pop();
        CHECK(gen_stamp_write(stamp, log2));
        CHECK(!gen_stamp_current(stamp));
        input_log_free(log2);
        free(chrdef2);
        free(src2);
        free(root2);
    }

    /* after input_log_reset_states a read takes the state the file has then */
    input_log_reset_states();
    {
        InputLog *scratch = input_log_new();
        char *text;
        input_log_push(scratch);
        text = util_read_text(chrdef);
        input_log_pop();
        free(text);
        CHECK(gen_stamp_write(stamp, scratch));
        CHECK(gen_stamp_current(stamp));
        input_log_free(scratch);
    }
    input_log_free(later);
    input_log_free(hit);
    input_log_free(fill);
    free(stamp);
    free(chrdef);
    free(src_dir);
    free(root);
}

static void test_stamp_dir(void)
{
    char *dir = tmp_path("stamp_dir"), *one = util_path_join(dir, "one.c"), *two = util_path_join(dir, "new.c");
    char *stamp = tmp_path("dir.stamp");
    InputLog *log = input_log_new();
    StrList names;
    util_mkdirs(dir);
    remove(two);
    write_file(one, "1");
    input_log_push(log);
    names = util_list_dir(dir, "*.c");
    strlist_free(&names);
    input_log_pop();
    CHECK_INT_EQ(input_log_dir_count(log), 1);
    CHECK(gen_stamp_write(stamp, log));
    CHECK(gen_stamp_current(stamp));
    write_file(two, "2");
    CHECK(!gen_stamp_current(stamp));
    remove(two);
    CHECK(gen_stamp_current(stamp));
    {
        char *other = util_path_join(dir, "readme.txt"); /* a file of another pattern does not matter */
        write_file(other, "x");
        CHECK(gen_stamp_current(stamp));
        remove(other);
        free(other);
    }
    {
        InputLog *back = input_log_new();
        CHECK(gen_stamp_read(stamp, back));
        CHECK_INT_EQ(input_log_dir_count(back), 1);
        input_log_free(back);
    }
    input_log_free(log);
    free(stamp);
    free(two);
    free(one);
    free(dir);
}



/* A stamp is whole only with its closing line: an empty, a cut-off and a malformed stamp are never current, and a stamp is
 * written through a temporary file, so none is left beside it. */
static void test_stamp_whole(void)
{
    char *a = tmp_path("whole_a.txt"), *stamp = tmp_path("whole.stamp"), *tmp = tmp_path("whole.stamp.tmp");
    const char *paths[1];
    InputLog *log;
    char *text, *cut;
    size_t n;
    write_file(a, "aaaa");
    paths[0] = a;
    log = log_of_files(paths, 1);
    CHECK(gen_stamp_write(stamp, log));
    CHECK(gen_stamp_current(stamp));
    text = util_read_text(stamp);
    CHECK(text != NULL);
    if (!text) text = util_xstrdup("");
    n = strlen(text);
    CHECK(n > 4 && strstr(text, "\nE\t1\n") != NULL); /* the closing line names the one entry line */
    CHECK(text[n - 1] == '\n');
    CHECK(gen_stamp_text_current(text));

    write_file(stamp, ""); /* what a run killed before writing its first byte left */
    CHECK(!gen_stamp_current(stamp));
    write_file(stamp, "E\t0\n"); /* closed, but it says nothing about any input */
    CHECK(!gen_stamp_current(stamp));
    {
        InputLog *empty = input_log_new();
        CHECK(gen_stamp_write(stamp, empty)); /* a log with no entry gives a stamp that is never current */
        CHECK(!gen_stamp_current(stamp));
        input_log_free(empty);
    }
    cut = util_xstrndup(text, n - 4); /* the closing line gone */
    CHECK(!gen_stamp_text_current(cut));
    free(cut);
    cut = util_xstrndup(text, n / 2); /* cut in the middle of the entry line */
    CHECK(!gen_stamp_text_current(cut));
    free(cut);
    {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s%s", text, "F\tmore.txt\t1\t2\n"); /* a line after the closing one */
        CHECK(!gen_stamp_text_current(sb.s));
        sb_free(&sb);
        sb_init(&sb);
        sb_printf(&sb, "F\t%s\n%s", "only_a_name", "E\t1\n"); /* an entry line with too few fields */
        CHECK(!gen_stamp_text_current(sb.s));
        sb_free(&sb);
        sb_init(&sb);
        sb_printf(&sb, "X\tkind\tof\tline\nE\t1\n"); /* a kind nobody knows */
        CHECK(!gen_stamp_text_current(sb.s));
        sb_free(&sb);
        sb_init(&sb);
        sb_printf(&sb, "%.*sE\t2\n", (int)(n - 4), text); /* a count that does not match the lines */
        CHECK(!gen_stamp_text_current(sb.s));
        sb_free(&sb);
    }
    {
        InputLog *back = input_log_new();
        CHECK(gen_stamp_read(stamp, back)); /* the empty-log stamp is well formed: it reads, with no entry */
        CHECK_INT_EQ(input_log_file_count(back), 0);
        input_log_free(back);
    }
    CHECK(gen_stamp_write(stamp, log)); /* a good write replaces whatever was there, and leaves no temporary file */
    CHECK(gen_stamp_current(stamp));
    CHECK(!util_file_exists(tmp));
    {
        char *dir = util_path_join(test_tmp(), "input_log");
        StrList left = util_list_dir(dir, "whole.stamp.tmp*");
        free(dir);
        CHECK_INT_EQ(left.n, 0);
        strlist_free(&left);
    }
    input_log_free(log);
    free(text);
    free(tmp);
    free(stamp);
    free(a);
}

/* ---- cold versus warm ---- */

static void clear_everything(void)
{
    pages_shared_clear_caches();
    char_props_clear_cache();
}

/* The work gen_movelists does before its loop and, with want_page, for one page of it, on the tree at root. */
static bool prelude_and_page(const char *root, int64_t cid, bool want_page)
{
    FdI64Map ref_damage = {0};
    BounceVec bounce = {0};
    GenBuildOptions options = {root, NULL, &ref_damage, &bounce};
    FdPlDatCharData ref;
    char *error = NULL;
    bool ok = true;
    calc_root_set(root);
    gen_build_set_src_root(root);
    if (frame_data_load_char_binary(root, 0, NULL, &ref, &error) != FD_OK) {
        free(error);
        return false;
    }
    frame_data_damage_durations(&ref, &ref_damage);
    frame_data_free(&ref);
    c_data_parse_bounce_rules(root, &bounce);
    if (want_page) {
        GenCharPage page;
        ok = gen_build_page(&options, cid, NULL, NULL, NULL, &page, &error);
        if (ok) gen_page_free(&page);
        free(error);
    }
    c_data_bounce_rules_free(&bounce);
    frame_data_map_free(&ref_damage);
    return ok;
}

/* How many entries of a are not in b (of any kind); the first ones are printed. */
static size_t missing_from(const InputLog *a, const InputLog *b, const char *what)
{
    size_t miss = 0;
    for (size_t i = 0; i < input_log_file_count(a); i++) {
        const char *p = input_log_file_at(a, i);
        bool found = false;
        for (size_t j = 0; j < input_log_file_count(b); j++)
            if (!strcmp(p, input_log_file_at(b, j))) found = true;
        if (!found) {
            if (miss < 12) printf("  %s: %s\n", what, p);
            miss++;
        }
    }
    for (size_t i = 0; i < input_log_dir_count(a); i++) {
        const char *d, *pat, *h;
        bool found = false;
        input_log_dir_at(a, i, &d, &pat, &h);
        for (size_t j = 0; j < input_log_dir_count(b); j++) {
            const char *d2, *pat2, *h2;
            input_log_dir_at(b, j, &d2, &pat2, &h2);
            if (!strcmp(d, d2) && !strcmp(pat, pat2) && !strcmp(h, h2)) found = true;
        }
        if (!found) {
            if (miss < 12) printf("  %s dir: %s/%s\n", what, d, pat);
            miss++;
        }
    }
    for (size_t i = 0; i < input_log_tag_count(a); i++) {
        const char *d, *pat, *tag, *h;
        bool found = false;
        input_log_tag_at(a, i, &d, &pat, &tag, &h);
        for (size_t j = 0; j < input_log_tag_count(b); j++) {
            const char *d2, *pat2, *tag2, *h2;
            input_log_tag_at(b, j, &d2, &pat2, &tag2, &h2);
            if (!strcmp(d, d2) && !strcmp(pat, pat2) && !strcmp(tag, tag2) && !strcmp(h, h2)) found = true;
        }
        if (!found) {
            if (miss < 12) printf("  %s tag: %s/%s %s\n", what, d, pat, tag);
            miss++;
        }
    }
    for (size_t i = 0; i < input_log_value_count(a); i++) {
        const char *dom, *key, *val;
        bool found = false;
        input_log_value_at(a, i, &dom, &key, &val);
        for (size_t j = 0; j < input_log_value_count(b); j++) {
            const char *dom2, *key2, *val2;
            input_log_value_at(b, j, &dom2, &key2, &val2);
            if (!strcmp(dom, dom2) && !strcmp(key, key2) && !strcmp(val, val2)) found = true;
        }
        if (!found) {
            if (miss < 12) printf("  %s value: %s %s = %s\n", what, dom, key, val);
            miss++;
        }
    }
    return miss;
}

/* The cold run is made by a child process of this runner: the caches that live for the whole process (those of the
 * routine run) cannot be cleared, so only a process of its own starts with every one of them empty. The child is
 * `tools_c_tests input_log` with MVC2_INPUT_LOG_COLD set to "<id>|<stamp path>" or "<id>|<stamp path>|<root>"; it builds
 * the page of the id on the tree at root (the repo root when none) with a log pushed and writes the log as a stamp. */
#define COLD_ENV "MVC2_INPUT_LOG_COLD"

static bool run_cold_child(const char *root, int64_t cid, const char *stamp)
{
    char exe[MAX_PATH], spec[3 * MAX_PATH];
    const char *argv[2];
    ProcOptions opt = {0};
    ProcResult res;
    char *err = NULL;
    bool ran;
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
    if (n == 0 || n >= sizeof exe) return false;
    snprintf(spec, sizeof spec, "%lld|%s|%s", (long long)cid, stamp, root);
    _putenv_s(COLD_ENV, spec);
    argv[0] = exe;
    argv[1] = "input_log";
    opt.timeout_ms = 300000;
    ran = proc_run(argv, 2, &opt, &res, &err, NULL);
    _putenv_s(COLD_ENV, "");
    if (!ran) {
        printf("input_log: cannot start the cold child: %s\n", err ? err : "");
        free(err);
        return false;
    }
    if (res.code != 0) printf("input_log: the cold child failed (%d):\n%s%s\n", res.code, res.out, res.err);
    ran = res.code == 0;
    proc_result_free(&res);
    return ran;
}

static void cold_child_main(const char *spec)
{
    char *bar = strchr(spec, '|'), *bar2 = bar ? strchr(bar + 1, '|') : NULL;
    char *stamp, *root;
    InputLog *log = input_log_new();
    bool ok;
    if (!bar) {
        CHECK(false);
        input_log_free(log);
        return;
    }
    stamp = bar2 ? util_xstrndup(bar + 1, (size_t)(bar2 - bar - 1)) : util_xstrdup(bar + 1);
    root = util_xstrdup(bar2 ? bar2 + 1 : test_root());
    input_log_push(log);
    ok = prelude_and_page(root, strtoll(spec, NULL, 10), true);
    input_log_pop();
    CHECK(ok);
    CHECK(gen_stamp_write(stamp, log));
    input_log_free(log);
    free(stamp);
    free(root);
}

static void cold_versus_warm(int64_t cid)
{
    InputLog *cold = input_log_new(), *warm = input_log_new(), *ryu = input_log_new();
    char name[32], *stamp;
    bool ok;
    snprintf(name, sizeof name, "cold_%02llx.stamp", (unsigned long long)cid);
    stamp = tmp_path(name);
    remove(stamp);
    CHECK(run_cold_child(test_root(), cid, stamp));
    CHECK(gen_stamp_read(stamp, cold));

    clear_everything();
    input_log_push(ryu);
    CHECK(prelude_and_page(test_root(), 0, true)); /* Ryu's page first: fills the caches */
    input_log_pop();
    input_log_push(warm);
    ok = prelude_and_page(test_root(), cid, true);
    input_log_pop();
    CHECK(ok);
    printf("input_log: char %02llx cold F%zu D%zu T%zu V%zu, warm F%zu D%zu T%zu V%zu\n", (unsigned long long)cid,
           input_log_file_count(cold), input_log_dir_count(cold), input_log_tag_count(cold), input_log_value_count(cold),
           input_log_file_count(warm), input_log_dir_count(warm), input_log_tag_count(warm), input_log_value_count(warm));
    /* The files Ryu's page also read are the ones a cache could hide from the warm run: there must be many. */
    {
        size_t both = 0;
        for (size_t i = 0; i < input_log_file_count(cold); i++) {
            for (size_t j = 0; j < input_log_file_count(ryu); j++)
                if (!strcmp(input_log_file_at(cold, i), input_log_file_at(ryu, j))) both++;
        }
        printf("input_log: char %02llx shares %zu files with Ryu's page\n", (unsigned long long)cid, both);
        CHECK(both > 8);
    }
    CHECK(input_log_file_count(cold) > 15);
    CHECK(input_log_value_count(cold) > 0);
    CHECK(input_log_tag_count(cold) > 0);
    CHECK_INT_EQ(missing_from(cold, warm, "cold only"), 0);
    CHECK_INT_EQ(missing_from(warm, cold, "warm only"), 0);
    input_log_free(cold);
    input_log_free(warm);
    input_log_free(ryu);
    clear_everything();
    free(stamp);
}

/* ---- what a stamp depends on, by edits of a copy of the inputs ---- */

static bool get_mtime(const char *path, FILETIME *ft)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok;
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = GetFileTime(h, NULL, NULL, ft) != 0;
    CloseHandle(h);
    return ok;
}

static void set_mtime(const char *path, const FILETIME *ft)
{
    HANDLE h = CreateFileA(path, GENERIC_READ | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h == INVALID_HANDLE_VALUE) return;
    SetFileTime(h, NULL, NULL, ft);
    CloseHandle(h);
}

static void make_parent(const char *path)
{
    char *dir = util_xstrdup(path), *cut = strrchr(dir, '/');
    char *back = strrchr(dir, '\\');
    if (back && (!cut || back > cut)) cut = back;
    if (cut) {
        *cut = 0;
        util_mkdirs(dir);
    }
    free(dir);
}

static void copy_one(const char *from_root, const char *to_root, const char *rel)
{
    char *a = util_path_join(from_root, rel), *b = util_path_join(to_root, rel);
    make_parent(b);
    CHECK(CopyFileA(a, b, FALSE) != 0);
    free(a);
    free(b);
}

static void copy_glob(const char *from_root, const char *to_root, const char *dir, const char *pattern)
{
    char *from = util_path_join(from_root, dir);
    StrList names = util_list_dir(from, pattern);
    for (size_t i = 0; i < names.n; i++) {
        char *rel = util_path_join(dir, names.v[i]);
        copy_one(from_root, to_root, rel);
        free(rel);
    }
    strlist_free(&names);
    free(from);
}

/* The inputs the builds of Ryu and Strider read: the sources the repo index scans, the two data files, the overrides. */
static void copy_inputs(const char *to_root)
{
    copy_glob(test_root(), to_root, "src", "*.c");
    copy_glob(test_root(), to_root, "src/dc", "*.c");
    copy_glob(test_root(), to_root, "src/rules", "*.h"); /* the rows of the rule tables, included in the engine files */
    copy_glob(test_root(), to_root, "include", "*.h");
    copy_one(test_root(), to_root, "ports/build-dist/disc/PL00_DAT.BIN");
    copy_one(test_root(), to_root, "ports/build-dist/disc/PL05_DAT.BIN");
    copy_one(test_root(), to_root, "tools/move_editor/move_overrides/char_00.json");
    copy_one(test_root(), to_root, "tools/move_editor/move_overrides/char_05.json");
}

/* One edit of a file of the copy: the first from becomes to; undo puts the old text and the old time back. */
typedef struct {
    char *path, *old_text;
    FILETIME old_time;
} FileEdit;

static FileEdit edit_file(const char *root, const char *rel, const char *from, const char *to)
{
    FileEdit e = {0};
    char *at, *text;
    StrBuf sb;
    e.path = util_path_join(root, rel);
    e.old_text = util_read_text(e.path);
    CHECK(e.old_text != NULL);
    CHECK(get_mtime(e.path, &e.old_time));
    if (!e.old_text) return e;
    at = strstr(e.old_text, from);
    CHECK(at != NULL);
    if (!at) return e;
    sb_init(&sb);
    sb_printf(&sb, "%.*s%s%s", (int)(at - e.old_text), e.old_text, to, at + strlen(from));
    text = sb_take(&sb);
    write_file(e.path, text);
    bump_time(e.path, 2); /* a rewrite is a change even when the clock has not moved */
    free(text);
    return e;
}

static void undo_edit(FileEdit *e)
{
    if (e->old_text) {
        write_file(e->path, e->old_text);
        set_mtime(e->path, &e->old_time);
    }
    free(e->old_text);
    free(e->path);
    memset(e, 0, sizeof *e);
}

static bool ends_with_icase(const char *s, const char *tail)
{
    size_t n = strlen(s), t = strlen(tail);
    return n >= t && !_stricmp(s + n - t, tail);
}

static bool log_has_file(const InputLog *log, const char *tail)
{
    for (size_t i = 0; i < input_log_file_count(log); i++)
        if (ends_with_icase(input_log_file_at(log, i), tail)) return true;
    return false;
}

static bool log_has_value(const InputLog *log, const char *name)
{
    for (size_t i = 0; i < input_log_value_count(log); i++) {
        const char *dom, *key, *val;
        input_log_value_at(log, i, &dom, &key, &val);
        if (ends_with_icase(key, name) && key[strlen(key) - strlen(name) - 1] == '|') return true;
    }
    return false;
}

/* Every file of the log is under root and exists in the copy: the build read the copy and the copy was complete. */
static void check_log_inside(const InputLog *log, const char *root)
{
    char *norm = input_log_normalize(root);
    size_t n = strlen(norm), outside = 0, missing = 0;
    for (size_t i = 0; i < input_log_file_count(log); i++) {
        const char *p = input_log_file_at(log, i);
        long long size;
        unsigned long long time;
        if (_strnicmp(p, norm, n)) outside++;
        input_log_file_state(p, &size, &time);
        if (size == -1) missing++;
    }
    CHECK_INT_EQ(outside, 0);
    CHECK_INT_EQ(missing, 0);
    free(norm);
}

static void check_currents(const char *s00, const char *s05, bool want00, bool want05, const char *what)
{
    bool c00 = gen_stamp_current(s00), c05 = gen_stamp_current(s05);
    if (c00 != want00 || c05 != want05)
        printf("input_log: %s: Ryu current %d (want %d), Strider current %d (want %d)\n", what, c00, want00, c05, want05);
    CHECK(c00 == want00);
    CHECK(c05 == want05);
}

static void test_dependencies(void)
{
    char *root = tmp_path("copy"), *s00 = tmp_path("copy_00.stamp"), *s05 = tmp_path("copy_05.stamp");
    char *tagged = util_path_join(root, "src/zz_tag_test.c");
    InputLog *ryu = input_log_new(), *strider = input_log_new();
    remove(tagged);
    copy_inputs(root);
    remove(s00);
    remove(s05);
    CHECK(run_cold_child(root, 0x00, s00));
    CHECK(run_cold_child(root, 0x05, s05));
    CHECK(gen_stamp_read(s00, ryu));
    CHECK(gen_stamp_read(s05, strider));
    check_log_inside(ryu, root);
    check_log_inside(strider, root);
    printf("input_log: copy: Ryu F%zu D%zu T%zu V%zu, Strider F%zu D%zu T%zu V%zu\n", input_log_file_count(ryu),
           input_log_dir_count(ryu), input_log_tag_count(ryu), input_log_value_count(ryu), input_log_file_count(strider),
           input_log_dir_count(strider), input_log_tag_count(strider), input_log_value_count(strider));

    /* Ryu's page does not read the files of Strider; Strider's reads its own. */
    CHECK(!log_has_file(ryu, "/src/s_pl05.c"));
    CHECK(!log_has_file(ryu, "/include/pl05_def.h"));
    CHECK(log_has_file(ryu, "/src/s_pl00.c"));
    CHECK(log_has_file(strider, "/src/s_pl05.c"));
    CHECK(log_has_file(strider, "/include/pl05_def.h"));
    CHECK(!log_has_file(strider, "/src/s_pl00.c"));
    CHECK(log_has_value(ryu, "pl_jump_move") && log_has_value(strider, "pl_jump_move"));
    CHECK(!log_has_value(ryu, "pl_smoke_set2") && log_has_value(strider, "pl_smoke_set2"));
    check_currents(s00, s05, true, true, "untouched copy");

    { /* a value of Strider's own file, out of the reach of every name the logs hold: only Strider's stamp changes */
        FileEdit e = edit_file(root, "src/s_pl05.c", "pl_w->timer1 = 8 ;", "pl_w->timer1 = 9 ;");
        check_currents(s00, s05, true, false, "a value of s_pl05.c");
        undo_edit(&e);
        check_currents(s00, s05, true, true, "s_pl05.c restored");
    }
    { /* a value of a shared function the logs hold a name of: the answers of the index do not change, so no stamp does */
        FileEdit e = edit_file(root, "src/pl_sub.c", "pl_w->jump_move_flag = 1 ;", "pl_w->jump_move_flag = 2 ;");
        check_currents(s00, s05, true, true, "a value of pl_jump_move");
        undo_edit(&e);
        check_currents(s00, s05, true, true, "pl_jump_move restored");
    }
    { /* what a name reaches changes: every stamp that holds that name changes (only Strider's holds pl_smoke_set2) */
        FileEdit e = edit_file(root, "src/pl_sub.c", "if( Sys->game_timer0 % no ) return ;",
                           "if( Sys->game_timer0 % no ) return ;\n\tpl_stand_ret( pl_w ) ;");
        check_currents(s00, s05, true, false, "pl_smoke_set2 reaches more");
        undo_edit(&e);
        check_currents(s00, s05, true, true, "pl_smoke_set2 restored");
    }
    { /* the same for a name both stamps hold */
        FileEdit e = edit_file(root, "src/pl_sub.c", "pl_w->jump_move_flag = 1 ;",
                           "pl_w->jump_move_flag = 1 ;\n\tpl_stand_ret( pl_w ) ;");
        check_currents(s00, s05, false, false, "pl_jump_move reaches more");
        undo_edit(&e);
        check_currents(s00, s05, true, true, "pl_jump_move restored");
    }
    { /* a new file with the tag of one character changes the tag entry of that character only */
        write_file(tagged, "/* PL05_L: a table of Strider */\n");
        check_currents(s00, s05, true, false, "a new file with PL05_L");
        write_file(tagged, "/* PL00_L: a table of Ryu */\n");
        check_currents(s00, s05, false, true, "a new file with PL00_L");
        write_file(tagged, "/* pl05_l in lower case counts as well */\n");
        check_currents(s00, s05, true, false, "a new file with pl05_l");
        write_file(tagged, "/* a file of nobody */\n");
        check_currents(s00, s05, true, true, "a new file with no tag");
        remove(tagged);
        check_currents(s00, s05, true, true, "the new file removed");
    }
    { /* the tag put into a file that is there already (pl_sub.c is in no log, its text is not read by either build) */
        FileEdit e = edit_file(root, "src/pl_sub.c", "pl_w->jump_move_flag = 1 ;", "pl_w->jump_move_flag = 1 ; /* PL05_L */");
        check_currents(s00, s05, true, false, "PL05_L written into pl_sub.c");
        undo_edit(&e);
        check_currents(s00, s05, true, true, "pl_sub.c restored");
    }
    input_log_free(ryu);
    input_log_free(strider);
    free(tagged);
    free(s05);
    free(s00);
    free(root);
}

/* A snapshot kept in memory (the editor's kept characters): it holds the states the log recorded, so a file edited after the
 * read makes it not current; input_log_forget_state lets a path that no cache holds take its new state at the next read;
 * input_log_pop_to leaves the stack at a depth. */
static void test_snapshot(void)
{
    char *a = tmp_path("snap_a.txt");
    const char *paths[1];
    InputLog *log;
    GenStamp *snap;
    write_file(a, "aaaa");
    paths[0] = a;
    log = log_of_files(paths, 1);
    snap = gen_stamp_snapshot(log);
    CHECK(snap != NULL);
    CHECK(gen_stamp_snapshot_current(snap));
    CHECK(!gen_stamp_snapshot_current(NULL));
    write_file(a, "aaaaaaaa"); /* the file changed after the read */
    CHECK(!gen_stamp_snapshot_current(snap));
    gen_stamp_snapshot_free(snap);
    input_log_free(log);

    /* the recorded state is the first read's, not the disk's at the snapshot: a read, an edit, a later note of the file */
    input_log_reset_states();
    write_file(a, "aaaa");
    log = input_log_new();
    input_log_push(log);
    input_log_note_read(a);
    write_file(a, "bbbbbb");
    input_log_note_file(a); /* a cache hit: it takes the state of the read */
    input_log_pop();
    snap = gen_stamp_snapshot(log);
    CHECK(snap != NULL);
    CHECK(!gen_stamp_snapshot_current(snap)); /* the content read was the 4-byte one */
    gen_stamp_snapshot_free(snap);
    input_log_free(log);

    /* forget the state of the path: the next read takes what the file has now */
    input_log_forget_state(a);
    log = input_log_new();
    input_log_push(log);
    input_log_note_read(a);
    input_log_note_file(a);
    input_log_pop();
    snap = gen_stamp_snapshot(log);
    CHECK(snap != NULL);
    CHECK(gen_stamp_snapshot_current(snap));
    gen_stamp_snapshot_free(snap);
    input_log_free(log);
    input_log_reset_states();
    gen_stamp_snapshot_free(NULL);

    /* the two parts: a changed file fails the file part and not the value part; the whole fails with the file part */
    write_file(a, "aaaa");
    input_log_reset_states();
    log = log_of_files(paths, 1);
    snap = gen_stamp_snapshot(log);
    CHECK(gen_stamp_snapshot_current_part(snap, GEN_STAMP_FILES));
    CHECK(gen_stamp_snapshot_current_part(snap, GEN_STAMP_VALUES));
    CHECK(gen_stamp_snapshot_current_part(snap, GEN_STAMP_ALL));
    write_file(a, "aaaaaaaa");
    CHECK(!gen_stamp_snapshot_current_part(snap, GEN_STAMP_FILES));
    CHECK(gen_stamp_snapshot_current_part(snap, GEN_STAMP_VALUES));
    CHECK(!gen_stamp_snapshot_current_part(snap, GEN_STAMP_ALL));
    gen_stamp_snapshot_free(snap);
    input_log_free(log);
    input_log_reset_states();

    /* pop_to: the logs a die left pushed go */
    {
        int depth = input_log_depth();
        InputLog *one = input_log_new(), *two = input_log_new();
        input_log_push(one);
        input_log_push(two);
        CHECK_INT_EQ(input_log_depth(), depth + 2);
        input_log_pop_to(depth);
        CHECK_INT_EQ(input_log_depth(), depth);
        input_log_pop_to(depth + 5); /* never pops more than it was asked: a depth above is left as it is */
        CHECK_INT_EQ(input_log_depth(), depth);
        input_log_free(one);
        input_log_free(two);
    }
    remove(a);
    free(a);
}

/* input_log_note_file_state: a hit of a cache that was filled at another state than the thread's first read. The log takes the state
 * the cache gave; a log told two different states of one file (this and a read, in either order, or two of this) holds a state
 * no file has, so its snapshot is never current. */
static void test_note_file_state(void)
{
    char *a = tmp_path("nfs_a.txt");
    char *norm;
    long long size;
    unsigned long long time;
    InputLog *log;
    GenStamp *snap;
    write_file(a, "aaaa");
    input_log_reset_states();
    input_log_file_state(a, &size, &time);
    norm = input_log_normalize(a);

    /* the state of the content, not the first state: the file was read at 4 bytes, the cache holds what it read at 9 */
    log = input_log_new();
    input_log_push(log);
    input_log_note_file_state(a, 9, 77);
    input_log_pop();
    {
        long long s;
        unsigned long long t;
        CHECK(input_log_file_recorded(log, norm, &s, &t));
        CHECK(s == 9 && t == 77);
    }
    input_log_free(log);

    /* the same state as the first read: nothing changes, and the snapshot is current */
    log = input_log_new();
    input_log_push(log);
    input_log_note_read(a);
    input_log_note_file_state(a, size, time);
    input_log_note_file(a);
    input_log_pop();
    snap = gen_stamp_snapshot(log);
    CHECK(snap != NULL && gen_stamp_snapshot_current(snap));
    gen_stamp_snapshot_free(snap);
    input_log_free(log);

    /* a read after the note, a note after a read: two states, so a state no file has */
    for (int order = 0; order < 2; order++) {
        long long s;
        unsigned long long t;
        log = input_log_new();
        input_log_push(log);
        if (order == 0) input_log_note_file_state(a, size + 5, time + 1);
        input_log_note_read(a);
        if (order == 1) input_log_note_file_state(a, size + 5, time + 1);
        input_log_pop();
        CHECK(input_log_file_recorded(log, norm, &s, &t));
        CHECK(s == -3 && t == 0);
        snap = gen_stamp_snapshot(log);
        CHECK(snap != NULL && !gen_stamp_snapshot_current(snap));
        CHECK(snap != NULL && !gen_stamp_snapshot_current_part(snap, GEN_STAMP_FILE_STATES));
        gen_stamp_snapshot_free(snap);
        input_log_free(log);
    }

    /* the hit of a never-cleared cache (input_log_note_file) after the fill state of another cache: the first-read state of the thread
     * is another state of the file, so the entry is mixed, not left with the fill state (which would be newer than that cache's text) */
    {
        long long s;
        unsigned long long t;
        input_log_note_read(a); /* the thread has read the file: its first state is the state on disk */
        log = input_log_new();
        input_log_push(log);
        input_log_note_file_state(a, size + 5, time + 1);
        input_log_note_file(a);
        input_log_pop();
        CHECK(input_log_file_recorded(log, norm, &s, &t));
        CHECK(s == -3 && t == 0);
        snap = gen_stamp_snapshot(log);
        CHECK(snap != NULL && !gen_stamp_snapshot_current(snap));
        gen_stamp_snapshot_free(snap);
        input_log_free(log);
    }

    /* the file put back to the state the cache text was read at is the one that matches; another state does not */
    log = input_log_new();
    input_log_push(log);
    input_log_note_file_state(a, size + 5, time + 1);
    input_log_pop();
    snap = gen_stamp_snapshot(log);
    CHECK(snap != NULL && !gen_stamp_snapshot_current(snap)); /* the file is as the first read: not as the content */
    gen_stamp_snapshot_free(snap);
    input_log_free(log);

    free(norm);
    remove(a);
    free(a);
}

/* The page-build index of a root and what its scan read: ct_repo_index_reads_current is true while every scanned file is as the
 * scan saw it and false after one changed (the check a kept character uses to take its V entries as current without computing
 * them: editor/char_keep.c); a new root makes a new index (a new generation) whose own scan is the one checked. */
static void test_page_index_reads(void)
{
    char *root = tmp_path("index_root"), *src, *a, *b, *other = tmp_path("index_root2");
    CtReach reach;
    util_mkdirs(root);
    src = util_path_join(root, "src");
    util_mkdirs(src);
    a = util_path_join(src, "a.c");
    b = util_path_join(src, "b.c");
    write_file(a, "void foo(void) { }\n");
    write_file(b, "void bar(void) { }\n");
    calc_root_set(root);
    unsigned long long gen0 = ct_repo_index_generation();
    (void)ct_repo_touches("foo", &reach); /* builds the index of this root */
    unsigned long long gen = ct_repo_index_generation();
    CHECK(gen > gen0);
    CHECK(ct_repo_index_reads_current());
    CHECK(ct_repo_index_reads_current()); /* the same answer, from the kept text */
    (void)ct_repo_touches("bar", &reach);
    CHECK_INT_EQ((int)ct_repo_index_generation(), (int)gen); /* the same root: the same index */
    write_file(b, "void bar(void) { int x; }\n"); /* a scanned file the page of "foo" never read */
    bump_time(b, 5);
    CHECK(!ct_repo_index_reads_current());
    write_file(b, "void bar(void) { }\n"); /* its size back; the time is still the later one */
    CHECK(!ct_repo_index_reads_current());
    util_mkdirs(other);
    {
        char *osrc = util_path_join(other, "src");
        char *oa = util_path_join(osrc, "a.c");
        util_mkdirs(osrc);
        write_file(oa, "void foo(void) { }\n");
        calc_root_set(other);
        (void)ct_repo_touches("foo", &reach);
        CHECK(ct_repo_index_generation() > gen); /* a new root: a new index */
        CHECK(ct_repo_index_reads_current());
        free(oa);
        free(osrc);
    }
    calc_root_set(test_root());
    free(other);
    free(b);
    free(a);
    free(src);
    free(root);
}


static int run_value_calls;

static bool run_value_fn(const char *key, char *out, size_t cap)
{
    (void)key;
    run_value_calls++;
    snprintf(out, cap, "v1");
    return true;
}

/* The stamps A and B hold the same file, the same folder listing and the same value, and C another file. In a check run each is looked
 * at once for all of them; outside a run, once per stamp. A change is seen by the next run, and nothing a run knew outlives it. */
static void test_check_run(void)
{
    char *dir = tmp_path("run_dir"), *x = util_path_join(dir, "x.c"), *y = util_path_join(dir, "y.c");
    char *extra = util_path_join(dir, "new.c");
    char *ta, *tb, *tc;
    InputLog *la = input_log_new(), *lb = input_log_new(), *lc = input_log_new();
    InputLog *logs[2];
    unsigned long c0, c1, c2;
    util_mkdirs(dir);
    remove(extra);
    write_file(x, "1");
    write_file(y, "2");
    input_log_value_register("test_run", run_value_fn);
    logs[0] = la;
    logs[1] = lb;
    for (int i = 0; i < 2; i++) {
        StrList names;
        input_log_push(logs[i]);
        input_log_note_file(x);
        names = util_list_dir(dir, "*.c");
        strlist_free(&names);
        input_log_pop();
        input_log_add_value(logs[i], "test_run", "k", "v1");
    }
    input_log_push(lc);
    input_log_note_file(y);
    input_log_pop();
    ta = gen_stamp_to_text(la);
    tb = gen_stamp_to_text(lb);
    tc = gen_stamp_to_text(lc);
    CHECK(ta && tb && tc);

    /* outside a run: every stamp stats its file and computes its value */
    run_value_calls = 0;
    c0 = input_log_stat_count();
    CHECK(gen_stamp_text_current(ta));
    c1 = input_log_stat_count();
    CHECK(gen_stamp_text_current(tb));
    c2 = input_log_stat_count();
    CHECK(c1 > c0 && c2 - c1 == c1 - c0);
    CHECK_INT_EQ(run_value_calls, 2);

    /* in a run: the second stamp that holds the file costs no stat, no listing and no value */
    run_value_calls = 0;
    CHECK_INT_EQ(input_log_check_run_serial(), 0);
    input_log_check_run_begin();
    CHECK(input_log_check_run_serial() != 0);
    c0 = input_log_stat_count();
    CHECK(gen_stamp_text_current(ta));
    c1 = input_log_stat_count();
    CHECK(gen_stamp_text_current(tb));
    c2 = input_log_stat_count();
    CHECK(c1 > c0);
    CHECK_INT_EQ(c2, c1);
    CHECK_INT_EQ(run_value_calls, 1);
    CHECK(gen_stamp_text_current(tc)); /* another file is looked at */
    CHECK(input_log_stat_count() > c2);
    input_log_check_run_end();
    CHECK_INT_EQ(input_log_check_run_serial(), 0);

    /* a change of the file makes both stale in the next run */
    write_file(x, "11");
    input_log_check_run_begin();
    CHECK(!gen_stamp_text_current(ta));
    CHECK(!gen_stamp_text_current(tb));
    CHECK(gen_stamp_text_current(tc));
    input_log_check_run_end();
    write_file(x, "1");
    bump_time(x, 5); /* the size is back, the time is not: the stamp still says the first one */
    CHECK(!gen_stamp_text_current(ta));

    /* nothing a run knew outlives it: the stamps of a file put back are checked against the disk of the moment */
    free(ta);
    free(tb);
    input_log_free(la);
    input_log_free(lb);
    la = input_log_new();
    lb = input_log_new();
    logs[0] = la;
    logs[1] = lb;
    for (int i = 0; i < 2; i++) {
        StrList names;
        input_log_push(logs[i]);
        input_log_note_file(x);
        names = util_list_dir(dir, "*.c");
        strlist_free(&names);
        input_log_pop();
    }
    ta = gen_stamp_to_text(la);
    tb = gen_stamp_to_text(lb);
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(ta));
    CHECK(gen_stamp_text_current(tb));
    input_log_check_run_end();
    write_file(extra, "3"); /* a file added to the listed folder */
    CHECK(!gen_stamp_text_current(ta)); /* outside a run, at once */
    input_log_check_run_begin();
    CHECK(!gen_stamp_text_current(ta));
    CHECK(!gen_stamp_text_current(tb));
    input_log_check_run_end();
    remove(extra);
    CHECK(gen_stamp_text_current(tb));

    free(ta);
    free(tb);
    free(tc);
    input_log_free(la);
    input_log_free(lb);
    input_log_free(lc);
    free(extra);
    free(y);
    free(x);
    free(dir);
}

/* A read made while no log is pushed still keeps the first state of the file (the early return of input_log_note_read must not skip
 * that): a log that notes the file later gets the state of the first read, also after more reads with no log. */
static void test_first_read_without_log(void)
{
    char *f = tmp_path("first_nolog.txt");
    char *norm;
    InputLog *log = input_log_new();
    long long size = 0;
    unsigned long long time = 0;
    size_t n;
    unsigned char *bytes;
    write_file(f, "aaaa");
    bytes = util_read_bytes(f, &n); /* no log: the state is kept, nothing is noted */
    free(bytes);
    write_file(f, "aaaaaaaa");
    bump_time(f, 5);
    bytes = util_read_bytes(f, &n); /* a second read with no log: the first state stays */
    free(bytes);
    input_log_push(log);
    input_log_note_file(f);
    bytes = util_read_bytes(f, &n);
    free(bytes);
    input_log_pop();
    norm = input_log_normalize(f);
    CHECK(input_log_file_recorded(log, norm, &size, &time));
    CHECK_INT_EQ(size, 4);
    free(norm);
    input_log_free(log);
    free(f);
}

/* input_log_forget_prefix forgets the first states of the files in a folder and under it, whatever the case of the folder's
 * spelling on Windows and with a trailing separator, and keeps those of a sibling whose name starts the same and of any other folder. */
static void test_forget_prefix(void)
{
    char *dir = tmp_path("forget"), *other = tmp_path("forget_other"), *repo = tmp_path("forget_repo"), *sub = util_path_join(dir, "sub");
    char *a = util_path_join(dir, "a.c"), *b = util_path_join(sub, "b.c"), *c = util_path_join(other, "c.c"), *d = util_path_join(repo, "d.c");
    const char *files[4] = {a, b, c, d};
    char *upper = util_xstrdup(dir);
    StrBuf sb;
    size_t before, n;
    InputLog *log = input_log_new();
    util_mkdirs(sub);
    util_mkdirs(other);
    util_mkdirs(repo);
    for (int i = 0; i < 4; i++) {
        unsigned char *bytes;
        write_file(files[i], "aaaa");
        input_log_forget_state(files[i]); /* a run before this one in the process may have read them */
        bytes = util_read_bytes(files[i], &n);
        free(bytes);
    }
    before = input_log_state_count();
    for (char *p = upper; *p; p++)
        if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    sb_init(&sb);
    sb_printf(&sb, "%s/", upper);
    input_log_forget_prefix(sb.s);
    CHECK_INT_EQ(input_log_state_count(), before - 2);
    input_log_forget_prefix(dir); /* nothing more under it */
    CHECK_INT_EQ(input_log_state_count(), before - 2);
    for (int i = 0; i < 4; i++) {
        write_file(files[i], "aaaaaaaa");
        bump_time(files[i], 5);
    }
    input_log_push(log);
    for (int i = 0; i < 4; i++) {
        unsigned char *bytes = util_read_bytes(files[i], &n);
        free(bytes);
    }
    input_log_pop();
    for (int i = 0; i < 4; i++) {
        char *norm = input_log_normalize(files[i]);
        long long size = 0;
        unsigned long long time = 0;
        CHECK(input_log_file_recorded(log, norm, &size, &time));
        CHECK_INT_EQ(size, i < 2 ? 8 : 4); /* the forgotten ones take the state now, the others their first state */
        free(norm);
    }
    for (int i = 0; i < 4; i++) input_log_forget_state(files[i]);
    input_log_free(log);
    sb_free(&sb);
    free(upper);
    free(a);
    free(b);
    free(c);
    free(d);
    free(sub);
    free(dir);
    free(other);
    free(repo);
}

/* T entries in a check run: a file that gains or loses the tag makes the stamp stale in the next run, a malformed tag is never
 * current (PL0a_L and XX0A_L), and the tag of another character is another answer from the same listing. */
static void test_check_run_tags(void)
{
    char *dir = tmp_path("run_tag"), *a = util_path_join(dir, "a.c"), *b = util_path_join(dir, "b.c");
    char *norm = input_log_normalize(dir), *t5, *t6, *bad;
    char hex5[65], hex6[65], hex10[65];
    InputLog *l5 = input_log_new(), *l6 = input_log_new();
    StrBuf sb;
    unsigned long n0;
    util_mkdirs(dir);
    write_file(a, "/* PL05_L */\n");
    write_file(b, "x\n");
    input_log_char_tag_scan(dir, "*.c", 5, NULL, hex5);
    input_log_char_tag_scan(dir, "*.c", 6, NULL, hex6);
    input_log_char_tag_scan(dir, "*.c", 10, NULL, hex10);
    CHECK(input_log_add_tag(l5, dir, "*.c", "PL05_L", hex5));
    CHECK(input_log_add_tag(l6, dir, "*.c", "PL06_L", hex6));
    t5 = gen_stamp_to_text(l5);
    t6 = gen_stamp_to_text(l6);
    CHECK(t5 && t6);
    n0 = input_log_listing_count();
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(t5));
    CHECK(gen_stamp_text_current(t6));
    input_log_check_run_end();
    CHECK_INT_EQ(input_log_listing_count() - n0, 1); /* one listing of the folder for both tags */

    write_file(b, "/* PL05_L */\n"); /* b gains the tag of 05 */
    input_log_check_run_begin();
    CHECK(!gen_stamp_text_current(t5));
    CHECK(gen_stamp_text_current(t6));
    input_log_check_run_end();
    write_file(b, "/* PL06_L */\n"); /* and swaps it for that of 06: 05 is as it was, 06 gains a file */
    bump_time(b, 5);
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(t5));
    CHECK(!gen_stamp_text_current(t6));
    input_log_check_run_end();
    write_file(b, "x\n"); /* the tag lost: both as first */
    bump_time(b, 10);
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(t5));
    CHECK(gen_stamp_text_current(t6));
    input_log_check_run_end();

    /* the tag text must be as a stamp writes it: PL, two upper-case hex digits, _L */
    {
        const char *tags[] = {"PL0a_L", "XX0A_L", "PL0A_X", "PL0_L"};
        for (int i = 0; i < 4; i++) {
            sb_init(&sb);
            sb_printf(&sb, "T\t%s\t*.c\t%s\t%s\nE\t1\n", norm, tags[i], hex10);
            bad = sb_take(&sb);
            CHECK(!gen_stamp_text_current(bad));
            input_log_check_run_begin();
            CHECK(!gen_stamp_text_current(bad));
            input_log_check_run_end();
            free(bad);
        }
        sb_init(&sb);
        sb_printf(&sb, "T\t%s\t*.c\tPL0A_L\t%s\nE\t1\n", norm, hex10);
        bad = sb_take(&sb);
        CHECK(gen_stamp_text_current(bad)); /* the well-formed tag of the same id is */
        free(bad);
    }
    free(t5);
    free(t6);
    input_log_free(l5);
    input_log_free(l6);
    free(norm);
    free(b);
    free(a);
    free(dir);
}

/* validated_run: the files the memo index scanned are checked again in the next run, in the same process. */
static void test_check_run_index(void)
{
    char *root = tmp_path("run_index"), *src, *a, *norm, *key, *text;
    char value[128];
    InputLog *log = input_log_new();
    StrBuf sb;
    util_mkdirs(root);
    src = util_path_join(root, "src");
    util_mkdirs(src);
    a = util_path_join(src, "a.c");
    write_file(a, "void foo(void)\n{\n}\n"); /* the index takes a function whose brace opens the next line */
    norm = input_log_normalize(root);
    sb_init(&sb);
    sb_printf(&sb, "%s|foo", norm);
    key = sb_take(&sb);
    repo_values_register();
    CHECK(input_log_value_compute("repo_reach", key, value, sizeof value));
    CHECK(strcmp(value, "-") != 0); /* foo is in the index: the value that goes when a.c loses it */
    input_log_add_value(log, "repo_reach", key, value);
    text = gen_stamp_to_text(log);
    CHECK(text != NULL);
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(text)); /* builds the memo index of this root and finds it current */
    CHECK(gen_stamp_text_current(text));
    input_log_check_run_end();
    write_file(a, "int x;\n"); /* a scanned file: foo is no longer defined */
    bump_time(a, 5);
    input_log_check_run_begin();
    CHECK(!gen_stamp_text_current(text)); /* a new run looks at the scanned files again */
    input_log_check_run_end();
    write_file(a, "void foo(void)\n{\n}\n");
    bump_time(a, 10);
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(text));
    input_log_check_run_end();
    free(text);
    free(key);
    free(norm);
    free(a);
    free(src);
    free(root);
    input_log_free(log);
}

/* A state that outlives a run is the state at the moment of its read: a file checked in a run (the answer is kept) and changed
 * afterwards gets the changed state in the first-read table, not the kept one. */
static void test_check_run_stored_state(void)
{
    char *f = tmp_path("run_stored.txt"), *norm, *text;
    InputLog *first = input_log_new(), *log = input_log_new();
    long long size = 0;
    unsigned long long time = 0;
    size_t n;
    unsigned char *bytes;
    write_file(f, "aaaa");
    input_log_forget_state(f);
    input_log_file_state(f, &size, &time); /* a stat, with no first read: the table does not hold the file */
    input_log_add_file_state(first, f, size, time);
    text = gen_stamp_to_text(first);
    input_log_check_run_begin();
    CHECK(gen_stamp_text_current(text)); /* the F check keeps the state: 4 bytes */
    write_file(f, "aaaaaaaaaaaa");
    bump_time(f, 5);
    input_log_push(log);
    bytes = util_read_bytes(f, &n); /* the first read of the file: its state is the one now, 12 bytes */
    free(bytes);
    input_log_pop();
    input_log_check_run_end();
    norm = input_log_normalize(f);
    CHECK(input_log_file_recorded(log, norm, &size, &time));
    CHECK_INT_EQ(size, 12);
    free(norm);
    free(text);
    input_log_free(first);
    input_log_free(log);
    free(f);
}

void suite_input_log(void)
{
    const char *cold_spec = getenv(COLD_ENV);
    if (cold_spec && *cold_spec) { /* the child of cold_versus_warm */
        cold_child_main(cold_spec);
        return;
    }
    if (!test_disc()) return;
    test_normalised_dedup();
    test_stack_and_inactive();
    test_util_hooks();
    test_stamp_files();
    test_stamp_first_state();
    test_stamp_cache_hit();
    test_stamp_dir();
    test_check_run();
    test_first_read_without_log();
    test_forget_prefix();
    test_check_run_tags();
    test_check_run_index();
    test_check_run_stored_state();
    test_stamp_whole();
    test_snapshot();
    test_note_file_state();
    test_page_index_reads();
    cold_versus_warm(0x05);
    cold_versus_warm(0x22);
    test_dependencies();
}
