/* gen_build_timing2: Rule A / Rule B advantage and fill_timing of tools/gen_movelists.py (lines 796 to 1326). */
#include "gen_build_timing.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing_priv.h"
#include "gen_build.h"
#include "pyre.h"
#include "routine_run_priv.h"

/* ---- small local helpers ---- */

static const McSrc *load_char_src(int char_id)
{
    char rel[32];
    char *path;
    const McSrc *src;
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)(char_id & 0xFF));
    path = util_path_join(gen_build_src_root(), rel);
    src = gen_build_load_src(path);
    free(path);
    return src;
}

static void replace_str(char **dst, const char *s)
{
    char *copy = util_xstrdup(s);
    free(*dst);
    *dst = copy;
}

static bool strlist_has(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

static const PyJson *routines_get(const PyJson *routines, int64_t g, int64_t a)
{
    char key[48];
    const PyJson *arr;
    if (!routines || pyjson_type(routines) != PYJSON_OBJECT) return NULL;
    snprintf(key, sizeof key, "%lld:%lld", (long long)g, (long long)a);
    arr = pyjson_obj_get(routines, key);
    if (!arr || pyjson_type(arr) != PYJSON_ARRAY || pyjson_arr_len(arr) == 0) return NULL;
    return arr;
}

static char *json_to_str(const PyJson *v)
{
    if (!v || pyjson_type(v) == PYJSON_NULL) return util_xstrdup("None");
    if (pyjson_type(v) == PYJSON_STRING) return util_xstrdup(pyjson_get_str(v));
    if (pyjson_type(v) == PYJSON_INT) {
        char buf[32];
        snprintf(buf, sizeof buf, "%lld", (long long)pyjson_get_int(v));
        return util_xstrdup(buf);
    }
    if (pyjson_type(v) == PYJSON_BOOL) return util_xstrdup(pyjson_get_bool(v) ? "True" : "False");
    return pyjson_dumps(v, -1, false, false);
}

/* ---- Rule A / Rule B: _hit_value, _cond_kind, leave_kind, stop_gain_rule, run_timed_advantage ---- */

static PyRe *re_routine_write(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached(
        "(?:(?:\\+\\+|--)\\s*(\\w+)\\s*->\\s*routine_[0-3]\\b)|(?:\\b(\\w+)\\s*->\\s*routine_[0-3]\\s*(?:\\+\\+|--|[-+*/|&^]?=(?!=)))",
        0);
    return re;
}
static PyRe *re_field(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b(\\w+)\\s*->\\s*(\\w+(?:\\.\\w+)?)", 0);
    return re;
}
static PyRe *re_stepped(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached(
        "(?:\\b(\\w+\\s*->\\s*\\w+(?:\\.\\w+)?)\\s*(?:\\+\\+|--|[-+]=))|(?:(?:\\+\\+|--)\\s*(\\w+\\s*->\\s*\\w+(?:\\.\\w+)?))",
        0);
    return re;
}
static PyRe *re_written(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached(
        "(?:\\b(\\w+\\s*->\\s*\\w+(?:\\.\\w+)?)\\s*(?:[-+*/|&^]?=(?!=)|\\+\\+|--))|(?:(?:\\+\\+|--)\\s*(\\w+\\s*->\\s*\\w+(?:\\.\\w+)?))",
        0);
    return re;
}
static PyRe *re_callee(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b([A-Za-z_]\\w*)\\s*\\(", 0);
    return re;
}

static CalcSym norm_ref(const char *ref)
{
    StrBuf sb;
    CalcSym sym;
    sb_init(&sb);
    for (const char *p = ref; *p; p++)
        if (!util_py_isspace((unsigned char)*p)) sb_putc(&sb, *p);
    sym = calc_sym(sb.s ? sb.s : "");
    sb_free(&sb);
    return sym;
}

static bool hr_value(const char *name, int64_t *out)
{
    SmapVal sv;
    char *st;
    bool ok;
    if (!smap_get(routine_run_engine_defs(), name, &sv) || !sv.p) return false;
    st = util_py_strip(sv.p);
    ok = st[0] != '\0' && util_py_int(st, 0, out);
    free(st);
    return ok;
}

static bool ev_hit(const RrExpr *n, const char *me, int64_t hit_flag, int64_t *out)
{
    switch (n->kind) {
    case RX_NUM: *out = n->num; return true;
    case RX_ID: return util_startswith(n->s, "HR_") && hr_value(n->s, out);
    case RX_MEM:
        if (n->a->kind == RX_ID && !strcmp(n->a->s, me) && !strcmp(n->s, "hit_flag")) {
            *out = hit_flag;
            return true;
        }
        return false;
    case RX_CAST: return ev_hit(n->a, me, hit_flag, out);
    case RX_UN: {
        int64_t v = 0;
        if (!ev_hit(n->a, me, hit_flag, &v)) return false;
        if (!strcmp(n->s, "!")) *out = v == 0 ? 1 : 0;
        else if (!strcmp(n->s, "~")) *out = ~v;
        else if (!strcmp(n->s, "-")) *out = -v;
        else *out = v;
        return true;
    }
    case RX_BIN: {
        const char *op = n->s;
        int64_t a = 0, b = 0;
        bool ha = ev_hit(n->a, me, hit_flag, &a);
        if (!strcmp(op, "&&") || !strcmp(op, "||")) {
            bool sh = !strcmp(op, "||");
            bool hb;
            if (ha && (a != 0) == sh) {
                *out = sh ? 1 : 0;
                return true;
            }
            hb = ev_hit(n->b, me, hit_flag, &b);
            if (hb && (b != 0) == sh) {
                *out = sh ? 1 : 0;
                return true;
            }
            if (!ha || !hb) return false;
            *out = sh ? 0 : 1;
            return true;
        }
        if (!ha || !ev_hit(n->b, me, hit_flag, &b)) return false;
        if (!strcmp(op, "&")) { *out = a & b; return true; }
        if (!strcmp(op, "|")) { *out = a | b; return true; }
        if (!strcmp(op, "^")) { *out = a ^ b; return true; }
        if (!strcmp(op, "==")) { *out = a == b ? 1 : 0; return true; }
        if (!strcmp(op, "!=")) { *out = a != b ? 1 : 0; return true; }
        if (!strcmp(op, "<")) { *out = a < b ? 1 : 0; return true; }
        if (!strcmp(op, ">")) { *out = a > b ? 1 : 0; return true; }
        if (!strcmp(op, "<=")) { *out = a <= b ? 1 : 0; return true; }
        if (!strcmp(op, ">=")) { *out = a >= b ? 1 : 0; return true; }
        return false;
    }
    default: return false;
    }
}

bool gen_build_hit_value(const char *text, const char *me, int64_t hit_flag, int64_t *out)
{
    const RrExpr *tree = NULL;
    RrStatus st = routine_run_parse_expr(text, &tree);
    if (st != RS_OK) {
        routine_run_err_clear();
        return false;
    }
    return ev_hit(tree, me, hit_flag, out);
}

static const char *cond_kind(const char *text, const char *me, const CalcSet *stepped, const CalcSet *written)
{
    char *ea = NULL;
    CtStatus st = ct_end_arg(text, &ea);
    PyReFindall refs;
    bool has_moved = false, has_incdec = false;
    const char *res = "other";

    if (st == CT_OK && ea) {
        bool eq = !strcmp(ea, me);
        free(ea);
        if (eq) return "end";
    } else {
        if (st != CT_OK) code_timing_err_clear();
        free(ea);
    }
    if (strstr(text, "pl_char_move")) return "other";
    refs = pyre_findall(re_field(), text, 0, PYRE_END);
    if (!refs.n) {
        pyre_findall_free(&refs);
        return NULL;
    }
    {
        bool only_cg_type = true;
        for (size_t i = 0; i < refs.n; i++) {
            const char *o = refs.v[i * 2], *f = refs.v[i * 2 + 1];
            if (strcmp(o, me) != 0 || strcmp(f, "cg_type") != 0) {
                only_cg_type = false;
                break;
            }
        }
        if (only_cg_type) {
            pyre_findall_free(&refs);
            return "type";
        }
    }
    for (size_t i = 0; i < refs.n; i++) {
        StrBuf key;
        sb_init(&key);
        sb_printf(&key, "%s->%s", refs.v[i * 2], refs.v[i * 2 + 1]);
        if (calc_set_has(stepped, calc_sym(key.s))) has_moved = true;
        sb_free(&key);
    }
    {
        PyReMatch *im = pyre_search(pyre_cached("\\+\\+|--", 0), text, 0, PYRE_END);
        has_incdec = im != NULL;
        pyre_match_free(im);
    }
    if (has_incdec || has_moved) {
        bool all_ok = true;
        for (size_t i = 0; i < refs.n; i++) {
            const char *o = refs.v[i * 2], *f = refs.v[i * 2 + 1];
            StrBuf key;
            CalcSym sym;
            sb_init(&key);
            sb_printf(&key, "%s->%s", o, f);
            sym = calc_sym(key.s);
            sb_free(&key);
            if (calc_set_has(stepped, sym)) continue;
            if (strcmp(o, me) != 0 || util_startswith(f, "cg_") || !strcmp(f, "hit_flag") || calc_set_has(written, sym)) {
                all_ok = false;
                break;
            }
        }
        if (all_ok) res = "counter";
    }
    pyre_findall_free(&refs);
    return res;
}

typedef struct {
    char *text;
    bool pol;
} PathStep;

typedef VEC(PathStep) PathVec;

typedef struct {
    PathVec path;
    const CtNode *branch;
    bool through_call;
} LeaveFound;

typedef struct {
    const StrMap *funcs;
    CalcSet *enders;
    StrMap leaving;
    VEC(LeaveFound) found;
} LeaveCtx;

static PathVec path_copy(const PathVec *p)
{
    PathVec out = {0};
    for (size_t i = 0; i < p->n; i++) {
        PathStep s = {util_xstrdup(p->v[i].text), p->v[i].pol};
        VEC_PUSH(&out, s);
    }
    return out;
}

static void path_free(PathVec *p)
{
    for (size_t i = 0; i < p->n; i++) free(p->v[i].text);
    VEC_FREE(p);
}

static bool is_ident_ch(unsigned char c)
{
    return isalnum(c) || c == '_';
}

static bool has_me_first_arg(const char *text, const char *callee)
{
    size_t clen = strlen(callee);
    if (!clen) return false;
    for (const char *p = text; (p = strstr(p, callee)) != NULL; p++) {
        if ((p == text || !is_ident_ch((unsigned char)p[-1])) && !is_ident_ch((unsigned char)p[clen])) {
            const char *q = p + clen;
            while (*q && util_py_isspace((unsigned char)*q)) q++;
            if (*q == '(') {
                q++;
                while (*q && util_py_isspace((unsigned char)*q)) q++;
                if (q[0] == 'M' && q[1] == 'E' && !is_ident_ch((unsigned char)q[2])) return true;
            }
        }
    }
    return false;
}

static char *fighter_text(const StrMap *funcs, const char *fname, const char *text)
{
    SmapVal fv;
    StrList params;
    const char *param;
    size_t plen, tlen;
    bool bounded;
    StrBuf out;
    if (!smap_get(funcs, fname, &fv)) return NULL;
    params = code_timing_params(fv.p);
    if (!params.n) {
        strlist_free(&params);
        return NULL;
    }
    param = params.v[0];
    plen = strlen(param);
    tlen = strlen(text);
    bounded = plen > 0 && is_ident_ch((unsigned char)param[0]) && is_ident_ch((unsigned char)param[plen - 1]);
    sb_init(&out);
    sb_puts(&out, "");
    if (!plen || !bounded) {
        sb_puts(&out, text);
    } else {
        size_t i = 0;
        while (i < tlen) {
            if (i + plen <= tlen && memcmp(text + i, param, plen) == 0 &&
                (i == 0 || !is_ident_ch((unsigned char)text[i - 1])) &&
                (i + plen == tlen || !is_ident_ch((unsigned char)text[i + plen]))) {
                sb_puts(&out, "ME");
                i += plen;
            } else {
                sb_putc(&out, text[i]);
                i++;
            }
        }
    }
    strlist_free(&params);
    return sb_take(&out);
}

static bool can_leave_fn(LeaveCtx *ctx, const char *callee)
{
    SmapVal sv;
    CalcSet *reach;
    size_t it = 0;
    CalcSym r;
    bool yes = false;
    if (smap_get(&ctx->leaving, callee, &sv)) return sv.i != 0;
    reach = routine_run_reach_of(ctx->funcs, callee);
    while (calc_set_next(reach, &it, &r)) {
        SmapVal fv;
        char *ft;
        PyReMatch *rw;
        if (!smap_get(ctx->funcs, r, &fv)) continue;
        ft = csrc_func_text(fv.p);
        rw = pyre_search(re_routine_write(), ft, 0, PYRE_END);
        if (rw) {
            pyre_match_free(rw);
            yes = true;
        } else {
            PyReFindall cs = pyre_findall(re_callee(), ft, 0, PYRE_END);
            for (size_t i = 0; i < cs.n; i++) {
                if (calc_set_has(ctx->enders, calc_sym(cs.v[i]))) {
                    yes = true;
                    break;
                }
            }
            pyre_findall_free(&cs);
        }
        free(ft);
        if (yes) break;
    }
    calc_set_free(reach);
    smap_set(&ctx->leaving, callee, smap_val_i(yes ? 1 : 0));
    return yes;
}

static bool node_returns(const CtNode *n)
{
    if (!n) return false;
    if (n->kind == CTK_RETURN) return true;
    return n->kind == CTK_BLOCK && n->items.n > 0 && n->items.v[n->items.n - 1]->kind == CTK_RETURN;
}

static bool leave_walk_fn(LeaveCtx *ctx, const char *fname, const PathVec *path, const StrList *stack);

static void leave_walk_node(LeaveCtx *ctx, const char *fname, const CtNode *n, const PathVec *path, const CtNode *branch,
                            const StrList *stack)
{
    char *text;
    if (!n) return;
    text = fighter_text(ctx->funcs, fname, n->text ? n->text : "");
    if (!text) text = util_xstrdup("");

    if (n->kind == CTK_EXPR || n->kind == CTK_RETURN) {
        bool own = false, has_ender = false;
        PyReIter *it = pyre_finditer(re_routine_write(), text, 0, PYRE_END);
        PyReMatch *m;
        PyReFindall callees;
        while ((m = pyre_iter_next(it)) != NULL) {
            char *g = pyre_m_start(m, 1) >= 0 ? pyre_m_group(m, 1) : pyre_m_group(m, 2);
            if (g && !strcmp(g, "ME")) own = true;
            free(g);
            pyre_match_free(m);
            if (own) break;
        }
        pyre_iter_free(it);
        callees = pyre_findall(re_callee(), text, 0, PYRE_END);
        for (size_t i = 0; i < callees.n; i++) {
            if (calc_set_has(ctx->enders, calc_sym(callees.v[i]))) {
                has_ender = true;
                break;
            }
        }
        if (own || has_ender) {
            LeaveFound lf = {path_copy(path), branch, false};
            VEC_PUSH(&ctx->found, lf);
        } else {
            for (size_t i = 0; i < callees.n; i++) {
                const char *c = callees.v[i];
                if (smap_get(ctx->funcs, c, NULL) && !strlist_has(stack, c) && strcmp(c, fname) != 0 && can_leave_fn(ctx, c)) {
                    bool inlined = false;
                    if (has_me_first_arg(text, c)) {
                        StrList next_stack = {0};
                        for (size_t si = 0; si < stack->n; si++) strlist_push(&next_stack, stack->v[si]);
                        strlist_push(&next_stack, c);
                        inlined = leave_walk_fn(ctx, c, path, &next_stack);
                        strlist_free(&next_stack);
                    }
                    if (!inlined) {
                        LeaveFound lf = {path_copy(path), branch, true};
                        VEC_PUSH(&ctx->found, lf);
                    }
                }
            }
        }
        pyre_findall_free(&callees);
        free(text);
        return;
    }

    if (n->kind == CTK_IF) {
        PathVec pt = path_copy(path), pf = path_copy(path);
        PathStep st = {util_xstrdup(text), true}, sf = {util_xstrdup(text), false};
        VEC_PUSH(&pt, st);
        VEC_PUSH(&pf, sf);
        leave_walk_node(ctx, fname, n->a, &pt, n->a, stack);
        leave_walk_node(ctx, fname, n->b, &pf, n->b, stack);
        path_free(&pt);
        path_free(&pf);
        free(text);
        return;
    }

    if (n->kind == CTK_WHILE || n->kind == CTK_FOR || n->kind == CTK_DO || n->kind == CTK_SWITCH) {
        PathVec p2 = path_copy(path);
        PathStep st = {util_xstrdup(n->kind == CTK_SWITCH ? text : ""), true};
        VEC_PUSH(&p2, st);
        leave_walk_node(ctx, fname, n->a, &p2, branch, stack);
        path_free(&p2);
        free(text);
        return;
    }

    free(text);
    leave_walk_node(ctx, fname, n->a, path, branch, stack);
    leave_walk_node(ctx, fname, n->b, path, branch, stack);
    {
        PathVec cur = path_copy(path);
        for (size_t i = 0; i < n->items.n; i++) {
            const CtNode *it = n->items.v[i];
            leave_walk_node(ctx, fname, it, &cur, branch, stack);
            if (it->kind == CTK_IF && !it->b && node_returns(it->a)) {
                char *ft = fighter_text(ctx->funcs, fname, it->text ? it->text : "");
                PathStep st = {ft ? ft : util_xstrdup(""), false};
                VEC_PUSH(&cur, st);
            }
        }
        path_free(&cur);
    }
}

static bool leave_walk_fn(LeaveCtx *ctx, const char *fname, const PathVec *path, const StrList *stack)
{
    SmapVal fv;
    const CtNode *tree = NULL;
    StrList params;
    if (!smap_get(ctx->funcs, fname, &fv)) return false;
    if (code_timing_tree(fv.p, &tree) != CT_OK) {
        code_timing_err_clear();
        return false;
    }
    params = code_timing_params(fv.p);
    if (!params.n) {
        strlist_free(&params);
        return false;
    }
    strlist_free(&params);
    leave_walk_node(ctx, fname, tree, path, tree, stack);
    return true;
}

const char *gen_build_leave_kind(const StrMap *funcs, const char *name, int64_t hit_flag, bool *keeps_out)
{
    CalcSet *stepped, *written, *reach, *enders, *kinds;
    LeaveCtx ctx;
    PathVec empty_path = {0};
    StrList stack = {0};
    PyRe *hit_re;
    bool ok, keeps = true;
    const char *result = NULL;
    size_t it;
    CalcSym sym;

    if (keeps_out) *keeps_out = false;
    if (!smap_get(funcs, name, NULL)) return NULL;

    stepped = calc_set_new();
    written = calc_set_new();
    reach = routine_run_reach_of(funcs, name);
    it = 0;
    while (calc_set_next(reach, &it, &sym)) {
        SmapVal fv;
        char *ft, *body;
        PyReFindall fa;
        if (!smap_get(funcs, sym, &fv)) continue;
        ft = csrc_func_text(fv.p);
        body = fighter_text(funcs, sym, ft);
        free(ft);
        if (!body) continue;
        fa = pyre_findall(re_stepped(), body, 0, PYRE_END);
        for (size_t i = 0; i < fa.n; i++) {
            const char *s = fa.v[i * 2][0] ? fa.v[i * 2] : fa.v[i * 2 + 1];
            calc_set_add(stepped, norm_ref(s));
        }
        pyre_findall_free(&fa);
        fa = pyre_findall(re_written(), body, 0, PYRE_END);
        for (size_t i = 0; i < fa.n; i++) {
            const char *s = fa.v[i * 2][0] ? fa.v[i * 2] : fa.v[i * 2 + 1];
            calc_set_add(written, norm_ref(s));
        }
        pyre_findall_free(&fa);
        free(body);
    }
    calc_set_free(reach);

    enders = calc_set_new();
    {
        RrHooks *hooks = routine_run_hooks();
        const char *k;
        SmapVal v;
        it = 0;
        while (smap_next(&hooks->calls, &it, &k, &v)) {
            const RrCall *c = v.p;
            if (c && c->fn == rr_c_end) calc_set_add(enders, calc_sym(k));
        }
    }

    memset(&ctx, 0, sizeof ctx);
    ctx.funcs = funcs;
    ctx.enders = enders;
    smap_init(&ctx.leaving);
    strlist_push(&stack, name);
    ok = leave_walk_fn(&ctx, name, &empty_path, &stack);
    strlist_free(&stack);

    kinds = calc_set_new();
    hit_re = pyre_cached("\\bME\\s*->\\s*hit_flag\\b", 0);
    if (ok) {
        for (size_t i = 0; i < ctx.found.n; i++) {
            const LeaveFound *lf = &ctx.found.v[i];
            CalcSet *timing = calc_set_new();
            bool taken = true;
            for (size_t j = 0; j < lf->path.n; j++) {
                const char *text = lf->path.v[j].text;
                bool pol = lf->path.v[j].pol;
                if (!text[0]) {
                    calc_set_add(timing, calc_sym("other"));
                } else {
                    PyReMatch *hm = pyre_search(hit_re, text, 0, PYRE_END);
                    if (hm) {
                        int64_t v = 0, w = 0;
                        bool hv, hw;
                        pyre_match_free(hm);
                        hv = gen_build_hit_value(text, "ME", hit_flag, &v);
                        hw = gen_build_hit_value(text, "ME", 0, &w);
                        if (!hv) {
                            calc_set_add(timing, calc_sym("other"));
                        } else if ((v != 0) != pol) {
                            taken = false;
                            break;
                        } else if (!hw || (w != 0) != (v != 0)) {
                            calc_set_add(timing, calc_sym("hit"));
                        }
                    } else {
                        const char *k = cond_kind(text, "ME", stepped, written);
                        if (k) calc_set_add(timing, calc_sym(k));
                    }
                }
            }
            if (taken) {
                CalcSym kind;
                if (calc_set_len(timing) > 1) calc_set_discard(timing, calc_sym("hit"));
                if (lf->through_call || calc_set_len(timing) != 1) {
                    kind = calc_sym("other");
                } else {
                    size_t ti = 0;
                    calc_set_next(timing, &ti, &kind);
                }
                calc_set_add(kinds, kind);
                if (!strcmp(kind, "type")) {
                    char *nt = ct_node_text(lf->branch);
                    if (strstr(nt, "pl_char_set")) keeps = false;
                    free(nt);
                }
            }
            calc_set_free(timing);
        }
    }

    if (ok && calc_set_len(kinds) == 1) {
        size_t ki = 0;
        CalcSym k;
        calc_set_next(kinds, &ki, &k);
        if (!strcmp(k, "end")) result = "end";
        else if (!strcmp(k, "type")) result = "type";
        else if (!strcmp(k, "counter")) result = "counter";
        if (result && keeps_out) *keeps_out = keeps;
    }

    for (size_t i = 0; i < ctx.found.n; i++) path_free(&ctx.found.v[i].path);
    VEC_FREE(&ctx.found);
    smap_free(&ctx.leaving);
    calc_set_free(kinds);
    calc_set_free(enders);
    calc_set_free(stepped);
    calc_set_free(written);
    return result;
}

static bool stop_jumps(const FdRow *rows, size_t n_rows, int64_t hit_row)
{
    size_t start = hit_row > 0 ? (size_t)hit_row : 0;
    for (size_t i = start; i < n_rows; i++) {
        if ((rows[i].prm & 0x80) && (rows[i].prm & 0x4F)) return true;
    }
    return false;
}

int gen_build_stop_gain_rule(const StrMap *funcs, const RrRoutineRun *run, int32_t tick, int64_t hit_flag,
                             const FdRow *rows, size_t n_rows, int64_t hit_row)
{
    VEC(RrStepper) steps = {0};
    CalcSym name;
    CalcSet *seen;
    int res = -1;

    for (size_t i = 0; i < run->steppers.n; i++) {
        if (run->steppers.v[i].tick > tick) VEC_PUSH(&steps, run->steppers.v[i]);
    }
    if (!steps.n || steps.v[0].tick != tick + 1) {
        VEC_FREE(&steps);
        return -1;
    }
    name = steps.v[0].routine;
    seen = calc_set_new();
    for (;;) {
        bool keeps = false;
        const char *kind = gen_build_leave_kind(funcs, name, hit_flag, &keeps);
        if (kind && !strcmp(kind, "end")) {
            res = 1;
            break;
        }
        if (kind && !strcmp(kind, "counter")) {
            res = 0;
            break;
        }
        if (!kind || strcmp(kind, "type") != 0 || !keeps || stop_jumps(rows, n_rows, hit_row)) {
            res = -1;
            break;
        }
        calc_set_add(seen, name);
        name = NULL;
        for (size_t i = 0; i < steps.n; i++) {
            if (!calc_set_has(seen, steps.v[i].routine)) {
                name = steps.v[i].routine;
                break;
            }
        }
        if (!name) {
            res = -1;
            break;
        }
    }
    calc_set_free(seen);
    VEC_FREE(&steps);
    return res;
}

static bool raw_tick(const RrRoutineRun *run, int64_t counted, int32_t *out)
{
    for (size_t i = 0; i < run->ticks.n; i++) {
        int32_t t = run->ticks.v[i].tick;
        bool in_unc = false;
        int64_t before = 0;
        for (size_t j = 0; j < run->uncounted.n; j++) {
            if (run->uncounted.v[j] == t) {
                in_unc = true;
                break;
            }
            if (run->uncounted.v[j] < t) before++;
        }
        if (!in_unc && (int64_t)t - before == counted) {
            *out = t;
            return true;
        }
    }
    return false;
}

void gen_build_run_timed_advantage(const FdPlDatCharData *data, const RrRoutineRun *run, const FdTiming *timing,
                                   const HitData *hit, const FdI64Map *ref_damage, const FdShotHit *shot,
                                   const HitData *const *others, size_t n_others, bool steps, GenGuardedFn guarded,
                                   void *guarded_ctx, FdAdvantage *out)
{
    int32_t T = 0;
    const McSrc *src;
    bool has_blk_run = true, blk_run_owned = false, has_blk_timing = false;
    RrRoutineRun blk_run_val;
    const RrRoutineRun *blk_run = run;
    FdTiming blk_timing_val;
    const FdTiming *blk_timing = timing;
    int64_t gain;
    int hit_rule = 1, blk_rule = 1;

    frame_data_compute_advantage(timing, hit, ref_damage, 0, false, 0, others, n_others, shot, steps, out);
    if (!raw_tick(run, timing->hit_tick, &T)) return;
    src = load_char_src((int)data->char_id);
    if (!src) return;

    {
        bool any_after = false;
        for (size_t i = 0; i < run->hit_reads.n; i++) {
            if (run->hit_reads.v[i] > T) {
                any_after = true;
                break;
            }
        }
        if (any_after) {
            if (guarded && guarded(guarded_ctx, T, (int32_t)hit->hit_stop, &blk_run_val)) {
                blk_run = &blk_run_val;
                blk_run_owned = true;
                frame_data_timing_copy(&blk_timing_val, timing);
                blk_timing_val.total = (int64_t)blk_run->total - (int64_t)blk_run->uncounted.n;
                blk_timing = &blk_timing_val;
                has_blk_timing = true;
            } else {
                has_blk_run = false;
                blk_run = NULL;
            }
        }
    }

    gain = steps ? frame_data_hit_stop_gain(timing->rows.v, timing->rows.n, timing->hit_row, hit->hit_stop,
                                            timing->has_image, timing->image, timing->image_len, timing->image_ofs)
                 : 0;
    if (gain) {
        hit_rule = gen_build_stop_gain_rule(&src->funcs, run, T, GEN_BUILD_HIT_ON_HIT, timing->rows.v,
                                            timing->rows.n, timing->hit_row);
        if (has_blk_run) {
            blk_rule = gen_build_stop_gain_rule(&src->funcs, blk_run, T, ROUTINE_RUN_HIT_GUARDED, timing->rows.v,
                                                timing->rows.n, timing->hit_row);
        }
    }

    if (hit_rule == 0) {
        FdAdvantage a2;
        frame_data_compute_advantage(timing, hit, ref_damage, 0, false, 0, others, n_others, shot, false, &a2);
        snprintf(out->on_hit, sizeof out->on_hit, "%s", a2.on_hit);
    } else if (hit_rule == -1 && !out->has_reaction) {
        snprintf(out->on_hit, sizeof out->on_hit, "-");
    }

    if (!has_blk_run || blk_rule == -1) {
        snprintf(out->on_block, sizeof out->on_block, "-");
    } else if (has_blk_timing || blk_rule == 0) {
        FdAdvantage a2;
        frame_data_compute_advantage(blk_timing, hit, ref_damage, 0, false, 0, others, n_others, shot,
                                     (blk_rule == 1) && steps, &a2);
        snprintf(out->on_block, sizeof out->on_block, "%s", a2.on_block);
    }

    if (has_blk_timing) frame_data_timing_free(&blk_timing_val);
    if (blk_run_owned) routine_run_result_free(&blk_run_val);
}

/* ---- fill_timing ---- */

GenFillOpts gen_build_fill_opts_default(void)
{
    GenFillOpts o;
    memset(&o, 0, sizeof o);
    o.invuln = true;
    o.use_run = true;
    return o;
}

static void apply_run_timing_patch(const FdTiming *base, const RrTimingPatch *p, FdTiming *out)
{
    frame_data_timing_copy(out, base);
    out->has_startup = true;
    out->startup = p->startup;
    out->active = p->active;
    out->active_hits = p->active_hits;
    out->active_gaps = p->active_gaps;
    out->recovery = p->recovery;
    out->total = p->total;
    out->last_active_end = p->last_active_end;
    out->hit_tick = p->hit_tick;
    out->run_count = p->run_count;
    out->hold_before_active = false;
    out->hold_after_active = false;
    out->has_hold = false;
    if (!p->shot) out->projectile = false;
}

static FdShotHit to_fd_shot_hit(const ShotHit *s)
{
    FdShotHit f;
    f.owner_stop = s->owner_stop;
    f.has_lag = s->has_lag;
    f.lag = s->lag;
    f.has_rearm_hits = s->has_rearm_hits;
    f.rearm_hits = s->rearm_hits;
    f.has_rearm_period = s->has_rearm_period;
    f.rearm_period = s->rearm_period;
    f.rearm_pre_dec = s->rearm_pre_dec;
    return f;
}

typedef struct {
    const FdPlDatCharData *data;
    const GenState *states;
    size_t n_states;
    const PyJson *routines;
    GenRunOpts run_opts;
} GuardedCtx;

static bool guarded_cb(void *ctx, int32_t tick, int32_t stop, RrRoutineRun *out)
{
    GuardedCtx *g = ctx;
    GenRunOpts ro = g->run_opts;
    ro.has_guard = true;
    ro.guard_tick = tick;
    ro.guard_stop = stop;
    return gen_build_routine_run_of(g->data, g->states, g->n_states, g->routines, &ro, out);
}

static void fmt_active(const FdTiming *t, char buf[32])
{
    if (t->projectile || !frame_data_timing_is_attack(t)) {
        snprintf(buf, 32, "-");
    } else if (t->active_gaps > 0) {
        snprintf(buf, 32, "%lld(%lld)", (long long)t->active, (long long)t->active_hits);
    } else {
        snprintf(buf, 32, "%lld", (long long)t->active);
    }
}

static void set_row_props(GenRow *row, StrList *props)
{
    strlist_free(&row->props);
    row->props = *props;
    memset(props, 0, sizeof *props);
}

static void set_row_computed(GenRow *row)
{
    pyjson_free(row->computed);
    row->computed = gen_build_row_values(row);
}

bool gen_build_fill_timing(GenRow *row, const FdPlDatCharData *data, const GenState *states, size_t n_states,
                           GenOptionalInt atck_no, bool airborne, const FdI64Map *ref_damage,
                           const BounceRule *bounce_rules, size_t n_bounce_rules, const GenFillOpts *opts_in,
                           char **err)
{
    GenFillOpts opts = opts_in ? *opts_in : gen_build_fill_opts_default();
    GenState *st_copy = n_states ? util_xmalloc(n_states * sizeof *st_copy) : NULL;
    FdState *fd_states = n_states ? util_xmalloc(n_states * sizeof *fd_states) : NULL;
    PyJson *new_routines, *new_spawn;
    const HitData *hit;
    GenSpawnHint hint;
    FcCall *flash = NULL;
    FdTiming timing, adv_basis;
    bool has_adv_basis = false;
    RrRoutineRun run;
    bool has_run = false, has_from_run = false;
    int64_t extra_busy = 0;
    bool timer_cut = false;
    StrList props = {0};
    GenRunOpts run_opts;

    for (size_t i = 0; i < n_states; i++) {
        st_copy[i] = states[i];
        fd_states[i].group = states[i].group;
        fd_states[i].anim = states[i].anim;
        fd_states[i].eff = states[i].effect;
    }
    new_routines = (opts.routines && pyjson_type(opts.routines) == PYJSON_OBJECT) ? pyjson_copy(opts.routines)
                                                                                  : pyjson_new_object();
    new_spawn = (opts.spawn && pyjson_type(opts.spawn) == PYJSON_OBJECT) ? pyjson_copy(opts.spawn) : pyjson_new_object();

    VEC_FREE(&row->states);
    for (size_t i = 0; i < n_states; i++) VEC_PUSH(&row->states, st_copy[i]);
    free(st_copy);
    pyjson_free(row->routines);
    row->routines = new_routines;
    pyjson_free(row->spawn);
    row->spawn = new_spawn;

    {
        const PyJson *sa = pyjson_obj_get(row->spawn, "atck_no");
        if (sa && pyjson_type(sa) != PYJSON_NULL && !(pyjson_type(sa) == PYJSON_STRING && pyjson_get_str(sa)[0] == '\0')) {
            char *s = json_to_str(sa);
            int64_t av = 0;
            if (!util_py_int(s, 0, &av)) util_die("fill_timing: bad spawn.atck_no %s", s);
            free(s);
            atck_no.present = true;
            atck_no.value = av;
        }
    }
    row->atck_no = atck_no;
    free(row->air);
    row->air = NULL;
    free(row->down);
    row->down = NULL;
    hit = atck_no.present ? frame_data_hit(data, atck_no.value) : NULL;

    if (!gen_build_spawn_hint_for(data, row->states.v, row->states.n, row->routines, row->spawn, &hint, err)) {
        free(fd_states);
        return false;
    }
    if (opts.freeze) flash = gen_build_flash_call_of(data, row->states.v, row->states.n, row->routines);
    frame_data_compute_move_timing(data, fd_states, n_states, FRAME_DATA_HOLD_DUR, hit != NULL, &hint.hint, flash, &timing);
    gen_build_spawn_hint_free(&hint);

    if (timing.projectile) {
        const PyJson *sa = pyjson_obj_get(row->spawn, "atck_no");
        bool no_spawn_atck = !sa || pyjson_type(sa) == PYJSON_NULL ||
                             (pyjson_type(sa) == PYJSON_STRING && pyjson_get_str(sa)[0] == '\0');
        int64_t satck = 0;
        if (no_spawn_atck && gen_build_shot_atck_no_of(data, row->states.v, row->states.n, row->routines, &timing,
                                                       opts.level, &satck) &&
            frame_data_hit(data, satck) != NULL) {
            atck_no.present = true;
            atck_no.value = satck;
            row->atck_no = atck_no;
            hit = frame_data_hit(data, atck_no.value);
        }
    }

    run_opts = gen_build_run_opts_default();
    run_opts.level = opts.level;
    run_opts.airborne = airborne;
    run_opts.freeze = opts.freeze;
    run_opts.use_run = opts.use_run;
    run_opts.facing = opts.facing;
    run_opts.sp_type = opts.sp_type;
    run_opts.presses = opts.presses;
    run_opts.act_st = opts.act_st;
    run_opts.routine_2 = opts.routine_2;
    has_run = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &run_opts, &run);
    if (has_run) {
        row->run_busy.present = true;
        row->run_busy.value = routine_run_busy_from_run(&run, opts.freeze);
    } else {
        row->run_busy.present = false;
        row->run_busy.value = 0;
    }

    if (has_run) {
        RrTimingPatch patch;
        if (routine_run_timing_from_run(&run, data, frame_data_timing_is_attack(&timing), timing.projectile,
                                        timing.eff_start, &patch)) {
            FdTiming from_run;
            has_from_run = true;
            if (timing.projectile) {
                int64_t old_extra;
                gen_build_apply_loops(data, row->states.v, row->states.n, &timing, opts.loops, &adv_basis);
                old_extra = gen_build_busy_timer_extra(data, row->states.v, row->states.n, opts.busy_timer, true);
                if (old_extra && frame_data_timing_is_attack(&adv_basis)) {
                    int64_t cut = old_extra > -adv_basis.recovery ? old_extra : -adv_basis.recovery;
                    adv_basis.recovery += cut;
                    adv_basis.total += cut;
                }
                has_adv_basis = true;
            }
            apply_run_timing_patch(&timing, &patch, &from_run);
            frame_data_timing_free(&timing);
            timing = from_run;
            extra_busy = 0;
        }
    }
    if (!has_from_run) {
        FdTiming looped;
        gen_build_apply_loops(data, row->states.v, row->states.n, &timing, opts.loops, &looped);
        frame_data_timing_free(&timing);
        timing = looped;
        extra_busy = gen_build_busy_timer_extra(
            data, row->states.v, row->states.n, opts.busy_timer,
            timing.projectile || !frame_data_timing_is_attack(&timing) || hit == NULL);
    }

    if (extra_busy && frame_data_timing_is_attack(&timing)) {
        int64_t raw = (timing.has_raw_recovery && (timing.raw_recovery > 0 ? timing.raw_recovery : 0) == timing.recovery)
                          ? timing.raw_recovery
                          : timing.recovery;
        int64_t recovery = raw + extra_busy > 0 ? raw + extra_busy : 0;
        timer_cut = extra_busy < 0 && recovery == 0;
        timing.total += recovery - timing.recovery;
        timing.recovery = recovery;
    }

    if (hit) {
        GenOptionalInt version = opts.level.present ? opts.level : opts.rule_level;
        frame_data_derive_properties(data->char_id, atck_no.value, hit, bounce_rules, n_bounce_rules, version.present,
                                     version.value, &props);
    }
    if (timing.projectile) strlist_push(&props, "Projectile");
    if (n_states > 0 && opts.invuln) {
        FdSpanVec spans = {0};
        char *label;
        frame_data_invuln_spans(data, fd_states, n_states, FRAME_DATA_HOLD_DUR, &spans);
        label = frame_data_invuln_label(spans.v, spans.n);
        if (label[0]) strlist_push(&props, label);
        free(label);
        VEC_FREE(&spans);
    }
    if (opts.extra_props) {
        for (size_t i = 0; i < opts.extra_props->n; i++) {
            if (!strlist_has(&props, opts.extra_props->v[i])) strlist_push(&props, opts.extra_props->v[i]);
        }
    }

    if (!hit && !timing.projectile && (!frame_data_timing_is_attack(&timing) || !atck_no.present) && n_states > 0) {
        if (row->run_busy.present) {
            char buf[32];
            snprintf(buf, sizeof buf, "%lld", (long long)row->run_busy.value);
            row->non_attack = true;
            replace_str(&row->src, "C");
            replace_str(&row->rec, buf);
            set_row_props(row, &props);
            set_row_computed(row);
            goto cleanup;
        }
        {
            int64_t total = 0;
            bool hold = false;
            StrList played = {0};
            for (size_t i = 0; i < n_states; i++) {
                const FdFrames *fr;
                FdTiming seq;
                const PyJson *rn;
                if (row->states.v[i].effect) continue;
                fr = frame_data_frames(data, row->states.v[i].group, row->states.v[i].anim);
                if (!fr || fr->n == 0) continue;
                frame_data_compute_sequence_timing(fr->v, fr->n, data->frame_boxes.v, data->frame_boxes.n,
                                                   FRAME_DATA_HOLD_DUR, false, &seq);
                if (seq.has_hold) hold = true;
                rn = routines_get(row->routines, row->states.v[i].group, row->states.v[i].anim);
                if (rn) {
                    char *rk = pyjson_dumps(rn, -1, false, true);
                    if (strlist_has(&played, rk)) {
                        free(rk);
                        frame_data_timing_free(&seq);
                        continue;
                    }
                    strlist_push(&played, rk);
                    free(rk);
                }
                total += seq.total;
                frame_data_timing_free(&seq);
            }
            strlist_free(&played);
            if (total) total += extra_busy + opts.freeze;
            row->non_attack = total > 0;
            if (!row->non_attack) {
                replace_str(&row->src, "-");
                set_row_props(row, &props);
                set_row_computed(row);
                goto cleanup;
            }
            replace_str(&row->src, "C");
            if (!hold) {
                CtInitStep *step = gen_build_init_step_of(data, row->states.v, row->states.n, row->routines);
                if (step && step->steps && total > 1) total -= 1;
                code_timing_init_step_free(step);
            }
            if (hold) {
                replace_str(&row->rec, "-");
            } else {
                char buf[32];
                snprintf(buf, sizeof buf, "%lld", (long long)total);
                replace_str(&row->rec, buf);
            }
            set_row_props(row, &props);
            set_row_computed(row);
            goto cleanup;
        }
    }

    if (!frame_data_timing_is_attack(&timing) || !hit) {
        replace_str(&row->src, "-");
        set_row_props(row, &props);
        set_row_computed(row);
        goto cleanup;
    }

    {
        ShotHit shot_val;
        bool has_shot = gen_build_shot_hit_of(data, row->states.v, row->states.n, row->routines, &timing, &shot_val);
        FdShotHit fd_shot = has_shot ? to_fd_shot_hit(&shot_val) : (FdShotHit){0};
        FdAdvantage adv;
        bool has_adv;
        RrOptInt atck_opt = {atck_no.present, atck_no.value};

        has_adv = rearm_advantage(data, fd_states, n_states, &timing, atck_no.present, atck_no.value, ref_damage, opts.nml,
                                  &adv);
        if (!has_adv && has_from_run) {
            has_adv = rearm_run_advantage(data, &run, &timing, atck_opt, ref_damage, has_shot ? &shot_val : NULL, &adv);
        }
        if (!has_adv) {
            RearmHitRows others = has_from_run ? rearm_run_other_hits(data, &run, &timing, atck_opt) : (RearmHitRows){0};
            bool steps = !(opts.nml && rearm_normal_prm_clear(data->char_id, opts.nml->group, opts.nml->no,
                                                              opts.nml->lever, gen_build_src_root()));
            if (has_from_run && has_run && !has_adv_basis && !timing.projectile) {
                GuardedCtx gctx = {data, row->states.v, row->states.n, row->routines, run_opts};
                gen_build_run_timed_advantage(data, &run, &timing, hit, ref_damage, has_shot ? &fd_shot : NULL, others.v,
                                              others.n, steps, guarded_cb, &gctx, &adv);
            } else {
                frame_data_compute_advantage(has_adv_basis ? &adv_basis : &timing, hit, ref_damage, 0, false, 0, others.v,
                                             others.n, has_shot ? &fd_shot : NULL, steps, &adv);
            }
            VEC_FREE(&others);
        }

        {
            bool hold_start = timing.hold_before_active;
            bool hold_end = timing.hold_after_active || (timing.projectile && timing.has_hold);
            char buf[32];
            bool rec_dashed = false;

            if (hold_start) {
                replace_str(&row->st, "-");
                replace_str(&row->act, "-");
            } else {
                snprintf(buf, sizeof buf, "%lld", (long long)timing.startup);
                replace_str(&row->st, buf);
                fmt_active(&timing, buf);
                replace_str(&row->act, buf);
            }
            if (hold_start || hold_end) {
                replace_str(&row->rec, "-");
            } else {
                snprintf(buf, sizeof buf, "%lld", (long long)timing.recovery);
                replace_str(&row->rec, buf);
            }

            strlist_free(&row->adv_dash);
            if (!hold_start && !hold_end && timing.recovery == 0 && !timer_cut) {
                StrBuf note;
                replace_str(&row->rec, "-");
                rec_dashed = true;
                strlist_push(&row->adv_dash, "rec");
                sb_init(&note);
                sb_printf(&note, "%s: recovery continues in a later state, so it is not listed", row->name);
                strlist_push(&row->notes, note.s);
                sb_free(&note);
            }
            if (airborne) {
                replace_str(&row->hit, adv.has_reaction ? adv.reaction : "-");
                replace_str(&row->blk, "-");
                if (adv.has_reaction) {
                    strlist_push(&row->adv_dash, "blk");
                } else {
                    strlist_push(&row->adv_dash, "hit");
                    strlist_push(&row->adv_dash, "blk");
                }
            } else if (hold_start || hold_end || rec_dashed || !strcmp(row->rec, "-")) {
                replace_str(&row->hit, adv.has_reaction ? adv.reaction : "-");
                replace_str(&row->blk, "-");
            } else {
                replace_str(&row->hit, adv.on_hit);
                replace_str(&row->blk, adv.on_block);
            }

            replace_str(&row->src, "C");
            if (hold_start || hold_end) {
                StrBuf note;
                sb_init(&note);
                sb_printf(&note, "%s: start-up or recovery depends on a held button or a code timer", row->name);
                strlist_push(&row->notes, note.s);
                sb_free(&note);
            }

            {
                const char *drop = !strcmp(row->hit, "KD") ? "Soft KD" : !strcmp(row->hit, "HKD") ? "Hard KD" : NULL;
                StrList filtered = {0};
                for (size_t i = 0; i < props.n; i++) {
                    if (!drop || strcmp(props.v[i], drop) != 0) strlist_push(&filtered, props.v[i]);
                }
                strlist_free(&props);
                set_row_props(row, &filtered);
            }
            set_row_computed(row);
            {
                const char *air_o = gen_build_stance_outcome_for(
                    adv.air_reaction[0] ? adv.air_reaction : "-", &row->props, false);
                const char *down_o = gen_build_stance_outcome_for(
                    adv.down_reaction[0] ? adv.down_reaction : "-", &row->props, true);
                if (air_o) replace_str(&row->air, air_o);
                if (down_o) replace_str(&row->down, down_o);
            }

            if (strlist_has(&row->props, "Low")) replace_str(&row->guard, "crouch");
            else if (strlist_has(&row->props, "Overhead")) replace_str(&row->guard, "stand");
            else if (strlist_has(&row->props, "Unblockable")) replace_str(&row->guard, "none");
            else replace_str(&row->guard, "auto");

            if (timing.chain_note && timing.chain_note[0]) {
                StrBuf note;
                sb_init(&note);
                sb_printf(&note, "%s: states %s", row->name, timing.chain_note);
                strlist_push(&row->notes, note.s);
                sb_free(&note);
            }
            if (timing.flash_cite && timing.flash_cite[0] && flash) {
                StrBuf note;
                sb_init(&note);
                sb_printf(&note, "%s: the call that starts the super freeze (s_pl%02x.c:%lld, %s) is not counted",
                          row->name, (unsigned)(data->char_id & 0xFF), (long long)flash->line, flash->func);
                strlist_push(&row->notes, note.s);
                sb_free(&note);
            }
        }
    }

cleanup:
    strlist_free(&props);
    if (has_adv_basis) frame_data_timing_free(&adv_basis);
    if (has_run) routine_run_result_free(&run);
    frame_data_timing_free(&timing);
    flash_call_free(flash);
    free(fd_states);
    return true;
}
