/* routine_run_value: the statuses, the integer helpers, the values and the work model of routine_run.py (`_wrap`, `_s32`,
 * `Unknown` and the other exceptions, `Work`, `Local`, `Scratch`, `OpaquePtr`, `VsSys`, `ScrWork`, `Fn`, `Tbl`, `GROUND`,
 * `Machine.truth`, the constants), with Part 1's equality, sameness and printer. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pyfloat.h"
#include "pyjson.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "routine_run_bee.h"
#include "routine_run_grav.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_machine.h"

/* ---- statuses ---- */

RrErr routine_run_err;

static void err_set(const char *cls, const char *fmt, va_list ap)
{
    StrBuf sb;
    sb_init(&sb);
    sb_vprintf(&sb, fmt, ap);
    free(routine_run_err.why);
    routine_run_err.why = sb_take(&sb);
    routine_run_err.has_where = false;
    routine_run_err.where_func = NULL;
    routine_run_err.where_line = 0;
    routine_run_err.cls = cls;
}

RrStatus rr_unknown(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_set(NULL, fmt, ap);
    va_end(ap);
    return RS_UNKNOWN;
}

RrStatus rr_internal(const char *cls, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_set(cls, fmt, ap);
    va_end(ap);
    return RS_INTERNAL;
}

void routine_run_err_clear(void)
{
    free(routine_run_err.why);
    memset(&routine_run_err, 0, sizeof routine_run_err);
}

void routine_run_result_free(RrRoutineRun *r)
{
    VEC_FREE(&r->states);
    VEC_FREE(&r->ticks);
    VEC_FREE(&r->box_ticks);
    VEC_FREE(&r->uncounted);
    VEC_FREE(&r->spawns);
    VEC_FREE(&r->trace);
    VEC_FREE(&r->resets);
    VEC_FREE(&r->reset_attrs);
    VEC_FREE(&r->shot_hits);
    VEC_FREE(&r->moved);
    VEC_FREE(&r->steppers);
    VEC_FREE(&r->hit_reads);
    VEC_FREE(&r->freeze_ticks);
    VEC_FREE(&r->countdowns);
    for (size_t i = 0; i < r->shot_tracks.n; i++) VEC_FREE(&r->shot_tracks.v[i].ticks);
    VEC_FREE(&r->shot_tracks);
    VEC_FREE(&r->fighter_pos);
    VEC_FREE(&r->contacts);
}

/* ---- constants ---- */

const char *const ROUTINE_RUN_BUTTON_PRESS[] = {"pl_now_lvbt", "pl_sw_now", "pl_stop_now", NULL};
const char *const ROUTINE_RUN_BUTTON_HELD[] = {"pl_new_lvbt", "pl_sw_new", NULL};
const char *const routine_run_engine_fields[] = {"hit_flag", "catch_flag", "wall_flag", "target_w", "hit_box_no", NULL};
const RrStartField routine_run_start_fields[] = {
    {"routine_0", 0}, {"routine_1", 0}, {"routine_2", 0}, {"routine_3", 0}, {"cpu_flag", 0}, {"team_type", 0},
    {"stop_move_flag", 0}, {"pl_no", 0}, {"hit_stop", 0}, {"hit_flag", 0}, {"chain_no", 0}, {"work_no", 0},
};
const size_t routine_run_n_start_fields = sizeof routine_run_start_fields / sizeof routine_run_start_fields[0];

static bool in_list(const char *const *list, const char *name)
{
    for (size_t i = 0; list[i]; i++)
        if (!strcmp(list[i], name)) return true;
    return false;
}

bool routine_run_is_button_press(const char *name) { return in_list(ROUTINE_RUN_BUTTON_PRESS, name); }
bool routine_run_is_button_held(const char *name) { return in_list(ROUTINE_RUN_BUTTON_HELD, name); }
bool routine_run_is_engine_field(const char *name) { return in_list(routine_run_engine_fields, name); }

bool routine_run_float_prefix(const char *name)
{
    return util_startswith(name, "pos.") || util_startswith(name, "spd.") || util_startswith(name, "acc.");
}

/* ---- integers ---- */

int64_t routine_run_wrap(int64_t v, int bits, bool is_signed)
{
    uint64_t mask, u;
    if (bits < 1 || bits > 63) util_die("routine_run_wrap: %d bits", bits);
    mask = ((uint64_t)1 << bits) - 1;
    u = (uint64_t)v & mask;
    if (is_signed && (u >> (bits - 1)) & 1) return (int64_t)u - ((int64_t)1 << bits);
    return (int64_t)u;
}

int64_t routine_run_s32(int64_t v) { return routine_run_wrap(v, 32, true); }

/* ---- value constructors ---- */

CalcVal routine_run_val_work(RrWork *w)
{
    CalcVal v = {0};
    v.kind = CV_WORK;
    v.u.work = w;
    return v;
}

CalcVal routine_run_val_local(RrLocal *l)
{
    CalcVal v = {0};
    v.kind = CV_LOCAL;
    v.u.local = l;
    return v;
}

CalcVal routine_run_val_scratch(RrScratch *s)
{
    CalcVal v = {0};
    v.kind = CV_SCRATCH;
    v.u.scratch = s;
    return v;
}

CalcVal routine_run_val_opaque(RrOpaque *o)
{
    CalcVal v = {0};
    v.kind = CV_OPAQUE;
    v.u.opaque = o;
    return v;
}

CalcVal routine_run_val_fn(CalcSym name)
{
    CalcVal v = {0};
    v.kind = CV_FN;
    v.u.fn = name;
    return v;
}

CalcVal routine_run_val_tbl(const RrTbl *t)
{
    CalcVal v = {0};
    v.kind = CV_TBL;
    v.u.tbl = t;
    return v;
}

CalcVal routine_run_val_ground(void)
{
    CalcVal v = {0};
    v.kind = CV_GROUND;
    return v;
}

/* ---- equality ---- */

static bool strlist_eq(const StrList *a, const StrList *b)
{
    if (a == b) return true;
    if (!a || !b || a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (strcmp(a->v[i], b->v[i]) != 0) return false;
    return true;
}

static bool citem_eq(const CItem *a, const CItem *b)
{
    if (a == b) return true;
    if (!a || !b) return false;
    if (a->text || b->text) return a->text && b->text && !strcmp(a->text, b->text);
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (!citem_eq(&a->items[i], &b->items[i])) return false;
    return true;
}

static bool tbl_eq(const RrTbl *a, const RrTbl *b)
{
    if (a == b) return true;
    if (a->kind != b->kind) return false;
    if (a->kind == 'f') return strlist_eq(a->fn_rows, b->fn_rows);
    if (a->kind == 'F') {
        if (a->fn_matrix == b->fn_matrix) return true;
        if (!a->fn_matrix || !b->fn_matrix || a->fn_matrix->n != b->fn_matrix->n) return false;
        for (size_t i = 0; i < a->fn_matrix->n; i++)
            if (!strlist_eq(&a->fn_matrix->v[i], &b->fn_matrix->v[i])) return false;
        return true;
    }
    if (a->kind == 'p') return a->int_rows == b->int_rows && a->offset == b->offset && a->bits == b->bits;
    if (a->kind == 'b') return a->byte_owner == b->byte_owner;
    return citem_eq(a->int_rows, b->int_rows);
}

static bool flocal_eq(const RrfLocalArr *a, const RrfLocalArr *b)
{
    size_t it = 0;
    int64_t k;
    CalcVal va, vb;
    if (a == b) return true;
    if (calc_intmap_len(a->items) != calc_intmap_len(b->items)) return false;
    while (calc_intmap_next(a->items, &it, &k, &va)) {
        if (!calc_intmap_get(b->items, k, &vb) || !routine_run_val_eq(va, vb)) return false;
    }
    return true;
}

bool routine_run_val_eq(CalcVal a, CalcVal b)
{
    if (routine_run_is_num(a) && routine_run_is_num(b)) return calc_num_eq(a, b);
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CV_NONE:
    case CV_GROUND:
        return true;
    case CV_WORK: return a.u.work == b.u.work;
    case CV_LOCAL: return a.u.local == b.u.local;
    case CV_SCRATCH: return a.u.scratch == b.u.scratch;
    case CV_OPAQUE: return a.u.opaque == b.u.opaque;
    case CV_VSSYS:
    case CV_SCRWORK:
        return a.u.vs == b.u.vs;
    case CV_EFWK: return a.u.efwk == b.u.efwk;
    case CV_FN: return a.u.fn == b.u.fn;
    case CV_TBL: return tbl_eq(a.u.tbl, b.u.tbl);
    case CV_FARR:
        if (a.u.fref == b.u.fref) return true;
        if (a.u.fref->tab != b.u.fref->tab || a.u.fref->off != b.u.fref->off || a.u.fref->ndims != b.u.fref->ndims) return false;
        for (int i = 0; i < a.u.fref->ndims; i++)
            if (a.u.fref->dims[i] != b.u.fref->dims[i]) return false;
        return true;
    case CV_FPTR:
        return a.u.fref == b.u.fref || (a.u.fref->tab == b.u.fref->tab && a.u.fref->off == b.u.fref->off &&
            a.u.fref->lower == b.u.fref->lower && a.u.fref->upper == b.u.fref->upper);
    case CV_FSTRUCT:
        return a.u.fref == b.u.fref || (a.u.fref->tab == b.u.fref->tab && a.u.fref->off == b.u.fref->off);
    case CV_FLOCAL: return flocal_eq(a.u.farr, b.u.farr);
    case CV_NAMES: return a.u.names == b.u.names || calc_set_equal(a.u.names, b.u.names);
    default: return false;
    }
}

bool routine_run_val_same(CalcVal a, CalcVal b)
{
    if (a.kind == b.kind && a.kind == CV_DBL && !memcmp(&a.u.d, &b.u.d, sizeof a.u.d)) return true;
    if (a.kind == b.kind && a.kind == CV_F32 && !memcmp(&a.u.f, &b.u.f, sizeof a.u.f)) return true;
    return routine_run_val_eq(a, b);
}

/* ---- the printer ---- */

static PyJson *citem_json(const CItem *it)
{
    PyJson *arr;
    if (it->text) return pyjson_new_cstr(it->text);
    arr = pyjson_new_array();
    for (size_t i = 0; i < it->n; i++) pyjson_arr_append(arr, citem_json(&it->items[i]));
    return arr;
}

static void put_tbl(StrBuf *sb, const RrTbl *t)
{
    PyJson *arr;
    char *s;
    if (t->kind == 'f') {
        arr = pyjson_new_array();
        for (size_t i = 0; t->fn_rows && i < t->fn_rows->n; i++) pyjson_arr_append(arr, pyjson_new_cstr(t->fn_rows->v[i]));
    } else if (t->kind == 'F') {
        arr = pyjson_new_array();
        for (size_t i = 0; t->fn_matrix && i < t->fn_matrix->n; i++) {
            PyJson *row = pyjson_new_array();
            const StrList *names = &t->fn_matrix->v[i];
            for (size_t j = 0; j < names->n; j++) pyjson_arr_append(row, pyjson_new_cstr(names->v[j]));
            pyjson_arr_append(arr, row);
        }
    } else {
        arr = t->int_rows ? citem_json(t->int_rows) : pyjson_new_array();
    }
    s = pyjson_dumps(arr, -1, false, true);
    if (t->kind == 'b') sb_puts(sb, "tbl:lunch-piece-bytes");
    else if (t->kind == 'p') sb_printf(sb, "tbl:ptr%d+%lld", t->bits, (long long)t->offset);
    else sb_puts(sb, t->kind == 'f' || t->kind == 'F' ? "tbl:fn" : "tbl:int");
    sb_puts(sb, s);
    free(s);
    pyjson_free(arr);
}

static int cmp_str(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

void routine_run_val_repr(CalcVal v, StrBuf *sb)
{
    switch (v.kind) {
    case CV_NONE: sb_puts(sb, "none"); break;
    case CV_INT: sb_printf(sb, "%lld", (long long)v.u.i); break;
    case CV_F32:
        sb_puts(sb, "f:");
        pyfloat_repr_sb(sb, (double)v.u.f);
        break;
    case CV_DBL:
        sb_puts(sb, "d:");
        pyfloat_repr_sb(sb, v.u.d);
        break;
    case CV_WORK: sb_printf(sb, "work:%s", v.u.work->name); break;
    case CV_LOCAL: sb_printf(sb, "local:%s", v.u.local->work->name); break;
    case CV_SCRATCH: sb_puts(sb, "scratch"); break;
    case CV_OPAQUE: sb_printf(sb, "opaque:%s", v.u.opaque->label); break;
    case CV_VSSYS: sb_puts(sb, "vs_sys"); break;
    case CV_SCRWORK: sb_puts(sb, "scr_work"); break;
    case CV_FN: sb_printf(sb, "fn:%s", v.u.fn); break;
    case CV_TBL: put_tbl(sb, v.u.tbl); break;
    case CV_GROUND: sb_puts(sb, "GROUND"); break;
    case CV_FARR:
        sb_printf(sb, "farr:%s+%lld[", v.u.fref->tab_name, (long long)v.u.fref->off);
        for (int i = 0; i < v.u.fref->ndims; i++) sb_printf(sb, i ? ",%ld" : "%ld", (long)v.u.fref->dims[i]);
        sb_putc(sb, ']');
        break;
    case CV_FPTR: sb_printf(sb, "fptr:%s+%lld", v.u.fref->tab_name, (long long)v.u.fref->off); break;
    case CV_FSTRUCT: sb_printf(sb, "fstruct:%s+%lld", v.u.fref->tab_name, (long long)v.u.fref->off); break;
    case CV_FLOCAL: {
        size_t it = 0;
        int64_t k;
        CalcVal x;
        bool first = true;
        sb_puts(sb, "farray{");
        while (calc_intmap_next(v.u.farr->items, &it, &k, &x)) {
            if (!first) sb_putc(sb, ',');
            first = false;
            sb_printf(sb, "%lld:", (long long)k);
            routine_run_val_repr(x, sb);
        }
        sb_putc(sb, '}');
        break;
    }
    case CV_NAMES: {
        size_t it = 0, n = 0;
        CalcSym k;
        const char **names = util_xmalloc((calc_set_len(v.u.names) + 1) * sizeof *names);
        while (calc_set_next(v.u.names, &it, &k)) names[n++] = k;
        qsort(names, n, sizeof *names, cmp_str);
        sb_puts(sb, "fnames[");
        for (size_t i = 0; i < n; i++) {
            if (i) sb_putc(sb, ',');
            sb_puts(sb, names[i]);
        }
        sb_putc(sb, ']');
        free(names);
        break;
    }
    case CV_EFWK: sb_printf(sb, "efwk:%s", v.u.efwk->w->name); break;
    default: util_die("routine_run_val_repr: kind %d", v.kind);
    }
}

/* ---- Machine.truth ---- */

RrStatus routine_run_truth(CalcVal v, const char *what, bool *out)
{
    bool has_what = what && *what;
    if (v.kind == CV_NONE) {
        const char *kind = has_what && routine_run_is_float_text(what) ? "a branch on a float"
                                                                       : "a branch on a value the run does not hold";
        return has_what ? rr_unknown("%s: %s", kind, what) : rr_unknown("%s", kind);
    }
    if (v.kind == CV_GROUND) return rr_unknown("pl_stance is stand or crouch on the ground, and the run does not tell which");
    if (v.kind == CV_INT) *out = v.u.i != 0;
    else if (v.kind == CV_F32) *out = v.u.f != 0.0f;
    else if (v.kind == CV_DBL) *out = v.u.d != 0.0;
    else *out = true;
    return RS_OK;
}

/* ---- works ---- */

static void work_cleanup(void *p)
{
    RrWork *w = p;
    calc_map_free(w->fields);
    calc_map_free(w->local);
    calc_map_free(w->floats);
    calc_set_free(w->poisoned);
    w->fields = w->local = w->floats = NULL;
    w->poisoned = NULL;
}

static void set_cleanup(void *p) { calc_set_free(p); }

static CalcSet *arena_set(CalcArena *a)
{
    CalcSet *s = calc_set_new();
    calc_arena_on_free(a, set_cleanup, s);
    return s;
}

RrWork *routine_run_work_new(CalcArena *a, CalcSym name, const StrMap *ltypes)
{
    RrWork *w = calc_arena_alloc(a, sizeof *w);
    w->name = name;
    w->fields = calc_map_new();
    w->local = calc_map_new();
    w->ltypes = ltypes;
    w->foreign = arena_set(a);
    w->poisoned = calc_set_new();
    w->cur = -1;
    calc_arena_on_free(a, work_cleanup, w);
    return w;
}

CalcVal routine_run_work_get(const RrWork *w, CalcSym name)
{
    CalcVal v;
    if (calc_map_get(w->fields, name, &v)) return v;
    /* include/pl_work.h:18-22: CHAR_NO union views (.w, .s, .b.grp, .b.no). The whole union, read to be copied
     * (src/shl38_00.c:47 SHL38_00_LW( ew )->char_no = pl_w->char_no), is its halfword .w. */
    if (!strcmp(name, "char_no.w") || !strcmp(name, "char_no.s") || !strcmp(name, "char_no")) {
        bool sgn = !strcmp(name, "char_no.s");
        CalcVal wv = calc_none(), grp = calc_none(), no = calc_none();
        if (calc_map_get(w->fields, calc_sym("char_no.w"), &wv) && wv.kind == CV_INT)
            return calc_int(routine_run_wrap(wv.u.i, 16, sgn));
        if (calc_map_get(w->fields, calc_sym("char_no.b.grp"), &grp) && grp.kind == CV_INT &&
            calc_map_get(w->fields, calc_sym("char_no.b.no"), &no) && no.kind == CV_INT) {
            int64_t raw = ((grp.u.i & 0xff) << 8) | (no.u.i & 0xff);
            return calc_int(routine_run_wrap(raw, 16, sgn));
        }
    }
    return w->zero_default ? calc_int(0) : calc_none();
}

/* The preview's still opponent (RrMachine.preview_still_rival), made on the first read: pos.x preview_cam_rival_x,
 * pos.y and ground_y 0 (routine_run_work_base_engine_read's target_w comment). It is the point of its team, in the
 * fight: pl_init gives the point be_flag 1 (src/pl_sub.c:171). Where a shot's code reads its body, the opponent is Ryu
 * (character 00), the user's ruling of 2026-12-03 ("Ryu"): size_top and size_bottom are pl_size_tbl[0][0] and [1]
 * (src/chrdef.c:49, given by src/pl_sub.c:377-378). That is one version of what the game shows: another opponent has
 * another size, so a body check (src/shl2d_01.c:192-215) can give another answer. When the size table cannot be read,
 * the sizes stay unknown. NULL when the run holds no camera x for it. */
static RrWork *still_rival(RrMachine *m)
{
    if (!m->preview_still_rival) {
        RrWork *r = routine_run_work_new(m->arena, calc_sym("still_rival"), NULL);
        int64_t top, bottom;
        if (rrf_fset(m, r, "pos.x", calc_f32(m->preview_cam_rival_x)) != RS_OK ||
            rrf_fset(m, r, "pos.y", calc_f32(0.0f)) != RS_OK ||
            rrf_fset(m, r, "ground_y", calc_f32(0.0f)) != RS_OK)
            return NULL;
        calc_map_set(r->fields, calc_sym("be_flag"), calc_int(1));
        /* Its pl_type is Ryu's: pl_work_init sets pl_type = load_type, the character's id (src/pl_sub.c:365), PL_RYU
         * 0x00 (include/fighter.h:5). The same ruling ("Ryu"): another opponent has another pl_type, and a shot that
         * asks for it (the Special Weapon Change item's opponent half, src/pls1c_05.c:389) can act otherwise. */
        calc_map_set(r->fields, calc_sym("pl_type"), calc_int(0x00));
        if (rr_char_body_size(m, 0x00, &top, &bottom)) {
            calc_map_set(r->fields, calc_sym("size_top"), calc_int(top));
            calc_map_set(r->fields, calc_sym("size_bottom"), calc_int(bottom));
        }
        m->preview_still_rival = r;
    }
    return m->preview_still_rival;
}

bool rrv_is_pl_work(CalcVal v)
{
    return v.kind == CV_OPAQUE && !strcmp(v.u.opaque->label, "pl_work");
}

/* A shot's code walking the global pl_work[6] (src/work.c:184) to the opponent's team (src/shl2d_01.c:194-202: em_w =
 * pl_work + (1 >> (pl_w->pl_no & 1)), then em_w += 2 twice). pl_work[i] is side i & 1's work of team_no i >> 1
 * (src/pl_sub.c:121-156); at the round's start team_no 0 is the point (team_w_set, src/pl_tag.c:299-308). The
 * opponent's point is the still opponent the fighter's target_w gives (still_rival); its two partners are off the
 * screen, be_flag 0 (pl_init, src/pl_sub.c:171), and nothing else of them is known. In a later round of a match
 * another of the three can be the point; a reader that visits all three and skips be_flag 0, as shl2d_01_body_ck
 * does, sees the same. The fighter's own team, an index outside the six, a fighter whose pl_no the run does not hold,
 * and a scenario whose opponent is another work (a combo, wall or hop target, a throw) are not read: RS_UNKNOWN. */
RrStatus rrv_pl_work_elem(RrMachine *m, CalcVal ptr, CalcVal *out)
{
    int64_t i = ptr.u.opaque->row;
    CalcVal pl_no;
    RrWork *r;
    if (!m->preview || !m->fx || !m->fx->cur_file || !m->preview_cam_x_ok || m->preview_throw_target || m->grav ||
        m->bee || m->preview_combo_target || m->preview_wall_target || m->preview_hop_target)
        return rr_unknown("pl_work outside a shot's code against the still opponent");
    if (i < 0 || i > 5) return rr_unknown("pl_work[%lld], outside its six works", (long long)i);
    pl_no = routine_run_work_get(m->fighter, calc_sym("pl_no"));
    if (pl_no.kind != CV_INT || (pl_no.u.i != 0 && pl_no.u.i != 1))
        return rr_unknown("pl_work: the fighter's pl_no is unknown");
    if ((i & 1) == pl_no.u.i) return rr_unknown("pl_work[%lld], a work of the fighter's own team", (long long)i);
    if (!(r = still_rival(m))) return rr_unknown("pl_work: the still opponent is unknown");
    if (i >> 1) {
        RrWork **p = &m->preview_still_rival_partner[(i >> 1) - 1];
        if (!*p) {
            *p = routine_run_work_new(m->arena, calc_sym((i >> 1) == 1 ? "still_rival_partner1" : "still_rival_partner2"),
                                      NULL);
            calc_map_set((*p)->fields, calc_sym("be_flag"), calc_int(0));
        }
        r = *p;
    }
    *out = routine_run_val_work(r);
    return RS_OK;
}

RrStatus routine_run_work_base_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out)
{
    static CalcSym hit_flag, target_w;
    if (!hit_flag) {
        hit_flag = calc_sym("hit_flag");
        target_w = calc_sym("target_w");
    }
    if (name == hit_flag) {
        if (w == m->fighter) VEC_PUSH(&m->hit_reads, m->tick);
        *out = calc_set_has(w->poisoned, hit_flag) ? calc_none() : routine_run_work_get(w, hit_flag);
        return RS_OK;
    }
    if (m->preview_throw_target && (w == m->fighter || w == m->preview_throw_target) &&
        (name == target_w || !strcmp(name, "catch_flag") ||
         (m->preview_throw_command==0x43 && w==m->preview_throw_target && !strcmp(name,"wall_flag")))) {
        *out = calc_set_has(w->poisoned, name) ? calc_none() : routine_run_work_get(w, name);
        return RS_OK;
    }
    if (name == target_w && w == m->fighter) {
        if (m->preview_combo_target) {
            *out = routine_run_val_work(m->preview_combo_target);
            return RS_OK;
        }
        if (m->preview_wall_target) {
            *out = routine_run_val_work(m->preview_wall_target);
            return RS_OK;
        }
        if (m->preview_hop_target) {
            *out = routine_run_val_work(m->preview_hop_target);
            return RS_OK;
        }
        if (m->preview && m->preview_cam_x_ok && m->fx && m->fx->cur_file && !m->preview_throw_target && !m->grav &&
            !m->bee) {
            /* A shot reads its fighter's opponent (src/pls36_01.c:133-135 em_w = ...->target_w, em_w->pos.x and
             * ground_y): the preview's opponent stands still where the round starts it, as the fight camera has it
             * (preview_cam_rival_x, src/pl_data_tbl.c:150-152), on the floor (pos.y and ground_y 0). Its be_flag and
             * body sizes are still_rival's; nothing else of it is known. Only shot code reads it, so the fighter's own move does not change. */
            RrWork *r = still_rival(m);
            *out = r ? routine_run_val_work(r) : routine_run_val_opaque(routine_run_opaque_new(m->arena, target_w));
            return RS_OK;
        }
        if (m->preview && m->data->char_id == 0x03 && m->cur_func && !strcmp(m->cur_func, "silhouette_keep")) {
            /* s_pl03.c:silhouette_keep frees Morrigan early when her shots have the opponent in PL_DAMAGE. The preview's
             * shots hit nobody: the opponent stays in PL_NORM. Nothing else of it is known here. */
            RrWork *r = routine_run_work_new(m->arena, calc_sym("silhouette_rival"), NULL);
            calc_map_set(r->fields, calc_sym("routine_1"), calc_int(0));
            *out = routine_run_val_work(r);
            return RS_OK;
        }
        *out = routine_run_val_opaque(routine_run_opaque_new(m->arena, target_w));
        return RS_OK;
    }
    if ((m->preview_wall_action == 5 || m->preview_corner_whiff) && w == m->fighter && !strcmp(name, "wall_flag")) {
        *out = calc_set_has(w->poisoned, name) ? calc_none() : routine_run_work_get(w, name);
        return RS_OK;
    }
    if (m->preview && !m->preview_throw_target && !m->preview_combo_target &&
        w == m->fighter && !strcmp(name, "hit_box_no") && m->fx && m->fx->cur_file) {
        /* Whiff preview has no incoming hits on the fighter (src/hit.c). */
        *out = calc_int(0);
        return RS_OK;
    }
    *out = calc_none();
    return RS_OK;
}

RrStatus routine_run_work_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out)
{
    if (m->grav) {
        bool handled = false;
        RrStatus gs = rr_grav_engine_read(m, w, name, out, &handled);
        if (handled || gs != RS_OK) return gs;
    }
    if (m->bee) {
        bool handled = false;
        RrStatus bs = rr_bee_engine_read(m, w, name, out, &handled);
        if (handled || bs != RS_OK) return bs;
    }
    if (w->ops && w->ops->engine_read) return w->ops->engine_read(m, w, name, out);
    return routine_run_work_base_engine_read(m, w, name, out);
}

static bool width_of(const StrMap *types, const char *name, int64_t *width)
{
    SmapVal sv;
    if (!types || !smap_get(types, name, &sv)) return false;
    if (width) *width = sv.i;
    return true;
}

void routine_run_work_base_set(RrWork *w, CalcSym name, CalcVal v)
{
    int64_t t;
    if (v.kind == CV_INT && width_of(rr_header_types("pl_work.h"), name, &t))
        v = calc_int(routine_run_wrap(v.u.i, routine_run_width_bits(t), routine_run_width_signed(t)));
    calc_map_set(w->fields, name, v.kind == CV_INT ? v : calc_none());
    /* include/pl_work.h:18-22: char_no is a union, so a write of its whole halfword (.w or .s) is also a write of
     * its bytes .b.no and .b.grp, which pl_char_set2 then reads (src/shl2d_02.c:152-153 ew->char_no.w = rec->char_no,
     * then ew->char_no.b.grp, ew->char_no.b.no). Without this the bytes kept the animation of the work's last
     * pl_char_set. A layout of CHAR_NO other than .b.no in the low byte would make this false. */
    if (!strcmp(name, "char_no.w") || !strcmp(name, "char_no.s")) {
        bool known = v.kind == CV_INT;
        int64_t hw = known ? routine_run_wrap(v.u.i, 16, false) : 0;
        calc_map_set(w->fields, calc_sym("char_no.w"), known ? calc_int(hw) : calc_none());
        calc_map_set(w->fields, calc_sym("char_no.s"), known ? calc_int(routine_run_wrap(hw, 16, true)) : calc_none());
        calc_map_set(w->fields, calc_sym("char_no.b.no"), known ? calc_int(hw & 0xff) : calc_none());
        calc_map_set(w->fields, calc_sym("char_no.b.grp"), known ? calc_int((hw >> 8) & 0xff) : calc_none());
    }
}

static void rr_note_countdown(RrMachine *m, RrWork *w, CalcSym name, CalcVal v)
{
    if (w != m->fighter || m->branch_depth || m->join_unknown || !m->cur_func ||
        (m->fx && m->fx_ops && m->fx_ops->in_effect(m))) return;

    if (!strcmp(name, "routine_1") || !strcmp(name, "routine_2") || !strcmp(name, "routine_3")) {
        for (size_t i = m->countdowns.n; i > 0; i--) {
            RrCountdown *c = &m->countdowns.v[i - 1];
            if (c->end_tick == m->tick && c->end_func == m->cur_func && c->steps > 0) {
                c->ends_routine = true;
                break;
            }
        }
        return;
    }
    if (strncmp(name, "timer", 5) || name[5] < '0' || name[5] > '9' || name[6]) return;

    for (size_t i = m->countdowns.n; i > 0; i--) {
        RrCountdown *c = &m->countdowns.v[i - 1];
        if (c->field != name || c->closed) continue;
        CalcVal old;
        if (v.kind == CV_INT && !calc_set_has(w->poisoned, name) &&
            calc_map_get(w->fields, name, &old) && old.kind == CV_INT &&
            old.u.i != INT64_MIN && v.u.i == old.u.i - 1) {
            c->steps++;
            c->end_tick = m->tick;
            c->end_func = m->cur_func;
            c->end_line = m->cur_line;
            return;
        }
        c->closed = true;
        break;
    }
    if (v.kind != CV_INT) return;

    char file[32];
    snprintf(file, sizeof file, "s_pl%02x.c", (unsigned)m->data->char_id);
    RrCountdown c = {.field = name, .file = calc_sym(file), .set_func = m->cur_func,
                     .value = v.u.i, .set_tick = m->tick, .set_line = m->cur_line};
    VEC_PUSH(&m->countdowns, c);
}

/* A shot's code changes its fighter's animation in the game: shl2a_01.c:114 and shl38_02.c:258 write pl_w->cg_ctr,
 * shl28_00.c:927 ew->master_w->cg_ctr, pls2d_00.c:389 calls pl_char_move( pl_w ) (the user's ruling of 2026-12-04:
 * the preview does what the game does). The game runs the fighters first and the shot lists after
 * (all_work_move, src/all_move.c:18-25: pl_work_move, then CHAIN_PLS, CHAIN_PLS_ST, CHAIN_SHL, CHAIN_SHL_ST), as the run steps the
 * fighter before the shots, so the fighter's own pl_char_move meets the changed counter or pose on its next frame.
 * After the move's end call the fighter is not stepped and the tail models its pose from the fighter's code alone
 * (routine_run_tail.c): there such a shot is lost. m->shot_anim tells move_preview.c (anchor_shots) that this run
 * followed a shot that changed the fighter's own result. */
RrStatus rr_shot_anim_of_fighter(RrMachine *m, const RrWork *w, const char *what)
{
    if (!m->preview || w != m->fighter || !m->fx || !m->fx_ops || !m->fx_ops->in_effect(m)) return RS_OK;
    if (rrx_in_tail(m))
        return rr_unknown("a shot's %s of the fighter (after the end call: the tail models the fighter's pose from "
                          "its own code, src/pl_act.c:47-109)", what);
    m->shot_anim = true;
    return RS_OK;
}

RrStatus routine_run_work_set(RrMachine *m, RrWork *w, CalcSym name, CalcVal v)
{
    RrStatus st;
    if (!strcmp(name, "cg_ctr") && (st = rr_shot_anim_of_fighter(m, w, "write of cg_ctr")) != RS_OK) return st;
    rr_note_countdown(m, w, name, v);
    if (w->ops && w->ops->set) return w->ops->set(m, w, name, v);
    if (m->preview_throw_target && w == m->preview_throw_target && m->preview_throw_released) {
        /* s_pl16.c:2192-2209 repeats its release marker on multiple
         * CG events. caught_blow (pl_main.c:1783-1863) has already
         * advanced routine_2; it cannot rerun damage init from these
         * assignments, which never reset routine_1 or routine_2.
         * Accept only the same release, and retain unknown victim state. */
        if (m->preview_throw_air && m->data->char_id==0x16 && m->cur_func &&
            !strcmp(m->cur_func,"jump_p_end") && m->preview_throw_release_type==1 &&
            ((!strcmp(name,"dm_hit_w") && routine_run_is_work(v) && v.u.work==m->fighter) ||
             (!strcmp(name,"catch_type") && routine_run_val_eq(v,calc_int(m->preview_throw_release_type))) ||
             (!strcmp(name,"atck_no") && routine_run_val_eq(v,calc_int(m->preview_throw_release_atck))))) {
            calc_set_add(w->poisoned,name);
            return RS_OK;
        }
        return rr_unknown("a write to the victim after unmodeled release movement");
    }
    if (m->preview_throw_target && w == m->preview_throw_target && !strcmp(name, "dm_hit_w") &&
        routine_run_is_work(v) && v.u.work == m->fighter) {
        calc_map_set(w->fields, name, v);
    } else routine_run_work_base_set(w, name, v);
    return RS_OK;
}

/* name.split("[")[0], interned. */
static CalcSym base_name(CalcSym name)
{
    const char *br = strchr(name, '[');
    return br ? calc_sym_n(name, (size_t)(br - name)) : name;
}

RrLocal *routine_run_local_new(CalcArena *a, RrWork *w)
{
    RrLocal *l = calc_arena_alloc(a, sizeof *l);
    l->work = w;
    return l;
}

CalcVal routine_run_local_get(const RrLocal *l, CalcSym name)
{
    CalcSym base = base_name(name);
    CalcVal v;
    /* foreign names a whole member, or one element "name[k]" of it that a lost work may write (rrx_refresh's
     * rrx_lost_by_element, routine_run_effects.c) */
    if ((l->work->foreign && (calc_set_has(l->work->foreign, base) || (base != name && calc_set_has(l->work->foreign, name)))) ||
        calc_set_has(l->work->poisoned, base))
        return calc_none();
    bool is_float = l->work->ftypes && smap_get(l->work->ftypes, base, NULL);
    if (calc_map_get(l->work->local, name, &v))
        return is_float && v.kind == CV_INT ? calc_f32((float)v.u.i) : v; /* C converts an integer stored in a Float */
    /* src/hit_work.c:92: a fresh effect work is cleared; a member of its own struct never written reads 0, or 0.0f for a
     * Float (the own work's zero_default and ftypes, set by rrx_work_new in a preview). */
    if (l->work->zero_default && width_of(l->work->ltypes, base, NULL)) return calc_int(0);
    if (l->work->zero_default && is_float) return calc_f32(0.0f);
    return calc_none();
}

void routine_run_local_set(RrLocal *l, CalcSym name, CalcVal v)
{
    int64_t t;
    if (v.kind == CV_INT && width_of(l->work->ltypes, base_name(name), &t))
        v = calc_int(routine_run_wrap(v.u.i, routine_run_width_bits(t), routine_run_width_signed(t)));
    SmapVal pv;
    if (v.kind == CV_TBL && v.u.tbl->kind == 'p' && l->work->ptypes && smap_get(l->work->ptypes, base_name(name), &pv) &&
        pv.i == v.u.tbl->bits && !strcmp(base_name(name), name)) {
        /* an integer pointer member of an effect's own struct keeps the table pointer of its pointee type stored in
         * it (src/shl28_01.c:14,311,327-330 lw->step_p = &shl28_01_step_tbl[2], p = lw->step_p, lw->step_p = p) */
        calc_map_set(l->work->local, name, v);
        return;
    }
    CalcVal stored = v.kind == CV_INT ? v : calc_none();
    calc_map_set(l->work->local, name, stored);
    /* include/pl_work.h:18-22: keep CHAR_NO union views (.w, .s, .b.grp, .b.no) synced on local structs. A char_no
     * member with no integer width is the union itself (a CHAR_NO, src/shl38_00.c:11; every other char_no member is a
     * Uint8 to Uint32), whose whole value is its halfword .w: a copy of it (src/shl38_00.c:47,65) writes every view. */
    bool whole = !width_of(l->work->ltypes, "char_no", NULL);
    if (!strcmp(name, "char_no.w") || !strcmp(name, "char_no.s") || (whole && !strcmp(name, "char_no"))) {
        if (stored.kind == CV_INT) {
            int64_t w = routine_run_wrap(stored.u.i, 16, false);
            calc_map_set(l->work->local, calc_sym("char_no.w"), calc_int(w));
            calc_map_set(l->work->local, calc_sym("char_no.s"), calc_int(routine_run_wrap(w, 16, true)));
            calc_map_set(l->work->local, calc_sym("char_no.b.no"), calc_int(w & 0xff));
            calc_map_set(l->work->local, calc_sym("char_no.b.grp"), calc_int((w >> 8) & 0xff));
            if (whole) calc_map_set(l->work->local, calc_sym("char_no"), calc_int(w));
        } else {
            calc_map_set(l->work->local, calc_sym("char_no.w"), calc_none());
            calc_map_set(l->work->local, calc_sym("char_no.s"), calc_none());
            calc_map_set(l->work->local, calc_sym("char_no.b.no"), calc_none());
            calc_map_set(l->work->local, calc_sym("char_no.b.grp"), calc_none());
            if (whole) calc_map_set(l->work->local, calc_sym("char_no"), calc_none());
        }
    } else if (!strcmp(name, "char_no.b.grp") || !strcmp(name, "char_no.b.no")) {
        CalcVal grp = calc_none(), no = calc_none();
        calc_map_get(l->work->local, calc_sym("char_no.b.grp"), &grp);
        calc_map_get(l->work->local, calc_sym("char_no.b.no"), &no);
        if (grp.kind == CV_INT && no.kind == CV_INT) {
            int64_t w = ((grp.u.i & 0xff) << 8) | (no.u.i & 0xff);
            calc_map_set(l->work->local, calc_sym("char_no.w"), calc_int(w));
            calc_map_set(l->work->local, calc_sym("char_no.s"), calc_int(routine_run_wrap(w, 16, true)));
            if (whole) calc_map_set(l->work->local, calc_sym("char_no"), calc_int(w));
        } else {
            calc_map_set(l->work->local, calc_sym("char_no.w"), calc_none());
            calc_map_set(l->work->local, calc_sym("char_no.s"), calc_none());
            if (whole) calc_map_set(l->work->local, calc_sym("char_no"), calc_none());
        }
    }
}

RrScratch *routine_run_scratch_new(CalcArena *a)
{
    static uint32_t serial;
    RrScratch *s = calc_arena_alloc(a, sizeof *s);
    memset(s,0,sizeof *s);
    s->serial = ++serial;
    return s;
}

RrOpaque *routine_run_opaque_new(CalcArena *a, CalcSym label)
{
    RrOpaque *o = calc_arena_alloc(a, sizeof *o);
    o->label = label;
    o->row = -1;
    o->owner = NULL;
    o->member = NULL;
    o->width = 0;
    return o;
}

RrVsSys *routine_run_vssys_new(CalcArena *a, RrMachine *m, bool scr)
{
    RrVsSys *v = calc_arena_alloc(a, sizeof *v);
    v->m = m;
    v->written = arena_set(a);
    v->scr = scr;
    return v;
}

static const char *py_type_name(CalcVal v)
{
    switch (v.kind) {
    case CV_NONE: return "NoneType";
    case CV_INT: return "int";
    case CV_F32: return "float";
    case CV_DBL: return "Dbl";
    case CV_FN: return "Fn";
    case CV_TBL: return "Tbl";
    case CV_GROUND: return "_OnGround";
    case CV_FARR: return "FArr";
    case CV_FPTR: return "FPtr";
    case CV_FSTRUCT: return "FStruct";
    case CV_FLOCAL: return "dict";
    case CV_NAMES: return "set";
    default: return "object";
    }
}

static RrStatus vssys_get(RrMachine *m, const RrVsSys *vs, CalcSym name, CalcVal *out)
{
    if (calc_set_has(vs->written, base_name(name))) {
        *out = calc_none();
    } else if (!strcmp(name, "game_stop")) {
        *out = calc_int(m->stop_lo <= m->tick && m->tick <= m->stop_hi ? 1 : 0);
    } else if (!strcmp(name, "vs_st")) {
        *out = calc_int(4); /* VS_FIGHT (include/vs_sys.h:11) */
    } else if (m->preview_corner_whiff && m->data->char_id==0x3a && m->entry &&
               !strcmp(m->entry,"sp_king") && !strcmp(name,"time_over")) {
        /* The fresh round has sufficient clock for this ten-second install. */
        *out=calc_int(0);
    } else if (m->preview_corner_whiff && m->preview_fresh_main && !m->preview_assist &&
               m->data->char_id==0x0c && m->entry &&
               !strcmp(m->entry,"sp_maximum") && !strcmp(name,"time_over")) {
        /* vs_sys.c:141,216-224,256-261: fresh point-fighter round
         * with enough clock for this bounded dash and recovery. */
        *out=calc_int(0);
    } else if (m->preview && (!strcmp(name, "slow_bit") || !strcmp(name, "slow_step"))) {
        *out = calc_int(0); /* representative normal-speed scenario */
    } else if (m->preview_fresh_main && m->data->char_id == 0x17 &&
               !strcmp(name, "team_hyper_flag")) {
        /* vs_sys.c:vs_sys_init; fresh point-character attack, not a
         * team hyper. The written-field check above still wins. */
        *out = calc_int(0);
    } else if (m->preview && !m->preview_assist && m->data->char_id == 0x14 && m->entry &&
               !strcmp(m->entry, "sp_enou") && !strcmp(name, "team_hyper_flag") &&
               routine_run_val_eq(routine_run_work_get(m->fighter, calc_sym("team_type")), calc_int(0))) {
        /* pl_team.c:team_hyper_ck (1031-1042) rebuilds the flag from the
         * fighters whose team_type is 4 or 5. En'Ou's own fighter is team
         * type 0 here (checked) and no partner combo exists in the
         * single-fighter run, so the bit for this side is clear. */
        *out = calc_int(0);
    } else if (!strcmp(name, "push_bit")) {
        RrTraceRec r = {m->tick, m->cur_func, m->cur_line, calc_sym("push_bit")};
        VEC_PUSH(&m->trace, r);
        *out = calc_int(0);
    } else {
        *out = calc_none();
    }
    return RS_OK;
}

RrStatus routine_run_obj_get(RrMachine *m, CalcVal obj, CalcSym name, CalcVal *out)
{
    switch (obj.kind) {
    case CV_WORK: *out = routine_run_work_get(obj.u.work, name); return RS_OK;
    case CV_LOCAL: *out = routine_run_local_get(obj.u.local, name); return RS_OK;
    case CV_SCRATCH:
    case CV_OPAQUE:
    case CV_SCRWORK:
        *out = calc_none();
        return RS_OK;
    case CV_EFWK:
        if (obj.u.efwk->ops && obj.u.efwk->ops->get) return obj.u.efwk->ops->get(m, obj.u.efwk, name, out);
        *out = calc_none();
        return RS_OK;
    case CV_VSSYS: return vssys_get(m, obj.u.vs, name, out);
    default:
        /* py-text-unverified */
        return rr_internal("AttributeError", "'%s' object has no attribute 'get'", py_type_name(obj));
    }
}

RrStatus routine_run_obj_set(RrMachine *m, CalcVal obj, CalcSym name, CalcVal v)
{
    switch (obj.kind) {
    case CV_WORK: return routine_run_work_set(m, obj.u.work, name, v);
    case CV_LOCAL: routine_run_local_set(obj.u.local, name, v); return RS_OK;
    case CV_SCRATCH:
        /* a member of an automatic VEC2 (include/player.h:10-13) written outside the float reader: the vector
         * would keep its old value, so the write is refused */
        if (obj.u.scratch->cell) return rr_unknown("a write to an automatic VEC2 the run does not read: %s", name);
        return RS_OK;
    case CV_OPAQUE: return rr_unknown("a write through an opaque pointer (%s->%s)", obj.u.opaque->label, name);
    case CV_EFWK:
        if (obj.u.efwk->ops && obj.u.efwk->ops->set) return obj.u.efwk->ops->set(m, obj.u.efwk, name, v);
        return RS_OK;
    case CV_VSSYS:
    case CV_SCRWORK:
        if (obj.kind == CV_SCRWORK && m->preview && m->preview_cam_y_ok && !m->preview_dynamic_camera && !m->bee &&
            !m->preview_coil && v.kind == CV_INT &&
            (!strcmp(name, "quake_level") || !strcmp(name, "quake_flag"))) {
            /* a screen quake, which the ordinary camera plays (src/scr.c:461-473,1136-1179; rrx_preview_cam_step) */
            int64_t s8 = (int64_t)(int8_t)(uint8_t)(v.u.i & 0xff); /* Sint8, include/scr.h:35-36 */
            if (!strcmp(name, "quake_level")) m->preview_quake_level = s8;
            else m->preview_quake_flag = s8;
            return RS_OK;
        }
        calc_set_add(obj.u.vs->written, base_name(name));
        return RS_OK;
    default:
        /* py-text-unverified */
        return rr_internal("AttributeError", "'%s' object has no attribute 'set'", py_type_name(obj));
    }
}
