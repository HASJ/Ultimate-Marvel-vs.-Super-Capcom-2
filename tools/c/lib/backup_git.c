/* backup_git.c: BackupManager of backup_git.py (the original baselines, the snapshots, their manifests, the list and the
 * restore). See backup_git.h. The git helper and the rebuild are in backup_git_git.c, the paths and the file system in
 * backup_git_fs.c. */
#include "backup_git.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "backup_git_priv.h"
#include "constants.h"
#include "pyre.h"
#include "sha256.h"
#include "src_regions.h"

/* ---- small helpers ---- */

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);

static char *fmt(const char *f, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb.s;
}

/* f"{v:02x}" (or 02X): a negative value prints its sign before the digits, and the width counts the sign. */
static char *hex02(int64_t v, bool upper)
{
    char digits[32];
    unsigned long long a = v < 0 ? (unsigned long long)0 - (unsigned long long)v : (unsigned long long)v;
    snprintf(digits, sizeof digits, upper ? "%llX" : "%llx", a);
    if (v < 0) return fmt("-%s", digits);
    return fmt("%s%s", strlen(digits) < 2 ? "0" : "", digits);
}

static void now_tm(const BackupGitManager *m, struct tm *t)
{
    if (m->clock) {
        m->clock(t, m->clock_ctx);
    } else {
        time_t now = time(NULL);
        struct tm *lt = localtime(&now);
        *t = *lt;
    }
}

static bool json_is_str(const PyJson *v, const char *s, size_t n)
{
    return pyjson_type(v) == PYJSON_STRING && pyjson_get_strlen(v) == n && memcmp(pyjson_get_str(v), s, n) == 0;
}

static bool arr_has_str(const PyJson *arr, const char *s, size_t n)
{
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) {
        if (json_is_str(pyjson_arr_get(arr, i), s, n)) return true;
    }
    return false;
}

/* A pyjson error that the Python would not have: a number beyond int64 or a lone surrogate. */
static bool loads_not_ported(const char *msg)
{
    return util_startswith(msg, "Number out of int64 range") || util_startswith(msg, "Lone surrogate");
}

/* Path equality on Windows: str(path).lower() of both. */
static bool path_eq(const char *a, const char *b)
{
    char *na = backup_git_path_norm(a), *nb = backup_git_path_norm(b), *la = bg_lower(na), *lb = bg_lower(nb);
    bool eq = strcmp(la, lb) == 0;
    free(na);
    free(nb);
    free(la);
    free(lb);
    return eq;
}

/* p.resolve().relative_to(root.resolve()).as_posix(), or NULL with a ValueError. */
static char *rel_to_root(const char *path, const char *root, BackupGitErr *err)
{
    char *rp = bg_resolve(path), *rr = bg_resolve(root);
    BgPath a, b;
    bool ok;
    char *rel = NULL;
    bg_path_parse(rp, &a);
    bg_path_parse(rr, &b);
    {
        char *x1 = fmt("%s%s", a.drv, a.root), *x2 = fmt("%s%s", b.drv, b.root);
        char *l1 = bg_lower(x1), *l2 = bg_lower(x2);
        ok = strcmp(l1, l2) == 0 && b.tail.n <= a.tail.n;
        free(x1);
        free(x2);
        free(l1);
        free(l2);
    }
    for (size_t i = 0; ok && i < b.tail.n; i++) {
        char *l1 = bg_lower(a.tail.v[i]), *l2 = bg_lower(b.tail.v[i]);
        ok = strcmp(l1, l2) == 0;
        free(l1);
        free(l2);
    }
    if (ok) {
        StrBuf sb;
        sb_init(&sb);
        for (size_t i = b.tail.n; i < a.tail.n; i++) {
            if (i > b.tail.n) sb_putc(&sb, '/');
            sb_puts(&sb, a.tail.v[i]);
        }
        if (sb.len == 0) sb_putc(&sb, '.');
        rel = sb.s;
    } else {
        StrBuf sb;
        sb_init(&sb);
        bg_repr_str(&sb, rp, strlen(rp));
        sb_puts(&sb, " is not in the subpath of ");
        bg_repr_str(&sb, rr, strlen(rr));
        bg_err_set(err, "ValueError", true, "%s", sb.s);
        sb_free(&sb);
    }
    bg_path_free(&a);
    bg_path_free(&b);
    free(rp);
    free(rr);
    return rel;
}

/* dict(x) for the "sha256" value of an old manifest. True with *out set when it gives a dict; false when Python's dict()
 * raises (the caller keeps {}); *not_ported when it would give keys that are not strings. */
static bool dict_of(const PyJson *x, PyJson **out, bool *not_ported)
{
    size_t n;
    PyJson *keys, *vals, *d;
    bool all_str = true;
    *not_ported = false;
    switch (pyjson_type(x)) {
    case PYJSON_OBJECT:
        *out = pyjson_copy(x);
        return true;
    case PYJSON_STRING:
        if (pyjson_get_strlen(x) == 0) {
            *out = pyjson_new_object();
            return true;
        }
        return false; /* each element has length 1 */
    case PYJSON_ARRAY:
        break;
    default:
        return false; /* not iterable */
    }
    n = pyjson_arr_len(x);
    keys = pyjson_new_array();
    vals = pyjson_new_array();
    for (size_t i = 0; i < n; i++) {
        const PyJson *e = pyjson_arr_get(x, i);
        PyJson *k = NULL, *v = NULL;
        if (pyjson_type(e) == PYJSON_ARRAY && pyjson_arr_len(e) == 2) {
            k = pyjson_copy(pyjson_arr_get(e, 0));
            v = pyjson_copy(pyjson_arr_get(e, 1));
        } else if (pyjson_type(e) == PYJSON_STRING && pyjson_get_strlen(e) > 0) {
            /* a string of exactly two code points (a NUL counts as one) */
            const char *s = pyjson_get_str(e);
            size_t len = pyjson_get_strlen(e), cut = s[0] ? bg_uoffset(s, 1) : 1, end;
            if (cut >= len) goto not_pair;
            end = cut + (s[cut] ? bg_uoffset(s + cut, 1) : 1);
            if (end != len) goto not_pair;
            k = pyjson_new_string(s, cut);
            v = pyjson_new_string(s + cut, len - cut);
        } else if (pyjson_type(e) == PYJSON_OBJECT && pyjson_obj_len(e) == 2) {
            k = pyjson_new_string(pyjson_obj_key(e, 0), pyjson_obj_keylen(e, 0));
            v = pyjson_new_string(pyjson_obj_key(e, 1), pyjson_obj_keylen(e, 1));
        } else {
        not_pair:
            pyjson_free(keys);
            pyjson_free(vals);
            return false; /* not a pair: dict() raises */
        }
        if (pyjson_type(k) == PYJSON_ARRAY || pyjson_type(k) == PYJSON_OBJECT) {
            pyjson_free(k);
            pyjson_free(v);
            pyjson_free(keys);
            pyjson_free(vals);
            return false; /* unhashable */
        }
        if (pyjson_type(k) != PYJSON_STRING) all_str = false;
        pyjson_arr_append(keys, k);
        pyjson_arr_append(vals, v);
    }
    if (!all_str) {
        pyjson_free(keys);
        pyjson_free(vals);
        *not_ported = true;
        return false;
    }
    d = pyjson_new_object();
    for (size_t i = 0; i < n; i++) {
        const PyJson *k = pyjson_arr_get(keys, i);
        pyjson_obj_set_n(d, pyjson_get_str(k), pyjson_get_strlen(k), pyjson_copy(pyjson_arr_get(vals, i)));
    }
    pyjson_free(keys);
    pyjson_free(vals);
    *out = d;
    return true;
}

typedef struct {
    const char *key;
    size_t len;
} KeyRef;

static int cmp_keyref(const void *a, const void *b)
{
    const KeyRef *x = a, *y = b;
    size_t n = x->len < y->len ? x->len : y->len;
    int c = memcmp(x->key, y->key, n);
    if (c) return c;
    return x->len < y->len ? -1 : x->len > y->len ? 1 : 0;
}

static void info_init(BackupGitInfo *i)
{
    memset(i, 0, sizeof *i);
}

/* ---- the manager ---- */

void backup_git_manager_init(BackupGitManager *m, const char *repo_root)
{
    char *b;
    memset(m, 0, sizeof *m);
    m->repo_root = backup_git_path_norm(repo_root);
    b = backup_git_path_join(m->repo_root, "backups");
    m->backup_root = backup_git_path_join(b, "move_editor");
    free(b);
    m->original_dir = backup_git_path_join(m->backup_root, "original");
    m->snapshots_dir = backup_git_path_join(m->backup_root, "snapshots");
}

void backup_git_manager_free(BackupGitManager *m)
{
    free(m->repo_root);
    free(m->backup_root);
    free(m->original_dir);
    free(m->snapshots_dir);
    memset(m, 0, sizeof *m);
}

void backup_git_info_free(BackupGitInfo *i)
{
    if (!i) return;
    free(i->backup_dir);
    free(i->kind);
    free(i->timestamp);
    free(i->label);
    free(i->summary);
    pyjson_free(i->char_id);
    pyjson_free(i->files);
    info_init(i);
}

void backup_git_info_list_free(BackupGitInfoList *l)
{
    for (size_t i = 0; i < l->n; i++) backup_git_info_free(&l->v[i]);
    VEC_FREE(l);
}

StrList backup_git_default_char_files(const BackupGitManager *m, int64_t char_id)
{
    char *hx = hex02(char_id, false), *HX = hex02(char_id, true);
    char *rel[6 + SRC_FILE_COUNT];
    StrList out = {0};
    rel[0] = fmt("ports/build-dist/disc/PL%s_DAT.BIN", HX);
    rel[1] = fmt("data/char_%s.c", hx);
    rel[2] = fmt("data/frame_box%s.c", hx);
    rel[3] = fmt("data/hit_%s.c", hx);
    rel[4] = fmt("data/hit_dt%s.c", hx);
    rel[5] = fmt("src/s_pl%s.c", hx);
    /* the game source files that hold the rule tables (src_regions.h), in Save's order: pl_act, pl_bounce, pl_com, pl_pds */
    for (int f = 0; f < SRC_FILE_COUNT; f++) rel[6 + f] = util_xstrdup(src_files[f].slash);
    for (int i = 0; i < 6 + SRC_FILE_COUNT; i++) {
        char *p = backup_git_path_join(m->repo_root, rel[i]);
        if (bg_exists(p)) {
            VEC_PUSH(&out, p);
        } else {
            free(p);
        }
        free(rel[i]);
    }
    free(hx);
    free(HX);
    return out;
}

/* _copy_with_manifest. char_id is the manifest's value (NULL for None). */
static bool copy_with_manifest(const BackupGitManager *m, const char *dest_dir, const StrList *files, const char *kind,
                               const PyJson *char_id, const char *label, const char *summary, bool overwrite,
                               BackupGitInfo *out, BackupGitErr *err)
{
    char *files_root = backup_git_path_join(dest_dir, "files");
    char *manifest_path = backup_git_path_join(dest_dir, "manifest.json");
    PyJson *rel_list = pyjson_new_array(), *hashes = pyjson_new_object(), *manifest;
    char ts[64], *text;
    struct tm t;
    bool ok = false;

    if (!bg_mkdirs(files_root, err)) goto done;
    if (!overwrite && bg_exists(manifest_path)) {
        BackupGitErr e2 = {0};
        char *old_text = bg_read_text(manifest_path, &e2);
        backup_git_err_free(&e2);
        if (old_text) {
            char *jerr = NULL;
            PyJson *old = pyjson_loads(old_text, strlen(old_text), &jerr);
            if (!old && jerr && loads_not_ported(jerr)) {
                bg_err_set(err, "NotImplementedError", false, "%s: %s", manifest_path, jerr);
                free(jerr);
                free(old_text);
                goto done;
            }
            free(jerr);
            if (old && pyjson_type(old) == PYJSON_OBJECT) {
                const PyJson *sha = pyjson_obj_get(old, "sha256");
                PyJson *d = NULL;
                bool not_ported = false;
                if (!sha) {
                    /* old.get("sha256", {}) */
                } else if (dict_of(sha, &d, &not_ported)) {
                    pyjson_free(hashes);
                    hashes = d;
                } else if (not_ported) {
                    bg_err_set(err, "NotImplementedError", false,
                               "%s: \"sha256\" holds pairs whose keys are not strings", manifest_path);
                    pyjson_free(old);
                    free(old_text);
                    goto done;
                }
            }
            pyjson_free(old);
            free(old_text);
        }
    }

    for (size_t i = 0; i < files->n; i++) {
        const char *p = files->v[i];
        char *rel, *dst, *parent;
        char hex[65];
        unsigned long werr = 0;
        if (!bg_exists(p)) continue;
        rel = rel_to_root(p, m->repo_root, err);
        if (!rel) goto done;
        dst = backup_git_path_join(files_root, rel);
        parent = bg_parent(dst);
        if (!bg_mkdirs(parent, err)) {
            free(parent);
            free(dst);
            free(rel);
            goto done;
        }
        free(parent);
        if ((overwrite || !bg_exists(dst)) && !bg_copy2(p, dst, err)) {
            free(dst);
            free(rel);
            goto done;
        }
        if (!sha256_file(dst, hex, &werr)) {
            bg_err_os(err, werr, "open failed", dst);
            free(dst);
            free(rel);
            goto done;
        }
        pyjson_obj_set(hashes, rel, pyjson_new_cstr(hex));
        if (!arr_has_str(rel_list, rel, strlen(rel))) pyjson_arr_append(rel_list, pyjson_new_cstr(rel));
        free(dst);
        free(rel);
    }

    if (!overwrite) {
        size_t n = pyjson_obj_len(hashes);
        KeyRef *keys = util_xcalloc(n ? n : 1, sizeof *keys);
        for (size_t i = 0; i < n; i++) {
            keys[i].key = pyjson_obj_key(hashes, i);
            keys[i].len = pyjson_obj_keylen(hashes, i);
        }
        qsort(keys, n, sizeof *keys, cmp_keyref);
        for (size_t i = 0; i < n; i++) {
            if (!arr_has_str(rel_list, keys[i].key, keys[i].len))
                pyjson_arr_append(rel_list, pyjson_new_string(keys[i].key, keys[i].len));
        }
        free(keys);
    }

    now_tm(m, &t);
    snprintf(ts, sizeof ts, "%04d-%02d-%02d %02d:%02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min,
             t.tm_sec);
    manifest = pyjson_new_object();
    pyjson_obj_set(manifest, "kind", pyjson_new_cstr(kind));
    pyjson_obj_set(manifest, "timestamp", pyjson_new_cstr(ts));
    pyjson_obj_set(manifest, "char_id", char_id ? pyjson_copy(char_id) : pyjson_new_null());
    pyjson_obj_set(manifest, "label", pyjson_new_cstr(label));
    pyjson_obj_set(manifest, "summary", pyjson_new_cstr(summary));
    pyjson_obj_set(manifest, "files", pyjson_copy(rel_list));
    pyjson_obj_set(manifest, "sha256", hashes);
    hashes = NULL;
    text = pyjson_dumps(manifest, 2, false, true);
    pyjson_free(manifest);
    ok = bg_write_text(manifest_path, text, err);
    free(text);
    if (ok) {
        info_init(out);
        out->backup_dir = util_xstrdup(dest_dir);
        out->kind = util_xstrdup(kind);
        out->timestamp = util_xstrdup(ts);
        out->char_id = char_id ? pyjson_copy(char_id) : pyjson_new_null();
        out->label = util_xstrdup(label);
        out->summary = util_xstrdup(summary);
        out->files = rel_list;
        rel_list = NULL;
    }
done:
    pyjson_free(rel_list);
    pyjson_free(hashes);
    free(files_root);
    free(manifest_path);
    return ok;
}

/* The int of a manifest's char_id for the format code x, as f"{char_id:02x}" takes it, or false with the Python's
 * exception. NULL or null is None (*set false). */
static bool char_of(const PyJson *v, bool *set, int64_t *id, BackupGitErr *err)
{
    *set = false;
    if (!v || pyjson_type(v) == PYJSON_NULL) return true;
    switch (pyjson_type(v)) {
    case PYJSON_INT:
        *set = true;
        *id = pyjson_get_int(v);
        return true;
    case PYJSON_BOOL:
        *set = true;
        *id = pyjson_get_bool(v) ? 1 : 0;
        return true;
    case PYJSON_STRING:
    case PYJSON_FLOAT:
        bg_err_set(err, "ValueError", true, "Unknown format code 'x' for object of type '%s'", bg_py_type(v));
        return false;
    default:
        bg_err_set(err, "TypeError", true, "unsupported format string passed to %s.__format__", bg_py_type(v));
        return false;
    }
}

static bool ensure_original(const BackupGitManager *m, int64_t id, const PyJson *raw, const StrList *extra,
                            BackupGitInfo *out, BackupGitErr *err)
{
    const ConstChar *c = constants_char_by_id(id);
    char *hx = hex02(id, false);
    char *name = c ? util_xstrdup(c->name) : fmt("pl%s", hx);
    char *sub = fmt("pl%s", hx);
    char *dest = backup_git_path_join(m->original_dir, sub);
    char *label = fmt("Original baseline (%s)", name);
    StrList files = backup_git_default_char_files(m, id);
    PyJson *cid = raw ? pyjson_copy(raw) : pyjson_new_int(id);
    bool ok;
    if (extra) {
        for (size_t i = 0; i < extra->n; i++) {
            bool in = false;
            for (size_t k = 0; k < files.n && !in; k++) in = path_eq(files.v[k], extra->v[i]);
            if (!in && bg_exists(extra->v[i])) {
                char *n = backup_git_path_norm(extra->v[i]);
                VEC_PUSH(&files, n);
            }
        }
    }
    ok = copy_with_manifest(m, dest, &files, "original", cid, label,
                            "Untouched baseline saved prior to first Move Editor modification", false, out, err);
    pyjson_free(cid);
    strlist_free(&files);
    free(label);
    free(dest);
    free(sub);
    free(name);
    free(hx);
    return ok;
}

bool backup_git_ensure_original_backup(const BackupGitManager *m, int64_t char_id, const StrList *extra, BackupGitInfo *out,
                                       BackupGitErr *err)
{
    return ensure_original(m, char_id, NULL, extra, out, err);
}

/* create_snapshot with the manifest's raw char_id (NULL: from char_id). */
static bool create_snapshot(const BackupGitManager *m, BackupGitCharId char_id, const PyJson *raw, const char *label,
                            const char *summary, const StrList *files, BackupGitInfo *out, BackupGitErr *err)
{
    struct tm t;
    char ts_slug[32], *slug, *prefix, *base, *dest;
    StrList target = {0};
    PyJson *cid;
    bool ok;
    if (char_id.set) {
        BackupGitInfo orig;
        if (!ensure_original(m, char_id.v, raw, files, &orig, err)) return false;
        backup_git_info_free(&orig);
    }
    now_tm(m, &t);
    snprintf(ts_slug, sizeof ts_slug, "%04d%02d%02d_%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour,
             t.tm_min, t.tm_sec);
    {
        PyRe *re = pyre_cached("[^A-Za-z0-9_-]+", 0);
        char *sub = pyre_sub(re, "_", label, 0);
        char *st = util_py_strip_chars(sub, "_");
        if (strlen(st) > 40) st[40] = '\0'; /* ASCII after the substitution, so bytes are characters */
        slug = st[0] ? st : util_xstrdup("backup");
        if (slug != st) free(st);
        free(sub);
    }
    if (char_id.set) {
        char *hx = hex02(char_id.v, false);
        prefix = fmt("pl%s_", hx);
        free(hx);
    } else {
        prefix = util_xstrdup("global_");
    }
    base = fmt("%s_%s%s", ts_slug, prefix, slug);
    dest = backup_git_path_join(m->snapshots_dir, base);
    for (int64_t suffix = 1; bg_exists(dest); suffix++) {
        char *nm = fmt("%s_%lld", base, (long long)suffix);
        free(dest);
        dest = backup_git_path_join(m->snapshots_dir, nm);
        free(nm);
    }
    if (files) {
        for (size_t i = 0; i < files->n; i++) strlist_push(&target, files->v[i]);
    } else if (char_id.set) {
        target = backup_git_default_char_files(m, char_id.v);
    }
    cid = raw ? pyjson_copy(raw) : char_id.set ? pyjson_new_int(char_id.v) : pyjson_new_null();
    ok = copy_with_manifest(m, dest, &target, "snapshot", cid, label, summary, true, out, err);
    pyjson_free(cid);
    strlist_free(&target);
    free(dest);
    free(base);
    free(prefix);
    free(slug);
    return ok;
}

bool backup_git_create_snapshot(const BackupGitManager *m, BackupGitCharId char_id, const char *label, const char *summary,
                                const StrList *files, BackupGitInfo *out, BackupGitErr *err)
{
    StrList norm = {0};
    bool ok;
    if (files) {
        for (size_t i = 0; i < files->n; i++) VEC_PUSH(&norm, backup_git_path_norm(files->v[i]));
    }
    ok = create_snapshot(m, char_id, NULL, label, summary, files ? &norm : NULL, out, err);
    strlist_free(&norm);
    return ok;
}

/* ---- list_backups ---- */

typedef struct {
    char *name, *lower;
} DirName;

static int cmp_lower_asc(const void *a, const void *b)
{
    return strcmp(((const DirName *)a)->lower, ((const DirName *)b)->lower);
}

static int cmp_lower_desc(const void *a, const void *b)
{
    return -cmp_lower_asc(a, b);
}

/* sorted(p for p in dir.iterdir() if p.is_dir()), as full paths, appended to dirs. */
static bool sorted_subdirs(const char *dir, bool reverse, StrList *dirs, BackupGitErr *err)
{
    StrList names;
    DirName *d;
    size_t n = 0;
    if (!bg_list_dir(dir, &names, err)) return false;
    d = util_xcalloc(names.n ? names.n : 1, sizeof *d);
    for (size_t i = 0; i < names.n; i++) {
        char *p = backup_git_path_join(dir, names.v[i]);
        if (bg_is_dir(p)) {
            d[n].name = p;
            d[n].lower = bg_lower(names.v[i]);
            n++;
        } else {
            free(p);
        }
    }
    qsort(d, n, sizeof *d, reverse ? cmp_lower_desc : cmp_lower_asc);
    for (size_t i = 0; i < n; i++) {
        VEC_PUSH(dirs, d[i].name);
        free(d[i].lower);
    }
    free(d);
    strlist_free(&names);
    return true;
}

/* cid != char_id is false: Python's == of a loaded value and an int. */
static bool json_eq_int(const PyJson *v, int64_t id)
{
    switch (pyjson_type(v)) {
    case PYJSON_INT:
        return pyjson_get_int(v) == id;
    case PYJSON_BOOL:
        return (pyjson_get_bool(v) ? 1 : 0) == id;
    case PYJSON_FLOAT: {
        double f = pyjson_get_float(v);
        if (f != f || f < -9223372036854775808.0 || f >= 9223372036854775808.0) return false;
        if ((double)(int64_t)f != f) return false;
        return (int64_t)f == id;
    }
    default:
        return false;
    }
}

/* list(x) of a loaded value, or NULL with the TypeError. */
static PyJson *py_list(const PyJson *x, BackupGitErr *err)
{
    PyJson *out;
    switch (pyjson_type(x)) {
    case PYJSON_ARRAY:
        return pyjson_copy(x);
    case PYJSON_STRING: {
        const char *s = pyjson_get_str(x);
        size_t len = pyjson_get_strlen(x), i = 0;
        out = pyjson_new_array();
        while (i < len) {
            size_t n = s[i] ? bg_uoffset(s + i, 1) : 1;
            pyjson_arr_append(out, pyjson_new_string(s + i, n));
            i += n;
        }
        return out;
    }
    case PYJSON_OBJECT:
        out = pyjson_new_array();
        for (size_t i = 0; i < pyjson_obj_len(x); i++)
            pyjson_arr_append(out, pyjson_new_string(pyjson_obj_key(x, i), pyjson_obj_keylen(x, i)));
        return out;
    default:
        bg_err_set(err, "TypeError", true, "'%s' object is not iterable", bg_py_type(x));
        return NULL;
    }
}

static char *str_of(const PyJson *data, const char *key, const char *dflt)
{
    const PyJson *v = pyjson_obj_get(data, key);
    return v ? bg_py_str(v) : util_xstrdup(dflt);
}

bool backup_git_list_backups(const BackupGitManager *m, BackupGitCharId char_id, BackupGitInfoList *out, BackupGitErr *err)
{
    StrList dirs = {0};
    BackupGitInfoList items = {0};
    bool ok = false;
    memset(out, 0, sizeof *out);
    if (bg_exists(m->original_dir) && !sorted_subdirs(m->original_dir, false, &dirs, err)) goto done;
    if (bg_exists(m->snapshots_dir) && !sorted_subdirs(m->snapshots_dir, true, &dirs, err)) goto done;
    for (size_t i = 0; i < dirs.n; i++) {
        const char *d = dirs.v[i];
        char *mp = backup_git_path_join(d, "manifest.json"), *text, *jerr = NULL, *name;
        PyJson *data;
        const PyJson *cid;
        BackupGitInfo info;
        if (!bg_exists(mp)) {
            free(mp);
            continue;
        }
        {
            BackupGitErr e2 = {0};
            text = bg_read_text(mp, &e2);
            backup_git_err_free(&e2);
        }
        if (!text) {
            free(mp);
            continue;
        }
        data = pyjson_loads(text, strlen(text), &jerr);
        free(text);
        if (!data) {
            if (jerr && loads_not_ported(jerr)) {
                bg_err_set(err, "NotImplementedError", false, "%s: %s", mp, jerr);
                free(jerr);
                free(mp);
                goto done;
            }
            free(jerr);
            free(mp);
            continue;
        }
        free(mp);
        if (pyjson_type(data) != PYJSON_OBJECT) {
            bg_err_set(err, "AttributeError", true, "'%s' object has no attribute 'get'", bg_py_type(data));
            pyjson_free(data);
            goto done;
        }
        cid = pyjson_obj_get(data, "char_id");
        if (char_id.set && cid && pyjson_type(cid) != PYJSON_NULL && !json_eq_int(cid, char_id.v)) {
            pyjson_free(data);
            continue;
        }
        name = bg_name(d);
        info_init(&info);
        info.backup_dir = util_xstrdup(d);
        info.kind = str_of(data, "kind", "snapshot");
        info.timestamp = str_of(data, "timestamp", "");
        info.char_id = cid ? pyjson_copy(cid) : pyjson_new_null();
        info.label = str_of(data, "label", name);
        info.summary = str_of(data, "summary", "");
        {
            const PyJson *f = pyjson_obj_get(data, "files");
            if (f) {
                info.files = py_list(f, err);
            } else {
                info.files = pyjson_new_array();
            }
        }
        free(name);
        pyjson_free(data);
        if (!info.files) {
            backup_git_info_free(&info);
            goto done;
        }
        VEC_PUSH(&items, info);
    }
    /* the originals in their order, then the rest by the folder's name, newest first (a stable sort) */
    for (size_t i = 0; i < items.n; i++) {
        if (strcmp(items.v[i].kind, "original") == 0) VEC_PUSH(out, items.v[i]);
    }
    {
        size_t first = out->n;
        for (size_t i = 0; i < items.n; i++) {
            if (strcmp(items.v[i].kind, "original") != 0) {
                char *ni;
                size_t j;
                VEC_PUSH(out, items.v[i]);
                /* insertion: move it up past every earlier one whose name is smaller (equal names keep their order) */
                j = out->n - 1;
                ni = bg_name(out->v[j].backup_dir);
                while (j > first) {
                    char *nj = bg_name(out->v[j - 1].backup_dir);
                    bool smaller = strcmp(nj, ni) < 0;
                    free(nj);
                    if (!smaller) break;
                    {
                        BackupGitInfo tmp = out->v[j - 1];
                        out->v[j - 1] = out->v[j];
                        out->v[j] = tmp;
                    }
                    j--;
                }
                free(ni);
            }
        }
    }
    VEC_FREE(&items);
    ok = true;
done:
    if (!ok) {
        backup_git_info_list_free(&items);
        backup_git_info_list_free(out);
    }
    strlist_free(&dirs);
    return ok;
}

/* ---- restore_backup ---- */

bool backup_git_restore_backup(const BackupGitManager *m, const BackupGitInfo *info, StrList *restored, bool *has_safety,
                               BackupGitInfo *safety, BackupGitErr *err)
{
    char *files_root = backup_git_path_join(info->backup_dir, "files");
    StrList targets = {0};
    size_t n = pyjson_arr_len(info->files);
    bool ok = false;
    memset(restored, 0, sizeof *restored);
    *has_safety = false;
    info_init(safety);
    if (!bg_exists(files_root)) {
        bg_err_set(err, "FileNotFoundError", true, "Backup files missing: %s", files_root);
        goto done;
    }
    for (size_t i = 0; i < n; i++) {
        const PyJson *r = pyjson_arr_get(info->files, i);
        char *p;
        if (pyjson_type(r) != PYJSON_STRING) {
            bg_err_set(err, "TypeError", true, "unsupported operand type(s) for /: 'WindowsPath' and '%s'", bg_py_type(r));
            goto done;
        }
        if (strlen(pyjson_get_str(r)) != pyjson_get_strlen(r)) continue; /* a NUL: exists() is False */
        p = backup_git_path_join(m->repo_root, pyjson_get_str(r));
        if (bg_exists(p)) {
            VEC_PUSH(&targets, p);
        } else {
            free(p);
        }
    }
    if (targets.n) {
        BackupGitCharId cid = {false, 0};
        char *name = bg_name(info->backup_dir), *summary;
        bool sok;
        if (!char_of(info->char_id, &cid.set, &cid.v, err)) {
            free(name);
            goto done;
        }
        summary = fmt("Automatic safety backup before restoring %s", name);
        free(name);
        sok = create_snapshot(m, cid, (info->char_id && pyjson_type(info->char_id) != PYJSON_NULL) ? info->char_id : NULL,
                              "pre_restore", summary, &targets, safety, err);
        free(summary);
        if (!sok) goto done;
        *has_safety = true;
    }
    for (size_t i = 0; i < n; i++) {
        const PyJson *r = pyjson_arr_get(info->files, i);
        const char *rel = pyjson_get_str(r);
        char *src, *dst, *parent, *tmp;
        BgPath dp;
        if (strlen(rel) != pyjson_get_strlen(r)) continue;
        src = backup_git_path_join(files_root, rel);
        if (!bg_exists(src)) {
            free(src);
            continue;
        }
        dst = backup_git_path_join(m->repo_root, rel);
        parent = bg_parent(dst);
        if (!bg_mkdirs(parent, err)) {
            free(parent);
            free(dst);
            free(src);
            goto done;
        }
        free(parent);
        /* dst.with_name(dst.name + ".restore.tmp") */
        bg_path_parse(dst, &dp);
        if (dp.tail.n == 0) {
            char *posix = util_replace(dst, "\\", "/");
            bg_err_set(err, "ValueError", false, "WindowsPath('%s') has an empty name", posix);
            free(posix);
            bg_path_free(&dp);
            free(dst);
            free(src);
            goto done;
        }
        {
            char *last = dp.tail.v[dp.tail.n - 1];
            dp.tail.v[dp.tail.n - 1] = fmt("%s.restore.tmp", last);
            free(last);
        }
        tmp = bg_path_str(&dp);
        bg_path_free(&dp);
        if (!bg_copy2(src, tmp, err) || !bg_replace(tmp, dst, err)) {
            free(tmp);
            free(dst);
            free(src);
            goto done;
        }
        free(tmp);
        free(dst);
        free(src);
        strlist_push(restored, rel);
    }
    ok = true;
done:
    if (!ok) {
        strlist_free(restored);
        if (*has_safety) backup_git_info_free(safety);
        *has_safety = false;
    }
    strlist_free(&targets);
    free(files_root);
    return ok;
}
