#include "gen_page.h"

#include <stdio.h>
#include <string.h>

#include "frame_data.h"
#include "gen_stamp.h"
#include "src_regions.h"

#include <windows.h> /* last: it defines names the project headers use */

GenOutputs gen_outputs_under(const char *root)
{
    return (GenOutputs){
        .ml_dir = util_path_join(root, "ports/port/dist/movelists"),
        .docs_dir = util_path_join(root, "docs/movelists"),
        .jobs = util_path_join(root, "tools/movelist_measure_jobs"),
        .measured = util_path_join(root, "tools/movelist_measured"),
    };
}

void gen_outputs_free(GenOutputs *outs)
{
    free(outs->ml_dir);
    free(outs->docs_dir);
    free(outs->jobs);
    free(outs->measured);
    *outs = (GenOutputs){0};
}

char *gen_outputs_char_file(const char *folder, int64_t id, const char *ext)
{
    char hex[24];
    gen_page_format_id(id, hex);
    StrBuf name;
    sb_init(&name);
    sb_printf(&name, "char_%s%s", hex, ext);
    char *path = util_path_join(folder, name.s);
    sb_free(&name);
    return path;
}

GenCharIds gen_outputs_char_files(const char *folder, const char *ext)
{
    GenCharIds ids = {0};
    StrBuf pattern;
    sb_init(&pattern);
    sb_printf(&pattern, "char_??%s", ext);
    StrList names = util_list_dir(folder, pattern.s);
    sb_free(&pattern);
    for (size_t i = 0; i < names.n; i++) {
        const char *name = names.v[i];
        if (strlen(name) != 7 + strlen(ext) || strncmp(name, "char_", 5) ||
            strspn(name + 5, "0123456789abcdef") != 2 || strcmp(name + 7, ext)) continue;
        char *path = util_path_join(folder, name);
        DWORD attrs = GetFileAttributesA(path);
        free(path);
        if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) continue;
        char hex[] = {name[5], name[6], '\0'};
        int64_t id;
        if (util_py_int(hex, 16, &id)) VEC_PUSH(&ids, id);
    }
    strlist_free(&names);
    return ids;
}

void gen_outputs_write_text(const char *path, const char *text)
{
    const char *slash = NULL;
    for (const char *p = path; *p; p++) {
        if (*p == '/' || *p == '\\') slash = p;
    }
    if (slash && slash != path) {
        char *dir = util_xstrndup(path, (size_t)(slash - path));
        if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
        free(dir);
    }
    if (!util_write_bytes(path, text, strlen(text))) util_die("cannot write %s", path);
}

/* Writes text at path and, with a log pushed, notes the file in it (a build depends on what it wrote: an output changed or
 * removed by something else makes the build stale). */
static void write_and_free(char *path, char *text)
{
    gen_outputs_write_text(path, text);
    input_log_note_written(path);
    free(text);
    free(path);
}

static bool includes_page(const GenPages *pages, int64_t id)
{
    for (size_t i = 0; i < pages->n; i++) if (pages->v[i].char_id == id) return true;
    return false;
}

void gen_outputs_write_all_logged(const GenPages *pages, const GenOutputs *outs, bool subset, InputLog *const *logs)
{
    for (size_t i = 0; i < pages->n; i++) {
        const GenCharPage *page = &pages->v[i];
        if (logs && logs[i]) input_log_push(logs[i]);
        write_and_free(gen_outputs_char_file(outs->ml_dir, page->char_id, ".ml"), gen_render_ml(page));
        char *slug = gen_page_slug(page);
        StrBuf suffix;
        sb_init(&suffix);
        sb_printf(&suffix, "_%s.txt", slug);
        write_and_free(gen_outputs_char_file(outs->docs_dir, page->char_id, suffix.s), gen_render_txt(page));
        sb_free(&suffix);
        free(slug);
        write_and_free(gen_outputs_char_file(outs->jobs, page->char_id, ".txt"), gen_render_jobs(page));
        if (logs && logs[i]) input_log_pop();
    }
    char *index = util_path_join(outs->docs_dir, "INDEX.md");
    char *previous = NULL;
    if (subset && util_file_exists(index)) {
        previous = util_read_text(index);
        if (!previous) util_die("cannot read %s", index);
    } else if (!subset) {
        GenCharIds old = gen_outputs_char_files(outs->jobs, ".txt");
        for (size_t i = 0; i < old.n; i++) {
            if (includes_page(pages, old.v[i])) continue;
            char *path = gen_outputs_char_file(outs->jobs, old.v[i], ".txt");
            if (remove(path)) util_die("cannot remove %s", path);
            free(path);
        }
        VEC_FREE(&old);
    }
    write_and_free(index, gen_render_index(pages, previous));
    free(previous);
}

void gen_outputs_write_all(const GenPages *pages, const GenOutputs *outs, bool subset)
{
    gen_outputs_write_all_logged(pages, outs, subset, NULL);
}

PyJson *gen_outputs_read_mismatches(const char *folder)
{
    PyJson *out = pyjson_new_array();
    GenCharIds ids = gen_outputs_char_files(folder, ".json");
    for (size_t i = 0; i < ids.n; i++) {
        char *path = gen_outputs_char_file(folder, ids.v[i], ".json");
        char *text = util_read_text(path);
        if (!text) util_die("cannot read %s", path);
        PyJson *data = pyjson_loads(text, strlen(text), NULL);
        if (data && pyjson_type(data) == PYJSON_ARRAY) {
            for (size_t j = 0; j < pyjson_arr_len(data); j++)
                pyjson_arr_append(out, pyjson_copy(pyjson_arr_get(data, j)));
        }
        pyjson_free(data);
        free(text);
        free(path);
    }
    VEC_FREE(&ids);
    return out;
}

static bool requested(const GenCharIds *chars, int64_t id)
{
    if (!chars) return true;
    for (size_t i = 0; i < chars->n; i++) if (chars->v[i] == id) return true;
    return false;
}

static void remove_stale_reports(const char *folder, const PyJson *files, const GenCharIds *chars,
                                 const char *ext)
{
    GenCharIds existing = gen_outputs_char_files(folder, ext);
    for (size_t i = 0; i < existing.n; i++) {
        int64_t id = existing.v[i];
        if (!requested(chars, id)) continue;
        char hex[24], name[40];
        gen_page_format_id(id, hex);
        snprintf(name, sizeof name, "char_%s%s", hex, ext);
        if (pyjson_obj_get(files, name)) continue;
        char *path = util_path_join(folder, name);
        if (remove(path)) util_die("cannot remove %s", path);
        free(path);
    }
    VEC_FREE(&existing);
}

void gen_outputs_write_mismatches(const char *folder, const PyJson *entries, const GenCharIds *chars)
{
    PyJson *shown = NULL;
    if (chars) {
        PyJson *previous = gen_outputs_read_mismatches(folder);
        shown = gen_merge_mismatches(entries, previous, chars);
        pyjson_free(previous);
    }
    PyJson *files = gen_render_mismatch_files(shown ? shown : entries);
    remove_stale_reports(folder, files, chars, ".json");
    remove_stale_reports(folder, files, chars, ".md");
    for (size_t i = 0; i < pyjson_obj_len(files); i++) {
        const char *name = pyjson_obj_key(files, i);
        if (chars && strcmp(name, "INDEX.md")) {
            char key[] = {name[5], name[6], '\0'};
            int64_t id;
            if (!util_py_int(key, 16, &id) || !requested(chars, id)) continue;
        }
        char *path = util_path_join(folder, name);
        gen_outputs_write_text(path, pyjson_get_str(pyjson_obj_val(files, i)));
        free(path);
    }
    pyjson_free(files);
    pyjson_free(shown);
}

char *gen_outputs_stamp_path(const char *out_root, int64_t id)
{
    char *folder = util_path_join(out_root, "tools/movelist_stamps"), *path = gen_outputs_char_file(folder, id, ".txt");
    free(folder);
    return path;
}

/* True when the stamp text lists the file at path as an F entry (a stamp made for another repository root or disc folder lacks these
 * two). A plain search of the lines: a malformed stamp is not current in gen_stamp_text_current, which the caller checks too. */
static bool stamp_lists(const char *text, const char *path)
{
    char *norm = input_log_normalize(path), *want = util_xmalloc(strlen(norm) + 4);
    bool found = false;
    sprintf(want, "F\t%s\t", norm);
    for (const char *line = text; *line && !found;) {
        found = !strncmp(line, want, strlen(want));
        line = strchr(line, '\n');
        if (!line) break;
        line++;
    }
    free(want);
    free(norm);
    return found;
}

/* ml is the character's .ml under the out-root being checked: a stamp copied from another out-root lists that one's outputs, not this. */
static bool stamp_ok(const char *stamp, const char *bounce, const char *dat, const char *exe, const char *ml)
{
    bool was = input_log_suspend(true), ok = false;
    char *text = util_read_text(stamp);
    if (text)
        ok = stamp_lists(text, bounce) && stamp_lists(text, dat) && stamp_lists(text, exe) && stamp_lists(text, ml) &&
             gen_stamp_text_current(text);
    free(text);
    input_log_suspend(was);
    return ok;
}

char *gen_outputs_canonical_path(const char *path)
{
    /* no access asked: the handle is only for its name; backup semantics would let a folder open too */
    HANDLE h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    /* a buffer of the longest path Windows gives: the ANSI call's size query answers the length without the terminating NUL,
     * the same number a buffer one byte too small gets, so the size is not asked first */
    const DWORD cap = 32768;
    char *out = util_xmalloc(cap);
    DWORD got = GetFinalPathNameByHandleA(h, out, cap, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (got == 0 || got >= cap) {
        free(out);
        out = NULL;
    }
    CloseHandle(h);
    if (!out) return NULL;
    if (!strncmp(out, "\\\\?\\UNC\\", 8)) memmove(out + 2, out + 8, strlen(out + 8) + 1); /* \\?\UNC\server\share -> \\server\share */
    else if (!strncmp(out, "\\\\?\\", 4)) memmove(out, out + 4, strlen(out + 4) + 1);
    return out;
}

bool gen_outputs_exe_path(char *out, size_t cap)
{
    if (!input_log_exe_path(out, cap)) return false;
    char *canon = gen_outputs_canonical_path(out);
    bool ok = true;
    if (canon) {
        ok = strlen(canon) < cap;
        if (ok) strcpy(out, canon);
        free(canon);
    }
    return ok;
}

char *gen_outputs_shared_stamp_path(const char *out_root)
{
    return util_path_join(out_root, "tools/movelist_stamps/shared.txt");
}

static void shared_outputs(const char *out_root, char **index, char **reports)
{
    *index = util_path_join(out_root, "docs/movelists/INDEX.md");
    *reports = util_path_join(out_root, "docs/movelists/mismatches/INDEX.md");
}

bool gen_outputs_shared_current(const char *out_root)
{
    char *stamp = gen_outputs_shared_stamp_path(out_root), *index, *reports, *text;
    bool was = input_log_suspend(true), ok = false;
    shared_outputs(out_root, &index, &reports);
    text = util_read_text(stamp);
    /* the stamp must name this out-root's files: one copied from another out-root vouches for those */
    if (text) ok = stamp_lists(text, index) && stamp_lists(text, reports) && gen_stamp_text_current(text);
    free(text);
    free(reports);
    free(index);
    free(stamp);
    input_log_suspend(was);
    return ok;
}

bool gen_outputs_shared_stamp_put(const char *out_root, bool trusted)
{
    char *stamp = gen_outputs_shared_stamp_path(out_root), *index, *reports;
    bool ok = true;
    shared_outputs(out_root, &index, &reports);
    if (trusted) {
        InputLog *log = input_log_new();
        input_log_add_file(log, index); /* the state now: what this run wrote, or a report index it left (missing included) */
        input_log_add_file(log, reports);
        ok = gen_stamp_write(stamp, log);
        input_log_free(log);
    } else {
        remove(stamp);
    }
    free(reports);
    free(index);
    free(stamp);
    return ok;
}

static int cmp_id(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

GenCharIds gen_outputs_all_chars(void)
{
    GenCharIds ids = gen_page_parse_chars(getenv("MVC2_GEN_TEST_ALL")); /* never set outside the tests; empty or unset: the 59 */
    size_t n = 0;
    qsort(ids.v, ids.n, sizeof *ids.v, cmp_id);
    for (size_t i = 0; i < ids.n; i++)
        if (!n || ids.v[n - 1] != ids.v[i]) ids.v[n++] = ids.v[i];
    ids.n = n;
    return ids;
}

GenCharIds gen_outputs_changed_chars(const char *out_root, const char *repo_root, const char *disc, const char *exe,
                                     const GenCharIds *extra)
{
    char *own = util_xmalloc(32768); /* the longest path Windows gives */
    GenCharIds out = {0}, cast = gen_outputs_all_chars();
    char *index = util_path_join(out_root, "docs/movelists/INDEX.md"), *bounce = util_path_join(repo_root, src_region_path(SRC_REGION_BOUNCE_RULES));
    char *disc_dir = disc && *disc ? util_xstrdup(disc) : frame_data_default_disc_dir(repo_root);
    char *dat = frame_data_pl_dat_path(0, disc_dir); /* the first read of every build: the reference damage */
    char *ml_dir = util_path_join(out_root, "ports/port/dist/movelists");
    char *canon = NULL;
    bool all;
    if (!exe) {
        if (!gen_outputs_exe_path(own, 32768)) util_die("gen_outputs_changed_chars: cannot get the path of this program");
        exe = own;
    } else if ((canon = gen_outputs_canonical_path(exe)) != NULL) {
        exe = canon; /* the stamps list the canonical path; a program that does not exist keeps its spelling and matches none */
    }
    /* nothing is written while the stamps are checked: a file, a folder listing or a value that several stamps hold is looked at once */
    input_log_check_run_begin();
    all = !util_file_exists(index) || !gen_outputs_shared_current(out_root);
    for (size_t c = 0; c < cast.n; c++) {
        int64_t id = cast.v[c];
        bool take = all;
        for (size_t i = 0; i < (extra ? extra->n : 0) && !take; i++) take = extra->v[i] == id;
        if (!take) {
            char *stamp = gen_outputs_stamp_path(out_root, id), *ml = gen_outputs_char_file(ml_dir, id, ".ml");
            take = !stamp_ok(stamp, bounce, dat, exe, ml);
            free(ml);
            free(stamp);
        }
        if (take) VEC_PUSH(&out, id);
    }
    input_log_check_run_end();
    /* an id beyond the 59 (not a character of the game) is built as asked */
    for (size_t i = 0; extra && i < extra->n; i++) {
        bool seen = false;
        for (size_t j = 0; j < out.n && !seen; j++) seen = out.v[j] == extra->v[i];
        if (!seen) VEC_PUSH(&out, extra->v[i]);
    }
    gen_stamp_check_spans_note();
    VEC_FREE(&cast);
    free(canon);
    free(own);
    free(ml_dir);
    free(dat);
    free(disc_dir);
    free(bounce);
    free(index);
    return out;
}
