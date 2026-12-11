/* routine_run_effects: EffectWork, _EfWkC, _offsets, _hit_work_defines, _file, anchored, const_writes,
 * lw_writers, _Fx lifecycle, _in_file, _sync_master, _refresh, _lose, work list linking, and install(). */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "csrc.h"
#include "input_log.h"
#include "pyfloat.h"
#include "pyre.h"
#include "routine_run.h"
#include "routine_run_effects.h"
#include "routine_run_float.h"
#include "routine_run_priv.h"

static const int WALK_FREE[] = {RRX_W_PLS, RRX_W_PLS_ST, RRX_W_SHL, RRX_W_SHL_ST, RRX_W_DM};

/* ---- compiled patterns ---- */

static PyRe *re_lw_macro(void)
{
    return pyre_cached(
        "^\\s*#\\s*define\\s+((?:SHL|PLS)[0-9A-F]{2}_[0-9A-F]{2}_LW)\\s*\\(\\s*\\w+\\s*\\)\\s*"
        "\\(\\s*\\([^)]*\\*\\s*\\)\\s*(?:&\\s*\\(?\\s*\\w+\\s*\\)?\\s*->\\s*(?:obj_flag|obj_mtx)\\b|"
        "EF_WK\\s*\\(\\s*\\w+\\s*\\)\\s*->\\s*work\\b)",
        PYRE_M);
}

static PyRe *re_offset(void)
{
    return pyre_cached("^\\s*(?:struct\\s+)?[A-Za-z_]\\w*\\s*\\**\\s*\\(?\\**\\s*(\\w+)[^;]*;\\s*/\\*\\s*([0-9a-f]{3})\\b",
                       PYRE_M);
}

static PyRe *re_atck_flag_write(void)
{
    return pyre_cached("->\\s*atck_flag\\s*(?:[|]?=)(?!=)\\s*(?!0\\s*;)", 0);
}

static PyRe *re_member(void)
{
    return pyre_cached("^\\s*(Uint8|Sint8|Uint16|Sint16|Uint32|Sint32)\\s+(\\w+)\\s*(?:\\[[^\\]]*\\])?\\s*;", PYRE_M);
}

static PyRe *re_anchor_bad(void)
{
    return pyre_cached("\\bspd\\s*\\.\\s*x\\b|->\\s*pos\\s*=(?!=)|&\\s*\\w+\\s*->\\s*pos\\b|\\bpos\\s*\\.\\s*x\\s*(?:\\+\\+|--)",
                       0);
}

static PyRe *re_pos_x_write(void)
{
    return pyre_cached("(\\w+)\\s*->\\s*pos\\.x\\s*([-+*/]?=)(?!=)\\s*([^;]*);", 0);
}

static PyRe *re_anchor_rhs(void)
{
    return pyre_cached("^\\w+\\s*->\\s*master_w\\s*->\\s*pos\\.x$", 0);
}

static PyRe *re_offset_x(void)
{
    return pyre_cached("^DOT_X\\s*\\(\\s*(\\d+(?:\\.\\d*)?)f?\\s*\\)$", 0);
}

static PyRe *re_digits(void)
{
    return pyre_cached("^\\d+$", 0);
}

/* ---- _offsets ---- */

static StrMap offsets_cache;
static bool offsets_init;

const StrMap *routine_run_effects_offsets(void)
{
    input_log_note_join(calc_root(), "include/pl_work.h"); /* read once, but every call depends on it */
    if (!offsets_init) {
        smap_init(&offsets_cache);
        offsets_init = true;
    }
    if (!smap_len(&offsets_cache)) {
        char *path = util_path_join(calc_root(), "include/pl_work.h");
        char *text = util_read_text(path);
        free(path);
        if (text) {
            const char *p = strstr(text, "typedef struct PLAYER_WORK");
            size_t start = p ? (size_t)(p - text) : 0;
            PyReIter *it = pyre_finditer(re_offset(), text, start, PYRE_END);
            PyReMatch *m;
            while ((m = pyre_iter_next(it)) != NULL) {
                char *name = pyre_m_group(m, 1);
                char *hex = pyre_m_group(m, 2);
                int64_t val = 0;
                if (!smap_get(&offsets_cache, name, NULL) && util_py_int(hex, 16, &val)) {
                    smap_set(&offsets_cache, name, smap_val_i(val));
                }
                free(name);
                free(hex);
                pyre_match_free(m);
            }
            pyre_iter_free(it);
            free(text);
        }
    }
    return &offsets_cache;
}

/* ---- _hit_work_defines ---- */

static StrMap hw_defs_cache;
static bool hw_defs_init;

const StrMap *routine_run_effects_hit_work_defines(void)
{
    input_log_note_join(calc_root(), "include/hit_work.h");
    if (!hw_defs_init) {
        smap_init(&hw_defs_cache);
        hw_defs_init = true;
    }
    if (!smap_len(&hw_defs_cache)) {
        char *path = util_path_join(calc_root(), "include/hit_work.h");
        char *raw = util_read_text(path);
        free(path);
        if (raw) {
            char *stripped = csrc_strip_comments(raw);
            StrMap defs = code_timing_parse_defines(stripped);
            size_t it = 0;
            const char *k;
            SmapVal v;
            while (smap_next(&defs, &it, &k, &v)) smap_set(&hw_defs_cache, k, v);
            smap_free(&defs);
            free(stripped);
            free(raw);
        }
    }
    return &hw_defs_cache;
}

/* ---- anchored ---- */

bool routine_run_effects_anchored(const char *text)
{
    PyReMatch *bad = pyre_search(re_anchor_bad(), text, 0, PYRE_END);
    PyReFindall writes;
    bool ok = true;
    if (bad) {
        pyre_match_free(bad);
        return false;
    }
    writes = pyre_findall(re_pos_x_write(), text, 0, PYRE_END);
    if (!writes.n) {
        pyre_findall_free(&writes);
        return false;
    }
    for (size_t i = 0; i < writes.n; i++) {
        const char *op = writes.v[i * (size_t)writes.width + 1];
        char *rhs = util_py_strip(writes.v[i * (size_t)writes.width + 2]);
        if (!strcmp(op, "=")) {
            PyReMatch *m = pyre_match(re_anchor_rhs(), rhs, 0, PYRE_END);
            if (!m) ok = false;
            pyre_match_free(m);
        } else if (!strcmp(op, "+=") || !strcmp(op, "-=")) {
            PyReMatch *m = pyre_match(re_offset_x(), rhs, 0, PYRE_END);
            if (!m) {
                ok = false;
            } else {
                char *num = pyre_m_group(m, 1);
                double dv = 0.0;
                char *err = NULL;
                if (!pyfloat_from_str(num, &dv, &err) || dv > RRX_MAX_ANCHOR_OFFSET) ok = false;
                free(err);
                free(num);
                pyre_match_free(m);
            }
        } else {
            ok = false;
        }
        free(rhs);
        if (!ok) break;
    }
    pyre_findall_free(&writes);
    return ok;
}

/* ---- the preview's tables ---- */

static CItem citem_copy(const CItem *src)
{
    CItem c = *src;
    c.text = src->text ? util_xstrdup(src->text) : NULL;
    c.items = NULL;
    if (src->n) {
        c.items = util_xcalloc(src->n, sizeof *c.items);
        for (size_t i = 0; i < src->n; i++) c.items[i] = citem_copy(&src->items[i]);
    }
    return c;
}

static void citem_set_width(CItem *item, unsigned bits, bool is_unsigned)
{
    if (item->text) return;
    item->pointer_bits = bits;
    item->pointer_unsigned = is_unsigned;
    for (size_t i = 0; i < item->n; i++) citem_set_width(&item->items[i], bits, is_unsigned);
}

static bool int_type_width(const char *ty, unsigned *bits, bool *is_unsigned)
{
    *is_unsigned = ty[0] == 'U';
    if (!strcmp(ty, "Sint8") || !strcmp(ty, "Uint8")) *bits = 8;
    else if (!strcmp(ty, "Sint16") || !strcmp(ty, "Uint16")) *bits = 16;
    else if (!strcmp(ty, "Sint32") || !strcmp(ty, "Uint32")) *bits = 32;
    else return false;
    return true;
}

/* `typedef struct [TAG] { Sint16 x[4]; Sint16 y[4]; } NAME;` of the comment-stripped file text: its members (integer
 * scalars or arrays, each aligned to its own size, as the compiler lays them out), or NULL when NAME is not such a
 * struct or does not fit in the 24 bytes of spd and acc (include/pl_work.h:72-73). */
static RrViewStruct *rrx_view_struct(CalcArena *arena, const char *text, const char *name)
{
    StrBuf pat;
    PyReMatch *dm, *mm;
    PyReIter *it;
    RrViewStruct *vs = NULL;
    char *body;
    int64_t off = 0;
    bool ok = true;
    if (!text || !*name) return NULL;
    sb_init(&pat);
    sb_printf(&pat, "typedef[ \\t\\r\\n]+struct[ \\t\\r\\n]*\\w*[ \\t\\r\\n]*\\{([^}]*)\\}[ \\t\\r\\n]*%s[ \\t\\r\\n]*;", name);
    dm = pyre_search(pyre_cached(pat.s, PYRE_M), text, 0, PYRE_END);
    sb_free(&pat);
    if (!dm) return NULL;
    body = pyre_m_group(dm, 1);
    pyre_match_free(dm);
    vs = calc_arena_alloc(arena, sizeof *vs);
    it = pyre_finditer(pyre_cached("(\\w+)[ \\t\\r\\n]+(\\w+)[ \\t\\r\\n]*(?:\\[[ \\t]*(\\d+)[ \\t]*\\])?[ \\t\\r\\n]*;", 0), body, 0, PYRE_END);
    while (ok && (mm = pyre_iter_next(it)) != NULL) {
        char *ty = pyre_m_group(mm, 1), *mn = pyre_m_group(mm, 2), *cnt = pyre_m_start(mm, 3) >= 0 ? pyre_m_group(mm, 3) : NULL;
        unsigned bits = 0;
        bool uns = false;
        if (!int_type_width(ty, &bits, &uns) || vs->n >= 8) ok = false;
        else {
            int64_t sz = bits / 8, n = cnt ? (int64_t)strtoul(cnt, NULL, 10) : 1;
            off = (off + sz - 1) / sz * sz;
            vs->m[vs->n].name = calc_sym(mn);
            vs->m[vs->n].off = off;
            vs->m[vs->n].width = ROUTINE_RUN_WIDTH(bits, !uns);
            vs->m[vs->n].scalar = cnt == NULL;
            vs->n++;
            off += sz * n;
        }
        free(ty);
        free(mn);
        free(cnt);
        pyre_match_free(mm);
    }
    pyre_iter_free(it);
    free(body);
    return ok && vs->n && off <= 24 ? vs : NULL;
}

/* ---- a file's struct over another work's own area ---- */

enum { LAY_INT, LAY_FLOAT, LAY_VEC3, LAY_PTR };
typedef struct RrLayout RrLayout;
typedef struct RrLayMember {
    CalcSym name;
    int64_t off;   /* byte offset in the struct */
    int64_t size;  /* bytes of one element */
    int64_t count; /* elements: 1, or an array's length */
    int kind;
    int64_t width; /* LAY_INT: ROUTINE_RUN_WIDTH of an element */
} RrLayMember;
struct RrLayout {
    size_t n;
    RrLayMember *m;
};

/* A constant array length as the game's structs write them: numbers joined by + and - (src/shl06_01.c:29
 * `unk_18[0x1c - 0x18]`). */
static bool lay_const(const char *s, int64_t *out)
{
    int64_t total = 0;
    int sign = 1;
    bool want_num = true;
    while (*s) {
        if (isspace((unsigned char)*s)) {
            s++;
        } else if (want_num && isdigit((unsigned char)*s)) {
            char *end;
            long long v = strtoll(s, &end, 0);
            total += sign * (int64_t)v;
            s = end;
            want_num = false;
        } else if (!want_num && (*s == '+' || *s == '-')) {
            sign = *s == '-' ? -1 : 1;
            s++;
            want_num = true;
        } else {
            return false;
        }
    }
    if (want_num) return false;
    *out = total;
    return true;
}

/* `typedef struct [TAG] { ... } NAME;` of the comment-stripped text as the compiler lays it out for the SH-4: Sint8 to
 * Uint32, Float, VEC3 (three Floats, include/types.h), pointers (4 bytes) and arrays of them with constant lengths, each
 * aligned to its size (at most 4). NULL for any other member or when NAME is not there. Cached for the process. */
static const RrLayout *rrx_layout(const char *text, const char *name)
{
    static StrMap cache;
    static bool cache_init;
    StrBuf key, pat;
    PyReMatch *dm;
    SmapVal sv;
    RrLayout *lay = NULL;
    if (!text || !name || !*name) return NULL;
    if (!cache_init) {
        smap_init(&cache);
        cache_init = true;
    }
    sb_init(&key);
    sb_printf(&key, "%p:%s", (const void *)text, name);
    if (smap_get(&cache, key.s, &sv)) {
        sb_free(&key);
        return sv.p;
    }
    sb_init(&pat);
    sb_printf(&pat, "typedef[ \\t\\r\\n]+struct[ \\t\\r\\n]*\\w*[ \\t\\r\\n]*\\{([^}]*)\\}[ \\t\\r\\n]*%s[ \\t\\r\\n]*;", name);
    dm = pyre_search(pyre_cached(pat.s, PYRE_M), text, 0, PYRE_END);
    sb_free(&pat);
    if (dm) {
        char *body = pyre_m_group(dm, 1);
        StrList decls = util_py_split(body, ";");
        bool ok = true;
        int64_t off = 0;
        pyre_match_free(dm);
        lay = util_xcalloc(1, sizeof *lay);
        for (size_t i = 0; ok && i < decls.n; i++) {
            char *d = util_py_strip(decls.v[i]);
            char *p = d;
            char ty[64];
            size_t tl = 0;
            if (!*p) {
                free(d);
                continue;
            }
            for (bool again = true; again;) {
                again = false;
                static const char *quals[] = {"const ", "volatile ", "struct "};
                for (size_t q = 0; q < 3; q++)
                    if (!strncmp(p, quals[q], strlen(quals[q]))) {
                        p += strlen(quals[q]);
                        while (isspace((unsigned char)*p)) p++;
                        again = true;
                    }
            }
            while ((isalnum((unsigned char)*p) || *p == '_') && tl + 1 < sizeof ty) ty[tl++] = *p++;
            ty[tl] = '\0';
            StrList dl = util_py_split(p, ",");
            for (size_t j = 0; ok && j < dl.n; j++) {
                const char *q = dl.v[j];
                bool ptr = false;
                char mn[64];
                size_t ml = 0;
                int64_t count = 1, size = 0, width = 0;
                int kind = LAY_INT;
                while (isspace((unsigned char)*q) || *q == '*') ptr |= *q++ == '*';
                while ((isalnum((unsigned char)*q) || *q == '_') && ml + 1 < sizeof mn) mn[ml++] = *q++;
                mn[ml] = '\0';
                while (isspace((unsigned char)*q)) q++;
                if (*q == '[') {
                    const char *close = strchr(q, ']');
                    char *expr = close ? util_xstrndup(q + 1, (size_t)(close - q - 1)) : NULL;
                    ok = expr && lay_const(expr, &count) && count > 0;
                    free(expr);
                    q = close ? close + 1 : q;
                    while (isspace((unsigned char)*q)) q++;
                }
                if (!ml || *q) ok = false;
                unsigned bits = 0;
                bool uns = false;
                if (!ok) break;
                if (ptr) {
                    kind = LAY_PTR;
                    size = 4;
                } else if (int_type_width(ty, &bits, &uns)) {
                    size = bits / 8;
                    width = ROUTINE_RUN_WIDTH(bits, !uns);
                } else if (!strcmp(ty, "Float")) {
                    kind = LAY_FLOAT;
                    size = 4;
                } else if (!strcmp(ty, "VEC3")) {
                    kind = LAY_VEC3;
                    size = 12;
                } else {
                    ok = false;
                    break;
                }
                int64_t align = size < 4 ? size : 4;
                off = (off + align - 1) / align * align;
                lay->m = util_xrealloc(lay->m, (lay->n + 1) * sizeof *lay->m);
                lay->m[lay->n++] = (RrLayMember){calc_sym(mn), off, size, count, kind, width};
                off += size * count;
            }
            strlist_free(&dl);
            free(d);
        }
        strlist_free(&decls);
        free(body);
        if (!ok || !lay->n) {
            free(lay->m);
            free(lay);
            lay = NULL;
        }
    }
    smap_set(&cache, key.s, smap_val_p(lay));
    sb_free(&key);
    return lay;
}

/* The struct a file lays over field of its works: the T of its `#define NAME( w ) ( ( T * )&( w )->field )` macros
 * (src/shl06_01.c:40 SHL06_01_LW over obj_mtx), when they name one T only; NULL otherwise. */
static const RrLayout *rrx_own_layout(const RrxFile *f, const char *field)
{
    StrBuf pat;
    PyReIter *it;
    PyReMatch *mm;
    char *ty = NULL;
    bool one = true;
    if (!f || !f->stripped) return NULL;
    sb_init(&pat);
    sb_printf(&pat, "^[ \\t]*#[ \\t]*define[ \\t]+\\w+[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*\\([ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\*[ \\t]*\\)"
                    "[ \\t]*&[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*->[ \\t]*%s[ \\t]*\\)[ \\t]*$", field);
    it = pyre_finditer(pyre_cached(pat.s, PYRE_M), f->stripped, 0, PYRE_END);
    sb_free(&pat);
    while ((mm = pyre_iter_next(it)) != NULL) {
        char *param = pyre_m_group(mm, 1), *t = pyre_m_group(mm, 2), *use = pyre_m_group(mm, 3);
        if (!strcmp(param, use)) {
            if (!ty) ty = util_xstrdup(t);
            else if (strcmp(ty, t)) one = false;
        }
        free(param);
        free(t);
        free(use);
        pyre_match_free(mm);
    }
    pyre_iter_free(it);
    const RrLayout *lay = ty && one ? rrx_layout(f->stripped, ty) : NULL;
    free(ty);
    return lay;
}

bool rr_lw_ptr(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->owner && v.u.opaque->member &&
           !strcmp(v.u.opaque->label, "lw_member");
}

/* p[k] of a pointer to a member of a live effect's own area (src/pls00_01.c:13,51,62-64,87-88: Float *ofs_p =
 * &PLS00_01_LW( ew )->x, then ofs_p[1] is y): the own member k elements past it, laid out as the file's struct over
 * its work (rrx_layout), which must be of the same kind and size; *key names it ("name" or "name[i]"). */
static RrStatus rr_lw_ptr_key(RrMachine *m, CalcVal p, int64_t k, CalcSym *key)
{
    const RrOpaque *o = p.u.opaque;
    const RrxFile *f = NULL;
    if (!m->fx) return rr_unknown("a pointer into a work's own area the run does not hold");
    for (int l = 0; l <= RRX_W_DM && !f; l++)
        for (RrWork *w = m->fx->top[l]; w && !f; w = w->fx->behind)
            if (w->fx->linked && w->fx->own == o->owner) f = routine_run_effects_file(w->fx->stem);
    if (!f || !f->stripped) return rr_unknown("a pointer into a work's own area the run does not hold");
    PyReIter *it = pyre_finditer(pyre_cached("^[ \\t]*#[ \\t]*define[ \\t]+\\w+[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*\\([ \\t]*"
                                             "\\([ \\t]*(\\w+)[ \\t]*\\*[ \\t]*\\)[ \\t]*&[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*->"
                                             "[ \\t]*\\w+[ \\t]*\\)[ \\t]*$", PYRE_M),
                                 f->stripped, 0, PYRE_END);
    PyReMatch *mm;
    CalcSym found = NULL;
    bool clash = false;
    while ((mm = pyre_iter_next(it)) != NULL) {
        char *param = pyre_m_group(mm, 1), *ty = pyre_m_group(mm, 2), *use = pyre_m_group(mm, 3);
        const RrLayout *lay = strcmp(param, use) ? NULL : rrx_layout(f->stripped, ty);
        const RrLayMember *vm = NULL;
        for (size_t i = 0; lay && i < lay->n && !vm; i++)
            if (!strcmp(lay->m[i].name, o->member) && lay->m[i].count == 1) vm = &lay->m[i];
        if (vm) {
            int64_t off = vm->off + k * vm->size;
            CalcSym got = NULL;
            for (size_t i = 0; i < lay->n && !got; i++) {
                const RrLayMember *c = &lay->m[i];
                if (off < c->off || off >= c->off + c->size * c->count) continue;
                if (c->kind != vm->kind || c->size != vm->size || (off - c->off) % c->size) break;
                StrBuf kb;
                sb_init(&kb);
                if (c->count > 1) sb_printf(&kb, "%s[%d]", c->name, (int)((off - c->off) / c->size));
                else sb_printf(&kb, "%s", c->name);
                got = calc_sym(kb.s);
                sb_free(&kb);
            }
            if (!got || (found && found != got)) clash = true;
            else found = got;
        }
        free(param);
        free(ty);
        free(use);
        pyre_match_free(mm);
    }
    pyre_iter_free(it);
    if (!found || clash)
        return rr_unknown("an index from a member of a work's own area the run does not read: %s[%lld]", o->member,
                          (long long)k);
    *key = found;
    return RS_OK;
}

RrStatus rr_lw_ptr_load(RrMachine *m, CalcVal p, CalcVal idx, CalcVal *out)
{
    CalcSym key;
    if (idx.kind != CV_INT) return rr_unknown("an index from a member of a work's own area the run does not hold");
    RrStatus st = rr_lw_ptr_key(m, p, idx.u.i, &key);
    if (st != RS_OK) return st;
    RrLocal l = {p.u.opaque->owner};
    *out = routine_run_local_get(&l, key);
    return RS_OK;
}

/* p[k] = v: an integer member keeps its width (routine_run_local_set); a Float member keeps the number, which
 * routine_run_local_get reads back as a float (src/pls00_01.c:87-88). */
RrStatus rr_lw_ptr_store(RrMachine *m, CalcVal p, CalcVal idx, CalcVal v)
{
    CalcSym key;
    if (idx.kind != CV_INT) return rr_unknown("an index from a member of a work's own area the run does not hold");
    RrStatus st = rr_lw_ptr_key(m, p, idx.u.i, &key);
    if (st != RS_OK) return st;
    RrWork *own = p.u.opaque->owner;
    const char *br = strchr(key, '[');
    CalcSym base = br ? calc_sym_n(key, (size_t)(br - key)) : key;
    if (own->ftypes && smap_get(own->ftypes, base, NULL)) {
        if (v.kind == CV_INT) v = calc_f32((float)v.u.i);
        calc_map_set(own->local, key, v.kind == CV_F32 ? v : calc_none());
        return RS_OK;
    }
    RrLocal l = {own};
    routine_run_local_set(&l, key, v);
    return RS_OK;
}

bool rr_own_view(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->lay && v.u.opaque->own_lay && v.u.opaque->owner &&
           !strcmp(v.u.opaque->label, "own_view");
}

/* The size of a struct of the file as the compiler lays it out: the end of its last member, rounded up to the
 * alignment of its widest member (at most 4, as rrx_layout aligns them). */
static int64_t lay_size(const RrLayout *l)
{
    int64_t end = 0, al = 1;
    for (size_t i = 0; i < l->n; i++) {
        const RrLayMember *c = &l->m[i];
        int64_t a = c->size < 4 ? c->size : 4;
        if (c->off + c->size * c->count > end) end = c->off + c->size * c->count;
        if (a > al) al = a;
    }
    return (end + al - 1) / al * al;
}

/* The bytes of the own area: obj_mtx is a MATRIX of 0x40 bytes (include/pl_work.h:76-77, 088 to 0c8), or the own
 * struct when that is larger; any other field holds the own struct only. */
static int64_t own_field_size(const RrOpaque *o)
{
    int64_t s = lay_size(o->own_lay);
    return !strcmp(o->member, "obj_mtx") && s < 0x40 ? 0x40 : s;
}

/* The own member holding the byte at off of the own area, the key of its element there and that element's first byte.
 * The area holds records of the own struct one after another as far as the field goes (src/shl2d_02.c:8-14: four
 * SHL2D_02_REC of 16 bytes in obj_mtx); an element of record r after the first is keyed "name[rec r]". */
static const RrLayMember *own_at(const RrOpaque *o, int64_t off, StrBuf *key, int64_t *start)
{
    int64_t s = lay_size(o->own_lay);
    if (off < 0 || s <= 0 || off >= own_field_size(o)) return NULL;
    int64_t r = off / s, in = off % s;
    for (size_t i = 0; i < o->own_lay->n; i++) {
        const RrLayMember *c = &o->own_lay->m[i];
        if (in < c->off || in >= c->off + c->size * c->count) continue;
        int64_t k = (in - c->off) / c->size;
        if (c->count > 1) sb_printf(key, "%s[%d]", c->name, (int)k);
        else sb_printf(key, "%s", c->name);
        if (r > 0) sb_printf(key, "[rec %d]", (int)r);
        *start = r * s + c->off + k * c->size;
        return c;
    }
    return NULL;
}

/* The bytes [off, off + size) of the own area, little-endian as the SH-4 stores them, from its integer members (an
 * element never written reads 0: src/hit_work.c:92 clears the work). false when a byte is not in an integer member
 * or its member's value is not held. */
static bool own_bytes(RrMachine *m, const RrOpaque *o, int64_t off, int64_t size, uint32_t *bits)
{
    uint32_t v = 0;
    RrLocal *l = routine_run_local_new(m->arena, o->owner);
    for (int64_t b = 0; b < size; b++) {
        StrBuf key;
        int64_t start;
        sb_init(&key);
        const RrLayMember *om = own_at(o, off + b, &key, &start);
        if (!om || om->kind != LAY_INT) {
            sb_free(&key);
            return false;
        }
        int64_t j = off + b - start;
        CalcVal e = routine_run_local_get(l, calc_sym(key.s));
        sb_free(&key);
        if (e.kind != CV_INT) return false;
        v |= (uint32_t)(((uint64_t)e.u.i >> (8 * j)) & 0xff) << (8 * b);
    }
    *bits = v;
    return true;
}

/* A Float at off of the own area: the own Float member there, or four bytes of its integer members. */
static bool own_float(RrMachine *m, const RrOpaque *o, int64_t off, CalcVal *out)
{
    RrLocal *l = routine_run_local_new(m->arena, o->owner);
    StrBuf key;
    int64_t start;
    sb_init(&key);
    const RrLayMember *om = own_at(o, off, &key, &start);
    if (om && om->kind == LAY_FLOAT && start == off) {
        CalcVal v = routine_run_local_get(l, calc_sym(key.s));
        sb_free(&key);
        if (v.kind != CV_F32) return false;
        *out = v;
        return true;
    }
    sb_free(&key);
    uint32_t bits;
    if (!own_bytes(m, o, off, 4, &bits)) return false;
    float f;
    memcpy(&f, &bits, sizeof f);
    *out = calc_f32(f);
    return true;
}

/* The view's member name, element idx (-1: the member itself, which must not be an array), and its byte offset. */
static RrStatus own_view_at(const RrOpaque *o, const char *name, int64_t idx, const RrLayMember **vm_out, int64_t *off)
{
    const RrLayMember *vm = NULL;
    for (size_t i = 0; i < o->lay->n && !vm; i++)
        if (!strcmp(o->lay->m[i].name, name)) vm = &o->lay->m[i];
    if (!vm) return rr_unknown("a member the struct view does not have: %s", name);
    if (idx < 0 && vm->count != 1) return rr_unknown("an array of a struct over a work's own area used whole: %s", name);
    if (idx >= vm->count) return rr_unknown("an index past the array of a struct over a work's own area: %s", name);
    *vm_out = vm;
    *off = o->row + vm->off + (idx < 0 ? 0 : idx) * vm->size; /* row: the struct's byte offset in the area */
    return RS_OK;
}

/* view + k of a pointer to a struct over a work's own area (src/shl2d_02.c:131,154 rec ++, :155 rec[1]): the struct k
 * on. As C allows, it may point one past the area's end, where it reads nothing. */
RrStatus rr_own_view_move(RrMachine *m, CalcVal view, int64_t k, CalcVal *out)
{
    const RrOpaque *o = view.u.opaque;
    int64_t row = o->row + k * lay_size(o->lay);
    if (row < 0 || row > own_field_size(o))
        return rr_unknown("a struct pointer moved outside a work's own area: %s", o->member);
    RrOpaque *n = routine_run_opaque_new(m->arena, o->label);
    *n = *o;
    n->row = row;
    *out = routine_run_val_opaque(n);
    return RS_OK;
}

RrStatus rr_own_view_elem(RrMachine *m, CalcVal view, const char *name, int64_t idx, CalcVal *out)
{
    const RrOpaque *o = view.u.opaque;
    const RrLayMember *vm;
    int64_t off;
    RrStatus st = own_view_at(o, name, idx, &vm, &off);
    if (st != RS_OK) return st;
    if (vm->kind == LAY_INT) {
        uint32_t bits;
        if (!own_bytes(m, o, off, vm->size, &bits))
            return rr_unknown("a member over a work's own area the run does not hold: %s", name);
        *out = calc_int(routine_run_wrap((int64_t)bits, routine_run_width_bits(vm->width), routine_run_width_signed(vm->width)));
        return RS_OK;
    }
    if (vm->kind == LAY_FLOAT) {
        if (!own_float(m, o, off, out))
            return rr_unknown("a member over a work's own area the run does not hold: %s", name);
        return RS_OK;
    }
    if (vm->kind == LAY_VEC3) {
        RrScratch *v = routine_run_scratch_new(m->arena);
        v->vector = true;
        for (int a = 0; a < 3; a++)
            if (!own_float(m, o, off + 4 * a, &v->xyz[a]))
                return rr_unknown("a member over a work's own area the run does not hold: %s", name);
        *out = routine_run_val_scratch(v);
        return RS_OK;
    }
    return rr_unknown("a pointer of a struct over a work's own area: %s", name);
}

RrStatus rr_own_view_member(RrMachine *m, CalcVal view, const char *name, CalcVal *out)
{
    return rr_own_view_elem(m, view, name, -1, out);
}

/* Store bits (or an unknown value, known false) in the bytes [off, off + size) of the own area's integer members. An
 * element the store covers only in part keeps its other bytes, which must then be held. */
static bool own_put_bytes(RrMachine *m, const RrOpaque *o, int64_t off, int64_t size, uint32_t bits, bool known)
{
    RrLocal *l = routine_run_local_new(m->arena, o->owner);
    for (int64_t b = 0; b < size;) {
        StrBuf key;
        int64_t start; /* the element's first byte */
        sb_init(&key);
        const RrLayMember *om = own_at(o, off + b, &key, &start);
        if (!om || om->kind != LAY_INT) {
            sb_free(&key);
            return false;
        }
        CalcSym k = calc_sym(key.s);
        sb_free(&key);
        bool whole = start >= off && start + om->size <= off + size;
        CalcVal old = whole ? calc_int(0) : routine_run_local_get(l, k);
        if (!whole && known && old.kind != CV_INT) return false;
        uint64_t e = old.kind == CV_INT ? (uint64_t)old.u.i : 0;
        for (int64_t j = 0; j < om->size; j++) {
            int64_t at = start + j;
            if (at < off || at >= off + size) continue;
            e &= ~((uint64_t)0xff << (8 * j));
            e |= (uint64_t)((bits >> (8 * (at - off))) & 0xff) << (8 * j);
        }
        routine_run_local_set(l, k, known ? calc_int((int64_t)e) : calc_none());
        b = start + om->size - off;
    }
    return true;
}

/* A Float stored at off: in the own Float member there, or in four bytes of integer members. */
static bool own_put_float(RrMachine *m, const RrOpaque *o, int64_t off, CalcVal v)
{
    StrBuf key;
    int64_t start;
    sb_init(&key);
    const RrLayMember *om = own_at(o, off, &key, &start);
    if (om && om->kind == LAY_FLOAT && start == off) {
        if (v.kind == CV_INT) v = calc_f32((float)v.u.i);
        if (v.kind == CV_DBL) v = calc_f32((float)v.u.d);
        calc_map_set(o->owner->local, calc_sym(key.s), v.kind == CV_F32 ? v : calc_none());
        sb_free(&key);
        return true;
    }
    sb_free(&key);
    uint32_t bits = 0;
    bool known = v.kind == CV_F32 || v.kind == CV_DBL || v.kind == CV_INT;
    if (known) {
        float f = v.kind == CV_F32 ? v.u.f : v.kind == CV_DBL ? (float)v.u.d : (float)v.u.i;
        memcpy(&bits, &f, sizeof bits);
    }
    return own_put_bytes(m, o, off, 4, bits, known);
}

RrStatus rr_own_view_set(RrMachine *m, CalcVal view, const char *name, int64_t idx, CalcVal v)
{
    const RrOpaque *o = view.u.opaque;
    const RrLayMember *vm;
    int64_t off;
    RrStatus st = own_view_at(o, name, idx, &vm, &off);
    if (st != RS_OK) return st;
    bool ok = false;
    if (vm->kind == LAY_INT) {
        if (v.kind == CV_F32 || v.kind == CV_DBL) { /* C converts a float stored in an integer toward zero */
            double d = v.kind == CV_F32 ? v.u.f : v.u.d;
            if (!(d > -2147483649.0 && d < 4294967296.0)) return rr_unknown("a float out of an integer's range");
            v = calc_int((int64_t)d);
        }
        ok = own_put_bytes(m, o, off, vm->size, v.kind == CV_INT ? (uint32_t)v.u.i : 0, v.kind == CV_INT);
    } else if (vm->kind == LAY_FLOAT) {
        ok = own_put_float(m, o, off, v);
    } else if (vm->kind == LAY_VEC3) {
        if (v.kind != CV_SCRATCH || !v.u.scratch->vector) return rr_unknown("a VEC3 store over a work's own area: %s", name);
        ok = true;
        for (int a = 0; a < 3 && ok; a++) ok = own_put_float(m, o, off + 4 * a, v.u.scratch->xyz[a]);
    } else {
        return rr_unknown("a pointer store over a work's own area: %s", name);
    }
    return ok ? RS_OK : rr_unknown("a store over a work's own area the run does not lay out: %s", name);
}

/* *dst = *src of two pointers to the same struct over own areas (src/shl2d_02.c:155 *rec = rec[1]): every member
 * element is copied, and one the run does not hold is not held in dst either. */
RrStatus rr_own_view_copy(RrMachine *m, CalcVal dst, CalcVal src)
{
    const RrLayout *lay = dst.u.opaque->lay;
    if (src.u.opaque->lay != lay) return rr_unknown("a struct copy between different structs over a work's own area");
    for (size_t i = 0; i < lay->n; i++) {
        const RrLayMember *c = &lay->m[i];
        if (c->kind == LAY_PTR) return rr_unknown("a struct copy of a pointer member over a work's own area: %s", c->name);
        for (int64_t e = 0; e < c->count; e++) {
            int64_t idx = c->count > 1 ? e : -1;
            CalcVal v;
            RrStatus st = rr_own_view_elem(m, src, c->name, idx, &v);
            if (st == RS_UNKNOWN && c->kind != LAY_VEC3) v = calc_none();
            else if (st != RS_OK) return st;
            if ((st = rr_own_view_set(m, dst, c->name, idx, v)) != RS_OK) return st;
        }
    }
    return RS_OK;
}

/* int_tables as C reads them, for a preview: a table declared [A][B] whose initializer lists A * B values without
 * inner braces (shl06_01.c: shl06_01_pos_tbl[16][2]) is nested into A rows of B; a table of pointers whose
 * entries are each a table of the file or a row of one (shl06_01_ofs_b_tbl[16] = { shl06_01_ofs_b[0], ... }) holds
 * copies of those rows. Any other shape stays as int_tables has it, or absent. */
/* An array bound as the game's files write it: a number or a constant expression of numbers
 * (src/pls0e_00.c:14 `[5][4 * 2]`); 0 when it is not one. */
static size_t rrx_dim(const char *s)
{
    CEnv env = {NULL, NULL};
    CEvalResult r = csrc_c_eval(s, &env);
    size_t n = r.status == CEVAL_OK && r.value > 0 && r.value < 0x10000 ? (size_t)r.value : 0;
    csrc_eval_free(&r);
    return n;
}

/* A table declared [A][B] whose A rows each list B values lies in memory as A * B values in a row; a pointer made
 * from one of its rows walks on into the next rows (src/pls0e_00.c:14-20,117-120: ofs = pls0e_00_ofs_tbl[0],
 * ofs += ( ( ew->dir & 15 ) - 1 ) * 8 + ...). Kept in out under NAME"[]" (no C name has brackets) as the A * B
 * values, for that pointer only. c is NAME's table as out holds it; any other shape adds nothing. */
static void rrx_flat_rows_add(StrMap *out, const char *name, const CItem *c, size_t a, size_t b)
{
    SmapVal cv;
    bool whole = c->n == a && c->pointer_bits;
    for (size_t r = 0; whole && r < a; r++) {
        whole = !c->items[r].text && c->items[r].n == b;
        for (size_t k = 0; whole && k < b; k++) whole = c->items[r].items[k].text != NULL;
    }
    if (whole) {
        CItem *fl = util_xcalloc(1, sizeof *fl);
        StrBuf key;
        fl->items = util_xcalloc(a * b, sizeof *fl->items);
        fl->n = a * b;
        fl->pointer_bits = c->pointer_bits;
        fl->pointer_unsigned = c->pointer_unsigned;
        for (size_t r = 0; r < a; r++)
            for (size_t k = 0; k < b; k++) fl->items[r * b + k] = citem_copy(&c->items[r].items[k]);
        sb_init(&key);
        sb_printf(&key, "%s[]", name);
        if (smap_get(out, key.s, &cv)) {
            csrc_item_free(cv.p);
            free(cv.p);
        }
        smap_set(out, key.s, smap_val_p(fl));
        sb_free(&key);
    }
}

/* The same NAME"[]" rows for the tables a routine declares in its own body (rr_itables): a static table inside a
 * function lies in memory the same way (src/shl28_01.c:105,161-166: ofs = shl28_01_ofs_tbl[0], ofs += 2 reads
 * shl28_01_ofs_tbl[1][0] and [1][1]). Only tables with inner braces on every row are added; the routine's tables
 * keep the shape csrc_parse_int_tables gives them. */
void rrx_flat_local_tables(StrMap *tables, const char *text)
{
    static const char *types = "(Uint8|Uint16|Uint32|Sint8|Sint16|Sint32)";
    StrBuf pat;
    PyReIter *it;
    PyReMatch *m;
    sb_init(&pat);
    sb_printf(&pat, "(?:static\\s+)?(?:const\\s+)?%s\\s+(\\w+)\\s*\\[([^\\]\\[]+)\\]\\s*\\[([^\\]\\[]+)\\]\\s*=\\s*\\{", types);
    it = pyre_finditer(pyre_cached(pat.s, 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *name = pyre_m_group(m, 2), *sa = pyre_m_group(m, 3), *sb = pyre_m_group(m, 4);
        size_t a = rrx_dim(sa), b = rrx_dim(sb);
        SmapVal cv;
        if (a && b && smap_get(tables, name, &cv)) rrx_flat_rows_add(tables, name, cv.p, a, b);
        free(name);
        free(sa);
        free(sb);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    sb_free(&pat);
}

static void rrx_preview_tables(StrMap *out, const StrMap *tables, const char *text)
{
    static const char *types = "(Uint8|Uint16|Uint32|Sint8|Sint16|Sint32)";
    StrBuf pat;
    PyReIter *it;
    PyReMatch *m;
    size_t ti = 0;
    const char *tk;
    SmapVal tv;
    smap_init(out);
    while (smap_next(tables, &ti, &tk, &tv)) {
        CItem *c = util_xmalloc(sizeof *c);
        *c = citem_copy(tv.p);
        smap_set(out, tk, smap_val_p(c));
    }
    sb_init(&pat);
    sb_printf(&pat, "(?:static\\s+)?(?:const\\s+)?%s\\s+(\\w+)\\s*\\[([^\\]\\[]+)\\]\\s*\\[([^\\]\\[]+)\\]\\s*=\\s*\\{", types);
    it = pyre_finditer(pyre_cached(pat.s, 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *name = pyre_m_group(m, 2), *sa = pyre_m_group(m, 3), *sb = pyre_m_group(m, 4);
        size_t a = rrx_dim(sa), b = rrx_dim(sb);
        SmapVal cv;
        if (a && b && smap_get(out, name, &cv)) {
            CItem *c = cv.p;
            bool flat = c->n == a * b;
            for (size_t i = 0; flat && i < c->n; i++) flat = c->items[i].text != NULL;
            if (flat) {
                CItem *rows = util_xcalloc(a, sizeof *rows);
                for (size_t r = 0; r < a; r++) {
                    rows[r].items = util_xcalloc(b, sizeof *rows[r].items);
                    rows[r].n = b;
                    rows[r].pointer_bits = c->pointer_bits;
                    rows[r].pointer_unsigned = c->pointer_unsigned;
                    for (size_t k = 0; k < b; k++) rows[r].items[k] = c->items[r * b + k];
                }
                free(c->items);
                c->items = rows;
                c->n = a;
            }
            rrx_flat_rows_add(out, name, c, a, b);
        }
        free(name);
        free(sa);
        free(sb);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    sb_clear(&pat);
    sb_printf(&pat, "(?:static\\s+)?(?:const\\s+)?%s\\s*\\*\\s*(\\w+)\\s*\\[\\s*(\\d*)\\s*\\]\\s*=\\s*\\{", types);
    it = pyre_finditer(pyre_cached(pat.s, 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        int64_t start = pyre_m_end(m, 0) - 1;
        int64_t end = csrc_match_brace(text, start);
        char *ty = pyre_m_group(m, 1), *name = pyre_m_group(m, 2), *size = pyre_m_group(m, 3);
        unsigned bits = 0;
        bool uns = false;
        if (end > start && int_type_width(ty, &bits, &uns) && !smap_get(out, name, NULL)) {
            char *body = util_xstrndup(text + start + 1, (size_t)(end - start - 1));
            CItem list = csrc_brace_items(body);
            bool ok = list.n > 0 && (!size[0] || list.n == strtoul(size, NULL, 10));
            CItem *rows = ok ? util_xcalloc(list.n, sizeof *rows) : NULL;
            for (size_t i = 0; ok && i < list.n; i++) {
                PyReMatch *e = list.items[i].text
                    ? pyre_fullmatch(pyre_cached("\\s*(\\w+)\\s*(?:\\[\\s*(\\d+)\\s*\\])?\\s*", 0), list.items[i].text, 0, PYRE_END)
                    : NULL;
                ok = false;
                if (e) {
                    char *tn = pyre_m_group(e, 1);
                    SmapVal rv;
                    if (smap_get(out, tn, &rv)) {
                        const CItem *src = rv.p;
                        if (pyre_m_start(e, 2) >= 0) {
                            char *ix = pyre_m_group(e, 2);
                            size_t k = strtoul(ix, NULL, 10);
                            free(ix);
                            if (k < src->n && !src->items[k].text) src = &src->items[k];
                            else src = NULL;
                        }
                        if (src && !src->text && src->pointer_bits == bits && src->pointer_unsigned == uns) {
                            rows[i] = citem_copy(src);
                            ok = true;
                        }
                    }
                    free(tn);
                    pyre_match_free(e);
                }
                if (!ok)
                    for (size_t j = 0; j < i; j++) csrc_item_free(&rows[j]);
            }
            if (ok) {
                CItem *c = util_xcalloc(1, sizeof *c);
                c->items = rows;
                c->n = list.n;
                citem_set_width(c, bits, uns);
                smap_set(out, name, smap_val_p(c));
            } else {
                free(rows);
            }
            csrc_item_free(&list);
            free(body);
        }
        free(ty);
        free(name);
        free(size);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    sb_free(&pat);
}

/* ---- _file ---- */

static StrMap files_cache;
static StrMap files_reads; /* stem -> InputLog *: what filling the entry read */
static bool files_init;

static int64_t width_for_type(const char *ty)
{
    if (!strcmp(ty, "Uint8")) return ROUTINE_RUN_WIDTH(8, false);
    if (!strcmp(ty, "Sint8")) return ROUTINE_RUN_WIDTH(8, true);
    if (!strcmp(ty, "Uint16")) return ROUTINE_RUN_WIDTH(16, false);
    if (!strcmp(ty, "Sint16")) return ROUTINE_RUN_WIDTH(16, true);
    if (!strcmp(ty, "Uint32")) return ROUTINE_RUN_WIDTH(32, false);
    return ROUTINE_RUN_WIDTH(32, true);
}

static void collect_lw_macros(CalcSet *dst, const char *text)
{
    PyReFindall found = pyre_findall(re_lw_macro(), text, 0, PYRE_END);
    for (size_t i = 0; i < found.n; i++) calc_set_add(dst, calc_sym(found.v[i]));
    pyre_findall_free(&found);
}

const RrxFile *routine_run_effects_file(const char *stem)
{
    SmapVal sv;
    const RrShotSrc *loaded;
    RrxFile *f;
    InputLog *reads;
    char *rel, *path, *raw, *text;
    PyReIter *it;
    PyReMatch *m;
    StrMap fdefs;
    const StrMap *hw;
    size_t di;
    const char *dk;
    SmapVal dv;

    if (!files_init) {
        smap_init(&files_cache);
        files_init = true;
    }
    const char *key;
    const char *root = routine_run_shot_file_root(stem, &key); /* a staged copy during a preview run on it */
    if (smap_get(&files_cache, key, &sv)) {
        input_log_capture_replay(&files_reads, key);
        return sv.p;
    }
    reads = input_log_capture_begin();

    loaded = routine_run_shot_src(stem);
    if (!loaded) {
        input_log_capture_end(&files_reads, key, reads);
        smap_set(&files_cache, key, smap_val_p(NULL));
        return NULL;
    }

    {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "src/%s.c", stem);
        rel = sb_take(&sb);
    }
    path = util_path_join(root, rel);
    free(rel);
    raw = util_read_text(path);
    free(path);
    if (!raw) util_die("routine_run_effects: cannot read src/%s.c", stem);
    text = csrc_strip_comments(raw);
    free(raw);

    f = util_xcalloc(1, sizeof *f);
    f->stem = calc_sym(stem);
    f->funcs = &loaded->funcs;
    f->statics = routine_run_file_statics(stem);
    smap_init(&f->ltypes);
    it = pyre_finditer(re_member(), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *ty = pyre_m_group(m, 1);
        char *name = pyre_m_group(m, 2);
        smap_set(&f->ltypes, name, smap_val_i(width_for_type(ty)));
        free(ty);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    smap_init(&f->ftypes);
    /* `Float x ;`, `Float t[4] ;` and a list of them, `Float x, y ;` (src/pls00_01.c:8-10) */
    it = pyre_finditer(pyre_cached("^\\s*Float\\s+(\\w+\\s*(?:\\[[^\\]]*\\])?(?:\\s*,\\s*\\w+\\s*(?:\\[[^\\]]*\\])?)*)\\s*;",
                                   PYRE_M), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *list = pyre_m_group(m, 1);
        for (char *s = list; *s;) {
            while (*s && !isalnum((unsigned char)*s) && *s != '_') s++;
            char *e = s;
            while (isalnum((unsigned char)*e) || *e == '_') e++;
            if (e == s) break;
            char *name = util_xstrndup(s, (size_t)(e - s));
            if (!smap_get(&f->ltypes, name, NULL)) smap_set(&f->ftypes, name, smap_val_i(1));
            free(name);
            s = strchr(e, ',');
            if (!s) break;
        }
        free(list);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    /* A VEC3 member of the file's own struct (src/shl16_01.c:22 aim_pos), held axis by axis as floats. */
    smap_init(&f->vtypes);
    it = pyre_finditer(pyre_cached("^\\s*VEC3\\s+(\\w+)\\s*;", PYRE_M), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *name = pyre_m_group(m, 1);
        if (!smap_get(&f->ltypes, name, NULL) && !smap_get(&f->ftypes, name, NULL))
            smap_set(&f->vtypes, name, smap_val_i(1));
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    /* An integer pointer member of the file's own struct (src/shl28_01.c:14 `Sint16 *step_p ;`), which may hold a
     * pointer into an integer table (:311 lw->step_p = &shl28_01_step_tbl[2]). A name declared twice with different
     * pointee types, or also as another member, is left out. */
    smap_init(&f->ptypes);
    {
        StrMap clash;
        smap_init(&clash);
        it = pyre_finditer(pyre_cached("^\\s*([SU]int(?:8|16|32))\\s*\\*\\s*(\\w+)\\s*;", PYRE_M), text, 0, PYRE_END);
        while ((m = pyre_iter_next(it)) != NULL) {
            char *ty = pyre_m_group(m, 1), *name = pyre_m_group(m, 2);
            int bits = atoi(ty + 4), type = ty[0] == 'U' ? -bits : bits;
            SmapVal pv;
            if (smap_get(&f->ltypes, name, NULL) || smap_get(&f->ftypes, name, NULL) || smap_get(&f->vtypes, name, NULL) ||
                (smap_get(&f->ptypes, name, &pv) && pv.i != type))
                smap_set(&clash, name, smap_val_i(1));
            else
                smap_set(&f->ptypes, name, smap_val_i(type));
            free(ty);
            free(name);
            pyre_match_free(m);
        }
        pyre_iter_free(it);
        size_t ci = 0;
        const char *ck;
        while (smap_next(&clash, &ci, &ck, NULL)) smap_del(&f->ptypes, ck);
        smap_free(&clash);
    }

    m = pyre_search(re_atck_flag_write(), text, 0, PYRE_END);
    f->attacks = m != NULL;
    pyre_match_free(m);

    hw = routine_run_effects_hit_work_defines();
    smap_copy(&f->defines, hw);
    /* the character headers the file includes, which may be another character's than the fighter's: Roll runs Mega
     * Man's pls1c_04, which includes pl1c_def.h for pl1c_sp_hyper_rock (src/pls1c_04.c:6,83, include/pl1c_def.h:12) */
    {
        PyReIter *inc = pyre_finditer(pyre_cached("^[ \\t]*#[ \\t]*include[ \\t]+\"(pl[0-9a-f]{2}_def\\.h)\"", PYRE_M), text, 0,
                                      PYRE_END);
        PyReMatch *im;
        while ((im = pyre_iter_next(inc)) != NULL) {
            char *hname = pyre_m_group(im, 1);
            StrBuf hrel;
            sb_init(&hrel);
            sb_printf(&hrel, "include/%s", hname);
            char *hpath = util_path_join(calc_root(), hrel.s);
            sb_free(&hrel);
            char *hraw = util_file_exists(hpath) ? util_read_text(hpath) : NULL;
            if (hraw) {
                char *htext = csrc_strip_comments(hraw);
                StrMap hdefs = code_timing_parse_defines(htext);
                size_t hi = 0;
                const char *hk;
                SmapVal hv;
                while (smap_next(&hdefs, &hi, &hk, &hv)) smap_set(&f->defines, hk, hv);
                smap_free(&hdefs);
                free(htext);
                free(hraw);
            }
            free(hpath);
            free(hname);
            pyre_match_free(im);
        }
        pyre_iter_free(inc);
    }
    fdefs = code_timing_parse_defines(text);
    di = 0;
    while (smap_next(&fdefs, &di, &dk, &dv)) smap_set(&f->defines, dk, dv);
    smap_free(&fdefs);

    f->anchored = routine_run_effects_anchored(text);
    f->int_tables = csrc_parse_int_tables(text);
    rrx_preview_tables(&f->int_tables_pv, &f->int_tables, text);

    f->lw_macros = calc_set_new();
    collect_lw_macros(f->lw_macros, text);
    {
        char cid_part[3] = {0};
        size_t slen = strlen(stem);
        StrBuf hrel;
        char *hpath;
        if (slen > 3) {
            cid_part[0] = stem[3];
            if (slen > 4) cid_part[1] = stem[4];
        }
        sb_init(&hrel);
        sb_printf(&hrel, "include/pl%s_def.h", cid_part);
        hpath = util_path_join(calc_root(), hrel.s);
        sb_free(&hrel);
        if (util_file_exists(hpath)) {
            char *hraw = util_read_text(hpath);
            if (hraw) {
                char *htext = csrc_strip_comments(hraw);
                collect_lw_macros(f->lw_macros, htext);
                free(htext);
                free(hraw);
            }
        }
        free(hpath);
    }

    f->stripped = text;
    input_log_capture_end(&files_reads, key, reads);
    smap_set(&files_cache, key, smap_val_p(f));
    return f;
}

/* ---- func_home ---- */

static StrMap home_cache;
static bool home_init;
static bool ends_with_c(const char *s);

static bool head_is_static(const char *head)
{
    while (*head == ' ' || *head == '\t') head++;
    return !strncmp(head, "static", 6) && !isalnum((unsigned char)head[6]) && head[6] != '_';
}

const RrxFile *routine_run_effects_func_home(const char *name)
{
    SmapVal sv;
    const RrxFile *home = NULL;
    char cid[3];
    if (!home_init) {
        smap_init(&home_cache);
        home_init = true;
    }
    if (smap_get(&home_cache, name, &sv)) return sv.p;
    if (strlen(name) > 5 && (!strncmp(name, "shl", 3) || !strncmp(name, "pls", 3) || !strncmp(name, "SHL", 3) ||
                             !strncmp(name, "PLS", 3)) &&
        isxdigit((unsigned char)name[3]) && isxdigit((unsigned char)name[4])) {
        char *srcdir = util_path_join(calc_root(), "src");
        StrList files = util_list_dir(srcdir, "*.c");
        cid[0] = (char)tolower((unsigned char)name[3]);
        cid[1] = (char)tolower((unsigned char)name[4]);
        cid[2] = 0;
        for (size_t i = 0; i < files.n && !home; i++) {
            const char *fname = files.v[i];
            size_t len = strlen(fname);
            char *stem;
            const RrxFile *f;
            SmapVal fv;
            if (len < 8 || !ends_with_c(fname) || (strncmp(fname, "shl", 3) && strncmp(fname, "pls", 3)) ||
                fname[3] != cid[0] || fname[4] != cid[1] || fname[5] != '_')
                continue;
            stem = util_xstrndup(fname, len - 2);
            f = routine_run_effects_file(stem);
            free(stem);
            if (f && smap_get(f->funcs, name, &fv) && !head_is_static(((const CFunc *)fv.p)->head)) home = f;
        }
        strlist_free(&files);
        free(srcdir);
    }
    smap_set(&home_cache, name, smap_val_p((void *)home));
    return home;
}

/* ---- const_writes ---- */

static StrMap const_cache;
static bool const_init;

static bool intvec_has(const IntVec *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

const IntVec *routine_run_effects_const_writes(const char *stem, const char *member)
{
    StrBuf kbuf;
    SmapVal sv;
    const RrxFile *f;
    char *esc;
    StrBuf pat;
    PyRe *re_w, *re_pre;
    PyReIter *it;
    PyReMatch *m;
    IntVec *vals;
    bool valid = true;

    if (!const_init) {
        smap_init(&const_cache);
        const_init = true;
    }
    sb_init(&kbuf);
    sb_printf(&kbuf, "%s\x1f%s", stem, member);
    if (smap_get(&const_cache, kbuf.s, &sv)) {
        (void)routine_run_effects_file(stem); /* what the entry was computed from: notes its files */
        sb_free(&kbuf);
        return sv.p;
    }

    f = routine_run_effects_file(stem);
    if (!f) {
        smap_set(&const_cache, kbuf.s, smap_val_p(NULL));
        sb_free(&kbuf);
        return NULL;
    }

    esc = pyre_escape(member);
    sb_init(&pat);
    sb_printf(&pat, "->\\s*%s\\b\\s*(\\[[^\\]]*\\]\\s*)?([-+*/%%&|^]=|<<=|>>=|=(?!=)|\\+\\+|--)\\s*([^;]*)", esc);
    re_w = pyre_compile(pat.s, 0, NULL);
    if (!re_w) util_die("routine_run_effects const_writes: bad write pattern");

    vals = util_xcalloc(1, sizeof *vals);
    it = pyre_finditer(re_w, f->stripped, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        bool has_idx = pyre_m_start(m, 1) >= 0;
        char *op = pyre_m_group(m, 2);
        char *raw_v = pyre_m_group(m, 3);
        char *v = util_py_strip(raw_v);
        PyReMatch *dm = (!has_idx && !strcmp(op, "=")) ? pyre_fullmatch(re_digits(), v, 0, PYRE_END) : NULL;
        if (!dm) {
            valid = false;
        } else {
            int64_t iv = 0;
            if (!util_py_int(v, 10, &iv)) util_die("routine_run_effects const_writes: int(%s)", v);
            if (!intvec_has(vals, iv)) VEC_PUSH(vals, iv);
            pyre_match_free(dm);
        }
        free(v);
        free(raw_v);
        free(op);
        pyre_match_free(m);
        if (!valid) break;
    }
    pyre_iter_free(it);
    pyre_free(re_w);

    if (valid) {
        sb_clear(&pat);
        sb_printf(&pat, "(\\+\\+|--)\\s*\\w+\\s*->\\s*%s\\b", esc);
        re_pre = pyre_compile(pat.s, 0, NULL);
        if (!re_pre) util_die("routine_run_effects const_writes: bad pre pattern");
        m = pyre_search(re_pre, f->stripped, 0, PYRE_END);
        if (m) {
            valid = false;
            pyre_match_free(m);
        }
        pyre_free(re_pre);
    }

    sb_free(&pat);
    free(esc);

    if (!valid) {
        VEC_FREE(vals);
        free(vals);
        vals = NULL;
    }
    smap_set(&const_cache, kbuf.s, smap_val_p(vals));
    sb_free(&kbuf);
    return vals;
}

/* ---- own_index_writes ---- */

static StrMap own_index_cache;
static bool own_index_init;

/* Every write the effect file stem makes to a member `->member` is to its element [ew->sub_type], the work's own
 * sub_type, and the file sets that sub_type only when it makes the work: so a work of the file writes no element of
 * member but the one at its own sub_type, as Spiral's swords (src/shl31_00.c:150,184,207,214 write only
 * plw->sword_flag[ew->sub_type]; sub_type is set by shl31_00_set alone, src/shl31_00.c:46). False when any write of
 * `->member` has another index or none, or is a prefix ++/--; when a function of the file other than its set
 * functions (<stem>_set...) writes a `->sub_type`; or when a function of the file calls one of its set functions (a
 * work of the file that makes another one, which could have any sub_type). Lexical, as routine_run_effects_lw_writers
 * is. Cached for the process. */
bool routine_run_effects_own_index_writes(const char *stem, const char *member)
{
    StrBuf key, pat;
    SmapVal sv;
    const RrxFile *f;
    char *esc;
    PyRe *re;
    PyReIter *it;
    PyReMatch *mt;
    bool ok = true, any = false;
    size_t fi = 0;
    const char *fname;
    SmapVal fv;

    if (!own_index_init) {
        smap_init(&own_index_cache);
        own_index_init = true;
    }
    sb_init(&key);
    sb_printf(&key, "%s\x1f%s", stem, member);
    if (smap_get(&own_index_cache, key.s, &sv)) {
        (void)routine_run_effects_file(stem); /* what the entry was computed from: notes its files */
        sb_free(&key);
        return sv.i != 0;
    }
    f = routine_run_effects_file(stem);
    if (!f) ok = false;
    esc = pyre_escape(member);
    sb_init(&pat);
    if (ok) {
        sb_printf(&pat, "->\\s*%s\\b\\s*(\\[[^\\]]*\\]\\s*)?([-+*/%%&|^]=|<<=|>>=|=(?!=)|\\+\\+|--)", esc);
        re = pyre_compile(pat.s, 0, NULL);
        if (!re) util_die("routine_run_effects own_index_writes: bad write pattern");
        it = pyre_finditer(re, f->stripped, 0, PYRE_END);
        while (ok && (mt = pyre_iter_next(it)) != NULL) {
            char *idx = pyre_m_start(mt, 1) >= 0 ? pyre_m_group(mt, 1) : NULL;
            StrBuf flat;
            sb_init(&flat);
            for (const char *c = idx; c && *c; c++)
                if (!isspace((unsigned char)*c)) sb_printf(&flat, "%c", *c);
            if (!flat.s || strcmp(flat.s, "[ew->sub_type]")) ok = false;
            any = true;
            sb_free(&flat);
            free(idx);
            pyre_match_free(mt);
        }
        pyre_iter_free(it);
        pyre_free(re);
    }
    if (ok) {
        sb_clear(&pat);
        sb_printf(&pat, "(\\+\\+|--)\\s*\\w+\\s*->\\s*%s\\b", esc);
        re = pyre_compile(pat.s, 0, NULL);
        if (!re) util_die("routine_run_effects own_index_writes: bad pre pattern");
        mt = pyre_search(re, f->stripped, 0, PYRE_END);
        if (mt) {
            ok = false;
            pyre_match_free(mt);
        }
        pyre_free(re);
    }
    if (ok) {
        char set_prefix[64];
        PyRe *sub_w = pyre_cached("->\\s*sub_type\\b\\s*([-+*/%&|^]=|<<=|>>=|=(?!=)|\\+\\+|--)|(\\+\\+|--)\\s*\\w+\\s*->"
                                  "\\s*sub_type\\b",
                                  0);
        snprintf(set_prefix, sizeof set_prefix, "%s_set", stem);
        sb_clear(&pat);
        sb_printf(&pat, "\\b%s_set\\w*\\s*\\(", stem);
        re = pyre_compile(pat.s, 0, NULL);
        if (!re) util_die("routine_run_effects own_index_writes: bad call pattern");
        while (ok && smap_next(f->funcs, &fi, &fname, &fv)) {
            char *text = csrc_func_text(fv.p);
            const char *body = strchr(text, '{');
            if (body) {
                if ((mt = pyre_search(re, body, 0, PYRE_END))) {
                    ok = false;
                    pyre_match_free(mt);
                }
                if (ok && strncmp(fname, set_prefix, strlen(set_prefix)) &&
                    (mt = pyre_search(sub_w, body, 0, PYRE_END))) {
                    ok = false;
                    pyre_match_free(mt);
                }
            }
            free(text);
        }
        pyre_free(re);
    }
    sb_free(&pat);
    free(esc);
    ok = ok && any;
    smap_set(&own_index_cache, key.s, smap_val_i(ok));
    sb_free(&key);
    return ok;
}

/* ---- lw_writers ---- */

static StrMap lw_writers_cache;
static bool lw_writers_init;

static bool ends_with_c(const char *s)
{
    size_t n = strlen(s);
    return n >= 2 && s[n - 2] == '.' && (s[n - 1] == 'c' || s[n - 1] == 'C');
}

/* The identifiers the file declares as pointers to a *_LOCAL_W type other than the fighter's (fighter_type,
 * "PL06_LOCAL_W") and never as anything else that holds a pointer: a parameter or variable `SHL06_01_LOCAL_W *lw`. */
static CalcSet *other_local_ptrs(const char *stripped, const char *fighter_type)
{
    CalcSet *other = calc_set_new(), *mixed = calc_set_new(), *out = calc_set_new();
    PyReIter *it = pyre_finditer(pyre_cached("\\b(\\w+)\\s*\\*\\s*(\\w+)\\s*[,;=)\\[]", 0), stripped, 0, PYRE_END);
    PyReMatch *m;
    size_t si = 0;
    CalcSym s;
    while ((m = pyre_iter_next(it)) != NULL) {
        char *ty = pyre_m_group(m, 1), *id = pyre_m_group(m, 2);
        size_t n = strlen(ty);
        bool local = n > 8 && !strcmp(ty + n - 8, "_LOCAL_W") && strcmp(ty, fighter_type);
        calc_set_add(local ? other : mixed, calc_sym(id));
        free(ty);
        free(id);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    while (calc_set_next(other, &si, &s))
        if (!calc_set_has(mixed, s)) calc_set_add(out, s);
    calc_set_free(other);
    calc_set_free(mixed);
    return out;
}

/* The identifier a member write goes through: the word before the match's "->" (groups 1 and 3 of
 * routine_run_foreign_write_re) or after its ++/-- (group 2); NULL when it is not a plain identifier. */
static char *write_base(const char *text, const PyReMatch *m, int group)
{
    const char *a, *b;
    if (group == 2) {
        a = text + pyre_m_start(m, 0);
        while (*a == '+' || *a == '-' || isspace((unsigned char)*a)) a++;
        b = a;
        while (isalnum((unsigned char)*b) || *b == '_') b++;
    } else {
        b = text + pyre_m_start(m, 0);
        while (b > text && isspace((unsigned char)b[-1])) b--;
        a = b;
        while (a > text && (isalnum((unsigned char)a[-1]) || a[-1] == '_')) a--;
        if (a > text && (a[-1] == '.' || a[-1] == '>')) return NULL; /* a->b->member: not a plain identifier */
    }
    if (a == b || isdigit((unsigned char)*a)) return NULL;
    return util_xstrndup(a, (size_t)(b - a));
}

const StrMap *routine_run_effects_lw_writers(int char_id, bool typed)
{
    char key[32], ftype[32];
    SmapVal sv;
    StrMap *hit;
    char *srcdir;
    const StrList *files = routine_run_tagged_sources(char_id); /* notes the T entry and its files at every call */

    if (!lw_writers_init) {
        smap_init(&lw_writers_cache);
        lw_writers_init = true;
    }
    snprintf(key, sizeof key, "%d%s", char_id, typed ? "t" : "");
    if (smap_get(&lw_writers_cache, key, &sv)) return sv.p;

    hit = util_xmalloc(sizeof *hit);
    smap_init(hit);
    snprintf(ftype, sizeof ftype, "PL%02X_LOCAL_W", (unsigned)(char_id & 0xFF));
    srcdir = util_path_join(calc_root(), "src");
    for (size_t i = 0; i < files->n; i++) {
        const char *fname = files->v[i];
        char *fpath, *raw, *stripped;
        CalcSet *others;
        PyReIter *it;
        PyReMatch *m;
        CalcSym stem;
        fpath = util_path_join(srcdir, fname);
        raw = util_read_text(fpath);
        free(fpath);
        if (!raw) continue;
        stripped = csrc_strip_comments(raw);
        free(raw);
        stem = calc_sym_n(fname, strlen(fname) - 2);
        others = typed ? other_local_ptrs(stripped, ftype) : NULL;
        it = pyre_finditer(routine_run_foreign_write_re(), stripped, 0, PYRE_END);
        while ((m = pyre_iter_next(it)) != NULL) {
            char *member = NULL;
            for (int g = 1; g <= m->ngroups; g++) {
                if (pyre_m_start(m, g) >= 0) {
                    char *base = others ? write_base(stripped, m, g) : NULL;
                    if (!base || !calc_set_has(others, calc_sym(base))) member = pyre_m_group(m, g);
                    free(base);
                    break;
                }
            }
            if (member) {
                SmapVal mv;
                CalcSet *set;
                if (smap_get(hit, member, &mv)) {
                    set = mv.p;
                } else {
                    set = calc_set_new();
                    smap_set(hit, member, smap_val_p(set));
                }
                calc_set_add(set, stem);
                free(member);
            }
            pyre_match_free(m);
        }
        if (others) calc_set_free(others);
        pyre_iter_free(it);
        free(stripped);
    }
    free(srcdir);

    smap_set(&lw_writers_cache, key, smap_val_p(hit));
    return hit;
}

/* ---- EffectWork and _EfWkC ---- */

static RrStatus rrx_work_set(RrMachine *m, RrWork *w, CalcSym name, CalcVal v)
{
    (void)m;
    if (w->fx && w->fx->contacted && !strcmp(name, "hit_flag")) rrx_dummy_hit_write(w, v); /* routine_run_dummy.c */
    if (v.kind == CV_WORK || v.kind == CV_FN || v.kind == CV_LOCAL) {
        calc_map_set(w->fields, name, v);
        return RS_OK;
    }
    routine_run_work_base_set(w, name, v);
    if (v.kind == CV_NONE) calc_map_set(w->fields, name, calc_none());
    return RS_OK;
}

static RrStatus rrx_work_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out)
{
    if (m->preview_corner_whiff && m->data->char_id == 0x34 &&
        !strcmp(w->fx->stem,"shl34_00") && !strcmp(name,"work_next")) {
        RrWork *behind = w->fx->behind;
        *out = behind ? routine_run_val_work(behind) : calc_int(0);
        return RS_OK;
    }
    if (!strcmp(name, "hit_box_no")) {
        RrTraceRec tr = {m->tick, m->cur_func, m->cur_line, calc_sym("hit_box_no")};
        VEC_PUSH(&m->trace, tr);
        *out = calc_int(0);
        return RS_OK;
    }
    if (w->fx->contacted && !strcmp(name, "hit_flag")) { /* the dummy hit it (routine_run_dummy.c) */
        *out = w->fx->hit_val_known ? calc_int(w->fx->hit_val) : calc_none();
        return RS_OK;
    }
    if (!strcmp(name, "hit_flag") && (w->fx->hit_zero || m->preview)) {
        *out = calc_int(0);
        return RS_OK;
    }
    *out = calc_none();
    return RS_OK;
}

static const RrWorkOps rrx_work_ops = {rrx_work_set, rrx_work_engine_read};

static void arena_map_cleanup(void *p) { smap_free(p); }

RrWork *rrx_work_new(RrMachine *m, CalcSym name, const RrxFile *f, int kind)
{
    RrWork *ew = routine_run_work_new(m->arena, name, NULL);
    RrxWorkFx *wfx = calc_arena_alloc(m->arena, sizeof *wfx);
    StrBuf own_name;

    ew->zero_default = true;
    calc_map_set(ew->fields, calc_sym("chain_no"), calc_int(kind));
    ew->ops = &rrx_work_ops;
    ew->fx = wfx;
    if (m->preview) {
        /* Pull_work zeroes the complete allocation (src/hit_work.c:93). pos.x and pos.y stay unknown until written so
         * an effect whose position the run cannot compute never reads as 0. */
        const char *zero[] = {"pos.z", "spd.x", "spd.y", "spd.z", "acc.x", "acc.y", "acc.z",
                              "scale.x", "scale.y", "scale.z", "ground_y"};
        for (size_t i = 0; i < sizeof zero / sizeof *zero; i++)
            rrf_fset(m, ew, zero[i], calc_f32(0.0f));
    }
    if (m->preview_corner_whiff && m->data->char_id == 0x0e && m->entry && !strcmp(m->entry,"sp_bite") &&
        (!strcmp(f->stem,"pls0e_02") || !strcmp(f->stem,"shl0e_02"))) {
        rrf_fset(m, ew, "pos.x", calc_f32(0.0f)); /* hit_work.c:93: Pull_work zeroes the allocation. */
        rrf_fset(m, ew, "pos.y", calc_f32(0.0f));
    }
    bool rocket = m->preview_corner_whiff && m->data->char_id == 0x34 &&
        !strcmp(f->stem,"shl34_00");
    if (rocket) rrf_fset(m, ew, "pos.y", calc_f32(0.0f)); /* hit_work.c:93 */
    /* Strider's shl05_02: Legion's types 1 and 2 add their height to the zero Pull_work leaves in pos.y
     * (src/hit_work.c:93; ew->pos.y += shl05_02_y1/y2[sub_type], src/shl05_02.c:156,184), and the other types set it
     * first (:112,227,239,262), so the 0 is the game's value wherever the file reads it. False only if Pull_work
     * stopped zeroing the work. */
    if (m->preview && !strcmp(f->stem, "shl05_02")) rrf_fset(m, ew, "pos.y", calc_f32(0.0f));

    wfx->stem = f->stem;
    wfx->kind = kind;
    wfx->linked = true;
    wfx->hit_zero = true;
    wfx->in_hit_list = false;
    wfx->track = -1;
    wfx->off_screen_tick = 0;
    wfx->contacted = false;
    wfx->hit_val_known = false;
    wfx->hit_val = 0;
    if (m->preview && (kind == RRX_W_SHL || kind == RRX_W_SHL_ST || kind == RRX_W_PLS || kind == RRX_W_PLS_ST)) {
        /* A shot's track: a damage work (RRX_W_DM) gets none. */
        RrxFx *fx = rrx_fx(m);
        RrShotTrack tr = {0};
        tr.stem = f->stem;
        tr.set_func = fx->cur_set;
        tr.spawn_tick = m->tick;
        tr.end = RR_SHOT_OPEN;
        wfx->track = (int32_t)fx->tracks.n;
        VEC_PUSH(&fx->tracks, tr);
    }

    sb_init(&own_name);
    sb_printf(&own_name, "%s.work", name);
    const StrMap *types = &f->ltypes;
    if (m->preview && (!strcmp(f->stem, "shl1e_00") ||
        (m->entry && !strcmp(m->entry, "sp_kikoushou") && !strcmp(f->stem, "shl1b_00")))) {
        /* The file-wide member scan picks up a table element's Uint8 char_no.
         * SHL1E_00_LOCAL_W and SHL1B_00_LOCAL_W save the master's whole
         * Uint16 animation number so the effect can compare it at init. */
        StrMap *own_types = calc_arena_alloc(m->arena, sizeof *own_types);
        smap_copy(own_types, types);
        smap_set(own_types, "char_no", smap_val_i(ROUTINE_RUN_WIDTH(16, false)));
        calc_arena_on_free(m->arena, arena_map_cleanup, own_types);
        types = own_types;
    }
    wfx->own = routine_run_work_new(m->arena, calc_sym(own_name.s), types);
    /* src/hit_work.c:92: Pull_work clears the whole work, and a file's own struct lies in it (obj_mtx or obj_flag, as
     * src/shl06_01.c:40 SHL06_01_LW); a declared integer member read before any write is 0 (src/shl06_01.c:203-213
     * makes the first trail work without setting its alt_flag, read at :398). */
    if (m->preview) {
        wfx->own->zero_default = true;
        /* A Float member of the own struct (src/shl06_01.c:27-32 ground_x, ground_y, cut_x, cut_y) holds a float. */
        wfx->own->ftypes = &f->ftypes;
        /* A VEC3 member (src/shl16_01.c:22 aim_pos, copied whole at :110) holds three floats. */
        wfx->own->vtypes = &f->vtypes;
        /* An integer pointer member (src/shl28_01.c:14 step_p) holds the table pointer stored in it. */
        wfx->own->ptypes = &f->ptypes;
    }
    if (rocket) {
        calc_map_set(wfx->own->local,calc_sym("cnt"),calc_int(0));
        calc_map_set(wfx->own->local,calc_sym("mov.x"),calc_f32(0.0f));
        calc_map_set(wfx->own->local,calc_sym("mov.y"),calc_f32(0.0f));
    }
    if (m->preview && !strcmp(f->stem, "shl30_01")) {
        /* work_get zeroes the complete allocation (hit_work.c:93).
         * Early ground contact enters head_wind_set before the slow phase
         * initializes wind_turn; timer also receives bytewise writes. */
        calc_map_set(wfx->own->local, calc_sym("wind_turn"), calc_int(0));
        calc_map_set(wfx->own->local, calc_sym("timer"), calc_int(0));
    }
    if (m->preview && !strcmp(f->stem, "shl13_00")) {
        /* Pull_work zeroes the whole allocation (hit_work.c:93).
         * Both catch flags are members of the effect's obj_mtx overlay. */
        calc_map_set(wfx->own->local, calc_sym("rafale_catch_flag"), calc_int(0));
        calc_map_set(wfx->own->local, calc_sym("magie_catch_flag"), calc_int(0));
    }
    sb_free(&own_name);
    return ew;
}

static RrStatus rrx_efwk_get(RrMachine *m, void *self, CalcSym name, CalcVal *out)
{
    RrxEfWk *ef = self;
    int k = -1;
    char c1 = 0, c2 = 0;
    if (!strcmp(name, "work")) {
        *out = routine_run_val_local(routine_run_local_new(m->arena, ef->w->fx->own));
    } else if (m->preview && ef->w && ef->w->fx && ef->w->fx->own && sscanf(name, "work[%d%c%c", &k, &c1, &c2) == 2 &&
               c1 == ']' && k >= 0 && k < 4) {
        /* EF_WK( w )->work[k] read back: what rrx_efwk_set kept there (src/pls2f_04.c:120 writes work[3], :147 reads
         * it); a slot nothing wrote is not held. */
        RrLocal l = {ef->w->fx->own};
        *out = routine_run_local_get(&l, name);
    } else {
        *out = calc_none();
    }
    return RS_OK;
}

static RrStatus rrx_efwk_set(RrMachine *m, void *self, CalcSym name, CalcVal v)
{
    RrxEfWk *ef = self;
    int k = -1;
    char c1 = 0, c2 = 0;
    /* EF_WK( w )->work[k] = v: EF_LOCAL_W is Sint32 work[4] over obj_flag (include/effect.h:13-16), the same own area
     * rrx_efwk_get reads EF_WK( w )->work from (src/pls2f_04.c:120,122 writes work[3] and work[2], :128,151 read
     * them). An integer is kept as the Sint32 C stores. */
    if (m->preview && ef->w && ef->w->fx && ef->w->fx->own && sscanf(name, "work[%d%c%c", &k, &c1, &c2) == 2 &&
        c1 == ']' && k >= 0 && k < 4) {
        RrLocal l = {ef->w->fx->own};
        routine_run_local_set(&l, name, v.kind == CV_INT ? calc_int(routine_run_wrap(v.u.i, 32, true)) : calc_none());
        return RS_OK;
    }
    return rr_unknown("a write to EF_WK( w ) itself");
}

static const RrScratchOps rrx_efwk_ops = {rrx_efwk_get, rrx_efwk_set};

CalcVal rrx_efwk_new(RrMachine *m, RrWork *ew)
{
    RrxEfWk *ef = calc_arena_alloc(m->arena, sizeof *ef);
    CalcVal v = {0};
    ef->ops = &rrx_efwk_ops;
    ef->w = ew;
    v.kind = CV_EFWK;
    v.u.efwk = ef;
    return v;
}

/* ---- _Fx state and RrFxOps ---- */

static size_t rrx_ops_live_count(RrMachine *m)
{
    size_t n = 0;
    if (!m->fx) return 0;
    for (size_t i = 0; i < sizeof WALK_FREE / sizeof *WALK_FREE; i++) {
        for (RrWork *w = m->fx->top[WALK_FREE[i]]; w; w = w->fx->behind) n++;
    }
    return n;
}

static bool rrx_ops_in_effect(const RrMachine *m)
{
    return m->fx != NULL && m->fx->cur_file != NULL;
}

/* NAME of a file macro `#define NAME( w ) ( *( T ** )&( w )->field )` with T an integer type (src/shl1c_06.c:16
 * SHL1C_06_SEQ, src/pls38_00.c:7 PLS38_00_SCRIPT): a T pointer kept in that work field. *field and *type (bits,
 * negative when unsigned) say where and what. */
bool rr_slot_macro(const RrMachine *m, CalcSym name, CalcSym *field, int *type)
{
    if (!m->preview || !m->fx || !m->fx->cur_file || !m->fx->cur_file->stripped) return false;
    StrBuf pat;
    PyReMatch *dm;
    sb_init(&pat);
    sb_printf(&pat, "^[ \\t]*#[ \\t]*define[ \\t]+%s[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*\\([ \\t]*\\*[ \\t]*\\([ \\t]*(\\w+)"
                    "[ \\t]*\\*[ \\t]*\\*[ \\t]*\\)[ \\t]*&[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*->[ \\t]*(\\w+)[ \\t]*\\)[ \\t]*$", name);
    dm = pyre_search(pyre_cached(pat.s, PYRE_M), m->fx->cur_file->stripped, 0, PYRE_END);
    sb_free(&pat);
    if (!dm) return false;
    char *param = pyre_m_group(dm, 1), *ty = pyre_m_group(dm, 2), *use = pyre_m_group(dm, 3), *fld = pyre_m_group(dm, 4);
    unsigned bits = 0;
    bool uns = false;
    bool ok = !strcmp(param, use) && int_type_width(ty, &bits, &uns);
    if (ok) {
        *field = calc_sym(fld);
        *type = uns ? -(int)bits : (int)bits;
    }
    free(param);
    free(ty);
    free(use);
    free(fld);
    pyre_match_free(dm);
    return ok;
}

static RrStatus rrx_ops_lw_local(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, bool *taken, CalcVal *out)
{
    /* NAME( w ) of a pointer kept in a work field (src/shl1c_06.c:16,424): the integer pointer the code stored there
     * (rr_store), of the macro's own pointee type; any other value is a pointer the run does not hold. */
    CalcSym slot_field;
    int slot_type;
    if (n == 1 && args[0].kind == CV_WORK && rr_slot_macro(m, name, &slot_field, &slot_type)) {
        CalcVal v = routine_run_work_get(args[0].u.work, slot_field);
        *taken = true;
        if (v.kind != CV_TBL || v.u.tbl->kind != 'p' || v.u.tbl->bits != slot_type)
            return rr_unknown("a pointer kept in a work field the run does not hold: %s( w )->%s", name, slot_field);
        *out = v;
        return RS_OK;
    }
    *taken = false;
    if (m->preview && m->data->char_id == 0x0b && !strcmp(name,"PL0B_LW") &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *taken = true;
        *out = routine_run_val_local(routine_run_local_new(m->arena, m->fighter));
        return RS_OK;
    }
    if (m->preview_corner_whiff && m->data->char_id == 0x0f && m->fx && m->fx->cur_file &&
        m->entry && !strcmp(m->entry,"sp_cage") && !strcmp(m->fx->cur_file->stem,"shl0f_00") &&
        !strcmp(name,"PL0F_LW")) {
        *taken = true;
        if (n != 1 || !routine_run_is_work(args[0]) || args[0].u.work != m->fighter)
            return rr_unknown("PL0F_LW requires the Electric Cage owner");
        *out = routine_run_val_local(routine_run_local_new(m->arena,m->fighter));
        return RS_OK;
    }
    /* s_pl28.c:20-27 and shl28_00.c:10-20 describe the same
     * obj_mtx overlay. Use the spawned card's own typed storage,
     * never the fighter's tlocal or an untracked allocation stub. */
    if (m->preview && m->data->char_id == 0x28 && !strcmp(name, "EF28_LW")) {
        *taken = true;
        if (n != 1 || !routine_run_is_work(args[0]) ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked ||
            strcmp(args[0].u.work->fx->stem, "shl28_00"))
            return rr_unknown("EF28_LW requires a live Gambit card effect");
        *out = routine_run_val_local(routine_run_local_new(m->arena, args[0].u.work->fx->own));
        return RS_OK;
    }
    /* shl30_01_head_wind:704-705 steps past the last part it winds and
       takes that work's overlay address without reading it; after the
       fourteenth part there is no work. The value stays unknown. */
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem, "shl30_01") &&
        !strcmp(name, "SHL30_01_LW") && n == 1 && args[0].kind == CV_INT && args[0].u.i == 0 && m->cur_func &&
        !strcmp(m->cur_func, "shl30_01_head_wind")) {
        *taken = true;
        *out = calc_none();
        return RS_OK;
    }
    if (m->fx && m->fx->cur_file && calc_set_has(m->fx->cur_file->lw_macros, name) && n > 0 && routine_run_is_work(args[0])) {
        *taken = true;
        if (!args[0].u.work->fx) {
            return rr_internal("AttributeError", "'Work' object has no attribute 'own'");
        }
        *out = routine_run_val_local(routine_run_local_new(m->arena, args[0].u.work->fx->own));
        return RS_OK;
    }
    /* The macro only computes an address (shl34_03.c:248 takes SHL34_03_LW( ew->ef_w ) of the head, whose ef_w nothing
     * set, and reads it only for a part): of a work the run does not hold it is a pointer the run does not hold, and
     * a read through it loses the shot there. */
    if (m->preview && m->fx && m->fx->cur_file && calc_set_has(m->fx->cur_file->lw_macros, name) && n == 1) {
        *taken = true;
        *out = calc_none();
        return RS_OK;
    }
    /* NAME( w ) of a file macro `#define NAME( w ) ( ( T * )&( w )->field )` (shl06_00.c:9 SHL06_00_FLASH, pls0d_00.c:8
     * PLS0D_00_ANIM): a T pointer into that work field, read and written through its bytes (routine_run_field_view). */
    if (m->preview && m->fx && m->fx->cur_file && m->fx->cur_file->stripped && n == 1 && routine_run_is_work(args[0])) {
        StrBuf pat;
        PyReMatch *dm;
        sb_init(&pat);
        sb_printf(&pat, "^[ \\t]*#[ \\t]*define[ \\t]+%s[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*\\([ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\*[ \\t]*\\)"
                        "[ \\t]*&[ \\t]*\\([ \\t]*(\\w+)[ \\t]*\\)[ \\t]*->[ \\t]*(\\w+)[ \\t]*\\)[ \\t]*$", name);
        dm = pyre_search(pyre_cached(pat.s, PYRE_M), m->fx->cur_file->stripped, 0, PYRE_END);
        sb_free(&pat);
        if (dm) {
            char *param = pyre_m_group(dm, 1), *ty = pyre_m_group(dm, 2), *use = pyre_m_group(dm, 3), *field = pyre_m_group(dm, 4);
            unsigned bits = 0;
            bool uns = false;
            SmapVal fw;
            bool ok = !strcmp(param, use) && int_type_width(ty, &bits, &uns) &&
                      smap_get(rr_header_types("pl_work.h"), field, &fw) &&
                      bits <= (unsigned)routine_run_width_bits(fw.i);
            RrViewStruct *vs = NULL;
            if (!ok && !strcmp(param, use) && !int_type_width(ty, &bits, &uns) && !strcmp(field, "spd")) {
                /* `( ( T * )&( w )->spd )` with T a struct of the file (shl33_02.c SHL33_02_TRAIL over spd and acc) */
                vs = rrx_view_struct(m->arena, m->fx->cur_file->stripped, ty);
                ok = vs != NULL;
            }
            const RrLayout *lay = NULL, *own_lay = NULL;
            if (!ok && !strcmp(param, use) && !int_type_width(ty, &bits, &uns) &&
                (!strcmp(field, "obj_mtx") || !strcmp(field, "obj_flag")) && args[0].u.work->fx &&
                args[0].u.work->fx->own && args[0].u.work->fx->stem) {
                /* `( ( T * )&( w )->obj_mtx )` with T a struct of the file, over a live effect whose own struct lies
                 * at the same field (src/pls06_01.c:11-18 PLS06_01_TRAIL over a shl06_01 work, whose own is
                 * SHL06_01_LOCAL_W, src/shl06_01.c:12-40): its members read the own members at their byte offsets. */
                lay = rrx_layout(m->fx->cur_file->stripped, ty);
                own_lay = lay ? rrx_own_layout(routine_run_effects_file(args[0].u.work->fx->stem), field) : NULL;
                ok = lay && own_lay;
            }
            if (ok && lay) {
                RrOpaque *o = routine_run_opaque_new(m->arena, calc_sym("own_view"));
                o->owner = args[0].u.work->fx->own;
                o->member = calc_sym(field);
                o->row = 0;
                o->lay = lay;
                o->own_lay = own_lay;
                *out = routine_run_val_opaque(o);
                *taken = true;
            } else if (ok && vs) {
                RrOpaque *o = routine_run_opaque_new(m->arena, calc_sym("struct_view"));
                o->owner = args[0].u.work;
                o->member = calc_sym(field);
                o->row = 0;
                o->vs = vs;
                *out = routine_run_val_opaque(o);
                *taken = true;
            } else if (ok) {
                RrOpaque *o = routine_run_opaque_new(m->arena, calc_sym("field_view"));
                o->owner = args[0].u.work;
                o->member = calc_sym(field);
                o->row = 0;
                o->width = ROUTINE_RUN_WIDTH(bits, !uns);
                *out = routine_run_val_opaque(o);
                *taken = true;
            }
            free(param);
            free(ty);
            free(use);
            free(field);
            pyre_match_free(dm);
            if (ok) return RS_OK;
        }
    }
    /* A routine of another of the character's effect files, called from an effect's code (shl06_00_move calls
     * shl06_01_flash, defined in shl06_01.c): it runs in its own file. Set routines go through the spawn path. */
    if (m->preview && m->fx && m->fx->cur_file) {
        PyReMatch *sm = pyre_match(rr_spawn_re(), name, 0, PYRE_END);
        const RrxFile *home = sm ? NULL : routine_run_effects_func_home(name);
        pyre_match_free(sm);
        if (home && home != m->fx->cur_file) {
            *taken = true;
            return rrx_in_file_call(m, m->fx, home, m->fighter, name, args, n, out);
        }
    }
    return RS_OK;
}

static void rrx_ops_snap(const RrMachine *m, RrFxSnap *out)
{
    const RrxFx *fx = m->fx;
    out->n_resets = fx->resets.n;
    out->n_reset_attrs = fx->reset_attrs.n;
    out->n_hits = fx->hits.n;
    out->contact = fx->contact;
    out->nl_next = fx->nl_random_next;
    out->nl_lost = fx->nl_random_lost;
}

static void rrx_ops_restore(RrMachine *m, const RrFxSnap *s)
{
    RrxFx *fx = m->fx;
    fx->resets.n = s->n_resets;
    fx->reset_attrs.n = s->n_reset_attrs;
    fx->hits.n = s->n_hits;
    fx->contact = s->contact;
    fx->nl_random_next = s->nl_next;
    fx->nl_random_lost = s->nl_lost;
}

static const RrFxOps rrx_fx_ops = {
    rrx_ops_live_count,
    rrx_ops_in_effect,
    rrx_ops_lw_local,
    rrx_ops_snap,
    rrx_ops_restore,
};

static void rrx_fx_cleanup(void *p)
{
    RrxFx *fx = p;
    size_t it;
    const char *k;
    SmapVal v;
    VEC_FREE(&fx->spawned);
    calc_set_free(fx->lost);
    calc_set_free(fx->lost_subs);
    VEC_FREE(&fx->resets);
    VEC_FREE(&fx->reset_attrs);
    VEC_FREE(&fx->hits);
    for (size_t i = 0; i < fx->tracks.n; i++) VEC_FREE(&fx->tracks.v[i].ticks);
    VEC_FREE(&fx->tracks);
    VEC_FREE(&fx->fighter_pos);
    it = 0;
    while (smap_next(&fx->consts, &it, &k, &v)) {
        smap_free(v.p);
        free(v.p);
    }
    smap_free(&fx->consts);
    it = 0;
    while (smap_next(&fx->statics, &it, &k, &v)) calc_map_free(v.p);
    smap_free(&fx->statics);
}

RrxFx *rrx_fx(RrMachine *m)
{
    if (!m->fx) {
        RrxFx *fx = calc_arena_alloc(m->arena, sizeof *fx);
        fx->lost = calc_set_new();
        fx->lost_subs = calc_set_new();
        /* The whole lexical set (routine_run_machine.c's start value): the round start may have narrowed the
         * fighter's set before the move's first effect (routine_run_round.c), not what the move's effects write. */
        fx->base_foreign = routine_run_foreign_lw_writes((int)m->data->char_id);
        fx->base_consts = m->consts;
        smap_init(&fx->consts);
        smap_init(&fx->statics);
        calc_arena_on_free(m->arena, rrx_fx_cleanup, fx);
        m->fx = fx;
        m->fx_ops = &rrx_fx_ops;
        fx->nl_random_next = 1; /* src/lib/libnaomi/nlmath.c:18: the generator's start value */
    }
    return m->fx;
}

/* src/lib/libnaomi/nlmath.c:352-362, the library the port links (ports/CMakeLists.txt:233): nlRand steps
 * nl_random_next = nl_random_next * 0x41c64e6d + 0x3039 and answers bits 16-30 of it; nlRandom is that over 32768.
 * In a preview a shot's code draws from its own copy of the generator, started at the library's start value 1
 * (nlmath.c:18) on the move's first frame, in the order the effects stage runs the shots (the game's order of its work
 * lists). The draws of anything else the game runs in those frames (the fighter's own code, burst_set's smoke and
 * sparks, dust, the stage, the opponent) are not counted. The preview's chosen version (user ruling, 2026-12-03), not
 * the only one: in the game the generator's state at the move's start is whatever came before. */
RrStatus rrx_preview_rand(RrMachine *m, bool fraction, CalcVal *out)
{
    RrxFx *fx = rrx_fx(m);
    if (fx->nl_random_lost)
        return rr_unknown("nlRand after branches the run took both ways drew it a different number of times");
    fx->nl_random_next = fx->nl_random_next * 0x41c64e6du + 0x3039u;
    int32_t r = (int32_t)(fx->nl_random_next >> 16 & 0x7fff);
    *out = fraction ? calc_f32((float)r * 3.0517578125e-05f) : calc_int(r);
    return RS_OK;
}

bool rrx_stopped(const RrMachine *m)
{
    return m->fx != NULL && m->fx->fx_stop;
}

bool rrx_in_tail(const RrMachine *m)
{
    return m->fx != NULL && m->fx->tail != NULL;
}

/* src/sys_task.c:239-243: the game counts game_timer0 on every frame, whatever is stopped (the hit stop and the hyper
 * flash included; System_Main skips the task only on Sys->stop_flag, which only sys_mode.c:191 and sys_task.c:211
 * clear). A pass of the run is one frame (the hit stop's passes too), so the move's call t is frame t - 1. A flash
 * with no stop window (rr_c_hyper_start, routine_run_engine.c) runs its freeze frames outside the passes: in a preview
 * rr_record_freeze_tick keeps one entry per such frame, so every entry before the call adds one frame; a freeze frame
 * rrx_after_fighter is stepping (fx->in_freeze) is the frame after the entries kept so far. The tail goes on with the
 * calls. The count starts at 0 on the move's first frame: the preview's chosen version (user ruling, 2026-12-03),
 * not the only one, since nothing ties the game's counter to the move. */
int64_t rrx_preview_clock(const RrMachine *m)
{
    return (int64_t)m->tick - 1 + (int64_t)m->freeze_ticks.n + (m->fx && m->fx->in_freeze ? 1 : 0);
}

/* The still opponent's hit_stop as a shot reads it (src/shl35_02.c:434,456 `!em_w->hit_stop`), in an ordinary preview,
 * where the run lands no hit of the move or of its shots (a shot's hit_flag reads 0, rrx_work_engine_read; the
 * fighter's hit_stop is 0 in rrx_frame).
 *
 * Round start clears it (src/pl_sub.c:329,357 pl_work_init, from pl_work_set at src/pl_sub.c:323 and src/s_play.c).
 * Its writers are a hit or a clash landing on it (src/hit.c:196-212,441-442, src/pl_dmg.c), a throw (src/pl_act.c,
 * src/pl_main.c), a tag (src/pl_com.c:850) and the end of a hyper's flash: hyper_ef_nml_move gives every member of the
 * other side with be_flag set and not caught 10 (src/hyper_ef.c:84-89); the point has be_flag set from pl_init
 * (src/pl_sub.c:171), and the still opponent stands (routine_1 PL_NORM). Without a hit, throw or tag, only the flash
 * writes it. The run's one flash is pl_hyper_start with team_type 0 (rr_c_hyper_start), so pl_hyper_flash makes
 * hyper_ef type 0 (src/pl_sub.c:1396-1420,1438) and hyper_stop_set stops the game on the same frame
 * (src/pl_sub.c:1447,1568-1571).
 *
 * Its frames: on the flash frame G the players move first and the CHAIN_PLS_ST list runs after them with the game stopped
 * (src/all_move.c:17-31), so hyper_ef_nml_init gives timer0 44 on frame G (src/hyper_ef.c:68-72; G + 1 at the latest),
 * its 45th move after that (timer0 down past 0) gives the 10 on frame G + 45 (G + 46 at the latest), before the shot
 * lists of that frame run; on each later frame the opponent's pl_move_fight takes 1 off (src/pl_main.c:261-262) before
 * the shots run (src/all_move.c:18-25): player_move runs it, as its be_flag is set, its target (the fighter)
 * hyper_stop_flag was cleared with the flash's end (src/hyper_ef.c:99, src/pl_sub.c:1581-1583) and the game is no longer
 * stopped (src/all_move.c:59-72, src/pl_main.c:158-172). So a shot reads 0 up to frame G + 44 and from frame G + 56 on;
 * between, it reads 10 down to 1 on frames whose place the run does not hold to the frame: unknown. If the flash
 * ends earlier (the stop cleared by pl_hyper_stop_ck, src/pl_sub.c:1593-1599, or no work for hyper_ef), hyper_ef_nml_move
 * gives nothing (src/hyper_ef.c:79-82) and it stays 0: the same reads.
 *
 * What would make it false: a hit landing on the opponent (the whiff premise), a second flash (refused by
 * rr_c_hyper_start), a slow-motion frame (vs_sys_work.slow_bit, src/pl_team.c:192) or a frame the opponent's
 * player_move skips, none of which an ordinary preview has. Frames are rrx_preview_clock's, from the move's first. */
RrStatus rrx_still_rival_hit_stop(const RrMachine *m, CalcVal *out)
{
    *out = calc_none();
    if (!m->preview || m->maximum || m->preview_coil || m->preview_throw_target || m->grav || m->bee ||
        m->preview_combo_target || m->preview_wall_target || m->preview_hop_target)
        return rr_unknown("the opponent's hit stop outside an ordinary preview");
    if (m->flash_tick.kind == CV_NONE) {
        *out = calc_int(0);
        return RS_OK;
    }
    if (m->flash_tick.kind != CV_INT) return rr_unknown("the opponent's hit stop after a flash the run does not hold");
    /* the flash frame G: the flash pass of tick flash_tick, before any frame of the stop (one flash, so no freeze tick
     * comes before it) */
    int64_t since = rrx_preview_clock(m) - (m->flash_tick.u.i - 1);
    if (since <= 44 || since >= 56) {
        *out = calc_int(0);
        return RS_OK;
    }
    return rr_unknown("the opponent's hit stop %lld frames after the flash (10 from the flash's end, counted down)",
                      (long long)since);
}

/* pls1c_05_box_ck (src/pls1c_05.c:405-425) for one frame row of the fighter: the row's catch box in the fighter's
 * hit_box_tbl (hit_box_tbl[frame_box->catch_box], :407; frame_box is the row's frame_box_no, src/pl_char.c:108,128),
 * measured from the fighter's pos and disp_dir against the item's pos, in the game's own float steps. -1 when the row
 * or its box is outside the data. */
static int item_catch_row(const FdPlDatCharData *d, int64_t row, float ix, float iy, float px, float py, int64_t dir)
{
    int64_t fb, cb;
    const HitBox *h;
    float bx, by, x, y, bw;
    if (row < 0 || (size_t)row >= d->rows.n || (fb = d->rows.v[row].box) < 0 || (size_t)fb >= d->frame_boxes.n) return -1;
    cb = d->frame_boxes.v[fb].catch_box & 0xffff; /* Uint16, include/pl_data.h:105 */
    if ((size_t)cb >= d->hit_boxes.n) return -1;
    h = &d->hit_boxes.v[cb];
    bx = (float)routine_run_wrap(h->x, 16, true) * 1.6666666f; /* DOT_X, include/player.h:53; HIT_BOX is Sint16 */
    x = ix;
    if (dir) bx = -bx;
    bx += px;
    x -= bx;
    if (x < 0.0f) x = -x;
    bw = (float)routine_run_wrap(h->w, 16, true) * 1.6666666f;
    if (bw == 0.0f || !(bw > x)) return 0;
    y = iy;
    by = (float)routine_run_wrap(h->y, 16, true) * 2.142857f; /* DOT_Y, include/player.h:54 */
    by = -by + py;
    y -= by;
    if (y < 0.0f) y = -y;
    if ((float)routine_run_wrap(h->h, 16, true) * 2.142857f != 0.0f && (float)routine_run_wrap(h->h, 16, true) * 2.142857f > y)
        return 1;
    return 0;
}

/* pls1c_05_box_ck( ew, pl_w ) (src/pls1c_05.c:405-425), asked by the item of Mega Man's and Roll's Special Weapon
 * Change (pls1c_05_hit_ck, :376-400): is the item inside the catch box of pl_w's current animation frame? The run
 * holds no HIT_BOX pointer, so the answer comes from the character's data (frame rows, frame boxes, hit boxes of
 * PLxx_DAT.BIN, the readers of frame_data). pl_w must be the fighter: the still opponent's half of hit_ck runs only for
 * a Mega Man or a Roll (:389), and the preview's opponent is Ryu (still_rival).
 * During the move the fighter's frame is the row the run steps (RrWork.cur). After the move's end call the fighter is
 * not stepped: routine_run_tail.c gives its pose (char_no) frame by frame, set by the pl_char_set of the action the
 * end call or the frames after it start (src/pl_act.c:1314-1345,1425-1433, src/pl_char.c:116-131), and from then on
 * only pl_char_move steps it (src/pl_char.c:97-111): the fighter is on one of the rows pl_char_set and pl_char_move
 * reach from the pose's first row (each one's loop, CG_END's loop_ofs). When every one of those rows gives the same
 * answer, that is the check's answer; when they differ, the frame would have to be counted and the item is lost.
 * What would make it false: a pose the tail gives that the game sets by another way than pl_char_set (the tail models
 * none), or a speed-up (two pl_char_move a frame, still on the same rows). */
RrStatus rrx_item_catch_ck(RrMachine *m, RrWork *ew, RrWork *pl, CalcVal *out)
{
    const FdPlDatCharData *d = m->data;
    RrWork *f = m->fighter;
    CalcVal ix = rrf_fget(m, ew, "pos.x"), iy = rrf_fget(m, ew, "pos.y"), px, py, dir;
    int64_t row = -1;
    int ans = -1;
    *out = calc_none();
    if (pl != f) return rr_unknown("pls1c_05_box_ck: the catch box of a work other than the fighter");
    px = rrf_fget(m, f, "pos.x");
    py = rrf_fget(m, f, "pos.y");
    dir = routine_run_work_get(f, calc_sym("disp_dir"));
    if (ix.kind != CV_F32 || iy.kind != CV_F32 || px.kind != CV_F32 || py.kind != CV_F32 || !isfinite(ix.u.f) ||
        !isfinite(iy.u.f) || !isfinite(px.u.f) || !isfinite(py.u.f))
        return rr_unknown("pls1c_05_box_ck: the item's or the fighter's pos is not held");
    if (dir.kind != CV_INT || (dir.u.i != 0 && dir.u.i != 1) || calc_set_has(f->poisoned, calc_sym("disp_dir")))
        return rr_unknown("pls1c_05_box_ck: the fighter's disp_dir is not held");
    if (!m->fx || !m->fx->tail) {
        if ((ans = item_catch_row(d, f->cur, ix.u.f, iy.u.f, px.u.f, py.u.f, dir.u.i)) < 0)
            return rr_unknown("pls1c_05_box_ck: the fighter's frame is not held");
    } else {
        CalcVal w = routine_run_work_get(f, calc_sym("char_no.w"));
        int n = 0;
        if (w.kind != CV_INT || calc_set_has(f->poisoned, calc_sym("char_no.w")) ||
            !frame_data_map_get(&d->start, frame_data_ga_key((w.u.i >> 8) & 255, w.u.i & 255), &row) || row < 0 ||
            row >= (int64_t)d->rows.n)
            return rr_unknown("pls1c_05_box_ck: the fighter's pose after the end call is not held");
        /* pl_char_set's skip of the rows with cg_ctr 0, then each row pl_char_move goes on to, until one repeats */
        int64_t seen[256];
        size_t n_seen = 0;
        for (;;) {
            bool again = false;
            while (row >= 0 && !(d->rows.v[row].ctr & 255) && ++n < 512) row = rr_tail_next_row(d, row);
            if (row < 0 || n >= 512) return rr_unknown("pls1c_05_box_ck: the fighter's pose runs outside the data");
            for (size_t i = 0; i < n_seen && !again; i++) again = seen[i] == row;
            if (again) break;
            if (n_seen == sizeof seen / sizeof seen[0])
                return rr_unknown("pls1c_05_box_ck: the fighter's pose has too many frames");
            seen[n_seen++] = row;
            int a = item_catch_row(d, row, ix.u.f, iy.u.f, px.u.f, py.u.f, dir.u.i);
            if (a < 0) return rr_unknown("pls1c_05_box_ck: the fighter's frame box is outside the data");
            if (ans >= 0 && a != ans)
                return rr_unknown("pls1c_05_box_ck: the frames of the fighter's pose %#llx answer differently, and the tail "
                                  "does not count the frame", (long long)w.u.i);
            ans = a;
            row = rr_tail_next_row(d, row);
        }
    }
    *out = calc_int(ans);
    return RS_OK;
}

/* ---- _in_file, _sync_master, _refresh, _lose ---- */

static size_t rrx_count(const char *pat, const char *text)
{
    PyReFindall r = pyre_findall(pyre_cached(pat, 0), text, 0, PYRE_END);
    size_t n = r.n;
    pyre_findall_free(&r);
    return n;
}

/* A file static of an integer type whose only write is its constant initializer holds that value: C gives it the
 * value at load, and a static is reached only from its own file. Every other use of it is a read, or keeps its address
 * in a pointer the file only reads through (src/shl12_00.c:7,165,177-178: shl12_00_time = 20, ew->timer0 = *tp). */
static CalcVal rrx_static_initial(const RrxFile *f, CalcSym name)
{
    CalcVal out = calc_none();
    if (!f->stripped || !name) return out;
    const char *s = f->stripped;
    char *esc = pyre_escape(name);
    StrBuf p;
    sb_init(&p);
    sb_printf(&p, "^[ \\t]*static[ \\t]+(?:const[ \\t]+)?([SU]int(?:8|16|32))[ \\t]+%s[ \\t]*=[ \\t]*"
                  "(-?(?:0x[0-9a-fA-F]+|\\d+))[ \\t]*;", esc);
    PyReMatch *dm = pyre_search(pyre_cached(p.s, PYRE_M), s, 0, PYRE_END);
    bool ok = dm != NULL;
    sb_clear(&p);
    sb_printf(&p, "(?<![\\w.>])%s\\s*(?:[-+*/%%|&^]|<<|>>)?=(?!=)", esc);
    if (ok) ok = rrx_count(p.s, s) == 1; /* the initializer alone */
    sb_clear(&p);
    sb_printf(&p, "(?:\\+\\+|--)\\s*%s\\b|(?<![\\w.>])%s\\s*(?:\\+\\+|--)", esc, esc);
    if (ok) ok = rrx_count(p.s, s) == 0;
    sb_clear(&p);
    sb_printf(&p, "&\\s*\\(?\\s*%s\\b", esc);
    size_t addrs = ok ? rrx_count(p.s, s) : 0;
    if (ok && addrs) {
        /* each &name is `P = &name ;`, and P is only declared, set so, or read as *P */
        sb_clear(&p);
        sb_printf(&p, "(?<![\\w.>])(\\w+)\\s*=\\s*&\\s*%s\\s*;", esc);
        PyReIter *it = pyre_finditer(pyre_cached(p.s, 0), s, 0, PYRE_END);
        PyReMatch *mm;
        size_t kept = 0;
        while ((mm = pyre_iter_next(it)) != NULL) {
            char *ptr = pyre_m_group(mm, 1);
            char *pe = pyre_escape(ptr);
            StrBuf q;
            sb_init(&q);
            sb_printf(&q, "(?<![\\w.>])%s\\b", pe);
            size_t all = rrx_count(q.s, s);
            sb_clear(&q);
            sb_printf(&q, "(?<![\\w.>])%s\\s*=\\s*&\\s*%s\\s*;", pe, esc);
            size_t sets = rrx_count(q.s, s);
            sb_clear(&q);
            sb_printf(&q, "(?<![\\w.>&])(?<!\\+\\+)(?<!--)\\*\\s*%s\\b(?!\\s*(?:[-+*/%%|&^]|<<|>>)?=(?!=))"
                          "(?!\\s*(?:\\+\\+|--))(?!\\s*\\[)", pe);
            size_t derefs = rrx_count(q.s, s);
            if (all != sets + derefs) ok = false;
            sb_free(&q);
            free(pe);
            free(ptr);
            pyre_match_free(mm);
            kept++;
        }
        pyre_iter_free(it);
        if (kept != addrs) ok = false;
    }
    if (ok) {
        char *ty = pyre_m_group(dm, 1), *v = pyre_m_group(dm, 2);
        int bits = atoi(ty + 4);
        out = calc_int(routine_run_wrap((int64_t)strtoll(v, NULL, 0), bits, ty[0] == 'S'));
        free(ty);
        free(v);
    }
    pyre_match_free(dm);
    sb_free(&p);
    free(esc);
    return out;
}

RrStatus rrx_in_file_call(RrMachine *m, RrxFx *fx, const RrxFile *f, RrWork *work, CalcSym fn_name, const CalcVal *args,
                          size_t n, CalcVal *out)
{
    const StrMap *saved_funcs = m->funcs;
    CalcMap *saved_statics = m->statics;
    const StrMap *saved_consts = m->consts;
    const StrMap *saved_int_tables = m->int_tables;
    const RrxFile *saved_cur = fx->cur_file;
    SmapVal sv;
    StrMap *consts;
    CalcMap *statics;
    RrStatus st;

    if (smap_get(&fx->consts, f->stem, &sv)) {
        consts = sv.p;
    } else {
        size_t it = 0;
        const char *k;
        SmapVal v;
        consts = util_xmalloc(sizeof *consts);
        if (fx->base_consts) smap_copy(consts, fx->base_consts);
        else smap_init(consts);
        while (smap_next(&f->defines, &it, &k, &v)) smap_set(consts, k, v);
        smap_set(&fx->consts, f->stem, smap_val_p(consts));
    }

    if (smap_get(&fx->statics, f->stem, &sv)) {
        statics = sv.p;
    } else {
        size_t it = 0;
        CalcSym k;
        statics = calc_map_new();
        while (calc_set_next(f->statics, &it, &k))
            calc_map_set(statics, k, m->preview ? rrx_static_initial(f, k) : calc_none());
        smap_set(&fx->statics, f->stem, smap_val_p(statics));
    }

    m->funcs = f->funcs;
    m->statics = statics;
    m->consts = consts;
    m->int_tables = m->preview ? &f->int_tables_pv : &f->int_tables;
    fx->cur_file = f;
    StrMap web_tables;
    /* shl30_03.c:40 declares shl30_01_circle extern; shl30_01.c:73 defines it. */
    bool circle_import = m->preview && !strcmp(f->stem,"shl30_03");
    bool web_import = m->preview && (!strcmp(f->stem,"pls0c_04") || circle_import);
    if (web_import) {
        const RrxFile *shared = routine_run_effects_file(circle_import ? "shl30_01" : "pls0c_02");
        smap_copy(&web_tables,m->int_tables);
        const char *names[] = {"pls0c_02_ofs","pls0c_02_char_tbl","shl30_01_circle"};
        for (size_t i=0;shared && i<sizeof names/sizeof *names;i++)
            if (smap_get(&shared->int_tables,names[i],&sv))
                smap_set(&web_tables,names[i],sv);
        m->int_tables=&web_tables;
    }

    st = routine_run_call(m, work, fn_name, args, n, out);
    if (web_import) smap_free(&web_tables);

    /* finally: Machine._restore may have put a copy in place */
    smap_set(&fx->statics, f->stem, smap_val_p(m->statics));
    m->funcs = saved_funcs;
    m->statics = saved_statics;
    m->consts = saved_consts;
    m->int_tables = saved_int_tables;
    fx->cur_file = saved_cur;
    return st;
}

void rrx_sync_master(RrMachine *m)
{
    CalcMap *f = m->fighter->fields;
    CalcVal grp = calc_none(), no = calc_none();
    calc_map_get(f, calc_sym("char_no.b.grp"), &grp);
    calc_map_get(f, calc_sym("char_no.b.no"), &no);
    if (grp.kind == CV_INT && no.kind == CV_INT) {
        calc_map_set(f, calc_sym("char_no.w"), calc_int(util_shl(grp.u.i, 8) | no.u.i));
    } else {
        calc_map_set(f, calc_sym("char_no.w"), calc_none());
    }
}

static void pending_free(StrMap *p)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    if (!p) return;
    while (smap_next(p, &it, &k, &v)) {
        strlist_free(v.p);
        free(v.p);
    }
    smap_free(p);
    free(p);
}

static void arena_set_cleanup(void *p) { calc_set_free(p); }

/* A preview's works of stem that the run does not follow each write only the element of member at their own sub_type
 * (routine_run_effects_own_index_writes), and the run held the sub_type of every one of them it lost: every spawn of
 * stem was exact (a spawn whose arguments it did not hold could have made any sub_type) and each loss is in
 * fx->lost_subs with its number. Then what the game writes there that the run does not see is those elements alone,
 * and the rest of member keeps what the run holds (the other swords of Dancing Sword read their own
 * sword_flag[ew->sub_type], src/shl31_00.c:144,176, when one of them is lost). */
static bool rrx_lost_by_element(const RrxFx *fx, CalcSym stem, const char *member)
{
    size_t it = 0, len = strlen(stem);
    CalcSym s;
    bool any = false;
    for (size_t i = 0; i < fx->spawned.n; i++)
        if (fx->spawned.v[i].stem == stem && !fx->spawned.v[i].exact) return false;
    if (!routine_run_effects_own_index_writes(stem, member)) return false;
    while (calc_set_next(fx->lost_subs, &it, &s)) {
        if (strncmp(s, stem, len) || s[len] != '\x1f') continue;
        if (s[len + 1] == '?') return false;
        any = true;
    }
    return any;
}

/* member[N] into out for each work of stem rrx_lose lost with sub_type N. */
static void rrx_add_lost_elements(const RrxFx *fx, CalcSym stem, const char *member, CalcSet *out)
{
    size_t it = 0, len = strlen(stem);
    CalcSym s;
    while (calc_set_next(fx->lost_subs, &it, &s)) {
        char key[160];
        if (strncmp(s, stem, len) || s[len] != '\x1f') continue;
        snprintf(key, sizeof key, "%s[%s]", member, s + len + 1);
        calc_set_add(out, calc_sym(key));
    }
}

void rrx_refresh(RrMachine *m, RrxFx *fx)
{
    StrMap *pending = util_xmalloc(sizeof *pending);
    const StrMap *writers;
    CalcSet *followed, *spawned, *new_foreign;
    size_t it;
    CalcSym name;

    smap_init(pending);
    for (size_t i = 0; i < fx->spawned.n; i++) {
        const RrxSpawned *s = &fx->spawned.v[i];
        if (!s->exact || calc_set_has(fx->lost, s->stem)) {
            const StrMap *writes = routine_run_shot_writes(s->stem, s->has_shot_type, s->shot_type);
            size_t wi = 0;
            const char *wk;
            SmapVal wv;
            while (smap_next(writes, &wi, &wk, &wv)) {
                const StrList *src_l = wv.p;
                SmapVal pv;
                StrList *dst_l;
                if (smap_get(pending, wk, &pv)) {
                    dst_l = pv.p;
                } else {
                    dst_l = util_xcalloc(1, sizeof *dst_l);
                    smap_set(pending, wk, smap_val_p(dst_l));
                }
                for (size_t j = 0; j < src_l->n; j++) strlist_push(dst_l, src_l->v[j]);
            }
        }
    }
    pending_free(m->pending);
    m->pending = pending;

    writers = routine_run_effects_lw_writers((int)m->data->char_id, m->preview);
    followed = calc_set_new();
    spawned = calc_set_new();
    for (size_t i = 0; i < fx->spawned.n; i++) {
        const RrxSpawned *s = &fx->spawned.v[i];
        calc_set_add(spawned, s->stem);
        if (s->exact && !calc_set_has(fx->lost, s->stem)) calc_set_add(followed, s->stem);
    }

    new_foreign = calc_set_new();
    calc_arena_on_free(m->arena, arena_set_cleanup, new_foreign);
    it = 0;
    while (calc_set_next(fx->base_foreign, &it, &name)) {
        SmapVal wv;
        bool has_unfollowed = false;
        bool all_const_held = true;
        bool by_element = m->preview;
        CalcVal held = calc_none();
        bool held_int = calc_map_get(m->fighter->local, name, &held) && held.kind == CV_INT;
        if (smap_get(writers, name, &wv)) {
            const CalcSet *files = wv.p;
            size_t fi = 0;
            CalcSym fstem;
            while (calc_set_next(files, &fi, &fstem)) {
                if (calc_set_has(spawned, fstem) && !calc_set_has(followed, fstem)) {
                    /* shl06_01.c:191,264,609: flash_timer belongs to the
                     * beam's SHL06_01_LOCAL_W, not the fighter's PL06
                     * local state. The shared name confuses the lexical
                     * scan. Preserve the other unmodeled effect writes. */
                    if ((m->preview_throw_air || m->preview_throw_command==0x43) && m->data->char_id==6 &&
                        !strcmp(fstem,"shl06_01") && !strcmp(name,"flash_timer"))
                        continue;
                    /* The detached Web Throw ball cannot make line_st
                     * positive again. Keep only the committed terminal
                     * -1 from that effect; retain loss of its shot trace
                     * and all other foreign writes. */
                    if (m->preview && fstem == fx->preview_released_line &&
                        !strcmp(name, "line_st") && held_int && held.u.i == -1)
                        continue;
                    has_unfollowed = true;
                    if (by_element && !rrx_lost_by_element(fx, fstem, name)) by_element = false;
                    if (!held_int) {
                        all_const_held = false;
                    } else if (all_const_held) {
                        const IntVec *cw = routine_run_effects_const_writes(fstem, name);
                        if (!cw || cw->n != 1 || cw->v[0] != held.u.i) all_const_held = false;
                    }
                }
            }
            if (has_unfollowed && !all_const_held && by_element) {
                /* Only the lost works' own elements are the game's alone (rrx_lost_by_element). */
                fi = 0;
                while (calc_set_next(files, &fi, &fstem))
                    if (calc_set_has(spawned, fstem) && !calc_set_has(followed, fstem))
                        rrx_add_lost_elements(fx, fstem, name, new_foreign);
                continue;
            }
        }
        if (has_unfollowed && !all_const_held) calc_set_add(new_foreign, name);
    }
    calc_set_free(followed);
    calc_set_free(spawned);
    m->fighter->foreign = new_foreign;
}

void rrx_lose(RrMachine *m, RrxFx *fx, RrWork *w, const char *why)
{
    /* shl0c_01.c:130-144 and shl0e_03.c:129-143: the actual
     * line routine commits routine_1=1 and master's line_st=-1
     * before reading the ball's size/speed table. After that,
     * the detached ball can only write -1 again (on a hit).
     * A whiff timeline can finish when that terminal miss is
     * already known, even if the detached projectile is lost.
     * Never infer a miss from an unexecuted or ambiguous line. */
    if (m->preview && !m->preview_throw_target && !m->preview_combo_target &&
        w->fx->linked &&
        ((m->data->char_id == 0x0c && !strcmp(w->fx->stem, "shl0c_01")) ||
         (m->data->char_id == 0x0e && !strcmp(w->fx->stem, "shl0e_03"))) &&
        !calc_set_has(w->poisoned, calc_sym("master_w")) &&
        !calc_set_has(w->poisoned, calc_sym("routine_0")) &&
        !calc_set_has(w->poisoned, calc_sym("routine_1")) &&
        !calc_set_has(m->fighter->poisoned, calc_sym("line_st")) &&
        routine_run_val_eq(routine_run_work_get(w, calc_sym("master_w")),
                           routine_run_val_work(m->fighter)) &&
        routine_run_val_eq(routine_run_work_get(w, calc_sym("routine_0")), calc_int(1)) &&
        routine_run_val_eq(routine_run_work_get(w, calc_sym("routine_1")), calc_int(1))) {
        CalcVal held;
        size_t count = 0;
        bool exact = false;
        for (size_t i = 0; i < fx->spawned.n; i++)
            if (fx->spawned.v[i].stem == w->fx->stem) {
                count++;
                exact = fx->spawned.v[i].exact;
            }
        if (count == 1 && exact &&
            calc_map_get(m->fighter->local, calc_sym("line_st"), &held) &&
            routine_run_val_eq(held, calc_int(-1)))
            fx->preview_released_line = w->fx->stem;
    }
    StrBuf sb;
    const RrxFile *f;
    sb_init(&sb);
    sb_printf(&sb, "effect: %s", why);
    code_timing_log(w->fx->stem, sb.s);
    sb_free(&sb);
    /* Sakura's type-5 detached sparks (shl22_00.c:251-289,488-505)
     * never change master work. A lost spark cannot invalidate the
     * independently executing type-4 follower's routine_2 write.
     * Still record lost attack timing; this is only a fighter preview. */
    bool detached_spark = m->preview && m->data->char_id == 0x22 &&
        !m->preview_throw_target && !m->preview_combo_target &&
        !strcmp(w->fx->stem, "shl22_00") &&
        !calc_set_has(w->poisoned, calc_sym("type")) &&
        routine_run_val_eq(routine_run_work_get(w, calc_sym("type")), calc_int(5));
    if (!detached_spark) {
        CalcVal sub;
        char key[96];
        calc_set_add(fx->lost, w->fx->stem);
        if (!calc_set_has(w->poisoned, calc_sym("sub_type")) && calc_map_get(w->fields, calc_sym("sub_type"), &sub) &&
            sub.kind == CV_INT)
            snprintf(key, sizeof key, "%s\x1f%lld", w->fx->stem, (long long)sub.u.i);
        else
            snprintf(key, sizeof key, "%s\x1f?", w->fx->stem);
        calc_set_add(fx->lost_subs, calc_sym(key));
    }
    f = routine_run_effects_file(w->fx->stem);
    if ((!f || f->attacks) && !fx->has_lost_attack_tick) {
        fx->has_lost_attack_tick = true;
        fx->lost_attack_tick = m->tick;
    }
    rrx_track_close(m, fx, w, RR_SHOT_LOST, why);
    rrx_mark_lost_neighbours(fx, w);
    rrx_unlink(fx, w);
    rrx_refresh(m, fx);
    if (m->preview) {
        /* A lost work is not stepped any more, yet in the game it goes on running (or is freed, and Pull_work hands its
         * memory to the next work and zeroes it, src/hit_work.c:92-93): what it holds from now on is unknown, so a work
         * that reads it through a pointer (src/pls1f_00.c:364-380 type 2 reads its ef_w's routine_0 and routine_1) is
         * lost too, for the field it reads. */
        RrWork *ws[2] = {w, w->fx ? w->fx->own : NULL};
        for (int i = 0; i < 2; i++) {
            CalcSym k;
            if (!ws[i]) continue;
            for (size_t it = 0; calc_map_next(ws[i]->fields, &it, &k, NULL);) calc_set_add(ws[i]->poisoned, k);
            if (ws[i]->floats)
                for (size_t it = 0; calc_map_next(ws[i]->floats, &it, &k, NULL);) calc_set_add(ws[i]->poisoned, k);
            if (ws[i]->local)
                for (size_t it = 0; calc_map_next(ws[i]->local, &it, &k, NULL);) {
                    const char *br = strchr(k, '['); /* an array element "name[k]": its member is name */
                    calc_set_add(ws[i]->poisoned, br ? calc_sym_n(k, (size_t)(br - k)) : k);
                }
            ws[i]->zero_default = false;
        }
    }
}

/* ---- shot tracks (preview only) ---- */

void rrx_track_close(RrMachine *m, RrxFx *fx, RrWork *w, RrShotEnd end, const char *why)
{
    RrShotTrack *tr;
    if (!w->fx || w->fx->track < 0 || (size_t)w->fx->track >= fx->tracks.n) return;
    tr = &fx->tracks.v[w->fx->track];
    if (tr->end != RR_SHOT_OPEN) return;
    tr->end = end;
    tr->end_tick = m->tick;
    tr->why = end == RR_SHOT_LOST ? calc_sym(why && why[0] ? why : "lost") : NULL;
}

/* A float the work already holds; never makes the work's float map (rrf_floats would). */
static bool held_float(RrMachine *m, RrWork *w, const char *name, float *out)
{
    CalcVal v;
    if (!w->floats) return false;
    v = rrf_fget(m, w, name);
    if (v.kind != CV_F32 || !isfinite(v.u.f)) return false;
    *out = v.u.f;
    return true;
}

/* An integer field the work holds (its value, or the zero of an effect work's allocation), neither it nor its array
 * poisoned. */
static bool held_int(RrWork *w, const char *name, int64_t *out)
{
    CalcSym s = calc_sym(name);
    const char *br = strchr(name, '[');
    CalcVal v = routine_run_work_get(w, s);
    if (v.kind != CV_INT || calc_set_has(w->poisoned, s)) return false;
    if (br && calc_set_has(w->poisoned, calc_sym_n(name, (size_t)(br - name)))) return false;
    *out = v.u.i;
    return true;
}

void rrx_record_pass(RrMachine *m, RrxFx *fx, bool fighter)
{
    RrxWorkVec alive = {0};
    CalcSym s_dir = calc_sym("disp_dir");
    if (!m->preview) return;
    if (fighter && m->fighter) {
        RrPosTick p = {m->tick, false, false, 0.0f, 0.0f, -1};
        int64_t dir;
        p.x_known = held_float(m, m->fighter, "pos.x", &p.x);
        p.y_known = held_float(m, m->fighter, "pos.y", &p.y);
        if (held_int(m->fighter, "disp_dir", &dir) && dir >= 0 && dir <= 127) p.dir = (int8_t)dir;
        VEC_PUSH(&fx->fighter_pos, p);
    }
    if (!fx->tracks.n) return;
    rrx_alive(fx, &alive);
    for (size_t i = 0; i < alive.n; i++) {
        RrWork *w = alive.v[i];
        RrShotTrack *tr;
        RrShotTick k = {0};
        CalcVal d;
        if (w->fx->track < 0 || (size_t)w->fx->track >= fx->tracks.n) continue;
        tr = &fx->tracks.v[w->fx->track];
        if (tr->end != RR_SHOT_OPEN) continue;
        k.tick = m->tick;
        k.row = w->cur >= 0 && (size_t)w->cur < m->data->rows.n ? w->cur : -1;
        k.box_no = k.row >= 0 ? (int32_t)m->data->rows.v[k.row].box : -1;
        k.x_known = held_float(m, w, "pos.x", &k.x);
        k.y_known = held_float(m, w, "pos.y", &k.y);
        d = routine_run_work_get(w, s_dir);
        k.dir = d.kind == CV_INT && !calc_set_has(w->poisoned, s_dir) && d.u.i >= 0 && d.u.i <= 127 ? (int8_t)d.u.i : -1;
        {
            int64_t r, ox, oy;
            k.scale_x_known = held_float(m, w, "scale.x", &k.scale_x);
            k.scale_y_known = held_float(m, w, "scale.y", &k.scale_y);
            if ((k.rot_known = held_int(w, "rot[2]", &r))) k.rot = (int32_t)r; /* Sint32 */
            if ((k.rot_ofs_known = held_int(w, "rot_ofs_x", &ox) && held_int(w, "rot_ofs_y", &oy))) {
                k.rot_ofs_x = (int16_t)ox; /* Sint16 */
                k.rot_ofs_y = (int16_t)oy;
            }
            int64_t af;
            k.atck = held_int(w, "atck_flag", &af) ? (af != 0) : -1;
        }
        /* One record per pass: a second record of the same call (a freeze step) replaces the first. */
        if (tr->ticks.n && tr->ticks.v[tr->ticks.n - 1].tick == k.tick) tr->ticks.v[tr->ticks.n - 1] = k;
        else VEC_PUSH(&tr->ticks, k);
    }
    VEC_FREE(&alive);
}

/* ---- the lists (src/hit_work.c:60-155) ---- */

RrStatus rrx_link(RrxFx *fx, RrWork *w, RrWork *base, int64_t mode)
{
    int kind = w->fx->kind;
    RrWork *top = fx->top[kind], *end = fx->end[kind];
    if ((mode == RRX_LIST_BEHIND || mode == RRX_LIST_BEFORE) &&
        !(base && base->fx && base->fx->linked && base->fx->kind == kind)) {
        return rr_unknown("work_get behind or before a work the run does not hold in that list");
    }
    if (!top && (mode == RRX_LIST_TOP || mode == RRX_LIST_END)) {
        fx->top[kind] = fx->end[kind] = w;
        if (mode == RRX_LIST_TOP) w->fx->behind_unknown = fx->hidden[kind];
        else w->fx->before_unknown = fx->hidden[kind];
        fx->hidden[kind] = false;
    } else if (mode == RRX_LIST_TOP) {
        w->fx->before = NULL;
        w->fx->behind = top;
        w->fx->behind_unknown = top->fx->before_unknown;
        top->fx->before_unknown = false;
        top->fx->before = w;
        fx->top[kind] = w;
    } else if (mode == RRX_LIST_END) {
        w->fx->behind = NULL;
        w->fx->before = end;
        w->fx->before_unknown = end->fx->behind_unknown;
        end->fx->behind_unknown = false;
        end->fx->behind = w;
        fx->end[kind] = w;
    } else if (mode == RRX_LIST_BEHIND) {
        w->fx->before = base;
        w->fx->behind = base->fx->behind;
        w->fx->behind_unknown = base->fx->behind_unknown;
        base->fx->behind_unknown = false;
        if (!base->fx->behind) fx->end[kind] = w;
        else base->fx->behind->fx->before = w;
        base->fx->behind = w;
    } else if (mode == RRX_LIST_BEFORE) {
        w->fx->before = base->fx->before;
        w->fx->behind = base;
        w->fx->before_unknown = base->fx->before_unknown;
        base->fx->before_unknown = false;
        if (!base->fx->before) fx->top[kind] = w;
        else base->fx->before->fx->behind = w;
        base->fx->before = w;
    } else {
        return rr_unknown("work_get with a mode the run does not read");
    }
    return RS_OK;
}

/* A lost work keeps its place in the game's list: the links of the works next to it become unknown. */
void rrx_mark_lost_neighbours(RrxFx *fx, RrWork *w)
{
    if (!w->fx->linked) return;
    if (!w->fx->before && !w->fx->behind) fx->hidden[w->fx->kind] = true;
    if (w->fx->before) w->fx->before->fx->behind_unknown = true;
    if (w->fx->behind) w->fx->behind->fx->before_unknown = true;
}

void rrx_unlink(RrxFx *fx, RrWork *w)
{
    int kind;
    if (!w->fx->linked) return;
    w->fx->linked = false;
    calc_map_set(w->fields, calc_sym("disp_flag"), calc_int(0));
    if (!w->fx->before && !w->fx->behind && (w->fx->before_unknown || w->fx->behind_unknown)) fx->hidden[w->fx->kind] = true;
    if (w->fx->before) w->fx->before->fx->behind_unknown = w->fx->before->fx->behind_unknown || w->fx->behind_unknown;
    if (w->fx->behind) w->fx->behind->fx->before_unknown = w->fx->behind->fx->before_unknown || w->fx->before_unknown;
    kind = w->fx->kind;
    if (!w->fx->before) {
        fx->top[kind] = w->fx->behind;
        if (!w->fx->behind) fx->end[kind] = NULL;
        else w->fx->behind->fx->before = NULL;
    } else if (!w->fx->behind) {
        fx->end[kind] = w->fx->before;
        w->fx->before->fx->behind = NULL;
    } else {
        w->fx->before->fx->behind = w->fx->behind;
        w->fx->behind->fx->before = w->fx->before;
    }
    w->fx->before = NULL;
}

void rrx_alive(const RrxFx *fx, RrxWorkVec *out)
{
    out->n = 0;
    for (size_t i = 0; i < sizeof WALK_FREE / sizeof *WALK_FREE; i++) {
        for (RrWork *w = fx->top[WALK_FREE[i]]; w; w = w->fx->behind) VEC_PUSH(out, w);
    }
}

/* ---- install ---- */

void routine_run_effects_install(RrHooks *h)
{
    static const char *const wrapped[2] = {"pl_char_set", "pl_char_set2"};
    routine_run_hooks_set_call(h, "work_get", rrx_c_work_get, NULL);
    routine_run_hooks_set_call(h, "Pull_work", rrx_c_work_get, NULL);
    routine_run_hooks_set_call(h, "Push_work", rrx_c_work_free, NULL);
    routine_run_hooks_set_call(h, "EF_WK", rrx_c_ef_wk, NULL);
    routine_run_hooks_set_call(h, "CHAR_PART_COPY", rrx_c_char_part_copy, NULL);
    routine_run_hooks_set_call(h, "CHAR_ANIM_COPY", rrx_c_char_anim_copy, NULL);
    routine_run_hooks_set_call(h, "hit_work_set", rrx_c_hit_work_set, NULL);
    routine_run_hooks_set_call(h, "HIT_RESET", rrx_c_hit_reset, NULL);
    routine_run_hooks_set_call(h, "scr_in_x_ck", rrx_c_scr_in_x_ck, NULL);
    routine_run_hooks_set_call(h, "scr_in_y_ck", rrx_c_scr_in_y_ck, NULL);
    for (size_t i = 0; i < 2; i++) {
        SmapVal sv;
        if (smap_get(&h->calls, wrapped[i], &sv)) {
            routine_run_hooks_set_call(h, wrapped[i], rrx_wrap_set, sv.p);
        }
    }
    VEC_PUSH(&h->on_start, rrx_on_start);
    VEC_PUSH(&h->on_spawn, rrx_on_spawn);
    VEC_PUSH(&h->after_fighter, rrx_after_fighter);
    VEC_PUSH(&h->result, rrx_result);
}
