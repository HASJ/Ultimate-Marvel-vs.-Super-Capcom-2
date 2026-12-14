/* move_catalog: the override files of tools/move_editor/move_catalog.py (lines 1754 to the end): `override_path`,
 * `load_overrides`, `dump_overrides`, `save_overrides`, `_ref`, `_override_versions`, `_add_state`, `_add_hit_row` and
 * `apply_overrides`, and the repr() of a str and of a loaded JSON value that their messages print. See move_catalog.h.
 *
 * The Python reads the loaded JSON with `.get`, `in`, `or` defaults, iteration and indexing. The C copies each one: `.get(k, d)`
 * is the value or the default, `or` takes Python's truth of the value, iterating a str gives its characters (code points),
 * iterating a dict gives its keys, and `len()` and `s[i]` of a str count code points. A shape the Python would stop on with an
 * exception other than ValueError (a TypeError, KeyError, IndexError or AttributeError) stops the C program with util_die.
 *
 * The sets: `versions` of `_override_versions` and StateInfo/HitInfo.versions are sorted StrLists (sorted(unknown) in the
 * message is therefore the list's order); `rem`, `hrem`, `trem` and `threm` are only tested for membership. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "move_catalog.h"
#include "pyfloat.h"

static void set_str(char **dst, const char *s)
{
    free(*dst);
    *dst = util_xstrdup(s);
}

/* ---- repr ---- */

/* The UTF-8 sequence at s (n bytes left): its code point and length. A byte that starts no valid sequence is one code point
 * of its own value (pyjson only gives valid UTF-8). */
static size_t utf8_next(const unsigned char *s, size_t n, uint32_t *cp)
{
    if (s[0] < 0x80 || n < 2) {
        *cp = s[0];
        return 1;
    }
    if ((s[0] & 0xE0) == 0xC0) {
        *cp = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        return 2;
    }
    if ((s[0] & 0xF0) == 0xE0 && n >= 3) {
        *cp = ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        return 3;
    }
    if ((s[0] & 0xF8) == 0xF0 && n >= 4) {
        *cp = ((uint32_t)(s[0] & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) | ((uint32_t)(s[2] & 0x3F) << 6) | (s[3] & 0x3F);
        return 4;
    }
    *cp = s[0];
    return 1;
}

/* str.isprintable() of one code point above U+007F: false for the C1 controls, the separators other than the space (Zs, Zl,
 * Zp), the common format characters (Cf), the surrogates and the private use areas. Unassigned code points count as printable,
 * where Python says they are not. */
static bool printable_cp(uint32_t c)
{
    if (c < 0xA0) return false;
    if (c == 0xA0 || c == 0xAD || c == 0x1680 || (c >= 0x2000 && c <= 0x200F) || (c >= 0x2028 && c <= 0x202F) || c == 0x205F ||
        (c >= 0x2060 && c <= 0x206F) || c == 0x3000 || c == 0xFEFF || (c >= 0xFFF9 && c <= 0xFFFB))
        return false;
    if ((c >= 0x600 && c <= 0x605) || c == 0x61C || c == 0x6DD || c == 0x70F || c == 0x180E) return false;
    if ((c >= 0xD800 && c <= 0xDFFF) || (c >= 0xE000 && c <= 0xF8FF) || c >= 0xF0000) return false;
    return true;
}

void move_catalog_repr_str(StrBuf *sb, const char *s, size_t len)
{
    const unsigned char *u = (const unsigned char *)s;
    bool sq = memchr(s, '\'', len) != NULL, dq = memchr(s, '"', len) != NULL;
    char quote = (sq && !dq) ? '"' : '\'';
    sb_putc(sb, quote);
    for (size_t i = 0; i < len;) {
        uint32_t c;
        size_t k = utf8_next(u + i, len - i, &c);
        if (c == (uint32_t)quote || c == '\\') {
            sb_putc(sb, '\\');
            sb_putc(sb, (char)c);
        } else if (c == '\t') {
            sb_puts(sb, "\\t");
        } else if (c == '\n') {
            sb_puts(sb, "\\n");
        } else if (c == '\r') {
            sb_puts(sb, "\\r");
        } else if (c < 0x20 || c == 0x7F) {
            sb_printf(sb, "\\x%02x", (unsigned)c);
        } else if (c < 0x80 || printable_cp(c)) {
            sb_putn(sb, s + i, k);
        } else if (c < 0x100) {
            sb_printf(sb, "\\x%02x", (unsigned)c);
        } else if (c < 0x10000) {
            sb_printf(sb, "\\u%04x", (unsigned)c);
        } else {
            sb_printf(sb, "\\U%08x", (unsigned)c);
        }
        i += k;
    }
    sb_putc(sb, quote);
}

void move_catalog_repr_json(StrBuf *sb, const PyJson *v)
{
    switch (pyjson_type(v)) {
    case PYJSON_NULL:
        sb_puts(sb, "None");
        break;
    case PYJSON_BOOL:
        sb_puts(sb, pyjson_get_bool(v) ? "True" : "False");
        break;
    case PYJSON_INT:
        sb_printf(sb, "%lld", (long long)pyjson_get_int(v));
        break;
    case PYJSON_FLOAT:
        pyfloat_repr_sb(sb, pyjson_get_float(v));
        break;
    case PYJSON_STRING:
        move_catalog_repr_str(sb, pyjson_get_str(v), pyjson_get_strlen(v));
        break;
    case PYJSON_ARRAY:
        sb_putc(sb, '[');
        for (size_t i = 0; i < pyjson_arr_len(v); i++) {
            if (i) sb_puts(sb, ", ");
            move_catalog_repr_json(sb, pyjson_arr_get(v, i));
        }
        sb_putc(sb, ']');
        break;
    case PYJSON_OBJECT:
        sb_putc(sb, '{');
        for (size_t i = 0; i < pyjson_obj_len(v); i++) {
            if (i) sb_puts(sb, ", ");
            move_catalog_repr_str(sb, pyjson_obj_key(v, i), pyjson_obj_keylen(v, i));
            sb_puts(sb, ": ");
            move_catalog_repr_json(sb, pyjson_obj_val(v, i));
        }
        sb_putc(sb, '}');
        break;
    }
}

/* ---- the Python's reads of a loaded value ---- */

static bool truthy(const PyJson *v)
{
    if (!v) return false;
    switch (pyjson_type(v)) {
    case PYJSON_NULL:
        return false;
    case PYJSON_BOOL:
        return pyjson_get_bool(v);
    case PYJSON_INT:
        return pyjson_get_int(v) != 0;
    case PYJSON_FLOAT:
        return pyjson_get_float(v) != 0.0;
    case PYJSON_STRING:
        return pyjson_get_strlen(v) != 0;
    case PYJSON_ARRAY:
        return pyjson_arr_len(v) != 0;
    case PYJSON_OBJECT:
        return pyjson_obj_len(v) != 0;
    }
    return false;
}

static bool is_type(const PyJson *v, PyJsonType t)
{
    return v && pyjson_type(v) == t;
}

/* d.get(key) of a value the Python reads as a dict: dies (AttributeError) when it is not one. */
static PyJson *dget(const PyJson *d, const char *key, const char *what)
{
    if (!is_type(d, PYJSON_OBJECT)) util_die("apply_overrides: %s is not a dict (AttributeError)", what);
    return pyjson_obj_get(d, key);
}

/* A value the Python stores as a str. */
static const char *need_str(const PyJson *v, const char *what)
{
    if (!is_type(v, PYJSON_STRING)) util_die("apply_overrides: %s is not a str (the C models only str)", what);
    if (strlen(pyjson_get_str(v)) != pyjson_get_strlen(v)) util_die("apply_overrides: %s holds a NUL character", what);
    return pyjson_get_str(v);
}

/* str(v), malloc'ed. */
static char *py_str(const PyJson *v)
{
    StrBuf sb;
    if (is_type(v, PYJSON_STRING)) return util_xstrndup(pyjson_get_str(v), pyjson_get_strlen(v));
    sb_init(&sb);
    move_catalog_repr_json(&sb, v);
    return sb_take(&sb);
}

/* The items of `for x in v`: list items, the characters of a str, the keys of a dict. All copies, owned by the vector. */
typedef VEC(PyJson *) JsonItems;

static JsonItems iter_items(const PyJson *v, const char *what)
{
    JsonItems out = {0};
    if (!v) return out;
    switch (pyjson_type(v)) {
    case PYJSON_ARRAY:
        for (size_t i = 0; i < pyjson_arr_len(v); i++) VEC_PUSH(&out, pyjson_copy(pyjson_arr_get(v, i)));
        break;
    case PYJSON_STRING: {
        const unsigned char *s = (const unsigned char *)pyjson_get_str(v);
        size_t n = pyjson_get_strlen(v);
        for (size_t i = 0; i < n;) {
            uint32_t cp;
            size_t k = utf8_next(s + i, n - i, &cp);
            VEC_PUSH(&out, pyjson_new_string((const char *)s + i, k));
            i += k;
        }
        break;
    }
    case PYJSON_OBJECT:
        for (size_t i = 0; i < pyjson_obj_len(v); i++) VEC_PUSH(&out, pyjson_new_string(pyjson_obj_key(v, i), pyjson_obj_keylen(v, i)));
        break;
    default:
        util_die("apply_overrides: %s is not iterable (TypeError)", what);
    }
    return out;
}

static void items_free(JsonItems *it)
{
    for (size_t i = 0; i < it->n; i++) pyjson_free(it->v[i]);
    VEC_FREE(it);
}

/* len(v) of a list or str (code points) and v[i]; a new value (a copy). Dies on another type or an index out of range. */
static size_t py_len(const PyJson *v, const char *what)
{
    if (is_type(v, PYJSON_ARRAY)) return pyjson_arr_len(v);
    if (is_type(v, PYJSON_STRING)) {
        size_t n = 0, len = pyjson_get_strlen(v);
        const unsigned char *s = (const unsigned char *)pyjson_get_str(v);
        for (size_t i = 0; i < len; n++) {
            uint32_t cp;
            i += utf8_next(s + i, len - i, &cp);
        }
        return n;
    }
    if (is_type(v, PYJSON_OBJECT)) return pyjson_obj_len(v);
    util_die("apply_overrides: %s has no len() (TypeError)", what);
    return 0;
}

static PyJson *py_index(const PyJson *v, size_t idx, const char *what)
{
    if (is_type(v, PYJSON_ARRAY)) {
        if (idx >= pyjson_arr_len(v)) util_die("apply_overrides: %s: list index out of range (IndexError)", what);
        return pyjson_copy(pyjson_arr_get(v, idx));
    }
    if (is_type(v, PYJSON_STRING)) {
        const unsigned char *s = (const unsigned char *)pyjson_get_str(v);
        size_t len = pyjson_get_strlen(v), n = 0;
        for (size_t i = 0; i < len; n++) {
            uint32_t cp;
            size_t k = utf8_next(s + i, len - i, &cp);
            if (n == idx) return pyjson_new_string((const char *)s + i, k);
            i += k;
        }
        util_die("apply_overrides: %s: string index out of range (IndexError)", what);
    }
    if (is_type(v, PYJSON_OBJECT)) util_die("apply_overrides: %s[%u] of a dict (KeyError)", what, (unsigned)idx);
    util_die("apply_overrides: %s is not subscriptable (TypeError)", what);
    return NULL;
}

static bool fail(char **err, const char *text)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "ValueError: ");
    sb_puts(&sb, text);
    *err = sb_take(&sb);
    return false;
}

/* The repr of a str cut to 200 code points, as "%.200R" does. */
static void repr_200(StrBuf *sb, const char *s)
{
    StrBuf r;
    size_t n = 0, i = 0;
    const unsigned char *u;
    sb_init(&r);
    move_catalog_repr_str(&r, s, strlen(s));
    u = (const unsigned char *)r.s;
    while (i < r.len && n < 200) {
        uint32_t cp;
        i += utf8_next(u + i, r.len - i, &cp);
        n++;
    }
    sb_putn(sb, r.s, i);
    sb_free(&r);
}

/* int(s, base) of a str. */
static bool int_of_str(const char *s, int base, int64_t *out, char **err)
{
    StrBuf sb;
    if (util_py_int(s, base, out)) return true;
    sb_init(&sb);
    sb_printf(&sb, "invalid literal for int() with base %d: ", base);
    repr_200(&sb, s);
    fail(err, sb.s);
    sb_free(&sb);
    return false;
}

/* int(v) of a loaded value. */
static bool int_of(const PyJson *v, int64_t *out, char **err)
{
    switch (pyjson_type(v)) {
    case PYJSON_INT:
        *out = pyjson_get_int(v);
        return true;
    case PYJSON_BOOL:
        *out = pyjson_get_bool(v) ? 1 : 0;
        return true;
    case PYJSON_STRING:
        return int_of_str(need_str(v, "a number"), 10, out, err);
    case PYJSON_FLOAT: {
        double d = pyjson_get_float(v);
        if (d != d) return fail(err, "cannot convert float NaN to integer");
        if (!(d > -9223372036854775808.0 && d < 9223372036854775808.0)) util_die("int() of a float outside int64 (or OverflowError)");
        *out = (int64_t)d;
        return true;
    }
    default:
        util_die("int() of a value that is not a number (TypeError)");
    }
    return false;
}

/* int(str(v), 0). */
static bool int_str0(const PyJson *v, int64_t *out, char **err)
{
    char *s = py_str(v);
    bool ok;
    if (strlen(s) != (is_type(v, PYJSON_STRING) ? pyjson_get_strlen(v) : strlen(s))) util_die("int(): a str with a NUL character");
    ok = int_of_str(s, 0, out, err);
    free(s);
    return ok;
}

/* ---- override_path, load_overrides, dump_overrides, save_overrides ---- */

char *move_catalog_override_path(const char *override_dir, int char_id)
{
    char name[32];
    snprintf(name, sizeof name, "char_%02x.json", (unsigned)char_id);
    return util_path_join(override_dir, name);
}

PyJson *move_catalog_load_overrides(const char *override_dir, int char_id)
{
    char *p = move_catalog_override_path(override_dir, char_id);
    char *text;
    PyJson *v;
    if (!util_file_exists(p)) {
        free(p);
        return pyjson_new_object();
    }
    text = util_read_text(p);
    free(p);
    if (!text) return pyjson_new_object();
    v = pyjson_loads(text, strlen(text), NULL);
    free(text);
    return v ? v : pyjson_new_object();
}

char *move_catalog_dump_overrides(const PyJson *data)
{
    char *j = pyjson_dumps(data, 2, false, false);
    size_t n = strlen(j);
    char *o = util_xmalloc(n + 2);
    memcpy(o, j, n);
    o[n] = '\n';
    o[n + 1] = '\0';
    free(j);
    return o;
}

bool move_catalog_save_overrides(const char *override_dir, int char_id, const PyJson *data, StrList *written, char **err)
{
    char *path, *text, *tmp, *dir;
    *err = NULL;
    if (!is_type(data, PYJSON_OBJECT)) {
        *err = util_xstrdup("TypeError: overrides must be a dict");
        return false;
    }
    path = move_catalog_override_path(override_dir, char_id);
    text = move_catalog_dump_overrides(data);
    if (util_file_exists(path)) {
        char *old = util_read_text(path);
        if (old) {
            PyJson *v = pyjson_loads(old, strlen(old), NULL);
            bool same = v && pyjson_equal(v, data);
            pyjson_free(v);
            free(old);
            if (same) {
                free(text);
                free(path);
                return true;
            }
        }
    } else if (pyjson_obj_len(data) == 0) {
        free(text);
        free(path);
        return true;
    }
    dir = util_xstrdup(override_dir);
    if (!util_mkdirs(dir)) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "OSError: cannot create %s", dir);
        *err = sb_take(&sb);
        free(dir);
        free(text);
        free(path);
        return false;
    }
    free(dir);
    tmp = util_xmalloc(strlen(path) + 5);
    strcpy(tmp, path);
    strcat(tmp, ".tmp");
    {
        bool ok = util_write_bytes(tmp, text, strlen(text)) && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
        if (util_file_exists(tmp)) remove(tmp);
        if (!ok) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "OSError: cannot write %s", path);
            *err = sb_take(&sb);
            free(tmp);
            free(text);
            free(path);
            return false;
        }
    }
    strlist_push(written, path);
    free(tmp);
    free(text);
    free(path);
    return true;
}

/* ---- _ref, _override_versions, _add_state, _add_hit_row ---- */

bool move_catalog_ref(const PyJson *v, int64_t *group, int64_t *anim, char **err)
{
    if (is_type(v, PYJSON_STRING)) {
        StrList parts = util_py_split(need_str(v, "a state reference"), ":");
        bool ok;
        if (parts.n != 2) {
            StrBuf sb;
            sb_init(&sb);
            if (parts.n < 2) sb_printf(&sb, "not enough values to unpack (expected 2, got %u)", (unsigned)parts.n);
            else sb_printf(&sb, "too many values to unpack (expected 2, got %u)", (unsigned)parts.n);
            fail(err, sb.s);
            sb_free(&sb);
            strlist_free(&parts);
            return false;
        }
        ok = int_of_str(parts.v[0], 10, group, err) && int_of_str(parts.v[1], 10, anim, err);
        strlist_free(&parts);
        return ok;
    }
    {
        PyJson *a = py_index(v, 0, "a state reference"), *b;
        bool ok = int_of(a, group, err);
        pyjson_free(a);
        if (!ok) return false;
        b = py_index(v, 1, "a state reference");
        ok = int_of(b, anim, err);
        pyjson_free(b);
        return ok;
    }
}

bool move_catalog_override_versions(const McMove *m, const PyJson *entry, const char *field_name, StrList *out, char **err)
{
    PyJson *raw = dget(entry, "versions", "an entry");
    StrList set = {0}, unknown = {0};
    bool all_str = true;
    StrBuf sb;
    if (!raw || pyjson_type(raw) == PYJSON_NULL) return true;
    if (is_type(raw, PYJSON_ARRAY))
        for (size_t i = 0; i < pyjson_arr_len(raw); i++)
            if (!is_type(pyjson_arr_get(raw, i), PYJSON_STRING)) all_str = false;
    if (!is_type(raw, PYJSON_ARRAY) || !all_str) {
        sb_init(&sb);
        sb_printf(&sb, "the `versions` of a `%s` entry of %s must be a list of version keys, not ", field_name, m->key);
        move_catalog_repr_json(&sb, raw);
        fail(err, sb.s);
        sb_free(&sb);
        return false;
    }
    for (size_t i = 0; i < pyjson_arr_len(raw); i++) move_catalog_strset_add(&set, need_str(pyjson_arr_get(raw, i), "a version key"));
    if (move_catalog_strset_has(&set, "*")) {
        strlist_free(&set);
        return true;
    }
    for (size_t i = 0; i < set.n; i++)
        if (!move_catalog_move_version(m, set.v[i])) strlist_push(&unknown, set.v[i]);
    if (unknown.n) {
        sb_init(&sb);
        sb_printf(&sb, "a `%s` entry of %s names versions the move lacks: [", field_name, m->key);
        for (size_t i = 0; i < unknown.n; i++) {
            if (i) sb_puts(&sb, ", ");
            move_catalog_repr_str(&sb, unknown.v[i], strlen(unknown.v[i]));
        }
        sb_putc(&sb, ']');
        fail(err, sb.s);
        sb_free(&sb);
        strlist_free(&unknown);
        strlist_free(&set);
        return false;
    }
    *out = set;
    return true;
}

static McState *state_by_ref(const McMove *m, int64_t g, int64_t a)
{
    for (size_t i = 0; i < m->states.n; i++)
        if (m->states.v[i]->group == g && m->states.v[i]->anim == a) return m->states.v[i];
    return NULL;
}

/* cur.versions = cur.versions | versions if versions else set() */
static void widen_versions(StrList *cur, const StrList *versions)
{
    if (!versions->n) {
        strlist_free(cur);
        return;
    }
    for (size_t i = 0; i < versions->n; i++) move_catalog_strset_add(cur, versions->v[i]);
}

/* str(x or ""), malloc'ed */
static char *str_or_empty(const PyJson *x)
{
    return truthy(x) ? py_str(x) : util_xstrdup("");
}

bool move_catalog_add_state(McMove *m, const PyJson *add, char **err)
{
    bool obj = is_type(add, PYJSON_OBJECT);
    int64_t g, a;
    StrList versions = {0};
    char *label;
    McState *cur;
    StrBuf sb;
    if (obj) {
        char *src = str_or_empty(pyjson_obj_get(add, "source")), *s = util_py_strip(src);
        bool empty = !s[0];
        free(src);
        free(s);
        sb_init(&sb);
        if (empty) {
            sb_printf(&sb, "a `states_add` entry of %s needs a `source` (s_plXX.c:line)", m->key);
            fail(err, sb.s);
            sb_free(&sb);
            return false;
        }
        if (!pyjson_obj_get(add, "state")) {
            sb_printf(&sb, "a `states_add` entry of %s needs a `state` ([group, anim])", m->key);
            fail(err, sb.s);
            sb_free(&sb);
            return false;
        }
        sb_free(&sb);
        if (!move_catalog_ref(pyjson_obj_get(add, "state"), &g, &a, err)) return false;
        if (!move_catalog_override_versions(m, add, "states_add", &versions, err)) return false;
        label = str_or_empty(pyjson_obj_get(add, "label"));
    } else {
        if (!move_catalog_ref(add, &g, &a, err)) return false;
        if (!is_type(add, PYJSON_STRING) && py_len(add, "a `states_add` entry") > 2) {
            PyJson *l = py_index(add, 2, "a `states_add` entry");
            label = util_xstrdup(need_str(l, "the label of a `states_add` entry"));
            pyjson_free(l);
        } else {
            label = util_xstrdup("");
        }
    }
    cur = state_by_ref(m, g, a);
    if (!cur) {
        McState *st = move_catalog_state_new(g, a);
        set_str(&st->label, label);
        st->versions = versions;
        memset(&versions, 0, sizeof versions);
        st->custom_label = true;
        VEC_PUSH(&m->states, st);
    } else if (obj && cur->versions.n) {
        widen_versions(&cur->versions, &versions);
    }
    strlist_free(&versions);
    free(label);
    return true;
}

static McHit *hit_by_no(const McMove *m, int64_t no)
{
    for (size_t i = 0; i < m->hits.n; i++)
        if (m->hits.v[i]->atck_no == no) return m->hits.v[i];
    return NULL;
}

bool move_catalog_add_hit_row(McMove *m, const PyJson *h, char **err)
{
    int64_t no;
    StrList versions = {0};
    McHit *cur;
    StrBuf sb;
    char *src = str_or_empty(dget(h, "source", "a `hits_add` entry")), *s = util_py_strip(src);
    bool empty = !s[0];
    free(src);
    free(s);
    sb_init(&sb);
    if (empty) {
        sb_printf(&sb, "a `hits_add` entry of %s needs a `source` (s_plXX.c:line)", m->key);
        fail(err, sb.s);
        sb_free(&sb);
        return false;
    }
    if (!pyjson_obj_get(h, "no")) {
        sb_printf(&sb, "a `hits_add` entry of %s needs a `no` (the hit row)", m->key);
        fail(err, sb.s);
        sb_free(&sb);
        return false;
    }
    {
        char *e2 = NULL;
        if (!int_str0(pyjson_obj_get(h, "no"), &no, &e2)) {
            free(e2);
            sb_printf(&sb, "the `no` of a `hits_add` entry of %s is not a number: ", m->key);
            move_catalog_repr_json(&sb, pyjson_obj_get(h, "no"));
            fail(err, sb.s);
            sb_free(&sb);
            return false;
        }
    }
    sb_free(&sb);
    if (!move_catalog_override_versions(m, h, "hits_add", &versions, err)) return false;
    cur = hit_by_no(m, no);
    if (!cur) {
        McHit *hi = move_catalog_hit_new(no);
        char *label = str_or_empty(pyjson_obj_get(h, "label"));
        hi->versions = versions;
        memset(&versions, 0, sizeof versions);
        set_str(&hi->label, label);
        free(label);
        VEC_PUSH(&m->hits, hi);
    } else if (cur->versions.n) {
        widen_versions(&cur->versions, &versions);
    }
    strlist_free(&versions);
    return true;
}

/* ---- apply_overrides ---- */

typedef struct {
    int64_t g, a;
} Ref;
typedef VEC(Ref) RefVec;

static bool refs_has(const RefVec *r, int64_t g, int64_t a)
{
    for (size_t i = 0; i < r->n; i++)
        if (r->v[i].g == g && r->v[i].a == a) return true;
    return false;
}

static bool ints_has(const McIntVec *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

/* {_ref(r) for r in v} */
static bool ref_set(const PyJson *v, RefVec *out, char **err)
{
    JsonItems it = iter_items(v, "a list of states");
    for (size_t i = 0; i < it.n; i++) {
        Ref r;
        if (!move_catalog_ref(it.v[i], &r.g, &r.a, err)) {
            items_free(&it);
            return false;
        }
        VEC_PUSH(out, r);
    }
    items_free(&it);
    return true;
}

/* {int(str(h), 0) for h in v} */
static bool int_set(const PyJson *v, McIntVec *out, char **err)
{
    JsonItems it = iter_items(v, "a list of hits");
    for (size_t i = 0; i < it.n; i++) {
        int64_t x;
        if (!int_str0(it.v[i], &x, err)) {
            items_free(&it);
            return false;
        }
        VEC_PUSH(out, x);
    }
    items_free(&it);
    return true;
}

static void remove_states(McStatePtrs *states, const RefVec *rem)
{
    size_t k = 0;
    for (size_t i = 0; i < states->n; i++) {
        McState *s = states->v[i];
        if (refs_has(rem, s->group, s->anim)) move_catalog_state_free(s);
        else states->v[k++] = s;
    }
    states->n = k;
}

static void remove_hits(McHitPtrs *hits, const McIntVec *rem)
{
    size_t k = 0;
    for (size_t i = 0; i < hits->n; i++) {
        McHit *h = hits->v[i];
        if (ints_has(rem, h->atck_no)) move_catalog_hit_free(h);
        else hits->v[k++] = h;
    }
    hits->n = k;
}

/* for n in v: list.append(n), each a str */
static void extend_strs(StrList *l, const PyJson *v, const char *what)
{
    JsonItems it = iter_items(v, what);
    for (size_t i = 0; i < it.n; i++) strlist_push(l, need_str(it.v[i], what));
    items_free(&it);
}

/* h[k] as a label: the str at index k when len(h) > k, else "". */
static char *label_at(const PyJson *h, size_t k, const char *what)
{
    char *out;
    PyJson *l;
    if (py_len(h, what) <= k) return util_xstrdup("");
    l = py_index(h, k, what);
    out = util_xstrdup(need_str(l, what));
    pyjson_free(l);
    return out;
}

static McVersion all_versions(void)
{
    McVersion v;
    static const CVer combos[4] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    memset(&v, 0, sizeof v);
    v.key = util_xstrdup("*");
    v.label = util_xstrdup("All versions");
    for (int i = 0; i < 4; i++) VEC_PUSH(&v.combos, combos[i]);
    return v;
}

static const char *form_name(const McCatalog *cat, const char *fid)
{
    const McFormInfo *info = (cat->forms && fid) ? move_catalog_forms_get(cat->forms, fid) : NULL;
    return info ? info->name : "";
}

/* A move that also starts in the air, on the same special-move number (a flag or the stance picks the air path): its air
 * version becomes a row of its own, keyed `<key>_air`, right after the ground row. The twin keeps the move's number, versions
 * and super freeze, so the movelist measures it button by button like the ground row. `air_variant` holds:
 *   name, command               default "<name> (air)" and "air <command>" (and "air <alternative>" for each of the
 *                               move's other commands, while `command` is not given)
 *   states_remove, hits_remove  what only the ground version uses, taken off the air row
 *   ground_states_remove, ground_hits_remove   what only the air version uses, taken off the ground row
 *   notes                       added to the air row's notes
 * The states both versions play stay on both rows: an edit of one of them changes both. */
static bool apply_air_variant(McCatalog *cat, McMove *move, const PyJson *vo, char **err)
{
    McMove *air;
    RefVec srem = {0}, gsrem = {0};
    McIntVec hrem = {0}, ghrem = {0};
    const PyJson *v;
    StrBuf sb;
    size_t at = 0;
    bool ok;
    if (!is_type(vo, PYJSON_OBJECT)) util_die("apply_overrides: `air_variant` is not a dict (AttributeError)");
    ok = ref_set(pyjson_obj_get(vo, "states_remove"), &srem, err) && int_set(pyjson_obj_get(vo, "hits_remove"), &hrem, err) &&
         ref_set(pyjson_obj_get(vo, "ground_states_remove"), &gsrem, err) && int_set(pyjson_obj_get(vo, "ground_hits_remove"), &ghrem, err);
    if (!ok) goto done;
    air = move_catalog_move_copy(move);
    sb_init(&sb);
    v = pyjson_obj_get(vo, "name");
    if (truthy(v)) sb_puts(&sb, need_str(v, "an air variant's `name`"));
    else sb_printf(&sb, "%s (air)", move->name);
    free(air->name);
    air->name = sb_take(&sb);
    sb_init(&sb);
    v = pyjson_obj_get(vo, "command");
    if (v) sb_puts(&sb, need_str(v, "an air variant's `command`"));
    else if (move->command[0] && strncmp(move->command, "air ", 4) != 0) sb_printf(&sb, "air %s", move->command);
    else sb_puts(&sb, move->command);
    free(air->command);
    air->command = sb_take(&sb);
    /* the other commands of the move (Commando Strike's HP and LK) start in the air too: "air <command>", unless the
       override names the air command itself */
    for (size_t i = 0; !v && i < air->alt_commands.n; i++) {
        if (!strncmp(air->alt_commands.v[i], "air ", 4)) continue;
        sb_init(&sb);
        sb_printf(&sb, "air %s", air->alt_commands.v[i]);
        free(air->alt_commands.v[i]);
        air->alt_commands.v[i] = sb_take(&sb);
    }
    remove_states(&air->states, &srem);
    remove_hits(&air->hits, &hrem);
    for (size_t i = 0; i < air->states.n; i++) air->states.v[i]->custom_label = false;
    move_catalog_label_states(air); /* under the ground key, so the phases read off the functions' names as on the ground row */
    move_catalog_label_hits(air);
    sb_init(&sb);
    sb_printf(&sb, "%s_air", move->key);
    free(air->key);
    air->key = sb_take(&sb);
    extend_strs(&air->notes, pyjson_obj_get(vo, "notes"), "an air variant's `notes`");
    remove_states(&move->states, &gsrem);
    remove_hits(&move->hits, &ghrem);
    while (at < cat->moves.n && cat->moves.v[at] != move) at++;
    if (at == cat->moves.n) util_die("apply_overrides: the move is not in the catalog (ValueError of list.index)");
    VEC_PUSH(&cat->moves, air);
    memmove(&cat->moves.v[at + 2], &cat->moves.v[at + 1], (cat->moves.n - 2 - at) * sizeof *cat->moves.v);
    cat->moves.v[at + 1] = air;
done:
    VEC_FREE(&srem);
    VEC_FREE(&gsrem);
    VEC_FREE(&hrem);
    VEC_FREE(&ghrem);
    return ok;
}

static bool apply_move(McCatalog *cat, const char *key, const PyJson *mo, char **err)
{
    McMove *move = (McMove *)move_catalog_catalog_move_by_key(cat, key);
    PyJson *v;
    RefVec rem = {0};
    McIntVec hrem = {0};
    if (!move) return true;
    v = dget(mo, "name", "a move's overrides");
    if (truthy(v)) {
        set_str(&move->name, need_str(v, "a move's `name`"));
        for (size_t i = 0; i < move->states.n; i++) move->states.v[i]->custom_label = false;
        move_catalog_label_states(move);
        move_catalog_label_hits(move);
    }
    if ((v = pyjson_obj_get(mo, "command")) != NULL) set_str(&move->command, need_str(v, "a move's `command`"));
    if ((v = pyjson_obj_get(mo, "form")) != NULL) {
        const char *fid = truthy(v) ? need_str(v, "a move's `form`") : NULL;
        free(move->form);
        move->form = fid ? util_xstrdup(fid) : NULL;
        set_str(&move->form_label, form_name(cat, fid));
    }
    v = pyjson_obj_get(mo, "kind");
    if (truthy(v)) set_str(&move->kind, need_str(v, "a move's `kind`"));
    extend_strs(&move->notes, pyjson_obj_get(mo, "notes"), "a move's `notes`");
    if (!ref_set(pyjson_obj_get(mo, "states_remove"), &rem, err)) goto fail;
    remove_states(&move->states, &rem);
    {
        JsonItems it = iter_items(pyjson_obj_get(mo, "states_add"), "a move's `states_add`");
        for (size_t i = 0; i < it.n; i++) {
            if (!move_catalog_add_state(move, it.v[i], err)) {
                items_free(&it);
                goto fail;
            }
        }
        items_free(&it);
    }
    {
        RefVec order = {0};
        if (!ref_set(pyjson_obj_get(mo, "state_order"), &order, err)) {
            VEC_FREE(&order);
            goto fail;
        }
        if (order.n) {
            /* pos = {r: i}: a repeated ref keeps its first place among the keys and its last index */
            RefVec keys = {0};
            McIntVec idx = {0};
            McIntVec sk = {0};
            McStatePtrs sorted = {0};
            for (size_t i = 0; i < order.n; i++) {
                size_t k = 0;
                while (k < keys.n && !(keys.v[k].g == order.v[i].g && keys.v[k].a == order.v[i].a)) k++;
                if (k == keys.n) {
                    VEC_PUSH(&keys, order.v[i]);
                    VEC_PUSH(&idx, (int64_t)i);
                } else {
                    idx.v[k] = (int64_t)i;
                }
            }
            for (size_t s = 0; s < move->states.n; s++) {
                int64_t key2 = (int64_t)keys.n + 1;
                for (size_t k = 0; k < keys.n; k++)
                    if (keys.v[k].g == move->states.v[s]->group && keys.v[k].a == move->states.v[s]->anim) key2 = idx.v[k];
                VEC_PUSH(&sk, key2);
            }
            /* a stable insertion sort on the keys */
            {
                VEC(size_t) perm = {0};
                for (size_t s = 0; s < move->states.n; s++) {
                    size_t j = perm.n;
                    VEC_PUSH(&perm, s);
                    while (j > 0 && sk.v[perm.v[j - 1]] > sk.v[s]) {
                        perm.v[j] = perm.v[j - 1];
                        j--;
                    }
                    perm.v[j] = s;
                }
                for (size_t s = 0; s < perm.n; s++) VEC_PUSH(&sorted, move->states.v[perm.v[s]]);
                VEC_FREE(&perm);
            }
            VEC_FREE(&move->states);
            move->states = sorted;
            VEC_FREE(&keys);
            VEC_FREE(&idx);
            VEC_FREE(&sk);
        }
        VEC_FREE(&order);
    }
    if (!int_set(pyjson_obj_get(mo, "hits_remove"), &hrem, err)) goto fail;
    remove_hits(&move->hits, &hrem);
    {
        JsonItems it = iter_items(pyjson_obj_get(mo, "hits_add"), "a move's `hits_add`");
        for (size_t i = 0; i < it.n; i++) {
            const PyJson *h = it.v[i];
            PyJson *h0;
            int64_t no;
            bool ok;
            if (is_type(h, PYJSON_OBJECT)) {
                if (!move_catalog_add_hit_row(move, h, err)) {
                    items_free(&it);
                    goto fail;
                }
                continue;
            }
            h0 = py_index(h, 0, "a `hits_add` entry");
            ok = int_str0(h0, &no, err);
            pyjson_free(h0);
            if (!ok) {
                items_free(&it);
                goto fail;
            }
            if (!hit_by_no(move, no)) {
                McHit *hi = move_catalog_hit_new(no);
                char *label = label_at(h, 1, "a `hits_add` entry");
                set_str(&hi->label, label);
                free(label);
                VEC_PUSH(&move->hits, hi);
            }
        }
        items_free(&it);
    }
    v = pyjson_obj_get(mo, "form_variants");
    if (truthy(v)) {
        if (!is_type(v, PYJSON_OBJECT)) util_die("apply_overrides: `form_variants` is not a dict (AttributeError)");
        for (size_t f = 0; f < pyjson_obj_len(v); f++) {
            const char *fid = pyjson_obj_key(v, f);
            const PyJson *vo = pyjson_obj_val(v, f);
            McMove *twin = move_catalog_move_copy(move);
            RefVec trem = {0};
            McIntVec threm = {0};
            StrBuf sb;
            size_t at = 0;
            sb_init(&sb);
            sb_printf(&sb, "%s@%s", key, fid);
            free(twin->key);
            twin->key = sb_take(&sb);
            free(twin->form);
            twin->form = util_xstrdup(fid);
            set_str(&twin->form_label, form_name(cat, fid));
            if (!ref_set(dget(vo, "states_remove", "a form variant"), &trem, err) || !int_set(pyjson_obj_get(vo, "hits_remove"), &threm, err)) {
                VEC_FREE(&trem);
                VEC_FREE(&threm);
                move_catalog_move_free(twin);
                goto fail;
            }
            remove_states(&twin->states, &trem);
            remove_hits(&twin->hits, &threm);
            extend_strs(&twin->notes, pyjson_obj_get(vo, "notes"), "a form variant's `notes`");
            while (at < cat->moves.n && cat->moves.v[at] != move) at++;
            if (at == cat->moves.n) util_die("apply_overrides: the move is not in the catalog (ValueError of list.index)");
            VEC_PUSH(&cat->moves, twin);
            memmove(&cat->moves.v[at + 2], &cat->moves.v[at + 1], (cat->moves.n - 2 - at) * sizeof *cat->moves.v);
            cat->moves.v[at + 1] = twin;
            VEC_FREE(&trem);
            VEC_FREE(&threm);
        }
    }
    v = pyjson_obj_get(mo, "air_variant");
    if ((is_type(v, PYJSON_OBJECT) || truthy(v)) && !apply_air_variant(cat, move, v, err)) goto fail; /* {} too: the air row as a copy */
    VEC_FREE(&rem);
    VEC_FREE(&hrem);
    return true;
fail:
    VEC_FREE(&rem);
    VEC_FREE(&hrem);
    return false;
}

static bool apply_extra(McCatalog *cat, const PyJson *em, char **err)
{
    const PyJson *v;
    McMove *mv;
    McVersion ver;
    JsonItems it;
    if (!is_type(em, PYJSON_OBJECT)) util_die("apply_overrides: an `extra_moves` item is not a dict (TypeError)");
    if (!pyjson_obj_get(em, "key") || !pyjson_obj_get(em, "name")) util_die("apply_overrides: an `extra_moves` item lacks `key` or `name` (KeyError)");
    mv = move_catalog_move_new(need_str(pyjson_obj_get(em, "key"), "`key`"), need_str(pyjson_obj_get(em, "name"), "`name`"));
    v = pyjson_obj_get(em, "command");
    set_str(&mv->command, v ? need_str(v, "`command`") : "");
    v = pyjson_obj_get(em, "kind");
    set_str(&mv->kind, v ? need_str(v, "`kind`") : "Special");
    ver = all_versions();
    VEC_PUSH(&mv->versions, ver);
    v = pyjson_obj_get(em, "form");
    if (truthy(v)) {
        mv->form = util_xstrdup(need_str(v, "`form`"));
        set_str(&mv->form_label, form_name(cat, mv->form));
    }
    it = iter_items(pyjson_obj_get(em, "states"), "`states`");
    for (size_t i = 0; i < it.n; i++) {
        int64_t g, a;
        McState *st;
        char *label;
        if (!move_catalog_ref(it.v[i], &g, &a, err)) {
            items_free(&it);
            move_catalog_move_free(mv);
            return false;
        }
        label = label_at(it.v[i], 2, "an `extra_moves` state");
        st = move_catalog_state_new(g, a);
        set_str(&st->label, label);
        free(label);
        st->custom_label = true;
        VEC_PUSH(&mv->states, st);
    }
    items_free(&it);
    it = iter_items(pyjson_obj_get(em, "hits"), "`hits`");
    for (size_t i = 0; i < it.n; i++) {
        PyJson *h0 = py_index(it.v[i], 0, "an `extra_moves` hit");
        int64_t no;
        bool ok = int_str0(h0, &no, err);
        McHit *hi;
        char *label;
        pyjson_free(h0);
        if (!ok) {
            items_free(&it);
            move_catalog_move_free(mv);
            return false;
        }
        label = label_at(it.v[i], 1, "an `extra_moves` hit");
        hi = move_catalog_hit_new(no);
        set_str(&hi->label, label);
        free(label);
        VEC_PUSH(&mv->hits, hi);
    }
    items_free(&it);
    VEC_PUSH(&cat->moves, mv);
    return true;
}

bool move_catalog_apply_overrides(McCatalog *cat, const char *override_dir, int char_id, const PyJson *overrides, char **err)
{
    PyJson *data = overrides ? pyjson_copy(overrides) : move_catalog_load_overrides(override_dir, char_id);
    const PyJson *v;
    bool ok = true;
    *err = NULL;
    if (!truthy(data)) {
        pyjson_free(data);
        return true;
    }
    cat->overrides_used = true;
    if (!cat->forms) cat->forms = move_catalog_parse_forms(data);
    v = dget(data, "moves", "the overrides");
    if (truthy(v)) {
        if (!is_type(v, PYJSON_OBJECT)) util_die("apply_overrides: `moves` is not a dict (AttributeError)");
        for (size_t i = 0; i < pyjson_obj_len(v) && ok; i++) ok = apply_move(cat, pyjson_obj_key(v, i), pyjson_obj_val(v, i), err);
    }
    if (ok && truthy(v = pyjson_obj_get(data, "extra_moves"))) {
        JsonItems it = iter_items(v, "`extra_moves`");
        for (size_t i = 0; i < it.n && ok; i++) ok = apply_extra(cat, it.v[i], err);
        items_free(&it);
    }
    if (ok && truthy(v = pyjson_obj_get(data, "state_labels"))) {
        if (!is_type(v, PYJSON_OBJECT)) util_die("apply_overrides: `state_labels` is not a dict (AttributeError)");
        for (size_t i = 0; i < pyjson_obj_len(v) && ok; i++) {
            PyJson *k = pyjson_new_string(pyjson_obj_key(v, i), pyjson_obj_keylen(v, i));
            int64_t g, a;
            ok = move_catalog_ref(k, &g, &a, err);
            pyjson_free(k);
            if (!ok) break;
            for (size_t m = 0; m < cat->moves.n; m++)
                for (size_t s = 0; s < cat->moves.v[m]->states.n; s++) {
                    McState *st = cat->moves.v[m]->states.v[s];
                    if (st->group == g && st->anim == a) {
                        set_str(&st->label, need_str(pyjson_obj_val(v, i), "a state label"));
                        st->custom_label = true;
                    }
                }
        }
    }
    if (ok && truthy(v = pyjson_obj_get(data, "hit_labels"))) {
        if (!is_type(v, PYJSON_OBJECT)) util_die("apply_overrides: `hit_labels` is not a dict (AttributeError)");
        for (size_t i = 0; i < pyjson_obj_len(v) && ok; i++) {
            PyJson *k = pyjson_new_string(pyjson_obj_key(v, i), pyjson_obj_keylen(v, i));
            int64_t no;
            ok = int_str0(k, &no, err);
            pyjson_free(k);
            if (!ok) break;
            for (size_t m = 0; m < cat->moves.n; m++)
                for (size_t h = 0; h < cat->moves.v[m]->hits.n; h++)
                    if (cat->moves.v[m]->hits.v[h]->atck_no == no) set_str(&cat->moves.v[m]->hits.v[h]->label, need_str(pyjson_obj_val(v, i), "a hit label"));
        }
    }
    pyjson_free(data);
    return ok;
}
