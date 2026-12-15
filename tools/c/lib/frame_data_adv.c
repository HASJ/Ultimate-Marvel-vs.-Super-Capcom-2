/* frame_data_adv: _function_bodies, code_defense, the reactions, _Anim and hit_stop_gain, row_starts,
 * compute_advantage and derive_properties of tools/move_editor/frame_data.py. See frame_data.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "frame_data.h"
#include "pyre.h"
#include "util.h"

void frame_data_named_lists_free(FdNamedLists *l)
{
    for (size_t i = 0; i < l->n; i++) {
        free(l->v[i].name);
        strlist_free(&l->v[i].list);
    }
    VEC_FREE(l);
}

/* ---- code-level defence ---- */

static size_t fd_brace_end(const char *src, size_t len, size_t i)
{
    int64_t depth = 1;
    while (depth && i < len) {
        if (src[i] == '{') depth++;
        else if (src[i] == '}') depth--;
        i++;
    }
    return i;
}

void frame_data_function_bodies(const char *src, StrMap *out)
{
    PyRe *re = pyre_cached("^(?:static\\s+)?(?:void|int|Uint\\d+|Sint\\d+)\\s+(\\w+)\\s*\\([^)]*\\)\\s*\\{", PYRE_M);
    size_t len = strlen(src);
    PyReIter *it = pyre_finditer(re, src, 0, PYRE_END);
    PyReMatch *m;
    smap_init(out);
    while ((m = pyre_iter_next(it)) != NULL) {
        size_t start = (size_t)pyre_m_end(m, 0), end = fd_brace_end(src, len, start);
        char *name = pyre_m_group(m, 1);
        SmapVal old;
        if (smap_get(out, name, &old)) free(old.p);
        smap_set(out, name, smap_val_p(util_xstrndup(src + start, end - start)));
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
}

void frame_data_function_bodies_free(StrMap *m)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(m, &it, &k, &v)) free(v.p);
    smap_free(m);
}

static bool fd_has(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

typedef struct {
    int64_t value;
    StrList macros;
} FdValueMacros;

void frame_data_code_defense(const char *repo_root, int64_t char_id, int64_t depth, FdNamedLists *out)
{
    char rel[64], fname[32], pat[160];
    char *p, *dpath, *src = NULL, *table = NULL, *head = NULL;
    StrMap funcs;
    PyReMatch *tm;
    StrList entries = {0}, lines = {0};
    VEC(FdValueMacros) values = {0};
    PyRe *armor = pyre_cached("\\b(?:pl_w|em_w)\\s*->\\s*armor_flag\\s*(?:\\|=|=)\\s*(?!0\\b)(ARMOR_\\w+|\\d+)", 0);
    PyRe *dmclr = pyre_cached("\\bdm_flag\\s*=\\s*0\\s*;", 0);
    PyRe *ident = pyre_cached("\\b([A-Za-z_]\\w*)\\b", 0);
    frame_data_named_lists_free(out);
    snprintf(rel, sizeof rel, "src/s_pl%02llx.c", (long long)char_id);
    p = util_path_join(repo_root, rel);
    snprintf(rel, sizeof rel, "include/pl%02llx_def.h", (long long)char_id);
    dpath = util_path_join(repo_root, rel);
    if (!util_file_exists(p) || !util_file_exists(dpath)) goto done;
    src = util_read_text(p);
    if (!src) util_die("cannot read %s", p);
    frame_data_function_bodies(src, &funcs);
    snprintf(fname, sizeof fname, "pl%02llx_sp_atck", (long long)char_id);
    table = frame_data_c_function_body(src, fname);
    if (!table) table = util_xstrdup("");
    tm = pyre_search(pyre_cached("pl_sp_tbl\\s*\\[[^\\]]*\\][^=]*=\\s*\\{([^}]*)\\}", 0), table, 0, PYRE_END);
    if (!tm) {
        frame_data_function_bodies_free(&funcs);
        goto done;
    }
    {
        char *g = pyre_m_group(tm, 1);
        StrList parts = util_py_split(g, ",");
        for (size_t i = 0; i < parts.n; i++) {
            char *s = util_py_strip(parts.v[i]);
            if (*s) strlist_push(&entries, s);
            free(s);
        }
        strlist_free(&parts);
        free(g);
        pyre_match_free(tm);
    }
    head = util_read_text(dpath);
    if (!head) util_die("cannot read %s", dpath);
    lines = util_py_splitlines(head, false);
    snprintf(pat, sizeof pat, "^\\s*#\\s*define\\s+(pl%02llx_sp_\\w+)\\s+(0x[0-9a-fA-F]+|\\d+)", (long long)char_id);
    for (size_t i = 0; i < lines.n; i++) {
        PyReMatch *m = pyre_match(pyre_cached(pat, 0), lines.v[i], 0, PYRE_END);
        char *num, *mac;
        int64_t v;
        size_t k;
        if (!m) continue;
        num = pyre_m_group(m, 2);
        mac = pyre_m_group(m, 1);
        if (!util_py_int(num, 0, &v)) util_die("code_defense: int(%s, 0) raises ValueError", num);
        for (k = 0; k < values.n; k++)
            if (values.v[k].value == v) break;
        if (k == values.n) {
            FdValueMacros vm = {v, {0}};
            VEC_PUSH(&values, vm);
        }
        strlist_push(&values.v[k].macros, mac);
        free(num);
        free(mac);
        pyre_match_free(m);
    }
    for (size_t idx = 0; idx < entries.n; idx++) {
        StrList flags = {0}, frontier = {0};
        StrMap seen;
        smap_init(&seen);
        strlist_push(&frontier, entries.v[idx]);
        for (int64_t step = 0; step < depth + 1; step++) {
            StrList nxt = {0};
            for (size_t fi = 0; fi < frontier.n; fi++) {
                const char *f = frontier.v[fi];
                SmapVal body;
                PyReMatch *hit;
                PyReFindall names;
                if (smap_get(&seen, f, NULL) || !smap_get(&funcs, f, &body)) continue;
                smap_set(&seen, f, smap_val_i(1));
                hit = pyre_search(armor, body.p, 0, PYRE_END);
                if (hit && !fd_has(&flags, "Armor")) strlist_push(&flags, "Armor");
                pyre_match_free(hit);
                hit = pyre_search(dmclr, body.p, 0, PYRE_END);
                if (hit && !fd_has(&flags, "NoHurt")) strlist_push(&flags, "NoHurt");
                pyre_match_free(hit);
                names = pyre_findall(ident, body.p, 0, PYRE_END);
                for (size_t k = 0; k < names.n; k++) {
                    const char *n = names.v[k * (size_t)names.width];
                    if (smap_get(&funcs, n, NULL) && !smap_get(&seen, n, NULL)) strlist_push(&nxt, n);
                }
                pyre_findall_free(&names);
            }
            strlist_free(&frontier);
            frontier = nxt;
        }
        if (flags.n) {
            for (size_t k = 0; k < values.n; k++) {
                if (values.v[k].value != (int64_t)idx) continue;
                for (size_t mi = 0; mi < values.v[k].macros.n; mi++) {
                    const char *mac = values.v[k].macros.v[mi];
                    size_t o;
                    for (o = 0; o < out->n; o++)
                        if (!strcmp(out->v[o].name, mac)) break;
                    if (o == out->n) {
                        FdNamedList nl = {util_xstrdup(mac), {0}};
                        VEC_PUSH(out, nl);
                    } else {
                        strlist_free(&out->v[o].list);
                    }
                    for (size_t fl = 0; fl < flags.n; fl++) strlist_push(&out->v[o].list, flags.v[fl]);
                }
            }
        }
        strlist_free(&flags);
        strlist_free(&frontier);
        smap_free(&seen);
    }
    for (size_t k = 0; k < values.n; k++) strlist_free(&values.v[k].macros);
    VEC_FREE(&values);
    frame_data_function_bodies_free(&funcs);
done:
    strlist_free(&entries);
    strlist_free(&lines);
    free(head);
    free(table);
    free(src);
    free(p);
    free(dpath);
}

/* ---- reactions ---- */

static const FdReactions *reactions_in_use;

const FdReactions *frame_data_reactions_use(const FdReactions *reactions)
{
    const FdReactions *before = reactions_in_use;
    reactions_in_use = reactions;
    return before;
}

int64_t frame_data_rule_reaction(int64_t char_id, int64_t atck_no, int64_t dm_no, const BounceRule *rules, size_t n_rules,
                                 bool soft_down, bool hard_down, int ground_down)
{
    bool bounce = false, hijack_ng = dm_no == 3 || dm_no == 5 || dm_no == 6 || dm_no == 12 || dm_no == 19; /* bounce_hijack_ng */
    if (!hijack_ng) {
        for (size_t i = 0; i < n_rules && !bounce; i++)
            bounce = rules[i].pl_type == char_id && rules[i].atck_no == atck_no && rules[i].prop && !rules[i].need_air;
    }
    if (bounce) return hard_down ? 21 : 2;
    if (soft_down && !hijack_ng) dm_no = 2;
    /* a knockdown of ground_hit_rules, on a reaction that ends lying down (down_reaction_ck, src/pl_bounce.c) */
    if (ground_down && (dm_no == 1 || dm_no == 2 || dm_no == 4 || dm_no == 7 || dm_no == 8 || dm_no == 10 || dm_no == 17 ||
                        dm_no == 18 || dm_no == 21))
        return ground_down == 2 ? 21 : 2;
    return dm_no;
}

int64_t frame_data_air_reaction(int64_t char_id, int64_t atck_no, int64_t dm_no, int64_t air_dm, const BounceRule *rules,
                                size_t n_rules, bool soft_down, bool hard_down)
{
    bool bounce = false, hijack_ng = dm_no == 3 || dm_no == 5 || dm_no == 6 || dm_no == 12 || dm_no == 19; /* bounce_hijack_ng */
    if (!hijack_ng) {
        for (size_t i = 0; i < n_rules && !bounce; i++)
            bounce = rules[i].pl_type == char_id && rules[i].atck_no == atck_no && rules[i].prop;
    }
    if (bounce) return hard_down ? 21 : 2;
    if (soft_down && !hijack_ng) return 2;
    return air_dm >= 0 ? air_dm : dm_no;
}



static int reactions_version;

int frame_data_reactions_version(int version)
{
    int before = reactions_version;
    reactions_version = version ? 1 : 0;
    return before;
}

int64_t frame_data_dm_no_of_version(const HitData *hit, int version)
{
    const FdReactions *r = reactions_in_use;
    if (r && r->n && (uintptr_t)hit >= (uintptr_t)r->rows && (uintptr_t)hit < (uintptr_t)(r->rows + r->n))
        return version && r->dm_heavy ? r->dm_heavy[hit - r->rows] : r->dm[hit - r->rows];
    return hit->damage_type & CONST_DM_NO_MASK;
}

int64_t frame_data_dm_no_of(const HitData *hit)
{
    return frame_data_dm_no_of_version(hit, reactions_version);
}

static const char *reaction_tag_for_dm(int64_t dm, char buf[24])
{
    switch (dm) {
    case 0: return NULL;
    case 1:
    case 7: return "Launch";
    case 2:
    case 4:
    case 8:
    case 15:
    case 17:
    case 18: return "KD";
    case 21: return "HKD";
    case 24: return "OTG"; /* the hit on a fighter lying down (dm_air): no hit row has it, the reactions of that stance give it */

    case 12: return "Snap";
    case 3:
    case 16: return "Dizzy";
    case 9: return "Freeze";
    case 10: return "Wall";
    case 11: return "Bound";
    default: snprintf(buf, 24, "DM%lld", (long long)dm); return buf;
    }
}

const char *frame_data_reaction_tag(const HitData *hit, char buf[24])
{
    return reaction_tag_for_dm(frame_data_dm_no_of(hit), buf);
}

static const char *stance_hit_tag(const HitData *hit, const uint8_t *dm_arr, char buf[24])
{
    const FdReactions *r = reactions_in_use;
    int64_t dm;
    if (r && dm_arr && r->n && (uintptr_t)hit >= (uintptr_t)r->rows && (uintptr_t)hit < (uintptr_t)(r->rows + r->n))
        dm = dm_arr[hit - r->rows];
    else
        dm = hit->damage_type & CONST_DM_NO_MASK;
    return reaction_tag_for_dm(dm, buf);
}

int64_t frame_data_damage_anim_no(const HitData *hit, bool crouching)
{
    int64_t lv = hit->damage_kind & CONST_K_LV_MASK, no;
    if (crouching) {
        no = 6;
    } else {
        no = 3;
        if (!(hit->damage_kind & CONST_K_LOW) && lv) no = 0;
    }
    if (lv) {
        if (lv == 0x30) no += 2;
        else if (lv == 0x20) no += 1;
    } else {
        if (hit->power >= 5) no++;
        if (hit->power >= 12) no++;
    }
    return no;
}

/* ---- the hit stop: _Anim ---- */

enum { FD_RUN_LOST = -1, FD_RUN_END = -2 }; /* _JumpLost, _JumpEnd */

#define FD_FRAME_JUMP_BIT 0x80
#define FD_FRAME_JUMP_FWD 0x40
#define FD_END_OF_ANIM 0x80
#define FD_JUMP_TICKS_CAP 4000

typedef struct {
    const FdRow *rows;
    size_t n_rows;
    bool has_image;
    const uint8_t *image;
    size_t image_len;
    int64_t ofs, pos, prm, ctr, end;
} FdAnimRun;

static int an_row(const FdAnimRun *a, int64_t pos, int64_t *prm, int64_t *ctr, int64_t *end)
{
    if (a->has_image) {
        int64_t at = util_add(a->ofs, pos);
        if (at < 0 || util_add(at, FRAME_DATA_CG_FRAME_SIZE) > (int64_t)a->image_len) return FD_RUN_LOST;
        *prm = a->image[at];
        *ctr = a->image[at + 2];
        *end = a->image[at + 3];
        return 0;
    } else {
        int64_t k = util_py_floordiv(pos, FRAME_DATA_CG_FRAME_SIZE), rest = util_py_mod(pos, FRAME_DATA_CG_FRAME_SIZE);
        if (rest || k < 0 || (uint64_t)k >= a->n_rows) return FD_RUN_LOST;
        *prm = a->rows[k].prm & 0xFF;
        *ctr = a->rows[k].ticks & 0xFF;
        *end = a->rows[k].end & 0xFF;
        return 0;
    }
}

static int an_init(FdAnimRun *a, const FdRow *rows, size_t n_rows, bool has_image, const uint8_t *image, size_t image_len,
                   int64_t ofs, int64_t row, int64_t left)
{
    int64_t ctr;
    a->rows = rows;
    a->n_rows = n_rows;
    a->has_image = has_image;
    a->image = image;
    a->image_len = image_len;
    a->ofs = ofs;
    a->pos = util_mul(row, FRAME_DATA_CG_FRAME_SIZE);
    if (an_row(a, a->pos, &a->prm, &ctr, &a->end) < 0) return FD_RUN_LOST;
    a->ctr = left & 0xFF;
    return 0;
}

static int an_load(FdAnimRun *a, int64_t pos)
{
    a->pos = pos;
    return an_row(a, pos, &a->prm, &a->ctr, &a->end);
}

/* pl_char_move: 1 where it passes the end flag, 0 otherwise, or a FD_RUN_ code. */
static int an_char_move(FdAnimRun *a, bool in_stop)
{
    a->ctr = (a->ctr - 1) & 0xFF;
    while (!a->ctr) {
        if (a->end & FD_END_OF_ANIM) {
            if (in_stop) return FD_RUN_END;
            return 1;
        }
        if (an_load(a, util_add(a->pos, FRAME_DATA_CG_FRAME_SIZE)) < 0) return FD_RUN_LOST;
    }
    return 0;
}

static int an_frame_jump(FdAnimRun *a)
{
    int64_t c = a->prm, p;
    int r;
    if (!(c & FD_FRAME_JUMP_BIT)) return 0;
    p = a->pos;
    r = an_char_move(a, true);
    if (r < 0) return r;
    if (!(c & FD_FRAME_JUMP_FWD)) {
        c &= 15;
        if (!c) return 0;
        p = util_sub(p, util_mul(c - 1, FRAME_DATA_CG_FRAME_SIZE));
    } else {
        p = util_add(p, (c & 0x3F) * 4);
    }
    if (an_load(a, p) < 0) return FD_RUN_LOST;
    a->ctr = (a->ctr + 1) & 0xFF;
    r = an_char_move(a, true);
    return r < 0 ? r : 0;
}

/* ticks_to_end: the count, or FD_RUN_LOST. */
static int64_t an_ticks_to_end(FdAnimRun *a)
{
    int64_t n = 0;
    for (;;) {
        int r = an_char_move(a, false);
        if (r < 0) return r;
        if (r == 1) return n;
        n++;
        if (n > FD_JUMP_TICKS_CAP) return FD_RUN_LOST;
    }
}

int64_t frame_data_hit_stop_gain(const FdRow *rows, size_t n_rows, int64_t hit_row, int64_t stop, bool has_image,
                                 const uint8_t *image, size_t image_len, int64_t image_ofs)
{
    FdAnimRun a;
    int64_t left, k, before, after;
    if (hit_row < 0 || (uint64_t)hit_row >= n_rows || stop <= 0) return 0;
    left = rows[hit_row].ticks;
    if (has_image && image_ofs >= 0) {
        do {
            FdAnimRun b;
            int64_t free_t, with;
            if (an_init(&b, rows, n_rows, true, image, image_len, image_ofs, hit_row, left) < 0) break;
            free_t = an_ticks_to_end(&b);
            if (free_t < 0) break;
            if (an_init(&b, rows, n_rows, true, image, image_len, image_ofs, hit_row, left) < 0) break;
            {
                int r = 0;
                for (int64_t i = 0; i < stop; i++) {
                    r = an_frame_jump(&b);
                    if (r < 0) break;
                }
                if (r == FD_RUN_END) return 0;
                if (r == FD_RUN_LOST) break;
            }
            with = an_ticks_to_end(&b);
            if (with < 0) break;
            return util_sub(free_t, with);
        } while (0);
    }
    an_init(&a, rows, n_rows, false, NULL, 0, 0, hit_row, left);
    for (int64_t i = 0; i < stop; i++) {
        FdAnimRun keep = a;
        int r = an_frame_jump(&a);
        if (r == FD_RUN_END) return 0;
        if (r == FD_RUN_LOST) {
            a = keep; /* the jump lands where the table has no row: the animation stands from here */
            break;
        }
    }
    k = util_py_floordiv(a.pos, FRAME_DATA_CG_FRAME_SIZE);
    before = left;
    for (size_t i = (size_t)hit_row + 1; i < n_rows; i++) before = util_add(before, rows[i].ticks);
    after = a.ctr;
    for (int64_t i = k + 1; i < (int64_t)n_rows; i++) after = util_add(after, rows[i].ticks);
    return util_sub(before, after);
}

const char *frame_data_format_signed(int64_t v, char buf[24])
{
    snprintf(buf, 24, v >= 0 ? "+%lld" : "%lld", (long long)v);
    return buf;
}

/* ---- the advantage ---- */

bool frame_data_row_starts(const FdTiming *t, IntVec *out)
{
    int64_t base, tk;
    out->n = 0;
    if (t->hit_row < 0 || (uint64_t)t->hit_row >= t->rows.n || !t->hit_tick) return false;
    base = t->hit_tick;
    for (int64_t i = 0; i < t->hit_row; i++) base = util_sub(base, t->rows.v[i].ticks);
    tk = base;
    for (size_t i = 0; i < t->rows.n; i++) {
        VEC_PUSH(out, tk);
        tk = util_add(tk, t->rows.v[i].ticks);
    }
    return true;
}

static const char *const fd_harness_order[] = {"HKD", "Snap", "Dizzy", "Freeze", "KD", "Launch"};

static void pick_reaction_tag(const HitData *hit, const HitData *const *other_hits, size_t n_other,
                              const uint8_t *dm_arr, char *out_buf, size_t out_sz)
{
    char tbuf[24];
    const char *tag = dm_arr ? stance_hit_tag(hit, dm_arr, tbuf) : frame_data_reaction_tag(hit, tbuf);
    for (size_t o = 0; o < sizeof fd_harness_order / sizeof *fd_harness_order; o++) {
        const char *want = fd_harness_order[o];
        bool in = tag && !strcmp(tag, want);
        for (size_t i = 0; !in && i < n_other; i++) {
            char ob[24];
            const char *ot;
            if (!other_hits[i]) continue;
            ot = dm_arr ? stance_hit_tag(other_hits[i], dm_arr, ob) : frame_data_reaction_tag(other_hits[i], ob);
            in = ot && !strcmp(ot, want);
        }
        if (in) {
            tag = want;
            break;
        }
    }
    if (tag) snprintf(out_buf, out_sz, "%s", tag);
    else out_buf[0] = '\0';
}

void frame_data_compute_advantage(const FdTiming *t, const HitData *hit, const FdI64Map *ref_damage, int64_t hit_tick,
                                  bool has_hit_row, int64_t hit_row, const HitData *const *other_hits, size_t n_other,
                                  const FdShotHit *shot, bool stop_steps, FdAdvantage *out)
{
    int64_t ht, remaining, anim;
    ConstMovePhysics phys;
    memset(out, 0, sizeof *out);
    if (!hit || !t->has_startup) {
        strcpy(out->on_block, "-");
        strcpy(out->on_hit, "-");
        return;
    }
    ht = hit_tick ? hit_tick : t->hit_tick;
    remaining = util_add(util_sub(t->total, ht), 1);
    if (shot && t->projectile) {
        if (shot->owner_stop == 0) remaining = util_sub(remaining, hit->hit_stop);
        if (shot->has_lag && shot->lag) remaining = util_sub(remaining, shot->lag);
        if (shot->has_rearm_hits && shot->rearm_hits > 1) {
            int64_t step;
            if (shot->rearm_pre_dec) {
                int64_t per = shot->has_rearm_period ? shot->rearm_period : 0;
                step = per > hit->hit_stop ? per : hit->hit_stop; /* max(period or 0, hit_stop) */
            } else {
                step = util_add(hit->hit_stop, 1);
            }
            remaining = util_sub(remaining, util_mul(shot->rearm_hits - 1, step));
        }
    }
    if (!stop_steps) {
        /* the routine clears cg_prm: the animation stands still in the hit stop */
    } else if (!hit_tick) {
        remaining = util_sub(remaining, frame_data_hit_stop_gain(t->rows.v, t->rows.n, t->hit_row, hit->hit_stop, t->has_image,
                                                                 t->image, t->image_len, t->image_ofs));
    } else if (has_hit_row) {
        IntVec starts = {0};
        if (frame_data_row_starts(t, &starts) && hit_row >= 0 && (uint64_t)hit_row < starts.n) {
            int64_t left = util_sub(util_add(starts.v[hit_row], t->rows.v[hit_row].ticks), hit_tick);
            if (left > 0) {
                FdRows rows = {0};
                for (size_t i = 0; i < t->rows.n; i++) VEC_PUSH(&rows, t->rows.v[i]);
                rows.v[hit_row].ticks = left;
                remaining = util_sub(remaining, frame_data_hit_stop_gain(rows.v, rows.n, hit_row, hit->hit_stop, t->has_image,
                                                                         t->image, t->image_len, t->image_ofs));
                VEC_FREE(&rows);
            }
        }
        VEC_FREE(&starts);
    }
    constants_compute_move_physics(hit->damage, hit->damage_type, hit->atck_kind, hit->damage_kind, hit->vector, hit->power,
                                   hit->guard_time, hit->shc, hit->hit_flag, false, 0, &phys);
    out->has_blockstun = true;
    out->blockstun = phys.blockstun_frames;
    constants_move_physics_free(&phys);
    if ((hit->atck_kind & 0x0F) == CONST_A_GUARD_NG) strcpy(out->on_block, "-");
    else frame_data_format_signed(util_sub(out->blockstun, remaining), out->on_block);
    {
        char tagbuf[24];
        pick_reaction_tag(hit, other_hits, n_other, NULL, tagbuf, sizeof tagbuf);
        if (!tagbuf[0]) {
            int64_t dm = frame_data_dm_no_of(hit);
            if (frame_data_map_get(ref_damage, frame_data_damage_anim_no(hit, false), &anim)) {
                if (dm != 0 && dm != 13) util_die("compute_advantage: KeyError %lld in DM_ZURI_INIT_TICKS", (long long)dm);
                out->has_hitstun = true;
                out->hitstun = util_add(anim, 1);
                frame_data_format_signed(util_sub(out->hitstun, remaining), out->on_hit);
            } else {
                strcpy(out->on_hit, "-");
            }
        } else {
            snprintf(out->on_hit, sizeof out->on_hit, "%s", tagbuf);
            out->has_reaction = true;
            snprintf(out->reaction, sizeof out->reaction, "%s", tagbuf);
        }
    }
    if (reactions_in_use && reactions_in_use->dm_air) {
        pick_reaction_tag(hit, other_hits, n_other, reactions_in_use->dm_air,
                          out->air_reaction, sizeof out->air_reaction);
    }
    if (reactions_in_use && reactions_in_use->dm_down) {
        pick_reaction_tag(hit, other_hits, n_other, reactions_in_use->dm_down,
                          out->down_reaction, sizeof out->down_reaction);
    }
}

/* The tag of what a rule does to an opponent in the air only, for one version: "" when it has none. */
static const char *air_down_tag(const BounceAir *air)
{
    return !air->on ? "" : air->down == 2 ? "Hard KD vs Air" : air->down == 1 ? "Soft KD vs Air" : "";
}

void frame_data_derive_properties(int64_t char_id, int64_t atck_no, const HitData *hit, const BounceRule *rules,
                                  size_t n_rules, bool has_level, int64_t level, StrList *out)
{
    strlist_free(out);
    if (hit) {
        int64_t guard = hit->atck_kind & 0x0F, dm;
        if (guard == CONST_A_HI) strlist_push(out, "Overhead");
        else if (guard == CONST_A_LO) strlist_push(out, "Low");
        else if (guard == CONST_A_GUARD_NG) strlist_push(out, "Unblockable");
        if (hit->hit_flag & CONST_BLACK_COMBO) strlist_push(out, "Launcher");
        if (hit->hit_flag & CONST_AERIAL_FINISH) strlist_push(out, "Air Finisher");
        /* the knockdown of the row's version; a row without one names both where a rule gives them another */
        const char *kd[2];
        for (int v = 0; v < 2; v++) {
            dm = frame_data_dm_no_of_version(hit, v);
            kd[v] = dm == 21 ? "Hard KD" : dm == 2 || dm == 4 || dm == 8 || dm == 15 || dm == 17 || dm == 18 ? "Soft KD" : "";
        }
        if (has_level || !strcmp(kd[0], kd[1])) {
            const char *tag = kd[has_level && level ? 1 : 0];
            if (*tag) strlist_push(out, tag);
        } else {
            for (int v = 0; v < 2; v++) {
                char both[24];
                snprintf(both, sizeof both, "%s (%c)", kd[v], "LH"[v]);
                if (*kd[v]) strlist_push(out, both);
            }
        }
    }
    for (size_t i = 0; i < n_rules; i++) {
        const BounceRule *r = &rules[i];
        const char *tag;
        if (r->pl_type != char_id || r->atck_no != atck_no) continue;
        /* a bounce only an opponent in the air takes (need_air) says so, as a knockdown of air_hit_rules does */
        if (r->prop == 1 || r->prop == 2) tag = r->need_air ? "Ground Bounce vs Air" : "Ground Bounce";
        else if (r->prop == 3 || r->prop == 4) tag = r->need_air ? "Wall Bounce vs Air" : "Wall Bounce";
        else tag = "";
        if (*tag && !fd_has(out, tag)) strlist_push(out, tag);
        if (has_level || !strcmp(air_down_tag(&r->air[0]), air_down_tag(&r->air[1]))) {
            tag = air_down_tag(&r->air[has_level && level ? 1 : 0]);
            if (*tag && !fd_has(out, tag)) strlist_push(out, tag);
        } else {
            for (int v = 0; v < 2; v++) {
                char both[40];
                tag = air_down_tag(&r->air[v]);
                snprintf(both, sizeof both, "%s (%c)", tag, "LH"[v]);
                if (*tag && !fd_has(out, both)) strlist_push(out, both);
            }
        }
    }
}
