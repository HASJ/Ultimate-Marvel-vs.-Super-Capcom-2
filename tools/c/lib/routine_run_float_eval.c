/* routine_run_float_eval.c: part B of the float stage (routine_run_float.py): the floats of a work, the float tables a
 * routine sees, FloatEval, float_expr, the landing and brake calls, _after_fighter, _result and install. Part A (the
 * numbers, the names, the tables of the file and touches_float) is in routine_run_float.c. */
#include <ctype.h>
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "routine_run.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_priv.h"
#include "routine_run_bee.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"
#include "char_props.h"

#define N_NML_ATCK 20 /* include/pl_def.h:88-89 */
#define N_SPECIAL 21
#define STANCE_STAND 0 /* include/pl_def.h:7,9 */
#define STANCE_AIR 2

static bool is_flt(CalcVal v) { return v.kind == CV_F32 || v.kind == CV_DBL; }
static bool is_vec3(const char *name) { return !strcmp(name, "pos") || !strcmp(name, "spd") || !strcmp(name, "acc"); }
static bool preview_vector_copy(const RrMachine *m, const CFunc *fn)
{
    if (m->preview && m->fx && m->fx->cur_file) return true;
    return m->preview && fn &&
        ((m->data->char_id == 0x15 && (!strcmp(fn->name,"midori_start") ||
           (m->preview_corner_whiff && !strcmp(fn->name,"shl15_02_init")))) ||
         (m->data->char_id == 0x06 && m->preview_corner_whiff && !strcmp(fn->name,"super_start")) ||
         (m->preview_throw_air && m->data->char_id == 0x11 &&
          (!strcmp(fn->name,"jump_p_set") || !strcmp(fn->name,"nml_catch_init"))) ||
         (m->data->char_id == 0x10 &&
          (!strcmp(fn->name,"kobun_move") || !strcmp(fn->name,"crouch_kick_move"))) ||
         (m->data->char_id == 0x0e && m->preview_corner_whiff &&
          (!strcmp(fn->name,"pls0e_01_init") || !strcmp(fn->name,"pls0e_01_out") ||
           !strcmp(fn->name,"pls0e_01_hold") || !strcmp(fn->name,"pls0e_01_back") ||
           !strcmp(fn->name,"shl0e_00_init") || !strcmp(fn->name,"shl0e_00_move") ||
           /* shl0e_02.c:12-23,56-66: Death Bite's chain copies position and scale. */
           (m->entry && !strcmp(m->entry,"sp_bite") &&
            (!strcmp(fn->name,"shl0e_02_set") || !strcmp(fn->name,"shl0e_02_init"))))) ||
         (m->data->char_id == 0x13 && m->preview_corner_whiff &&
          !strcmp(fn->name,"ef_magie_burst")) ||
         (m->data->char_id == 0x17 && m->preview_corner_whiff && m->entry &&
          !strcmp(m->entry,"sp_timeflip") &&
          (!strcmp(fn->name,"pls17_04_init0") || !strcmp(fn->name,"pls17_04_init1") ||
           !strcmp(fn->name,"shl17_05_init"))) ||
         (m->data->char_id == 0x2c && m->grav &&
          (!strcmp(fn->name,"shl2c_03_main") || !strcmp(fn->name,"shl2c_03_start") ||
           !strcmp(fn->name,"shl2c_03_fly") || !strcmp(fn->name,"shl2c_03_hold") ||
           !strcmp(fn->name,"pls2c_01_ground"))) ||
         (m->data->char_id == 0x0c && m->preview_corner_whiff && m->entry &&
          !strcmp(m->entry,"sp_maximum") && !strcmp(fn->name,"maximum_dir_get")) ||
         (m->data->char_id == 0x0c &&
          (!strcmp(fn->name,"pls0c_04_chain_set") || !strcmp(fn->name,"pls0c_04_aim"))) ||
         (m->bee && !strcmp(fn->name,"killerbee_dir_ck")) ||
         /* shl30_03.c: ew->pos = m_w->pos (head_init, tip_move) and the scale copy of SHL30_03_PART_SET */
         (m->data->char_id == 0x30 && (!strncmp(fn->name,"shl30_03_",9) || !strncmp(fn->name,"shl30_01_",9) ||
          !strcmp(fn->name,"pls30_00_ground"))) ||
         (m->data->char_id == 0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
          (!strncmp(fn->name,"shl36_04_",9) || !strncmp(fn->name,"pls36_03_",9))) ||
         (m->preview_heal_partner && !strcmp(fn->name,"pls11_00_heal_init")));
}

static bool preview_scale_copy(const RrMachine *m, const CFunc *fn)
{
    if (m->preview && m->fx && m->fx->cur_file) return true;
    if (m->data->char_id == 0x0e || m->data->char_id == 0x0c || m->data->char_id == 0x30 || m->data->char_id == 0x36 ||
        m->preview_heal_partner || (m->data->char_id == 0x2c && m->grav))
        return preview_vector_copy(m,fn);
    if (!m->preview_corner_whiff || !m->fx || !m->fx->cur_file) return false;
    const char *stem = m->fx->cur_file->stem;
    return (m->data->char_id == 0x17 && m->entry && !strcmp(m->entry,"sp_timeflip") &&
            (!strcmp(stem,"pls17_04") || !strcmp(stem,"shl17_05"))) ||
           (m->data->char_id == 0x15 && !strcmp(stem,"shl15_02")) ||
           (m->data->char_id == 0x20 && !strcmp(stem,"shl20_01")) ||
           (m->data->char_id == 0x34 && (!strcmp(stem,"shl34_00") || !strcmp(stem,"pls34_00")));
}

static bool coil_float_name(const char *name)
{
    return !strcmp(name,"start_x") || !strcmp(name,"start_y") ||
           !strcmp(name,"ofs_x") || !strcmp(name,"ofs_y") || !strcmp(name,"old_x");
}

static bool coil_float_expr(const RrExpr *n)
{
    if (!n) return false;
    if (n->kind == RX_MEM && coil_float_name(n->s)) return true;
    if (coil_float_expr(n->a) || coil_float_expr(n->b) || coil_float_expr(n->c)) return true;
    for (size_t i = 0; i < n->n; i++) if (coil_float_expr(n->items[i])) return true;
    return false;
}

static bool rocket_work_float(const RrMachine *m, CalcVal obj, const char *name)
{
    /* shl30_01.c:18-25: five Float members of the live coil obj_mtx overlay. */
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"shl30_01") && obj.kind == CV_LOCAL && coil_float_name(name)) {
        /* SHL30_01_LW resolves to the separately allocated own overlay,
         * not the effect's PLAYER_WORK itself. Check its live owner. */
        for (RrWork *w = m->fx->top[RRX_W_SHL]; w; w = w->fx->behind)
            if (w->fx->linked && !strcmp(w->fx->stem,"shl30_01") && w->fx->own == obj.u.local->work)
                return true;
    }
    /* shl14_01.c:12-17: the Float ground_y of Tenchi Tsuukan's SHL14_01_LOCAL_W (obj_flag overlay). */
    if (m->preview_corner_whiff && m->data->char_id == 0x14 && m->entry && !strcmp(m->entry,"sp_tenchi") &&
        m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl14_01") &&
        obj.kind == CV_LOCAL && obj.u.local->work != m->fighter && !strcmp(name,"ground_y"))
        return true;
    return m->preview_corner_whiff && m->data->char_id == 0x34 &&
           m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl34_00") &&
           obj.kind == CV_LOCAL && obj.u.local->work != m->fighter &&
           (!strcmp(name,"mov.x") || !strcmp(name,"mov.y") ||
            !strcmp(name,"ofs[0]") || !strcmp(name,"ofs[1]"));
}

static int vector_axis(const char *name)
{
    if (!name[0] || name[1]) return -1;
    return name[0]=='x' ? 0 : name[0]=='y' ? 1 : name[0]=='z' ? 2 : -1;
}

/* obj->name is a VEC3 member of an effect's own struct (src/shl16_01.c:18-23 SHL16_01_LOCAL_W::aim_pos), which the
 * run holds as the three floats "<name>.x", "<name>.y" and "<name>.z" of the own work. */
static bool own_vec3(const RrMachine *m, CalcVal obj, const char *name)
{
    return m->preview && obj.kind == CV_LOCAL && obj.u.local && obj.u.local->work &&
           obj.u.local->work->vtypes && smap_get(obj.u.local->work->vtypes, name, NULL);
}

/* obj->"name.y": one axis of an own VEC3 member, which the parser keeps as one dotted member name (as "pos.x") */
static bool own_vec3_axis_name(const RrMachine *m, CalcVal obj, const char *name, CalcSym *base, int *axis)
{
    const char *dot = strchr(name, '.');
    if (!dot || (*axis = vector_axis(dot + 1)) < 0) return false;
    *base = calc_sym_n(name, (size_t)(dot - name));
    return own_vec3(m, obj, *base);
}

static CalcSym own_vec3_key(const char *name, int axis)
{
    char key[96];
    snprintf(key, sizeof key, "%s.%c", name, "xyz"[axis]);
    return calc_sym(key);
}

/* One axis of an own VEC3 member: what was stored, or 0.0f before any write (src/hit_work.c:92 clears the work the
 * struct lies in); unknown once the member is poisoned or foreign. */
static CalcVal own_vec3_axis(const RrLocal *l, const char *name, int axis)
{
    const RrWork *w = l->work;
    CalcVal v;
    CalcSym base = calc_sym(name), key = own_vec3_key(name, axis);
    /* a lost work's local keys are poisoned one by one (routine_run_effects.c rrx_lose) */
    if ((w->foreign && calc_set_has(w->foreign, base)) || calc_set_has(w->poisoned, base) ||
        calc_set_has(w->poisoned, key))
        return calc_none();
    if (calc_map_get(w->local, key, &v)) return v;
    return w->zero_default ? calc_f32(0.0f) : calc_none();
}

/* The whole member as a VEC3 value (a vector scratch), as a by-value copy of it reads (src/shl16_01.c:181). */
static CalcVal own_vec3_get(RrMachine *m, const RrLocal *l, const char *name)
{
    RrScratch *copy = routine_run_scratch_new(m->arena);
    copy->vector = true;
    for (int i = 0; i < 3; i++) copy->xyz[i] = own_vec3_axis(l, name, i);
    return routine_run_val_scratch(copy);
}

/* nlAtan256( y, x ) as the PC port computes it (ports/port/nl/nl_matha.c:10-58, libnaomi's nlmatha.src:11-65 in C):
 * the octant, then the table at the smaller over the larger absolute value times 128 plus 0.5. false when x or y
 * is not finite. */
static bool preview_atan256(float y, float x, int *out)
{
    static const uint8_t tbl[129] = {
        0,0,1,1,1,2,2,2,3,3,3,3,4,4,4,5,
        5,5,6,6,6,7,7,7,8,8,8,8,9,9,9,10,
        10,10,11,11,11,11,12,12,12,13,13,13,13,14,14,14,
        15,15,15,15,16,16,16,17,17,17,17,18,18,18,18,19,
        19,19,19,20,20,20,20,21,21,21,21,22,22,22,22,23,
        23,23,23,23,24,24,24,24,25,25,25,25,25,26,26,26,
        26,26,27,27,27,27,27,28,28,28,28,28,29,29,29,29,
        29,29,30,30,30,30,30,31,31,31,31,31,31,32,32,32,32
    };
    static const struct { int base, neg; } octant[8] = {
        { 0x00, 0 }, { 0x80, 1 }, { 0x40, 1 }, { 0x40, 0 }, { 0x100, 1 }, { 0x80, 0 }, { 0xc0, 0 }, { 0xc0, 1 },
    };
    int i = 0;
    volatile float t;
    if (!isfinite(x) || !isfinite(y)) return false;
    /* 0/0: the SH-4's ftrc and the port's low byte give index 0 in octant 0 (ports/port/nl/nl_matha.c:50-55) */
    if (x == 0.0f && y == 0.0f) { *out = 0; return true; }
    if (0.0f > y) { y = -y; i = 4; }
    if (0.0f > x) { x = -x; i |= 1; }
    if (y > x) { t = x; x = y; y = t; i |= 2; }
    t = y / x;
    t = t * 128.0f;
    t = t + 0.5f;
    int a = tbl[(int32_t)t];
    *out = octant[i].base + (octant[i].neg ? -a : a);
    return true;
}

/* float(v) of a number (an int, a float or a Dbl) */
static double as_float(CalcVal v) { return v.kind == CV_INT ? rrf_int_to_double(v.u.i) : rrf_as_double(v); }

/* f32(float(v)) as a value */
static RrStatus to_f32_val(CalcVal v, CalcVal *out)
{
    float f;
    RrStatus st = rrf_f32(as_float(v), &f);
    if (st != RS_OK) return st;
    *out = calc_f32(f);
    return RS_OK;
}

/* text.strip()[:n], as routine_run_machine.c clips it */
static char *clip(const char *s, size_t n)
{
    char *t = util_py_strip(s);
    if (strlen(t) > n) t[n] = 0;
    return t;
}

static CalcMap *empty_vars(void)
{
    static CalcMap *e;
    if (!e) e = calc_map_new();
    return e;
}

/* m._bin(("bin", op, ("num", a), ("num", b)), {}, None) */
static RrStatus core_bin(RrMachine *m, const char *op, int64_t a, int64_t b, CalcVal *out)
{
    RrExpr na, nb, nn;
    memset(&na, 0, sizeof na);
    memset(&nb, 0, sizeof nb);
    memset(&nn, 0, sizeof nn);
    na.kind = RX_NUM;
    na.num = a;
    nb.kind = RX_NUM;
    nb.num = b;
    nn.kind = RX_BIN;
    nn.s = calc_sym(op);
    nn.a = &na;
    nn.b = &nb;
    return routine_run_bin(m, &nn, empty_vars(), NULL, out);
}

/* ---- the floats of a work ---- */

CalcMap *rrf_floats(RrMachine *m, RrWork *w)
{
    if (!w->floats) {
        CalcMap *got = calc_map_new();
        if (w == m->fighter) {
            calc_map_set(got, calc_sym("ground_y"), calc_f32(0.0f));
            if (m->airborne == 0 && m->data->char_id != 0x2a && m->data->char_id != 0x2c) {
                calc_map_set(got, calc_sym("pos.y"), calc_f32(0.0f));
                calc_map_set(got, calc_sym("spd.y"), calc_f32(0.0f));
                calc_map_set(got, calc_sym("acc.y"), calc_f32(0.0f));
            }
        }
        w->floats = got;
    }
    return w->floats;
}

static CalcSym base_of(const char *name)
{
    const char *dot = strchr(name, '.');
    char *b;
    CalcSym s;
    if (!dot) return calc_sym(name);
    b = util_xstrndup(name, (size_t)(dot - name));
    s = calc_sym(b);
    free(b);
    return s;
}

static bool not_known(RrMachine *m, RrWork *w, const char *name)
{
    CalcSym n = calc_sym(name), base = base_of(name);
    if (calc_set_has(w->poisoned, n) || calc_set_has(w->poisoned, base)) return true;
    return w == m->fighter && m->main_failed != NULL && m->main_writes &&
           (calc_set_has(m->main_writes, n) || calc_set_has(m->main_writes, base));
}

CalcVal rrf_fget(RrMachine *m, RrWork *w, const char *name)
{
    CalcVal v = calc_none();
    if (not_known(m, w, name)) return calc_none();
    if (!calc_map_get(rrf_floats(m, w), calc_sym(name), &v)) return calc_none();
    return v;
}

RrStatus rrf_fset(RrMachine *m, RrWork *w, const char *name, CalcVal v)
{
    CalcVal x = calc_none();
    if (v.kind != CV_NONE) {
        RrStatus st = to_f32_val(v, &x);
        if (st != RS_OK) return st;
    }
    calc_map_set(rrf_floats(m, w), calc_sym(name), x);
    return RS_OK;
}

/* ---- the float tables a routine sees ---- */

typedef struct {
    StrMap view;   /* borrowed tables, including character file globals */
    StrMap local;  /* owns tables parsed from the function body */
    StrMap effect; /* owns tables parsed from the reviewed effect file */
    StrMap integer; /* owns reviewed integer struct tables */
} RrfCachedTables;

/* Parse reviewed effect table declarations and initializers, retaining
 * the source fields and widths. RR_INT_STRUCT adapts them to the parser. */
/* Cached file-level scalar structs (including included plXX_def.h headers) and Float/struct tables of one effect file.
 * Keyed by stem + stripped source so editor-staged source edits invalidate automatically. */
typedef struct {
    StrMap structs;     /* struct typedef name -> RrfStructDef * */
    StrMap tables;      /* table name -> RrfTableList * */
    StrMap anon_tables; /* anonymous struct table name -> RrfTableList * */
    CalcSet *used_types;/* struct typedef names that have at least one table in this file */
} RrfEffectFileCache;

static const RrfEffectFileCache *rrf_effect_file_cache(const RrxFile *effect)
{
    static StrMap ecache;
    static bool einit;
    if (!effect || !effect->stripped) return NULL;
    if (!einit) { smap_init(&ecache); einit = true; }
    StrBuf key;
    sb_init(&key);
    sb_printf(&key, "%s\x01%s", effect->stem ? effect->stem : "", effect->stripped);
    SmapVal hv;
    if (smap_get(&ecache, key.s, &hv)) {
        sb_free(&key);
        return hv.p;
    }
    RrfEffectFileCache *ec = util_xcalloc(1, sizeof *ec);
    smap_init(&ec->structs);
    ec->used_types = calc_set_new();

    /* Collect scalar struct typedefs from any included character header (e.g. include/pl1c_def.h for PL1C_SHOT_DATA). */
    PyReIter *inc_it = pyre_finditer(pyre_cached("#\\s*include\\s*\"(pl[0-9a-f]{2}_def\\.h)\"", 0),
                                     effect->stripped, 0, PYRE_END);
    PyReMatch *im;
    while ((im = pyre_iter_next(inc_it))) {
        char *hdr = pyre_m_group(im, 1);
        char rel[64];
        snprintf(rel, sizeof rel, "include/%s", hdr);
        char *path = util_path_join(calc_root(), rel);
        char *raw = util_read_text(path);
        free(path);
        free(hdr);
        if (raw) {
            char *hs = csrc_strip_comments(raw);
            StrMap hstructs = rrf_typed_structs(hs);
            size_t it = 0; const char *k; SmapVal v;
            while (smap_next(&hstructs, &it, &k, &v)) {
                SmapVal old;
                if (smap_get(&ec->structs, k, &old)) {
                    RrfStructDef *od = old.p;
                    strlist_free(&od->members); free(od->types); free(od);
                }
                smap_set(&ec->structs, k, v);
            }
            smap_free(&hstructs);
            free(hs);
            free(raw);
        }
        pyre_match_free(im);
    }
    pyre_iter_free(inc_it);

    /* Merge scalar struct typedefs declared in the effect file itself. */
    {
        StrMap own = rrf_typed_structs(effect->stripped);
        size_t it = 0; const char *k; SmapVal v;
        while (smap_next(&own, &it, &k, &v)) {
            SmapVal old;
            if (smap_get(&ec->structs, k, &old)) {
                RrfStructDef *od = old.p;
                strlist_free(&od->members); free(od->types); free(od);
            }
            smap_set(&ec->structs, k, v);
        }
        smap_free(&own);
    }

    /* Record which struct typedef names actually back a table in this file (keeps *_LOCAL_W overlays separate). */
    {
        PyReIter *tit = pyre_finditer(
            pyre_cached("(?:\\bstatic\\s+|\\bSD\\s+)?(?:\\bconst\\s+)?\\b([A-Z_][A-Z0-9_]*)\\s+\\w+\\s*(?:\\[[^\\]]*\\]\\s*)+=\\s*\\{", 0),
            effect->stripped, 0, PYRE_END);
        PyReMatch *tm;
        while ((tm = pyre_iter_next(tit))) {
            char *ty = pyre_m_group(tm, 1);
            if (smap_get(&ec->structs, ty, NULL)) calc_set_add(ec->used_types, calc_sym(ty));
            free(ty);
            pyre_match_free(tm);
        }
        pyre_iter_free(tit);
    }

    ec->tables = rrf_typed_tables_in(effect->stripped, &ec->structs);
    ec->anon_tables = rrf_anon_struct_tables(effect->stripped);
    smap_set(&ecache, key.s, smap_val_p(ec));
    sb_free(&key);
    return ec;
}

const StrMap *rrf_float_tables(RrMachine *m, const CFunc *fn)
{
    static StrMap cache;
    static bool init;
    /* O(1) direct-mapped fast path keyed on (cid, fn, effect, effect->stripped pointer) so repeated expression
     * evaluations do not copy/hash the full stripped effect file on every statement. Falls back to the full-text
     * cache on any miss (e.g. a new stripped buffer for the same stem). An entry also holds the reader generation it was
     * made in: a CFunc freed after code_timing_reader_caches_clear can come back at the same address with another text,
     * and that function must not get the old one's tables (test_routine_run_float's preview cases each free their source
     * and took case 3's automatic table as case 4's static one when malloc gave the address back). */
    static struct {
        unsigned gen;
        int cid;
        const CFunc *fn;
        const RrxFile *effect;
        const char *stripped;
        const StrMap *view;
    } fast[256];
    int cid = (int)m->data->char_id;
    const RrfFileTables *ft = rrf_file_tables(cid);
    const RrxFile *effect = (m->preview && m->fx && fn && m->fx->cur_file) ? m->fx->cur_file : NULL;
    const char *stripped_ptr = effect ? effect->stripped : NULL;
    unsigned gen = code_timing_reader_generation();
    size_t slot = (((uintptr_t)fn >> 4) ^ ((uintptr_t)effect >> 4) ^ (uintptr_t)cid) & 255u;
    if (fast[slot].view && fast[slot].gen == gen && fast[slot].cid == cid && fast[slot].fn == fn &&
        fast[slot].effect == effect && fast[slot].stripped == stripped_ptr)
        return fast[slot].view;
    StrBuf key;
    SmapVal hv;
    StrMap *hit;
    char *text = NULL;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    sb_init(&key);
    if (effect) sb_printf(&key, "%s\x01%s\x01", effect->stem, effect->stripped);
    if (fn) {
        text = csrc_func_text(fn);
        sb_printf(&key, "%02x\x01%s\x01%s", cid, fn->name, text);
    } else {
        sb_printf(&key, "%02x\x01\x01", cid);
    }
    if (smap_get(&cache, key.s, &hv)) {
        sb_free(&key);
        free(text);
        const StrMap *res = &((RrfCachedTables *)hv.p)->view;
        fast[slot].gen = gen; fast[slot].cid = cid; fast[slot].fn = fn; fast[slot].effect = effect;
        fast[slot].stripped = stripped_ptr; fast[slot].view = res;
        return res;
    }
    RrfCachedTables *cached = util_xmalloc(sizeof *cached);
    hit = &cached->view;
    smap_init(hit);
    smap_init(&cached->local);
    smap_init(&cached->effect);
    smap_init(&cached->integer);
    {
        size_t it = 0;
        const char *k;
        SmapVal v;
        while (smap_next(&ft->tables, &it, &k, &v)) {
            const RrfTableList *l = v.p;
            if (l->n == 1) smap_set(hit, k, smap_val_p(l->v[0]));
        }
    }
    const RrfEffectFileCache *ec = effect ? rrf_effect_file_cache(effect) : NULL;
    if (ec) {
        size_t it = 0; const char *k; SmapVal v;
        while (smap_next(&ec->tables, &it, &k, &v)) {
            const RrfTableList *l = v.p;
            if (l->n == 1) smap_set(hit, k, smap_val_p(l->v[0]));
        }
        it = 0;
        while (smap_next(&ec->anon_tables, &it, &k, &v)) {
            const RrfTableList *l = v.p;
            if (l->n == 1) smap_set(hit, k, smap_val_p(l->v[0]));
        }
    }
    if (fn) {
        char *stripped = csrc_strip_comments(text);
        size_t it = 0;
        const char *k;
        SmapVal v;
        if (ec) {
            StrMap own = rrf_typed_structs(stripped), merged;
            smap_init(&merged);
            while (smap_next(&ec->structs, &it, &k, &v)) smap_set(&merged, k, v);
            it = 0;
            while (smap_next(&own, &it, &k, &v)) smap_set(&merged, k, v);
            cached->local = rrf_typed_tables_in(stripped, &merged);
            cached->integer = rrf_anon_struct_tables(stripped);
            it = 0;
            while (smap_next(&cached->local, &it, &k, &v)) {
                const RrfTableList *l = v.p;
                smap_set(hit, k, smap_val_p(l->v[0]));
            }
            it = 0;
            while (smap_next(&cached->integer, &it, &k, &v)) {
                const RrfTableList *l = v.p;
                smap_set(hit, k, smap_val_p(l->v[0]));
            }
            smap_free(&merged);
            rrf_typed_structs_free(&own);
        } else {
            StrMap own = rrf_float_structs(stripped), merged;
            smap_init(&merged);
            while (smap_next(&ft->structs, &it, &k, &v)) smap_set(&merged, k, v);
            it = 0;
            while (smap_next(&own, &it, &k, &v)) smap_set(&merged, k, v);
            cached->local = rrf_tables_in(stripped, &merged);
            it = 0;
            while (smap_next(&cached->local, &it, &k, &v)) {
                const RrfTableList *l = v.p;
                smap_set(hit, k, smap_val_p(l->v[0]));
            }
            smap_free(&merged);
            rrf_structs_free(&own);
        }
        free(stripped);
    }
    smap_set(&cache, key.s, smap_val_p(cached));
    fast[slot].gen = gen; fast[slot].cid = cid; fast[slot].fn = fn; fast[slot].effect = effect;
    fast[slot].stripped = stripped_ptr; fast[slot].view = hit;
    sb_free(&key);
    free(text);
    return hit;
}

/* ---- the evaluator ---- */

typedef struct {
    RrMachine *m;
    CalcMap *vars;
    const CFunc *fn;
    const StrMap *tables;
} Fe;

static void fe_init(Fe *e, RrMachine *m, CalcMap *vars, const CFunc *fn)
{
    e->m = m;
    e->vars = vars;
    e->fn = fn;
    e->tables = rrf_float_tables(m, fn);
}

static bool corner_float_member(const RrExpr *n)
{
    if (!n) return false;
    if (n->kind == RX_MEM) {
        if (!strcmp(n->s, "scr_x")) return true;
        if (!strcmp(n->s, "x") && n->a && n->a->kind == RX_IDX &&
            n->a->a && n->a->a->kind == RX_MEM && !strcmp(n->a->a->s, "eye") &&
            n->a->a->a && n->a->a->a->kind == RX_ID && !strcmp(n->a->a->a->s, "scr_work"))
            return true;
    }
    if (corner_float_member(n->a) || corner_float_member(n->b) || corner_float_member(n->c))
        return true;
    for (size_t i = 0; i < n->n; i++)
        if (corner_float_member(n->items[i])) return true;
    return false;
}

static bool preview_trig_expr(const RrExpr *n)
{
    if (!n) return false;
    /* nlSin and nlCos, and nlArcTan( Float x ), which takes a float (src/lib/libnaomi/nlmath.c:86) */
    if (n->kind == RX_CALL && n->a && n->a->kind == RX_ID && n->n == 1 &&
        (!strcmp(n->a->s, "nlSin") || !strcmp(n->a->s, "nlCos") || !strcmp(n->a->s, "nlArcTan"))) return true;
    if (preview_trig_expr(n->a) || preview_trig_expr(n->b) || preview_trig_expr(n->c)) return true;
    for (size_t i = 0; i < n->n; i++) if (preview_trig_expr(n->items[i])) return true;
    return false;
}

/* A call of a header inline that returns the address of an element of its own Float struct table
 * (include/pl03_def.h:64-78 pl03_aim, src/shl03_00.c:212-213) */
static bool header_table_expr(int char_id, const RrExpr *n)
{
    if (!n) return false;
    if (n->kind == RX_CALL && n->a && n->a->kind == RX_ID && n->n == 1 &&
        rrf_header_inline_table(char_id, n->a->s)) return true;
    if (header_table_expr(char_id, n->a) || header_table_expr(char_id, n->b) || header_table_expr(char_id, n->c))
        return true;
    for (size_t i = 0; i < n->n; i++) if (header_table_expr(char_id, n->items[i])) return true;
    return false;
}

/* Screen edges are Float members, including when nested in an expression
 * with no other Float operand (e.g. the two-edge sum in fly_move). */
static bool camera_edge_expr(const RrExpr *n)
{
    if (!n) return false;
    if (n->kind==RX_MEM && n->a && n->a->kind==RX_ID &&
        !strcmp(n->a->s,"scr_work") &&
        (!strcmp(n->s,"scr_left") || !strcmp(n->s,"scr_right") ||
         !strcmp(n->s,"scr_top") || !strcmp(n->s,"scr_bottom"))) return true;
    if (camera_edge_expr(n->a) || camera_edge_expr(n->b) || camera_edge_expr(n->c)) return true;
    for (size_t i=0;i<n->n;i++) if (camera_edge_expr(n->items[i])) return true;
    return false;
}

static bool bee_float_member(const RrExpr *n)
{
    if (!n) return false;
    if (n->kind==RX_MEM && n->a && n->a->kind==RX_ID &&
        ((!strcmp(n->a->s,"scr_work") && !strcmp(n->s,"center_y")) ||
         (!strcmp(n->a->s,"lw") && (!strcmp(n->s,"wall_x") || !strcmp(n->s,"wall_y"))))) return true;
    if (bee_float_member(n->a) || bee_float_member(n->b) || bee_float_member(n->c)) return true;
    for(size_t i=0;i<n->n;i++) if(bee_float_member(n->items[i])) return true;
    return false;
}

/* src/scr.c:362-364,1451-1458, include/scr.h: Float members of scr_work readable by effect routines. */
static bool preview_scr_float_member(const RrExpr *n)
{
    if (!n) return false;
    if (n->kind == RX_MEM && n->a) {
        if (n->a->kind == RX_ID && !strcmp(n->a->s, "scr_work") &&
            (!strcmp(n->s, "scr_left") || !strcmp(n->s, "scr_right") ||
             !strcmp(n->s, "scr_top") || !strcmp(n->s, "scr_bottom") ||
             !strcmp(n->s, "center_y") || !strcmp(n->s, "stage_left") ||
             !strcmp(n->s, "stage_right") || !strcmp(n->s, "stage_top")))
            return true;
        if ((!strcmp(n->s, "x") || !strcmp(n->s, "y")) && n->a->kind == RX_IDX &&
            n->a->a && n->a->a->kind == RX_MEM && !strcmp(n->a->a->s, "eye") &&
            n->a->a->a && n->a->a->a->kind == RX_ID && !strcmp(n->a->a->a->s, "scr_work"))
            return true;
    }
    if (preview_scr_float_member(n->a) || preview_scr_float_member(n->b) || preview_scr_float_member(n->c))
        return true;
    for (size_t i = 0; i < n->n; i++)
        if (preview_scr_float_member(n->items[i])) return true;
    return false;
}

/* the tokens of one line: identifiers and numbers whole, the operators of two characters whole, else one character */
static size_t line_tokens(const char *s, char tok[][48], size_t cap)
{
    static const char *const two[] = {"++", "--", "+=", "-=", "*=", "/=", "==", "!=", "<=", ">=", "->", "&&", "||",
                                      "<<", ">>", "%=", "&=", "|=", "^="};
    size_t n = 0;
    while (*s && n < cap) {
        if (isspace((unsigned char)*s)) { s++; continue; }
        size_t k = 0;
        if (isalnum((unsigned char)*s) || *s == '_') {
            while ((isalnum((unsigned char)s[k]) || s[k] == '_' || s[k] == '.') && k < 47) k++;
        } else {
            k = 1;
            for (size_t i = 0; i < sizeof two / sizeof *two; i++)
                if (s[0] == two[i][0] && s[1] == two[i][1]) { k = 2; break; }
        }
        memcpy(tok[n], s, k);
        tok[n][k] = 0;
        n++;
        s += k;
    }
    return n;
}

/* *ID that names a file static: the function declares `Float *ID = &NAME ;` once, NAME is a static of the file and
 * not a local, and every other use of ID is a plain *ID (no move, index, write, call argument or address), so the
 * pointer never leaves NAME (src/shl35_01.c:8,81,96-98,110 xp = &shl35_01_x) */
static bool fe_static_alias(const Fe *e, const RrExpr *ptr, CalcSym *out)
{
    if (!e->m->preview || !e->fn || !ptr || ptr->kind != RX_ID || !ptr->s) return false;
    const char *id = ptr->s;
    CalcSym name = NULL;
    int decls = 0;
    char (*tok)[48] = util_xmalloc(256 * sizeof *tok);
    bool ok = true;
    for (size_t l = 0; l < e->fn->lines.n && ok; l++) {
        size_t n = line_tokens(e->fn->lines.v[l].text, tok, 256);
        if (n >= 256) { ok = false; break; }
        for (size_t i = 0; i < n && ok; i++) {
            if (strcmp(tok[i], id)) continue;
            if (i >= 2 && !strcmp(tok[i - 1], "*") && !strcmp(tok[i - 2], "Float") &&
                (i < 3 || !strcmp(tok[i - 3], "{") || !strcmp(tok[i - 3], ";")) && i + 4 < n &&
                !strcmp(tok[i + 1], "=") && !strcmp(tok[i + 2], "&") && !strcmp(tok[i + 4], ";")) {
                decls++;
                name = calc_sym(tok[i + 3]);
                i += 4;
                continue;
            }
            /* a '*' before a pointer is its dereference: C does not multiply by a pointer */
            bool deref = i >= 1 && !strcmp(tok[i - 1], "*");
            bool moved = i + 1 < n && (!strcmp(tok[i + 1], "++") || !strcmp(tok[i + 1], "--") ||
                                       !strcmp(tok[i + 1], "[") || !strcmp(tok[i + 1], "+=") ||
                                       !strcmp(tok[i + 1], "-="));
            if (!deref || moved) ok = false;
        }
    }
    free(tok);
    if (!ok || decls != 1 || !name || calc_map_get(e->vars, name, NULL) || !calc_map_get(e->m->statics, name, NULL))
        return false;
    *out = name;
    return true;
}

static bool static_alias_expr(const Fe *e, const RrExpr *n)
{
    CalcSym s;
    if (!n) return false;
    if (n->kind == RX_DEREF && fe_static_alias(e, n->a, &s)) return true;
    if (static_alias_expr(e, n->a) || static_alias_expr(e, n->b) || static_alias_expr(e, n->c)) return true;
    for (size_t i = 0; i < n->n; i++) if (static_alias_expr(e, n->items[i])) return true;
    return false;
}

static bool fe_floaty(const Fe *e, const RrExpr *n)
{
    if (e->m->preview && static_alias_expr(e, n)) return true;
    if (e->m->preview && e->m->fx && e->m->fx->cur_file && preview_scr_float_member(n)) return true;
    if (rrf_own_vec3_member(n, e->vars)) return true;
    if (n && n->kind == RX_MEM && n->a && n->a->kind == RX_ID && e->m->preview && e->m->fx && e->m->fx->cur_file) {
        /* a VEC3 member of the file's own struct, or one axis of it ("aim_pos.y"), through a file static
         * (src/shl16_01.c:40,110-111,181 shl16_01_lw->aim_pos) */
        CalcVal b;
        CalcSym vbase;
        int vaxis;
        if (routine_run_ev(e->m, n->a, e->vars, e->fn, &b) == RS_OK &&
            (own_vec3(e->m, b, n->s) || own_vec3_axis_name(e->m, b, n->s, &vbase, &vaxis)))
            return true;
    }
    if (e->m->preview_dynamic_camera && camera_edge_expr(n)) return true;
    if(e->m->bee && bee_float_member(n)) return true;
    if (e->m->preview && e->m->data->char_id == 0x30 && e->m->fx && e->m->fx->cur_file &&
        !strcmp(e->m->fx->cur_file->stem,"shl30_01") && coil_float_expr(n)) return true;
    /* shl30_03.c: lw->ofs[i].x|y are the Float offsets of the effect's obj_mtx overlay. */
    if (n && n->kind == RX_MEM && e->m->preview && e->m->fx && e->m->fx->cur_file &&
        !strcmp(e->m->fx->cur_file->stem, "shl30_03") && (!strcmp(n->s, "x") || !strcmp(n->s, "y")) &&
        n->a && n->a->kind == RX_IDX && n->a->a && n->a->a->kind == RX_MEM && !strcmp(n->a->a->s, "ofs"))
        return true;
    if (n && n->kind==RX_MEM && n->a && n->a->kind==RX_ID &&
        !strcmp(n->a->s,"bg") && e->m->preview_corner_whiff &&
        e->m->data->char_id==0x0c && e->m->entry && !strcmp(e->m->entry,"sp_maximum") &&
        e->fn && (!strcmp(e->fn->name,"maximum_y_ck") || !strcmp(e->fn->name,"maximum_x_ck")) &&
        (!strcmp(n->s,"scr_left") || !strcmp(n->s,"scr_right") ||
         !strcmp(n->s,"scr_top") || !strcmp(n->s,"scr_bottom"))) return true;
    if (n && n->kind == RX_MEM && n->a && n->a->kind == RX_ID &&
        !strcmp(n->a->s,"scr_work") && e->m->preview_corner_whiff &&
        (!strcmp(n->s,"scr_left") || !strcmp(n->s,"scr_right") || !strcmp(n->s,"scr_top") ||
         (e->m->preview_dynamic_camera && !strcmp(n->s,"scr_bottom")) ||
         (e->m->data->char_id == 0x0b && (!strcmp(n->s,"stage_left") || !strcmp(n->s,"stage_right")))) &&
        (e->m->data->char_id == 0x13 || e->m->data->char_id == 0x0b ||
         (e->m->data->char_id == 0x0c && e->m->entry && !strcmp(e->m->entry,"sp_maximum")) ||
         (e->m->data->char_id == 0x04 && e->m->entry && !strcmp(e->m->entry,"sp_illusion")) ||
         (e->m->data->char_id == 0x14 && e->m->entry && !strcmp(e->m->entry,"sp_wall")) ||
         (e->m->data->char_id == 0x2b && e->m->fx && e->m->fx->cur_file &&
          !strcmp(e->m->fx->cur_file->stem,"shl2b_00")) ||
         (e->m->data->char_id == 0x3a && e->m->fx && e->m->fx->cur_file &&
          !strcmp(e->m->fx->cur_file->stem,"shl3a_01")) ||
         (e->m->data->char_id == 0x34 && e->m->fx && e->m->fx->cur_file &&
          !strcmp(e->m->fx->cur_file->stem,"shl34_00")) ||
         ((e->m->data->char_id == 0x07 || e->m->preview_drill_cmd) && e->m->fx && e->m->fx->cur_file &&
          !strcmp(e->m->fx->cur_file->stem,"dm00_01")))) return true;
    return rrf_touches_float(n, e->vars, e->tables) ||
        (e->m->preview && preview_trig_expr(n)) ||
        (e->m->preview && header_table_expr(e->m->data->char_id, n)) ||
        (e->m->preview_corner_whiff && (e->m->data->char_id == 0x16 || e->m->data->char_id == 0x05 ||
          e->m->data->char_id == 0x26 || e->m->data->char_id == 0x11 ||
          (e->m->data->char_id == 0x14 && e->m->entry && !strcmp(e->m->entry,"sp_wall")) ||
          (e->m->data->char_id == 0x28 && e->m->entry && (!strcmp(e->m->entry,"sp_strike") || !strcmp(e->m->entry,"sp_escape") || !strcmp(e->m->entry,"sp_explosion"))) ||
          (e->m->data->char_id == 0x20 && e->m->entry && !strcmp(e->m->entry,"help_main") &&
           e->m->fx && e->m->fx->cur_file && !strcmp(e->m->fx->cur_file->stem,"shl20_01"))) && corner_float_member(n)) ||
        (e->m->bee && corner_float_member(n));
}

static RrStatus fe_ev(Fe *e, const RrExpr *n, CalcVal *out);
static RrStatus fe_store(Fe *e, const RrExpr *lhs, CalcVal v, CalcVal *out);

RrStatus rrf_table_value(RrMachine *m, RrfTable *t, int64_t i, CalcVal *out)
{
    CalcVal v;
    const RrExpr *tree;
    RrStatus st;
    Fe e;
    CalcMap *vars;
    if (!(i >= 0 && i < (int64_t)t->items.n)) return rr_unknown("an index past the end of the float table %s: %lld of %zu", t->name, (long long)i, t->items.n);
    if (t->values && calc_intmap_get(t->values, i, &v) && v.kind != CV_NONE) {
        *out = v;
        return RS_OK;
    }
    if ((st = routine_run_parse_expr(t->items.v[i], &tree)) != RS_OK) return st;
    vars = calc_map_new();
    fe_init(&e, m, vars, NULL);
    st = fe_ev(&e, tree, &v);
    calc_map_free(vars);
    if (st != RS_OK) return st;
    if (!routine_run_is_num(v)) return rr_unknown("an item of the float table %s the run does not read", t->name);
    if (t->has_members && t->member_types && t->members.n) {
        RrfMemberType mt = (RrfMemberType)t->member_types[(size_t)(i % (int64_t)t->members.n)];
        if (mt == RRF_MT_FLOAT) {
            if ((st = to_f32_val(v, &v)) != RS_OK) return st;
        } else {
            int bits = (mt == RRF_MT_S8 || mt == RRF_MT_U8) ? 8 : (mt == RRF_MT_S16 || mt == RRF_MT_U16) ? 16 : 32;
            bool is_signed = (mt == RRF_MT_S8 || mt == RRF_MT_S16 || mt == RRF_MT_S32);
            if (v.kind != CV_INT) return rr_unknown("noninteger member initializer in %s", t->name);
            v = calc_int(routine_run_wrap(v.u.i, bits, is_signed));
            if (!strcmp(t->name, "shl04_05_move_tbl") && t->members.n == 7 && i % 7 == 6 && !v.u.i)
                return rr_unknown("zero Pharaoh Illusion movement duration");
        }
    } else if (t->integer_bits) {
        if (v.kind != CV_INT) return rr_unknown("noninteger member initializer in %s",t->name);
        v = calc_int(routine_run_wrap(v.u.i, t->integer_bits, true));
    } else if ((st = to_f32_val(v, &v)) != RS_OK) return st;
    if (!t->values) t->values = calc_intmap_new();
    calc_intmap_set(t->values, i, v);
    *out = v;
    return RS_OK;
}

static RrfTable *tab_of(const RrfRef *r) { return (RrfTable *)r->tab; }

static void local_table_cleanup(void *p)
{
    StrMap *tables = p;
    rrf_tables_free(tables);
    free(tables);
}

/* Only constant, read-only automatic arrays are modeled. Allocate each
 * declaration independently, evaluate all elements at entry, and refuse
 * mutation and pointer escape instead of sharing mutable process caches. */
static bool local_float_constant(const RrExpr *n)
{
    if (n->kind == RX_NUM || n->kind == RX_FLT) return true;
    if (n->kind == RX_UN && (!strcmp(n->s, "-") || !strcmp(n->s, "+")))
        return local_float_constant(n->a);
    return n->kind == RX_CALL && n->a->kind == RX_ID && n->n == 1 &&
        (!strcmp(n->a->s, "DOT_X") || !strcmp(n->a->s, "DOT_Y")) &&
        local_float_constant(n->items[0]);
}

RrStatus rrf_preview_local_table(RrMachine *m, const char *text, CalcMap *vars)
{
    StrMap empty, *tables = util_xmalloc(sizeof *tables);
    SmapVal v;
    const char *key;
    size_t it = 0;
    RrStatus st = RS_OK;
    smap_init(&empty);
    *tables = rrf_tables_in(text, &empty);
    smap_free(&empty);
    calc_arena_on_free(m->arena, local_table_cleanup, tables);
    if (!smap_next(tables, &it, &key, &v)) return rr_unknown("invalid automatic float initializer");
    RrfTableList *list = v.p;
    RrfTable *t = list->v[0];
    if (list->n != 1 || smap_next(tables, &it, &key, &v) || t->ndims < 1 || t->has_members)
        return rr_unknown("unsupported automatic float declaration");
    for (size_t i = 0; i < t->items.n; ++i) {
        const RrExpr *n;
        CalcVal value;
        if ((st = routine_run_parse_expr(t->items.v[i], &n)) != RS_OK) return st;
        if (!local_float_constant(n)) return rr_unknown("nonconstant automatic float initializer");
        if ((st = rrf_table_value(m, t, (int64_t)i, &value)) != RS_OK) return st;
    }
    t->automatic_readonly = true;
    calc_map_set(vars, t->name, rrf_table_arr(m->arena, t));
    return RS_OK;
}

RrStatus rrf_struct_member(RrMachine *m, const RrfRef *s, const char *name, CalcVal *out)
{
    const RrfTable *t = s->tab;
    if (t->has_members)
        for (size_t k = 0; k < t->members.n; k++)
            if (!strcmp(t->members.v[k], name)) return rrf_table_value(m, tab_of(s), util_add(s->off, (int64_t)k), out);
    return rr_unknown("no member %s in the table %s", name, t->name);
}

RrStatus rrf_element(RrMachine *m, RrfTable *t, int64_t off, CalcVal *out)
{
    if (t->has_members) {
        if (!(off >= 0 && off < (int64_t)t->items.n)) return rr_unknown("an index past the end of the float table %s: %lld of %zu", t->name, (long long)off, t->items.n);
        *out = rrf_val_fstruct(rrf_ref_new(m->arena, t, off, 0, NULL));
        return RS_OK;
    }
    return rrf_table_value(m, t, off, out);
}

static RrStatus fe_int(CalcVal i, int64_t *out)
{
    if (i.kind != CV_INT) return rr_unknown("a float table index the run does not hold");
    *out = i.u.i;
    return RS_OK;
}

static void flocal_cleanup(void *p) { calc_intmap_free(p); }

/* _local_array: *is false where the node is not an index into a float variable of the routine */
static RrStatus fe_local_array(Fe *e, const RrExpr *n, bool *is, RrfLocalArr **arr, int64_t *idx)
{
    const CalcSet *fv = rrf_float_vars(e->vars);
    CalcVal cur = calc_none(), iv;
    RrStatus st;
    *is = false;
    if (n->a->kind != RX_ID || !fv || !calc_set_has(fv, n->a->s)) return RS_OK;
    calc_map_get(e->vars, n->a->s, &cur);
    if (cur.kind == CV_NONE) {
        RrfLocalArr *a = calc_arena_alloc(e->m->arena, sizeof *a);
        a->items = calc_intmap_new();
        calc_arena_on_free(e->m->arena, flocal_cleanup, a->items);
        cur.kind = CV_FLOCAL;
        cur.u.farr = a;
        calc_map_set(e->vars, n->a->s, cur);
    }
    if (cur.kind != CV_FLOCAL) return rr_unknown("an index into the float variable %s", n->a->s);
    if ((st = fe_ev(e, n->b, &iv)) != RS_OK) return st;
    if ((st = fe_int(iv, idx)) != RS_OK) return st;
    *arr = cur.u.farr;
    *is = true;
    return RS_OK;
}

/* Check before arithmetic: don't overflow on hostile edited offsets, and
 * don't let a pointer leave its bounds (for a row of a static table, the
 * whole table: rrf_decay). Strict timing retains its legacy semantics. */
static RrStatus fe_move_pointer(RrMachine *m, const RrfRef *p, int64_t k, bool subtract, CalcVal *out)
{
    if (m->preview) {
        int64_t stride = rrf_stride(p->tab);
        if (subtract && k == INT64_MIN) return rr_unknown("float pointer offset overflow");
        if (subtract) k = -k;
        if (stride <= 0 || p->off < p->lower || p->off > p->upper ||
            k < (p->lower - p->off) / stride || k > (p->upper - p->off) / stride)
            return rr_unknown("float pointer outside its array bounds");
        *out = rrf_moved(m->arena, p, k);
    } else {
        *out = rrf_moved(m->arena, p, subtract ? util_sub(0, k) : k);
    }
    return RS_OK;
}

static RrStatus fe_pointer_element(RrMachine *m, const RrfRef *p, CalcVal *out)
{
    if (m->preview && (p->off < p->lower || p->off >= p->upper))
        return rr_unknown("dereference outside float array bounds");
    return rrf_element(m, tab_of(p), p->off, out);
}

static RrStatus fe_index(Fe *e, CalcVal base, CalcVal iv, CalcVal *out)
{
    if (rr_lw_ptr(base)) return rr_lw_ptr_load(e->m, base, iv, out); /* src/pls00_01.c:62-64 ofs_p[k] */
    int64_t i = 0;
    RrStatus st = fe_int(iv, &i);
    if (st != RS_OK) return st;
    if (e->m->preview && rr_own_view(base)) return rr_own_view_move(e->m, base, i, out); /* src/shl2d_02.c:155 rec[1] */
    if (base.kind == CV_SCRATCH && base.u.scratch->vec_array[0]) {
        if (i < 0 || i >= 2) return rr_unknown("automatic vector index out of bounds");
        *out = routine_run_val_scratch(base.u.scratch->vec_array[i]);
        return RS_OK;
    }
    if (base.kind == CV_FARR) {
        const RrfRef *r = base.u.fref;
        int64_t inner = 1, off;
        /* Rogue's standing heavy kick has frames whose type is 8 and 16, past the five entries of her
         * local step_tbl (src/s_pl0a.c:674,684, "Steps of the lengths the animation picks"). The source
         * reads memory beyond the object, whose content the repository does not hold: the step distance
         * stays an unheld value (never a guess), and anything that later branches on the position
         * refuses as usual. Only that routine, that table and a small overrun are covered. */
        if (e->m->preview && e->m->data->char_id == 0x0a && e->fn && !strcmp(e->fn->name, "nml_move_steps") &&
            r->tab_name && !strcmp(r->tab_name, "step_tbl") && r->ndims == 1 && r->off == 0 && i >= r->dims[0] && i < 64) {
            *out = calc_none();
            return RS_OK;
        }
        if (!(i >= 0 && i < r->dims[0]))
            return rr_unknown("an index past the end of the float table %s: %lld of %lld", r->tab_name, (long long)i, (long long)r->dims[0]);
        for (int d = 1; d < r->ndims; d++) inner = util_mul(inner, r->dims[d]);
        off = util_add(r->off, util_mul(util_mul(i, inner), rrf_stride(r->tab)));
        if (r->ndims > 1) {
            *out = rrf_val_farr(rrf_ref_new(e->m->arena, r->tab, off, r->ndims - 1, r->dims + 1));
            return RS_OK;
        }
        return rrf_element(e->m, tab_of(r), off, out);
    }
    if (base.kind == CV_FPTR) {
        CalcVal p;
        if ((st = fe_move_pointer(e->m, base.u.fref, i, false, &p)) != RS_OK) return st;
        return fe_pointer_element(e->m, p.u.fref, out);
    }
    return rr_unknown("a float index into something that is not a table");
}

static bool fe_product(const Fe *e, const RrExpr *n) { return n && n->kind == RX_BIN && !strcmp(n->s, "*") && fe_floaty(e, n); }

static bool fe_fused(const Fe *e)
{
    char stem[16];
    const CalcSet *names;
    if (!e->fn) return false;
    snprintf(stem, sizeof stem, "s_pl%02x", (int)e->m->data->char_id);
    names = rrf_fmac_routines(stem);
    return calc_set_has(names, calc_sym("*")) || calc_set_has(names, calc_sym(e->fn->name));
}

static RrStatus fused_err(const Fe *e)
{
    return rr_unknown("a float sum with a product in %s, a routine with an FMAC site (ports/port/data/fmac_dc.tsv)", e->fn->name);
}

/* The listed DC FMAC sites in taiyou_move/taiyou_end are exactly the
 * two scale sums (ports/port/data/fmac_dc.tsv, generated fmac/s_pl15.c).
 * Match their operand structure as well as the function name. */
static bool preview_taiyou_fmac(const Fe *e, const RrExpr *n)
{
    if (!e->m->preview || e->m->data->char_id != 0x15 || !e->fn ||
        (strcmp(e->fn->name,"taiyou_move") && strcmp(e->fn->name,"taiyou_end"))) return false;
    const RrExpr *a=n->a, *b=n->b;
    return a && a->kind==RX_MEM &&
        (!strcmp(a->s,"pl_scale.x") || !strcmp(a->s,"pl_scale.y")) &&
        b && b->kind==RX_BIN && !strcmp(b->s,"*") &&
        b->a && b->a->kind==RX_BIN && !strcmp(b->a->s,"/") &&
        b->a->a && b->a->a->kind==RX_MEM && !strcmp(b->a->a->s,"acc.y") &&
        b->a->b && b->a->b->kind==RX_MEM && !strcmp(b->a->b->s,"acc.x") &&
        b->b && b->b->kind==RX_FLT && !strcmp(b->b->s,"1.0f");
}

static RrStatus fe_bin(Fe *e, const RrExpr *n, CalcVal *out)
{
    const char *op = n->s;
    CalcVal a, b;
    RrStatus st;
    bool t;
    if (!strcmp(op, "&&") || !strcmp(op, "||")) {
        if ((st = fe_ev(e, n->a, &a)) != RS_OK || (st = routine_run_truth(a, rr_logic_what(n, true), &t)) != RS_OK) return st;
        if (!strcmp(op, "&&") ? !t : t) {
            *out = calc_int(t ? 1 : 0);
            return RS_OK;
        }
        if ((st = fe_ev(e, n->b, &b)) != RS_OK) return st;
        if ((st = routine_run_truth(b, rr_logic_what(n, false), &t)) != RS_OK) return st;
        *out = calc_int(t ? 1 : 0);
        return RS_OK;
    }
    if (!strcmp(op, "+") && (fe_product(e, n->a) || fe_product(e, n->b)) && fe_fused(e)) {
        /* Exact DC FMAC sites in s_pl31.c:1419-1420. The target
         * position must be known; no host double rounding. */
        const RrExpr *p=n->a, *q=n->b;
        /* s_pl0c.c:2474-2475: the two left-product FMAC sites listed
         * in fmac_dc.tsv. Evaluate the complete preceding speed chain
         * before fusing its last scale with the matching acceleration. */
        if (e->m->preview_corner_whiff && e->m->data->char_id==0x0c &&
            e->m->entry && !strcmp(e->m->entry,"sp_maximum") &&
            e->fn && !strcmp(e->fn->name,"maximum_spd_set") &&
            p && p->kind==RX_BIN && !strcmp(p->s,"*") &&
            p->b && p->b->kind==RX_FLT && q && q->kind==RX_MEM &&
            q->a && q->a->kind==RX_ID && !strcmp(q->a->s,"pl_w") &&
            ((!strcmp(q->s,"acc.x") && !strcmp(p->b->s,"1.6666666f")) ||
             (!strcmp(q->s,"acc.y") && !strcmp(p->b->s,"2.142857f")))) {
            CalcVal x,y,z,xf,yf,zf;
            if ((st=fe_ev(e,p->a,&x))!=RS_OK || (st=fe_ev(e,p->b,&y))!=RS_OK ||
                (st=fe_ev(e,q,&z))!=RS_OK) return st;
            if (x.kind==CV_NONE || y.kind==CV_NONE || z.kind==CV_NONE) return fused_err(e);
            if ((st=rrf_num(x))!=RS_OK || (st=rrf_num(y))!=RS_OK || (st=rrf_num(z))!=RS_OK ||
                (st=to_f32_val(x,&xf))!=RS_OK || (st=to_f32_val(y,&yf))!=RS_OK ||
                (st=to_f32_val(z,&zf))!=RS_OK) return st;
            float f=fmaf(xf.u.f,yf.u.f,zf.u.f);
            if (!isfinite(f)) return rr_unknown("nonfinite Maximum Spider FMAC");
            *out=calc_f32(f);
            return RS_OK;
        }
        /* s_pl04.c:1719-1720, sole fly_move FMAC in fmac_dc.tsv:
         * the sine times 10 plus the already evaluated height error. */
        if (e->m->preview_corner_whiff && e->m->data->char_id==0x04 &&
            e->m->entry && !strcmp(e->m->entry,"sp_illusion") &&
            e->fn && !strcmp(e->fn->name,"fly_move") &&
            q && q->kind==RX_BIN && !strcmp(q->s,"*") &&
            q->a && q->a->kind==RX_CALL && q->a->a && q->a->a->kind==RX_ID &&
            !strcmp(q->a->a->s,"nlSin") && q->a->n==1 &&
            q->b && q->b->kind==RX_FLT && !strcmp(q->b->s,"10.0f") &&
            p && p->kind==RX_BIN && !strcmp(p->s,"-") &&
            p->b && p->b->kind==RX_MEM && !strcmp(p->b->s,"pos.y")) {
            CalcVal x,y,z;
            if ((st=fe_ev(e,q->a,&x))!=RS_OK || (st=fe_ev(e,q->b,&y))!=RS_OK ||
                (st=fe_ev(e,p,&z))!=RS_OK) return st;
            CalcVal xf,yf,zf;
            if (x.kind==CV_NONE || y.kind==CV_NONE || z.kind==CV_NONE)
                return rr_unknown("Pharaoh Illusion FMAC operands unknown: sine=%d scale=%d height=%d",x.kind,y.kind,z.kind);
            if ((st=rrf_num(x))!=RS_OK || (st=rrf_num(y))!=RS_OK || (st=rrf_num(z))!=RS_OK ||
                (st=to_f32_val(x,&xf))!=RS_OK || (st=to_f32_val(y,&yf))!=RS_OK ||
                (st=to_f32_val(z,&zf))!=RS_OK) return st;
            float f=fmaf(xf.u.f,yf.u.f,zf.u.f);
            if (!isfinite(f)) return rr_unknown("nonfinite Pharaoh Illusion FMAC");
            *out=calc_f32(f);
            return RS_OK;
        }
        if (e->m->preview_corner_whiff && e->m->data->char_id==0x31 &&
            e->fn && !strcmp(e->fn->name,"tele_wait") &&
            p && p->kind==RX_BIN && !strcmp(p->s,"*") &&
            p->b && p->b->kind==RX_CALL && p->b->a && p->b->a->kind==RX_ID &&
            p->b->n==1 && p->b->items[0]->kind==RX_FLT &&
            !strcmp(p->b->items[0]->s,"1.0f") &&
            q && q->kind==RX_MEM && q->a && q->a->kind==RX_MEM &&
            !strcmp(q->a->s,"target_w") &&
            ((!strcmp(p->b->a->s,"DOT_X") && !strcmp(q->s,"pos.x")) ||
             (!strcmp(p->b->a->s,"DOT_Y") && !strcmp(q->s,"pos.y")))) {
            CalcVal x,y,z,xf,yf,zf;
            if ((st=fe_ev(e,p->a,&x))!=RS_OK || (st=fe_ev(e,p->b,&y))!=RS_OK ||
                (st=fe_ev(e,q,&z))!=RS_OK) return st;
            if (x.kind==CV_NONE || y.kind==CV_NONE || z.kind==CV_NONE) return fused_err(e);
            if ((st=rrf_num(x))!=RS_OK || (st=rrf_num(y))!=RS_OK || (st=rrf_num(z))!=RS_OK ||
                (st=to_f32_val(x,&xf))!=RS_OK || (st=to_f32_val(y,&yf))!=RS_OK ||
                (st=to_f32_val(z,&zf))!=RS_OK) return st;
            float f=fmaf(xf.u.f,yf.u.f,zf.u.f);
            if (!isfinite(f)) return rr_unknown("nonfinite teleport FMAC");
            *out=calc_f32(f);
            return RS_OK;
        }
        if (!preview_taiyou_fmac(e,n)) return fused_err(e);
        /* Multiplication by exactly 1.0f cannot introduce another
         * rounding for finite Float operands; evaluating the divided
         * product then adding is identical to the selected FMAC. */
    }
    if ((st = fe_ev(e, n->a, &a)) != RS_OK || (st = fe_ev(e, n->b, &b)) != RS_OK) return st;
    if (a.kind == CV_FARR && (st = rrf_decay(e->m->arena, a.u.fref, &a)) != RS_OK) return st;
    if (a.kind == CV_FPTR && (!strcmp(op, "+") || !strcmp(op, "-")) && b.kind == CV_INT) {
        return fe_move_pointer(e->m, a.u.fref, b.u.i, op[0] == '-', out);
    }
    if (!is_flt(a) && !is_flt(b)) {
        /* shinkuu_shot tests its beam constructor's returned pointer
         * against zero. Float arguments do not make that a float result. */
        if (e->m->preview && e->m->data->char_id == 0x00 &&
            !strcmp(e->fn->name, "shinkuu_shot") && !strcmp(op, "==") &&
            a.kind == CV_WORK && b.kind == CV_INT && b.u.i == 0) {
            *out = calc_int(0);
            return RS_OK;
        }
        if (a.kind == CV_NONE || b.kind == CV_NONE) {
            *out = calc_none();
            return RS_OK;
        }
        if (a.kind != CV_INT || b.kind != CV_INT) return rr_unknown("a float operation the run does not read (%s)", op);
        return core_bin(e->m, op, a.u.i, b.u.i, out);
    }
    if (!strcmp(op, "==") || !strcmp(op, "!=") || !strcmp(op, "<") || !strcmp(op, ">") || !strcmp(op, "<=") || !strcmp(op, ">="))
        return rrf_compare(op, a, b, out);
    if (!strcmp(op, "+") || !strcmp(op, "-") || !strcmp(op, "*") || !strcmp(op, "/")) return rrf_arith(op, a, b, out);
    return rr_unknown("a float operation the run does not read (%s)", op);
}

/* src/lib/libnaomi/nlmath.c:86-127. Angles are unsigned 16-bit turns.
 * Follow its single-precision continued fraction and quadrant selection. */
static int preview_arctan(float x)
{
    const float two_pi = 6.2831855f;
    float a = fabsf(x) <= 1.0f ? x : 1.0f / x;
    float t = 0.0f;
    for (int n = 13; n >= 1; n--)
        t = (float)n * (float)n * a * a / ((float)(n * 2) + t + 1.0f);
    a = a / (t + 1.0f);
    int n = (int)((a + two_pi) * 65536.0f / two_pi + 0.5f) & 0xffff;
    if (x > 1.0f) return (0x4000 - n) & 0xffff;
    if (x < -1.0f) return (0xc000 - n) & 0xffff;
    return n;
}

static int preview_arctan2(float y, float x)
{
    if (x >= y) {
        if (x >= -y) return x == 0.0f ? 0 : preview_arctan(y / x);
        return y == 0.0f ? 0xc000 : (0xc000 - preview_arctan(x / y)) & 0xffff;
    }
    if (x >= -y) return y == 0.0f ? 0x4000 : (0x4000 - preview_arctan(x / y)) & 0xffff;
    return x == 0.0f ? 0x8000 : (preview_arctan(y / x) + 0x8000) & 0xffff;
}

/* src/lib/libnaomi/nlmath.c:136-143,417-434. Execute its actual
 * continued fraction instead of substituting the host sine library. */
float rrf_preview_nlsin(uint16_t angle)
{
    float h=(float)angle*6.2831855f/65536.0f/2.0f;
    int n=(int)(h/1.5707964f+0.5f);
    h=h-(float)n*1.5707964f;
    float h2=h*h,t=0.0f;
    for (int k=11;k>=3;k-=2) t=h2/((float)k-t);
    h=h/(1.0f-t);
    float s=h*2.0f/(h*h+1.0f);
    return n&1 ? -s : s;
}

/* src/o_sub1.c:223-232 dir_move: moves work along its direction (32 steps/circle) without acceleration. */
RrStatus rrf_preview_dir_move(RrMachine *m, CalcVal fighter, CalcVal speed)
{
    RrStatus st;
    bool fx_work = m->preview && m->fx && m->fx->cur_file && fighter.kind == CV_WORK &&
        fighter.u.work->fx && fighter.u.work->fx->linked;
    if (fighter.kind != CV_WORK || (fighter.u.work != m->fighter && !fx_work) ||
        speed.kind != CV_INT)
        return rr_unknown("unknown dir_move arguments");
    int64_t spd16 = routine_run_wrap(speed.u.i, 16, true);
    RrWork *w=fighter.u.work;
    CalcVal dir = routine_run_work_get(w, calc_sym("dir"));
    CalcVal px = rrf_fget(m, w, "pos.x");
    CalcVal py = rrf_fget(m, w, "pos.y");
    if (calc_set_has(w->poisoned, calc_sym("dir")) ||
        dir.kind != CV_INT ||
        px.kind != CV_F32 || py.kind != CV_F32)
        return rr_unknown("unknown dir_move direction or position");
    uint16_t ang = (uint16_t)(((40 - dir.u.i) & 31) << 11);
    int c = ang;
    if (c > 0x8000) c = 0x10000 - c;
    float s = (float)spd16 * 256.0f;
    float nx = px.u.f + s * rrf_preview_nlsin((uint16_t)(0x4000 - c)) * 1000.0f / 100000.0f / 256.0f * 1.6666666f;
    float ny = py.u.f + s * rrf_preview_nlsin(ang) * 1000.0f / 125000.0f / 256.0f * 2.142857f;
    if ((st = rrf_fset(m, w, "pos.x", calc_f32(nx))) != RS_OK) return st;
    return rrf_fset(m, w, "pos.y", calc_f32(ny));
}

static RrStatus fe_call(Fe *e, const RrExpr *n, CalcVal *out)
{
    RrMachine *m = e->m;
    const RrExpr *callee = n->a;
    const char *name;
    RrStatus st = RS_OK;
    if (callee->kind != RX_ID) return rr_unknown("a call through a pointer with a float argument");
    name = callee->s;
    bool web_aim = m->preview && m->data->char_id==0x0c && e->fn && !strcmp(e->fn->name,"pls0c_04_aim");
    bool optic_aim = m->preview_corner_whiff && m->data->char_id==0x06 && e->fn && !strcmp(e->fn->name,"super_start");
    bool soul_aim = m->preview && m->data->char_id==0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
        e->fn && !strcmp(e->fn->name,"shl36_04_init");
    bool grav_aim=m->preview && m->grav && m->data->char_id==0x2c && e->fn && !strcmp(e->fn->name,"shl2c_03_start");
    /* shl2c_03_hold aims between its own two VEC3 elements (src/shl2c_03.c:225): the optic-style operand branch. */
    bool grav_hold=m->preview && m->grav && m->data->char_id==0x2c && e->fn && !strcmp(e->fn->name,"shl2c_03_hold");
    bool bee_aim=m->bee && e->fn && !strcmp(e->fn->name,"killerbee_dir_ck");
    bool maximum_aim = m->preview_corner_whiff && m->data->char_id==0x0c &&
        m->entry && !strcmp(m->entry,"sp_maximum") && e->fn &&
        !strcmp(e->fn->name,"maximum_dir_get");
    if ((web_aim || optic_aim || soul_aim || grav_aim || grav_hold || bee_aim || maximum_aim) &&
        !strcmp(name,"caldir_pos_256") && n->n==2) {
        const RrExpr *from=n->items[0], *to=n->items[1];
        CalcVal hand, target;
        if (from->kind!=RX_ADDR || to->kind!=RX_ADDR) return rr_unknown("unreviewed angle operands");
        if (web_aim) {
            if (from->a->kind!=RX_ID || to->a->kind!=RX_MEM || strcmp(to->a->s,"pos"))
                return rr_unknown("unreviewed swing aim operands");
            if ((st=fe_ev(e,from->a,&hand))!=RS_OK || (st=fe_ev(e,to->a->a,&target))!=RS_OK) return st;
            if (target.kind!=CV_WORK || !target.u.work->fx || strcmp(target.u.work->fx->stem,"pls0c_04"))
                return rr_unknown("unknown swing aim target");
        } else if (grav_aim) {
            if (from->a->kind!=RX_MEM || strcmp(from->a->s,"pos") || to->a->kind!=RX_ID || strcmp(to->a->s,"v"))
                return rr_unknown("unreviewed Hyper Grav aim operands");
            if ((st=fe_ev(e,from->a->a,&hand))!=RS_OK || (st=fe_ev(e,to->a,&target))!=RS_OK) return st;
            if (hand.kind!=CV_WORK || hand.u.work!=m->fighter || target.kind!=CV_SCRATCH || !target.u.scratch->vector)
                return rr_unknown("unknown Hyper Grav aim operands");
        } else if (bee_aim) {
            if (from->a->kind!=RX_MEM || strcmp(from->a->s,"pos") ||
                from->a->a->kind!=RX_ID || strcmp(from->a->a->s,"pl_w") ||
                to->a->kind!=RX_ID || strcmp(to->a->s,"pos"))
                return rr_unknown("unreviewed Killer Bee aim operands");
            if ((st=fe_ev(e,from->a,&hand))!=RS_OK || (st=fe_ev(e,to->a,&target))!=RS_OK) return st;
            if (target.kind!=CV_SCRATCH || !target.u.scratch->vector) return rr_unknown("unknown Killer Bee target vector");
        } else if (soul_aim) {
            if (from->a->kind!=RX_MEM || strcmp(from->a->s,"pos") ||
                to->a->kind!=RX_ID || strcmp(to->a->s,"v"))
                return rr_unknown("unreviewed Soul Gem aim operands");
            if ((st=fe_ev(e,from->a,&hand))!=RS_OK || (st=fe_ev(e,to->a,&target))!=RS_OK) return st;
            if (target.kind!=CV_SCRATCH || !target.u.scratch->vector) return rr_unknown("unknown Soul Gem target vector");
        } else if (maximum_aim) {
            /* s_pl0c.c:2484-2491: both operands are the local vector copies. */
            if (from->a->kind!=RX_ID || to->a->kind!=RX_ID ||
                strcmp(from->a->s,"pos") || strcmp(to->a->s,"em_pos"))
                return rr_unknown("unreviewed Maximum Spider aim operands");
            if ((st=fe_ev(e,from->a,&hand))!=RS_OK || (st=fe_ev(e,to->a,&target))!=RS_OK) return st;
            if (target.kind!=CV_SCRATCH || !target.u.scratch->vector)
                return rr_unknown("unknown Maximum Spider aim target");
        } else {
            if (from->a->kind!=RX_IDX || to->a->kind!=RX_IDX) return rr_unknown("unreviewed optic aim operands");
            if ((st=fe_ev(e,from->a,&hand))!=RS_OK || (st=fe_ev(e,to->a,&target))!=RS_OK) return st;
            if (target.kind!=CV_SCRATCH || !target.u.scratch->vector) return rr_unknown("unknown optic aim target");
        }
        if (!grav_aim && (hand.kind!=CV_SCRATCH || !hand.u.scratch->vector)) return rr_unknown("unknown aim origin");
        CalcVal hx=grav_aim ? rrf_fget(m,m->fighter,"pos.x") : hand.u.scratch->xyz[0];
        CalcVal hy=grav_aim ? rrf_fget(m,m->fighter,"pos.y") : hand.u.scratch->xyz[1];
        CalcVal tx=web_aim ? rrf_fget(m,target.u.work,"pos.x") : target.u.scratch->xyz[0];
        CalcVal ty=web_aim ? rrf_fget(m,target.u.work,"pos.y") : target.u.scratch->xyz[1];
        if (hx.kind!=CV_F32 || hy.kind!=CV_F32 || tx.kind!=CV_F32 || ty.kind!=CV_F32)
            return rr_unknown("unknown swing aim geometry (%d,%d,%d,%d)",hx.kind,hy.kind,tx.kind,ty.kind);
        /* o_sub1.c:200 and libnaomi/nlmatha.src:11-65. The SH-4
         * routine indexes the exact 129-entry angle table by the rounded
         * smaller/larger absolute ratio, then applies the octant. */
        static const uint8_t atan_table[129]={
            0,0,1,1,1,2,2,2,3,3,3,3,4,4,4,5,
            5,5,6,6,6,7,7,7,8,8,8,8,9,9,9,10,
            10,10,11,11,11,11,12,12,12,13,13,13,13,14,14,14,
            15,15,15,15,16,16,16,17,17,17,17,18,18,18,18,19,
            19,19,19,20,20,20,20,21,21,21,21,22,22,22,22,23,
            23,23,23,23,24,24,24,24,25,25,25,25,25,26,26,26,
            26,26,27,27,27,27,27,28,28,28,28,28,29,29,29,29,
            29,29,30,30,30,30,30,31,31,31,31,31,31,32,32,32,32
        };
        static const uint16_t octant[8]={0x0000,0x0101,0x0081,0x0080,0x0201,0x0100,0x0180,0x0181};
        float x=tx.u.f-hx.u.f,y=ty.u.f-hy.u.f;
        if (!isfinite(x)||!isfinite(y)||(x==0.0f&&y==0.0f))
            return rr_unknown("degenerate swing aim geometry");
        unsigned oct=(y<0.0f?4u:0u)|(x<0.0f?1u:0u);
        x=fabsf(x); y=fabsf(y);
        if (y>x) { float t=x;x=y;y=t;oct|=2; }
        unsigned i=(unsigned)fmaf(128.0f,y/x,0.5f);
        if (i>128) return rr_unknown("swing angle index overflow");
        unsigned o=octant[oct];
        int angle=(int)(o>>1)+(o&1?-(int)atan_table[i]:(int)atan_table[i]);
        *out=calc_int((64-angle)&255);
        return RS_OK;
    }
    /* caldir_pos_256( &from, &to ) in a shot file (src/o_sub1.c:198-201): ( 64 - nlAtan256( to->y - from->y,
     * to->x - from->x ) ) & 0xff. It only reads the two VEC3s, so each operand is the address of a VEC3 the run
     * reads by value: a work's pos, spd or acc, a VEC3 local (src/shl36_00.c:268,279-281) or a VEC3 member of the
     * file's own struct (src/shl16_01.c:110,181). */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "caldir_pos_256") && n->n == 2) {
        float xy[2][2];
        for (int k = 0; k < 2; k++) {
            const RrExpr *op = n->items[k];
            CalcVal vec;
            if (op->kind != RX_ADDR) return rr_unknown("caldir_pos_256 of an operand that is not the address of a VEC3");
            if ((st = fe_ev(e, op->a, &vec)) != RS_OK) return st;
            if (vec.kind != CV_SCRATCH || !vec.u.scratch->vector)
                return rr_unknown("caldir_pos_256 of an address that is not a VEC3 the run holds");
            for (int a = 0; a < 2; a++) {
                CalcVal c = vec.u.scratch->xyz[a];
                if (c.kind != CV_F32)
                    return rr_unknown("caldir_pos_256 of a VEC3 whose %c the run does not hold", "xy"[a]);
                xy[k][a] = c.u.f;
            }
        }
        volatile float dy = xy[1][1] - xy[0][1], dx = xy[1][0] - xy[0][0];
        int ang;
        if (!preview_atan256(dy, dx, &ang)) return rr_unknown("caldir_pos_256 of a VEC3 that is not finite");
        *out = calc_int((64 - ang) & 0xff);
        return RS_OK;
    }
    /* s_pl08.c:1873-1891,2932-2941. The reviewed Psy-Thrust caller
     * passes two distinct automatic Float output slots. Evaluate the
     * source helper's arithmetic and write back to those slots, rather
     * than inventing a speed or allowing arbitrary pointer writes. */
    if (m->preview && m->data->char_id == 0x08 && e->fn &&
        !strcmp(e->fn->name, "thrust_dir_set") &&
        !strcmp(name, "sp_spd_set") && n->n == 4) {
        CalcVal fighter, speed, dir, ax, ay, ignored;
        const CalcSet *fv = rrf_float_vars(e->vars);
        const RrExpr *x = n->items[2], *y = n->items[3];
        if (x->kind != RX_ADDR || y->kind != RX_ADDR ||
            x->a->kind != RX_ID || y->a->kind != RX_ID ||
            !strcmp(x->a->s, y->a->s) || !fv ||
            !calc_set_has(fv, x->a->s) || !calc_set_has(fv, y->a->s))
            return rr_unknown("unreviewed Psy-Thrust speed output slots");
        if ((st = fe_ev(e, n->items[0], &fighter)) != RS_OK ||
            (st = fe_ev(e, n->items[1], &speed)) != RS_OK) return st;
        if (fighter.kind != CV_WORK || fighter.u.work != m->fighter ||
            speed.kind != CV_INT || speed.u.i < INT16_MIN || speed.u.i > INT16_MAX)
            return rr_unknown("unknown Psy-Thrust speed arguments");
        dir = routine_run_work_get(m->fighter, calc_sym("dir"));
        ax = rrf_fget(m, m->fighter, "acc.x");
        ay = rrf_fget(m, m->fighter, "acc.y");
        if (dir.kind != CV_INT || dir.u.i < 0 || dir.u.i > 31 ||
            ax.kind != CV_F32 || ay.kind != CV_F32)
            return rr_unknown("unknown Psy-Thrust direction or acceleration");
        uint16_t ang = (uint16_t)(((40 - dir.u.i) & 31) << 11);
        int c = ang;
        if (c > 0x8000) c = 0x10000 - c;
        float s = (float)speed.u.i * 256.0f;
        float vx = s * rrf_preview_nlsin((uint16_t)(0x4000 - c)) * 1000.0f / 100000.0f / 256.0f * 1.6666666f + ax.u.f;
        float vy = s * rrf_preview_nlsin(ang) * 1000.0f / 125000.0f / 256.0f * 2.142857f + ay.u.f;
        if ((st = fe_store(e, x->a, calc_f32(vx), &ignored)) != RS_OK ||
            (st = fe_store(e, y->a, calc_f32(vy), &ignored)) != RS_OK) return st;
        *out = calc_none();
        return RS_OK;
    }
    if (m->preview && (!strcmp(name,"nlCos") || !strcmp(name,"nlSin")) && n->n==1) {
        CalcVal a;
        if ((st=fe_ev(e,n->items[0],&a)) != RS_OK) return st;
        if (a.kind==CV_NONE) { *out=calc_none(); return RS_OK; }
        if (a.kind!=CV_INT) return rr_unknown("a non-integer nlSin/nlCos angle");
        uint16_t ang=(uint16_t)a.u.i;
        if (!strcmp(name,"nlCos")) {
            int x=ang;
            if (x>0x8000) x=0x10000-x;
            ang=(uint16_t)(0x4000-x);
        }
        *out=calc_f32(rrf_preview_nlsin(ang));
        return RS_OK;
    }
    if (m->preview && !strcmp(name, "nlArcTan2") && n->n == 2) {
        CalcVal y, x;
        if ((st = fe_ev(e, n->items[0], &y)) != RS_OK ||
            (st = fe_ev(e, n->items[1], &x)) != RS_OK) return st;
        if (y.kind == CV_NONE || x.kind == CV_NONE) { *out = calc_none(); return RS_OK; }
        if (!routine_run_is_num(y) || !routine_run_is_num(x))
            return rr_unknown("nlArcTan2 requires numeric arguments");
        float yf = (float)as_float(y), xf = (float)as_float(x);
        if (!isfinite(yf) || !isfinite(xf)) return rr_unknown("nlArcTan2 requires finite arguments");
        *out = calc_int(preview_arctan2(yf, xf));
        return RS_OK;
    }
    /* src/lib/libnaomi/nlmath.c:86-127 nlArcTan( Float x ), the angle preview_arctan follows (src/shl17_03.c:263,279) */
    if (m->preview && !strcmp(name, "nlArcTan") && n->n == 1) {
        CalcVal x;
        if ((st = fe_ev(e, n->items[0], &x)) != RS_OK) return st;
        if (x.kind == CV_NONE) { *out = calc_none(); return RS_OK; }
        if (!routine_run_is_num(x)) return rr_unknown("nlArcTan of a value that is not a number");
        float xf = (float)as_float(x);
        if (!isfinite(xf)) return rr_unknown("nlArcTan of a value that is not finite");
        *out = calc_int(preview_arctan(xf));
        return RS_OK;
    }
    /* An inline of the character's header that returns &TABLE[param] of its own static const table
     * (include/pl03_def.h:70-78 pl03_aim, read as pl03_aim( ang )->cos at src/shl03_00.c:212-213): the address
     * of that element, bounded by the table. */
    if (m->preview && n->n == 1) {
        const RrfTable *t = rrf_header_inline_table(m->data->char_id, name);
        if (t) {
            CalcVal a, arr;
            int64_t i = 0;
            if ((st = fe_ev(e, n->items[0], &a)) != RS_OK) return st;
            if (a.kind == CV_NONE) { *out = calc_none(); return RS_OK; }
            if ((st = fe_int(a, &i)) != RS_OK) return st;
            if ((st = rrf_decay(m->arena, rrf_ref_new(m->arena, t, 0, t->ndims, t->dims), &arr)) != RS_OK) return st;
            return fe_move_pointer(m, arr.u.fref, i, false, out);
        }
    }
    /* src/lib/libnaomi/nlmath.c:321-349 nlPow( Float x, Float y ): x == 0 gives 0 or 1;
     * a whole y multiplies by squaring in Float; a y that is not whole goes
     * through nlExp( y * nlLog( x ) ), which the run does not model. The port
     * links the same function (ports/port/ctr/ctr_game_zones.c:177-182 only times it). */
    if (m->preview && !strcmp(name, "nlPow") && n->n == 2) {
        CalcVal xv, yv;
        if ((st = fe_ev(e, n->items[0], &xv)) != RS_OK ||
            (st = fe_ev(e, n->items[1], &yv)) != RS_OK) return st;
        if (xv.kind == CV_NONE || yv.kind == CV_NONE) { *out = calc_none(); return RS_OK; }
        if (!routine_run_is_num(xv) || !routine_run_is_num(yv))
            return rr_unknown("nlPow of a value that is not a number");
        volatile float x = (float)as_float(xv), y = (float)as_float(yv);
        if (!isfinite(x) || !isfinite(y)) return rr_unknown("nlPow of a value that is not finite");
        if (x == 0.0f) { *out = calc_f32(y > 0.0f ? 0.0f : 1.0f); return RS_OK; }
        if (!(y > -2147483648.0f && y < 2147483648.0f))
            return rr_unknown("nlPow with an exponent outside Sint32");
        int32_t k = (int32_t)y;
        if (y != (float)k) return rr_unknown("nlPow with an exponent that is not whole (nlExp of nlLog)");
        if (k < 0) {
            if (k == INT32_MIN) return rr_unknown("nlPow with an exponent outside Sint32");
            x = 1.0f / x;
            k = -k;
        }
        volatile float r = 1.0f;
        for (;;) {
            if (k & 1) r = r * x;
            k /= 2;
            if (k == 0) break;
            x = x * x;
        }
        *out = calc_f32(r);
        return RS_OK;
    }
    if (m->preview && !strcmp(name, "fabs") && n->n == 1) {
        CalcVal v;
        if ((st = fe_ev(e, n->items[0], &v)) != RS_OK) return st;
        if (v.kind == CV_NONE) { *out = calc_none(); return RS_OK; }
        if (!routine_run_is_num(v)) return rr_unknown("fabs of a non-numeric value");
        *out = calc_dbl(fabs(as_float(v)));
        return RS_OK;
    }
    /* pls10_05.c creates only CHAIN_EF particles; no hit or master writes. */
    if (m->preview && m->data->char_id == 0x10 && !strcmp(name,"pls10_05_burst_set") &&
        n->n == 3 && preview_vector_copy(m,e->fn)) {
        for (size_t i=0;i<n->n;i++) {
            CalcVal v;
            if ((st=fe_ev(e,n->items[i],&v)) != RS_OK) return st;
        }
        *out=calc_none();
        return RS_OK;
    }
    if (!strcmp(name, "DOT_X") || !strcmp(name, "DOT_Y")) {
        CalcVal v, k;
        if (n->n != 1) return rr_unknown("%s with %zu arguments", name, n->n);
        if ((st = fe_ev(e, n->items[0], &v)) != RS_OK) return st;
        if ((st = rrf_literal(name[4] == 'X' ? "1.6666666f" : "2.142857f", &k)) != RS_OK) return st;
        return rrf_arith("*", v, k, out);
    }
    /* get_2d_pos(&w->pos, scr) (src/o_sub1.c:63-92, src/shl06_01.c:582): projects w->pos into Float scr[2]. */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "get_2d_pos") && n->n == 2 &&
        n->items[0]->kind == RX_ADDR && n->items[0]->a->kind == RX_MEM && !strcmp(n->items[0]->a->s, "pos") &&
        n->items[1]->kind == RX_ID) {
        const CalcSet *fv = rrf_float_vars(e->vars);
        CalcVal wv;
        float sx = 0.0f, sy = 0.0f;
        const char *why = NULL;
        if (!fv || !calc_set_has(fv, n->items[1]->s))
            return rr_unknown("get_2d_pos into a target the run does not hold");
        if ((st = routine_run_ev(m, n->items[0]->a->a, e->vars, e->fn, &wv)) != RS_OK) return st;
        if (wv.kind != CV_WORK) return rr_unknown("get_2d_pos of a work the run does not hold");
        if (!rrx_preview_project_2d(m, wv.u.work, true, true, &sx, &sy, &why))
            return rr_unknown("get_2d_pos of %s", why ? why : "a work whose position the run does not hold");
        CalcVal cur = calc_none();
        calc_map_get(e->vars, n->items[1]->s, &cur);
        if (cur.kind == CV_NONE) {
            RrfLocalArr *a = calc_arena_alloc(m->arena, sizeof *a);
            a->items = calc_intmap_new();
            calc_arena_on_free(m->arena, flocal_cleanup, a->items);
            cur.kind = CV_FLOCAL;
            cur.u.farr = a;
            calc_map_set(e->vars, n->items[1]->s, cur);
        }
        if (cur.kind != CV_FLOCAL) return rr_unknown("get_2d_pos into a non-array local");
        calc_intmap_set(cur.u.farr->items, 0, calc_f32(sx));
        calc_intmap_set(cur.u.farr->items, 1, calc_f32(sy));
        *out = calc_none();
        return RS_OK;
    }
    /* land_dust.c:230-238: with no = -1 land_dust_set only allocates four CHAIN_EF dust works at the point
     * (no land_flag, no vibration; land_dust.c:59-228 the dust works read nothing of the caller after their copy of
     * *pos); shl14_01.c:264 and shl38_00.c:1101 pass -1. It writes nothing of the fighter or the shot. */
    bool tenchi_dust = m->preview && !strcmp(name, "land_dust_set") && n->n == 2 && m->fx && m->fx->cur_file;
    if (tenchi_dust) {
        CalcVal no;
        if ((st = fe_ev(e, n->items[1], &no)) != RS_OK) return st;
        tenchi_dust = no.kind == CV_INT && no.u.i == -1;
    }
    if ((smap_get(&m->hooks->inert, name, NULL) && !smap_get(&m->hooks->calls, name, NULL)) || tenchi_dust ||
        (m->preview && !strcmp(name, "dust_ofs_set") && n->n == 4) ||
        /* burst_ef.c:368-420: only allocates CHAIN_EF works and reads the first argument (see routine_run_machine.c). */
        (m->preview && !strcmp(name, "burst_set") && n->n == 4) ||
        /* ef_dust.c:108-125: dust_set reads the caster and fills one CHAIN_EF work (scale 3.8, 0.4);
         * nothing of the fighter changes. s_pl14.c:enou_rush:2383 only. */
        (m->preview_giant == 3 && !strcmp(name, "dust_set") && n->n == 5 && m->cur_func &&
         !strcmp(m->cur_func, "enou_rush"))) {
        for (size_t i = 0; i < n->n; i++)
            if ((st = routine_run_skippable(n->items[i])) != RS_OK) return st;
        *out = calc_none();
        return RS_OK;
    }
    /* These source constructors take Float offsets. Run the normal shot
     * dispatcher with the actual arguments, including their side effects. */
    bool beam_set = m->preview &&
        ((!strcmp(name, "shl00_01_set") && m->data->char_id == 0x00 && n->n == 4) ||
         (!strcmp(name, "shl1e_01_set") && m->data->char_id == 0x1e && n->n == 4) ||
         (!strcmp(name, "shl22_01_set") && m->data->char_id == 0x22 && n->n == 3));
    bool throw_marker = m->preview_throw_air && m->data->char_id == 0x11 &&
        (!strcmp(name,"nage_hit_set") || !strcmp(name,"hit_mark_set"));
    bool fx_any_call = m->preview && m->fx && m->fx->cur_file;
    /* A shot's own constructor called from an effect's code with Float arguments (src/shl36_01.c:117-118
     * pls36_00_set( ew, x, ew->pos.y, 0x100 ), src/pls36_00.c:19-37): the effect dispatcher runs the set routine
     * in its own file with the actual arguments, its writes to the caller (w->dir ^= 1) included. */
    bool fx_spawn = false;
    if (fx_any_call) {
        PyReMatch *sm = pyre_match(rr_spawn_re(), name, 0, PYRE_END);
        fx_spawn = sm != NULL;
        pyre_match_free(sm);
    }
    bool allow_float_call = beam_set || throw_marker || fx_spawn || smap_get(&m->hooks->calls, name, NULL) ||
        smap_get(m->funcs, name, NULL);
    if (allow_float_call || fx_any_call) {
        CalcVal *args = util_xcalloc(n->n ? n->n : 1, sizeof *args);
        bool has_float_arg = false;
        for (size_t i = 0; i < n->n && st == RS_OK; i++) st = fe_ev(e, n->items[i], &args[i]);
        for (size_t i = 0; i < n->n && st == RS_OK; i++)
            if (args[i].kind == CV_FARR) st = rrf_decay(m->arena, args[i].u.fref, &args[i]);
        for (size_t i = 0; i < n->n && st == RS_OK; i++)
            if (is_flt(args[i])) has_float_arg = true;
        if (!allow_float_call && has_float_arg) {
            free(args);
            return rr_unknown("a call the run does not model, with a float argument: %s", name);
        }
        for (size_t i = 0; i < n->n && st == RS_OK; i++)
            if (args[i].kind == CV_DBL) st = rr_unknown("a double passed to %s", name);
        if (st == RS_OK) st = routine_run_call_named(m, name, args, n->n, out);
        free(args);
        return st;
    }
    return rr_unknown("a call the run does not model, with a float argument: %s", name);
}

static bool reads_field(const RrExpr *n)
{
    if (!n) return false;
    if (n->kind == RX_MEM || n->kind == RX_ID) return true;
    return reads_field(n->a) || reads_field(n->b) || reads_field(n->c);
}

static void note_move(Fe *e, const char *op, const RrExpr *lhs, const RrExpr *rhs, CalcVal delta)
{
    RrMachine *m = e->m;
    CalcVal owner = calc_none();
    const char *kind;
    RrMoved mv;
    if (lhs->kind != RX_MEM || lhs->a->kind != RX_ID || !(!strcmp(lhs->s, "pos") || !strncmp(lhs->s, "pos.", 4))) return;
    calc_map_get(e->vars, lhs->a->s, &owner);
    if (owner.kind != CV_WORK || owner.u.work != m->fighter) return;
    if (!strcmp(op, "=")) kind = "set";
    else if (!reads_field(rhs)) kind = "const";
    else if ((delta.kind == CV_INT && delta.u.i == 0) || (is_flt(delta) && rrf_as_double(delta) == 0.0)) kind = "speed0";
    else kind = "speed";
    mv.tick = m->tick;
    mv.kind = calc_sym(kind);
    VEC_PUSH(&m->moved, mv);
}

static RrStatus fe_assign(Fe *e, const RrExpr *n, CalcVal *out)
{
    const char *op = n->s;
    const RrExpr *lhs = n->a, *rhs = n->b;
    CalcVal v, delta, old;
    RrStatus st;
    /* Beam throw's neutral lift copies the thrower's position to the
     * captured victim. Preserve actual coordinates for the wall check. */
    if (e->m->preview_throw_command==0x43 && !strcmp(op,"=") &&
        lhs->kind==RX_MEM && rhs->kind==RX_MEM &&
        !strcmp(lhs->s,"pos") && !strcmp(rhs->s,"pos")) {
        CalcVal dst, src;
        if ((st=fe_ev(e,lhs->a,&dst))!=RS_OK ||
            (st=fe_ev(e,rhs->a,&src))!=RS_OK) return st;
        if (dst.kind==CV_WORK && dst.u.work==e->m->preview_throw_target &&
            src.kind==CV_WORK && src.u.work==e->m->fighter) {
            for (const char *c="xyz";*c;c++) {
                char key[6];
                snprintf(key,sizeof key,"pos.%c",*c);
                if ((st=rrf_fset(e->m,dst.u.work,key,rrf_fget(e->m,src.u.work,key)))!=RS_OK)
                    return st;
            }
            *out=calc_none();
            return RS_OK;
        }
    }
    if ((st = fe_ev(e, rhs, &v)) != RS_OK) return st;
    delta = v;
    if (strcmp(op, "=")) {
        char bop[8];
        size_t len = strlen(op);
        if (len >= sizeof bop) util_die("routine_run_float: the operator %s", op);
        memcpy(bop, op, len - 1);
        bop[len - 1] = 0;
        if (!strcmp(op, "+=") && fe_product(e, rhs) && fe_fused(e)) return fused_err(e);
        if ((st = fe_ev(e, lhs, &old)) != RS_OK) return st;
        if (old.kind == CV_FPTR && (!strcmp(op, "+=") || !strcmp(op, "-=")) && v.kind == CV_INT) {
            if ((st = fe_move_pointer(e->m, old.u.fref, v.u.i, op[0] == '-', &v)) != RS_OK) return st;
        } else if (is_flt(old) || is_flt(v)) {
            if ((st = rrf_arith(bop, old, v, &v)) != RS_OK) return st;
        } else if (old.kind == CV_NONE || v.kind == CV_NONE) {
            v = calc_none();
        } else if (old.kind == CV_INT && v.kind == CV_INT) {
            if ((st = routine_run_compound(e->m, calc_sym(bop), old, v, &v)) != RS_OK) return st;
        } else {
            return rr_unknown("a float operation the run does not read (%s)", op);
        }
    }
    note_move(e, op, lhs, rhs, delta);
    return fe_store(e, lhs, v, out);
}

/* shl30_03.c:13-17,28: SHL30_03_LOCAL_W::ofs[3] is an array of {Float x, y} in the effect's obj_mtx
 * overlay. An access "lw->ofs[i].x|y" of that effect's own work resolves to the local key "ofs[i].x|y",
 * kept as a single-precision float like the other float overlays of this file. */
static RrStatus shl30_ofs_key(Fe *e, const RrExpr *n, RrWork **w, char *key, size_t keysz, bool *is)
{
    RrMachine *m = e->m;
    CalcVal obj, iv;
    RrStatus st;
    int64_t i;
    *is = false;
    if (!m->preview || !m->fx || !m->fx->cur_file || strcmp(m->fx->cur_file->stem, "shl30_03") ||
        n->kind != RX_MEM || (strcmp(n->s, "x") && strcmp(n->s, "y")) || !n->a || n->a->kind != RX_IDX ||
        !n->a->a || n->a->a->kind != RX_MEM || strcmp(n->a->a->s, "ofs")) return RS_OK;
    if ((st = routine_run_ev(m, n->a->a->a, e->vars, e->fn, &obj)) != RS_OK) return st;
    if (obj.kind != CV_LOCAL || obj.u.local->work == m->fighter)
        return rr_unknown("an ofs member of a local work the run does not hold");
    if ((st = fe_ev(e, n->a->b, &iv)) != RS_OK) return st;
    if ((st = fe_int(iv, &i)) != RS_OK) return st;
    if (i < 0 || i > 2) return rr_unknown("an ofs index outside the three offsets");
    snprintf(key, keysz, "ofs[%d].%s", (int)i, n->s);
    *w = obj.u.local->work;
    *is = true;
    return RS_OK;
}

static RrStatus fe_store(Fe *e, const RrExpr *lhs, CalcVal v, CalcVal *out)
{
    RrMachine *m = e->m;
    RrStatus st;
    {
        RrWork *ow = NULL;
        char key[24];
        bool is;
        if ((st = shl30_ofs_key(e, lhs, &ow, key, sizeof key, &is)) != RS_OK) return st;
        if (is) {
            if (v.kind != CV_NONE && ((st = rrf_num(v)) != RS_OK || (st = to_f32_val(v, &v)) != RS_OK)) return st;
            calc_map_set(ow->local, calc_sym(key), v);
            *out = v;
            return RS_OK;
        }
    }
    if (v.kind == CV_FARR && (st = rrf_decay(m->arena, v.u.fref, &v)) != RS_OK) return st;
    if (lhs->kind == RX_ID) {
        CalcVal old = calc_none();
        const CalcSet *fv = rrf_float_vars(e->vars);
        calc_map_get(e->vars, lhs->s, &old);
        /* Strider's post-release landing dust copies a position whose
         * components need not be known. Keep scratch storage, not stale
         * coordinates; no other float assignment is relaxed. */
        if (m->preview_throw_air && m->preview_throw_target &&
            m->data->char_id == 0x05 && old.kind == CV_SCRATCH && v.kind == CV_NONE &&
            !old.u.scratch->vector) {
            *out = calc_none();
            return RS_OK;
        }
        if (preview_vector_copy(m,e->fn) && old.kind == CV_SCRATCH &&
            v.kind == CV_SCRATCH && v.u.scratch->vector) {
            calc_map_set(e->vars,lhs->s,v);
            *out=v;
            return RS_OK;
        }
        if (old.kind == CV_FARR && old.u.fref->tab->automatic_readonly)
            return rr_unknown("assignment to an automatic float array");
        if (v.kind == CV_FPTR || v.kind == CV_FSTRUCT) {
            /* kept */
        } else if ((fv && calc_set_has(fv, lhs->s)) || is_flt(old)) {
            if (v.kind != CV_NONE) {
                if ((st = rrf_num(v)) != RS_OK || (st = to_f32_val(v, &v)) != RS_OK) return st;
            }
        } else if ((st = rrf_to_int(v, &v)) != RS_OK) {
            return st;
        }
        calc_map_set(e->vars, lhs->s, v);
        *out = v;
        return RS_OK;
    }
    if (v.kind == CV_FPTR || v.kind == CV_FSTRUCT) return rr_unknown("a pointer into a float table stored in a field");
    if (lhs->kind == RX_MEM) {
        CalcVal obj, iv;
        const char *name = lhs->s;
        CalcSym vbase;
        int vaxis;
        st = preview_vector_copy(m,e->fn) && lhs->a->kind == RX_IDX ?
            fe_ev(e,lhs->a,&obj) : routine_run_ev(m,lhs->a,e->vars,e->fn,&obj);
        if (st != RS_OK) return st;
        if (m->preview && rr_own_view(obj)) { /* a struct over a work's own area (src/shl17_00.c:257-300) */
            if ((st = rr_own_view_set(m, obj, name, -1, v)) != RS_OK) return st;
            *out = v;
            return RS_OK;
        }
        if (own_vec3(m, obj, name)) {
            /* lw->member = <VEC3> copies it member by member (src/shl16_01.c:110 aim_pos = pl_w->target_w->pos);
             * a member the source does not hold stays unknown. */
            if (v.kind != CV_NONE && (v.kind != CV_SCRATCH || !v.u.scratch->vector))
                return rr_unknown("a VEC3 member stored from a value that is not a VEC3: %s", name);
            for (int k = 0; k < 3; k++) {
                CalcVal c = v.kind == CV_NONE ? calc_none() : v.u.scratch->xyz[k];
                if (c.kind != CV_NONE && (st = to_f32_val(c, &c)) != RS_OK) return st;
                calc_map_set(obj.u.local->work->local, own_vec3_key(name, k), c);
            }
            *out = v;
            return RS_OK;
        }
        if (own_vec3_axis_name(m, obj, name, &vbase, &vaxis)) {
            /* lw->member.y = v, one axis of a VEC3 member of the file's own struct (src/shl16_01.c:111) */
            if (v.kind != CV_NONE && (st = to_f32_val(v, &v)) != RS_OK) return st;
            calc_map_set(obj.u.local->work->local, own_vec3_key(vbase, vaxis), v);
            *out = v;
            return RS_OK;
        }
        if (obj.kind == CV_NONE && lhs->a->kind == RX_ID && calc_map_get(e->vars, lhs->a->s, NULL)) {
            *out = v;
            return RS_OK;
        }
        if (obj.kind == CV_WORK && rrf_is_float_name(name)) {
            bool copy_scale = !strcmp(name,"scale") && preview_scale_copy(m,e->fn);
            if (is_vec3(name) || copy_scale) {
                for (const char *c = "xyz"; *c; c++) {
                    char key[16];
                    snprintf(key, sizeof key, "%s.%c", name, *c);
                    CalcVal axis = (copy_scale || preview_vector_copy(m,e->fn)) && v.kind == CV_SCRATCH &&
                        v.u.scratch->vector ? v.u.scratch->xyz[vector_axis((char[2]){*c,0})] : calc_none();
                    if ((st = rrf_fset(m, obj.u.work, key, axis)) != RS_OK) return st;
                }
                *out = calc_none();
                return RS_OK;
            }
            if ((st = rrf_num(v)) != RS_OK || (st = rrf_fset(m, obj.u.work, name, v)) != RS_OK) return st;
            *out = rrf_fget(m, obj.u.work, name);
            return RS_OK;
        }
        if (preview_vector_copy(m,e->fn) && obj.kind == CV_SCRATCH && obj.u.scratch->vector) {
            int axis=vector_axis(name);
            if (axis<0) return rr_unknown("a non-axis member of a preview VEC3");
            /* shl30_01_vec(dir,&v) writes two components through its output
             * pointer. Unlike a by-value vector assignment these writes must
             * survive return to the caller's automatic SHL30_01_VEC2. */
            if (m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
                !strcmp(m->fx->cur_file->stem,"shl30_01") && e->fn &&
                !strcmp(e->fn->name,"shl30_01_vec") && lhs->a->kind == RX_ID &&
                !strcmp(lhs->a->s,"v")) {
                if (axis >= 2 || v.kind == CV_NONE) return rr_unknown("unknown coil vector component");
                if ((st=to_f32_val(v,&v)) != RS_OK) return st;
                obj.u.scratch->xyz[axis]=v;
                *out=v;
                return RS_OK;
            }
            if (obj.u.scratch->addressed) {
                /* ofs->x = ... through a pointer to an automatic VEC2 (src/pls10_07.c:77-79): in place */
                if (axis >= 2) return rr_unknown("a member a VEC2 does not have");
                if (v.kind != CV_NONE && (st=to_f32_val(v,&v)) != RS_OK) return st;
                obj.u.scratch->xyz[axis]=v;
                *out=v;
                return RS_OK;
            }
            RrScratch *copy=routine_run_scratch_new(m->arena);
            copy->vector=true;
            copy->cell=obj.u.scratch->cell;
            memcpy(copy->xyz,obj.u.scratch->xyz,sizeof copy->xyz);
            if (v.kind != CV_NONE && (st=to_f32_val(v,&v)) != RS_OK) return st;
            copy->xyz[axis]=v;
            if (lhs->a->kind == RX_ID)
                calc_map_set(e->vars,lhs->a->s,routine_run_val_scratch(copy));
            else if (lhs->a->kind == RX_IDX) {
                CalcVal ignored;
                if ((st = fe_store(e,lhs->a,routine_run_val_scratch(copy),&ignored)) != RS_OK) return st;
            } else return rr_unknown("unreviewed vector component assignment");
            *out=v;
            return RS_OK;
        }
        /* The beam head stores the two Float offsets in its obj_mtx
         * overlay. Keep single precision without changing generic local
         * storage (which is deliberately integer-only in strict mode). */
        if (m->preview_corner_whiff && m->data->char_id == 0x16 &&
            obj.kind == CV_LOCAL && obj.u.local->work == m->fighter &&
            !strcmp(name, "scr_x")) {
            /* PL16_LOCAL_W::scr_x is a Float, not an integer counter. */
            if (v.kind != CV_NONE && (st = to_f32_val(v, &v)) != RS_OK) return st;
            calc_map_set(m->fighter->local, calc_sym(name), v);
            *out = v;
            return RS_OK;
        }
        if (m->preview && m->data->char_id==0x0c && obj.kind==CV_LOCAL &&
            obj.u.local->work==m->fighter &&
            (!strcmp(name,"hand_x") || !strcmp(name,"hand_y"))) {
            if (v.kind!=CV_NONE && (st=to_f32_val(v,&v))!=RS_OK) return st;
            calc_map_set(m->fighter->local,calc_sym(name),v);
            *out=v;
            return RS_OK;
        }
        if (m->bee && obj.kind==CV_LOCAL &&
            obj.u.local->work==m->fighter && (!strcmp(name,"wall_x") || !strcmp(name,"wall_y"))) {
            if(v.kind==CV_NONE) return rr_unknown("unknown Killer Bee wall offset");
            if((st=to_f32_val(v,&v))!=RS_OK) return st;
            calc_map_set(m->fighter->local,calc_sym(name),v);
            *out=v;
            return RS_OK;
        }
        if (m->preview && obj.kind == CV_LOCAL && obj.u.local && obj.u.local->work->ftypes &&
            smap_get(obj.u.local->work->ftypes, name, NULL)) {
            /* A scalar Float member of an effect's own struct (src/shl06_01.c:27-32, written at :361-362) keeps the
             * single-precision value C stores. */
            if (v.kind != CV_NONE && (st = to_f32_val(v, &v)) != RS_OK) return st;
            calc_map_set(obj.u.local->work->local, calc_sym(name), v);
            *out = v;
            return RS_OK;
        }
        if (m->preview && m->fx && m->fx->cur_file && obj.kind == CV_LOCAL &&
            obj.u.local->work != m->fighter && (!strcmp(name, "x") || !strcmp(name, "y")) &&
            (!strcmp(m->fx->cur_file->stem, "shl00_01") ||
             !strcmp(m->fx->cur_file->stem, "shl1e_01") ||
             !strcmp(m->fx->cur_file->stem, "shl22_01"))) {
            if (v.kind != CV_NONE && (st = to_f32_val(v, &v)) != RS_OK) return st;
            calc_map_set(obj.u.local->work->local, calc_sym(name), v);
            *out = v;
            return RS_OK;
        }
        if (rocket_work_float(m,obj,name)) {
            if (v.kind != CV_NONE && (st = to_f32_val(v,&v)) != RS_OK) return st;
            calc_map_set(obj.u.local->work->local,calc_sym(name),v);
            *out = v;
            return RS_OK;
        }
        if ((st = rrf_to_int(v, &iv)) != RS_OK || (st = routine_run_write(m, obj, name, iv)) != RS_OK) return st;
        *out = iv;
        return RS_OK;
    }
    if (lhs->kind == RX_IDX) {
        CalcVal vec;
        if (m->preview && lhs->a->kind == RX_MEM && rr_own_view_base(m, lhs->a->a, e->vars, e->fn, &vec)) {
            /* view->member[k] = v over a work's own area (src/shl17_00.c:257-300 cv->step[k]) */
            CalcVal idx;
            if ((st = fe_ev(e, lhs->b, &idx)) != RS_OK) return st;
            if (idx.kind != CV_INT) return rr_unknown("an index over a work's own area the run does not hold");
            if ((st = rr_own_view_set(m, vec, lhs->a->s, idx.u.i, v)) != RS_OK) return st;
            *out = v;
            return RS_OK;
        }
        if (preview_vector_copy(m,e->fn) && lhs->a->kind == RX_ID &&
            calc_map_get(e->vars,lhs->a->s,&vec) && vec.kind == CV_SCRATCH &&
            vec.u.scratch->vec_array[0]) {
            CalcVal idx;
            int64_t i = 0;
            if ((st=fe_ev(e,lhs->b,&idx)) != RS_OK || (st=fe_int(idx,&i)) != RS_OK) return st;
            if (i < 0 || i >= 2) return rr_unknown("automatic vector index out of bounds");
            if (v.kind != CV_SCRATCH || !v.u.scratch->vector)
                return rr_unknown("unknown automatic vector array assignment");
            RrScratch *copy=routine_run_scratch_new(m->arena);
            memcpy(copy->vec_array,vec.u.scratch->vec_array,sizeof copy->vec_array);
            copy->vec_array[i]=v.u.scratch;
            calc_map_set(e->vars,lhs->a->s,routine_run_val_scratch(copy));
            *out=v;
            return RS_OK;
        }
        /* p[k] = v of a pointer to a member of a live effect's own area (src/pls00_01.c:51,87-88) */
        if (m->preview && lhs->a->kind == RX_ID &&
            (calc_map_get(e->vars, lhs->a->s, &vec) || (m->statics && calc_map_get(m->statics, lhs->a->s, &vec))) && rr_lw_ptr(vec)) {
            CalcVal idx;
            if ((st = fe_ev(e, lhs->b, &idx)) != RS_OK) return st;
            if ((st = rr_lw_ptr_store(m, vec, idx, v)) != RS_OK) return st;
            *out = v;
            return RS_OK;
        }
        /* view->member[k] = float: the element is an integer of the view (shl33_02.c trail->x[i] = ew->pos.x) */
        if (m->preview && routine_run_view_base(lhs->a, e->vars)) {
            CalcVal vb, vi;
            if ((st = fe_ev(e, lhs->a, &vb)) != RS_OK || (st = fe_ev(e, lhs->b, &vi)) != RS_OK) return st;
            if ((st = routine_run_view_store(m, vb, vi, v)) != RS_OK) return st;
            *out = v;
            return RS_OK;
        }
        const RrExpr *root = lhs;
        CalcVal base;
        while (root->kind == RX_IDX) root = root->a;
        if (root->kind == RX_ID && calc_map_get(e->vars, root->s, &base) &&
            base.kind == CV_FARR && base.u.fref->tab->automatic_readonly)
            return rr_unknown("write to an automatic float array");
        bool is;
        RrfLocalArr *arr = NULL;
        int64_t idx = 0;
        CalcVal obj, iv;
        CalcSym name;
        if ((st = fe_local_array(e, lhs, &is, &arr, &idx)) != RS_OK) return st;
        if (is) {
            CalcVal x = calc_none();
            if (v.kind != CV_NONE && ((st = rrf_num(v)) != RS_OK || (st = to_f32_val(v, &x)) != RS_OK)) return st;
            calc_intmap_set(arr->items, idx, x);
            *out = x;
            return RS_OK;
        }
        if ((st = routine_run_key(m, lhs, e->vars, e->fn, &obj, &name)) != RS_OK) return st;
        if (m->preview && obj.kind == CV_LOCAL && obj.u.local && obj.u.local->work->ftypes && strchr(name, '[') &&
            smap_get(obj.u.local->work->ftypes, calc_sym_n(name, (size_t)(strchr(name, '[') - name)), NULL)) {
            /* an element of a Float array of an effect's own struct keeps the f32 C stores, not an integer */
            if (v.kind != CV_NONE && (st = to_f32_val(v, &v)) != RS_OK) return st;
            calc_map_set(obj.u.local->work->local, calc_sym(name), v);
            *out = v;
            return RS_OK;
        }
        if (rocket_work_float(m,obj,name)) {
            if (v.kind != CV_NONE && (st = to_f32_val(v,&v)) != RS_OK) return st;
            calc_map_set(obj.u.local->work->local,calc_sym(name),v);
            *out = v;
            return RS_OK;
        }
        if ((st = rrf_to_int(v, &iv)) != RS_OK || (st = routine_run_write(m, obj, name, iv)) != RS_OK) return st;
        *out = iv;
        return RS_OK;
    }
    if (lhs->kind == RX_DEREF) {
        CalcSym alias;
        if (fe_static_alias(e, lhs->a, &alias)) {
            /* *ID = v of `Float *ID = &NAME ;` stores the Float file static NAME (src/shl35_01.c:8,96-97,110) */
            CalcVal x = calc_none();
            if (v.kind != CV_NONE && (st = to_f32_val(v, &x)) != RS_OK) return st;
            calc_map_set(m->statics, alias, x);
            *out = x;
            return RS_OK;
        }
    }
    return rr_unknown("a float stored where the run does not read");
}

static RrStatus fe_ev(Fe *e, const RrExpr *n, CalcVal *out)
{
    RrMachine *m = e->m;
    RrStatus st;
    CalcVal v;
    if (m->preview_throw_air && m->data->char_id==0x37 && n->kind==RX_MEM &&
        (!strcmp(n->s,"stage_left") || !strcmp(n->s,"stage_right"))) {
        CalcVal obj;
        if ((st=fe_ev(e,n->a,&obj))!=RS_OK) return st;
        if (obj.kind==CV_SCRWORK) {
            *out=calc_f32(!strcmp(n->s,"stage_left")?-1280.0f:1280.0f);
            return RS_OK;
        }
    }
    if (!fe_floaty(e, n)) return routine_run_ev(m, n, e->vars, e->fn, out);
    switch (n->kind) {
    case RX_FLT: return rrf_literal(n->s, out);
    case RX_ID: {
        const CalcSet *fv;
        if (!calc_map_get(e->vars, n->s, &v)) {
            SmapVal t;
            if (!smap_get(e->tables, n->s, &t)) return rr_internal("KeyError", "'%s'", n->s);
            *out = rrf_table_arr(m->arena, t.p);
            return RS_OK;
        }
        fv = rrf_float_vars(e->vars);
        if (fv && calc_set_has(fv, n->s) && v.kind == CV_INT) return to_f32_val(v, out);
        *out = v;
        return RS_OK;
    }
    case RX_MEM: {
        CalcVal obj;
        {
            RrWork *ow = NULL;
            char key[24];
            bool is;
            if ((st = shl30_ofs_key(e, n, &ow, key, sizeof key, &is)) != RS_OK) return st;
            if (is) {
                CalcVal got = calc_none();
                if (!calc_map_get(ow->local, calc_sym(key), &got)) got = calc_none();
                *out = got;
                return RS_OK;
            }
        }
        if ((m->bee || (m->preview_corner_whiff && (m->data->char_id == 0x16 || m->data->char_id == 0x05 ||
            (m->data->char_id == 0x11 && m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl11_00")) ||
            (m->data->char_id == 0x26 && !strcmp(m->entry,"sp_warp")) ||
            (m->data->char_id == 0x28 && m->entry && (!strcmp(m->entry,"sp_strike") || !strcmp(m->entry,"sp_escape") || !strcmp(m->entry,"sp_explosion"))) ||
            (m->data->char_id == 0x14 && m->entry && !strcmp(m->entry,"sp_wall")) ||
            (m->data->char_id == 0x20 && m->entry && !strcmp(m->entry,"help_main") && m->fx &&
             m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl20_01"))))) &&
            !strcmp(n->s, "x") && n->a && n->a->kind == RX_IDX &&
            n->a->b && n->a->b->kind == RX_NUM && n->a->b->num == 0 &&
            n->a->a && n->a->a->kind == RX_MEM && !strcmp(n->a->a->s, "eye") &&
            n->a->a->a && n->a->a->a->kind == RX_ID && !strcmp(n->a->a->a->s, "scr_work"))
            return routine_run_ev(m, n, e->vars, e->fn, out);
        if (m->preview && m->fx && m->fx->cur_file &&
            (!strcmp(n->s, "x") || !strcmp(n->s, "y")) && n->a && n->a->kind == RX_IDX &&
            n->a->b && n->a->b->kind == RX_NUM && n->a->b->num == 0 &&
            n->a->a && n->a->a->kind == RX_MEM && !strcmp(n->a->a->s, "eye") &&
            n->a->a->a && n->a->a->a->kind == RX_ID && !strcmp(n->a->a->a->s, "scr_work")) {
            /* src/scr.c:309-316,842-890: camera eye coordinates for effect routines. */
            if (!strcmp(n->s, "x")) {
                if (m->preview_corner_whiff) { *out = calc_f32(m->preview_corner_eye_x); return RS_OK; }
                if (m->preview_cam_x_ok) { *out = calc_f32(m->preview_cam_eye_x); return RS_OK; }
            } else {
                if (m->preview_dynamic_camera) { *out = calc_f32(m->preview_camera_eye_y); return RS_OK; }
                if (m->preview_cam_y_ok) { *out = calc_f32(m->preview_cam_eye_y); return RS_OK; }
            }
            *out = calc_none();
            return RS_OK;
        }
        if ((st = fe_ev(e, n->a, &obj)) != RS_OK) return st;
        if (rrv_is_pl_work(obj) && (st = rrv_pl_work_elem(m, obj, &obj)) != RS_OK) return st;
        if (m->preview && rr_own_view(obj)) return rr_own_view_member(m, obj, n->s, out);
        if (own_vec3(m, obj, n->s)) {
            *out = own_vec3_get(m, obj.u.local, n->s);
            return RS_OK;
        }
        {
            CalcSym vbase;
            int vaxis;
            if (own_vec3_axis_name(m, obj, n->s, &vbase, &vaxis)) {
                *out = own_vec3_axis(obj.u.local, vbase, vaxis);
                return RS_OK;
            }
        }
        if (obj.kind == CV_WORK) {
            if (is_vec3(n->s) || (!strcmp(n->s,"scale") && preview_scale_copy(m,e->fn))) {
                if (preview_vector_copy(m,e->fn) || (!strcmp(n->s,"scale") && preview_scale_copy(m,e->fn))) {
                    RrScratch *copy=routine_run_scratch_new(m->arena);
                    copy->vector=true;
                    for (int i=0;i<3;i++) {
                        char key[16];
                        snprintf(key,sizeof key,"%s.%c",n->s,"xyz"[i]);
                        copy->xyz[i]=rrf_fget(m,obj.u.work,key);
                    }
                    *out=routine_run_val_scratch(copy);
                    return RS_OK;
                }
                *out = calc_none();
                return RS_OK;
            }
            if (rrf_is_float_name(n->s)) {
                *out = rrf_fget(m, obj.u.work, n->s);
                return RS_OK;
            }
            return routine_run_read(m, obj, n->s, out);
        }
        if (obj.kind == CV_FPTR && m->preview && (obj.u.fref->off < obj.u.fref->lower || obj.u.fref->off >= obj.u.fref->upper))
            return rr_unknown("member access outside float array bounds");
        if (obj.kind == CV_FPTR && obj.u.fref->tab->has_members)
            obj = rrf_val_fstruct(rrf_ref_new(m->arena, obj.u.fref->tab, obj.u.fref->off, 0, NULL));
        if (obj.kind == CV_FSTRUCT) return rrf_struct_member(m, obj.u.fref, n->s, out);
        if (obj.kind == CV_SCRWORK) {
            if (m->preview_dynamic_camera && !calc_set_has(obj.u.vs->written,calc_sym(n->s))) {
                float center=m->preview_camera_eye_y+98.4f;
                if (!strcmp(n->s,"scr_left")) { *out=calc_f32(m->preview_corner_eye_x-320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_right")) { *out=calc_f32(m->preview_corner_eye_x+320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_top")) { *out=calc_f32(center+240.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_bottom")) { *out=calc_f32(center-240.0f); return RS_OK; }
            }
            if (!strcmp(n->s, "stage_top")) return to_f32_val(calc_dbl(900.0 + 98.4 + 240.0), out); /* src/scr.c:364 */
            if (m->preview && m->fx && m->fx->cur_file && !calc_set_has(obj.u.vs->written, calc_sym(n->s))) {
                /* src/scr.c:362-363: stage_left and stage_right are constant across every fight. */
                if (!strcmp(n->s, "stage_left")) { *out = calc_f32(-1280.0f); return RS_OK; }
                if (!strcmp(n->s, "stage_right")) { *out = calc_f32(1280.0f); return RS_OK; }
                /* src/scr.c:1451-1458: screen edges from the preview camera eye. */
                if (m->preview_corner_whiff) {
                    if (!strcmp(n->s, "scr_left")) { *out = calc_f32(m->preview_corner_eye_x - 320.0f); return RS_OK; }
                    if (!strcmp(n->s, "scr_right")) { *out = calc_f32(m->preview_corner_eye_x + 320.0f); return RS_OK; }
                } else if (m->preview_cam_x_ok) {
                    if (!strcmp(n->s, "scr_left")) { *out = calc_f32(m->preview_cam_eye_x - 320.0f); return RS_OK; }
                    if (!strcmp(n->s, "scr_right")) { *out = calc_f32(m->preview_cam_eye_x + 320.0f); return RS_OK; }
                }
                if (m->preview_cam_y_ok) {
                    float cy = m->preview_cam_eye_y + 98.4f;
                    if (!strcmp(n->s, "center_y")) { *out = calc_f32(cy); return RS_OK; }
                    if (!strcmp(n->s, "scr_top")) { *out = calc_f32(cy + 240.0f); return RS_OK; }
                    if (!strcmp(n->s, "scr_bottom")) { *out = calc_f32(cy - 240.0f); return RS_OK; }
                }
            }
            /* s_pl0c.c:2032 holds camera X; scr.c:1453-1454 defines its edges. */
            if (m->preview_corner_whiff && m->data->char_id == 0x0c &&
                m->entry && !strcmp(m->entry,"sp_maximum") &&
                !calc_set_has(obj.u.vs->written,calc_sym(n->s))) {
                if (!strcmp(n->s,"scr_left")) { *out=calc_f32(m->preview_corner_eye_x-320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_right")) { *out=calc_f32(m->preview_corner_eye_x+320.0f); return RS_OK; }
            }
            /* Pharaoh Illusion explicitly sets base Y mode and normal X.
             * scr.c:842-866,1029-1035,1453-1457: settled corner eye,
             * pinned by the stationary rival, at base height 95. */
            if (m->preview_corner_whiff && m->data->char_id == 0x04 &&
                m->entry && !strcmp(m->entry,"sp_illusion") &&
                !calc_set_has(obj.u.vs->written,calc_sym(n->s))) {
                if (!strcmp(n->s,"scr_left")) { *out=calc_f32(m->preview_corner_eye_x-320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_right")) { *out=calc_f32(m->preview_corner_eye_x+320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_top")) { *out=calc_f32(95.0f+98.4f+240.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_bottom")) { *out=calc_f32(95.0f+98.4f-240.0f); return RS_OK; }
            }
            if(m->bee && !strcmp(n->s,"center_y")) {
                *out=calc_f32(rr_bee_center_y(m));
                return RS_OK;
            }
            /* s_pl14.c:2723-2735: Wall Walk selects camera X mode 1 and Y
             * mode 7 (scr.c:276-283); the held eye and base height are the
             * corner scenario's fixed eye (scr.c:1029-1035, 1453-1456). */
            bool wall_walk_main = m->preview_corner_whiff && m->data->char_id == 0x14 &&
                m->entry && !strcmp(m->entry,"sp_wall");
            if ((wall_walk_main ||
                 (m->preview_corner_whiff && m->fx && m->fx->cur_file)) &&
                (wall_walk_main || (m->fx && m->fx->cur_file && (
                (m->data->char_id == 0x34 && !strcmp(m->fx->cur_file->stem,"shl34_00")) ||
                 (m->data->char_id == 0x2b && !strcmp(m->fx->cur_file->stem,"shl2b_00")) ||
                 (m->data->char_id == 0x3a && !strcmp(m->fx->cur_file->stem,"shl3a_01")) ||
                 (((m->data->char_id == 0x07 && m->preview_assist) || m->preview_drill_cmd) &&
                  !strcmp(m->fx->cur_file->stem,"dm00_01")) ||
                 (m->data->char_id == 0x13 && !strcmp(m->entry,"sp_magie") &&
                  !strcmp(m->fx->cur_file->stem,"shl13_00")) ||
                 (m->data->char_id == 0x0b && !strcmp(m->fx->cur_file->stem,"shl0b_00") &&
                  (!strcmp(m->entry,"sp_slash") || (m->preview_assist && !strcmp(m->entry,"pl0b_sp_atck"))))))) &&
                !calc_set_has(obj.u.vs->written,calc_sym(n->s))) {
                /* scr.c:873-889,1453-1456: fixed corner and grounded eye. */
                if (!strcmp(n->s,"scr_left")) { *out=calc_f32(m->preview_corner_eye_x-320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_right")) { *out=calc_f32(m->preview_corner_eye_x+320.0f); return RS_OK; }
                if (!strcmp(n->s,"scr_top")) { *out=calc_f32(95.0f+98.4f+240.0f); return RS_OK; }
                if (m->data->char_id == 0x0b) {
                    if (!strcmp(n->s,"stage_left")) { *out=calc_f32(-1280.0f); return RS_OK; }
                    if (!strcmp(n->s,"stage_right")) { *out=calc_f32(1280.0f); return RS_OK; }
                }
            }
            *out = calc_none();
            return RS_OK;
        }
        if (m->preview_corner_whiff && m->data->char_id == 0x16 &&
            obj.kind == CV_LOCAL && obj.u.local->work == m->fighter && !strcmp(n->s, "scr_x"))
            return routine_run_obj_get(m, obj, n->s, out);
        if (m->preview && m->data->char_id==0x0c && obj.kind==CV_LOCAL &&
            obj.u.local->work==m->fighter &&
            (!strcmp(n->s,"hand_x") || !strcmp(n->s,"hand_y")))
            return routine_run_obj_get(m,obj,n->s,out);
        if (rocket_work_float(m,obj,n->s)) return routine_run_obj_get(m,obj,n->s,out);
        if (m->bee && obj.kind==CV_LOCAL && obj.u.local->work==m->fighter &&
            (!strcmp(n->s,"wall_x") || !strcmp(n->s,"wall_y")))
            return routine_run_obj_get(m,obj,n->s,out);
        if (routine_run_is_scratch(obj)) {
            if (preview_vector_copy(m,e->fn) && obj.kind==CV_SCRATCH && obj.u.scratch->vector) {
                int axis=vector_axis(n->s);
                if (axis<0) return rr_unknown("a non-axis member of a preview VEC3");
                *out=obj.u.scratch->xyz[axis];
                return RS_OK;
            }
            *out = calc_none();
            return RS_OK;
        }
        if (obj.kind == CV_LOCAL && obj.u.local && obj.u.local->work && obj.u.local->work->ltypes &&
            smap_get(obj.u.local->work->ltypes, n->s, NULL))
            return routine_run_read(m, obj, n->s, out);
        if (m->preview && obj.kind == CV_LOCAL && obj.u.local && obj.u.local->work->ftypes &&
            smap_get(obj.u.local->work->ftypes, n->s, NULL)) {
            /* a Float member of an effect's own struct (routine_run_local_get: 0.0f before any write) */
            *out = routine_run_local_get(obj.u.local, calc_sym(n->s));
            return RS_OK;
        }
        return rr_unknown("a float member of a pointer the run does not hold: %s", n->s);
    }
    case RX_IDX: {
        bool is;
        RrfLocalArr *arr = NULL;
        int64_t idx = 0;
        CalcVal base, iv;
        /* p[k] of a Float pointer to a member of a live effect's own area, which a static may hold (src/pls00_01.c:13,
         * 51,62-64): not a float array of the function's own */
        if (m->preview && n->a->kind == RX_ID &&
            (calc_map_get(e->vars, n->a->s, &base) || (m->statics && calc_map_get(m->statics, n->a->s, &base))) && rr_lw_ptr(base)) {
            if ((st = fe_ev(e, n->b, &iv)) != RS_OK) return st;
            return rr_lw_ptr_load(m, base, iv, out);
        }
        if ((st = fe_local_array(e, n, &is, &arr, &idx)) != RS_OK) return st;
        if (is) {
            if (!calc_intmap_get(arr->items, idx, out)) *out = calc_none();
            return RS_OK;
        }
        if (m->preview && n->a->kind == RX_MEM) {
            CalcVal view;
            if (rr_own_view_base(m, n->a->a, e->vars, e->fn, &view)) {
                /* view->member[k] over a work's own area (src/shl17_00.c:257-300 cv->step[k]) */
                if ((st = fe_ev(e, n->b, &iv)) != RS_OK) return st;
                if (iv.kind != CV_INT) return rr_unknown("an index over a work's own area the run does not hold");
                return rr_own_view_elem(m, view, n->a->s, iv.u.i, out);
            }
            CalcVal owner;
            if (fe_ev(e, n->a->a, &owner) == RS_OK && owner.kind == CV_LOCAL && owner.u.local &&
                owner.u.local->work->ftypes && smap_get(owner.u.local->work->ftypes, n->a->s, NULL)) {
                /* an element of a Float array of an effect's own struct (routine_run_local_get) */
                CalcVal obj;
                CalcSym key;
                if ((st = routine_run_key(m, n, e->vars, e->fn, &obj, &key)) != RS_OK) return st;
                *out = obj.kind == CV_LOCAL ? routine_run_local_get(obj.u.local, key) : calc_none();
                return RS_OK;
            }
        }
        /* Integer array field in an effect LOCAL_W whose name collides with a PLAYER_WORK float field
         * (e.g. SHL08_01_LOCAL_W::pos[2], src/shl08_01.c:169): delegate to the integer key/read path. */
        if (m->preview && n->a->kind == RX_MEM) {
            CalcVal owner;
            if (fe_ev(e, n->a->a, &owner) == RS_OK && owner.kind == CV_LOCAL &&
                owner.u.local && owner.u.local->work && owner.u.local->work->ltypes &&
                smap_get(owner.u.local->work->ltypes, n->a->s, NULL)) {
                CalcVal obj;
                CalcSym key;
                if ((st = routine_run_key(m, n, e->vars, e->fn, &obj, &key)) != RS_OK) return st;
                return routine_run_read(m, obj, key, out);
            }
        }
        if ((st = fe_ev(e, n->a, &base)) != RS_OK || (st = fe_ev(e, n->b, &iv)) != RS_OK) return st;
        if (iv.kind == CV_NONE && n->tb && !rr_lw_ptr(base)) /* name the index (src/shl17_00.c:281 beam_lv[0]) */
            return rr_unknown("a float table index the run does not hold: %s", n->tb);
        return fe_index(e, base, iv, out);
    }
    case RX_DEREF: {
        CalcSym alias;
        if (fe_static_alias(e, n->a, &alias)) {
            /* *ID of `Float *ID = &NAME ;` reads the file static NAME (src/shl35_01.c:97-98) */
            if (!calc_map_get(m->statics, alias, out)) *out = calc_none();
            return RS_OK;
        }
    }
        if ((st = fe_ev(e, n->a, &v)) != RS_OK) return st;
        if (v.kind == CV_FARR && (st = rrf_decay(m->arena, v.u.fref, &v)) != RS_OK) return st;
        if (v.kind == CV_FPTR) return fe_pointer_element(m, v.u.fref, out);
        return rr_unknown("a float dereference the run does not read");
    case RX_ADDR: {
        const RrExpr *inner = n->a;
        if (preview_vector_copy(m,e->fn) && inner->kind == RX_ID &&
            calc_map_get(e->vars,inner->s,&v) && v.kind == CV_SCRATCH &&
            v.u.scratch->vector) {
            *out=rr_vec_cell_addr(m,e->vars,inner->s,v);
            return RS_OK;
        }
        if (inner->kind == RX_IDX) {
            CalcVal base, iv;
            if ((st = fe_ev(e, inner->a, &base)) != RS_OK || (st = fe_ev(e, inner->b, &iv)) != RS_OK) return st;
            if (preview_vector_copy(m,e->fn) && base.kind==CV_SCRATCH && base.u.scratch->vec_array[0]) {
                int64_t i;
                if ((st=fe_int(iv,&i))!=RS_OK) return st;
                if (i<0 || i>=2) return rr_unknown("automatic vector address out of bounds");
                *out=routine_run_val_scratch(base.u.scratch->vec_array[i]);
                return RS_OK;
            }
            if ((base.kind == CV_FARR && base.u.fref->ndims == 1) || base.kind == CV_FPTR) {
                int64_t i = 0;
                if (base.kind == CV_FARR && (st = rrf_decay(m->arena, base.u.fref, &base)) != RS_OK) return st;
                if ((st = fe_int(iv, &i)) != RS_OK) return st;
                /* the pointer keeps the whole table's bounds (rrf_decay: src/s_pl0e.c:954 &fang_spd[0][0][0]
                 * walks all eight floats) */
                return fe_move_pointer(m, base.u.fref, i, false, out);
            }
        }
        return rr_unknown("the address of a float the run does not follow");
    }
    case RX_CALL: return fe_call(e, n, out);
    case RX_UN:
        if ((st = fe_ev(e, n->a, &v)) != RS_OK) return st;
        if (v.kind == CV_NONE) {
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(n->s, "!")) {
            bool zero = (v.kind == CV_INT && v.u.i == 0) || (is_flt(v) && rrf_as_double(v) == 0.0);
            *out = calc_int(zero ? 1 : 0);
            return RS_OK;
        }
        if (!strcmp(n->s, "+")) {
            *out = v;
            return RS_OK;
        }
        if (!strcmp(n->s, "-")) {
            if (v.kind == CV_DBL) {
                *out = calc_dbl(-v.u.d);
                return RS_OK;
            }
            if (v.kind == CV_F32) {
                *out = calc_f32(-v.u.f);
                return RS_OK;
            }
            if (v.kind == CV_INT) return core_bin(m, "-", 0, v.u.i, out);
        }
        return rr_unknown("a float operation the run does not read (%s)", n->s);
    case RX_BIN: return fe_bin(e, n, out);
    case RX_TERN: {
        bool t;
        if ((st = fe_ev(e, n->a, &v)) != RS_OK) return st;
        if (v.kind == CV_NONE && rrf_pure(n->b) && rrf_pure(n->c)) {
            *out = calc_none();
            return RS_OK;
        }
        if ((st = routine_run_truth(v, "a ?: condition", &t)) != RS_OK) return st;
        return fe_ev(e, t ? n->b : n->c, out);
    }
    case RX_CAST: {
        bool has_star = false, has_dbl = false, has_flt = false;
        if ((st = fe_ev(e, n->a, &v)) != RS_OK) return st;
        if (v.kind == CV_NONE) {
            *out = calc_none();
            return RS_OK;
        }
        for (size_t i = 0; i < n->nwords; i++) {
            if (!strcmp(n->words[i], "*")) has_star = true;
            if (!strcmp(n->words[i], "double")) has_dbl = true;
            if (!strcmp(n->words[i], "Float") || !strcmp(n->words[i], "float")) has_flt = true;
        }
        if (has_star) return rr_unknown("a float cast to a pointer");
        if (!routine_run_is_num(v)) return rr_unknown("a cast of a value that is not a number");
        if (has_dbl) {
            *out = calc_dbl(as_float(v));
            return RS_OK;
        }
        if (has_flt) return to_f32_val(v, out);
        if ((st = rrf_to_int(v, &v)) != RS_OK) return st;
        *out = routine_run_cast(n->words, n->nwords, v);
        return RS_OK;
    }
    case RX_COMMA:
        v = calc_none();
        for (size_t i = 0; i < n->n; i++)
            if ((st = fe_ev(e, n->items[i], &v)) != RS_OK) return st;
        *out = v;
        return RS_OK;
    case RX_ASSIGN: return fe_assign(e, n, out);
    case RX_PRE:
    case RX_POST: {
        CalcVal old, nw;
        bool inc = !strcmp(n->s, "++");
        if ((st = fe_ev(e, n->a, &old)) != RS_OK) return st;
        if (old.kind == CV_FPTR) {
            if ((st = fe_move_pointer(m, old.u.fref, inc ? 1 : -1, false, &nw)) != RS_OK) return st;
        }
        else if (m->preview && rr_own_view(old)) { /* src/shl2d_02.c:131 rec ++ */
            if ((st = rr_own_view_move(m, old, inc ? 1 : -1, &nw)) != RS_OK) return st;
        }
        else if (old.kind == CV_NONE) nw = calc_none();
        else if ((st = rrf_arith(inc ? "+" : "-", old, calc_int(1), &nw)) != RS_OK) return st;
        if ((st = fe_store(e, n->a, nw, &v)) != RS_OK) return st;
        *out = n->kind == RX_PRE ? nw : old;
        return RS_OK;
    }
    default: return rr_unknown("a float expression the run does not read (%s)", routine_run_expr_kind_name(n->kind));
    }
}

/* ---- float_expr ---- */

RrStatus rrf_float_expr(RrMachine *m, const char *text, CalcMap *vars, const CFunc *fn, bool *taken, CalcVal *out)
{
    PyReMatch *dm;
    const RrExpr *tree;
    RrStatus st;
    Fe e;
    static PyRe *decl_re; /* compiled once: this runs for every statement of a run */
    *taken = false;
    if (m->join_unknown) return RS_OK;
    if (!decl_re)
        decl_re = pyre_cached("^\\s*(?:const\\s+)?([A-Z_][A-Z0-9_]*)\\s+(\\*?\\s*\\w+(?:\\s*,\\s*\\*?\\s*\\w+)*)\\s*(?:=(.*))?$", PYRE_S);
    dm = pyre_match(decl_re, text, 0, PYRE_END);
    if (dm) {
        char *ty = pyre_m_group(dm, 1);
        bool is_struct = smap_get(&rrf_file_tables((int)m->data->char_id)->structs, ty, NULL);
        if (!is_struct && m->preview && m->fx && m->fx->cur_file) {
            const RrfEffectFileCache *ec = rrf_effect_file_cache(m->fx->cur_file);
            if (ec && calc_set_has(ec->used_types, calc_sym(ty))) is_struct = true;
        }
        free(ty);
        if (is_struct) {
            char *g2 = pyre_m_group(dm, 2), *init = pyre_m_start(dm, 3) >= 0 ? pyre_m_group(dm, 3) : NULL;
            StrList parts = util_py_split(g2, ",");
            StrList names = {0};
            st = RS_OK;
            pyre_match_free(dm);
            for (size_t i = 0; i < parts.n; i++) {
                char *a = util_py_strip(parts.v[i]), *b;
                const char *p = a;
                while (*p == '*') p++;
                b = util_py_strip(p);
                strlist_push(&names, b);
                free(a);
                free(b);
            }
            for (size_t i = 0; i < parts.n && st == RS_OK; i++)
                if (!strchr(parts.v[i], '*')) {
                    char *c = clip(text, 50);
                    st = rr_unknown("a float struct held by value: %s", c);
                    free(c);
                }
            for (size_t i = 0; i < names.n && st == RS_OK; i++) calc_map_set(vars, calc_sym(names.v[i]), calc_none());
            if (st == RS_OK && init) {
                if (names.n != 1) {
                    char *c = clip(text, 50);
                    st = rr_unknown("a declaration the run does not read: %s", c);
                    free(c);
                } else {
                    RrExpr id;
                    CalcVal v, got;
                    memset(&id, 0, sizeof id);
                    id.kind = RX_ID;
                    id.s = calc_sym(names.v[0]);
                    fe_init(&e, m, vars, fn);
                    st = routine_run_parse_expr(init, &tree);
                    if (st == RS_OK) st = fe_ev(&e, tree, &v);
                    if (st == RS_OK) st = fe_store(&e, &id, v, &got);
                }
            }
            strlist_free(&parts);
            strlist_free(&names);
            free(g2);
            free(init);
            if (st != RS_OK) return st;
            *taken = true;
            *out = calc_none();
            return RS_OK;
        }
        pyre_match_free(dm);
    }
    if ((st = routine_run_parse_expr(text, &tree)) != RS_OK) return st;
    fe_init(&e, m, vars, fn);
    if (!fe_floaty(&e, tree)) return RS_OK;
    *taken = true;
    return fe_ev(&e, tree, out);
}

/* ---- the engine calls ---- */

/* src/o_sub1.c:207-218: sets spd.x/spd.y from dir (32 steps/circle) and acc, then adds spd to pos. */
static RrStatus c_dir_spd_move(const RrCall *self, RrMachine *m, RrWork *w,
                               const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    bool fx_work = m->preview && m->fx && m->fx->cur_file && w->fx && w->fx->linked;
    bool storm_lattack = m->preview && m->data->char_id == 0x2a && w == m->fighter &&
        m->cur_func && !strcmp(m->cur_func, "lattack_spd_set");
    if ((!fx_work && !storm_lattack) || n != 2 ||
        a[0].kind != CV_WORK || a[0].u.work != w || a[1].kind != CV_INT)
        return rr_unknown("unreviewed dir_spd_move call");
    int64_t spd16 = routine_run_wrap(a[1].u.i, 16, true);
    CalcVal dir = routine_run_work_get(w, calc_sym("dir"));
    CalcVal ax = rrf_fget(m, w, "acc.x"), ay = rrf_fget(m, w, "acc.y");
    if (calc_set_has(w->poisoned, calc_sym("dir")) || dir.kind != CV_INT ||
        ax.kind != CV_F32 || ay.kind != CV_F32)
        return rr_unknown("unknown dir_spd_move direction or acceleration");
    uint16_t angle = (uint16_t)(((40 - dir.u.i) & 31) << 11);
    int c = angle;
    if (c > 0x8000) c = 0x10000 - c;
    float s = (float)spd16 * 256.0f;
    float vx = s*rrf_preview_nlsin((uint16_t)(0x4000-c))*1000.0f/100000.0f/256.0f*1.6666666f+ax.u.f;
    float vy = s*rrf_preview_nlsin(angle)*1000.0f/125000.0f/256.0f*2.142857f+ay.u.f;
    CalcVal x = rrf_fget(m,w,"pos.x"), y = rrf_fget(m,w,"pos.y"), p;
    RrStatus st;
    if ((st=rrf_fset(m,w,"spd.x",calc_f32(vx))) != RS_OK ||
        (st=rrf_fset(m,w,"spd.y",calc_f32(vy))) != RS_OK) return st;
    if ((st=rrf_arith("+",x,calc_f32(vx),&p)) != RS_OK ||
        (st=rrf_fset(m,w,"pos.x",p)) != RS_OK ||
        (st=rrf_arith("+",y,calc_f32(vy),&p)) != RS_OK ||
        (st=rrf_fset(m,w,"pos.y",p)) != RS_OK) return st;
    *out=calc_none();
    return RS_OK;
}


/* src/o_sub1.c:223-232: dir_move of a live effect work moving itself (src/shl16_01.c:136, src/pls36_03.c:129), as
 * rrf_preview_dir_move steps it for the fighter's own cases. */
static RrStatus c_dir_move(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    if (!m->preview || !w->fx || !w->fx->linked || n != 2 || a[0].kind != CV_WORK || a[0].u.work != w)
        return rr_unknown("a dir_move of a work the run does not hold");
    *out = calc_none();
    return rrf_preview_dir_move(m, a[0], a[1]);
}
static RrStatus ground(RrMachine *m, RrWork *w, CalcVal *out)
{
    *out = rrf_fget(m, w, "ground_y");
    if (out->kind == CV_NONE) return rr_unknown("a landing test on a ground_y the run does not hold");
    return RS_OK;
}

static RrStatus land(RrMachine *m, RrWork *w)
{
    CalcVal g;
    RrStatus st;
    if ((st = ground(m, w, &g)) != RS_OK || (st = rrf_fset(m, w, "pos.y", g)) != RS_OK) return st;
    calc_map_set(w->fields, calc_sym("sjump_flag"), calc_int(0));
    calc_map_set(w->fields, calc_sym("hop_stop_cnt"), calc_int(0));
    calc_map_set(w->fields, calc_sym("air_guard_cnt"), calc_int(0));
    return RS_OK;
}

bool rrf_is_special(RrMachine *m)
{
    char name[32];
    SmapVal fv, v;
    const StrMap *tabs;
    size_t it = 0;
    const char *k;
    snprintf(name, sizeof name, "pl%02x_sp_atck", (int)m->data->char_id);
    if (!smap_get(m->funcs, name, &fv) || !m->entry || !m->entry[0]) return false;
    if (code_timing_local_tables(fv.p, &tabs) != CT_OK) util_die("routine_run_float: _local_tables of %s failed", name);
    while (smap_next(tabs, &it, &k, &v)) {
        const StrList *l = v.p;
        for (size_t i = 0; i < l->n; i++)
            if (!strcmp(l->v[i], m->entry)) return true;
    }
    return false;
}

/* pl_stance and the other direct writes of w.fields */
static void put_field(RrWork *w, const char *name, int64_t v) { calc_map_set(w->fields, calc_sym(name), calc_int(v)); }

RrStatus rrf_preview_jump_start(RrMachine *m, const char *source_root, unsigned direction)
{
    CharPropsInts speed = {0}, limits = {0}, body = {0};
    SrcPatchErr err = {0};
    RrStatus st = RS_OK;
    RrWork *w = m->fighter;
    int64_t cid = m->data->char_id;
    if (cid < 0 || cid >= 59 || direction > 2 || !source_root ||
        !char_props_table_values(source_root, "src/chrmove.c", "jump_spd_tbl", &speed, &err) ||
        !char_props_table_values(source_root, "src/chrmove.c", "jump_limit_tbl", &limits, &err) ||
        speed.n < (size_t)(cid * 12 + direction * 4 + 4) || limits.n < (size_t)(cid * 2 + 2)) {
        st = rr_unknown("the preview cannot read the character's normal jump tables");
        goto done;
    }
    const int64_t *p = speed.v + cid * 12 + direction * 4, *lim = limits.v + cid * 2;
    /* pl_act.c:1373-1397 and pl_sub.c:793-821. Normal jump, no speed boost.
     * The attack may start on the first airborne tick, before pl_jump_move. */
    CalcVal dir = routine_run_work_get(w, calc_sym("pl_dir"));
    if (dir.kind != CV_INT || (dir.u.i != 0 && dir.u.i != 1) || p[0] <= 0 || p[1] >= 0) {
        st = rr_unknown("the preview cannot establish a normal jump's facing or vertical rates");
        goto done;
    }
    float sx = (float)p[2] * 1.6666666f / 256.0f;
    float ax = (float)p[3] * 1.6666666f / 256.0f;
    float lo = (float)lim[0] * 1.6666666f / 256.0f;
    float hi = (float)lim[1] * 1.6666666f / 256.0f;
    if (dir.u.i) { sx = -sx; ax = -ax; }
    if (lo > hi) { st = rr_unknown("invalid jump speed limits"); goto done; }
    const char *names[] = {"ground_y", "pos.y", "pos.x", "spd.y", "acc.y", "spd.x", "acc.x"};
    float values[] = {0.0f, 0.0f, 0.0f, (float)p[0] * 2.142857f / 256.0f,
                      (float)p[1] * 2.142857f / 256.0f, sx, ax};
    for (size_t i = 0; i < sizeof values / sizeof *values; i++)
        if ((st = rrf_fset(m, w, names[i], calc_f32(values[i]))) != RS_OK) goto done;
    /* pl_sub.c:377-402, pl_data_tbl.c:150-152. Ordinary playable
     * neutral takeoff at ground y=0, with the normal body scale. The
     * source body table is required before any geometric helper may
     * read these dimensions. Leave missing/unsupported geometry unknown. */
    if ((cid < 0x18 || cid > 0x1a) &&
        char_props_table_values(source_root, "src/chrdef.c", "pl_size_tbl", &body, &err) &&
        body.n == 59 * 4) {
        const char *fields[] = {"size_top", "size_bottom", "size_front", "size_back"};
        for (size_t i = 0; i < 4; i++) put_field(w, fields[i], body.v[cid * 4 + i]);
        if ((st = rrf_fset(m, w, "scale.y", calc_f32(1.0f))) != RS_OK) goto done;
    }
    put_field(w, "jump_dir", (int)direction - 1);
    put_field(w, "sjump_flag", 0);
    put_field(w, "speed_up_flag", 0);
    put_field(w, "fly_flag", 0);
    put_field(w, "jump_move_flag", 0);
    put_field(w, "jump_hit_flag", 0);
    put_field(w, "hop_stop_cnt", 0);
    put_field(w, "air_guard_cnt", 0);
    m->preview_jump_lo = lo;
    m->preview_jump_hi = hi;
    m->preview_jump = true;
done:
    src_patch_err_free(&err);
    VEC_FREE(&speed);
    VEC_FREE(&limits);
    VEC_FREE(&body);
    return st;
}

/* pl_main.c:524-542: on idle airborne ticks the attack check precedes
 * pl_jump_move. Advance only the neutral jump's vertical physics to the
 * first eligible attack tick, excluding the preceding idle ticks. */
RrStatus rrf_preview_jump_to_height(RrMachine *m, float height)
{
    RrWork *w = m->fighter;
    CalcVal y = rrf_fget(m,w,"pos.y"), sy = rrf_fget(m,w,"spd.y");
    CalcVal ay = rrf_fget(m,w,"acc.y"), sx = rrf_fget(m,w,"spd.x");
    if (!m->preview_jump || !isfinite(height) || height <= 0 ||
        !is_flt(y) || !is_flt(sy) || !is_flt(ay) || !is_flt(sx) ||
        as_float(sx) != 0 || as_float(ay) >= 0)
        return rr_unknown("high normal requires a neutral ascending jump");
    for (unsigned t = 0; t < 600; ++t) {
        if (as_float(y) > height) {
            RrStatus st = rrf_fset(m,w,"pos.y",y);
            return st == RS_OK ? rrf_fset(m,w,"spd.y",sy) : st;
        }
        if (as_float(sy) <= 0) break;
        RrStatus st = rrf_arith("+",y,sy,&y);
        if (st != RS_OK) return st;
        st = rrf_arith("+",sy,ay,&sy);
        if (st != RS_OK) return st;
    }
    return rr_unknown("height not reached during ascending neutral jump");
}

/* An air special's preview (RR_PREVIEW_JUMP_PEAK, the user's ruling: "jump's peak"): the neutral normal jump from the
 * round-start place, the move's command on the jump's top frame. Called after rrf_preview_jump_start(.., 0), which
 * leaves the fighter as on the first airborne tick (pos.y 0, spd.y and acc.y from jump_spd_tbl, src/chrmove.c:195,
 * read by jump_spd_from, src/pl_sub.c:793-813, from act_jump, src/pl_act.c:1366-1397, with jump_dir -1 for a
 * neutral stick, src/pl_act.c:1380-1383), and after the fight camera's round start (routine_run_run.c).
 *
 * Each airborne frame the command check runs first (pl_wait_com_ck -> TBL_COM_CK, src/pl_main.c:227,
 * src/pl_act.c:1790-1797), then act_jump_air moves the fighter (pl_jump_move, src/pl_sub.c:889-920: pos.y += spd.y,
 * spd.y += acc.y, spd.x clamped to jump_limit_tbl and added to pos.x), then the camera follows (scr_move after the
 * fighters, src/all_move.c:18,34). acc.y is negative, so pos.y grows while spd.y > 0. The top frame is the first frame
 * whose command check sees spd.y <= 0: it starts at the greatest pos.y the jump reaches, and the frame before it is
 * the last one on which the fighter rises. So this plays pl_jump_move and the camera's step once per frame while
 * spd.y > 0 and stops there; the move's command is then accepted with that pos.y and spd.y. The ground takeoff
 * frames before the first airborne one move neither the fighter (pos.y stays 0) nor the camera (both fighters at
 * their round-start places hold the camera's goal at its round-start eye), so they are not played. Other per-frame
 * work (the character's main, the act's animation, the timers at their round-start 0) is not played: false if a
 * value a shot reads changes during the rise. */
RrStatus rrf_preview_jump_to_peak(RrMachine *m)
{
    RrWork *w = m->fighter;
    CalcVal y = rrf_fget(m,w,"pos.y"), sy = rrf_fget(m,w,"spd.y"), ay = rrf_fget(m,w,"acc.y");
    CalcVal x = rrf_fget(m,w,"pos.x"), sx = rrf_fget(m,w,"spd.x");
    CalcVal dir = routine_run_work_get(w, calc_sym("pl_dir"));
    if (!m->preview_jump || !is_flt(y) || !is_flt(sy) || !is_flt(ay) || !is_flt(x) || !is_flt(sx) ||
        as_float(y) != 0 || as_float(sy) <= 0 || as_float(ay) >= 0 || dir.kind != CV_INT ||
        (dir.u.i != 0 && dir.u.i != 1) || calc_set_has(w->poisoned, calc_sym("pos.x")) ||
        calc_set_has(w->poisoned, calc_sym("pos.y")))
        return rr_unknown("the jump's peak requires a neutral jump on its first airborne tick");
    /* pl_jump_move's clamp of spd.x (src/pl_sub.c:907-919) with the normal jump's limits */
    float lo = m->preview_jump_lo, hi = m->preview_jump_hi;
    if (dir.u.i) { float t = lo; lo = -hi; hi = -t; }
    for (unsigned t = 0; t < 600; ++t) {
        if (!(as_float(sy) > 0)) {
            RrStatus st = rrf_fset(m,w,"pos.y",y);
            if (st == RS_OK) st = rrf_fset(m,w,"spd.y",sy);
            if (st == RS_OK) st = rrf_fset(m,w,"pos.x",x);
            return st == RS_OK ? rrf_fset(m,w,"spd.x",sx) : st;
        }
        RrStatus st = rrf_arith("+",y,sy,&y);
        if (st == RS_OK) st = rrf_arith("+",sy,ay,&sy);
        if (st != RS_OK) return st;
        float s = as_float(sx);
        if (lo > s) s = lo;
        if (s > hi) s = hi;
        sx = calc_f32(s);
        if ((st = rrf_arith("+",x,sx,&x)) != RS_OK) return st;
        /* the camera's frame (rrx_preview_cam_step): scr_x_normal follows both fighters, the opponent still at its
         * round-start place; scr_y_normal follows this fighter's top (src/scr.c:842-890) */
        if (m->preview_cam_fixed) continue;
        if (m->preview_cam_x_ok)
            rrv_cam_x_normal(as_float(x), m->preview_cam_rival_x, &m->preview_cam_goal_x, &m->preview_cam_eye_x);
        if (m->preview_cam_y_ok) {
            volatile float top = as_float(y) + m->preview_cam_self_top;
            rrv_cam_y_follow(top, true, NULL, &m->preview_cam_eye_y);
        }
    }
    return rr_unknown("the neutral jump did not reach its peak");
}

/* o_sub1.c:171-178. Despite its name this is a stage-top test, not
 * pl_land_ck. Only a preview with actual body and position state may
 * take the branch. Use the same initialized stage top as RX_MEM. */
static RrStatus c_preview_ground_ck(const RrCall *self, RrMachine *m, RrWork *w,
                                    const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    /* A shot's own test (src/shl31_01.c:168 ground_ck( ew )): scr_work.stage_top is written only by the round's
     * screen setup (src/scr.c:364), so the test of a live effect work needs only its own pos.y, scale.y and
     * size_bottom, read as the screen checks read them (routine_run_effects_walk.c). */
    if (m->preview && n == 1 && routine_run_is_work(a[0]) && a[0].u.work == w && w != m->fighter && w->fx &&
        w->fx->linked) {
        CalcVal y = rrf_fget(m, w, "pos.y"), scale = rrf_fget(m, w, "scale.y");
        CalcVal bottom = routine_run_work_get(w, calc_sym("size_bottom"));
        if (y.kind != CV_F32 || scale.kind != CV_F32 || bottom.kind != CV_INT || !isfinite(y.u.f) ||
            !isfinite(scale.u.f) || calc_set_has(w->poisoned, calc_sym("size_bottom")))
            return rr_unknown("ground_ck of a work whose height, scale or size_bottom the run does not hold");
        const float h = -16.0f * 2.142857f + (float)(uint8_t)bottom.u.i * scale.u.f * 2.142857f;
        const float top = 900.0f + 98.4f + 240.0f;
        if (!isfinite(h) || !isfinite(y.u.f + h)) return rr_unknown("ground_ck geometry overflow");
        *out = calc_int(!(y.u.f + h > top));
        return RS_OK;
    }
    if (!m->preview_jump || w != m->fighter || n != 1 ||
        !routine_run_is_work(a[0]) || a[0].u.work != w)
        return rr_unknown("ground_ck requires modeled neutral-jump geometry");
    CalcVal y = rrf_fget(m, w, "pos.y"), scale = rrf_fget(m, w, "scale.y"), bottom;
    RrStatus st = routine_run_read(m, a[0], calc_sym("size_bottom"), &bottom);
    if (st != RS_OK) return st;
    if (y.kind != CV_F32 || scale.kind != CV_F32 || bottom.kind != CV_INT ||
        bottom.u.i < 0 || bottom.u.i > 255 || !isfinite(y.u.f) ||
        !isfinite(scale.u.f) || scale.u.f <= 0.0f || not_known(m, w, "size_bottom"))
        return rr_unknown("ground_ck requires known body size, scale and position");
    const float h = -16.0f * 2.142857f + (float)bottom.u.i * scale.u.f * 2.142857f;
    const float top = 900.0f + 98.4f + 240.0f;
    if (!isfinite(h) || !isfinite(y.u.f + h)) return rr_unknown("ground_ck geometry overflow");
    *out = calc_int(y.u.f + h <= top);
    return RS_OK;
}

static bool jump_field_is(RrWork *w, const char *name, int64_t expected)
{
    CalcSym sym = calc_sym(name);
    return !calc_set_has(w->poisoned, sym) && routine_run_val_eq(routine_run_work_get(w, sym), calc_int(expected));
}

static RrStatus c_preview_jump_move(const RrCall *self, RrMachine *m, RrWork *w,
                                   const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self; (void)a;
    bool drill = m->preview_corner_whiff && m->cur_func && !strcmp(m->cur_func,"drill_fly") &&
        ((m->preview_assist && m->data->char_id == 0x07) || m->preview_drill_cmd);
    if ((!m->preview_jump && !drill) || w != m->fighter || n != 1 ||
        !jump_field_is(w, "sjump_flag", 0) || !jump_field_is(w, "speed_up_flag", 0))
        return rr_unknown("pl_jump_move requires a modeled normal-speed jump");
    float jump_lo = m->preview_jump_lo, jump_hi = m->preview_jump_hi;
    if (drill) {
        /* drill_fly supplies its own airborne rates, not a normal takeoff.
         * pl_sub.c:898-920 still applies the ordinary jump speed clamp. */
        CharPropsInts limits = {0};
        SrcPatchErr err = {0};
        /* pl_jump_move indexes the table by pl_type * 2 (pl_sub.c:909);
         * both drill characters have pl_type equal to their character id. */
        size_t lim = (size_t)m->data->char_id * 2;
        bool valid = char_props_table_values(m->preview_source_root,"src/chrmove.c","jump_limit_tbl",&limits,&err) &&
            limits.n >= lim + 2;
        if (valid) {
            jump_lo = (float)limits.v[lim] * 1.6666666f / 256.0f;
            jump_hi = (float)limits.v[lim + 1] * 1.6666666f / 256.0f;
            valid = jump_lo <= jump_hi;
        }
        VEC_FREE(&limits);
        src_patch_err_free(&err);
        if (!valid) return rr_unknown("Drill Claw normal jump limits unavailable");
    }
    *out = calc_none();
    if (jump_field_is(w, "jump_move_flag", 1)) return RS_OK;
    if (!jump_field_is(w, "jump_move_flag", 0)) return rr_unknown("unknown jump_move_flag");
    put_field(w, "jump_move_flag", 1);
    /* pl_sub.c:894-920: position before velocity, once per tick. */
    CalcVal y = rrf_fget(m, w, "pos.y"), sy = rrf_fget(m, w, "spd.y");
    CalcVal ay = rrf_fget(m, w, "acc.y"), x = rrf_fget(m, w, "pos.x"), sx = rrf_fget(m, w, "spd.x");
    CalcVal next;
    RrStatus st;
    if (y.kind == CV_NONE || sy.kind == CV_NONE || ay.kind == CV_NONE)
        return rr_unknown("pl_jump_move has unknown vertical physics at tick %d (%s%s%s)", m->tick,
                          y.kind == CV_NONE ? "position " : "", sy.kind == CV_NONE ? "velocity " : "",
                          ay.kind == CV_NONE ? "acceleration" : "");
    if ((st = rrf_arith("+", y, sy, &next)) != RS_OK || (st = rrf_fset(m, w, "pos.y", next)) != RS_OK ||
        (st = rrf_arith("+", sy, ay, &next)) != RS_OK || (st = rrf_fset(m, w, "spd.y", next)) != RS_OK) return st;
    /* Facing changes alter the horizontal clamp. Preserve unknowns instead of
     * inventing a position when a character's main routine obscures it. */
    if (sx.kind != CV_NONE) {
        CalcVal dir = routine_run_work_get(w, calc_sym("pl_dir"));
        if (calc_set_has(w->poisoned, calc_sym("pl_dir")) || dir.kind != CV_INT || (dir.u.i != 0 && dir.u.i != 1)) sx = calc_none();
        else {
            float lo = jump_lo, hi = jump_hi;
            if (dir.u.i) { float t = lo; lo = -hi; hi = -t; }
            float v = (float)rrf_as_double(sx);
            sx = calc_f32(v < lo ? lo : v > hi ? hi : v);
        }
    }
    if ((st = rrf_fset(m, w, "spd.x", sx)) != RS_OK || (st = rrf_arith("+", x, sx, &next)) != RS_OK)
        return st;
    return rrf_fset(m, w, "pos.x", next);
}

/* pl_sub.c:1754: abs(target.x - fighter.x) > range. At normal attack
 * entry, test both explicit relative-distance scenarios. The caller checks
 * the selected animation against the recipe. No target coordinates are
 * fabricated; later distance checks or a second check remain unsupported. */
static RrStatus c_preview_far_ck(const RrCall *self, RrMachine *m, RrWork *w,
                                 const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    if (!m->preview || w != m->fighter || m->tick != 1 || m->preview_range_used ||
        (m->preview_range != 1 && m->preview_range != 2) || n != 2 ||
        !routine_run_is_work(a[0]) || a[0].u.work != w || !routine_run_is_num(a[1]))
        return rr_unknown("pl_far_ck requires an explicit normal-entry range scenario");
    double range = a[1].kind == CV_INT ? (double)a[1].u.i : rrf_as_double(a[1]);
    if (!isfinite(range) || range <= 0.0 || range >= FLT_MAX)
        return rr_unknown("pl_far_ck has no established positive range");
    m->preview_range_used = true;
    *out = calc_int(m->preview_range == 2);
    return RS_OK;
}

/* pl_sub.c:1767-1774: the near scenario is inside both bounds;
 * the far scenario is already beyond the horizontal bound. No later
 * opponent position or second range decision is inferred. */
static RrStatus c_preview_far_xy_ck(const RrCall *self, RrMachine *m, RrWork *w,
                                    const CalcVal *a, size_t n, CalcVal *out)
{
    if (n != 3 || !routine_run_is_num(a[2]))
        return rr_unknown("pl_far_xy_ck has no established vertical range");
    double y = as_float(a[2]);
    if (!isfinite(y) || y <= 0.0 || y >= FLT_MAX)
        return rr_unknown("pl_far_xy_ck has no established positive vertical range");
    return c_preview_far_ck(self, m, w, a, 2, out);
}

/* s_pl10.c:9-14 and s_pl18.c:10-15: consume the signed animation
 * displacement, applying its facing-dependent horizontal movement. A
 * missing starting position stays unknown; clearing cg_rival is still exact. */
static RrStatus c_preview_cg_move_x(const RrCall *self, RrMachine *m, RrWork *w,
                                    const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    if (!m->preview || (m->data->char_id != 0x10 && m->data->char_id != 0x18) ||
        w != m->fighter || n != 1 || !routine_run_is_work(a[0]) || a[0].u.work != w)
        return rr_unknown("CG_MOVE_X requires the reviewed fighter macro");
    CalcVal rival = routine_run_work_get(w, calc_sym("cg_rival"));
    if (rival.kind != CV_INT || calc_set_has(w->poisoned, calc_sym("cg_rival")))
        return rr_unknown("CG_MOVE_X has unknown animation displacement");
    *out = calc_none();
    if (!rival.u.i) return RS_OK;
    CalcVal dir = routine_run_work_get(w, calc_sym("disp_dir")), next = calc_none();
    RrStatus st;
    if (dir.kind == CV_INT && !calc_set_has(w->poisoned, calc_sym("disp_dir"))) {
        float dx = (float)routine_run_wrap(rival.u.i, 16, true) * 1.6666666f;
        st = rrf_arith(dir.u.i ? "-" : "+", rrf_fget(m, w, "pos.x"), calc_f32(dx), &next);
        if (st != RS_OK) return st;
    }
    if ((st = rrf_fset(m, w, "pos.x", next)) != RS_OK) return st;
    return routine_run_work_set(m, w, calc_sym("cg_rival"), calc_int(0));
}

static RrStatus c_preview_sjump_top(const RrCall *self, RrMachine *m, RrWork *w,
                                  const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self; (void)a;
    if (!m->preview_jump || w != m->fighter || n != 1 || !jump_field_is(w, "sjump_flag", 0))
        return rr_unknown("pl_sjump_top_ck requires a modeled jump state");
    *out = calc_none(); /* pl_sub.c:1066-1071: the branch is only for sjump_flag == 1. */
    return RS_OK;
}

static RrStatus c_rate_clr_x(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    RrStatus st;
    (void)self, (void)a, (void)n;
    if ((st = rrf_fset(m, w, "spd.x", calc_f32(0.0f))) != RS_OK || (st = rrf_fset(m, w, "acc.x", calc_f32(0.0f))) != RS_OK) return st;
    *out = calc_none();
    return RS_OK;
}

static RrStatus c_land_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    CalcVal act = calc_none(), y, g, c, fly = calc_int(0);
    RrStatus st;
    bool has_act = calc_map_get(w->fields, calc_sym("act_st"), &act);
    (void)self, (void)a, (void)n;
    if (act.kind == CV_NONE && !has_act && rrf_is_special(m)) act = calc_int(N_SPECIAL);
    if (act.kind == CV_NONE) return rr_unknown("pl_land_ck reads act_st, which the run does not hold");
    bool normal = act.kind == CV_INT && act.u.i == N_NML_ATCK;
    if (normal && (!m->preview_jump || m->has_guard || !jump_field_is(w, "hit_flag", 0)))
        return rr_unknown("pl_land_ck of a normal attack reads hit_flag and the opponent's guard_cnt");
    y = rrf_fget(m, w, "pos.y");
    if (y.kind == CV_NONE) return rr_unknown("a landing test on a height the run does not hold (pl_land_ck)");
    if ((st = ground(m, w, &g)) != RS_OK) return st;
    /* pl_act.c:1048-1054: a whiff against a nonguarding opponent lands
     * 20 dots below the ground threshold; the actual landing snaps to ground. */
    if (normal && (st = rrf_arith("+", g, calc_f32(-20.0f * 2.142857f), &g)) != RS_OK) return st;
    if ((st = rrf_compare(">", y, g, &c)) != RS_OK) return st;
    if (c.u.i) {
        put_field(w, "pl_stance", STANCE_AIR);
        *out = calc_int(0);
        return RS_OK;
    }
    if ((st = ground(m, w, &g)) != RS_OK || (st = rrf_fset(m, w, "pos.y", g)) != RS_OK) return st;
    calc_map_get(w->fields, calc_sym("fly_flag"), &fly);
    if (fly.kind == CV_NONE) return rr_unknown("pl_land_ck reads fly_flag, which the run does not hold");
    if (fly.kind == CV_INT && fly.u.i) {
        *out = calc_int(0);
        return RS_OK;
    }
    if ((st = land(m, w)) != RS_OK) return st;
    put_field(w, "pl_stance", STANCE_STAND);
    *out = calc_int(1);
    return RS_OK;
}

static RrStatus c_land_y_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    CalcVal y = n > 1 ? a[1] : calc_none(), fy, g, c;
    RrStatus st;
    (void)self;
    if (y.kind == CV_NONE || !routine_run_is_num(y)) return rr_unknown("a landing test on a height the run does not hold (pl_land_y_ck)");
    if ((st = to_f32_val(y, &fy)) != RS_OK || (st = ground(m, w, &g)) != RS_OK || (st = rrf_compare(">", fy, g, &c)) != RS_OK) return st;
    if (c.u.i) {
        put_field(w, "pl_stance", STANCE_AIR);
        *out = calc_int(0);
        return RS_OK;
    }
    if ((st = land(m, w)) != RS_OK) return st;
    put_field(w, "pl_stance", STANCE_STAND);
    *out = calc_int(1);
    return RS_OK;
}

static RrStatus c_land_ck3(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    CalcVal y = rrf_fget(m, w, "pos.y"), g, c;
    RrStatus st;
    (void)self, (void)a, (void)n;
    if (y.kind == CV_NONE) return rr_unknown("a landing test on a height the run does not hold (pl_land_ck3)");
    if ((st = ground(m, w, &g)) != RS_OK || (st = rrf_compare(">", y, g, &c)) != RS_OK) return st;
    if (c.u.i) {
        *out = calc_int(0);
        return RS_OK;
    }
    if ((st = land(m, w)) != RS_OK) return st;
    *out = calc_int(1);
    return RS_OK;
}

/* The move ends at pl_land_set( pl_w ) (src/pl_act.c:1100-1121), not run here: end_land tells routine_run_tail.c,
 * which gives the landing, when the fighter's own code calls it on itself (not a shot's code, as rr_c_end,
 * routine_run_engine.c). */
static RrStatus land_end_mark(RrMachine *m, RrWork *w, const CalcVal *a)
{
    if (w == m->fighter && routine_run_is_work(a[0]) && a[0].u.work == w &&
        !(m->fx && m->fx_ops && m->fx_ops->in_effect(m)))
        m->end_land = true;
    return RS_MOVE_END;
}

static RrStatus c_land_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self, (void)m, (void)w, (void)a, (void)n, (void)out;
    /* Landing transfers to N_LAND, outside the selected attack's timeline. */
    if (m->preview_jump && w == m->fighter && n == 1) return land_end_mark(m, w, a);
    if (m->preview_corner_whiff && ((m->preview_assist && m->data->char_id == 0x07) || m->preview_drill_cmd) &&
        w == m->fighter && n == 1 && routine_run_is_work(a[0]) && a[0].u.work == w &&
        m->cur_func && !strcmp(m->cur_func,"drill_fall")) {
        /* s_pl07.c:1742-1749 has executed the ground crossing and
         * cleared all four rates. N_LAND is no longer the assist attack. */
        CalcVal y = rrf_fget(m,w,"pos.y"), g = rrf_fget(m,w,"ground_y");
        const char *rates[] = {"spd.x","spd.y","acc.x","acc.y"};
        bool stopped = true;
        for (size_t i=0; i<sizeof rates/sizeof *rates; i++) {
            CalcVal v = rrf_fget(m,w,rates[i]);
            if (v.kind != CV_F32 || v.u.f != 0.0f) stopped = false;
        }
        if (stopped && y.kind == CV_F32 && g.kind == CV_F32 && y.u.f == g.u.f &&
            jump_field_is(w,"pl_stance",STANCE_STAND)) return land_end_mark(m, w, a);
    }
    if (m->preview_corner_whiff && m->data->char_id==0x0c && w==m->fighter && n==1 &&
        routine_run_is_work(a[0]) && a[0].u.work==w &&
        !strcmp(m->cur_func,"sp_swing_end") &&
        routine_run_val_eq(routine_run_work_get(w,calc_sym("type")),calc_int(0))) {
        CalcVal y=rrf_fget(m,w,"pos.y"),g=rrf_fget(m,w,"ground_y");
        if (y.kind==CV_F32 && g.kind==CV_F32 && y.u.f==g.u.f &&
            routine_run_val_eq(routine_run_work_get(w,calc_sym("pl_stance")),calc_int(STANCE_STAND)))
            return land_end_mark(m, w, a);
    }
    if (m->preview && m->data->char_id == 0x1f && w == m->fighter && n == 1 &&
        routine_run_is_work(a[0]) && a[0].u.work == w &&
        !strcmp(m->cur_func,"missile_j_fall") && !strcmp(m->entry,"sp_missile_j")) {
        /* The ground-start jump has actually landed through pl_land_ck. */
        CalcVal y=rrf_fget(m,w,"pos.y"), g=rrf_fget(m,w,"ground_y");
        if (y.kind == CV_F32 && g.kind == CV_F32 && y.u.f == g.u.f &&
            routine_run_val_eq(routine_run_work_get(w,calc_sym("pl_stance")),calc_int(STANCE_STAND)))
            return land_end_mark(m, w, a);
    }
    return rr_unknown("pl_land_set hands the fighter to the engine's landing state (N_LAND), which the run does not play");
}

/* pl_act.c:553-565. Evaluate the real no-turn predicate for a reviewed
 * stationary round-opening attack. Do not simulate a crossover, wall
 * collision, or opponent AI with invented geometry. */
static RrStatus c_preview_turn_ck(const RrCall *self, RrMachine *m, RrWork *w,
                                 const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    if (!m->preview_stationary_rival || w != m->fighter || n != 1 ||
        !routine_run_is_work(a[0]) || a[0].u.work != w)
        return rr_unknown("pl_turn_ck requires a modeled opponent position");
    CalcVal x = rrf_fget(m,w,"pos.x"), sx = rrf_fget(m,w,"spd.x"), ax = rrf_fget(m,w,"acc.x");
    CalcVal dir = routine_run_work_get(w,calc_sym("pl_dir"));
    if (x.kind != CV_F32 || x.u.f != m->preview_start_x || sx.kind != CV_F32 || sx.u.f != 0.0f ||
        ax.kind != CV_F32 || ax.u.f != 0.0f || dir.kind != CV_INT || (dir.u.i != 0 && dir.u.i != 1) ||
        not_known(m,w,"pl_dir")) return rr_unknown("pl_turn_ck requires stationary known geometry");
    float threshold = m->preview_rival_x + (dir.u.i ? 14.0f : -14.0f) * 1.6666666f;
    if (!(dir.u.i ? x.u.f <= threshold : x.u.f > threshold))
        return rr_unknown("pl_turn_ck would enter an unmodeled turn action");
    RrStatus st = routine_run_work_set(m,w,calc_sym("disp_dir"),dir);
    if (st == RS_OK) *out = calc_int(0);
    return st;
}

/* pl_act.c:934-939: no crouch transition for an airborne fighter or
 * a released DOWN direction. The crouch action itself is outside
 * the selected attack's timeline and is not simulated here. */
static RrStatus c_preview_crouch_ck(const RrCall *self, RrMachine *m, RrWork *w,
                                   const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    if (!m->preview || w != m->fighter || n != 1 ||
        !routine_run_is_work(a[0]) || a[0].u.work != w)
        return rr_unknown("pl_crouch_ck requires a preview fighter");
    CalcVal stance, held;
    RrStatus st = routine_run_read(m, a[0], calc_sym("pl_stance"), &stance);
    if (st != RS_OK) return st;
    if (stance.kind != CV_INT) return rr_unknown("pl_crouch_ck has unknown stance");
    if (stance.u.i != STANCE_AIR) {
        st = routine_run_read(m, a[0], calc_sym("pl_new_lvbt"), &held);
        if (st != RS_OK) return st;
        if (held.kind != CV_INT || (held.u.i & 0x1000))
            return rr_unknown("pl_crouch_ck would enter an unmodeled crouch action");
    }
    *out = calc_int(0);
    return RS_OK;
}

/* pl_act.c:324-329 checks the raw held UP direction. Released UP
 * does not transition to a new jump; refuse the transition otherwise. */
static RrStatus c_preview_jump_ck(const RrCall *self, RrMachine *m, RrWork *w,
                                 const CalcVal *a, size_t n, CalcVal *out)
{
    (void)self;
    if (!m->preview || w != m->fighter || n != 1 ||
        !routine_run_is_work(a[0]) || a[0].u.work != w)
        return rr_unknown("pl_jump_ck requires a preview fighter");
    CalcVal held;
    RrStatus st = routine_run_read(m, a[0], calc_sym("pl_new_lvbt"), &held);
    if (st != RS_OK) return st;
    if (held.kind != CV_INT || (held.u.i & 0x2000))
        return rr_unknown("pl_jump_ck would enter an unmodeled jump action");
    *out = calc_int(0);
    return RS_OK;
}

static RrStatus c_brake_stop(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    CalcVal ax = rrf_fget(m, w, "acc.x"), sx = rrf_fget(m, w, "spd.x"), p, c;
    RrStatus st;
    (void)self, (void)a, (void)n;
    *out = calc_none();
    if (ax.kind != CV_NONE && rrf_as_double(ax) == 0.0) return RS_OK;
    if (ax.kind == CV_NONE || sx.kind == CV_NONE) {
        if ((st = rrf_fset(m, w, "spd.x", calc_none())) != RS_OK) return st;
        return rrf_fset(m, w, "acc.x", calc_none());
    }
    if ((st = rrf_arith("*", ax, sx, &p)) != RS_OK || (st = rrf_compare(">", p, calc_f32(0.0f), &c)) != RS_OK) return st;
    if (c.u.i) {
        if ((st = rrf_fset(m, w, "spd.x", calc_f32(0.0f))) != RS_OK) return st;
        return rrf_fset(m, w, "acc.x", calc_f32(0.0f));
    }
    return RS_OK;
}

static RrStatus c_brake_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *a, size_t n, CalcVal *out)
{
    CalcVal sx = rrf_fget(m, w, "spd.x");
    RrStatus st;
    (void)self, (void)a, (void)n;
    *out = calc_none();
    if (sx.kind == CV_NONE || rrf_as_double(sx) != 0.0) {
        if ((st = rrf_fset(m, w, "spd.x", calc_none())) != RS_OK || (st = rrf_fset(m, w, "acc.x", calc_none())) != RS_OK) return st;
    }
    if ((st = rrf_fset(m, w, "spd.y", calc_f32(0.0f))) != RS_OK) return st;
    return rrf_fset(m, w, "acc.y", calc_f32(0.0f));
}

/* A flier's height after pl_wall_ck (src/pl_main.c:272-275, src/pl_sub.c:1093-1107) in the ordinary preview, whose
 * target_w is the still opponent standing on the floor where the round starts it (pos.y 0, routine_run_value.c's
 * still_rival): with fly_flag set, wall_ng_timer and wall_wide_timer 0 (pl_main.c counts them down before the check,
 * :295-296) and routine_1 not PL_CAUGHT, d = 0 - pos.y + DOT_Y( 128 ) lowers it by d / 8 above that, else it is raised
 * by half its depth below ground_y + DOT_Y( 16 ), then held under stage_top - DOT_Y( 96 ) (stage_top is constant,
 * src/scr.c:364). The opponent's fly_screen_flag, which skips the check (:297), is 0: round start clears it
 * (src/pl_sub.c:129,148) and only a hit on it sets it (src/pl_dmg.c:1381-1421), which a still opponent does not take
 * in a whiff. False when any of these is not held: pos.y is then unknown, as before. What would make this false: an
 * opponent that is not still or not on the floor (a combo, throw, hop or corner target has its own route), or a
 * fighter the wall timers exempt. */
static bool still_rival_wall_y(RrMachine *m, RrWork *w, CalcVal fly, float *out)
{
    static const char *const zero[] = {"wall_ng_timer", "wall_wide_timer"};
    CalcVal y = rrf_fget(m, w, "pos.y"), g = rrf_fget(m, w, "ground_y"), v;
    if (!m->preview || !m->preview_cam_x_ok || m->preview_wall_target || m->preview_combo_target ||
        m->preview_hop_target || m->preview_throw_target || m->grav || m->bee || fly.kind != CV_INT ||
        calc_set_has(w->poisoned, calc_sym("fly_flag")) || y.kind != CV_F32 || g.kind != CV_F32 ||
        calc_set_has(w->poisoned, calc_sym("pos.y")) || calc_set_has(w->poisoned, calc_sym("ground_y")) ||
        calc_set_has(w->poisoned, calc_sym("pos")))
        return false;
    for (size_t i = 0; i < 2; i++) {
        v = routine_run_work_get(w, calc_sym(zero[i]));
        if (calc_set_has(w->poisoned, calc_sym(zero[i])) || !routine_run_val_eq(v, calc_int(0))) return false;
    }
    v = routine_run_work_get(w, calc_sym("routine_1"));
    if (calc_set_has(w->poisoned, calc_sym("routine_1")) || v.kind != CV_INT || v.u.i == 2) return false;
    float d = 0.0f - y.u.f + 128.0f * 2.142857f, z = y.u.f;
    if (d < 0.0f) z += d / 8.0f;
    else {
        d = z - g.u.f - 16.0f * 2.142857f;
        if (d < 0.0f) z -= d / 2.0f;
    }
    float top = 900.0f + 98.4f + 240.0f - 96.0f * 2.142857f;
    if (z > top) z = top;
    *out = z;
    return true;
}

/* The screen's edges after the fighter's action in the ordinary preview (the anchored run from the round-start places,
 * whose camera the run follows: preview_cam_x_ok, rrx_preview_cam_step). After the action pl_move_fight runs pl_wall_ck
 * (src/pl_main.c:273-276), whose second half holds pos.x between the camera's eye[0].x - 285 and eye[0].x + 285 and sets
 * wall_flag (src/pl_sub.c:1108-1119): it compares the Sint32 values, then puts the Float edge. eye[0].x is the camera's
 * of the frame before, since scr_move runs after the players' moves (src/all_move.c:18,34): preview_cam_eye_x, which
 * rrx_after_fighter steps after this hook, the round-start rest 0 on the first frame (src/scr.c:309-368). Only with
 * wall_ng_timer and wall_wide_timer held at 0 (routine_run_round.c; only the counts of pl_main.c:271-272 come between,
 * which leave 0): with either set pl_wall_ck returns (:1095-1096) and pl_wall_wide_ck clamps with 293.33334 instead
 * (:1132-1154), which this leaves as before. The opponent's fly_screen_flag, which skips both checks (pl_main.c:273),
 * is 0 (still_rival_wall_y). Not in a corner, wall-cling, throw, combo, hop, guard, Hyper Grav, Killer Bee, Maximum
 * Spider or Carbonadium Coil run (each has its own route or opponent) nor with the dynamic camera (rrx_camera_frame).
 * pl_push against the still opponent (src/pl_sub.c:589-641, run after both checks by pl_push_ck, src/pl_tag.c:222) is
 * not modelled: the preview holds no contact. What would make it false: an eye the run does not follow (a move's write
 * of the camera clears preview_cam_x_ok), an opponent that moves, or a hit stop (src/pl_main.c:237-244 skips the
 * counts, not the checks). */
static RrStatus still_rival_wall_x(RrMachine *m, RrWork *w)
{
    static const char *const zero[] = {"wall_ng_timer", "wall_wide_timer"};
    if (!m->preview || !m->preview_cam_x_ok || m->preview_cam_throw || m->preview_corner_whiff ||
        m->preview_wall_action || m->preview_wall_target || m->preview_combo_target || m->preview_hop_target ||
        m->preview_throw_target || m->grav || m->bee || m->maximum || m->preview_coil || m->has_guard ||
        m->preview_dynamic_camera)
        return RS_OK;
    for (size_t i = 0; i < 2; i++) {
        CalcVal v = routine_run_work_get(w, calc_sym(zero[i]));
        if (calc_set_has(w->poisoned, calc_sym(zero[i])) || !routine_run_val_eq(v, calc_int(0))) return RS_OK;
    }
    CalcVal x = rrf_fget(m, w, "pos.x");
    if (x.kind != CV_F32 || !isfinite(x.u.f) || calc_set_has(w->poisoned, calc_sym("pos.x")) ||
        calc_set_has(w->poisoned, calc_sym("pos")))
        return RS_OK;
    float px = x.u.f;
    int flag = 0;
    rrv_wall_ck(m->preview_cam_eye_x, &px, &flag);
    RrStatus st = RS_OK;
    if (px != x.u.f) st = rrf_fset(m, w, "pos.x", calc_f32(px));
    if (st == RS_OK) st = routine_run_work_set(m, w, calc_sym("wall_flag"), calc_int(flag));
    return st;
}

static RrStatus after_fighter(RrMachine *m, int tick)
{
    RrWork *w = m->fighter;
    CalcVal fly = calc_int(0);
    calc_map_get(w->fields, calc_sym("fly_flag"), &fly);
    if (!(fly.kind == CV_INT && fly.u.i == 0)) {
        /* pl_main.c:275-277, pl_sub.c:1089-1107: ordinary wall check
         * raises a flying fighter toward ground + DOT_Y(16), or lowers
         * it toward the grounded rival. The neutral fresh Beat route
         * has no wall exemption, catch or directional movement. */
        if (m->preview && m->entry && !strcmp(m->entry,"sp_beat") &&
            (m->data->char_id == 0x1c || m->data->char_id == 0x1d) &&
            m->preview_wall_target && fly.kind == CV_INT && fly.u.i == 1) {
            CalcVal y=rrf_fget(m,w,"pos.y"), g=rrf_fget(m,w,"ground_y");
            CalcVal ey=rrf_fget(m,m->preview_wall_target,"pos.y");
            if (y.kind != CV_F32 || g.kind != CV_F32 || ey.kind != CV_F32)
                return rr_unknown("Beat Plane wall clamp requires known heights");
            float d=ey.u.f-y.u.f+128.0f*2.142857f, z=y.u.f;
            if(d<0.0f) z+=d/8.0f;
            else { d=z-g.u.f-16.0f*2.142857f; if(d<0.0f) z-=d/2.0f; }
            float top=900.0f+98.4f+240.0f-96.0f*2.142857f;
            if(z>top) z=top;
            return rrf_fset(m,w,"pos.y",calc_f32(z));
        }
        RrMoved mv;
        float z;
        RrStatus st = rrf_fset(m, w, "pos.y", still_rival_wall_y(m, w, fly, &z) ? calc_f32(z) : calc_none());
        if (st != RS_OK) return st;
        mv.tick = tick;
        mv.kind = calc_sym("set");
        VEC_PUSH(&m->moved, mv);
    }
    return still_rival_wall_x(m, w);
}

static void result(RrMachine *m, RrRoutineRun *res)
{
    bool main_pos = false;
    res->moved.n = 0;
    if (m->main_writes) {
        size_t it = 0;
        CalcSym k;
        while (calc_set_next(m->main_writes, &it, &k))
            if (!strcmp(k, "pos") || !strncmp(k, "pos.", 4)) main_pos = true;
    }
    if (main_pos) {
        RrMoved mv;
        mv.tick = 0;
        mv.kind = calc_sym("main");
        VEC_PUSH(&res->moved, mv);
    }
    for (size_t i = 0; i < m->moved.n; i++) VEC_PUSH(&res->moved, m->moved.v[i]);
}

static const RrInertEntry float_inert[] = {
    {"pl_land_ef_set", "copies the position into a local point and makes the landing dust and its sound; writes nothing of "
                       "the fighter; src/pl_sub.c:1648-1656, src/ef_dust.c:92-98"},
    {"pl_smoke_set", "reads the frame counter, spd.x and the height, and makes slide dust in CHAIN_EF (slide_dust_set); writes "
                     "nothing of the fighter; src/pl_sub.c:1663-1669, src/ef_dust.c:148-165"},
    {"pl_smoke_set2", "reads the frame counter and makes slide dust in CHAIN_EF; writes nothing of the fighter; "
                      "src/pl_sub.c:1674-1678, src/ef_dust.c:148-165"},
    {"burst_none", "empty function; src/burst_ef.c:357-359"},
    {"burst_set", "spawns visual CHAIN_EF burst particles (smoke, ring, flash, spark) capped by vs_sys_work.burst_cnt; "
                  "writes nothing of the fighter or shots; src/burst_ef.c:368-421"},
};

void routine_run_float_install(RrHooks *h)
{
    VEC_PUSH(&h->expr, rrf_float_expr);
    calc_set_update(h->float_fields, rrf_float_members());
    routine_run_hooks_set_call(h, "pl_land_ck", c_land_ck, NULL);
    routine_run_hooks_set_call(h, "dir_spd_move", c_dir_spd_move, NULL);
    routine_run_hooks_set_call(h, "dir_move", c_dir_move, NULL);
    routine_run_hooks_set_call(h, "pl_jump_move", c_preview_jump_move, NULL);
    routine_run_hooks_set_call(h, "ground_ck", c_preview_ground_ck, NULL);
    routine_run_hooks_set_call(h, "pl_far_ck", c_preview_far_ck, NULL);
    routine_run_hooks_set_call(h, "pl_far_xy_ck", c_preview_far_xy_ck, NULL);
    routine_run_hooks_set_call(h, "CG_MOVE_X", c_preview_cg_move_x, NULL);
    routine_run_hooks_set_call(h, "pl_sjump_top_ck", c_preview_sjump_top, NULL);
    routine_run_hooks_set_call(h, "pl_land_ck3", c_land_ck3, NULL);
    routine_run_hooks_set_call(h, "pl_land_y_ck", c_land_y_ck, NULL);
    routine_run_hooks_set_call(h, "pl_land_set", c_land_set, NULL);
    routine_run_hooks_set_call(h, "pl_brake_set", c_brake_set, NULL);
    routine_run_hooks_set_call(h, "pl_brake_stop", c_brake_stop, NULL);
    routine_run_hooks_set_call(h, "pl_turn_ck", c_preview_turn_ck, NULL);
    routine_run_hooks_set_call(h, "pl_crouch_ck", c_preview_crouch_ck, NULL);
    routine_run_hooks_set_call(h, "pl_jump_ck", c_preview_jump_ck, NULL);
    routine_run_hooks_set_call(h, "RATE_CLR_X", c_rate_clr_x, NULL);
    smap_del(&h->inert, "pl_brake_set");
    smap_del(&h->inert, "pl_brake_stop");
    for (size_t i = 0; i < sizeof float_inert / sizeof float_inert[0]; i++)
        smap_set(&h->inert, float_inert[i].name, smap_val_p((void *)float_inert[i].reason));
    VEC_PUSH(&h->after_fighter, after_fighter);
    VEC_PUSH(&h->result, result);
}
