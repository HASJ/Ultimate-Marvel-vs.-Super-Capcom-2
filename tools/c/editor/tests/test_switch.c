/* Suite switch: a switch back shows what a fresh load shows. The gate of the speed work that keeps loaded characters
 * in memory: whatever a load puts on screen (app_test_dump: the character box, the Move tree and movelist rows, every
 * widget of the Character and Assists & Timers panels, the choice lists, the Action / State list, the selected state's
 * fields, the dirty and undo state) is the same text after another character was shown in between. Two cases: the
 * real data of two characters (read only), and a character whose field was saved into a scratch copy of the repo.
 *
 * Limit: both sides of a comparison run in this one process, so they share its caches (the source text of
 * load_cached_src and char_props, the per-root name maps of frame_data, the measured table). A cache that keeps stale
 * data for BOTH sides is not seen here; the cases that change a file under a cache are the tests of that cache.
 *
 * Both cases open private editors, not the shared one (app_test.h, "one editor per suite"): they need an editor that
 * starts on a chosen character and, for the second, whose repo root is a scratch copy; neither can be put back. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "app.h"
#include "app_test.h"
#include "calc_core.h"
#include "char_keep.h"
#include "code_timing_priv.h"
#include "gen_build_timing.h"
#include "gen_stamp.h"
#include "input_log.h"
#include "test.h"

void suite_switch(void);

#define CHAR_A 0x05 /* the character that is left and come back to */
#define CHAR_B 0x0e /* the one shown in between */

/* MVC2_EDITOR_KEEP as the process had it, to put back (the shared test editor sets a low default, app_test.h, and the cases
 * here set their own) */
static char *keep_env_save(void)
{
    const char *v = getenv("MVC2_EDITOR_KEEP");
    return v ? util_xstrdup(v) : NULL;
}

static void keep_env_restore(char *saved)
{
    char buf[64];
    snprintf(buf, sizeof buf, "MVC2_EDITOR_KEEP=%s", saved ? saved : ""); /* "NAME=" removes the variable */
    CHECK(_putenv(buf) == 0);
    free(saved);
}

/* On a difference the two texts go to test_tmp() (switch_<name>_1.txt and _2.txt) and the first line that differs is
 * printed, so that a failing CHECK of two whole dumps is not the only clue. Returns true when they are equal. */
static bool same_dump(const char *name, const char *a, const char *b)
{
    if (!strcmp(a, b)) return true;
    const char *pa = a, *pb = b;
    int line = 1;
    while (*pa && *pb) {
        const char *ea = strchr(pa, '\n'), *eb = strchr(pb, '\n');
        size_t na = ea ? (size_t)(ea - pa) : strlen(pa), nb = eb ? (size_t)(eb - pb) : strlen(pb);
        if (na != nb || memcmp(pa, pb, na)) break;
        pa += na + (ea != NULL);
        pb += nb + (eb != NULL);
        line++;
    }
    const char *ea = strchr(pa, '\n'), *eb = strchr(pb, '\n');
    fprintf(stderr, "switch %s: the dumps differ at line %d\n  first:  %.*s\n  second: %.*s\n", name, line,
            (int)(ea ? ea - pa : (long)strlen(pa)), pa, (int)(eb ? eb - pb : (long)strlen(pb)), pb);
    for (int k = 0; k < 2; k++) {
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s\\switch_%s_%d.txt", test_tmp(), name, k + 1);
        const char *text = k ? b : a;
        util_write_bytes(path, text, strlen(text));
    }
    return false;
}

/* What the checks compare for the shown character: the dump right after the load, and the dump with the first move
 * that has an attack row picked (which also sets the hit-data fields, see app_test_dump_picked). Both malloc'ed. */
typedef struct {
    char *loaded, *picked;
} Shown;

static Shown shown_take(App *app)
{
    Shown s = {app_test_dump(app), NULL};
    const EdMove *pick = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !pick; i++)
        if (app->editor_moves.v[i].atck_no.present && app->editor_moves.v[i].row) pick = &app->editor_moves.v[i];
    CHECK(pick != NULL);
    if (pick) app_pick_editor_move(app, pick);
    app_flush_live_readout(app); /* the Live [C] vs [M] readout runs after a debounce timer: now, not in 150 ms */
    char *a = app_test_dump(app), *b = app_test_dump_picked(app);
    s.picked = util_xmalloc(strlen(a) + strlen(b) + 1);
    strcpy(s.picked, a);
    strcat(s.picked, b);
    free(a);
    free(b);
    return s;
}

static void shown_free(Shown *s)
{
    free(s->loaded);
    free(s->picked);
    s->loaded = s->picked = NULL;
}

/* The dump shows something: a load that left the panels empty would make two empty dumps equal */
static void check_shown_is_full(const Shown *s, int char_id)
{
    char id[24];
    snprintf(id, sizeof id, "char_id=%02x\n", (unsigned)char_id);
    CHECK(strstr(s->loaded, id) != NULL);
    CHECK(strstr(s->loaded, "[move tree]\nf0 |") != NULL);
    CHECK(strstr(s->loaded, "[movelist table]\nsec0 |") != NULL);
    CHECK(strstr(s->loaded, "\nwalk_fwd=") != NULL);
    CHECK(strstr(s->loaded, "[character panel widgets]\n/0 ") != NULL);
    CHECK(strstr(s->loaded, "\nalpha.move=") != NULL);
    CHECK(strstr(s->loaded, "[assists widgets]\n/0 ") != NULL);
    CHECK(strstr(s->loaded, "[timers widgets]\n") != NULL); /* a character may have no timer rows: see case 1 */
    CHECK(strstr(s->loaded, "[move choices] ") != NULL && strstr(s->loaded, "[attack choices] ") != NULL);
    CHECK(strstr(s->loaded, "state=0,0\n") != NULL);
    CHECK(strstr(s->picked, "[picked]\natck_no=") != NULL);
    CHECK(strstr(s->picked, "\nlive_cell.C.") != NULL);
    CHECK(strcmp(s->loaded, s->picked) != 0); /* the pick did change what is shown */
}

static void check_same_shown(const char *name, const Shown *a, const Shown *b)
{
    char n1[64], n2[64];
    snprintf(n1, sizeof n1, "%s_loaded", name);
    snprintf(n2, sizeof n2, "%s_picked", name);
    CHECK(same_dump(n1, a->loaded, b->loaded));
    CHECK(same_dump(n2, a->picked, b->picked));
}

/* an editor on repo_root showing char_id from its start (app_new_with_char: a real first load, no earlier character) */
static App *open_on(const char *repo_root, int char_id, int *errors)
{
    Tkc *tk = app_test_open_tk(errors);
    CHECK(tk != NULL); /* a Tk that does not start fails the suite instead of skipping its cases */
    if (!tk) return NULL;
    bool (*saved_theme)(void) = app_theme_uses_dark;
    app_theme_uses_dark = app_test_dark;
    App *app = app_new_with_char(tk, repo_root, char_id);
    app_theme_uses_dark = saved_theme;
    CHECK(app != NULL);
    return app;
}

/* B's move that the first case picks before the switch back: its attack row, the hitbox slot its pick selects and its
 * Live readout are none of what A's load starts with, so a load of A that keeps any of them differs from a fresh one.
 * On 0e: Venom Web, whose pick shows row 0x38 (the dive's hit) and the slot body_box0. */
#define WEB_LABEL "Venom Web"

/* the first move of the shown character with this label, an attack row and a frame data row; NULL when there is none */
static const EdMove *move_labelled(const App *app, const char *label)
{
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *em = &app->editor_moves.v[i];
        if (em->label && !strcmp(em->label, label) && em->atck_no.present && em->row) return em;
    }
    return NULL;
}

/* true when the line of dump that starts with key ("hb_slot=") is the same in both texts; a key missing from either is
 * not the same */
static bool same_line(const char *a, const char *b, const char *key)
{
    char nkey[64];
    snprintf(nkey, sizeof nkey, "\n%s", key);
    const char *la = strstr(a, nkey), *lb = strstr(b, nkey);
    if (!la || !lb) return false;
    size_t na = strcspn(la + 1, "\n"), nb = strcspn(lb + 1, "\n");
    return na == nb && !memcmp(la + 1, lb + 1, na);
}

/* the first load of A, dump; load B, pick WEB_LABEL, load A, dump: the same text, right after the load (the attack
 * row, hitbox slot and Live readout too: app_test_dump_picked before any pick, against the first load's) and with a
 * move picked. The real data. */
static void test_a_switch_back_shows_what_a_load_shows(void)
{
    int errors = 0;
    App *app = open_on(test_root(), CHAR_A, &errors);
    if (!app) return;
    CHECK_INT_EQ(app->char_id, CHAR_A);
    char *fresh_picked = app_test_dump_picked(app); /* what the first load left selected, before any pick */
    Shown first = shown_take(app);
    check_shown_is_full(&first, CHAR_A);
    if (app_test_load_char(app, CHAR_B)) {
        Shown other = shown_take(app);
        check_shown_is_full(&other, CHAR_B);
        CHECK(strcmp(first.loaded, other.loaded) != 0); /* the dump does tell two characters apart */
        /* the timer rows are in the dump for at least one of the two (a character may have none) */
        CHECK(strstr(first.loaded, "[timers widgets]\n/0 ") != NULL || strstr(other.loaded, "[timers widgets]\n/0 ") != NULL);
        CHECK_INT_EQ(app_keep_hits(app), 0); /* the first load of B came from the files */
        shown_free(&other);
        const EdMove *web = move_labelled(app, WEB_LABEL);
        CHECK(web != NULL);
        if (web) app_pick_editor_move(app, web);
        app_flush_live_readout(app);
        { /* the pick left a row, a slot and a Live readout that A's first load did not show: the comparison has teeth */
            char *web_picked = app_test_dump_picked(app);
            CHECK(!same_line(fresh_picked, web_picked, "atck_no="));
            CHECK(!same_line(fresh_picked, web_picked, "hb_slot="));
            CHECK(!same_line(fresh_picked, web_picked, "live_props="));
            CHECK(!same_line(fresh_picked, web_picked, "hd_comment="));
            free(web_picked);
        }
        if (app_test_load_char(app, CHAR_A)) {
            CHECK_INT_EQ(app_keep_hits(app), 1); /* the switch back took the kept character */
            char *back_picked = app_test_dump_picked(app); /* right after the load: nothing of B's pick is left */
            CHECK(same_dump("real_after_load", fresh_picked, back_picked));
            free(back_picked);
            Shown back = shown_take(app);
            check_same_shown("real", &first, &back);
            shown_free(&back);
        }
    }
    shown_free(&first);
    free(fresh_picked);
    app_test_close(app, &errors);
}

/* ---- the scratch copy of the repo ---- */

static char scratch[MAX_PATH];

static char *join(const char *a, const char *b)
{
    char *p = util_path_join(a, b);
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

/* false when a file did not copy */
static bool copy_tree(const char *src, const char *dst)
{
    bool ok = true;
    util_mkdirs(dst);
    char *pat = join(src, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue; /* a junction or a link is never followed */
        char *s = join(src, fd.cFileName), *d = join(dst, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ok = copy_tree(s, d) && ok;
        } else {
            SetFileAttributesA(d, FILE_ATTRIBUTE_NORMAL);
            ok = CopyFileA(s, d, FALSE) && ok;
        }
        free(s);
        free(d);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return ok;
}

/* a folder and everything in it; a junction or a link is removed as a link and never entered */
static void remove_below(const char *dir)
{
    DWORD attr = GetFileAttributesA(dir);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!RemoveDirectoryA(dir)) DeleteFileA(dir);
        return;
    }
    char *pat = join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char *p = join(dir, fd.cFileName);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                remove_below(p);
            } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                RemoveDirectoryA(p);
            } else {
                SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(p);
            }
            free(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* only a folder inside test_tmp() (the slashes of the two paths may differ) */
static void remove_tree(const char *dir)
{
    char *root = util_xstrdup(test_tmp()), *d = util_xstrdup(dir);
    for (char *s = root; *s; s++)
        if (*s == '/') *s = '\\';
    for (char *s = d; *s; s++)
        if (*s == '/') *s = '\\';
    size_t n = strlen(root);
    bool inside = strlen(d) > n + 1 && !_strnicmp(d, root, n) && d[n] == '\\';
    free(root);
    free(d);
    CHECK(inside);
    if (inside) remove_below(dir);
}

/* ---- the input folders, moved from one case's scratch repo to the next ----
 * Copying data/, src/, include/ and tools/move_editor (1,700 files) for every case costs more than the case's own loads
 * of the folder's files. A finished case's folders are moved aside (a rename) and moved into the next case's new root,
 * then put back to what a copy of the repository gives: the same names at every level, and each file with the size,
 * write time, read-only, hidden and system attributes and bytes of the repository's file (a file that differs is copied
 * again). Every case still has its own root path, so no cache of the process that is kept by path (the first-read state
 * of a file in input_log, the page-build index of a root, the tag scans) has seen a path of the new root before.
 *
 * The comparison reads with the system calls, never with util_read_bytes or util_list_dir: those note the read in the
 * input log, and the first read of a path by the thread fixes the state the editor's logs give that path for the life of
 * the process (input_log_note_read). A file a case changed, read there before it is copied again, would leave its changed
 * state as the first state of the new root's path; the next case's loads would then never be current and never kept. */

static const char *const input_trees[] = {"data", "src", "include", "tools\\move_editor"};
#define INPUT_TREES (sizeof input_trees / sizeof input_trees[0])

static char *input_pool; /* test_tmp()\switch_inputs_<pid>: input_trees[i] of the last finished case waits there as <i> */

static int cmp_name(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* The sorted names in dir (no "." or ".."), read with FindFirstFileA: no input log note. False when dir cannot be listed. */
static bool raw_names(const char *dir, StrList *out)
{
    *out = (StrList){0};
    char *pat = join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..")) strlist_push(out, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (out->n > 1) qsort(out->v, out->n, sizeof *out->v, cmp_name);
    return true;
}

/* True when the two files hold the same size bytes, read in blocks with ReadFile: no input log note and no whole-file buffer */
static bool raw_same_bytes(const char *a, const char *b, ULONGLONG size)
{
    static unsigned char ba[1 << 16], bb[1 << 16];
    const DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    HANDLE ha = CreateFileA(a, GENERIC_READ, share, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    HANDLE hb = CreateFileA(b, GENERIC_READ, share, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    bool same = ha != INVALID_HANDLE_VALUE && hb != INVALID_HANDLE_VALUE;
    while (same && size > 0) {
        DWORD want = size < sizeof ba ? (DWORD)size : (DWORD)sizeof ba, ga = 0, gb = 0;
        same = ReadFile(ha, ba, want, &ga, NULL) && ReadFile(hb, bb, want, &gb, NULL) && ga == want && gb == want &&
               !memcmp(ba, bb, want);
        size -= want;
    }
    if (ha != INVALID_HANDLE_VALUE) CloseHandle(ha);
    if (hb != INVALID_HANDLE_VALUE) CloseHandle(hb);
    return same;
}

/* The attributes a copy keeps from the repository's file and a case can change */
#define KEPT_ATTRS (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)

/* Puts the folder dst back to the repository's folder src: false when the two do not hold the same names, a name is a
 * folder on one side only, either side holds a link, or a file could not be copied again (the caller then removes dst and
 * copies it whole). *files counts the files looked at, *recopied those copied again. */
static bool restore_inputs(const char *src, const char *dst, unsigned *files, unsigned *recopied)
{
    StrList a, b;
    bool la = raw_names(src, &a), lb = raw_names(dst, &b);
    bool ok = la && lb && a.n == b.n;
    for (size_t i = 0; ok && i < a.n; i++) {
        if (strcmp(a.v[i], b.v[i])) {
            ok = false;
            break;
        }
        char *from = join(src, a.v[i]), *to = join(dst, b.v[i]);
        WIN32_FILE_ATTRIBUTE_DATA orig, copy;
        if (!GetFileAttributesExA(from, GetFileExInfoStandard, &orig) || !GetFileAttributesExA(to, GetFileExInfoStandard, &copy) ||
            ((orig.dwFileAttributes | copy.dwFileAttributes) & FILE_ATTRIBUTE_REPARSE_POINT) ||
            ((orig.dwFileAttributes ^ copy.dwFileAttributes) & FILE_ATTRIBUTE_DIRECTORY)) {
            ok = false;
        } else if (orig.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ok = restore_inputs(from, to, files, recopied);
        } else {
            (*files)++;
            ULONGLONG size = ((ULONGLONG)orig.nFileSizeHigh << 32) | orig.nFileSizeLow;
            /* the bytes too: a case can put a file's size and write time back after changing it */
            bool same = orig.nFileSizeHigh == copy.nFileSizeHigh && orig.nFileSizeLow == copy.nFileSizeLow &&
                        CompareFileTime(&orig.ftLastWriteTime, &copy.ftLastWriteTime) == 0 &&
                        (orig.dwFileAttributes & KEPT_ATTRS) == (copy.dwFileAttributes & KEPT_ATTRS) &&
                        raw_same_bytes(from, to, size);
            if (!same) {
                (*recopied)++;
                SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL);
                ok = DeleteFileA(to) && CopyFileA(from, to, TRUE);
            }
        }
        free(from);
        free(to);
    }
    strlist_free(&a);
    strlist_free(&b);
    return ok;
}

/* The end of a case that made a scratch repo: its input folders go to the pool for the next case (a folder that cannot be
 * moved, a file of it still open, is removed with the rest and the next case copies it), the rest of the root is removed. */
static void release_scratch(void)
{
    if (input_pool) {
        for (size_t i = 0; i < INPUT_TREES; i++) {
            char slot[8];
            snprintf(slot, sizeof slot, "%u", (unsigned)i);
            char *from = join(scratch, input_trees[i]), *to = join(input_pool, slot);
            if (GetFileAttributesA(to) == INVALID_FILE_ATTRIBUTES) MoveFileA(from, to);
            free(from);
            free(to);
        }
    }
    remove_tree(scratch);
}

/* input_trees[i] of the scratch repo at d, from the pool when it holds one that can be put back to the repository's s,
 * else copied whole. False when the folder could not be made. */
static bool fill_input_tree(size_t i, const char *s, const char *d)
{
    char slot[8];
    snprintf(slot, sizeof slot, "%u", (unsigned)i);
    char *pooled = input_pool ? join(input_pool, slot) : NULL;
    bool moved = pooled && GetFileAttributesA(pooled) != INVALID_FILE_ATTRIBUTES && MoveFileA(pooled, d);
    free(pooled);
    if (moved) {
        unsigned files = 0, recopied = 0;
        bool restored = restore_inputs(s, d, &files, &recopied);
        if (restored) return true;
        remove_below(d);
        if (GetFileAttributesA(d) != INVALID_FILE_ATTRIBUTES) return false; /* never copy over what is left of another case */
    }
    return copy_tree(s, d);
}

/* A fresh scratch repo, named by the process id so that two runs sharing a build directory do not meet: what a load
 * and a Save read and write (data/, src/, include/, the overrides) and the disc files of the characters the case shows
 * (the editor's first load is A, and 00 is the fallback of a failed one). The input folders come from the pool when
 * they can be put back to the repository's (fill_input_tree). One check on the whole copy. */
static void fresh_scratch(const char *name)
{
    snprintf(scratch, sizeof scratch, "%s\\switch_%s_%lu", test_tmp(), name, (unsigned long)GetCurrentProcessId());
    remove_tree(scratch);
    util_mkdirs(scratch);
    char *tools_dir = join(scratch, "tools");
    util_mkdirs(tools_dir); /* the parent of tools\move_editor, for the move from the pool */
    free(tools_dir);
    bool copied = true;
    for (size_t i = 0; i < INPUT_TREES; i++) {
        char *s = join(test_root(), input_trees[i]), *d = join(scratch, input_trees[i]);
        copied = fill_input_tree(i, s, d) && copied;
        free(s);
        free(d);
    }
    static const char *const dats[] = {"PL00_DAT.BIN", "PL05_DAT.BIN", "PL0E_DAT.BIN"};
    char *ddir = join(scratch, "ports\\build-dist\\disc");
    util_mkdirs(ddir);
    for (size_t i = 0; i < sizeof dats / sizeof dats[0]; i++) {
        char *rel = join("ports\\build-dist\\disc", dats[i]);
        char *s = join(test_root(), rel), *d = join(scratch, rel);
        copied = CopyFileA(s, d, FALSE) && copied;
        free(rel);
        free(s);
        free(d);
    }
    free(ddir);
    CHECK(copied);
}

/* the Character panel's field walk_fwd, NULL (after a failed CHECK) when it is not there */
static const AppCharField *walk_field(App *app)
{
    SmapVal v;
    bool found = smap_get(&app->char_fields, "walk_fwd", &v);
    CHECK(found);
    return found ? v.p : NULL;
}

static const AppCharField *field_named(const App *app, const char *ident)
{
    SmapVal v;
    return smap_get(&app->char_fields, ident, &v) ? v.p : NULL;
}

/* a field saved to the scratch repo is what the editor shows after another character and back, and what a fresh load of
 * the scratch repo shows */
static void test_a_saved_field_shows_after_a_switch_back_as_in_a_fresh_load(void)
{
    fresh_scratch("saved");
    char saved_value[32] = "";
    Shown back = {0};
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (app) {
        const AppCharField *f = walk_field(app);
        if (f) {
            int64_t old = 0;
            CHECK(util_py_int(tkc_var_get(app->tk, f->var), 10, &old));
            snprintf(saved_value, sizeof saved_value, "%lld", (long long)(old == 900 ? 904 : 900));
            tkc_var_set(app->tk, f->var, saved_value);
            app_field_commit(f->field, "enter");
            tkc_update(app->tk);
            CHECK(app->dirty_src_c);
            CHECK(app_save_all(app));
            CHECK(!app->dirty_src_c);
            f = walk_field(app);
            if (f) CHECK_STR_EQ(tkc_var_get(app->tk, f->var), saved_value);
        }
        if (*saved_value && app_test_load_char(app, CHAR_B) && app_test_load_char(app, CHAR_A)) {
            /* not taken: the save left undo history (a character with it is not put back), and it ended the character's right
             * to be kept anyway (app_keep_clear): the files the editor wrote are not what its log says */
            CHECK_INT_EQ(app_keep_hits(app), 0);
            const AppCharField *g = walk_field(app);
            if (g) CHECK_STR_EQ(tkc_var_get(app->tk, g->var), saved_value);
            back = shown_take(app);
            check_shown_is_full(&back, CHAR_A);
            char want[48];
            snprintf(want, sizeof want, "\nwalk_fwd=%s\n", saved_value);
            CHECK(strstr(back.loaded, want) != NULL);
        }
        app_test_close(app, &errors);
    }
    if (back.loaded) {
        App *fresh = open_on(scratch, CHAR_A, &errors);
        if (fresh) {
            Shown now = shown_take(fresh);
            check_same_shown("saved", &back, &now);
            shown_free(&now);
            app_test_close(fresh, &errors);
        }
    }
    shown_free(&back);
    release_scratch();
}


/* ---- what the store keeps and when it gives it back ---- */

/* an edit that is not saved: the character is not put back when another is chosen (discarding the edit), and its next load
 * is a load of the files */
static void test_an_edited_character_is_not_kept(void)
{
    int errors = 0;
    App *app = open_on(test_root(), CHAR_A, &errors);
    if (!app) return;
    Shown first = shown_take(app);
    const AppCharField *f = walk_field(app);
    if (f) {
        int64_t old = 0;
        char value[32];
        CHECK(util_py_int(tkc_var_get(app->tk, f->var), 10, &old));
        snprintf(value, sizeof value, "%lld", (long long)(old == 900 ? 904 : 900));
        tkc_var_set(app->tk, f->var, value);
        app_field_commit(f->field, "enter");
        tkc_update(app->tk);
        CHECK(app->dirty_src_c);
        AppTestMsgs msgs;
        app_test_record_msgs(app->tk, &msgs);
        msgs.yesno = TKC_MSG_YES; /* Discard and switch character */
        CHECK(app_load_char(app, CHAR_B, true));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK_INT_EQ(char_keep_count(app->keep), 0); /* the edited character was not put back */
        if (app_test_load_char(app, CHAR_A)) {
            CHECK_INT_EQ(app_keep_hits(app), 0);
            Shown back = shown_take(app);
            check_same_shown("edited", &first, &back); /* the discarded edit is gone */
            shown_free(&back);
        }
    }
    shown_free(&first);
    app_test_close(app, &errors);
}

/* A scratch file's last write time set to now: what `touch` does */
static void touch(const char *rel)
{
    char *path = join(scratch, rel);
    HANDLE h = CreateFileA(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) {
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        CHECK(SetFileTime(h, NULL, NULL, &now));
        CloseHandle(h);
    }
    free(path);
}

/* A file a kept character was read from changes: the entry is not taken and the load shows what the files hold. A data file
 * is read fresh by every load (no process cache keeps it), so the load takes its new state and the next switch back is taken
 * again. A source file keeps the state of its first read (the caches of the page build hold its text for the life of the
 * process, input_log.h): the entry is not taken; whether a later one is, is not asserted. */
static void test_a_changed_file_makes_the_kept_character_stale(void)
{
    fresh_scratch("touch");
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    Shown first = {0};
    if (app) {
        first = shown_take(app);
        CHECK(app_test_load_char(app, CHAR_B));
        CHECK_INT_EQ(char_keep_count(app->keep), 1);
        touch("data\\char_05.c");
        if (app_test_load_char(app, CHAR_A)) {
            CHECK_INT_EQ(app_keep_hits(app), 0); /* stale: read again */
            Shown again = shown_take(app);
            check_same_shown("touched", &first, &again);
            shown_free(&again);
            if (app_test_load_char(app, CHAR_B) && app_test_load_char(app, CHAR_A)) {
                CHECK_INT_EQ(app_keep_hits(app), 2); /* B (kept when A was read again) and then A: both taken */
                Shown back = shown_take(app);
                check_same_shown("touched_back", &first, &back);
                shown_free(&back);
                if (app_test_load_char(app, CHAR_B)) {
                    touch("src\\s_pl05.c");
                    if (app_test_load_char(app, CHAR_A)) {
                        CHECK_INT_EQ(app_keep_hits(app), 3); /* B was taken, A was not: a source file changed */
                        Shown src = shown_take(app);
                        check_same_shown("touched_src", &first, &src);
                        shown_free(&src);
                    }
                }
            }
        }
        app_test_close(app, &errors);
    }
    shown_free(&first);
    release_scratch();
}

/* with room for two characters, loading four keeps two */
static void test_the_store_keeps_at_most_max_characters(void)
{
    char *saved_env = keep_env_save();
    CHECK(_putenv("MVC2_EDITOR_KEEP=2") == 0);
    int errors = 0;
    App *app = open_on(test_root(), CHAR_A, &errors);
    keep_env_restore(saved_env);
    if (!app) return;
    if (app_test_load_char(app, CHAR_B) && app_test_load_char(app, 0x00) && app_test_load_char(app, 0x01)) {
        CHECK_INT_EQ(char_keep_count(app->keep), 2); /* 05 went when 00 was put; 0e and 00 stay */
        if (app_test_load_char(app, CHAR_A)) {
            CHECK_INT_EQ(app_keep_hits(app), 0); /* 05 was dropped */
            if (app_test_load_char(app, 0x00)) CHECK_INT_EQ(app_keep_hits(app), 1);
        }
    }
    app_test_close(app, &errors);
}

/* the store itself, with no editor: the oldest goes first, a take removes the entry, an entry whose file changed is not given
 * back and leaves, and MVC2_EDITOR_KEEP is read */
static NavLoad *fake_load(void)
{
    NavLoad *ld = util_xcalloc(1, sizeof *ld);
    smap_init(&ld->chain);
    return ld;
}

static void test_store_rules(void)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\keep_input_%lu.txt", test_tmp(), (unsigned long)GetCurrentProcessId());
    CHECK(util_write_bytes(path, "one", 3));
    CharKeep *keep = char_keep_new(2);
    for (int id = 1; id <= 3; id++) {
        InputLog *log = input_log_new();
        input_log_add_file(log, path);
        char_keep_put(keep, id, fake_load(), log);
    }
    CHECK_INT_EQ(char_keep_count(keep), 2); /* 1 went */
    NavLoad out;
    CHECK(!char_keep_take(keep, 1, &out));
    CHECK(char_keep_take(keep, 2, &out));
    CHECK(out.log != NULL);
    CHECK_INT_EQ(char_keep_count(keep), 1);
    NavLoad *again = util_xmalloc(sizeof *again);
    *again = out;
    nav_load_free(again);
    CHECK(!char_keep_take(keep, 2, &out)); /* a take removes the entry */
    CHECK(util_write_bytes(path, "changed", 7)); /* the size changed: the entry of 3 is stale */
    CHECK(!char_keep_take(keep, 3, &out));
    CHECK_INT_EQ(char_keep_count(keep), 0);
    char_keep_free(keep);
    remove(path);

    char *saved_env = keep_env_save();
    CHECK(_putenv("MVC2_EDITOR_KEEP=3") == 0);
    CHECK_INT_EQ(char_keep_max_from_env(), 3);
    CHECK(_putenv("MVC2_EDITOR_KEEP=0") == 0);
    CHECK_INT_EQ(char_keep_max_from_env(), 0);
    CHECK(_putenv("MVC2_EDITOR_KEEP=x") == 0);
    CHECK_INT_EQ(char_keep_max_from_env(), CHAR_KEEP_DEFAULT_MAX);
    CHECK(_putenv("MVC2_EDITOR_KEEP=") == 0);
    CHECK_INT_EQ(char_keep_max_from_env(), CHAR_KEEP_DEFAULT_MAX);
    keep_env_restore(saved_env);
}

/* ---- what the editor's own writes and reloads do to the store ---- */

/* The path of the first file under src or include of the scratch repo that both snapshot texts list ("F<tab>path<tab>size<tab>
 * time" lines), malloc'ed; NULL when there is none */
static char *first_common_source(const char *a, const char *b)
{
    for (const char *p = a; p && *p;) {
        const char *eol = strchr(p, '\n');
        size_t n = eol ? (size_t)(eol - p) : strlen(p);
        const char *tab = (n > 2 && p[0] == 'F' && p[1] == '\t') ? memchr(p + 2, '\t', n - 2) : NULL;
        if (tab) {
            char *file = util_xstrndup(p + 2, (size_t)(tab - (p + 2)));
            char want[MAX_PATH + 8];
            snprintf(want, sizeof want, "F\t%s\t", file);
            bool source = strstr(file, "switch_restore_") &&
                          (strstr(file, "\\src\\") || strstr(file, "/src/") || strstr(file, "\\include\\") || strstr(file, "/include/"));
            if (source && strstr(b, want)) return file;
            free(file);
        }
        p = eol ? eol + 1 : NULL;
    }
    return NULL;
}

static void set_write_time(const char *path, const FILETIME *t)
{
    HANDLE h = CreateFileA(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) {
        CHECK(SetFileTime(h, NULL, NULL, t));
        CloseHandle(h);
    }
}

/* A file the editor's log first saw in one state changes (a Save or a Restore is such a change) and is then put back to the
 * size and time of that first read: a character read while the file differed must not be given back, because its content
 * came from the other file. The entry is not put at all (the check at the end of the read, nav_read_guarded), so no later
 * state of the file can make it current. */
static void test_a_file_put_back_to_its_first_state_does_not_revive_a_character_read_meanwhile(void)
{
    fresh_scratch("restore");
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (!app) {
        release_scratch();
        return;
    }
    /* a read whose log was not current at its end has no log (nav_read_guarded): no text, and the check on x below fails */
    char *text_a = app->char_log ? gen_stamp_to_text(app->char_log) : NULL;
    CHECK(app_test_load_char(app, CHAR_B));
    char *text_b = app->char_log ? gen_stamp_to_text(app->char_log) : NULL;
    char *x = (text_a && text_b) ? first_common_source(text_a, text_b) : NULL;
    CHECK(x != NULL); /* both pages read a source file: the case is about it */
    size_t len = 0;
    unsigned char *orig = x ? util_read_bytes(x, &len) : NULL;
    WIN32_FILE_ATTRIBUTE_DATA st;
    memset(&st, 0, sizeof st);
    CHECK(orig != NULL && GetFileAttributesExA(x, GetFileExInfoStandard, &st));
    Shown fresh_b = {0};
    if (orig) {
        unsigned char *more = util_xmalloc(len + 1);
        memcpy(more, orig, len);
        more[len] = '\n';
        CHECK(util_write_bytes(x, more, len + 1)); /* another size ... */
        free(more);
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        set_write_time(x, &now); /* ... and another time */
        CHECK(app_load_char(app, CHAR_B, false)); /* B again, read while the file differs */
        CHECK(util_write_bytes(x, orig, len)); /* the file as at the first read: size ... */
        set_write_time(x, &st.ftLastWriteTime); /* ... and time */
        CHECK(app_test_load_char(app, CHAR_A));
        int hits = app_keep_hits(app);
        CHECK(app_test_load_char(app, CHAR_B));
        CHECK_INT_EQ(app_keep_hits(app), hits); /* B was not put when it was left, so this is a load of the files */
        fresh_b = shown_take(app);
        check_shown_is_full(&fresh_b, CHAR_B);
    }
    free(orig);
    free(x);
    free(text_a);
    free(text_b);
    app_test_close(app, &errors);
    if (fresh_b.loaded) {
        App *fresh = open_on(scratch, CHAR_B, &errors);
        if (fresh) {
            Shown now = shown_take(fresh);
            check_same_shown("restore", &fresh_b, &now);
            shown_free(&now);
            app_test_close(fresh, &errors);
        }
    }
    shown_free(&fresh_b);
    release_scratch();
}

/* A kept character keeps its source mirror: the switch back copies nothing and shows the same folder; the entry owns the folder, so
 * dropping the entry removes it. */
static void test_a_kept_character_keeps_its_source_mirror(void)
{
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (!app) return;
    char *mirror_a = util_xstrdup(app->src_stage->mirror);
    CHECK(app_test_load_char(app, CHAR_B));
    CHECK_INT_EQ(char_keep_count(app->keep), 1);
    CHECK(util_file_exists(mirror_a)); /* the entry of A owns it */
    char *mirror_b = util_xstrdup(app->src_stage->mirror);
    CHECK(strcmp(mirror_a, mirror_b) != 0);
    size_t copied = src_stage_files_copied();
    if (app_test_load_char(app, CHAR_A)) {
        CHECK_INT_EQ(app_keep_hits(app), 1);
        CHECK_STR_EQ(app->src_stage->mirror, mirror_a); /* the same folder, used again */
        CHECK_INT_EQ(src_stage_files_copied(), copied); /* and nothing copied for it */
        CHECK(util_file_exists(mirror_b)); /* B's is kept in its turn */
    }
    app_keep_clear(app); /* every entry goes, and the folders with them */
    CHECK(!util_file_exists(mirror_b));
    CHECK(util_file_exists(mirror_a)); /* the shown character's mirror is its own */
    char *mirror_a_again = util_xstrdup(app->src_stage->mirror);
    free(mirror_a);
    free(mirror_b);
    app_test_close(app, &errors);
    CHECK(!util_file_exists(mirror_a_again)); /* closing the editor takes the shown mirror away too */
    free(mirror_a_again);
}

/* A file under the kept mirror is gone (a temp cleaner, a user): the entry is taken but its stage is not current, so a new mirror is
 * copied, the old folder is gone from its name at once, and what is shown is what a load shows. */
static void test_a_damaged_kept_mirror_is_copied_again(void)
{
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (!app) return;
    Shown first = shown_take(app);
    char *mirror_a = util_xstrdup(app->src_stage->mirror);
    CHECK(app_test_load_char(app, CHAR_B));
    char *victim = join(mirror_a, "include/pl0a_def.h");
    CHECK(DeleteFileA(victim));
    free(victim);
    size_t copied = src_stage_files_copied();
    if (app_test_load_char(app, CHAR_A)) {
        CHECK_INT_EQ(app_keep_hits(app), 1); /* the entry was taken */
        CHECK(strcmp(app->src_stage->mirror, mirror_a) != 0); /* its stage was not current: a new folder */
        CHECK(!util_file_exists(mirror_a));
        CHECK(src_stage_files_copied() > copied);
        Shown back = shown_take(app);
        check_same_shown("damaged", &first, &back);
        shown_free(&back);
    }
    char *mirror_now = util_xstrdup(app->src_stage->mirror);
    app_test_close(app, &errors);
    CHECK(!util_file_exists(mirror_now));
    CHECK(src_stage_trash_wait(10000));
    free(mirror_now);
    free(mirror_a);
    shown_free(&first);
}

/* A reload of the shown character (Ctrl+R, Restore: app_load_char with the id on show) shows what the files hold: it is never
 * answered from the store, an entry of that id is dropped, and the instance it replaces is freed, not put. */
static void test_a_reload_of_the_shown_character_is_never_taken_from_the_store(void)
{
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (!app) return;
    Shown first = shown_take(app);
    CHECK(app_test_load_char(app, CHAR_B));
    CHECK(app_test_load_char(app, CHAR_A));
    CHECK_INT_EQ(app_keep_hits(app), 1);
    CHECK_INT_EQ(char_keep_count(app->keep), 1); /* B, put when A was taken */
    /* an entry of the shown id (it cannot arise in a use of the editor: a take removes it): a reload drops it, does not take it */
    InputLog *log = input_log_new();
    char *file = join(scratch, "data\\char_05.c");
    input_log_add_file(log, file);
    free(file);
    char_keep_put(app->keep, CHAR_A, fake_load(), log);
    CHECK_INT_EQ(char_keep_count(app->keep), 2);
    for (int k = 0; k < 2; k++) {
        CHECK(app_load_char(app, CHAR_A, false)); /* Ctrl+R */
        CHECK_INT_EQ(app_keep_hits(app), 1); /* never taken */
        CHECK_INT_EQ(char_keep_count(app->keep), 1); /* the entry of A is gone; the old instance of A was freed, not put */
        Shown again = shown_take(app);
        check_same_shown("reload", &first, &again);
        shown_free(&again);
    }
    CHECK(app_test_load_char(app, CHAR_B));
    CHECK_INT_EQ(app_keep_hits(app), 2); /* B was kept all along */
    shown_free(&first);
    app_test_close(app, &errors);
}

/* The panels keep their widgets across a reload (Ctrl+R), so what a field remembers of the user's last action must go as it
 * does in a fresh field: the red mark of a constant that was typed wrong, and the text a kept field restores on Escape. */
static void test_a_reload_clears_the_marks_and_memory_of_the_kept_fields(void)
{
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (!app) return;
    Shown first = shown_take(app);
    const AppCharField *cf = NULL;
    size_t it = 0;
    const char *key;
    SmapVal v;
    while (!cf && smap_next(&app->char_fields, &it, &key, &v))
        if (((const AppCharField *)v.p)->cnst) cf = v.p;
    CHECK(cf != NULL);
    const AppCharField *wf = walk_field(app);
    CHECK(wf != NULL);
    char *ident = cf ? util_xstrdup(cf->ident) : NULL;
    if (cf && wf) {
        tkc_var_set(app->tk, cf->var, "not a number");
        app_field_commit(cf->field, "enter");
        TKC(app->tk, cf->widget, "instate", "invalid");
        CHECK_STR_EQ(tkc_result(app->tk), "1");
        app_field_focus_in(wf->field); /* the field now remembers its text for Escape */
        CHECK(app_load_char(app, CHAR_A, false)); /* Ctrl+R */
        cf = field_named(app, ident);
        CHECK(cf != NULL);
        if (cf) {
            TKC(app->tk, cf->widget, "instate", "invalid");
            CHECK_STR_EQ(tkc_result(app->tk), "0");
        }
        wf = walk_field(app);
        CHECK(wf != NULL);
        if (wf) CHECK(!app_field_escape(wf->field)); /* a fresh field has no text to put back */
        Shown again = shown_take(app);
        check_same_shown("reload_marks", &first, &again);
        shown_free(&again);
    }
    free(ident);
    shown_free(&first);
    app_test_close(app, &errors);
}

/* The four mirror and reload cases use fresh editors but only read the scratch repository.
 * Compare its sorted names and file states after each case, without following links. */
static void scratch_states(const char *dir, StrBuf *out)
{
    StrList names = util_list_dir(dir, "*");
    for (size_t i = 0; i < names.n; i++) {
        char *path = join(dir, names.v[i]);
        WIN32_FILE_ATTRIBUTE_DATA st;
        if (!GetFileAttributesExA(path, GetFileExInfoStandard, &st) || (st.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
            sb_printf(out, "%s\tunreadable or link\n", path);
        } else if (st.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            sb_printf(out, "%s\tfolder\n", path);
            scratch_states(path, out);
        } else {
            sb_printf(out, "%s\t%lu:%lu\t%08lx%08lx\n", path, st.nFileSizeHigh, st.nFileSizeLow,
                      st.ftLastWriteTime.dwHighDateTime, st.ftLastWriteTime.dwLowDateTime);
        }
        free(path);
    }
    strlist_free(&names);
}

static void test_mirrors_and_reloads(void)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"mirror", test_a_kept_character_keeps_its_source_mirror},
        {"mirror_damaged", test_a_damaged_kept_mirror_is_copied_again},
        {"reload", test_a_reload_of_the_shown_character_is_never_taken_from_the_store},
        {"reload_marks", test_a_reload_clears_the_marks_and_memory_of_the_kept_fields},
    };
    StrBuf before;
    sb_init(&before);
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (!before.len) {
            fresh_scratch("shared");
            scratch_states(scratch, &before);
            CHECK(before.len > 0);
        }
        cases[i].run();
        StrBuf after;
        sb_init(&after);
        scratch_states(scratch, &after);
        bool same = same_dump(cases[i].name, before.s, after.s);
        CHECK(same);
        sb_free(&after);
        if (!same) sb_clear(&before); /* never pass a modified fixture to another case */
    }
    sb_free(&before);
    release_scratch();
}

/* A character that is clean (no unsaved edit, no undo step) whose file the editor wrote is not given back: the Save changed
 * the files its log recorded, and ended every entry's right to be given back (app_keep_clear). */
static void test_a_clean_character_whose_file_the_editor_wrote_is_not_taken(void)
{
    fresh_scratch("clean_saved");
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (app) {
        const AppCharField *f = walk_field(app);
        if (f) {
            int64_t old = 0;
            char value[32];
            CHECK(util_py_int(tkc_var_get(app->tk, f->var), 10, &old));
            snprintf(value, sizeof value, "%lld", (long long)(old == 900 ? 904 : 900));
            tkc_var_set(app->tk, f->var, value);
            app_field_commit(f->field, "enter");
            tkc_update(app->tk);
            CHECK(app_save_all(app));
            app_test_shared_forget_history(app); /* clean: nothing to undo, nothing unsaved */
            CHECK(!app->dirty_src_c);
            CHECK(app_test_load_char(app, CHAR_B));
            CHECK_INT_EQ(char_keep_count(app->keep), 0); /* A was not put: its files are not what its log says */
            CHECK(app_test_load_char(app, CHAR_A));
            CHECK_INT_EQ(app_keep_hits(app), 0);
            const AppCharField *g = walk_field(app);
            if (g) CHECK_STR_EQ(tkc_var_get(app->tk, g->var), value);
        }
        app_test_close(app, &errors);
    }
    release_scratch();
}

/* A file the page-build index scanned changes while every file of the page itself stays as it was: the index's own check says
 * so (the fast path that takes the values as current is not taken), and the character is still given back, its values
 * computed and found equal. */
static void test_a_changed_scanned_file_that_the_page_did_not_read_is_seen(void)
{
    fresh_scratch("scanned");
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (app) {
        Shown first = shown_take(app);
        char *text_a = app->char_log ? gen_stamp_to_text(app->char_log) : NULL; /* no log: the check fails, nothing crashes */
        CHECK(text_a != NULL);
        CHECK(app_test_load_char(app, CHAR_B));
        CHECK(ct_repo_index_reads_current()); /* as the scan saw them */
        if (text_a && !strstr(text_a, "s_pl0e.c")) {
            touch("src\\s_pl0e.c"); /* scanned by the index, a file of B's page, not of A's */
            CHECK(!ct_repo_index_reads_current());
            CHECK(app_test_load_char(app, CHAR_A));
            CHECK_INT_EQ(app_keep_hits(app), 1); /* A's own files are as they were: given back */
            Shown back = shown_take(app);
            check_same_shown("scanned", &first, &back);
            shown_free(&back);
        } else {
            CHECK(false); /* the premise: A's page does not read the source file of B */
        }
        free(text_a);
        shown_free(&first);
        app_test_close(app, &errors);
    }
    release_scratch();
}


/* The text caches of the timing build (gen_build_timing) are cleared by every move preview and filled again while the process runs,
 * so a cache can hold text NEWER than the first state of the file the log records. A character read from such a cache while the
 * file is later put back to its first size and time must not be given back: its content is the newer text. The trace: the file
 * is saved (another size and time), a preview clears the cache, Ctrl+R fills it with the new text, the file is restored (the old
 * size and time, outside the editor's own writes), then another character and back. That load of the other character runs a move
 * preview, which clears the caches again, so the switch back reads the file as restored (the first state, current); then another
 * character, a preview, and back to the character, which is given back: its log and its content are the file's first state, and
 * what it shows is what a fresh load of the scratch repo shows. The newer text never reaches a kept character. */
static void test_a_cache_filled_with_newer_text_does_not_revive_an_older_file_state(void)
{
    fresh_scratch("cache");
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (!app) {
        release_scratch();
        return;
    }
    char *x = join(scratch, "src\\s_pl05.c");
    size_t len = 0;
    unsigned char *orig = util_read_bytes(x, &len);
    WIN32_FILE_ATTRIBUTE_DATA st;
    memset(&st, 0, sizeof st);
    CHECK(orig != NULL && GetFileAttributesExA(x, GetFileExInfoStandard, &st));
    Shown back = {0};
    if (orig) {
        static const char more[] = "\n/* newer text */\n";
        unsigned char *newer = util_xmalloc(len + sizeof more);
        memcpy(newer, orig, len);
        memcpy(newer + len, more, sizeof more - 1);
        CHECK(util_write_bytes(x, newer, len + sizeof more - 1)); /* the Save: S1 */
        free(newer);
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        set_write_time(x, &now);
        gen_build_timing_clear_caches(); /* a move preview */
        CHECK(app_load_char(app, CHAR_A, false)); /* Ctrl+R: the cache is filled with the text of S1 */
        CHECK(util_write_bytes(x, orig, len)); /* the file as at the first read, put back outside the editor */
        set_write_time(x, &st.ftLastWriteTime);
        CHECK(app_test_load_char(app, CHAR_B));
        CHECK_INT_EQ(char_keep_count(app->keep), 0); /* the Ctrl+R read, which holds S1, was not put back */
        CHECK(app_test_load_char(app, CHAR_A)); /* B's load ran a move preview: the cache is empty, the page reads S0 */
        CHECK(app_test_load_char(app, CHAR_B));
        gen_build_timing_clear_caches(); /* a move preview */
        int hits = app_keep_hits(app);
        CHECK(app_test_load_char(app, CHAR_A));
        CHECK_INT_EQ(app_keep_hits(app), hits + 1); /* given back: what it holds is S0, as the disk */
        back = shown_take(app);
        check_shown_is_full(&back, CHAR_A);
    }
    free(orig);
    free(x);
    app_test_close(app, &errors);
    if (back.loaded) {
        App *fresh = open_on(scratch, CHAR_A, &errors);
        if (fresh) {
            Shown now = shown_take(fresh);
            check_same_shown("cache", &back, &now);
            shown_free(&now);
            app_test_close(fresh, &errors);
        }
    }
    shown_free(&back);
    release_scratch();
}

/* The fast path of the take (snapshot_current: the V entries taken as current without being computed) is closed by the check that
 * every file the page-build index scanned is as the scan saw it. A made-up entry whose V value is the reach of `foo` in a made-up
 * root, with the index of that root as the entry's own (idx_gen the current generation): given back while the files are as they
 * were, and not given back once the scanned file defines no `foo` any more (the value would change, and no file of the entry's own
 * list changed). With ct_repo_index_reads_current replaced by true, the second take succeeds. */
static void test_the_fast_path_is_closed_by_the_files_the_index_scanned(void)
{
    char *prev_root = util_xstrdup(calc_root());
    char *root = join(test_tmp(), "switch_fast_root");
    char *src = join(root, "src");
    char *a = join(src, "a.c"), *b = join(src, "b.c");
    remove_tree(root);
    util_mkdirs(src);
    /* the brace on a line of its own: the page-build index reads a definition only so */
    static const char foo_src[] = "void foo(void)\n{\n}\n", bar_src[] = "void bar(void)\n{\n}\n", foo2_src[] = "void foo2(void)\n{\n}\n";
    CHECK(util_write_bytes(a, foo_src, strlen(foo_src)));
    CHECK(util_write_bytes(b, bar_src, strlen(bar_src)));
    calc_root_set(root);
    CharKeep *keep = char_keep_new(4);
    for (int id = 1; id <= 2; id++) {
        InputLog *log = input_log_new();
        CtReach reach;
        input_log_push(log);
        bool found = ct_repo_touches("foo", &reach); /* the page-build index of the root; the V entry goes to the log */
        input_log_pop();
        CHECK(found);
        NavLoad *ld = fake_load();
        ld->idx_gen = ct_repo_index_generation();
        CHECK(ld->idx_gen != 0);
        char_keep_put(keep, id, ld, log);
    }
    CHECK_INT_EQ(char_keep_count(keep), 2);
    NavLoad out;
    CHECK(char_keep_take(keep, 1, &out)); /* as the scan saw the files: given back (the fast path) */
    NavLoad *again = util_xmalloc(sizeof *again);
    *again = out;
    nav_load_free(again);
    CHECK(util_write_bytes(a, foo2_src, strlen(foo2_src))); /* no `foo` in the scanned tree: the V value would be another */
    CHECK(!char_keep_take(keep, 2, &out)); /* not given back */
    CHECK_INT_EQ(char_keep_count(keep), 0);
    char_keep_free(keep);
    calc_root_set(prev_root);
    remove_tree(root);
    free(b);
    free(a);
    free(src);
    free(root);
    free(prev_root);
}

/* The text caches of the timing build are emptied when the editor writes the repository (app_keep_clear, called by the Save): a
 * Save that follows a change of a file a cache holds must be followed by reads of the file as it is. The super freeze length is
 * read from src/hyper_ef.c and cached; the file is changed by hand, then the editor saves (a real in-editor write), and the length
 * is asked again: it is the new one. Without gen_build_timing_clear_caches in app_keep_clear the cached length comes back. */
static void test_a_save_empties_the_timing_caches(void)
{
    fresh_scratch("clearcache");
    int errors = 0;
    App *app = open_on(scratch, CHAR_A, &errors);
    if (app) {
        char *hf = join(scratch, "src\\hyper_ef.c");
        char *err = NULL;
        int64_t before = 0, after = 0;
        CHECK(gen_build_super_freeze_ticks(scratch, &before, &err)); /* fills the cache */
        free(err);
        err = NULL;
        char *text = util_read_text(hf);
        char *at = text ? strstr(text, "hyper_ef_nml_init") : NULL;
        at = at ? strstr(at, "timer0") : NULL;
        at = at ? strchr(at, '=') : NULL;
        CHECK(at != NULL);
        if (at) {
            at++;
            while (*at == ' ' || *at == '\t') at++;
            char *end = at;
            while (*end >= '0' && *end <= '9') end++;
            char num[32];
            snprintf(num, sizeof num, "%lld", (long long)before + 6); /* the length is timer0 + 1: the new timer0 is before + 6, the new length before + 7 */
            size_t head = (size_t)(at - text), tail = strlen(end);
            char *changed = util_xmalloc(head + strlen(num) + tail + 1);
            memcpy(changed, text, head);
            strcpy(changed + head, num);
            strcpy(changed + head + strlen(num), end);
            CHECK(util_write_bytes(hf, changed, strlen(changed)));
            free(changed);
            const AppCharField *f = walk_field(app);
            if (f) {
                int64_t old = 0;
                char value[32];
                CHECK(util_py_int(tkc_var_get(app->tk, f->var), 10, &old));
                snprintf(value, sizeof value, "%lld", (long long)(old == 900 ? 904 : 900));
                tkc_var_set(app->tk, f->var, value);
                app_field_commit(f->field, "enter");
                tkc_update(app->tk);
                CHECK(app_save_all(app)); /* the editor writes the repository */
            }
            CHECK(gen_build_super_freeze_ticks(scratch, &after, &err));
            free(err);
            CHECK_INT_EQ((long long)after, (long long)before + 7); /* the length of the file as it is, not the cached one */
        }
        free(text);
        free(hf);
        app_test_close(app, &errors);
    }
    release_scratch();
}


void suite_switch(void)
{
    char pool_name[64];
    snprintf(pool_name, sizeof pool_name, "switch_inputs_%lu", (unsigned long)GetCurrentProcessId());
    char *pool_path = join(test_tmp(), pool_name);
    remove_below(pool_path); /* a pool left by an earlier process of the same id (no check: the path is test_tmp()'s own) */
    if (CreateDirectoryA(pool_path, NULL)) input_pool = pool_path;
    char *outer_env = keep_env_save(); /* room for the few characters a case keeps, whatever the shared editor set */
    CHECK(_putenv("MVC2_EDITOR_KEEP=8") == 0);
    test_a_switch_back_shows_what_a_load_shows();
    test_a_saved_field_shows_after_a_switch_back_as_in_a_fresh_load();
    test_an_edited_character_is_not_kept();
    test_a_changed_file_makes_the_kept_character_stale();
    test_the_store_keeps_at_most_max_characters();
    test_store_rules();
    test_a_file_put_back_to_its_first_state_does_not_revive_a_character_read_meanwhile();
    test_mirrors_and_reloads();
    test_a_clean_character_whose_file_the_editor_wrote_is_not_taken();
    test_a_changed_scanned_file_that_the_page_did_not_read_is_seen();
    test_a_cache_filled_with_newer_text_does_not_revive_an_older_file_state();
    test_the_fast_path_is_closed_by_the_files_the_index_scanned();
    test_a_save_empties_the_timing_caches();
    input_pool = NULL;
    remove_below(pool_path);
    free(pool_path);
    keep_env_restore(outer_env);
}
