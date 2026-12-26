/* code_timing_interp: the path runner of tools/move_editor/code_timing.py (CT2): `_State`, `_Frame`, `_Out`, `_Interp` and
 * its 30 methods, `SOURCE_ROOT`, `_DEF_HEAD_RE`, `_MACRO_RE`, `_RepoIndex` and `_repo_touches` (ct 689-1431, 1468-1554).
 *
 * States are shared as the Python shares its `_State` objects: a list holds pointers, the same state can sit in several
 * lists, and a method that changes a state in place (`bump`, `assign`, `known`, the flag resets after an `if`) changes it
 * for every list that holds it. Each state counts the lists that hold it (refs) and is freed when the last one lets go
 * (Part 5). Every state is also registered with its interpreter, and ct_interp_free frees whatever is left, so a refusal
 * that leaves lists half built needs only to free the arrays.
 *
 * An env is an array sorted by the key's interned pointer: Python's frozenset of the items compares without order, and
 * no output reads the dict's order (a deletion loop only removes keys). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing_priv.h"
#include "csrc.h"
#include "gen_stamp.h"
#include "input_log.h"
#include "repo_values.h"

/* ---- regexes ---- */

static PyRe *ct_set_stmt_re(void) /* reaches, ct 754 */
{
    return pyre_cached("\\bpl_char_set2?\\s*\\(([^;]*)\\)\\s*;", 0);
}
static PyRe *ct_decl_re(void) /* run, ct 850 */
{
    return pyre_cached("\\s*(?:static|const)\\b", 0);
}
static PyRe *ct_cmp_re(void) /* refine, ct 1065 */
{
    return pyre_cached("^(.+?)\\s*(==|!=)\\s*(.+)$", 0);
}
#define CT_LV "(?:[A-Za-z_]\\w*\\s*->\\s*[A-Za-z_]\\w*|[A-Za-z_]\\w*)"
static PyRe *ct_incdec_whole_re(void) /* incdec, ct 1105 */
{
    return pyre_cached("^\\s*(\\+\\+|--)?\\s*(" CT_LV ")\\s*(\\+\\+|--)?\\s*$", 0);
}
static PyRe *ct_incdec_pre_re(void) /* ct 1113 */
{
    return pyre_cached("(\\+\\+|--)\\s*(" CT_LV ")", 0);
}
static PyRe *ct_incdec_post_re(void) /* ct 1118 */
{
    return pyre_cached("(" CT_LV ")\\s*(\\+\\+|--)", 0);
}
static PyRe *ct_cond_op_re(void) /* leaf_calls, ct 1248 */
{
    return pyre_cached("&&|\\|\\||\\?", 0);
}
/* assign (ct 1143) searches `([A-Za-z_]\w*\s*->\s*[A-Za-z_]\w*|[A-Za-z_]\w*)\s*$`, the text of _ALIAS_NAME_RE: ct_alias_name_re. */

PyRe *ct_def_head_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^(?:static\\s+|extern\\s+|const\\s+)*[A-Za-z_][\\w \\t\\*]*?[ \\t\\*](\\w+)\\s*\\(([^;{}()]*(?:\\([^;{}()]*\\)[^;{}()]*)*)\\)[ \\t]*\\n\\s*\\{",
                       PYRE_M);
    return re;
}
PyRe *ct_macro_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^[ \\t]*#[ \\t]*define[ \\t]+(\\w+)\\(([^)]*)\\)[ \\t]*(.*)$", PYRE_M);
    return re;
}

/* ---- small helpers ---- */

static CalcSym sym_obj(void)
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ);
    return s;
}

static bool is_blank(const char *s)
{
    for (; *s; s++)
        if (!util_py_isspace((unsigned char)*s)) return false;
    return true;
}

static const char *skip_ws(const char *s)
{
    while (*s && util_py_isspace((unsigned char)*s)) s++;
    return s;
}

static char *substr(const char *s, int64_t a, int64_t b)
{
    return util_xstrndup(s + a, (size_t)(b - a));
}

/* e.strip().lstrip("&") */
static char *entry_name(const char *e)
{
    char *t = util_py_strip(e);
    char *u = util_py_lstrip_chars(t, "&");
    free(t);
    return u;
}

static int64_t strlist_index(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return (int64_t)i;
    return -1;
}

/* [_strip_ptr_cast(a) for a in _split_top(inner)] if inner.strip() else [] */
static CtStatus call_args(const char *inner, StrList *out)
{
    StrList parts;
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    if (is_blank(inner)) return CT_OK;
    parts = ct_split_top(inner, ',');
    for (size_t i = 0; i < parts.n && st == CT_OK; i++) {
        char *a;
        st = ct_strip_ptr_cast(parts.v[i], &a);
        if (st == CT_OK) {
            VEC_PUSH(out, a);
        }
    }
    strlist_free(&parts);
    if (st != CT_OK) strlist_free(out);
    return st;
}

/* ---- the interpreter's struct ---- */

struct CtInterp {
    const StrMap *funcs;  /* name -> CFunc* */
    StrMap file_tables;   /* name -> const StrList* */
    const StrMap *consts; /* name -> SmapVal.i, or NULL for {} */
    bool has_target;
    int64_t tg, ta;
    bool zero;
    StrMap unknown_fields; /* a set */
    const CtNode *mark;
    bool mark_true, mark_false; /* marks: the set of `moved` values */
    int64_t steps;
    StrMap reach; /* _reach: name -> SmapVal.i 0/1 */
    struct CtKeySet *jumped;
    StrMap pending; /* label -> CtStates* */
    CalcArena *arena;
    StrMap texts; /* name -> malloc'ed CFunc.text, so a routine's text is joined once */
    VEC(CtState *) all; /* every live state, for ct_interp_free */
    const CtInterpHooks *hooks; /* a subclass's overrides, or NULL */
};

void ct_interp_set_hooks(CtInterp *it, const CtInterpHooks *hooks)
{
    it->hooks = hooks;
}

static const StrList empty_list = {0};

bool ct_interp_marks(const CtInterp *it, bool *has_true, bool *has_false)
{
    *has_true = it->mark_true;
    *has_false = it->mark_false;
    return it->mark_true || it->mark_false;
}

/* ---- _State ---- */

CtState *ct_state_new(CtInterp *it)
{
    CtState *s = util_xcalloc(1, sizeof *s);
    s->refs = 1;
    s->slot = it->all.n;
    VEC_PUSH(&it->all, s);
    return s;
}

static void st_destroy(CtInterp *it, CtState *s)
{
    CtState *last = it->all.v[it->all.n - 1];
    it->all.v[s->slot] = last;
    last->slot = s->slot;
    it->all.n--;
    VEC_FREE(&s->env);
    free(s);
}

void ct_state_free(CtInterp *it, CtState *s)
{
    if (--s->refs == 0) st_destroy(it, s);
}

static CtState *st_ref(CtState *s)
{
    s->refs++;
    return s;
}

CtState *ct_state_copy(CtInterp *it, const CtState *s)
{
    CtState *t = ct_state_new(it);
    size_t slot = t->slot;
    *t = *s;
    t->refs = 1;
    t->slot = slot;
    t->env.v = NULL;
    t->env.n = t->env.cap = 0;
    if (s->env.n) {
        t->env.v = util_xmalloc(s->env.n * sizeof *t->env.v);
        memcpy(t->env.v, s->env.v, s->env.n * sizeof *t->env.v);
        t->env.n = t->env.cap = s->env.n;
    }
    return t;
}

static ptrdiff_t env_find(const CtState *s, CalcSym k, bool *found)
{
    size_t lo = 0, hi = s->env.n;
    uintptr_t kk = (uintptr_t)k;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        uintptr_t mk = (uintptr_t)s->env.v[mid].key;
        if (mk == kk) {
            *found = true;
            return (ptrdiff_t)mid;
        }
        if (mk < kk) lo = mid + 1;
        else hi = mid;
    }
    *found = false;
    return (ptrdiff_t)lo;
}

/* env[k] = v (known) or None */
static void env_set(CtState *s, CalcSym k, bool known, int64_t v)
{
    bool found;
    ptrdiff_t i = env_find(s, k, &found);
    CtEnvEnt e;
    e.key = k;
    e.known = known;
    e.val = known ? v : 0;
    if (found) {
        s->env.v[i] = e;
        return;
    }
    VEC_PUSH(&s->env, e); /* grows the array; then shift into place */
    memmove(&s->env.v[i + 1], &s->env.v[i], (s->env.n - 1 - (size_t)i) * sizeof e);
    s->env.v[i] = e;
}

static bool env_has(const CtState *s, CalcSym k)
{
    bool found;
    env_find(s, k, &found);
    return found;
}

bool ct_state_get(const CtState *s, CalcSym key, bool *known, int64_t *val)
{
    bool found;
    ptrdiff_t i = env_find(s, key, &found);
    if (!found) return false;
    *known = s->env.v[i].known;
    *val = s->env.v[i].val;
    return true;
}

void ct_state_set(CtState *s, CalcSym key, bool known, int64_t val)
{
    env_set(s, key, known, val);
}

/* for k in [k for k in env if k.startswith(prefix)]: del env[k] */
static void env_del_prefix(CtState *s, const char *prefix)
{
    size_t j = 0, n = strlen(prefix);
    for (size_t i = 0; i < s->env.n; i++)
        if (strncmp(s->env.v[i].key, prefix, n) != 0) s->env.v[j++] = s->env.v[i];
    s->env.n = j;
}

static bool stack_equal(const CtStack *a, const CtStack *b)
{
    if (a == b) return true;
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (a->names[i] != b->names[i]) return false;
    return true;
}

bool ct_state_key_equal(const CtState *a, const CtState *b)
{
    if (a->env.n != b->env.n) return false;
    for (size_t i = 0; i < a->env.n; i++) {
        const CtEnvEnt *x = &a->env.v[i], *y = &b->env.v[i];
        if (x->key != y->key || x->known != y->known || x->val != y->val) return false;
    }
    if (a->has_armed != b->has_armed) return false;
    if (a->has_armed) {
        const CtArmed *x = &a->armed, *y = &b->armed;
        if (x->certain != y->certain || x->line != y->line || x->func != y->func || x->ended != y->ended || x->cond != y->cond ||
            x->econd != y->econd)
            return false;
    }
    if (a->has_stepped != b->has_stepped) return false;
    if (a->has_stepped) {
        if (a->stepped.line != b->stepped.line || a->stepped.func != b->stepped.func || !stack_equal(a->stepped.stack, b->stepped.stack))
            return false;
    }
    return a->moved == b->moved && a->replaced == b->replaced && a->ended == b->ended && a->cond == b->cond && a->econd == b->econd &&
           a->past == b->past && a->taint == b->taint;
}

static uint32_t mix(uint32_t h, uint64_t v)
{
    for (int i = 0; i < 8; i++) {
        h ^= (uint32_t)(v & 0xff);
        h *= 16777619u;
        v >>= 8;
    }
    return h;
}

uint32_t ct_state_key_hash(const CtState *s)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < s->env.n; i++) {
        h = mix(h, (uintptr_t)s->env.v[i].key);
        h = mix(h, s->env.v[i].known);
        h = mix(h, (uint64_t)s->env.v[i].val);
    }
    h = mix(h, s->has_armed);
    if (s->has_armed) {
        h = mix(h, s->armed.certain | (s->armed.ended << 1) | (s->armed.cond << 2) | (s->armed.econd << 3));
        h = mix(h, (uint64_t)s->armed.line);
        h = mix(h, (uintptr_t)s->armed.func);
    }
    h = mix(h, s->has_stepped);
    if (s->has_stepped) {
        h = mix(h, (uint64_t)s->stepped.line);
        h = mix(h, (uintptr_t)s->stepped.func);
        for (size_t i = 0; i < s->stepped.stack->n; i++) h = mix(h, (uintptr_t)s->stepped.stack->names[i]);
    }
    h = mix(h, (uint64_t)(s->moved | (s->replaced << 1) | (s->ended << 2) | (s->cond << 3) | (s->econd << 4) | (s->past << 5)));
    h = mix(h, (uintptr_t)s->taint);
    return h;
}

/* ---- sets of keys (seen, jumped): a key is a snapshot, since the state may change after it is taken ---- */

typedef struct KsEnt {
    CalcSym label;
    CtState *snap;
    uint32_t hash;
} KsEnt;
struct CtKeySet {
    KsEnt *slots;
    size_t cap, n;
};
typedef struct CtKeySet CtKeySet;

static uint32_t ks_hash(CalcSym label, const CtState *s)
{
    return mix(ct_state_key_hash(s), (uintptr_t)label);
}

static bool ks_has(const CtKeySet *ks, CalcSym label, const CtState *s)
{
    uint32_t h;
    if (!ks->cap) return false;
    h = ks_hash(label, s);
    for (size_t i = h & (ks->cap - 1);; i = (i + 1) & (ks->cap - 1)) {
        const KsEnt *e = &ks->slots[i];
        if (!e->snap) return false;
        if (e->hash == h && e->label == label && ct_state_key_equal(e->snap, s)) return true;
    }
}

static void ks_insert(CtKeySet *ks, KsEnt e)
{
    size_t i = e.hash & (ks->cap - 1);
    while (ks->slots[i].snap) i = (i + 1) & (ks->cap - 1);
    ks->slots[i] = e;
}

static void ks_add(CtInterp *it, CtKeySet *ks, CalcSym label, const CtState *s)
{
    KsEnt e;
    if (ks_has(ks, label, s)) return;
    if ((ks->n + 1) * 2 > ks->cap) {
        KsEnt *old = ks->slots;
        size_t oldcap = ks->cap;
        ks->cap = ks->cap ? ks->cap * 2 : 16;
        ks->slots = util_xcalloc(ks->cap, sizeof *ks->slots);
        for (size_t i = 0; i < oldcap; i++)
            if (old[i].snap) ks_insert(ks, old[i]);
        free(old);
    }
    e.label = label;
    e.snap = ct_state_copy(it, s);
    e.hash = ks_hash(label, s);
    ks_insert(ks, e);
    ks->n++;
}

static void ks_free(CtInterp *it, CtKeySet *ks)
{
    for (size_t i = 0; i < ks->cap; i++)
        if (ks->slots[i].snap) ct_state_free(it, ks->slots[i].snap);
    free(ks->slots);
    memset(ks, 0, sizeof *ks);
}

/* ---- state lists ---- */

static void sl_push(CtStates *l, CtState *s) /* the list takes a new reference */
{
    VEC_PUSH(l, st_ref(s));
}
static void sl_push_new(CtStates *l, CtState *s) /* the list takes the caller's reference */
{
    VEC_PUSH(l, s);
}
static void sl_extend(CtStates *dst, const CtStates *src)
{
    for (size_t i = 0; i < src->n; i++) sl_push(dst, src->v[i]);
}
static CtStates sl_dup(const CtStates *l)
{
    CtStates o = {0};
    sl_extend(&o, l);
    return o;
}
/* dst += src, src's references move over and src is emptied */
static void sl_move(CtStates *dst, CtStates *src)
{
    for (size_t i = 0; i < src->n; i++) VEC_PUSH(dst, src->v[i]);
    VEC_FREE(src);
}
CtStates ct_states_dup(const CtStates *l)
{
    return sl_dup(l);
}
void ct_states_free(CtInterp *it, CtStates *l)
{
    for (size_t i = 0; i < l->n; i++) ct_state_free(it, l->v[i]);
    VEC_FREE(l);
}
/* After a refusal: the array goes, the states stay with the registry until ct_interp_free. */
static void sl_drop(CtStates *l)
{
    VEC_FREE(l);
}
static void out_drop(CtOut *o)
{
    sl_drop(&o->fall);
    sl_drop(&o->brk);
    sl_drop(&o->ret);
    sl_drop(&o->cont);
}

static bool out_any(const CtOut *o)
{
    return o->fall.n || o->brk.n || o->ret.n || o->cont.n;
}

/* ---- _Interp.__init__ and the frame ---- */

CtInterp *ct_interp_new(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const CtAnim *target, bool zero,
                        const StrList *unknown_fields, const CtNode *mark)
{
    CtInterp *it = util_xcalloc(1, sizeof *it);
    it->funcs = funcs;
    smap_init(&it->file_tables);
    if (tables) {
        size_t i = 0;
        const char *k;
        SmapVal v;
        while (smap_next(tables, &i, &k, &v)) {
            const CTable *t = v.p;
            smap_set(&it->file_tables, k, smap_val_p((void *)(t->rows.n ? &t->rows.v[0] : &empty_list)));
        }
    }
    it->consts = consts;
    if (target) {
        it->has_target = true;
        it->tg = target->group;
        it->ta = target->anim;
    }
    it->zero = zero;
    smap_init(&it->unknown_fields);
    if (unknown_fields)
        for (size_t i = 0; i < unknown_fields->n; i++) smap_set(&it->unknown_fields, unknown_fields->v[i], smap_val_i(1));
    it->mark = mark;
    smap_init(&it->reach);
    it->jumped = util_xcalloc(1, sizeof *it->jumped);
    smap_init(&it->pending);
    it->arena = calc_arena_new();
    smap_init(&it->texts);
    return it;
}

int64_t ct_interp_steps(const CtInterp *it)
{
    return it->steps;
}

void ct_interp_free(CtInterp *it)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    if (!it) return;
    smap_free(&it->file_tables);
    smap_free(&it->unknown_fields);
    smap_free(&it->reach);
    while (smap_next(&it->pending, &i, &k, &v)) {
        CtStates *p = v.p;
        sl_drop(p);
        free(p);
    }
    smap_free(&it->pending);
    i = 0;
    while (smap_next(&it->texts, &i, &k, &v)) free(v.p);
    smap_free(&it->texts);
    ks_free(it, it->jumped);
    free(it->jumped);
    while (it->all.n) {
        CtState *s = it->all.v[it->all.n - 1];
        VEC_FREE(&s->env);
        free(s);
        it->all.n--;
    }
    VEC_FREE(&it->all);
    calc_arena_free(it->arena);
    free(it);
}

static const CFunc *func_of(const CtInterp *it, const char *name)
{
    return csrc_func_get(it->funcs, name);
}

static const char *func_text(CtInterp *it, const char *name, const CFunc *fn)
{
    SmapVal v;
    char *t;
    if (smap_get(&it->texts, name, &v)) return v.p;
    t = csrc_func_text(fn);
    smap_set(&it->texts, name, smap_val_p(t));
    return t;
}

static const CtStack *stack_push(CtInterp *it, const CtStack *base, CalcSym name)
{
    CtStack *s = calc_arena_alloc(it->arena, sizeof *s);
    CalcSym *names = calc_arena_alloc(it->arena, ((base ? base->n : 0) + 1) * sizeof *names);
    size_t n = 0;
    if (base)
        for (; n < base->n; n++) names[n] = base->names[n];
    names[n++] = name;
    s->n = n;
    s->names = names;
    return s;
}

static bool stack_has(const CtStack *s, CalcSym name)
{
    for (size_t i = 0; i < s->n; i++)
        if (s->names[i] == name) return true;
    return false;
}

static CalcSym bind_get(const CtFrame *fr, const char *name)
{
    SmapVal v;
    return smap_get(fr->bind, name, &v) ? (CalcSym)v.p : NULL;
}

/* fr.bind.get(name) == _OBJ */
static bool is_obj(const CtFrame *fr, const char *name)
{
    return bind_get(fr, name) == sym_obj();
}

static bool is_obj_cb(void *ctx, const char *name)
{
    return is_obj(ctx, name);
}

/* ---- reaches ---- */

typedef struct ReachStack {
    const struct ReachStack *up;
    const char *name;
} ReachStack;

static bool reach_stack_has(const ReachStack *s, const char *name)
{
    for (; s; s = s->up)
        if (!strcmp(s->name, name)) return true;
    return false;
}

static bool consts_get(void *ctx, const char *name, int64_t *out)
{
    const CtInterp *it = ctx;
    SmapVal v;
    if (!it->consts || !smap_get(it->consts, name, &v)) return false;
    *out = v.i;
    return true;
}

static bool ct_interp_reaches(CtInterp *it, const char *name, const ReachStack *stack)
{
    SmapVal v;
    const CFunc *fn;
    const char *text;
    bool found = false;
    PyReIter *iter;
    PyReMatch *m;
    if (it->hooks && it->hooks->reaches) return it->hooks->reaches(it->hooks->ctx, name);
    if (smap_get(&it->reach, name, &v)) return v.i != 0;
    fn = func_of(it, name);
    if (reach_stack_has(stack, name) || !fn) return false;
    text = func_text(it, name, fn);
    iter = pyre_finditer(ct_set_stmt_re(), text, 0, PYRE_END);
    while (!found && (m = pyre_iter_next(iter))) {
        char *g = pyre_m_group(m, 1);
        StrList raw = ct_split_top(g, ',');
        if (!it->has_target || raw.n < 3) {
            found = true;
        } else {
            char *a1 = util_py_strip(raw.v[1]), *a2 = util_py_strip(raw.v[2]);
            int64_t gv, av;
            bool gk = code_timing_evaluate(a1, consts_get, it, &gv);
            bool ak = code_timing_evaluate(a2, consts_get, it, &av);
            if ((!gk || gv == it->tg) && (!ak || av == it->ta)) found = true;
            free(a1);
            free(a2);
        }
        strlist_free(&raw);
        free(g);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    if (!found) {
        StrMap idents;
        PyReFindall fa = pyre_findall(ct_word_re(), text, 0, PYRE_END);
        StrList inter = {0};
        ReachStack up;
        size_t i = 0;
        const char *k;
        smap_init(&idents);
        for (size_t j = 0; j < fa.n; j++) smap_set(&idents, fa.v[j], smap_val_i(1));
        pyre_findall_free(&fa);
        /* idents & set(file_tables), taken before the update */
        while (smap_next(&it->file_tables, &i, &k, &v))
            if (smap_get(&idents, k, NULL)) strlist_push(&inter, k);
        for (size_t j = 0; j < inter.n; j++) {
            SmapVal tv;
            const StrList *entries;
            smap_get(&it->file_tables, inter.v[j], &tv);
            entries = tv.p;
            for (size_t e = 0; e < entries->n; e++) {
                char *nm = entry_name(entries->v[e]);
                smap_set(&idents, nm, smap_val_i(1));
                free(nm);
            }
        }
        strlist_free(&inter);
        up.up = stack;
        up.name = name;
        i = 0;
        while (!found && smap_next(&idents, &i, &k, &v))
            if (func_of(it, k) && strcmp(k, name) != 0 && ct_interp_reaches(it, k, &up)) found = true;
        smap_free(&idents);
    }
    if (!stack) smap_set(&it->reach, name, smap_val_i(found));
    return found;
}

/* ---- values ---- */

static CalcSym ct_interp_key_of(const char *text, const CtFrame *fr)
{
    PyReMatch *m = pyre_match(ct_lv_re(), text, 0, PYRE_END);
    CalcSym out = NULL;
    if (m) {
        char *obj = pyre_m_group(m, 1);
        if (is_obj(fr, obj)) {
            char *field = pyre_m_group(m, 2);
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s.%s", CT_OBJ, field);
            out = calc_sym(sb.s);
            sb_free(&sb);
            free(field);
        }
        free(obj);
        pyre_match_free(m);
        return out;
    }
    m = pyre_match(ct_id_re(), text, 0, PYRE_END);
    if (m) {
        char *g = pyre_m_group(m, 1);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%lld:%s", (long long)fr->depth, g);
        out = calc_sym(sb.s);
        sb_free(&sb);
        free(g);
        pyre_match_free(m);
    }
    return out;
}

static bool lookup_in_base(const CtInterp *it, const CtState *st, const CtFrame *fr, const char *name, int64_t *out)
{
    CalcSym key = ct_interp_key_of(name, fr);
    bool found;
    ptrdiff_t i;
    if (!key) return false;
    i = env_find(st, key, &found);
    if (found) {
        if (st->env.v[i].known) *out = st->env.v[i].val;
        return st->env.v[i].known;
    }
    if (!strstr(name, "->")) {
        char *s = util_py_strip(name);
        SmapVal v;
        bool ok = it->consts && smap_get(it->consts, s, &v);
        free(s);
        if (ok) *out = v.i;
        return ok;
    }
    if (it->zero && !strncmp(key, CT_OBJ ".", 2) && !smap_get(&it->unknown_fields, key + 2, NULL) && strncmp(key + 2, "cg_", 3) != 0) {
        *out = 0;
        return true;
    }
    return false;
}

static bool ct_interp_lookup_in(const CtInterp *it, const CtState *st, const CtFrame *fr, const char *name, int64_t *out)
{
    if (lookup_in_base(it, st, fr, name, out)) return true;
    return it->hooks && it->hooks->lookup_in && it->hooks->lookup_in(it->hooks->ctx, st, fr, name, out);
}

typedef struct LookCtx {
    const CtInterp *it;
    const CtState *st;
    const CtFrame *fr;
} LookCtx;

static bool look_cb(void *ctx, const char *name, int64_t *out)
{
    const LookCtx *c = ctx;
    return ct_interp_lookup_in(c->it, c->st, c->fr, name, out);
}

bool ct_interp_value_base(const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out)
{
    LookCtx c;
    c.it = it;
    c.st = st;
    c.fr = fr;
    return code_timing_evaluate(text, look_cb, &c, out);
}

static bool ct_interp_value(const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out)
{
    if (it->hooks && it->hooks->value) return it->hooks->value(it->hooks->ctx, it, text, st, fr, out);
    return ct_interp_value_base(it, text, st, fr, out);
}

bool ct_interp_value_of(const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out)
{
    return ct_interp_value(it, text, st, fr, out);
}

/* ---- running ---- */

static CtStatus ct_interp_tick(CtInterp *it, int64_t n)
{
    it->steps += n;
    if (it->steps > CT_MAX_STEPS) return ct_unsupported("too many steps");
    return CT_OK;
}

/* uniq, in place: the first state of each key stays, in order; a later one with the same key is let go. */
static CtStatus ct_interp_uniq(CtInterp *it, CtStates *l)
{
    size_t cap = 16, k = 0;
    uint32_t *tab;
    uint32_t *hashes;
    if (l->n < 2) return l->n > CT_MAX_STATES ? ct_unsupported("too many paths") : CT_OK;
    while (cap < l->n * 2) cap *= 2;
    tab = util_xcalloc(cap, sizeof *tab);
    hashes = util_xmalloc(l->n * sizeof *hashes);
    for (size_t i = 0; i < l->n; i++) {
        CtState *s = l->v[i];
        uint32_t h = ct_state_key_hash(s);
        size_t j = h & (cap - 1);
        bool dup = false;
        while (tab[j]) {
            size_t o = tab[j] - 1;
            if (hashes[o] == h && ct_state_key_equal(l->v[o], s)) {
                dup = true;
                break;
            }
            j = (j + 1) & (cap - 1);
        }
        if (dup) {
            ct_state_free(it, s);
            continue;
        }
        l->v[k] = s;
        hashes[k] = h;
        tab[j] = (uint32_t)(k + 1);
        k++;
    }
    l->n = k;
    free(tab);
    free(hashes);
    if (k > CT_MAX_STATES) return ct_unsupported("too many paths");
    return CT_OK;
}

CtStatus ct_interp_uniq_states(CtInterp *it, CtStates *l)
{
    return ct_interp_uniq(it, l);
}

static CtStatus ct_interp_run(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out);
static CtStatus ct_interp_effects(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, int64_t line, bool is_cond,
                                  CtStates *out, char **text_out);
static CtStatus ct_interp_split(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, CtStates *yes, CtStates *no);
static CtStatus ct_interp_call_func(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                                    CtStates *out);

static CtStates *pending_pop(CtInterp *it, const char *label)
{
    SmapVal v;
    if (!smap_get(&it->pending, label, &v)) return NULL;
    smap_del(&it->pending, label);
    return v.p;
}

static CtStatus ct_interp_run_seq(CtInterp *it, CtNode *const *items, size_t nitems, const CtStates *states, const CtFrame *fr, CtOut *out)
{
    CtStates fall = sl_dup(states), brk = {0}, ret = {0}, cont = {0}, again = {0};
    StrMap labels;
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    smap_init(&labels);
    for (size_t j = 0; j < nitems; j++)
        if (items[j]->kind == CTK_LABEL) smap_set(&labels, items[j]->text, smap_val_i((int64_t)j));
    for (size_t i = 0; i < nitems && st == CT_OK; i++) {
        const CtNode *node = items[i];
        StrList names = {0};
        size_t li = 0;
        const char *k;
        SmapVal v;
        if (node->kind == CTK_LABEL && smap_get(&it->pending, node->text, NULL)) {
            CtStates *p = pending_pop(it, node->text);
            sl_move(&fall, p);
            free(p);
        }
        if (fall.n) {
            CtOut o;
            st = ct_interp_run(it, node, &fall, fr, &o);
            if (st != CT_OK) break;
            ct_states_free(it, &fall);
            fall = o.fall;
            sl_move(&brk, &o.brk);
            sl_move(&ret, &o.ret);
            sl_move(&cont, &o.cont);
        }
        while (smap_next(&labels, &li, &k, &v))
            if (v.i <= (int64_t)i && smap_get(&it->pending, k, NULL)) strlist_push(&names, k);
        for (size_t q = 0; q < names.n && st == CT_OK; q++) {
            CtStates *p = pending_pop(it, names.v[q]);
            CtStates fresh = {0};
            CalcSym label = calc_sym(names.v[q]);
            int64_t at;
            if (!p) { /* self.pending.pop(name) on a label a run above already took */
                st = ct_internal("KeyError", names.v[q]);
                break;
            }
            for (size_t s = 0; s < p->n; s++)
                if (!ks_has(it->jumped, label, p->v[s])) sl_push(&fresh, p->v[s]);
            for (size_t s = 0; s < fresh.n; s++) ks_add(it, it->jumped, label, fresh.v[s]);
            ct_states_free(it, p);
            free(p);
            if (fresh.n) {
                CtOut o;
                smap_get(&labels, names.v[q], &v);
                at = v.i;
                st = ct_interp_run_seq(it, items + at + 1, nitems - (size_t)(at + 1), &fresh, fr, &o);
                if (st == CT_OK) {
                    sl_move(&again, &o.fall);
                    sl_move(&brk, &o.brk);
                    sl_move(&ret, &o.ret);
                    sl_move(&cont, &o.cont);
                }
            }
            ct_states_free(it, &fresh);
        }
        strlist_free(&names);
    }
    smap_free(&labels);
    if (st == CT_OK) {
        sl_move(&fall, &again);
        st = ct_interp_uniq(it, &fall);
        if (st == CT_OK) st = ct_interp_uniq(it, &brk);
        if (st == CT_OK) st = ct_interp_uniq(it, &ret);
        if (st == CT_OK) st = ct_interp_uniq(it, &cont);
    }
    if (st != CT_OK) {
        sl_drop(&fall);
        sl_drop(&brk);
        sl_drop(&ret);
        sl_drop(&cont);
        sl_drop(&again);
        return st;
    }
    out->fall = fall;
    out->brk = brk;
    out->ret = ret;
    out->cont = cont;
    return CT_OK;
}

/* with_flags: -1 leaves a flag as it is */
static CtState *ct_interp_with_flags(CtInterp *it, const CtState *s, int ended, int cond, int econd)
{
    CtState *t = ct_state_copy(it, s);
    if (ended >= 0) t->ended = ended;
    if (cond >= 0) t->cond = cond;
    if (econd >= 0) t->econd = econd;
    return t;
}

static CtStatus ct_interp_run_loop(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out);
static CtStatus ct_interp_run_switch(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out);

static CtStatus run_if(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out)
{
    CtStates sts, yes = {0}, no = {0};
    char *text, *arg = NULL;
    CtStatus st = ct_interp_effects(it, n->text, states, fr, n->line, true, &sts, &text);
    bool outer_ended = false, outer_cond = false, outer_econd = false, keep_cond;
    CtOut o1, o2;
    memset(&o1, 0, sizeof o1);
    memset(&o2, 0, sizeof o2);
    if (st != CT_OK) return st;
    if (n == it->mark) {
        for (size_t i = 0; i < sts.n; i++) {
            CtState *s = sts.v[i];
            if (s->taint) {
                st = ct_unsupported("%s", s->taint);
                goto fail;
            }
            if (s->moved) it->mark_true = true;
            else it->mark_false = true;
            s->past = true;
        }
    }
    for (size_t i = 0; i < sts.n; i++) {
        outer_ended |= sts.v[i]->ended;
        outer_cond |= sts.v[i]->cond;
        outer_econd |= sts.v[i]->econd;
    }
    st = ct_end_arg(text, &arg);
    if (st != CT_OK) goto fail;
    if (arg && is_obj(fr, arg)) {
        for (size_t i = 0; i < sts.n; i++) {
            const CtState *s = sts.v[i];
            sl_push_new(&yes, ct_interp_with_flags(it, s, 1, -1, s->cond || s->econd));
        }
        for (size_t i = 0; i < sts.n; i++) sl_push_new(&no, ct_state_copy(it, sts.v[i]));
    } else {
        st = ct_interp_split(it, text, &sts, fr, &yes, &no);
        if (st != CT_OK) goto fail;
    }
    if (yes.n) {
        if (!n->a) util_die("code_timing: an if without its statement");
        st = ct_interp_run(it, n->a, &yes, fr, &o1);
        if (st != CT_OK) goto fail;
    }
    if (n->b) {
        if (no.n) {
            st = ct_interp_run(it, n->b, &no, fr, &o2);
            if (st != CT_OK) goto fail;
        }
    } else {
        o2.fall = sl_dup(&no);
    }
    /* a branch whose paths all left the runner (a goto, or a table with no routine that reaches the target) leaves as well */
    keep_cond = (yes.n && !out_any(&o1)) || (n->b && no.n && !out_any(&o2));
    sl_move(&o1.fall, &o2.fall);
    sl_move(&o1.brk, &o2.brk);
    sl_move(&o1.ret, &o2.ret);
    sl_move(&o1.cont, &o2.cont);
    keep_cond |= o1.brk.n || o1.ret.n || o1.cont.n;
    {
        CtStates *groups[4] = {&o1.fall, &o1.brk, &o1.ret, &o1.cont};
        for (int g = 0; g < 4; g++)
            for (size_t i = 0; i < groups[g]->n; i++) {
                CtState *s = groups[g]->v[i];
                s->ended = outer_ended;
                if (!keep_cond) {
                    s->cond = outer_cond;
                    s->econd = outer_econd;
                }
            }
    }
    st = ct_interp_uniq(it, &o1.fall);
    if (st == CT_OK) st = ct_interp_uniq(it, &o1.brk);
    if (st == CT_OK) st = ct_interp_uniq(it, &o1.ret);
    if (st == CT_OK) st = ct_interp_uniq(it, &o1.cont);
    if (st != CT_OK) goto fail;
    *out = o1;
    ct_states_free(it, &sts);
    ct_states_free(it, &yes);
    ct_states_free(it, &no);
    free(text);
    free(arg);
    return CT_OK;
fail:
    out_drop(&o1);
    out_drop(&o2);
    sl_drop(&sts);
    sl_drop(&yes);
    sl_drop(&no);
    free(text);
    free(arg);
    return st;
}

static CtStatus ct_interp_run(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out)
{
    CtStatus st;
    if (it->hooks && it->hooks->run) it->hooks->run(it->hooks->ctx, it, n, states, fr);
    st = ct_interp_tick(it, (int64_t)states->n);
    memset(out, 0, sizeof *out);
    if (st != CT_OK) return st;
    switch (n->kind) {
    case CTK_BLOCK:
        return ct_interp_run_seq(it, n->items.v, n->items.n, states, fr, out);
    case CTK_EMPTY:
    case CTK_CASE:
    case CTK_DEFAULT:
    case CTK_LABEL:
        out->fall = sl_dup(states);
        return CT_OK;
    case CTK_GOTO: {
        SmapVal v;
        CtStates *p;
        if (smap_get(&it->pending, n->text, &v)) {
            p = v.p;
        } else {
            p = util_xcalloc(1, sizeof *p);
            smap_set(&it->pending, n->text, smap_val_p(p));
        }
        sl_extend(p, states);
        return CT_OK;
    }
    case CTK_EXPR: {
        PyReMatch *m = pyre_match(ct_decl_re(), n->text, 0, PYRE_END);
        if (m) {
            pyre_match_free(m);
            st = ct_refuse_alias(n->text, is_obj_cb, (void *)fr, false);
            if (st != CT_OK) return st;
            out->fall = sl_dup(states);
            return CT_OK;
        }
        return ct_interp_effects(it, n->text, states, fr, n->line, false, &out->fall, NULL);
    }
    case CTK_RETURN:
        if (!is_blank(n->text)) return ct_interp_effects(it, n->text, states, fr, n->line, false, &out->ret, NULL);
        out->ret = sl_dup(states);
        return CT_OK;
    case CTK_BREAK:
        out->brk = sl_dup(states);
        return CT_OK;
    case CTK_CONTINUE:
        out->cont = sl_dup(states);
        return CT_OK;
    case CTK_IF:
        return run_if(it, n, states, fr, out);
    case CTK_WHILE:
    case CTK_FOR:
    case CTK_DO:
        return ct_interp_run_loop(it, n, states, fr, out);
    case CTK_SWITCH:
        return ct_interp_run_switch(it, n, states, fr, out);
    }
    return ct_unsupported("%s", code_timing_kind_name(n->kind));
}

static CtStatus ct_interp_loop_passes(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out);

static CtStatus ct_interp_run_loop(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out)
{
    bool outer_cond = false, outer_econd = false;
    CtStatus st;
    for (size_t i = 0; i < states->n; i++) {
        outer_cond |= states->v[i]->cond;
        outer_econd |= states->v[i]->econd;
    }
    st = ct_interp_loop_passes(it, n, states, fr, out);
    if (st != CT_OK) return st;
    if (!out->ret.n) {
        CtStates *groups[3] = {&out->fall, &out->brk, &out->ret};
        for (int g = 0; g < 3; g++)
            for (size_t i = 0; i < groups[g]->n; i++) {
                groups[g]->v[i]->cond = outer_cond;
                groups[g]->v[i]->econd = outer_econd;
            }
    }
    return CT_OK;
}

static CtStatus ct_interp_loop_passes(CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr, CtOut *out)
{
    char *text = util_xstrdup(n->text), *step = util_xstrdup("");
    CtStates entry = {0}, leave = {0}, ret = {0};
    CtKeySet seen;
    CtStatus st = CT_OK;
    memset(&seen, 0, sizeof seen);
    memset(out, 0, sizeof *out);
    if (n->kind == CTK_FOR) {
        StrList parts = ct_split_top(text, ';');
        if (parts.n != 3) {
            strlist_free(&parts);
            free(text);
            free(step);
            return ct_unsupported("for header");
        }
        st = ct_interp_effects(it, parts.v[0], states, fr, n->line, false, &entry, NULL);
        if (st == CT_OK) {
            free(text);
            free(step);
            text = util_xstrdup(is_blank(parts.v[1]) ? "1" : parts.v[1]);
            step = util_xstrdup(parts.v[2]);
        }
        strlist_free(&parts);
        if (st != CT_OK) {
            free(text);
            free(step);
            return st;
        }
    } else {
        entry = sl_dup(states);
    }
    for (int pass = 0; pass < CT_MAX_LOOP && st == CT_OK; pass++) {
        CtStates fresh = {0};
        for (size_t i = 0; i < entry.n; i++)
            if (!ks_has(&seen, NULL, entry.v[i])) sl_push(&fresh, entry.v[i]);
        if (!fresh.n) {
            ct_states_free(it, &entry);
            st = ct_interp_uniq(it, &leave);
            if (st == CT_OK) st = ct_interp_uniq(it, &ret);
            if (st != CT_OK) break;
            out->fall = leave;
            out->ret = ret;
            ks_free(it, &seen);
            free(text);
            free(step);
            return CT_OK;
        }
        for (size_t i = 0; i < fresh.n; i++) ks_add(it, &seen, NULL, fresh.v[i]);
        st = ct_interp_tick(it, (int64_t)fresh.n);
        if (st != CT_OK) {
            sl_drop(&fresh);
            break;
        }
        if (n->kind == CTK_DO) {
            CtOut o;
            CtStates f2, again, done;
            char *cond;
            st = ct_interp_run(it, n->a, &fresh, fr, &o);
            ct_states_free(it, &fresh);
            if (st != CT_OK) break;
            sl_move(&leave, &o.brk);
            sl_move(&ret, &o.ret);
            sl_move(&o.fall, &o.cont);
            st = ct_interp_effects(it, text, &o.fall, fr, n->line, true, &f2, &cond);
            ct_states_free(it, &o.fall);
            if (st != CT_OK) break;
            st = ct_interp_split(it, cond, &f2, fr, &again, &done);
            free(cond);
            ct_states_free(it, &f2);
            if (st != CT_OK) break;
            sl_move(&leave, &done);
            ct_states_free(it, &entry);
            entry = again;
        } else {
            CtStates f2, yes, no, f = {0};
            char *cond;
            StrList steps;
            st = ct_interp_effects(it, text, &fresh, fr, n->line, true, &f2, &cond);
            ct_states_free(it, &fresh);
            if (st != CT_OK) break;
            st = ct_interp_split(it, cond, &f2, fr, &yes, &no);
            free(cond);
            ct_states_free(it, &f2);
            if (st != CT_OK) break;
            sl_move(&leave, &no);
            if (yes.n) {
                CtOut o;
                st = ct_interp_run(it, n->a, &yes, fr, &o);
                ct_states_free(it, &yes);
                if (st != CT_OK) break;
                f = o.fall;
                sl_move(&f, &o.cont); /* a continue goes on with the step */
                sl_move(&leave, &o.brk);
                sl_move(&ret, &o.ret);
            } else {
                VEC_FREE(&yes);
            }
            steps = ct_split_top(step, ',');
            for (size_t i = 0; i < steps.n && st == CT_OK; i++) {
                CtStates nx;
                if (is_blank(steps.v[i])) continue;
                st = ct_interp_effects(it, steps.v[i], &f, fr, n->line, false, &nx, NULL);
                if (st == CT_OK) {
                    ct_states_free(it, &f);
                    f = nx;
                }
            }
            strlist_free(&steps);
            if (st != CT_OK) {
                sl_drop(&f);
                break;
            }
            ct_states_free(it, &entry);
            entry = f;
        }
        st = ct_interp_uniq(it, &leave);
    }
    if (st == CT_OK) st = ct_unsupported("a loop with more than %d passes", CT_MAX_LOOP);
    sl_drop(&entry);
    sl_drop(&leave);
    sl_drop(&ret);
    ks_free(it, &seen);
    free(text);
    free(step);
    return st;
}

typedef struct SwEntry {
    size_t i;
    bool known;
    int64_t val;
} SwEntry;

static CtStatus ct_interp_run_switch(CtInterp *it, const CtNode *n, const CtStates *states0, const CtFrame *fr, CtOut *out)
{
    CtStates states, fall = {0}, ret = {0}, cont = {0};
    char *text;
    CtNode *const *items;
    size_t nitems;
    VEC(size_t) labels = {0};
    bool has_default = false, outer_cond = false, outer_econd = false, vanished = false;
    CalcSym subject = NULL;
    CtStatus st;
    PyReMatch *m;
    memset(out, 0, sizeof *out);
    if (!n->a || n->a->kind != CTK_BLOCK) return ct_unsupported("switch body");
    st = ct_interp_effects(it, n->text, states0, fr, n->line, true, &states, &text);
    if (st != CT_OK) return st;
    items = n->a->items.v;
    nitems = n->a->items.n;
    for (size_t i = 0; i < nitems; i++)
        if (items[i]->kind == CTK_CASE || items[i]->kind == CTK_DEFAULT) {
            VEC_PUSH(&labels, i);
            if (items[i]->kind == CTK_DEFAULT) has_default = true;
        }
    m = pyre_match(ct_lv_re(), text, 0, PYRE_END);
    if (!m) m = pyre_match(ct_id_re(), text, 0, PYRE_END);
    if (m) {
        pyre_match_free(m);
        subject = ct_interp_key_of(text, fr);
    }
    for (size_t i = 0; i < states.n; i++) {
        outer_cond |= states.v[i]->cond;
        outer_econd |= states.v[i]->econd;
    }
    for (size_t si = 0; si < states.n && st == CT_OK; si++) {
        CtState *s = states.v[si];
        int64_t v = 0;
        bool vk = ct_interp_value(it, text, s, fr, &v);
        bool *ck = util_xcalloc(labels.n + 1, sizeof *ck);
        int64_t *cv = util_xcalloc(labels.n + 1, sizeof *cv);
        VEC(SwEntry) entries = {0};
        bool decided = true;
        for (size_t l = 0; l < labels.n; l++)
            if (items[labels.v[l]]->kind == CTK_CASE) ck[l] = ct_interp_value(it, items[labels.v[l]]->text, s, fr, &cv[l]);
        if (vk) {
            VEC(size_t) pick = {0}; /* label positions */
            bool any_unknown = false;
            for (size_t l = 0; l < labels.n; l++)
                if (items[labels.v[l]]->kind == CTK_CASE) {
                    if (ck[l] && cv[l] == v) VEC_PUSH(&pick, l);
                    if (!ck[l]) any_unknown = true;
                }
            if (!pick.n && any_unknown) {
                decided = false;
                for (size_t l = 0; l < labels.n; l++)
                    if (items[labels.v[l]]->kind == CTK_CASE && !ck[l]) VEC_PUSH(&pick, l);
                for (size_t l = 0; l < labels.n; l++)
                    if (items[labels.v[l]]->kind == CTK_DEFAULT) VEC_PUSH(&pick, l);
                for (size_t p = 0; p < pick.n; p++) {
                    SwEntry e;
                    e.i = labels.v[pick.v[p]];
                    e.known = items[e.i]->kind == CTK_CASE;
                    e.val = e.known ? v : 0;
                    VEC_PUSH(&entries, e);
                }
                if (!has_default) sl_push_new(&fall, ct_interp_with_flags(it, s, -1, 1, 1));
            } else {
                if (!pick.n && has_default)
                    for (size_t l = 0; l < labels.n; l++)
                        if (items[labels.v[l]]->kind == CTK_DEFAULT) VEC_PUSH(&pick, l);
                for (size_t p = 0; p < pick.n; p++) {
                    SwEntry e;
                    e.i = labels.v[pick.v[p]];
                    e.known = true;
                    e.val = v;
                    VEC_PUSH(&entries, e);
                }
                if (!pick.n) sl_push(&fall, s);
            }
            VEC_FREE(&pick);
        } else {
            decided = false;
            for (size_t l = 0; l < labels.n; l++) {
                SwEntry e;
                e.i = labels.v[l];
                e.known = items[e.i]->kind == CTK_CASE && ck[l]; /* consts.get(i): None for a default */
                e.val = e.known ? cv[l] : 0;
                VEC_PUSH(&entries, e);
            }
            if (!has_default) sl_push_new(&fall, ct_interp_with_flags(it, s, -1, 1, 1));
        }
        for (size_t e = 0; e < entries.n && st == CT_OK; e++) {
            CtState *s2 = ct_state_copy(it, s);
            CtStates one = {0};
            CtOut o;
            if (subject && entries.v[e].known) env_set(s2, subject, true, entries.v[e].val);
            if (!decided) s2->cond = s2->econd = true;
            sl_push_new(&one, s2);
            st = ct_interp_run_seq(it, items + entries.v[e].i + 1, nitems - entries.v[e].i - 1, &one, fr, &o);
            ct_states_free(it, &one);
            if (st == CT_OK) {
                vanished |= !out_any(&o); /* a case whose paths all left the runner leaves as well, as in run_if */
                sl_move(&fall, &o.fall);
                sl_move(&fall, &o.brk);
                sl_move(&ret, &o.ret);
                sl_move(&cont, &o.cont);
            }
        }
        VEC_FREE(&entries);
        free(ck);
        free(cv);
    }
    VEC_FREE(&labels);
    free(text);
    if (st == CT_OK) {
        bool any_ret = ret.n > 0 || cont.n > 0 || vanished;
        st = ct_interp_uniq(it, &fall);
        if (st == CT_OK) st = ct_interp_uniq(it, &cont);
        if (st == CT_OK) st = ct_interp_uniq(it, &ret);
        if (st == CT_OK && !any_ret) {
            for (size_t i = 0; i < fall.n; i++) {
                fall.v[i]->cond = outer_cond;
                fall.v[i]->econd = outer_econd;
            }
        }
    }
    if (st != CT_OK) {
        sl_drop(&states);
        sl_drop(&fall);
        sl_drop(&ret);
        sl_drop(&cont);
        return st;
    }
    ct_states_free(it, &states);
    out->fall = fall;
    out->ret = ret;
    out->cont = cont;
    return CT_OK;
}

CtStatus ct_interp_refine(CtInterp *it, const char *text, CtState *st, const CtFrame *fr, bool truth);

static CtStatus ct_interp_split(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, CtStates *yes, CtStates *no)
{
    CtStatus st = CT_OK;
    memset(yes, 0, sizeof *yes);
    memset(no, 0, sizeof *no);
    for (size_t i = 0; i < states->n && st == CT_OK; i++) {
        CtState *s = states->v[i];
        int64_t v = 0;
        bool known = ct_interp_value(it, text, s, fr, &v);
        if (!known || v) {
            if (!known) {
                CtState *t = ct_state_copy(it, s);
                sl_push_new(yes, t);
                st = ct_interp_refine(it, text, t, fr, true);
                if (st != CT_OK) break;
                t->cond = t->econd = true;
            } else {
                sl_push(yes, s);
            }
        }
        if (!known || !v) {
            if (!known) {
                CtState *f = ct_state_copy(it, s);
                sl_push_new(no, f);
                st = ct_interp_refine(it, text, f, fr, false);
                if (st != CT_OK) break;
                f->cond = f->econd = true;
            } else {
                sl_push(no, s);
            }
        }
    }
    if (st != CT_OK) {
        sl_drop(yes);
        sl_drop(no);
    }
    return st;
}

static void ct_interp_known(const CtFrame *fr, CtState *st, const char *name, int64_t val)
{
    PyReMatch *m = pyre_match(ct_lv_re(), name, 0, PYRE_END);
    if (!m) m = pyre_match(ct_id_re(), name, 0, PYRE_END);
    if (m) {
        CalcSym key;
        pyre_match_free(m);
        key = ct_interp_key_of(name, fr);
        if (key && !env_has(st, key)) env_set(st, key, true, val);
    }
}

CtStatus ct_interp_refine(CtInterp *it, const char *text, CtState *st, const CtFrame *fr, bool truth)
{
    char *t = util_py_strip(text);
    StrList parts;
    PyReMatch *m;
    CtStatus s = CT_OK;
    for (;;) {
        size_t n = strlen(t);
        int64_t k;
        char *u, *w;
        if (!(n && t[0] == '(' && t[n - 1] == ')')) break;
        s = ct_match_close(t, 0, &k);
        if (s != CT_OK) {
            free(t);
            return s;
        }
        if (k != (int64_t)n - 1) break;
        u = substr(t, 1, (int64_t)n - 1);
        w = util_py_strip(u);
        free(u);
        free(t);
        t = w;
    }
    if (t[0] == '!') {
        char *inner = util_py_strip(t + 1);
        if (truth) ct_interp_known(fr, st, inner, 0);
        free(inner);
        free(t);
        return CT_OK;
    }
    parts = ct_split_op(t, truth ? "&&" : "||");
    if (parts.n > 1) {
        for (size_t i = 0; i < parts.n && s == CT_OK; i++) s = ct_interp_refine(it, parts.v[i], st, fr, truth);
        strlist_free(&parts);
        free(t);
        return s;
    }
    strlist_free(&parts);
    parts = ct_split_op(t, truth ? "||" : "&&");
    if (parts.n > 1) {
        strlist_free(&parts);
        free(t);
        return CT_OK;
    }
    strlist_free(&parts);
    m = pyre_match(ct_cmp_re(), t, 0, PYRE_END);
    if (m) {
        char *g1 = pyre_m_group(m, 1);
        PyReMatch *m2 = pyre_match(ct_lv_re(), g1, 0, PYRE_END);
        if (!m2) m2 = pyre_match(ct_id_re(), g1, 0, PYRE_END);
        if (m2) {
            char *g2 = pyre_m_group(m, 2), *g3 = pyre_m_group(m, 3);
            int64_t c;
            pyre_match_free(m2);
            if (ct_interp_value(it, g3, st, fr, &c) && (strcmp(g2, "==") == 0) == truth) ct_interp_known(fr, st, g1, c);
            free(g2);
            free(g3);
            free(g1);
            pyre_match_free(m);
            free(t);
            return CT_OK;
        }
        free(g1);
        pyre_match_free(m);
    }
    if (!truth) ct_interp_known(fr, st, t, 0);
    free(t);
    return CT_OK;
}

/* ---- expressions ---- */

static char *ct_interp_incdec(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, bool is_cond);
static CtStatus ct_interp_assign(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr);
static CtStatus ct_interp_calls(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, int64_t line, CtStates *out);

static CtStatus ct_interp_effects(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, int64_t line, bool is_cond,
                                  CtStates *out, char **text_out)
{
    char *t;
    CtStates s1;
    CtStatus st;
    memset(out, 0, sizeof *out);
    if (text_out) *text_out = NULL;
    if (!is_cond) {
        StrList parts = ct_split_top(text, ',');
        if (parts.n > 1) {
            CtStates cur = sl_dup(states);
            st = CT_OK;
            for (size_t i = 0; i < parts.n && st == CT_OK; i++) {
                CtStates nx;
                st = ct_interp_effects(it, parts.v[i], &cur, fr, line, false, &nx, NULL);
                if (st == CT_OK) {
                    ct_states_free(it, &cur);
                    cur = nx;
                }
            }
            strlist_free(&parts);
            if (st != CT_OK) {
                sl_drop(&cur);
                return st;
            }
            *out = cur;
            if (text_out) *text_out = util_xstrdup(text);
            return CT_OK;
        }
        strlist_free(&parts);
    }
    t = ct_interp_incdec(it, text, states, fr, is_cond);
    st = ct_interp_calls(it, t, states, fr, line, &s1);
    if (st == CT_OK) {
        if (!is_cond) st = ct_interp_assign(it, t, &s1, fr);
        else st = ct_refuse_alias(t, is_obj_cb, (void *)fr, true);
        if (st != CT_OK) sl_drop(&s1);
    }
    if (st != CT_OK) {
        free(t);
        return st;
    }
    *out = s1;
    if (text_out) *text_out = t;
    else free(t);
    return CT_OK;
}

static void ct_interp_bump(const CtInterp *it, CtState *s, const CtFrame *fr, const char *name, CalcSym key, int64_t delta)
{
    int64_t v;
    if (!key) return;
    if (ct_interp_lookup_in(it, s, fr, name, &v)) env_set(s, key, true, util_add(v, delta));
    else env_set(s, key, false, 0);
}

/* The new text; the states change in place. */
static char *ct_interp_incdec(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, bool is_cond)
{
    PyReMatch *m = pyre_match(ct_incdec_whole_re(), text, 0, PYRE_END);
    char *out, *tmp;
    PyReIter *iter;
    if (m) {
        char *g1 = pyre_m_group(m, 1), *g3 = pyre_m_group(m, 3);
        if ((g1 || g3) && !is_cond) {
            const char *op = g1 ? g1 : g3;
            char *g2 = pyre_m_group(m, 2);
            CalcSym key = ct_interp_key_of(g2, fr);
            for (size_t i = 0; i < states->n; i++) ct_interp_bump(it, states->v[i], fr, g2, key, strcmp(op, "++") == 0 ? 1 : -1);
            free(g2);
            free(g1);
            free(g3);
            pyre_match_free(m);
            return util_xstrdup("0");
        }
        free(g1);
        free(g3);
        pyre_match_free(m);
    }
    out = util_xstrdup(text);
    iter = pyre_finditer(ct_incdec_pre_re(), out, 0, PYRE_END);
    while ((m = pyre_iter_next(iter))) {
        char *op = pyre_m_group(m, 1), *name = pyre_m_group(m, 2);
        CalcSym key = ct_interp_key_of(name, fr);
        for (size_t i = 0; i < states->n; i++) ct_interp_bump(it, states->v[i], fr, name, key, strcmp(op, "++") == 0 ? 1 : -1);
        free(op);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    tmp = pyre_sub(ct_incdec_pre_re(), "\\2", out, 0);
    free(out);
    out = tmp;
    iter = pyre_finditer(ct_incdec_post_re(), out, 0, PYRE_END);
    while ((m = pyre_iter_next(iter))) {
        char *name = pyre_m_group(m, 1);
        CalcSym key = ct_interp_key_of(name, fr);
        if (key)
            for (size_t i = 0; i < states->n; i++) env_set(states->v[i], key, false, 0);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    tmp = pyre_sub(ct_incdec_post_re(), "\\1", out, 0);
    free(out);
    return tmp;
}

/* apply_op: false for None */
static bool ct_interp_apply_op(const char *op, bool ak, int64_t a, bool bk, int64_t b, int64_t *out)
{
    if (!ak || !bk) return false;
    if (!strcmp(op, "+=")) *out = util_add(a, b);
    else if (!strcmp(op, "-=")) *out = util_sub(a, b);
    else if (!strcmp(op, "*=")) *out = util_mul(a, b);
    else if (!strcmp(op, "&=")) *out = a & b;
    else if (!strcmp(op, "|=")) *out = a | b;
    else if (!strcmp(op, "^=")) *out = a ^ b;
    else if (!strcmp(op, "<<=")) {
        if (b < 0) return false; /* ValueError: negative shift count */
        *out = util_shl(a, b);   /* past int64 the program stops, where Python makes a big int */
    } else if (!strcmp(op, ">>=")) {
        if (b < 0) return false;
        *out = util_shr(a, b > 63 ? 63 : b);
    } else {
        return false; /* KeyError: `/=` and `%=` are not in the table */
    }
    return true;
}

static CtStatus assign_base(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr)
{
    CtAssign parts = ct_split_assign(text);
    CtStatus st;
    if (parts.lvs.n < 1) {
        ct_assign_free(&parts);
        return CT_OK;
    }
    st = ct_refuse_alias(text, is_obj_cb, (void *)fr, false);
    if (st != CT_OK) {
        ct_assign_free(&parts);
        return st;
    }
    for (size_t si = 0; si < states->n; si++) {
        CtState *s = states->v[si];
        for (size_t k = 0; k < parts.lvs.n; k++) {
            const char *lv = parts.lvs.v[k].lv, *op = parts.lvs.v[k].op;
            PyReMatch *m = pyre_search(ct_alias_name_re(), lv, 0, PYRE_END);
            char *rs, *name;
            CalcSym key;
            bool bracket;
            if (!m) continue;
            rs = util_py_rstrip(lv);
            bracket = util_endswith(rs, "]");
            free(rs);
            if (bracket) {
                pyre_match_free(m);
                continue;
            }
            name = pyre_m_group(m, 1);
            pyre_match_free(m);
            key = ct_interp_key_of(name, fr);
            if (key) {
                int64_t v;
                if (*op) {
                    int64_t cur = 0, r = 0;
                    bool ck = ct_interp_lookup_in(it, s, fr, name, &cur);
                    bool rk = ct_interp_value(it, parts.rhs, s, fr, &r);
                    if (ct_interp_apply_op(op, ck, cur, rk, r, &v)) env_set(s, key, true, v);
                    else env_set(s, key, false, 0);
                } else {
                    if (ct_interp_value(it, parts.rhs, s, fr, &v)) env_set(s, key, true, v);
                    else env_set(s, key, false, 0);
                }
            }
            free(name);
        }
    }
    ct_assign_free(&parts);
    return CT_OK;
}

static CtStatus ct_interp_assign(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr)
{
    CtStatus st = assign_base(it, text, states, fr);
    if (st == CT_OK && it->hooks && it->hooks->assign) st = it->hooks->assign(it->hooks->ctx, it, text, states, fr);
    return st;
}

/* the branches a fork runs: a ternary's two (ct 1186), or the right side of `&&` / `||` (calls.branch, ct 1195) */
typedef struct CtBranch {
    bool ternary;
    const char *a; /* the then-part, or the right side */
    const char *b; /* the else-part */
    bool right_on;
    int64_t line;
} CtBranch;

static CtStatus ct_interp_calls_branch(CtInterp *it, const CtBranch *br, const CtStates *yes, const CtStates *no, const CtFrame *fr,
                                       CtStates *out)
{
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    if (br->ternary) {
        CtStates r;
        if (yes->n) {
            st = ct_interp_calls(it, br->a, yes, fr, br->line, &r);
            if (st != CT_OK) return st;
            sl_move(out, &r);
        }
        if (no->n) {
            st = ct_interp_calls(it, br->b, no, fr, br->line, &r);
            if (st != CT_OK) {
                sl_drop(out);
                return st;
            }
            sl_move(out, &r);
        }
        return CT_OK;
    } else {
        const CtStates *go = br->right_on ? yes : no, *skip = br->right_on ? no : yes;
        *out = sl_dup(skip);
        if (go->n) {
            CtStates r;
            st = ct_interp_calls(it, br->a, go, fr, br->line, &r);
            if (st != CT_OK) {
                sl_drop(out);
                return st;
            }
            sl_move(out, &r);
        }
        return CT_OK;
    }
}

static CtStatus ct_interp_fork(CtInterp *it, const char *cond, const CtStates *states, const CtFrame *fr, const CtBranch *br, CtStates *out)
{
    CtStates res = {0};
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    for (size_t i = 0; i < states->n && st == CT_OK; i++) {
        CtState *s = states->v[i];
        bool wc = s->cond, we = s->econd;
        CtStates one = {0}, yes, no, got;
        sl_push(&one, s);
        st = ct_interp_split(it, cond, &one, fr, &yes, &no);
        ct_states_free(it, &one);
        if (st != CT_OK) break;
        st = ct_interp_calls_branch(it, br, &yes, &no, fr, &got);
        ct_states_free(it, &yes);
        ct_states_free(it, &no);
        if (st != CT_OK) break;
        for (size_t j = 0; j < got.n; j++) {
            CtState *r = got.v[j];
            if (r->cond != wc || r->econd != we) {
                CtState *c = ct_state_copy(it, r);
                c->cond = wc;
                c->econd = we;
                sl_push_new(&res, c);
            } else {
                sl_push(&res, r);
            }
        }
        ct_states_free(it, &got);
    }
    if (st == CT_OK) st = ct_interp_uniq(it, &res);
    if (st != CT_OK) {
        sl_drop(&res);
        return st;
    }
    *out = res;
    return CT_OK;
}

static CtStatus ct_interp_acts(CtInterp *it, const char *text, const CtFrame *fr, bool *out)
{
    PyReIter *iter = pyre_finditer(ct_call_re(), text, 0, PYRE_END);
    PyReMatch *m;
    CtStatus st = CT_OK;
    *out = false;
    while (!*out && st == CT_OK && (m = pyre_iter_next(iter))) {
        char *name = pyre_m_group(m, 1);
        char bracket = text[pyre_m_start(m, 2)];
        int64_t end = pyre_m_end(m, 0), close;
        if (ct_is_keyword(name)) {
            /* skipped */
        } else if (bracket == '[') {
            st = ct_match_close(text, end - 1, &close);
            if (st == CT_OK) {
                const char *rest = skip_ws(text + close + 1);
                if (*rest == ')') rest = skip_ws(rest + 1);
                if (*rest == '(') *out = true;
            }
        } else if (ct_is_engine_call(name) || func_of(it, name)) {
            *out = true;
        } else {
            st = ct_match_close(text, end - 1, &close);
            if (st == CT_OK) {
                char *inner = substr(text, end, close);
                StrList args;
                st = call_args(inner, &args);
                free(inner);
                if (st == CT_OK) {
                    CtReach reach;
                    bool found = ct_repo_touches(name, &reach);
                    if (found && reach.neg) *out = true;
                    for (size_t i = 0; i < args.n && !*out; i++)
                        if (is_obj(fr, args.v[i])) *out = true;
                    strlist_free(&args);
                }
            }
        }
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    if (st != CT_OK) *out = false;
    return st;
}

static CtStatus ct_interp_leaf_calls(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, int64_t line, CtStates *out);

static CtStatus ct_interp_calls(CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr, int64_t line, CtStates *out)
{
    char *t;
    int64_t q;
    CtStatus st = ct_unparen(text, &t);
    static const char *const ops[2] = {"||", "&&"};
    memset(out, 0, sizeof *out);
    if (st != CT_OK) return st;
    q = ct_top_index(t, '?');
    if (q >= 0) {
        int64_t c = ct_colon_of(t, q);
        char *head, *then_, *else_;
        CtStates s1;
        bool acts;
        CtBranch br;
        if (c < 0) {
            free(t);
            return ct_unsupported("a conditional expression without its colon");
        }
        head = substr(t, 0, q);
        st = ct_interp_calls(it, head, states, fr, line, &s1);
        if (st != CT_OK) {
            free(head);
            free(t);
            return st;
        }
        st = ct_interp_acts(it, t + q + 1, fr, &acts);
        if (st != CT_OK || !acts) {
            free(head);
            free(t);
            if (st != CT_OK) {
                sl_drop(&s1);
                return st;
            }
            *out = s1;
            return CT_OK;
        }
        then_ = substr(t, q + 1, c);
        else_ = util_xstrdup(t + c + 1);
        br.ternary = true;
        br.a = then_;
        br.b = else_;
        br.right_on = false;
        br.line = line;
        st = ct_interp_fork(it, head, &s1, fr, &br, out);
        if (st == CT_OK) ct_states_free(it, &s1);
        else sl_drop(&s1);
        free(then_);
        free(else_);
        free(head);
        free(t);
        return st;
    }
    for (int o = 0; o < 2; o++) {
        StrList parts = ct_split_op(t, ops[o]);
        if (parts.n > 1) {
            CtStates cur;
            char *left;
            st = ct_interp_calls(it, parts.v[0], states, fr, line, &cur);
            if (st != CT_OK) {
                strlist_free(&parts);
                free(t);
                return st;
            }
            left = util_xstrdup(parts.v[0]);
            for (size_t k = 1; k < parts.n && st == CT_OK; k++) {
                bool acts;
                StrBuf sb;
                st = ct_interp_acts(it, parts.v[k], fr, &acts);
                if (st != CT_OK) break;
                if (acts) {
                    CtBranch br;
                    CtStates nx;
                    br.ternary = false;
                    br.a = parts.v[k];
                    br.b = NULL;
                    br.right_on = o == 1;
                    br.line = line;
                    st = ct_interp_fork(it, left, &cur, fr, &br, &nx);
                    if (st != CT_OK) break;
                    ct_states_free(it, &cur);
                    cur = nx;
                }
                sb_init(&sb);
                sb_printf(&sb, "(%s) %s (%s)", left, ops[o], parts.v[k]);
                free(left);
                left = sb_take(&sb);
            }
            free(left);
            strlist_free(&parts);
            free(t);
            if (st != CT_OK) {
                sl_drop(&cur);
                return st;
            }
            *out = cur;
            return CT_OK;
        }
        strlist_free(&parts);
    }
    st = ct_interp_leaf_calls(it, t, states, fr, line, out);
    free(t);
    return st;
}

static CtStatus ct_interp_opaque(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                                 CtStates *out);
static CtStatus ct_interp_engine_call(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                                      int64_t line, CtStates *out);
static CtStatus ct_interp_call_table(CtInterp *it, const StrList *entries, const char *idx, const StrList *args, const CtStates *states,
                                     const CtFrame *fr, CtStates *out);

static CtStatus ct_interp_leaf_calls(CtInterp *it, const char *text, const CtStates *states0, const CtFrame *fr, int64_t line, CtStates *out)
{
    PyReIter *iter = pyre_finditer(ct_call_re(), text, 0, PYRE_END);
    PyReMatch *m;
    CtStates states = sl_dup(states0);
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    while (st == CT_OK && (m = pyre_iter_next(iter))) {
        char *name = pyre_m_group(m, 1);
        char bracket = text[pyre_m_start(m, 2)];
        int64_t start = pyre_m_start(m, 0), end = pyre_m_end(m, 0), close;
        bool conditional;
        CtStates fresh = {0};
        StrList args = {0};
        PyReMatch *cm;
        if (ct_is_keyword(name)) {
            free(name);
            pyre_match_free(m);
            continue;
        }
        cm = pyre_search(ct_cond_op_re(), text, 0, (size_t)start);
        conditional = cm != NULL;
        pyre_match_free(cm);
        if (bracket == '(') {
            st = ct_match_close(text, end - 1, &close);
            if (st == CT_OK) {
                char *inner = substr(text, end, close);
                st = call_args(inner, &args);
                free(inner);
            }
            if (st == CT_OK) {
                if (ct_is_engine_call(name)) {
                    st = ct_interp_engine_call(it, name, &args, &states, fr, line, &fresh);
                } else if (func_of(it, name)) {
                    st = ct_interp_call_func(it, name, &args, &states, fr, &fresh);
                } else {
                    st = ct_interp_opaque(it, name, &args, &states, fr, &fresh);
                    if (st == CT_OK) {
                        ct_states_free(it, &states);
                        states = fresh;
                    }
                    strlist_free(&args);
                    free(name);
                    pyre_match_free(m);
                    continue;
                }
            }
        } else {
            st = ct_match_close(text, end - 1, &close);
            if (st == CT_OK) {
                char *idx = substr(text, end, close);
                const char *rest = skip_ws(text + close + 1);
                int64_t k;
                if (*rest == ')') rest = skip_ws(rest + 1);
                if (*rest != '(') {
                    free(idx);
                    free(name);
                    pyre_match_free(m);
                    continue;
                }
                st = ct_match_close(rest, 0, &k);
                if (st == CT_OK) {
                    char *args_text = substr(rest, 1, k);
                    st = call_args(args_text, &args);
                    free(args_text);
                }
                if (st == CT_OK) {
                    SmapVal tv;
                    const StrList *tbl = NULL;
                    if (smap_get(fr->tables, name, &tv)) tbl = tv.p;
                    else if (smap_get(&it->file_tables, name, &tv)) tbl = tv.p;
                    if (!tbl) {
                        bool bound = false;
                        for (size_t i = 0; i < args.n; i++)
                            if (bind_get(fr, args.v[i])) bound = true;
                        if (bound) st = ct_unsupported("a call through %s[], which is not a table of the file", name);
                        free(idx);
                        strlist_free(&args);
                        free(name);
                        pyre_match_free(m);
                        continue;
                    }
                    st = ct_interp_call_table(it, tbl, idx, &args, &states, fr, &fresh);
                }
                free(idx);
            }
        }
        strlist_free(&args);
        free(name);
        pyre_match_free(m);
        if (st != CT_OK) break;
        if (conditional) {
            sl_move(&states, &fresh);
            st = ct_interp_uniq(it, &states);
        } else {
            ct_states_free(it, &states);
            states = fresh;
        }
    }
    pyre_iter_free(iter);
    if (st != CT_OK) {
        sl_drop(&states);
        return st;
    }
    *out = states;
    return CT_OK;
}

CtStatus ct_interp_opaque_base(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                               CtStates *out)
{
    CtReach reach;
    bool found = ct_repo_touches(name, &reach);
    uint64_t objs = 0;
    const char *why;
    StrBuf sb;
    CalcSym taint;
    CtStates res = {0};
    CtStatus st;
    memset(out, 0, sizeof *out);
    if (found && reach.neg) return ct_unsupported("%s hides a return or a jump", name);
    for (size_t i = 0; i < args->n; i++) {
        char *a = util_py_strip(args->v[i]);
        if (is_obj(fr, a)) {
            if (i >= 64) util_die("code_timing: an argument past the 64th is given the fighter");
            objs |= (uint64_t)1 << i;
        }
        free(a);
    }
    if (!objs || (found && !(reach.bits & objs))) {
        *out = sl_dup(states);
        return CT_OK;
    }
    why = found ? "%s runs pl_char_move or pl_char_set on the fighter" : "%s is defined nowhere the reader can read and is given the fighter";
    sb_init(&sb);
    sb_printf(&sb, why, name);
    taint = calc_sym(sb.s);
    sb_free(&sb);
    for (size_t i = 0; i < states->n; i++) {
        CtState *s = states->v[i];
        bool matters;
        if (it->mark) matters = !s->past;
        else if (!it->has_target) matters = s->has_armed;
        else matters = s->has_armed && !s->has_stepped;
        if (matters && !s->taint) {
            CtState *c = ct_state_copy(it, s);
            c->taint = taint;
            sl_push_new(&res, c);
        } else {
            sl_push(&res, s);
        }
    }
    st = ct_interp_uniq(it, &res);
    if (st != CT_OK) {
        sl_drop(&res);
        return st;
    }
    *out = res;
    return CT_OK;
}

static CtStatus ct_interp_opaque(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr, CtStates *out)
{
    CtStates pre;
    CtStatus st;
    if (it->hooks && it->hooks->opaque_replace) return it->hooks->opaque_replace(it->hooks->ctx, it, name, args, states, fr, out);
    if (!it->hooks || !it->hooks->opaque) return ct_interp_opaque_base(it, name, args, states, fr, out);
    memset(out, 0, sizeof *out);
    st = it->hooks->opaque(it->hooks->ctx, it, name, args, states, fr, &pre);
    if (st != CT_OK) return st;
    st = ct_interp_opaque_base(it, name, args, &pre, fr, out);
    ct_states_free(it, &pre);
    return st;
}

static CtStatus engine_call_base(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                                 int64_t line, CtStates *out)
{
    char *a0;
    bool obj;
    memset(out, 0, sizeof *out);
    if (!args->n) {
        *out = sl_dup(states);
        return CT_OK;
    }
    a0 = util_py_strip(args->v[0]);
    obj = is_obj(fr, a0);
    free(a0);
    if (!obj) {
        *out = sl_dup(states);
        return CT_OK;
    }
    if (!strcmp(name, "pl_char_move") || !strcmp(name, "pl_char_move2")) {
        for (size_t i = 0; i < states->n; i++) {
            CtState *t = ct_state_copy(it, states->v[i]);
            t->moved = true;
            env_del_prefix(t, CT_OBJ ".cg_");
            if (t->has_armed && !t->has_stepped) {
                t->has_stepped = true;
                t->stepped.line = line;
                t->stepped.func = fr->name;
                t->stepped.stack = fr->stack;
            }
            sl_push_new(out, t);
        }
        return CT_OK;
    }
    for (size_t i = 0; i < states->n; i++) {
        const CtState *s = states->v[i];
        CtState *t = ct_state_copy(it, s);
        int64_t g = 0, a = 0;
        bool gk = false, ak = false, hit = true, certain = true;
        env_del_prefix(t, CT_OBJ ".cg_");
        if (args->n > 1) gk = ct_interp_value(it, args->v[1], s, fr, &g);
        if (args->n > 2) ak = ct_interp_value(it, args->v[2], s, fr, &a);
        if (it->has_target) {
            if ((gk && g != it->tg) || (ak && a != it->ta)) hit = false;
            else if (!gk || !ak) certain = false;
        }
        if (hit && !certain && t->has_armed) {
            /* a set whose number is computed, after the target was set: left alone */
        } else if (hit) {
            t->has_armed = true;
            t->armed.certain = certain;
            t->armed.line = line;
            t->armed.func = fr->name;
            t->armed.ended = t->ended;
            t->armed.cond = t->cond;
            t->armed.econd = t->econd;
            t->has_stepped = false;
            memset(&t->stepped, 0, sizeof t->stepped);
            t->replaced = false;
        } else if (t->has_armed && !t->has_stepped) {
            t->replaced = true;
        }
        sl_push_new(out, t);
    }
    return CT_OK;
}

static CtStatus ct_interp_engine_call(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                                      int64_t line, CtStates *out)
{
    CtStatus st = engine_call_base(it, name, args, states, fr, line, out);
    if (st == CT_OK && it->hooks && it->hooks->engine_call) {
        st = it->hooks->engine_call(it->hooks->ctx, it, name, args, states, fr, out);
        if (st != CT_OK) sl_drop(out);
    }
    return st;
}

static CtStatus ct_interp_call_func(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr, CtStates *out)
{
    CalcSym nsym = calc_sym(name);
    const CFunc *fn;
    const CtNode *tree;
    const StrMap *tables;
    StrList params;
    StrMap bind;
    CtFrame nf;
    int64_t depth = fr->depth + 1;
    char prefix[32];
    CtStates in = {0}, res;
    bool outer_cond = false, outer_econd = false;
    CtOut o;
    CtStatus st;
    memset(out, 0, sizeof *out);
    if (it->hooks && it->hooks->call_func) it->hooks->call_func(it->hooks->ctx, name, args);
    if (stack_has(fr->stack, nsym) || fr->depth + 1 > CT_MAX_DEPTH) return ct_unsupported("%s is recursive or too deep", name);
    fn = func_of(it, name);
    st = code_timing_tree(fn, &tree);
    if (st != CT_OK) return st;
    params = code_timing_params(fn);
    smap_init(&bind);
    for (size_t i = 0; i < params.n; i++) {
        char *a;
        CalcSym b;
        if (!params.v[i][0]) continue;
        a = util_py_strip(i < args->n ? args->v[i] : "");
        b = bind_get(fr, a);
        if (b) {
            smap_set(&bind, params.v[i], smap_val_p((void *)b));
        } else {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "?%lld%s", (long long)depth, params.v[i]);
            smap_set(&bind, params.v[i], smap_val_p((void *)calc_sym(sb.s)));
            sb_free(&sb);
        }
        free(a);
    }
    code_timing_local_tables(fn, &tables);
    nf.name = nsym;
    nf.fn = fn;
    nf.bind = &bind;
    nf.depth = depth;
    nf.stack = stack_push(it, fr->stack, nsym);
    nf.tables = tables;
    snprintf(prefix, sizeof prefix, "%lld:", (long long)depth);
    for (size_t si = 0; si < states->n; si++) {
        const CtState *s = states->v[si];
        CtState *t = ct_state_copy(it, s);
        env_del_prefix(t, prefix);
        outer_cond |= s->cond;
        outer_econd |= s->econd;
        for (size_t i = 0; i < params.n; i++) {
            char *a;
            if (!params.v[i][0] || i >= args->n) continue;
            a = util_py_strip(args->v[i]);
            if (!bind_get(fr, a)) {
                StrBuf sb;
                int64_t v;
                bool k = ct_interp_value(it, args->v[i], s, fr, &v);
                sb_init(&sb);
                sb_printf(&sb, "%lld:%s", (long long)depth, params.v[i]);
                env_set(t, calc_sym(sb.s), k, v);
                sb_free(&sb);
            }
            free(a);
        }
        sl_push_new(&in, t);
    }
    st = ct_interp_run_seq(it, tree->items.v, tree->items.n, &in, &nf, &o);
    ct_states_free(it, &in);
    smap_free(&bind);
    strlist_free(&params);
    if (st != CT_OK) return st;
    if (smap_len(&it->pending)) {
        out_drop(&o);
        return ct_unsupported("a goto to a label the routine does not have");
    }
    res = o.fall;
    sl_move(&res, &o.ret);
    ct_states_free(it, &o.brk);
    ct_states_free(it, &o.cont);
    /* a routine that can leave early comes back here on every path: its tests are no condition of what the caller does next */
    for (size_t i = 0; i < res.n; i++) {
        if (!outer_cond) res.v[i]->cond = false;
        if (!outer_econd) res.v[i]->econd = false;
        env_del_prefix(res.v[i], prefix);
    }
    st = ct_interp_uniq(it, &res);
    if (st != CT_OK) {
        sl_drop(&res);
        return st;
    }
    *out = res;
    return CT_OK;
}

typedef struct ByName {
    char *name;
    VEC(int64_t) idxs;
} ByName;

static CtStatus ct_interp_call_table(CtInterp *it, const StrList *entries, const char *idx, const StrList *args, const CtStates *states,
                                     const CtFrame *fr, CtStates *out)
{
    CtStates res = {0};
    CalcSym subject = NULL;
    CtStatus st = CT_OK;
    PyReMatch *m = pyre_match(ct_lv_re(), idx, 0, PYRE_END);
    memset(out, 0, sizeof *out);
    if (!m) m = pyre_match(ct_id_re(), idx, 0, PYRE_END);
    if (m) {
        pyre_match_free(m);
        subject = ct_interp_key_of(idx, fr);
    }
    for (size_t si = 0; si < states->n && st == CT_OK; si++) {
        CtState *s = states->v[si];
        int64_t v = 0;
        bool vk = ct_interp_value(it, idx, s, fr, &v);
        VEC(int64_t) picks = {0};
        VEC(ByName) by = {0};
        StrMap pos;
        if (vk) {
            if (!(0 <= v && v < (int64_t)entries->n)) {
                st = ct_unsupported("a table index out of its range");
                break;
            }
            VEC_PUSH(&picks, v);
        } else {
            for (size_t i = 0; i < entries->n; i++) {
                if (!s->has_armed) {
                    char *e = entry_name(entries->v[i]);
                    bool r = ct_interp_reaches(it, e, NULL);
                    free(e);
                    if (!r) continue;
                }
                VEC_PUSH(&picks, (int64_t)i);
            }
        }
        smap_init(&pos);
        for (size_t p = 0; p < picks.n; p++) {
            char *e = entry_name(entries->v[picks.v[p]]);
            SmapVal pv;
            if (!smap_get(&pos, e, &pv)) {
                ByName b;
                memset(&b, 0, sizeof b);
                b.name = util_xstrdup(e);
                pv.i = (int64_t)by.n;
                VEC_PUSH(&by, b);
                smap_set(&pos, e, pv);
            }
            VEC_PUSH(&by.v[pv.i].idxs, picks.v[p]);
            free(e);
        }
        smap_free(&pos);
        VEC_FREE(&picks);
        for (size_t b = 0; b < by.n && st == CT_OK; b++) {
            const ByName *bn = &by.v[b];
            size_t count;
            if (!func_of(it, bn->name)) {
                sl_push(&res, s);
                continue;
            }
            count = vk ? 1 : bn->idxs.n;
            for (size_t k = 0; k < count && st == CT_OK; k++) {
                CtState *t = ct_state_copy(it, s);
                CtStates one = {0}, got;
                if (!vk && subject) env_set(t, subject, true, bn->idxs.v[k]);
                sl_push_new(&one, t);
                st = ct_interp_call_func(it, bn->name, args, &one, fr, &got);
                ct_states_free(it, &one);
                if (st == CT_OK) sl_move(&res, &got);
            }
        }
        for (size_t b = 0; b < by.n; b++) {
            free(by.v[b].name);
            VEC_FREE(&by.v[b].idxs);
        }
        VEC_FREE(&by);
    }
    if (st == CT_OK) st = ct_interp_uniq(it, &res);
    if (st != CT_OK) {
        sl_drop(&res);
        return st;
    }
    *out = res;
    return CT_OK;
}

/* ---- entry ---- */

CtStatus ct_interp_run_entry(CtInterp *it, const char *name, CtState *state, CtStates *out)
{
    const CFunc *fn = func_of(it, name);
    const CtNode *tree;
    const StrMap *tables;
    StrList params;
    StrMap bind;
    CtFrame fr;
    CtStates in = {0}, res;
    CtOut o;
    CtStatus st;
    memset(out, 0, sizeof *out);
    if (!fn) util_die("code_timing: run_entry on %s, which is not in funcs", name);
    st = code_timing_tree(fn, &tree);
    if (st != CT_OK) return st;
    params = code_timing_params(fn);
    smap_init(&bind);
    if (params.n && params.v[0][0]) smap_set(&bind, params.v[0], smap_val_p((void *)sym_obj()));
    code_timing_local_tables(fn, &tables);
    fr.name = calc_sym(name);
    fr.fn = fn;
    fr.bind = &bind;
    fr.depth = 0;
    fr.stack = stack_push(it, NULL, fr.name);
    fr.tables = tables;
    if (state) sl_push(&in, state);
    else sl_push_new(&in, ct_state_new(it));
    st = ct_interp_run_seq(it, tree->items.v, tree->items.n, &in, &fr, &o);
    ct_states_free(it, &in);
    smap_free(&bind);
    strlist_free(&params);
    if (st != CT_OK) return st;
    if (smap_len(&it->pending)) {
        out_drop(&o);
        return ct_unsupported("a goto to a label the routine does not have");
    }
    res = o.fall;
    sl_move(&res, &o.ret);
    ct_states_free(it, &o.brk);
    ct_states_free(it, &o.cont);
    st = ct_interp_uniq(it, &res);
    if (st == CT_OK && !it->mark) {
        for (size_t i = 0; i < res.n; i++)
            if (res.v[i]->taint) {
                st = ct_unsupported("%s", res.v[i]->taint);
                break;
            }
    }
    if (st != CT_OK) {
        sl_drop(&res);
        return st;
    }
    *out = res;
    return CT_OK;
}

/* ---- what a routine the reader has no source for does with the fighter ---- */

const char *code_timing_source_root(void)
{
    return calc_root();
}

typedef struct CtRepoDef {
    StrList params;
    char *body;
    bool is_macro;
} CtRepoDef;
typedef struct CtRepoName {
    char *name;
    VEC(CtRepoDef) defs;
} CtRepoName;
typedef struct CtRepoEdge {
    size_t name, callee;
    int64_t k, pi;
} CtRepoEdge;
struct CtRepoIndex {
    StrMap index; /* name -> position in names */
    VEC(CtRepoName) names;
    bool solved;
    CtReach *memo; /* one per name */
    InputLog *reads; /* what ct_repo_index_new read (the files and listings of the scan), for a snapshot of the index */
};

static CtRepoName *repo_entry(CtRepoIndex *idx, const char *name)
{
    SmapVal v;
    if (!smap_get(&idx->index, name, &v)) {
        CtRepoName e;
        memset(&e, 0, sizeof e);
        e.name = util_xstrdup(name);
        v.i = (int64_t)idx->names.n;
        VEC_PUSH(&idx->names, e);
        smap_set(&idx->index, name, v);
    }
    return &idx->names.v[v.i];
}

static void repo_add(CtRepoIndex *idx, const char *name, StrList params, char *body, bool is_macro)
{
    CtRepoName *e = repo_entry(idx, name);
    CtRepoDef d;
    d.params = params;
    d.body = body;
    d.is_macro = is_macro;
    VEC_PUSH(&e->defs, d);
}

void ct_repo_index_macros(CtRepoIndex *idx, const char *text)
{
    char *joined = pyre_sub(pyre_cached("\\\\[ \\t]*\\n", 0), " ", text, 0);
    PyReIter *iter = pyre_finditer(ct_macro_re(), joined, 0, PYRE_END);
    PyReMatch *m;
    while ((m = pyre_iter_next(iter))) {
        char *name = pyre_m_group(m, 1), *g2 = pyre_m_group(m, 2), *body = pyre_m_group(m, 3);
        StrList params = {0};
        if (!is_blank(g2)) {
            StrList raw = util_py_split(g2, ",");
            for (size_t i = 0; i < raw.n; i++) {
                char *p = util_py_strip(raw.v[i]);
                VEC_PUSH(&params, p);
            }
            strlist_free(&raw);
        }
        repo_add(idx, name, params, body, true);
        free(name);
        free(g2);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    free(joined);
}

static void repo_read_c(CtRepoIndex *idx, const char *path)
{
    char *raw = util_read_text(path), *text;
    VEC(PyReMatch *) heads = {0};
    PyReIter *iter;
    PyReMatch *m;
    if (!raw) util_die("cannot read %s", path);
    text = csrc_strip_comments(raw);
    free(raw);
    iter = pyre_finditer(ct_def_head_re(), text, 0, PYRE_END);
    while ((m = pyre_iter_next(iter))) VEC_PUSH(&heads, m);
    pyre_iter_free(iter);
    for (size_t k = 0; k < heads.n; k++) {
        PyReMatch *h = heads.v[k];
        int64_t end = k + 1 < heads.n ? pyre_m_start(heads.v[k + 1], 0) : (int64_t)strlen(text);
        char *name = pyre_m_group(h, 1);
        if (!ct_is_keyword(name)) {
            char *g2 = pyre_m_group(h, 2);
            repo_add(idx, name, ct_param_names(g2), substr(text, pyre_m_end(h, 0), end), false);
            free(g2);
        }
        free(name);
    }
    for (size_t k = 0; k < heads.n; k++) pyre_match_free(heads.v[k]);
    VEC_FREE(&heads);
    ct_repo_index_macros(idx, text);
    free(text);
}

static void repo_read_h(CtRepoIndex *idx, const char *path)
{
    char *raw = util_read_text(path), *text;
    if (!raw) util_die("cannot read %s", path);
    text = csrc_strip_comments(raw);
    free(raw);
    ct_repo_index_macros(idx, text);
    free(text);
}

CtRepoIndex *ct_repo_index_new(const char *root)
{
    CtRepoIndex *idx = util_xcalloc(1, sizeof *idx);
    char *src = util_path_join(root, "src"), *dc = util_path_join(src, "dc"), *inc = util_path_join(root, "include");
    const char *dirs[2] = {src, dc};
    StrList hs;
    smap_init(&idx->index);
    InputLogSaved saved;
    idx->reads = input_log_private_begin(&saved); /* what the scan read stays in the index, out of the logs of the caller */
    for (int d = 0; d < 2; d++) {
        StrList files = util_list_dir(dirs[d], "*.c");
        for (size_t i = 0; i < files.n; i++) {
            char *p = util_path_join(dirs[d], files.v[i]);
            repo_read_c(idx, p);
            free(p);
        }
        strlist_free(&files);
    }
    hs = util_list_dir(inc, "*.h");
    for (size_t i = 0; i < hs.n; i++) {
        char *p = util_path_join(inc, hs.v[i]);
        repo_read_h(idx, p);
        free(p);
    }
    strlist_free(&hs);
    input_log_private_end(&saved);
    free(src);
    free(dc);
    free(inc);
    return idx;
}

static void reach_add(CtReach *r, int64_t i)
{
    if (i < 0) {
        r->neg = true;
        return;
    }
    if (i >= 64) util_die("code_timing: a parameter index past 63 in the repo index");
    r->bits |= (uint64_t)1 << i;
}

static bool reach_has(const CtReach *r, int64_t i)
{
    if (i < 0) return r->neg;
    if (i >= 64) util_die("code_timing: a parameter index past 63 in the repo index");
    return (r->bits >> i) & 1;
}

void ct_repo_index_solve(CtRepoIndex *idx)
{
    VEC(CtRepoEdge) edges = {0};
    PyRe *leave_re = pyre_cached("\\b(?:return|goto|break|continue)\\b", 0);
    PyRe *set_re = pyre_cached("\\bpl_char_(?:set|move)2?\\s*\\(\\s*([^,)]*)", 0);
    bool changed = true;
    idx->memo = util_xcalloc(idx->names.n + 1, sizeof *idx->memo);
    for (size_t ni = 0; ni < idx->names.n; ni++) {
        const CtRepoName *e = &idx->names.v[ni];
        CtReach *out = &idx->memo[ni];
        for (size_t di = 0; di < e->defs.n; di++) {
            const CtRepoDef *d = &e->defs.v[di];
            PyReIter *iter;
            PyReMatch *m;
            if (d->is_macro) {
                m = pyre_search(leave_re, d->body, 0, PYRE_END);
                if (m) {
                    out->neg = true;
                    pyre_match_free(m);
                }
            }
            iter = pyre_finditer(set_re, d->body, 0, PYRE_END);
            while ((m = pyre_iter_next(iter))) {
                char *g = pyre_m_group(m, 1), *first = util_py_strip(g);
                int64_t at = strlist_index(&d->params, first);
                if (at >= 0) {
                    reach_add(out, at);
                } else {
                    for (size_t i = 0; i < d->params.n; i++)
                        if (d->params.v[i][0]) reach_add(out, (int64_t)i);
                }
                free(g);
                free(first);
                pyre_match_free(m);
            }
            pyre_iter_free(iter);
            iter = pyre_finditer(ct_call_re(), d->body, 0, PYRE_END);
            while ((m = pyre_iter_next(iter))) {
                char *callee = pyre_m_group(m, 1);
                SmapVal cv;
                int64_t close;
                if (d->body[pyre_m_start(m, 2)] == '(' && !ct_is_keyword(callee) && !ct_is_engine_call(callee) &&
                    smap_get(&idx->index, callee, &cv)) {
                    if (ct_match_close(d->body, pyre_m_end(m, 0) - 1, &close) != CT_OK) {
                        code_timing_err_clear(); /* except Unsupported: continue */
                    } else {
                        char *inner = substr(d->body, pyre_m_end(m, 0), close);
                        StrList args = ct_split_top(inner, ',');
                        for (size_t k = 0; k < args.n; k++) {
                            char *a = util_py_strip(args.v[k]);
                            int64_t pi = strlist_index(&d->params, a);
                            if (pi >= 0) {
                                CtRepoEdge ed;
                                ed.name = ni;
                                ed.callee = (size_t)cv.i;
                                ed.k = (int64_t)k;
                                ed.pi = pi;
                                VEC_PUSH(&edges, ed);
                            }
                            free(a);
                        }
                        strlist_free(&args);
                        free(inner);
                    }
                }
                free(callee);
                pyre_match_free(m);
            }
            pyre_iter_free(iter);
        }
    }
    while (changed) {
        changed = false;
        for (size_t i = 0; i < edges.n; i++) {
            const CtRepoEdge *ed = &edges.v[i];
            if (reach_has(&idx->memo[ed->callee], ed->k) && !reach_has(&idx->memo[ed->name], ed->pi)) {
                reach_add(&idx->memo[ed->name], ed->pi);
                changed = true;
            }
        }
    }
    VEC_FREE(&edges);
    idx->solved = true;
}

bool ct_repo_index_touches(CtRepoIndex *idx, const char *name, CtReach *out)
{
    SmapVal v;
    if (!idx->solved) ct_repo_index_solve(idx);
    memset(out, 0, sizeof *out);
    if (!smap_get(&idx->index, name, &v)) return false;
    *out = idx->memo[v.i];
    return true;
}

CtRepoIndex *ct_repo_index_empty(void)
{
    CtRepoIndex *idx = util_xcalloc(1, sizeof *idx);
    smap_init(&idx->index);
    return idx;
}

void ct_repo_index_add(CtRepoIndex *idx, const char *name, const StrList *params, const char *body, bool is_macro)
{
    StrList p = {0};
    if (idx->solved) util_die("code_timing: ct_repo_index_add after the index was solved");
    for (size_t i = 0; i < params->n; i++) strlist_push(&p, params->v[i]);
    repo_add(idx, name, p, util_xstrdup(body), is_macro);
}

void ct_repo_index_free(CtRepoIndex *idx)
{
    if (!idx) return;
    for (size_t i = 0; i < idx->names.n; i++) {
        CtRepoName *e = &idx->names.v[i];
        for (size_t d = 0; d < e->defs.n; d++) {
            strlist_free(&e->defs.v[d].params);
            free(e->defs.v[d].body);
        }
        VEC_FREE(&e->defs);
        free(e->name);
    }
    VEC_FREE(&idx->names);
    smap_free(&idx->index);
    free(idx->memo);
    input_log_free(idx->reads);
    free(idx);
}

static struct {
    char *root;
    CtRepoIndex *idx;
    unsigned long long gen;
    char *reads_text; /* the stamp text of idx->reads, made at the first ct_repo_index_reads_current */
} repo_cache;

CtRepoIndex *ct_repo_index_current(void)
{
    const char *root = code_timing_source_root();
    if (!repo_cache.idx || strcmp(repo_cache.root, root) != 0) {
        ct_repo_index_free(repo_cache.idx);
        free(repo_cache.root);
        free(repo_cache.reads_text);
        repo_cache.reads_text = NULL;
        repo_cache.root = util_xstrdup(root);
        repo_cache.idx = ct_repo_index_new(root);
        repo_cache.gen++;
    }
    return repo_cache.idx;
}

unsigned long long ct_repo_index_generation(void)
{
    return repo_cache.gen;
}

bool ct_repo_index_reads_current(void)
{
    if (!repo_cache.idx) return false;
    if (!repo_cache.reads_text) repo_cache.reads_text = gen_stamp_to_text(repo_cache.idx->reads);
    return repo_cache.reads_text && gen_stamp_text_current(repo_cache.reads_text);
}

bool ct_repo_touches(const char *name, CtReach *out)
{
    bool found = ct_repo_index_touches(ct_repo_index_current(), name, out);
    repo_values_note_reach(name, found, out); /* what a stamp keeps: the value, not the files the index scanned */
    return found;
}

bool ct_repo_index_defs(const CtRepoIndex *idx, const char *name, size_t *n)
{
    SmapVal v;
    if (!smap_get(&idx->index, name, &v)) return false;
    *n = idx->names.v[v.i].defs.n;
    return true;
}

const InputLog *ct_repo_index_reads(const CtRepoIndex *idx)
{
    return idx->reads;
}

const char *ct_repo_index_root(void)
{
    return repo_cache.root;
}

const char *ct_repo_index_def_body(const CtRepoIndex *idx, const char *name, size_t i)
{
    SmapVal v;
    if (!smap_get(&idx->index, name, &v) || i >= idx->names.v[v.i].defs.n) util_die("code_timing: no definition %zu of %s", i, name);
    return idx->names.v[v.i].defs.v[i].body;
}
