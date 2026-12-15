/* routine_run_float.c: part A of the float stage (routine_run_float.py): f32, literal, the float members, the FMAC list,
 * the float tables of a character's file and the references into them, touches_float, arith, compare, to_int and _pure.
 * The evaluator (FloatEval, float_expr, the engine calls, install) is in routine_run_float_eval.c. */
#include "routine_run_float.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "input_log.h"
#include "pyfloat.h"
#include "pyre.h"

/* ---- numbers ---- */

RrStatus rrf_f32(double x, float *out)
{
    float y;
    if (isnan(x) || isinf(x)) return rr_unknown("a float that is not a finite number");
    y = (float)x; /* struct.pack("<f"): one rounding, ties to even; an overflow is an infinity of a finite x */
    if (isinf(y)) return rr_unknown("a float out of float32's range");
    *out = y;
    return RS_OK;
}

RrStatus rrf_literal(const char *text, CalcVal *out)
{
    size_t n = strlen(text), m;
    bool is_f;
    double d;
    char *err = NULL;
    while (n && (text[n - 1] == 'l' || text[n - 1] == 'L')) n--;
    is_f = n && (text[n - 1] == 'f' || text[n - 1] == 'F');
    m = is_f ? n - 1 : n;
    if (!pyfloat_from_str_n(text, m, &d, &err)) {
        RrStatus st = rr_internal("ValueError", "%s", err);
        free(err);
        return st;
    }
    if (is_f) {
        float f;
        RrStatus st = rrf_f32(d, &f);
        if (st != RS_OK) return st;
        *out = calc_f32(f);
    } else {
        *out = calc_dbl(d);
    }
    return RS_OK;
}

static bool is_flt(CalcVal v) { return v.kind == CV_F32 || v.kind == CV_DBL; }

double rrf_as_double(CalcVal v) { return v.kind == CV_F32 ? (double)v.u.f : v.u.d; }

double rrf_int_to_double(int64_t a)
{
    if (a > 9007199254740992LL || a < -9007199254740992LL) util_die("routine_run_float: the int %lld past 2^53 made a float", (long long)a);
    return (double)a;
}

RrStatus rrf_num(CalcVal v)
{
    if (v.kind == CV_NONE || v.kind == CV_INT || is_flt(v)) return RS_OK;
    return rr_unknown("a float operation on a value that is not a number");
}

/* float(v) of an operand, or f32(float(v)) of an int when to_f32 */
static RrStatus operand(CalcVal v, bool to_f32, double *out)
{
    float f;
    RrStatus st;
    if (is_flt(v)) *out = rrf_as_double(v);
    else if (!to_f32) *out = rrf_int_to_double(v.u.i);
    else {
        if ((st = rrf_f32(rrf_int_to_double(v.u.i), &f)) != RS_OK) return st;
        *out = f;
    }
    return RS_OK;
}

RrStatus rrf_arith(const char *op, CalcVal a, CalcVal b, CalcVal *out)
{
    RrStatus st;
    bool dbl;
    double x, y, r;
    float f;
    if ((st = rrf_num(a)) != RS_OK || (st = rrf_num(b)) != RS_OK) return st;
    if (a.kind == CV_NONE || b.kind == CV_NONE) {
        *out = calc_none();
        return RS_OK;
    }
    dbl = a.kind == CV_DBL || b.kind == CV_DBL;
    if ((st = operand(a, !dbl, &x)) != RS_OK || (st = operand(b, !dbl, &y)) != RS_OK) return st;
    if (!strcmp(op, "+")) r = x + y;
    else if (!strcmp(op, "-")) r = x - y;
    else if (!strcmp(op, "*")) r = x * y;
    else if (!strcmp(op, "/")) {
        if (y == 0.0) return rr_unknown("a float division by zero");
        r = x / y;
    } else {
        return rr_unknown("a float operation the run does not read (%s)", op);
    }
    if (dbl) {
        *out = calc_dbl(r);
        return RS_OK;
    }
    if ((st = rrf_f32(r, &f)) != RS_OK) return st;
    *out = calc_f32(f);
    return RS_OK;
}

RrStatus rrf_compare(const char *op, CalcVal a, CalcVal b, CalcVal *out)
{
    RrStatus st;
    bool fa, fb, res;
    if ((st = rrf_num(a)) != RS_OK || (st = rrf_num(b)) != RS_OK) return st;
    if (a.kind == CV_NONE || b.kind == CV_NONE) {
        *out = calc_none();
        return RS_OK;
    }
    fa = is_flt(a);
    fb = is_flt(b);
    if (!fa && !fb) {
        int64_t x = a.u.i, y = b.u.i;
        if (!strcmp(op, "==")) res = x == y;
        else if (!strcmp(op, "!=")) res = x != y;
        else if (!strcmp(op, "<")) res = x < y;
        else if (!strcmp(op, ">")) res = x > y;
        else if (!strcmp(op, "<=")) res = x <= y;
        else if (!strcmp(op, ">=")) res = x >= y;
        else return rr_internal("KeyError", "'%s'", op);
    } else {
        double x, y;
        /* the integer side takes the float's type: a double for a Dbl, else float32 */
        if ((st = operand(a, b.kind != CV_DBL, &x)) != RS_OK || (st = operand(b, a.kind != CV_DBL, &y)) != RS_OK) return st;
        if (!strcmp(op, "==")) res = x == y;
        else if (!strcmp(op, "!=")) res = x != y;
        else if (!strcmp(op, "<")) res = x < y;
        else if (!strcmp(op, ">")) res = x > y;
        else if (!strcmp(op, "<=")) res = x <= y;
        else if (!strcmp(op, ">=")) res = x >= y;
        else return rr_internal("KeyError", "'%s'", op);
    }
    *out = calc_int(res ? 1 : 0);
    return RS_OK;
}

RrStatus rrf_to_int(CalcVal v, CalcVal *out)
{
    if (is_flt(v)) {
        double d = rrf_as_double(v);
        if (!(d >= -2147483648.0 && d < 2147483648.0)) return rr_unknown("a float out of an integer's range");
        *out = calc_int((int64_t)d);
        return RS_OK;
    }
    *out = v;
    return RS_OK;
}

/* ---- names ---- */

const CalcSet *rrf_float_members(void)
{
    static CalcSet *members;
    char *path, *text;
    PyReIter *it;
    PyReMatch *m;
    if (members) {
        input_log_note_join(calc_root(), "include/pl_work.h");
        return members;
    }
    members = calc_set_new();
    path = util_path_join(calc_root(), "include/pl_work.h");
    text = util_read_text(path);
    free(path);
    if (!text) return members;
    it = pyre_finditer(pyre_cached("^\\s*(Float|VEC3)\\s+(\\w+)\\s*;", PYRE_M), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it))) {
        char *ty = pyre_m_group(m, 1), *name = pyre_m_group(m, 2);
        calc_set_add(members, calc_sym(name));
        if (!strcmp(ty, "VEC3")) {
            for (const char *c = "xyz"; *c; c++) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s.%c", name, *c);
                calc_set_add(members, calc_sym(sb.s));
                sb_free(&sb);
            }
        }
        free(ty);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    free(text);
    return members;
}

const CalcSet *rrf_fmac_routines(const char *stem)
{
    static StrMap cache;
    static bool init;
    SmapVal v;
    CalcSet *out;
    char *path, *text;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    if (smap_get(&cache, stem, &v)) {
        input_log_note_join(calc_root(), "ports/port/data/fmac_dc.tsv");
        return v.p;
    }
    out = calc_set_new();
    path = util_path_join(calc_root(), "ports/port/data/fmac_dc.tsv");
    text = util_read_text(path);
    free(path);
    if (!text) {
        calc_set_add(out, calc_sym("*")); /* no list: every sum with a product may be fused */
    } else {
        StrList lines = util_py_splitlines(text, false);
        for (size_t i = 0; i < lines.n; i++) {
            StrList parts;
            if (!strchr(lines.v[i], '\t')) continue;
            parts = util_py_split(lines.v[i], "\t");
            if (!strcmp(parts.v[0], stem)) calc_set_add(out, calc_sym(parts.v[1]));
            strlist_free(&parts);
        }
        strlist_free(&lines);
        free(text);
    }
    smap_set(&cache, stem, smap_val_p(out));
    return out;
}

bool rrf_is_float_name(const char *name)
{
    const char *dot = strchr(name, '.');
    size_t n = dot ? (size_t)(dot - name) : strlen(name);
    if (calc_set_has(rrf_float_members(), calc_sym(name))) return true;
    if (n == 3 && (!strncmp(name, "pos", 3) || !strncmp(name, "spd", 3) || !strncmp(name, "acc", 3))) return true;
    return !strcmp(name, "stage_top");
}

/* ---- _dim: an integer eval of digits, + - * ( ) and spaces ---- */

typedef struct {
    const char *s;
    size_t i;
    int depth;
} DimP;

static void dim_die(const DimP *p) { util_die("routine_run_float: _dim cannot read %s (Python's eval raises)", p->s); }

static void dim_ws(DimP *p)
{
    for (;;) {
        char c = p->s[p->i];
        if (c == ' ' || c == '\t' || c == '\f') p->i++;
        else if ((c == '\n' || c == '\r' || c == '\v') && p->depth > 0) p->i++;
        else if (c == '\n' || c == '\r' || c == '\v') dim_die(p);
        else return;
    }
}

static int64_t dim_expr(DimP *p);
static int64_t dim_factor(DimP *p);

static int64_t dim_atom(DimP *p)
{
    int64_t v = 0;
    dim_ws(p);
    if (p->s[p->i] == '(') {
        p->i++;
        p->depth++;
        dim_ws(p);
        if (p->s[p->i] == ')') dim_die(p); /* () is a tuple */
        v = dim_expr(p);
        dim_ws(p);
        if (p->s[p->i] != ')') dim_die(p);
        p->i++;
        p->depth--;
        return v;
    }
    if (p->s[p->i] < '0' || p->s[p->i] > '9') dim_die(p);
    {
        size_t st = p->i;
        bool nonzero = false;
        while (p->s[p->i] >= '0' && p->s[p->i] <= '9') {
            if (p->s[p->i] != '0') nonzero = true;
            v = util_add(util_mul(v, 10), p->s[p->i] - '0');
            p->i++;
        }
        if (p->s[st] == '0' && nonzero) dim_die(p); /* 08: leading zeros */
    }
    return v;
}

static int64_t dim_power(DimP *p)
{
    int64_t base = dim_atom(p), e, r = 1;
    dim_ws(p);
    if (p->s[p->i] == '*' && p->s[p->i + 1] == '*') {
        p->i += 2;
        e = dim_factor(p);
        if (e < 0) dim_die(p); /* a float result */
        for (int64_t k = 0; k < e; k++) r = util_mul(r, base);
        return r;
    }
    return base;
}

static int64_t dim_factor(DimP *p)
{
    dim_ws(p);
    if (p->s[p->i] == '-') {
        p->i++;
        return util_sub(0, dim_factor(p));
    }
    if (p->s[p->i] == '+') {
        p->i++;
        return dim_factor(p);
    }
    return dim_power(p);
}

static int64_t dim_term(DimP *p)
{
    int64_t v = dim_factor(p);
    for (;;) {
        dim_ws(p);
        if (p->s[p->i] == '*' && p->s[p->i + 1] != '*') {
            p->i++;
            v = util_mul(v, dim_factor(p));
        } else {
            return v;
        }
    }
}

static int64_t dim_expr(DimP *p)
{
    int64_t v = dim_term(p);
    for (;;) {
        dim_ws(p);
        if (p->s[p->i] == '+') {
            p->i++;
            v = util_add(v, dim_term(p));
        } else if (p->s[p->i] == '-') {
            p->i++;
            v = util_sub(v, dim_term(p));
        } else {
            return v;
        }
    }
}

int rrf_dim(const char *text, int64_t *out)
{
    char *t = util_py_strip(text);
    PyReMatch *m;
    DimP p;
    if (!*t) {
        free(t);
        return 0;
    }
    m = pyre_fullmatch(pyre_cached("[\\d\\s*+()-]+", 0), t, 0, PYRE_END);
    if (!m) {
        free(t);
        return -1;
    }
    pyre_match_free(m);
    p.s = t;
    p.i = 0;
    p.depth = 0;
    *out = dim_expr(&p);
    dim_ws(&p);
    if (p.s[p.i]) dim_die(&p);
    free(t);
    return 1;
}

/* ---- float_structs, tables_in, _file_tables ---- */

StrMap rrf_float_structs(const char *text)
{
    StrMap out;
    PyReIter *it = pyre_finditer(pyre_cached("typedef\\s+struct\\s*\\w*\\s*\\{([^{}]*)\\}\\s*(\\w+)\\s*;", 0), text, 0, PYRE_END);
    PyRe *decl = pyre_cached("(?:Float|float)\\s+(\\w+(?:\\s*,\\s*\\w+)*)", 0);
    PyReMatch *m;
    smap_init(&out);
    while ((m = pyre_iter_next(it))) {
        char *body = pyre_m_group(m, 1), *name = pyre_m_group(m, 2);
        StrList stmts = util_py_split(body, ";"), names = {0};
        bool ok = true;
        for (size_t i = 0; i < stmts.n && ok; i++) {
            char *s = util_py_strip(stmts.v[i]);
            PyReMatch *dm;
            if (!*s) {
                free(s);
                continue;
            }
            dm = pyre_fullmatch(decl, s, 0, PYRE_END);
            if (!dm) {
                ok = false;
            } else {
                char *g = pyre_m_group(dm, 1);
                StrList parts = util_py_split(g, ",");
                for (size_t k = 0; k < parts.n; k++) {
                    char *x = util_py_strip(parts.v[k]);
                    strlist_push(&names, x);
                    free(x);
                }
                strlist_free(&parts);
                free(g);
                pyre_match_free(dm);
            }
            free(s);
        }
        if (ok && names.n) {
            SmapVal old;
            StrList *keep = util_xmalloc(sizeof *keep);
            *keep = names;
            if (smap_get(&out, name, &old)) {
                strlist_free(old.p);
                free(old.p);
            }
            smap_set(&out, name, smap_val_p(keep));
        } else {
            strlist_free(&names);
        }
        strlist_free(&stmts);
        free(body);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

void rrf_structs_free(StrMap *structs)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(structs, &it, &k, &v)) {
        strlist_free(v.p);
        free(v.p);
    }
    smap_free(structs);
}

static bool parse_member_type(const char *ty, RrfMemberType *out)
{
    if (!strcmp(ty, "Float") || !strcmp(ty, "float")) { *out = RRF_MT_FLOAT; return true; }
    if (!strcmp(ty, "Sint8") || !strcmp(ty, "char") || !strcmp(ty, "signed char")) { *out = RRF_MT_S8; return true; }
    if (!strcmp(ty, "Uint8") || !strcmp(ty, "unsigned char")) { *out = RRF_MT_U8; return true; }
    if (!strcmp(ty, "Sint16") || !strcmp(ty, "short") || !strcmp(ty, "signed short")) { *out = RRF_MT_S16; return true; }
    if (!strcmp(ty, "Uint16") || !strcmp(ty, "unsigned short")) { *out = RRF_MT_U16; return true; }
    if (!strcmp(ty, "Sint32") || !strcmp(ty, "int") || !strcmp(ty, "signed int") ||
        !strcmp(ty, "long") || !strcmp(ty, "signed long")) { *out = RRF_MT_S32; return true; }
    if (!strcmp(ty, "Uint32") || !strcmp(ty, "unsigned int") || !strcmp(ty, "unsigned long")) { *out = RRF_MT_U32; return true; }
    return false;
}

static bool parse_struct_body(const char *body, RrfStructDef *out)
{
    PyRe *decl = pyre_cached("^(?:const\\s+)?(Float|float|Sint8|Uint8|Sint16|Uint16|Sint32|Uint32|"
                             "(?:unsigned\\s+|signed\\s+)?(?:char|short|int|long))\\s+(\\w+(?:\\s*,\\s*\\w+)*)$", 0);
    StrList stmts = util_py_split(body, ";");
    StrList names = {0};
    VEC(uint8_t) types = {0};
    bool ok = true;
    for (size_t i = 0; i < stmts.n && ok; i++) {
        char *s = util_py_strip(stmts.v[i]);
        PyReMatch *dm;
        if (!*s) { free(s); continue; }
        dm = pyre_fullmatch(decl, s, 0, PYRE_END);
        if (!dm) {
            ok = false;
        } else {
            char *ty_raw = pyre_m_group(dm, 1), *g = pyre_m_group(dm, 2);
            /* Collapse any internal whitespace (e.g. "unsigned  int") to a single space. */
            char ty_norm[32];
            size_t ti = 0;
            bool sp = false;
            for (const char *p = ty_raw; *p && ti + 1 < sizeof ty_norm; p++) {
                if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
                    if (!sp && ti) { ty_norm[ti++] = ' '; sp = true; }
                } else {
                    ty_norm[ti++] = *p;
                    sp = false;
                }
            }
            if (ti && ty_norm[ti - 1] == ' ') ti--;
            ty_norm[ti] = 0;
            RrfMemberType mt = RRF_MT_FLOAT;
            if (!parse_member_type(ty_norm, &mt)) {
                ok = false;
            } else {
                StrList parts = util_py_split(g, ",");
                for (size_t k = 0; k < parts.n; k++) {
                    char *x = util_py_strip(parts.v[k]);
                    strlist_push(&names, x);
                    VEC_PUSH(&types, (uint8_t)mt);
                    free(x);
                }
                strlist_free(&parts);
            }
            free(ty_raw);
            free(g);
            pyre_match_free(dm);
        }
        free(s);
    }
    strlist_free(&stmts);
    if (ok && names.n) {
        out->members = names;
        out->types = types.v;
        return true;
    }
    strlist_free(&names);
    VEC_FREE(&types);
    return false;
}

StrMap rrf_typed_structs(const char *text)
{
    StrMap out;
    PyReIter *it = pyre_finditer(pyre_cached("typedef\\s+struct\\s*\\w*\\s*\\{([^{}]*)\\}\\s*(\\w+)\\s*;", 0),
                                 text, 0, PYRE_END);
    PyReMatch *m;
    smap_init(&out);
    while ((m = pyre_iter_next(it))) {
        char *body = pyre_m_group(m, 1), *name = pyre_m_group(m, 2);
        RrfStructDef def = {0};
        if (parse_struct_body(body, &def)) {
            SmapVal old;
            RrfStructDef *keep = util_xmalloc(sizeof *keep);
            *keep = def;
            if (smap_get(&out, name, &old)) {
                RrfStructDef *od = old.p;
                strlist_free(&od->members);
                free(od->types);
                free(od);
            }
            smap_set(&out, name, smap_val_p(keep));
        }
        free(body);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

void rrf_typed_structs_free(StrMap *structs)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(structs, &it, &k, &v)) {
        RrfStructDef *d = v.p;
        strlist_free(&d->members);
        free(d->types);
        free(d);
    }
    smap_free(structs);
}

int64_t rrf_stride(const RrfTable *t) { return t->has_members ? (int64_t)t->members.n : 1; }

static bool table_build(const char *text, size_t brace_pos, const char *name, const char *br,
                        const StrList *members, const uint8_t *member_types, RrfTable **out)
{
    size_t i = brace_pos, j, len = strlen(text);
    int64_t depth = 0, stride, rest = 1;
    StrList items = {0}, pieces;
    VEC(int64_t) dims = {0};
    VEC(bool) has = {0};
    PyReFindall fa;
    bool ok = false;
    char *seg;
    for (j = i; j < len; j++) {
        if (text[j] == '{') depth++;
        else if (text[j] == '}') {
            depth--;
            if (depth == 0) break;
        }
    }
    if (depth != 0) goto done;
    seg = util_xstrndup(text + i, j + 1 - i);
    for (char *c = seg; *c; c++)
        if (*c == '{' || *c == '}') *c = ' ';
    pieces = routine_run_split_commas(seg);
    free(seg);
    for (size_t k = 0; k < pieces.n; k++) {
        char *x = util_py_strip(pieces.v[k]);
        if (*x) strlist_push(&items, x);
        free(x);
    }
    strlist_free(&pieces);
    fa = pyre_findall(pyre_cached("\\[([^\\]]*)\\]", 0), br, 0, PYRE_END);
    for (size_t k = 0; k < fa.n; k++) {
        int64_t d = 0;
        int r = rrf_dim(fa.v[k], &d);
        if (r < 0) {
            pyre_findall_free(&fa);
            goto done; /* a ValueError of _dim skips the table */
        }
        VEC_PUSH(&dims, d);
        VEC_PUSH(&has, r > 0);
    }
    pyre_findall_free(&fa);
    stride = members ? (int64_t)members->n : 1;
    for (size_t k = 1; k < dims.n; k++) rest = (has.v[k] && dims.v[k]) ? util_mul(rest, dims.v[k]) : 0;
    if (dims.n && !has.v[0] && rest) {
        dims.v[0] = util_py_floordiv((int64_t)items.n, util_mul(rest, stride));
        has.v[0] = true;
    }
    for (size_t k = 0; k < dims.n; k++)
        if (!has.v[k]) goto done;
    if (!rest || (int64_t)items.n != util_mul(util_mul(rest, dims.v[0]), stride)) goto done;
    if (dims.n > RRF_MAX_DIMS) util_die("routine_run_float: the float table %s has %zu dimensions", name, dims.n);
    {
        RrfTable *t = util_xcalloc(1, sizeof *t);
        t->name = calc_sym(name);
        t->items = items;
        items.v = NULL;
        items.n = items.cap = 0;
        t->ndims = (int)dims.n;
        for (size_t k = 0; k < dims.n; k++) {
            if (dims.v[k] > INT32_MAX || dims.v[k] < INT32_MIN) util_die("routine_run_float: a dimension of %s past 32 bits", name);
            t->dims[k] = (int32_t)dims.v[k];
        }
        t->has_members = members != NULL;
        if (members) {
            for (size_t k = 0; k < members->n; k++) strlist_push(&t->members, members->v[k]);
            if (member_types && members->n) {
                t->member_types = util_xmalloc(members->n);
                memcpy(t->member_types, member_types, members->n);
            }
        }
        *out = t;
        ok = true;
    }
done:
    strlist_free(&items);
    VEC_FREE(&dims);
    VEC_FREE(&has);
    return ok;
}

static void tables_push(StrMap *out, RrfTable *t)
{
    SmapVal v;
    RrfTableList *l;
    if (smap_get(out, t->name, &v)) {
        l = v.p;
    } else {
        l = util_xcalloc(1, sizeof *l);
        smap_set(out, t->name, smap_val_p(l));
    }
    VEC_PUSH(l, t);
}

/* One match of _TABLE_RE: true with the table in *out, false where the Python loop goes on to the next match. */
static bool table_of(const char *text, const PyReMatch *m, const StrMap *structs, RrfTable **out)
{
    char *ty = pyre_m_group(m, 1), *name = pyre_m_group(m, 2), *br = pyre_m_group(m, 3);
    const StrList *members = NULL;
    bool ok = false;
    if (strcmp(ty, "Float") && strcmp(ty, "float")) {
        SmapVal v;
        if (!smap_get(structs, ty, &v)) goto done;
        members = v.p;
    }
    ok = table_build(text, (size_t)pyre_m_end(m, 0) - 1, name, br, members, NULL, out);
done:
    free(ty);
    free(name);
    free(br);
    return ok;
}

StrMap rrf_tables_in(const char *text, const StrMap *structs)
{
    StrMap out;
    PyReIter *it = pyre_finditer(
        pyre_cached("(?:\\bstatic\\s+|\\bSD\\s+)?(?:\\bconst\\s+)?\\b(Float|float|[A-Z_][A-Z0-9_]*)\\s+(\\w+)\\s*((?:\\[[^\\]]*\\]\\s*)+)=\\s*\\{", 0),
        text, 0, PYRE_END);
    PyReMatch *m;
    smap_init(&out);
    while ((m = pyre_iter_next(it))) {
        RrfTable *t = NULL;
        if (table_of(text, m, structs, &t)) tables_push(&out, t);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

StrMap rrf_typed_tables_in(const char *text, const StrMap *typed_structs)
{
    StrMap out;
    PyReIter *it = pyre_finditer(
        pyre_cached("(?:\\bstatic\\s+|\\bSD\\s+)?(?:\\bconst\\s+)?\\b(Float|float|[A-Z_][A-Z0-9_]*)\\s+(\\w+)\\s*((?:\\[[^\\]]*\\]\\s*)+)=\\s*\\{", 0),
        text, 0, PYRE_END);
    PyReMatch *m;
    smap_init(&out);
    while ((m = pyre_iter_next(it))) {
        char *ty = pyre_m_group(m, 1), *name = pyre_m_group(m, 2), *br = pyre_m_group(m, 3);
        const StrList *members = NULL;
        const uint8_t *mtypes = NULL;
        bool want = true;
        if (strcmp(ty, "Float") && strcmp(ty, "float")) {
            SmapVal v;
            if (!typed_structs || !smap_get(typed_structs, ty, &v)) {
                want = false;
            } else {
                const RrfStructDef *def = v.p;
                members = &def->members;
                mtypes = def->types;
            }
        }
        if (want) {
            RrfTable *t = NULL;
            if (table_build(text, (size_t)pyre_m_end(m, 0) - 1, name, br, members, mtypes, &t))
                tables_push(&out, t);
        }
        free(ty);
        free(name);
        free(br);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

StrMap rrf_anon_struct_tables(const char *text)
{
    StrMap out;
    PyReIter *it = pyre_finditer(
        pyre_cached("(?:\\bstatic\\s+|\\bSD\\s+)?(?:\\bconst\\s+)?\\bstruct\\s*\\{([^{}]*)\\}\\s*(\\w+)\\s*((?:\\[[^\\]]*\\]\\s*)+)=\\s*\\{", 0),
        text, 0, PYRE_END);
    PyReMatch *m;
    smap_init(&out);
    while ((m = pyre_iter_next(it))) {
        char *body = pyre_m_group(m, 1), *name = pyre_m_group(m, 2), *br = pyre_m_group(m, 3);
        RrfStructDef def = {0};
        if (parse_struct_body(body, &def)) {
            RrfTable *t = NULL;
            if (table_build(text, (size_t)pyre_m_end(m, 0) - 1, name, br, &def.members, def.types, &t))
                tables_push(&out, t);
            strlist_free(&def.members);
            free(def.types);
        }
        free(body);
        free(name);
        free(br);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

static void table_free(RrfTable *t)
{
    strlist_free(&t->items);
    strlist_free(&t->members);
    free(t->member_types);
    calc_intmap_free(t->values);
    free(t);
}

void rrf_tables_free(StrMap *tables)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(tables, &it, &k, &v)) {
        RrfTableList *l = v.p;
        for (size_t i = 0; i < l->n; i++) table_free(l->v[i]);
        VEC_FREE(l);
        free(l);
    }
    smap_free(tables);
}

const RrfFileTables *rrf_file_tables(int char_id)
{
    static RrfFileTables *cache[256];
    RrfFileTables *ft;
    StrBuf text;
    bool first = true;
    if (char_id < 0 || char_id > 255) util_die("rrf_file_tables: id %d", char_id);
    if (cache[char_id]) {
        if (input_log_active()) {
            char rel[64];
            snprintf(rel, sizeof rel, "src/s_pl%02x.c", char_id);
            input_log_note_join(calc_root(), rel);
            snprintf(rel, sizeof rel, "include/pl%02x_def.h", char_id);
            input_log_note_join(calc_root(), rel);
        }
        return cache[char_id];
    }
    sb_init(&text);
    for (int k = 0; k < 2; k++) {
        char rel[64], *path, *raw, *s;
        snprintf(rel, sizeof rel, k == 0 ? "src/s_pl%02x.c" : "include/pl%02x_def.h", char_id);
        path = util_path_join(calc_root(), rel);
        raw = util_read_text(path);
        free(path);
        if (!raw) continue;
        s = csrc_strip_comments(raw);
        if (!first) sb_putc(&text, '\n');
        sb_puts(&text, s);
        first = false;
        free(s);
        free(raw);
    }
    ft = util_xcalloc(1, sizeof *ft);
    ft->structs = rrf_float_structs(text.s ? text.s : "");
    ft->tables = rrf_tables_in(text.s ? text.s : "", &ft->structs);
    sb_free(&text);
    cache[char_id] = ft;
    return ft;
}

/* text at *p after blanks, then the word w; moves *p past it */
static bool hdr_word(const char **p, const char *w)
{
    size_t n = strlen(w);
    while (isspace((unsigned char)**p)) (*p)++;
    if (strncmp(*p, w, n)) return false;
    if ((isalnum((unsigned char)w[n - 1]) || w[n - 1] == '_') &&
        (isalnum((unsigned char)(*p)[n]) || (*p)[n] == '_')) return false;
    *p += n;
    return true;
}

/* an identifier at *p after blanks, copied to out */
static bool hdr_ident(const char **p, char *out, size_t cap)
{
    size_t n = 0;
    while (isspace((unsigned char)**p)) (*p)++;
    if (!(isalpha((unsigned char)**p) || **p == '_')) return false;
    while ((isalnum((unsigned char)(*p)[n]) || (*p)[n] == '_') && n + 1 < cap) { out[n] = (*p)[n]; n++; }
    if (isalnum((unsigned char)(*p)[n]) || (*p)[n] == '_') return false;
    out[n] = 0;
    *p += n;
    return true;
}

const RrfTable *rrf_header_inline_table(int char_id, const char *fn)
{
    static StrMap cache[256];
    static bool init[256];
    SmapVal got;
    char rel[64];
    if (char_id < 0 || char_id > 255 || !fn) return NULL;
    snprintf(rel, sizeof rel, "include/pl%02x_def.h", char_id);
    input_log_note_join(calc_root(), rel);
    if (!init[char_id]) { smap_init(&cache[char_id]); init[char_id] = true; }
    if (smap_get(&cache[char_id], fn, &got)) return got.p;
    const RrfTable *found = NULL;
    char *path = util_path_join(calc_root(), rel), *raw = util_read_text(path);
    free(path);
    char *text = raw ? csrc_strip_comments(raw) : NULL;
    free(raw);
    /* static inline const T *fn( int P ) { static const T TABLE[N] = { ... } ; return &TABLE[P] ; } */
    for (const char *s = text ? strstr(text, "static") : NULL; s && !found; s = strstr(s + 1, "static")) {
        const char *p = s;
        char ty[64], ty2[64], name[64], par[64], tab[64], tab2[64], par2[64];
        if (!hdr_word(&p, "static") || !hdr_word(&p, "inline") || !hdr_word(&p, "const") ||
            !hdr_ident(&p, ty, sizeof ty) || !hdr_word(&p, "*") || !hdr_ident(&p, name, sizeof name) ||
            strcmp(name, fn) || !hdr_word(&p, "(") || !hdr_word(&p, "int") || !hdr_ident(&p, par, sizeof par) ||
            !hdr_word(&p, ")") || !hdr_word(&p, "{")) continue;
        const char *decl = p;
        if (!hdr_word(&p, "static") || !hdr_word(&p, "const") || !hdr_ident(&p, ty2, sizeof ty2) || strcmp(ty, ty2) ||
            !hdr_ident(&p, tab, sizeof tab) || !hdr_word(&p, "[")) continue;
        const char *brace = strchr(p, '{');
        if (!brace) continue;
        int depth = 0;
        const char *q = brace;
        for (; *q; q++) {
            if (*q == '{') depth++;
            else if (*q == '}' && --depth == 0) break;
        }
        if (!*q) continue;
        p = q + 1;
        if (!hdr_word(&p, ";")) continue;
        const char *decl_end = p;
        if (!hdr_word(&p, "return") || !hdr_word(&p, "&") || !hdr_ident(&p, tab2, sizeof tab2) || strcmp(tab, tab2) ||
            !hdr_word(&p, "[") || !hdr_ident(&p, par2, sizeof par2) || strcmp(par, par2) || !hdr_word(&p, "]") ||
            !hdr_word(&p, ";") || !hdr_word(&p, "}")) continue;
        char *one = util_xstrndup(decl, (size_t)(decl_end - decl));
        /* the struct may hold sized integers beside its Floats (include/pl03_def.h:64-68 PL03_AIM: cos, sin, rot) */
        StrMap structs = rrf_typed_structs(text);
        StrMap tabs = rrf_typed_tables_in(one, &structs);
        rrf_typed_structs_free(&structs);
        free(one);
        SmapVal tv;
        if (smap_len(&tabs) == 1 && smap_get(&tabs, tab, &tv) && ((RrfTableList *)tv.p)->n == 1 &&
            ((RrfTableList *)tv.p)->v[0]->ndims == 1 && ((RrfTableList *)tv.p)->v[0]->has_members) {
            found = ((RrfTableList *)tv.p)->v[0];
            ((RrfTableList *)tv.p)->n = 0; /* kept for the process, as rrf_file_tables keeps its tables */
        }
        rrf_tables_free(&tabs);
    }
    free(text);
    smap_set(&cache[char_id], fn, smap_val_p((void *)found));
    return found;
}

/* ---- references ---- */

RrfRef *rrf_ref_new(CalcArena *a, const RrfTable *t, int64_t off, int ndims, const int32_t *dims)
{
    RrfRef *r = calc_arena_alloc(a, sizeof *r);
    r->tab = t;
    r->tab_name = t->name;
    r->off = off;
    r->lower = 0;
    r->upper = (int64_t)t->items.n;
    r->ndims = (uint8_t)ndims;
    for (int i = 0; i < ndims; i++) r->dims[i] = dims[i];
    return r;
}

static CalcVal ref_val(const RrfRef *r, uint8_t kind)
{
    CalcVal v = {0};
    v.kind = kind;
    v.u.fref = r;
    return v;
}

CalcVal rrf_val_farr(const RrfRef *r) { return ref_val(r, CV_FARR); }
CalcVal rrf_val_fptr(const RrfRef *r) { return ref_val(r, CV_FPTR); }
CalcVal rrf_val_fstruct(const RrfRef *r) { return ref_val(r, CV_FSTRUCT); }

CalcVal rrf_table_arr(CalcArena *a, const RrfTable *t) { return rrf_val_farr(rrf_ref_new(a, t, 0, t->ndims, t->dims)); }

RrStatus rrf_decay(CalcArena *a, const RrfRef *arr, CalcVal *out)
{
    if (arr->tab->automatic_readonly) return rr_unknown("pointer into an automatic float table");
    if (arr->ndims != 1) return rr_unknown("a pointer to a row of the float table %s", arr->tab_name);
    /* A row of a static table lies inside the table's one block, its rows stored one after another, so a pointer
     * to a row may move over the whole table, as the game's do (src/shl22_00.c:139,158,169-170 move a pointer to
     * shl22_00_fire_spd_tbl[0] into its later rows; src/s_pl0e.c:954 walks fang_spd from its first float).
     * rrf_ref_new bounds it by the table, and only a move past the table stays unknown. */
    RrfRef *p = rrf_ref_new(a, arr->tab, arr->off, 0, NULL);
    *out = rrf_val_fptr(p);
    return RS_OK;
}

CalcVal rrf_moved(CalcArena *a, const RrfRef *p, int64_t k)
{
    RrfRef *r = rrf_ref_new(a, p->tab, util_add(p->off, util_mul(k, rrf_stride(p->tab))), 0, NULL);
    r->lower = p->lower;
    r->upper = p->upper;
    return rrf_val_fptr(r);
}

/* ---- which expressions are float ones ---- */

const CalcSet *rrf_float_vars(const CalcMap *vars)
{
    static CalcSym key; /* interned once: this runs for every name of every float expression */
    CalcVal v;
    if (!key) key = calc_sym("$float");
    if (!vars || !calc_map_get(vars, key, &v)) return NULL;
    if (v.kind != CV_NAMES || !v.u.names || !calc_set_len(v.u.names)) return NULL;
    return v.u.names;
}

bool rrf_is_float_value(CalcVal v)
{
    return v.kind == CV_F32 || v.kind == CV_DBL || v.kind == CV_FARR || v.kind == CV_FPTR || v.kind == CV_FSTRUCT;
}

static bool is_dot(const RrExpr *callee)
{
    return callee && callee->kind == RX_ID && (!strcmp(callee->s, "DOT_X") || !strcmp(callee->s, "DOT_Y"));
}

/* lw->name where lw holds an effect's own area (the "<work>.work" of SHLxx_yy_LW) and the file's own structs declare
 * name with an integer type: shl34_03.c:14 Sint8 f, which PLAYER_WORK's Float f (pl_work.h:35) would otherwise make
 * a float by its name alone. */
bool rrf_own_int_member(const RrExpr *n, const CalcMap *vars)
{
    CalcVal v = calc_none();
    SmapVal tv;
    if (!n || n->kind != RX_MEM || !n->a || n->a->kind != RX_ID || !vars || !calc_map_get(vars, n->a->s, &v) ||
        v.kind != CV_LOCAL || !v.u.local || !v.u.local->work || !v.u.local->work->ltypes)
        return false;
    const char *wn = v.u.local->work->name;
    size_t len = wn ? strlen(wn) : 0;
    return len > 5 && !strcmp(wn + len - 5, ".work") && smap_get(v.u.local->work->ltypes, n->s, &tv);
}

/* lw->name or lw->name.x|y|z where lw holds an effect's own area and the file's own structs declare name a VEC3
 * (src/shl16_01.c:22 aim_pos): three floats, which the float evaluator holds (its vtypes, set in a preview). */
bool rrf_own_vec3_member(const RrExpr *n, const CalcMap *vars)
{
    CalcVal v = calc_none();
    if (!n || n->kind != RX_MEM || !n->a || n->a->kind != RX_ID || !vars || !calc_map_get(vars, n->a->s, &v) ||
        v.kind != CV_LOCAL || !v.u.local || !v.u.local->work || !v.u.local->work->vtypes)
        return false;
    const char *dot = strchr(n->s, '.');
    if (!dot) return smap_get(v.u.local->work->vtypes, n->s, NULL);
    if (strlen(dot + 1) != 1 || !strchr("xyz", dot[1])) return false;
    return smap_get(v.u.local->work->vtypes, calc_sym_n(n->s, (size_t)(dot - n->s)), NULL);
}

bool rrf_touches_float(const RrExpr *n, const CalcMap *vars, const StrMap *tables)
{
    if (!n) return false;
    switch (n->kind) {
    case RX_FLT: return true;
    case RX_MEM:
        if (rrf_is_float_name(n->s) && !rrf_own_int_member(n, vars)) return true;
        if (rrf_own_vec3_member(n, vars)) return true;
        break;
    case RX_ID: {
        const CalcSet *fv = rrf_float_vars(vars);
        CalcVal v = calc_none();
        bool in_vars = vars && calc_map_get(vars, n->s, &v);
        if (fv && calc_set_has(fv, n->s)) return true;
        if (rrf_is_float_value(v)) return true;
        if (v.kind == CV_SCRATCH && (v.u.scratch->vector || v.u.scratch->vec_array[0])) return true;
        if (!in_vars && tables && smap_get(tables, n->s, NULL)) return true;
        break;
    }
    case RX_CALL:
        if (is_dot(n->a)) return true;
        break;
    case RX_CAST:
        for (size_t i = 0; i < n->nwords; i++)
            if (!strcmp(n->words[i], "Float") || !strcmp(n->words[i], "float") || !strcmp(n->words[i], "double")) return true;
        break;
    default: break;
    }
    if (rrf_touches_float(n->a, vars, tables) || rrf_touches_float(n->b, vars, tables) || rrf_touches_float(n->c, vars, tables))
        return true;
    for (size_t i = 0; i < n->n; i++)
        if (rrf_touches_float(n->items[i], vars, tables)) return true;
    return false;
}

bool rrf_pure(const RrExpr *n)
{
    if (!n) return true;
    if (n->kind == RX_CALL && is_dot(n->a)) {
        for (size_t i = 0; i < n->n; i++)
            if (!rrf_pure(n->items[i])) return false;
        return true;
    }
    if (n->kind == RX_CALL || n->kind == RX_ASSIGN || n->kind == RX_PRE || n->kind == RX_POST) return false;
    if (!rrf_pure(n->a) || !rrf_pure(n->b) || !rrf_pure(n->c)) return false;
    for (size_t i = 0; i < n->n; i++)
        if (!rrf_pure(n->items[i])) return false;
    return true;
}
