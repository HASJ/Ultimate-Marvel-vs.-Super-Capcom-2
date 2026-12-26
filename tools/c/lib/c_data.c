/* c_data.c: the core of c_data.py: C_CONSTANTS and eval_c_int, the data classes, the editing helpers, the binary
 * compilers for Parts 5 to 8 and the code tables (atck_gauge_tbl, bounce_rules, cancel_rules, chain tables).
 * The character parsers are in c_data_load.c and the C writers in c_data_save.c. */
#include "c_data.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "c_data_priv.h"
#include "constants.h"
#include "nml_cancels.h"
#include "pyfloat.h"
#include "pyre.h"
#include "src_regions.h"

/* ---- the pool and the shared helpers ---- */

static VEC(void *) cd_pool;

size_t cd_mark(void)
{
    return cd_pool.n;
}

void cd_release(size_t mark)
{
    while (cd_pool.n > mark) free(cd_pool.v[--cd_pool.n]);
}

char *cd_tmp(char *s)
{
    if (s) VEC_PUSH(&cd_pool, s);
    return s;
}

char *cd_grp(const PyReMatch *m, int g)
{
    return cd_tmp(pyre_m_group(m, g));
}

char *cd_named(const PyReMatch *m, const char *name)
{
    return cd_tmp(pyre_m_named(m, name));
}

char *cd_strip(const char *s)
{
    return cd_tmp(util_py_strip(s));
}

char *cd_fmt(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    return cd_tmp(sb_take(&sb));
}

char *cd_read_source(const char *path, char **err)
{
    char *text = util_read_text(path);
    if (!text) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "cannot read %s", path);
        *err = sb_take(&sb);
        return NULL;
    }
    for (const unsigned char *p = (const unsigned char *)text; *p; p++)
        if (*p > 0x7f) util_die("%s holds a byte above 0x7f (the sources are ASCII)", path);
    return text;
}

char *cd_read_source_or_die(const char *path)
{
    char *err = NULL;
    char *text = cd_read_source(path, &err);
    if (!text) util_die("%s", err);
    return text;
}

char *cd_join(const char *root, const char *rel)
{
    return util_path_join(root, rel);
}

void cd_write_text(const char *path, const char *text)
{
    if (!util_write_text_like(path, path, text)) util_die("cannot write %s", path);
}

const char *c_data_comment_problem(const char *text)
{
    if (!text) return NULL;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p == '*' && p[1] == '/') return "holds a comment end (*/), which would end the comment there";
        if (*p < 0x20 || *p == 0x7f) return "holds a control character";
        if (*p > 0x7f) return "holds a character that is not ASCII (the sources are ASCII)";
    }
    return NULL;
}

void cd_comment_check(const char *table, int64_t pl_type, const char *comment)
{
    const char *why = c_data_comment_problem(comment);
    char namebuf[32], shown[88];
    size_t k = 0;
    if (!why) return;
    for (const unsigned char *p = (const unsigned char *)comment; *p && k + 1 < sizeof shown; p++)
        shown[k++] = (*p < 0x20 || *p >= 0x7f) ? '?' : (char)*p;
    shown[k] = '\0';
    if (pl_type < 0) util_die("cannot save a %s row: its comment %s: \"%s\"", table, why, shown);
    util_die("cannot save a %s row of %s: its comment %s: \"%s\"", table,
             c_data_char_name(pl_type, namebuf, sizeof namebuf), why, shown);
}

void cd_sb_hex(StrBuf *sb, int64_t v, int width)
{
    char digits[32];
    uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    int n = snprintf(digits, sizeof digits, "%llx", (unsigned long long)u);
    int total = n + (v < 0 ? 1 : 0);
    if (v < 0) sb_putc(sb, '-');
    for (int i = total; i < width; i++) sb_putc(sb, '0');
    sb_puts(sb, digits);
}

void cd_sb_int(StrBuf *sb, int64_t v)
{
    sb_printf(sb, "%lld", (long long)v);
}

void cd_sb_int_w(StrBuf *sb, int64_t v, int width)
{
    sb_printf(sb, "%*lld", width, (long long)v);
}

void cd_sb_rjust(StrBuf *sb, const char *s, size_t width)
{
    size_t n = strlen(s);
    for (size_t i = n; i < width; i++) sb_putc(sb, ' ');
    sb_puts(sb, s);
}

void cd_sb_ljust(StrBuf *sb, const char *s, size_t width)
{
    size_t n = strlen(s);
    sb_puts(sb, s);
    for (size_t i = n; i < width; i++) sb_putc(sb, ' ');
}

void cd_parse_int_list(const char *s, IntVec *out)
{
    size_t mk = cd_mark();
    StrList parts = util_py_split(s, ",");
    for (size_t i = 0; i < parts.n; i++) {
        char *t = cd_strip(parts.v[i]);
        int64_t v;
        if (!*t) continue;
        if (!util_py_int(t, 0, &v)) util_die("ValueError: invalid literal for int() with base 0: '%s'", t);
        VEC_PUSH(out, v);
    }
    strlist_free(&parts);
    cd_release(mk);
}

void cd_eval_int_list(const char *s, IntVec *out)
{
    size_t mk = cd_mark();
    StrList parts = util_py_split(s, ",");
    for (size_t i = 0; i < parts.n; i++) {
        char *t = cd_strip(parts.v[i]);
        if (!*t) continue;
        VEC_PUSH(out, c_data_eval_c_int(parts.v[i], NULL));
    }
    strlist_free(&parts);
    cd_release(mk);
}

void cd_split_commas_nonempty(const char *s, StrList *out)
{
    size_t mk = cd_mark();
    StrList parts = util_py_split(s, ",");
    for (size_t i = 0; i < parts.n; i++) {
        char *t = cd_strip(parts.v[i]);
        if (*t) strlist_push(out, t);
    }
    strlist_free(&parts);
    cd_release(mk);
}

/* float(s): after the surrounding whitespace, a sign, then inf, infinity, nan (any case) or a decimal number with
 * optional fraction and exponent, where a single underscore may stand between two digits. */
static bool scan_digits(const char *s, size_t *i)
{
    size_t k = *i;
    if (!isdigit((unsigned char)s[k])) return false;
    for (;;) {
        while (isdigit((unsigned char)s[k])) k++;
        if (s[k] == '_' && isdigit((unsigned char)s[k + 1])) {
            k++;
            continue;
        }
        break;
    }
    *i = k;
    return true;
}

static bool ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != *b) return false;
    return *a == *b;
}

bool cd_py_float(const char *s, double *out)
{
    size_t mk = cd_mark();
    char *t = cd_strip(s);
    size_t i = 0;
    bool neg = false, ok = false;
    if (t[i] == '+' || t[i] == '-') neg = t[i++] == '-';
    if (ieq(t + i, "inf") || ieq(t + i, "infinity")) {
        *out = neg ? -HUGE_VAL : HUGE_VAL;
        ok = true;
    } else if (ieq(t + i, "nan")) {
        *out = neg ? -NAN : NAN;
        ok = true;
    } else {
        size_t k = i;
        bool digits = false;
        if (isdigit((unsigned char)t[k])) {
            digits = scan_digits(t, &k);
            if (t[k] == '.') {
                k++;
                if (isdigit((unsigned char)t[k])) scan_digits(t, &k);
            }
        } else if (t[k] == '.' && isdigit((unsigned char)t[k + 1])) {
            k++;
            digits = scan_digits(t, &k);
        }
        if (digits && (t[k] == 'e' || t[k] == 'E')) {
            size_t e = k + 1;
            if (t[e] == '+' || t[e] == '-') e++;
            if (scan_digits(t, &e)) k = e;
        }
        if (digits && t[k] == '\0') {
            StrBuf sb;
            sb_init(&sb);
            for (size_t j = 0; t[j]; j++)
                if (t[j] != '_') sb_putc(&sb, t[j]);
            ok = pyfloat_from_str_n(sb.s, sb.len, out, NULL);
            sb_free(&sb);
        }
    }
    cd_release(mk);
    return ok;
}

/* ---- C_CONSTANTS, eval_c_int, to_s8, ... ---- */

const CDataConst c_data_c_constants[C_DATA_N_C_CONSTANTS] = {
    {"ZU", 0},
    {"BU_O", 1},
    {"AS", 4},
    {"FLY_SCREEN", 0x20},
    {"NO_VEC", 0x40},
    {"NO_ZU", 0x80},
    {"A_NOM", 0},
    {"A_HI", 0x02},
    {"A_LO", 0x04},
    {"A_GUARD_NG", 0x08},
    {"A_SPECIAL", 0x10},
    {"A_HYPER", 0x20},
    {"K_S", 0x10},
    {"K_M", 0x20},
    {"K_L", 0x30},
    {"K_LOW", 0x80},
    {"K_LS", 0x90},
    {"K_LM", 0xA0},
    {"K_LL", 0xB0},
    {"K_BACK_MAX", 0x08},
    {"MARK_N1", 0},
    {"MARK_N2", 1},
    {"MARK_N3", 2},
    {"SC100", 4},
    {"SC200", 8},
    {"SC300", 12},
    {"SD_NOR_S", 5},
    {"SD_NOR_M", 6},
    {"SD_NOR_L", 7},
    {"SD_KIK_S", 9},
    {"SD_KIK_M", 10},
    {"SD_KIK_L", 11},
    {"YK_GD030", 0},
    {"YK_GD060", 1},
    {"NO_CHIP", 0x02},
    {"NO_WEIGHT", 0x04},
    {"NO_SCALE", 0x08},
    {"NO_COMBO", 0x10},
    {"NO_KO", 0x20},
    {"BLACK_COMBO", 0x40},
    {"AERIAL_FINISH", 0x80},
    {"END_OF_DATA", 0x80},
    {"ATK", 0x80},
    {"ATE", 0x40},
    {"CG_ATCK_NG", 0x20},
    {"CSE", 0x80},
};

static bool const_find(const char *name, int64_t *v)
{
    for (size_t i = 0; i < C_DATA_N_C_CONSTANTS; i++)
        if (!strcmp(c_data_c_constants[i].name, name)) {
            *v = c_data_c_constants[i].value;
            return true;
        }
    return false;
}

/* A lone number as nearly every field of the data has it (12, -3, 0x1f); what else Python's int() takes, or refuses, is left
 * to the code below. */
static bool lone_number(const char *s, int64_t *out)
{
    bool neg;
    int64_t v = 0;
    int n = 0;
    while (*s == ' ') s++;
    neg = *s == '-';
    s += neg;
    if (s[0] == '0' && s[1] == 'x') {
        for (s += 2; n < 15; n++, s++) {
            if (*s >= '0' && *s <= '9') v = v * 16 + (*s - '0');
            else if (*s >= 'a' && *s <= 'f') v = v * 16 + (*s - 'a' + 10);
            else if (*s >= 'A' && *s <= 'F') v = v * 16 + (*s - 'A' + 10);
            else break;
        }
    } else {
        if (s[0] == '0' && s[1]) return false;
        for (; n < 18 && *s >= '0' && *s <= '9'; n++, s++) v = v * 10 + (*s - '0');
    }
    if (n == 0 || *s) return false;
    *out = neg ? -v : v;
    return true;
}

bool c_data_eval_c_int_try(const char *expr, const StrMap *extra, int64_t *out)
{
    size_t mk;
    char *s;
    int64_t total = 0, v;
    SmapVal sv;
    StrList parts;
    bool ok = true;
    if (lone_number(expr, out)) return true;
    mk = cd_mark();
    s = cd_strip(expr);
    if (!*s) {
        *out = 0;
        cd_release(mk);
        return true;
    }
    if (!strchr(s, '|') && const_find(s, &v)) {
        *out = v;
        cd_release(mk);
        return true;
    }
    if (extra && smap_len(extra) && smap_get(extra, s, &sv)) {
        *out = sv.i;
        cd_release(mk);
        return true;
    }
    parts = util_py_split(s, "|");
    for (size_t i = 0; i < parts.n && ok; i++) {
        char *tok = cd_strip(parts.v[i]);
        if (!*tok) continue;
        if (const_find(tok, &v)) total |= v;
        else if (extra && smap_len(extra) && smap_get(extra, tok, &sv)) total |= sv.i;
        else if (util_py_int(tok, 0, &v)) total |= v;
        else ok = false;
    }
    strlist_free(&parts);
    if (ok) *out = total;
    cd_release(mk);
    return ok;
}

int64_t c_data_eval_c_int(const char *expr, const StrMap *extra)
{
    int64_t v;
    if (!c_data_eval_c_int_try(expr, extra, &v)) util_die("ValueError in eval_c_int(\"%s\")", expr);
    return v;
}

int64_t c_data_to_s8(int64_t val)
{
    val &= 0xFF;
    return val >= 128 ? val - 256 : val;
}

int64_t c_data_to_u8(int64_t val)
{
    return val & 0xFF;
}

int64_t c_data_to_s16(int64_t val)
{
    val &= 0xFFFF;
    return val >= 32768 ? val - 65536 : val;
}

char *c_data_strip_c_comments(const char *text)
{
    return pyre_sub(pyre_cached("/\\*.*?\\*/", PYRE_S), "", text, 0);
}

StrList c_data_split_top_level_commas(const char *text)
{
    StrList items = {0};
    int depth_paren = 0, depth_brace = 0;
    size_t start = 0, n = strlen(text);
    for (size_t idx = 0; idx < n; idx++) {
        char ch = text[idx];
        if (ch == '(') depth_paren++;
        else if (ch == ')') depth_paren--;
        else if (ch == '{') depth_brace++;
        else if (ch == '}') depth_brace--;
        else if (ch == ',' && depth_paren == 0 && depth_brace == 0) {
            char *piece = util_xstrndup(text + start, idx - start);
            char *t = util_py_strip(piece);
            strlist_push(&items, t);
            free(t);
            free(piece);
            start = idx + 1;
        }
    }
    {
        char *t = util_py_strip(text + start);
        if (*t) strlist_push(&items, t);
        free(t);
    }
    return items;
}

/* ---- the data classes ---- */

static void put_u16(uint8_t *p, int64_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void put_u32(uint8_t *p, uint64_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)((v >> (8 * i)) & 0xFF);
}

size_t c_data_cgframe_byte_size(const CGFrame *f)
{
    return f->is_ef ? 8 : 20;
}

size_t c_data_cgframe_to_bytes(const CGFrame *f, uint8_t out[20])
{
    if (f->spr < INT32_MIN || f->spr > INT32_MAX) util_die("struct.error: spr %lld does not fit an int32", (long long)f->spr);
    out[0] = (uint8_t)(f->prm & 0xFF);
    out[1] = (uint8_t)(f->ftype & 0xFF);
    out[2] = (uint8_t)(f->ctr & 0xFF);
    out[3] = (uint8_t)(f->end & 0xFF);
    put_u32(out + 4, (uint64_t)f->spr & 0xFFFFFFFFu);
    if (f->is_ef) return 8;
    out[8] = (uint8_t)(f->prio & 0xFF);
    out[9] = (uint8_t)(f->shadow & 0xFF);
    out[10] = (uint8_t)(f->atck & 0xFF);
    out[11] = (uint8_t)(f->flag1 & 0xFF);
    out[12] = (uint8_t)(f->se & 0xFF);
    out[13] = (uint8_t)(f->zoom & 0xFF);
    out[14] = (uint8_t)(f->unk & 0xFF);
    out[15] = (uint8_t)(f->flag2 & 0xFF);
    put_u16(out + 16, f->rival & 0xFFFF);
    put_u16(out + 18, f->box & 0xFFFF);
    return 20;
}

void c_data_frame_box_to_bytes(const FrameBox *fb, uint8_t out[16])
{
    const int64_t v[8] = {fb->atck_box,  fb->atck_box2, fb->body_box0, fb->body_box1,
                          fb->body_box2, fb->body_box3, fb->catch_box, fb->catch_box2};
    for (int i = 0; i < 8; i++) put_u16(out + 2 * i, v[i] & 0xFFFF);
}

void c_data_hit_box_to_bytes(const HitBox *hb, uint8_t out[8])
{
    const int64_t v[4] = {hb->x, hb->w, hb->y, hb->h};
    for (int i = 0; i < 4; i++) {
        if (v[i] < -32768 || v[i] > 32767) util_die("struct.error: HitBox value %lld does not fit an int16", (long long)v[i]);
        put_u16(out + 2 * i, v[i] & 0xFFFF);
    }
}

bool c_data_hit_box_is_zero(const HitBox *hb)
{
    return hb->x == 0 && hb->w == 0 && hb->y == 0 && hb->h == 0;
}

void c_data_hit_data_to_bytes(const HitData *hd, uint8_t out[28])
{
    for (int i = 0; i < C_DATA_HIT_DATA_FIELDS; i++) out[i] = (uint8_t)(hd->v[i] & 0xFF);
}

bool c_data_hit_data_is_empty(const HitData *hd)
{
    for (int i = 0; i < C_DATA_HIT_DATA_FIELDS; i++)
        if (hd->v[i] != 0) return false;
    return true;
}

size_t c_data_seq_byte_size(const CharSequence *seq)
{
    size_t total = 0;
    for (size_t i = 0; i < seq->items.n; i++)
        total += seq->items.v[i].kind == SEQ_ITEM_FRAME ? c_data_cgframe_byte_size(&seq->items.v[i].frame) : 4;
    return total;
}

CGFrame **c_data_seq_frames(const CharSequence *seq, size_t *n)
{
    CGFrame **out = util_xmalloc((seq->items.n + 1) * sizeof *out);
    size_t k = 0;
    for (size_t i = 0; i < seq->items.n; i++)
        if (seq->items.v[i].kind == SEQ_ITEM_FRAME) out[k++] = (CGFrame *)&seq->items.v[i].frame;
    *n = k;
    return out;
}

const char *c_data_char_name(int64_t char_id, char *buf, size_t buf_size)
{
    const ConstChar *c = constants_char_by_id(char_id);
    StrBuf sb;
    if (c) return c->name;
    sb_init(&sb);
    sb_puts(&sb, "pl");
    cd_sb_hex(&sb, char_id, 2);
    snprintf(buf, buf_size, "%s", sb.s);
    sb_free(&sb);
    return buf;
}

/* ---- the int-keyed dicts ---- */

const char *c_data_intstr_get(const IntStrMap *m, int64_t key)
{
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].key == key) return m->v[i].val;
    return NULL;
}

void c_data_intstr_set(IntStrMap *m, int64_t key, const char *val)
{
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].key == key) {
            char *copy = util_xstrdup(val);
            free(m->v[i].val);
            m->v[i].val = copy;
            return;
        }
    {
        IntStr e = {key, util_xstrdup(val)};
        VEC_PUSH(m, e);
    }
}

void c_data_intstr_free(IntStrMap *m)
{
    for (size_t i = 0; i < m->n; i++) free(m->v[i].val);
    VEC_FREE(m);
}

void c_data_pair_str_map_free(PairStrMap *m)
{
    for (size_t i = 0; i < m->n; i++) strlist_free(&m->v[i].list);
    VEC_FREE(m);
}

static void free_sequence(CharSequence *s)
{
    c_data_seq_items_free(&s->items);
    free(s->name);
    free(s->comment);
    free(s);
}

static void free_whiff(WhiffGaugeEntry *w)
{
    free(w->func_name);
    free(w->file_path);
    free(w->move_hint);
    VEC_FREE(&w->anim_indices);
}

void c_data_free(CharSourceData *d)
{
    size_t it = 0;
    const char *key;
    SmapVal val;
    free(d->header_comment);
    free(d->hit_header);
    free(d->frame_box_header);
    free(d->hit_dt_header);
    VEC_FREE(&d->spr_prm);
    strlist_free(&d->char_tbl);
    while (smap_next(&d->group_tables, &it, &key, &val)) {
        strlist_free((StrList *)val.p);
        free(val.p);
    }
    smap_free(&d->group_tables);
    it = 0;
    while (smap_next(&d->sequences, &it, &key, &val)) free_sequence(val.p);
    smap_free(&d->sequences);
    for (size_t i = 0; i < d->decl_order.n; i++) free(d->decl_order.v[i].name);
    VEC_FREE(&d->decl_order);
    VEC_FREE(&d->frame_boxes);
    VEC_FREE(&d->hit_boxes);
    c_data_hit_data_free(&d->hit_data);
    c_data_intstr_free(&d->atck_names);
    c_data_intstr_free(&d->sp_names);
    for (size_t i = 0; i < d->actions.n; i++) {
        ActionEntry *a = &d->actions.v[i];
        free(a->seq_name);
        free(a->display_label);
        VEC_FREE(&a->atck_candidates);
        VEC_FREE(&a->whiff_entries);
        strlist_free(&a->routine_hints);
    }
    VEC_FREE(&d->actions);
    for (size_t i = 0; i < d->whiff_gauges.n; i++) free_whiff(&d->whiff_gauges.v[i]);
    VEC_FREE(&d->whiff_gauges);
    for (size_t i = 0; i < d->projectile_atck_map.n; i++) VEC_FREE(&d->projectile_atck_map.v[i].list);
    VEC_FREE(&d->projectile_atck_map);
    memset(d, 0, sizeof *d);
}

/* ---- editing helpers ---- */

StrList c_data_count_frame_box_users(const CharSourceData *d, int64_t fb_idx)
{
    StrList users = {0};
    size_t it = 0;
    const char *key;
    SmapVal val;
    while (smap_next(&d->sequences, &it, &key, &val)) {
        const CharSequence *seq = val.p;
        for (size_t i = 0; i < seq->items.n; i++) {
            const SeqItem *s = &seq->items.v[i];
            if (s->kind == SEQ_ITEM_FRAME && s->frame.box == fb_idx) {
                strlist_push(&users, key);
                break;
            }
        }
    }
    return users;
}

CDataBoxUses c_data_frame_box_uses(const CharSourceData *d, int64_t fb_idx)
{
    CDataBoxUses uses = {0};
    size_t it = 0;
    const char *key;
    SmapVal val;
    while (smap_next(&d->sequences, &it, &key, &val)) {
        const CharSequence *seq = val.p;
        size_t frame = 0;
        for (size_t i = 0; i < seq->items.n; i++) {
            const SeqItem *s = &seq->items.v[i];
            if (s->kind != SEQ_ITEM_FRAME) continue;
            if (s->frame.box == fb_idx) {
                CDataBoxUse u = {key, seq, i, frame};
                VEC_PUSH(&uses, u);
            }
            frame++;
        }
    }
    return uses;
}

static bool slot_in(const int64_t *slots, size_t n, int64_t v)
{
    for (size_t i = 0; i < n; i++)
        if (slots[i] == v) return true;
    return false;
}

IntVec c_data_count_hit_box_users(const CharSourceData *d, int64_t hb_idx)
{
    IntVec users = {0};
    if (hb_idx <= 0) return users;
    for (size_t idx = 0; idx < d->frame_boxes.n; idx++) {
        const FrameBox *fb = &d->frame_boxes.v[idx];
        int64_t slots[8];
        size_t n = 0;
        slots[n++] = fb->atck_box & CONST_BOX_MASK;
        slots[n++] = fb->atck_box2 & CONST_BOX_MASK;
        slots[n++] = fb->body_box0 & CONST_BOX_MASK;
        slots[n++] = fb->body_box1 & CONST_BOX_MASK;
        slots[n++] = fb->body_box2 & CONST_BOX_MASK;
        slots[n++] = fb->body_box3 & CONST_BOX_MASK;
        slots[n++] = fb->catch_box & CONST_BOX_MASK;
        if (0 < fb->catch_box2 && fb->catch_box2 < 0x8000) slots[n++] = fb->catch_box2 & CONST_BOX_MASK;
        if (slot_in(slots, n, hb_idx)) VEC_PUSH(&users, (int64_t)idx);
    }
    return users;
}

int64_t c_data_allocate_hit_box(CharSourceData *d, const HitBox *initial)
{
    /* used: the Python set of slot numbers in use. Only slots below PUSH_BOX_BASE are ever asked about, so a table of 256
     * flags stands for it. */
    bool used[256] = {false};
    HitBox box = initial ? *initial : (HitBox){-40, 25, -55, 20};
    int64_t limit;
    used[0] = true;
    for (size_t k = 0; k < d->frame_boxes.n; k++) {
        const FrameBox *fb = &d->frame_boxes.v[k];
        int64_t vals[8];
        size_t n = 0;
        vals[n++] = fb->atck_box;
        vals[n++] = fb->atck_box2;
        vals[n++] = fb->body_box0;
        vals[n++] = fb->body_box1;
        vals[n++] = fb->body_box2;
        vals[n++] = fb->body_box3;
        vals[n++] = fb->catch_box;
        if (0 < fb->catch_box2 && fb->catch_box2 < 0x8000) vals[n++] = fb->catch_box2;
        for (size_t i = 0; i < n; i++) {
            int64_t x = vals[i] & CONST_BOX_MASK;
            if (x > 0 && x < 256) used[x] = true;
        }
    }
    for (size_t i = 0; i < d->hit_data.n; i++) {
        const HitData *hd = &d->hit_data.v[i];
        if (hd->range_box > 0 && hd->range_box < 256) used[hd->range_box] = true;
        if (hd->range_box2 > 0 && hd->range_box2 < 256) used[hd->range_box2] = true;
    }
    limit = (int64_t)d->hit_boxes.n < 240 ? (int64_t)d->hit_boxes.n : 240;
    for (int64_t i = limit - 1; i > 0; i--)
        if (!used[i] && c_data_hit_box_is_zero(&d->hit_boxes.v[i])) {
            d->hit_boxes.v[i] = box;
            return i;
        }
    limit = (int64_t)d->hit_boxes.n < CONST_PUSH_BOX_BASE ? (int64_t)d->hit_boxes.n : CONST_PUSH_BOX_BASE;
    for (int64_t i = 1; i < limit; i++)
        if (!used[i] && c_data_hit_box_is_zero(&d->hit_boxes.v[i])) {
            d->hit_boxes.v[i] = box;
            return i;
        }
    while ((int64_t)d->hit_boxes.n < CONST_PUSH_BOX_BASE + 4) {
        HitBox z = {0, 0, 0, 0};
        VEC_PUSH(&d->hit_boxes, z);
    }
    VEC_PUSH(&d->hit_boxes, box);
    return (int64_t)d->hit_boxes.n - 1;
}

int64_t c_data_clone_frame_box(CharSourceData *d, int64_t fb_idx)
{
    FrameBox src = {0};
    if (0 <= fb_idx && fb_idx < (int64_t)d->frame_boxes.n) src = d->frame_boxes.v[fb_idx];
    VEC_PUSH(&d->frame_boxes, src);
    return (int64_t)d->frame_boxes.n - 1;
}

/* ---- compiling Parts 5 to 8 ---- */

static int64_t offset_of(const StrMap *offsets, const char *sym)
{
    SmapVal v;
    if (!smap_get(offsets, sym, &v)) util_die("KeyError: '%s'", sym);
    return v.i;
}

static const StrList *group_table(const CharSourceData *d, const char *sym)
{
    SmapVal v;
    if (!smap_get(&d->group_tables, sym, &v)) util_die("KeyError: '%s'", sym);
    return v.p;
}

static const CharSequence *sequence_of(const CharSourceData *d, const char *sym)
{
    SmapVal v;
    if (!smap_get(&d->sequences, sym, &v)) util_die("KeyError: '%s'", sym);
    return v.p;
}

uint8_t *c_data_compile_char_bin(const CharSourceData *d, size_t *len)
{
    StrMap offsets;
    size_t cursor = 0, pos = 0;
    char name[64];
    uint8_t *buf;
    smap_init(&offsets);

    snprintf(name, sizeof name, "spr_prm_%02llx", (long long)d->char_id);
    smap_set(&offsets, name, smap_val_i((int64_t)cursor));
    cursor += d->spr_prm.n * 16;

    snprintf(name, sizeof name, "char_tbl_%02llx", (long long)d->char_id);
    smap_set(&offsets, name, smap_val_i((int64_t)cursor));
    cursor += d->char_tbl.n * 4;

    for (size_t i = 0; i < d->decl_order.n; i++) {
        const DeclEntry *e = &d->decl_order.v[i];
        smap_set(&offsets, e->name, smap_val_i((int64_t)cursor));
        if (e->is_tbl) cursor += group_table(d, e->name)->n * 4;
        else cursor += c_data_seq_byte_size(sequence_of(d, e->name));
    }

    buf = util_xcalloc(cursor ? cursor : 1, 1);

    for (size_t i = 0; i < d->spr_prm.n; i++) {
        for (int k = 0; k < 8; k++) put_u16(buf + pos + 2 * (size_t)k, d->spr_prm.v[i].row[k] & 0xFFFF);
        pos += 16;
    }
    for (size_t i = 0; i < d->char_tbl.n; i++) {
        const char *sym = d->char_tbl.v[i];
        put_u32(buf + pos, strcmp(sym, "0") == 0 ? 0 : (uint64_t)offset_of(&offsets, sym));
        pos += 4;
    }
    for (size_t i = 0; i < d->decl_order.n; i++) {
        const DeclEntry *e = &d->decl_order.v[i];
        if (e->is_tbl) {
            const StrList *ptrs = group_table(d, e->name);
            for (size_t k = 0; k < ptrs->n; k++) {
                const char *t = ptrs->v[k];
                put_u32(buf + pos, strcmp(t, "0") == 0 ? 0 : (uint64_t)offset_of(&offsets, t));
                pos += 4;
            }
        } else {
            const CharSequence *seq = sequence_of(d, e->name);
            for (size_t k = 0; k < seq->items.n; k++) {
                const SeqItem *it = &seq->items.v[k];
                if (it->kind == SEQ_ITEM_FRAME) {
                    uint8_t b[20];
                    size_t n = c_data_cgframe_to_bytes(&it->frame, b);
                    memcpy(buf + pos, b, n);
                    pos += n;
                } else if (it->kind == SEQ_ITEM_NEXT) {
                    put_u32(buf + pos, strcmp(it->target, "0") == 0 ? 0 : (uint64_t)offset_of(&offsets, it->target));
                    pos += 4;
                } else {
                    put_u32(buf + pos, (uint64_t)it->value & 0xFFFFFFFFu);
                    pos += 4;
                }
            }
        }
    }
    if (pos != cursor) util_die("AssertionError: compile_char_bin wrote %zu of %zu bytes", pos, cursor);
    smap_free(&offsets);
    *len = cursor;
    return buf;
}

uint8_t *c_data_compile_frame_box_bin(const FrameBox *v, size_t n, size_t *len)
{
    uint8_t *buf = util_xmalloc(n * 16 + 1);
    for (size_t i = 0; i < n; i++) c_data_frame_box_to_bytes(&v[i], buf + i * 16);
    *len = n * 16;
    return buf;
}

uint8_t *c_data_compile_hit_box_bin(const HitBox *v, size_t n, size_t *len)
{
    uint8_t *buf = util_xmalloc(n * 8 + 1);
    for (size_t i = 0; i < n; i++) c_data_hit_box_to_bytes(&v[i], buf + i * 8);
    *len = n * 8;
    return buf;
}

uint8_t *c_data_compile_hit_data_bin(const HitData *v, size_t n, size_t min_rows, size_t *len)
{
    size_t raw = n * 28, min_bytes = min_rows * 28, total = raw < min_bytes ? min_bytes : raw;
    uint8_t *buf = util_xcalloc(total + 1, 1);
    for (size_t i = 0; i < n; i++) c_data_hit_data_to_bytes(&v[i], buf + i * 28);
    *len = total;
    return buf;
}

/* ---- atck_gauge_tbl, bounce_rules, cancel_rules, chain tables ---- */

int64_t c_data_parse_atck_gauge_tbl(const char *root, IntVec *vals)
{
    size_t mk = cd_mark();
    char *path = cd_tmp(cd_join(root, src_region_path(SRC_REGION_GAUGE_TBL)));
    char *text = cd_tmp(cd_read_source_or_die(path));
    StrList lines = util_py_splitlines(text, false);
    PyRe *re = pyre_cached("static\\s+Sint16\\s+atck_gauge_tbl\\s*\\[\\s*4\\s*\\]\\s*=\\s*\\{([^}]+)\\}", 0);
    int64_t found = -1;
    for (size_t i = 0; i < lines.n; i++) {
        PyReMatch *m = pyre_search(re, lines.v[i], 0, PYRE_END);
        if (m) {
            cd_parse_int_list(cd_grp(m, 1), vals);
            pyre_match_free(m);
            found = (int64_t)i + 1;
            break;
        }
    }
    strlist_free(&lines);
    if (found < 0) {
        static const int64_t dflt[4] = {2, 6, 8, 8};
        for (int i = 0; i < 4; i++) VEC_PUSH(vals, dflt[i]);
    }
    cd_release(mk);
    return found;
}

bool c_data_save_atck_gauge_tbl(const char *root, const int64_t *values, size_t n)
{
    size_t mk = cd_mark();
    char *path = cd_tmp(cd_join(root, src_region_path(SRC_REGION_GAUGE_TBL)));
    char *text = cd_tmp(cd_read_source_or_die(path));
    PyRe *re = pyre_cached("(static\\s+Sint16\\s+atck_gauge_tbl\\s*\\[\\s*4\\s*\\]\\s*=\\s*\\{)[^}]+(\\})", 0);
    StrBuf tpl;
    char *new_text;
    size_t count = 0;
    sb_init(&tpl);
    sb_puts(&tpl, "\\g<1> ");
    for (size_t i = 0; i < n && i < 4; i++) {
        if (i) sb_puts(&tpl, ", ");
        cd_sb_int(&tpl, values[i]);
    }
    sb_puts(&tpl, " \\g<2>");
    new_text = cd_tmp(pyre_subn(re, tpl.s, text, 1, &count));
    sb_free(&tpl);
    if (count == 0) {
        cd_release(mk);
        return false;
    }
    cd_write_text(path, new_text);
    cd_release(mk);
    return true;
}

bool c_data_save_whiff_gauge_entry(WhiffGaugeEntry *entry, int64_t new_amount)
{
    size_t mk = cd_mark();
    char *text = cd_tmp(cd_read_source_or_die(entry->file_path));
    StrList lines = util_py_splitlines(text, true);
    int64_t idx = entry->line_no - 1;
    PyRe *re = pyre_cached("(pl_gauge_add\\s*\\(\\s*\\w+\\s*,\\s*)-?\\d+(\\s*\\))", 0);
    StrBuf tpl, all;
    char *updated;
    size_t count = 0;
    if (idx < 0 || idx >= (int64_t)lines.n) {
        strlist_free(&lines);
        cd_release(mk);
        return false;
    }
    sb_init(&tpl);
    sb_puts(&tpl, "\\g<1>");
    cd_sb_int(&tpl, new_amount);
    sb_puts(&tpl, "\\g<2>");
    updated = cd_tmp(pyre_subn(re, tpl.s, lines.v[idx], 1, &count));
    sb_free(&tpl);
    if (count == 0) {
        strlist_free(&lines);
        cd_release(mk);
        return false;
    }
    sb_init(&all);
    for (size_t i = 0; i < lines.n; i++) sb_puts(&all, (int64_t)i == idx ? updated : lines.v[i]);
    cd_write_text(entry->file_path, all.s);
    sb_free(&all);
    strlist_free(&lines);
    entry->amount = new_amount;
    cd_release(mk);
    return true;
}

static const char *const bounce_prop_syms[5] = {
    "BOUNCE_PROP_NONE", "BOUNCE_PROP_GROUND", "BOUNCE_PROP_GROUND_FORCED", "BOUNCE_PROP_WALL", "BOUNCE_PROP_WALL_FORCED",
};

/* the tokens of `{ a, b, c }` as the parsers split them: t.strip() for t in s.split(",") if t.strip() */
static StrList brace_parts(const char *inner)
{
    StrList parts = {0};
    cd_split_commas_nonempty(inner, &parts);
    return parts;
}

static int64_t py_int0(const char *s)
{
    int64_t v;
    if (!util_py_int(s, 0, &v)) util_die("ValueError: invalid literal for int() with base 0: '%s'", s);
    return v;
}

static char *cd_file_region_body(const char *root, SrcRegionId region);

void c_data_parse_bounce_rules(const char *root, BounceVec *out)
{
    size_t mk = cd_mark();
    char *body;
    StrList lines;
    PyRe *row_re = pyre_cached("\\{([^}]*)\\}\\s*,?\\s*(?:/\\*(.*?)\\*/)?", 0);
    /* bounce_rules[] between BOUNCE_RULES_BEGIN and BOUNCE_RULES_END; without that region there are no rules at all */
    body = cd_file_region_body(root, SRC_REGION_BOUNCE_RULES);
    if (!body) {
        cd_release(mk);
        return;
    }
    lines = util_py_splitlines(body, false);
    for (size_t li = 0; li < lines.n; li++) {
        PyReMatch *rm = pyre_search(row_re, lines.v[li], 0, PYRE_END);
        StrList parts;
        BounceRule r;
        int id;
        if (!rm) continue;
        parts = brace_parts(cd_grp(rm, 1));
        if (parts.n < 5) {
            strlist_free(&parts);
            pyre_match_free(rm);
            continue;
        }
        memset(&r, 0, sizeof r);
        r.pl_type = constants_char_sym_to_id(parts.v[0], &id) ? id : -1;
        if (r.pl_type < 0) r.pl_type = py_int0(parts.v[0]);
        r.atck_no = constants_atck_name_to_id(parts.v[1], &id) ? id : -1;
        if (r.atck_no < 0) r.atck_no = py_int0(parts.v[1]);
        r.need_air = py_int0(parts.v[2]);
        r.prop = -1;
        for (int k = 0; k < 5; k++)
            if (!strcmp(bounce_prop_syms[k], parts.v[3])) r.prop = k;
        if (r.prop < 0) r.prop = py_int0(parts.v[3]);
        r.no_fly_screen = py_int0(parts.v[4]);
        r.height = 0.0;
        if (parts.n >= 6) {
            char *h_s = cd_tmp(util_py_rstrip_chars(parts.v[5], "fF"));
            double h;
            if (cd_py_float(h_s, &h)) r.height = h;
        }
        {
            char *cmt = cd_grp(rm, 2);
            r.comment = util_py_strip(cmt ? cmt : "");
        }
        VEC_PUSH(out, r);
        strlist_free(&parts);
        pyre_match_free(rm);
    }
    strlist_free(&lines);

    /* air_hit_rules and ground_hit_rules, each between its two marks: { character, hit row, level (0 light, 1 heavy,
       2 both), down, vector, power }, joined to the entry of its hit row */
    for (int ground = 0; ground < 2; ground++) {
        body = cd_file_region_body(root, ground ? SRC_REGION_GROUND_HIT_RULES : SRC_REGION_AIR_HIT_RULES);
        if (!body) continue;
        lines = util_py_splitlines(body, false);
        for (size_t li = 0; li < lines.n; li++) {
            PyReMatch *rm = pyre_search(row_re, lines.v[li], 0, PYRE_END);
            StrList parts;
            BounceRule *r = NULL;
            BounceAir a = {1, 0, 0, 0, 0};
            int64_t pl, at, level, vec, pw;
            int id;
            if (!rm) continue;
            parts = brace_parts(cd_grp(rm, 1));
            if (parts.n < 6) {
                strlist_free(&parts);
                pyre_match_free(rm);
                continue;
            }
            pl = constants_char_sym_to_id(parts.v[0], &id) ? id : py_int0(parts.v[0]);
            at = constants_atck_name_to_id(parts.v[1], &id) ? id : py_int0(parts.v[1]);
            level = py_int0(parts.v[2]);
            a.down = py_int0(parts.v[3]);
            vec = py_int0(parts.v[4]);
            pw = py_int0(parts.v[5]);
            a.launch = vec != 0xff && pw != 0xff;
            a.vector = a.launch ? vec & 31 : 0;
            a.power = a.launch ? pw & 15 : 0;
            for (size_t i = 0; i < out->n; i++)
                if (out->v[i].pl_type == pl && out->v[i].atck_no == at) {
                    r = &out->v[i];
                    break;
                }
            if (!r) {
                BounceRule nr;
                memset(&nr, 0, sizeof nr);
                nr.pl_type = pl;
                nr.atck_no = at;
                nr.comment = util_xstrdup("");
                VEC_PUSH(out, nr);
                r = &out->v[out->n - 1];
            }
            BounceAir *side = ground ? r->ground : r->air;
            char **side_note = ground ? &r->ground_note : &r->air_note;
            /* the game takes the first row of a version (hit_rule_find, src/pl_bounce.c) */
            if (level != 1 && !side[0].on) side[0] = a;
            if (level != 0 && !side[1].on) side[1] = a;
            if (!*side_note || !**side_note) { /* the first row's text, whole */
                char *cmt = cd_grp(rm, 2);
                free(*side_note);
                *side_note = util_py_strip(cmt ? cmt : "");
            }
            strlist_free(&parts);
            pyre_match_free(rm);
        }
        strlist_free(&lines);
    }
    cd_release(mk);
}

bool c_data_bounce_rule_has_hit_rule(const BounceRule *r)
{
    return r->air[0].on || r->air[1].on || r->ground[0].on || r->ground[1].on;
}

int c_data_ground_down(const BounceRule *rules, size_t n, int64_t char_id, int64_t atck_no, int version)
{
    for (size_t i = 0; i < n; i++) {
        const BounceAir *g = &rules[i].ground[version ? 1 : 0];
        if (rules[i].pl_type != char_id || rules[i].atck_no != atck_no || !g->on) continue;
        return g->down == 1 || g->down == 2 ? (int)g->down : 0;
    }
    return 0;
}

/* Appends s to a regex replacement template with every backslash doubled: a backslash of a comment is then literal
   (a bare one would be an escape of the template: a control character, a group, or nothing). */
static void cd_tpl_put(StrBuf *tpl, const char *s)
{
    for (const char *p = s; *p; p++) {
        if (*p == '\\') sb_putc(tpl, '\\');
        sb_putc(tpl, *p);
    }
}

/* ---- the writers of marked regions: one machinery for the cancel, reverse beat, chain, From, hit and PDS tables ---- */

/* replaces one marker region inside source text (owned by cd_tmp mark), writing match count to out_count */
static char *cd_replace_region(const char *text, SrcRegionId region, const char *rows, size_t *out_count)
{
    StrBuf tpl;
    char *res;
    *out_count = 0;
    sb_init(&tpl);
    sb_puts(&tpl, "\\g<1>\n");
    cd_tpl_put(&tpl, rows);
    sb_puts(&tpl, "\t\\g<3>");
    res = cd_tmp(pyre_subn(pyre_cached(src_regions[region].re3, PYRE_S), tpl.s, text, 1, out_count));
    sb_free(&tpl);
    return res;
}

/* rewrites the region between the markers of region, in its file, with rows, keeping the file's line ends */
static bool cd_file_save_region(const char *root, SrcRegionId region, const char *rows)
{
    size_t mk = cd_mark();
    char *path = cd_tmp(cd_join(root, src_region_path(region)));
    char *new_text;
    size_t count = 0;
    if (!util_file_exists(path)) {
        cd_release(mk);
        return false;
    }
    new_text = cd_replace_region(cd_tmp(cd_read_source_or_die(path)), region, rows, &count);
    if (count == 0) {
        cd_release(mk);
        return false;
    }
    cd_write_text(path, new_text);
    cd_release(mk);
    return true;
}

/* One row of air_hit_rules or of ground_hit_rules. */
static void hit_row_put(StrBuf *body, const BounceRule *r, int level, const BounceAir *a, const char *note)
{
    const ConstChar *c = constants_char_by_id(r->pl_type);
    char symbuf[32], namebuf[32];
    snprintf(symbuf, sizeof symbuf, "%lld", (long long)r->pl_type);
    sb_puts(body, "\t{ ");
    cd_sb_ljust(body, c ? c->sym : symbuf, 18);
    sb_printf(body, ", 0x%02llx, %d, %lld, ", (long long)r->atck_no, level, (long long)a->down);
    if (a->launch) sb_printf(body, "%lld, %lld },\t/* ", (long long)a->vector, (long long)a->power);
    else sb_puts(body, "0xff, 0xff },\t/* ");
    cd_comment_check("hit rule", r->pl_type, note);
    if (note && note[0]) sb_puts(body, note);
    else sb_printf(body, "%s atck 0x%02llx", c ? c->name : c_data_char_name(r->pl_type, namebuf, sizeof namebuf),
                   (long long)r->atck_no);
    sb_puts(body, " */\n");
}

/* The source files a save changes: each file read once, its regions replaced one after another in its text, and written
   only when its text differs (a region in a file of its own is read and written alone) */
typedef struct {
    char *path, *orig, *text; /* owned by the cd_tmp mark */
} CdFileEdit;

static CdFileEdit *cd_edit_of(CdFileEdit *edits, size_t *n, const char *root, SrcRegionId region)
{
    char *path = cd_tmp(cd_join(root, src_region_path(region)));
    for (size_t i = 0; i < *n; i++)
        if (!strcmp(edits[i].path, path)) return &edits[i];
    CdFileEdit *e = &edits[(*n)++];
    e->path = path;
    e->orig = util_file_exists(path) ? cd_tmp(cd_read_source_or_die(path)) : NULL;
    e->text = e->orig;
    return e;
}

bool c_data_save_bounce_rules(const char *root, const BounceRule *rules, size_t n)
{
    size_t mk = cd_mark();
    CdFileEdit edits[3];
    size_t n_edits = 0, count = 0;
    StrBuf body;
    sb_init(&body);
    for (size_t i = 0; i < n; i++) {
        const BounceRule *r = &rules[i];
        const ConstChar *c;
        char namebuf[32], symbuf[32];
        const char *char_name, *char_sym, *atck_sym, *prop_sym;
        StrBuf cmt, atck_num, prop_num, h;
        if (r->prop == 0) continue;
        c = constants_char_by_id(r->pl_type);
        if (c) {
            char_name = c->name;
            char_sym = c->sym;
        } else {
            char_name = c_data_char_name(r->pl_type, namebuf, sizeof namebuf);
            snprintf(symbuf, sizeof symbuf, "%lld", (long long)r->pl_type);
            char_sym = symbuf;
        }
        sb_init(&atck_num);
        atck_sym = constants_standard_atck_name(r->atck_no);
        if (!atck_sym) {
            cd_sb_int(&atck_num, r->atck_no);
            atck_sym = atck_num.s;
        }
        sb_init(&prop_num);
        if (r->prop >= 0 && r->prop < 5) prop_sym = bounce_prop_syms[r->prop];
        else {
            cd_sb_int(&prop_num, r->prop);
            prop_sym = prop_num.s;
        }
        cd_comment_check("bounce", r->pl_type, r->comment);
        sb_init(&cmt);
        if (r->comment && *r->comment) sb_puts(&cmt, r->comment);
        else {
            sb_printf(&cmt, "%s atck 0x", char_name);
            cd_sb_hex(&cmt, r->atck_no, 2);
        }
        sb_init(&h);
        pyfloat_format_sb(&h, r->height, ".2f");
        sb_puts(&body, "\t{ ");
        cd_sb_ljust(&body, char_sym, 18);
        sb_puts(&body, ", ");
        cd_sb_ljust(&body, atck_sym, 14);
        sb_puts(&body, ", ");
        cd_sb_int(&body, r->need_air);
        sb_puts(&body, ", ");
        cd_sb_ljust(&body, prop_sym, 24);
        sb_puts(&body, ", ");
        cd_sb_int(&body, r->no_fly_screen);
        sb_printf(&body, ", %sf },\t/* %s */\n", h.s, cmt.s);
        sb_free(&cmt);
        sb_free(&atck_num);
        sb_free(&prop_num);
        sb_free(&h);
    }
    {
        CdFileEdit *e = cd_edit_of(edits, &n_edits, root, SRC_REGION_BOUNCE_RULES);
        if (e->text) e->text = cd_replace_region(e->text, SRC_REGION_BOUNCE_RULES, body.s, &count);
        sb_free(&body);
        if (!e->text || count == 0) {
            cd_release(mk);
            return false;
        }
    }
    /* air_hit_rules and ground_hit_rules, each between its two marks: a row for each version, one row when both
       versions are the same */
    for (int ground = 0; ground < 2; ground++) {
        size_t n_rows = 0;
        sb_init(&body);
        for (size_t i = 0; i < n; i++) {
            const BounceRule *r = &rules[i];
            const BounceAir *l = ground ? &r->ground[0] : &r->air[0], *h = l + 1;
            const char *note = ground ? r->ground_note : r->air_note; /* NULL: no note, the row names its move */
            if (l->on && h->on && l->down == h->down && l->launch == h->launch &&
                (!l->launch || (l->vector == h->vector && l->power == h->power))) {
                hit_row_put(&body, r, 2, l, note);
                n_rows++;
                continue;
            }
            if (l->on) hit_row_put(&body, r, 0, l, note), n_rows++;
            if (h->on) hit_row_put(&body, r, 1, h, note), n_rows++;
        }
        {
            SrcRegionId region = ground ? SRC_REGION_GROUND_HIT_RULES : SRC_REGION_AIR_HIT_RULES;
            CdFileEdit *e = cd_edit_of(edits, &n_edits, root, region);
            count = 0;
            if (e->text) e->text = cd_replace_region(e->text, region, body.s, &count);
            sb_free(&body);
            if (count == 0 && n_rows) { /* a source without the table cannot keep the rows */
                cd_release(mk);
                return false;
            }
        }
    }
    for (size_t i = 0; i < n_edits; i++) /* nothing is written before every region has been found */
        if (edits[i].text && strcmp(edits[i].text, edits[i].orig)) cd_write_text(edits[i].path, edits[i].text);
    cd_release(mk);
    return true;
}

void c_data_parse_cancel_rules(const char *root, CancelVec *out)
{
    size_t mk = cd_mark();
    char *path = cd_tmp(cd_join(root, src_region_path(SRC_REGION_CANCEL_RULES)));
    char *text;
    PyReMatch *m;
    StrList lines;
    PyRe *row_re = pyre_cached("\\{([^}]*)\\}\\s*,?\\s*(?:/\\*(.*?)\\*/)?", 0);
    if (!util_file_exists(path)) {
        cd_release(mk);
        return;
    }
    text = cd_tmp(cd_read_source_or_die(path));
    m = pyre_search(pyre_cached(src_regions[SRC_REGION_CANCEL_RULES].re1, PYRE_S), text, 0, PYRE_END);
    if (!m) {
        cd_release(mk);
        return;
    }
    lines = util_py_splitlines(cd_grp(m, 1), false);
    pyre_match_free(m);
    for (size_t li = 0; li < lines.n; li++) {
        PyReMatch *rm = pyre_search(row_re, lines.v[li], 0, PYRE_END);
        StrList parts;
        CancelRule r;
        int id;
        if (!rm) continue;
        parts = brace_parts(cd_grp(rm, 1));
        if (parts.n < 4) {
            strlist_free(&parts);
            pyre_match_free(rm);
            continue;
        }
        memset(&r, 0, sizeof r);
        r.pl_type = constants_char_sym_to_id(parts.v[0], &id) ? id : -1;
        if (r.pl_type < 0) r.pl_type = py_int0(parts.v[0]);
        if (r.pl_type == 0xFF) {
            strlist_free(&parts);
            pyre_match_free(rm);
            continue;
        }
        r.act_kind = py_int0(parts.v[1]);
        r.move_id = constants_atck_name_to_id(parts.v[2], &id) ? id : -1;
        if (r.move_id < 0) r.move_id = py_int0(parts.v[2]);
        r.flags = py_int0(parts.v[3]);
        if (parts.n >= 5) r.vers = (uint8_t)py_int0(parts.v[4]);
        {
            char *cmt = cd_grp(rm, 2);
            r.comment = util_py_strip(cmt ? cmt : "");
        }
        VEC_PUSH(out, r);
        strlist_free(&parts);
        pyre_match_free(rm);
    }
    strlist_free(&lines);
    cd_release(mk);
}

bool c_data_save_cancel_rules(const char *root, const CancelRule *rules, size_t n)
{
    StrBuf body;
    bool ok;
    sb_init(&body);
    for (size_t i = 0; i < n; i++) {
        const CancelRule *r = &rules[i];
        const ConstChar *c;
        char namebuf[32], symbuf[32];
        const char *char_name, *char_sym;
        StrBuf id_str, cmt;
        if (r->flags == 0) continue;
        c = constants_char_by_id(r->pl_type);
        if (c) {
            char_name = c->name;
            char_sym = c->sym;
        } else {
            char_name = c_data_char_name(r->pl_type, namebuf, sizeof namebuf);
            snprintf(symbuf, sizeof symbuf, "%lld", (long long)r->pl_type);
            char_sym = symbuf;
        }
        sb_init(&id_str);
        if (r->act_kind == 0) {
            const char *nm = constants_standard_atck_name(r->move_id);
            if (nm) sb_puts(&id_str, nm);
            else {
                sb_puts(&id_str, "0x");
                cd_sb_hex(&id_str, r->move_id, 2);
            }
        } else cd_sb_int(&id_str, r->move_id);
        cd_comment_check("cancel", r->pl_type, r->comment);
        sb_init(&cmt);
        if (r->comment && *r->comment) sb_puts(&cmt, r->comment);
        else sb_printf(&cmt, "%s %s %s", char_name, r->act_kind == 1 ? "sp" : "atck", id_str.s);
        sb_puts(&body, "\t{ ");
        cd_sb_ljust(&body, char_sym, 18);
        sb_puts(&body, ", ");
        cd_sb_int(&body, r->act_kind);
        sb_puts(&body, ", ");
        cd_sb_ljust(&body, id_str.s, 14);
        sb_puts(&body, ", 0x");
        cd_sb_hex(&body, r->flags, 2);
        if (r->vers && r->vers != CANCEL_VERS_ALL) {
            sb_puts(&body, ", 0x");
            cd_sb_hex(&body, r->vers, 2);
        }
        sb_printf(&body, " },\t/* %s */\n", cmt.s);
        sb_free(&id_str);
        sb_free(&cmt);
    }
    ok = cd_file_save_region(root, SRC_REGION_CANCEL_RULES, body.s);
    sb_free(&body);
    return ok;
}

/* rbeat_rules[] of src/pl_com.c (its rows are in src/rules/rbeat_rules.h), between REVERSE_BEAT_BEGIN and REVERSE_BEAT_END: { pl_type, pct }, one row per
   character with reverse beat. Read and written as the cancel rules are: the save rewrites the region only. */
void c_data_parse_rbeat_rules(const char *root, RbeatVec *out)
{
    size_t mk = cd_mark();
    char *path = cd_tmp(cd_join(root, src_region_path(SRC_REGION_REVERSE_BEAT)));
    char *text;
    PyReMatch *m;
    StrList lines;
    PyRe *row_re = pyre_cached("\\{([^}]*)\\}\\s*,?\\s*(?:/\\*(.*?)\\*/)?", 0);
    if (!util_file_exists(path)) {
        cd_release(mk);
        return;
    }
    text = cd_tmp(cd_read_source_or_die(path));
    m = pyre_search(pyre_cached(src_regions[SRC_REGION_REVERSE_BEAT].re1, PYRE_S), text, 0, PYRE_END);
    if (!m) {
        cd_release(mk);
        return;
    }
    lines = util_py_splitlines(cd_grp(m, 1), false);
    pyre_match_free(m);
    for (size_t li = 0; li < lines.n; li++) {
        PyReMatch *rm = pyre_search(row_re, lines.v[li], 0, PYRE_END);
        StrList parts;
        RbeatRule r;
        int id;
        if (!rm) continue;
        parts = brace_parts(cd_grp(rm, 1));
        if (parts.n < 2) {
            strlist_free(&parts);
            pyre_match_free(rm);
            continue;
        }
        memset(&r, 0, sizeof r);
        r.pl_type = constants_char_sym_to_id(parts.v[0], &id) ? id : -1;
        if (r.pl_type < 0) r.pl_type = py_int0(parts.v[0]);
        if (r.pl_type == 0xFF) {
            strlist_free(&parts);
            pyre_match_free(rm);
            continue;
        }
        r.pct = py_int0(parts.v[1]);
        {
            char *cmt = cd_grp(rm, 2);
            r.comment = util_py_strip(cmt ? cmt : "");
        }
        VEC_PUSH(out, r);
        strlist_free(&parts);
        pyre_match_free(rm);
    }
    strlist_free(&lines);
    cd_release(mk);
}

/* The reverse-beat percent of character char_id without a row, as pl_rbeat_pct (src/pl_com.c) gives it on the
 * ground: RBEAT_DEFAULT_PCT less RBEAT_CHAIN_STEP_PCT for each normal its rbeat_chain_len[] row (between
 * RBEAT_CHAIN_LEN_BEGIN and RBEAT_CHAIN_LEN_END: ground, normal jump, super jump) is short of six; RBEAT_DEFAULT_PCT
 * itself for an entry of 0, a character past the table or no table; -1 if RBEAT_DEFAULT_PCT is missing. air, when
 * not NULL, gets the normal jump's and the super jump's percents the same way. */
int64_t c_data_parse_rbeat_default(const char *root, int64_t char_id, int64_t air[2])
{
    int64_t out[3] = {-1, -1, -1};
    size_t mk = cd_mark();
    /* the defines are in the source file the table is declared in, its rows in a file of their own: the text the
       compiler sees has both (src_read_spliced) */
    char *text = src_read_spliced(root, src_files[src_files[src_regions[SRC_REGION_RBEAT_CHAIN_LEN].file].home].slash, NULL, NULL);
    int64_t pct = -1;
    if (text) {
        cd_tmp(text);
        PyReMatch *m = pyre_search(pyre_cached("#define\\s+RBEAT_DEFAULT_PCT\\s+(\\d+)", 0), text, 0, PYRE_END);
        if (m) {
            pct = py_int0(cd_grp(m, 1));
            pyre_match_free(m);
        }
        int64_t step = 0;
        m = pyre_search(pyre_cached("#define\\s+RBEAT_CHAIN_STEP_PCT\\s+(\\d+)", 0), text, 0, PYRE_END);
        if (m) {
            step = py_int0(cd_grp(m, 1));
            pyre_match_free(m);
        }
        char mark_b[64], mark_e[64]; /* the markers as the source writes them: the name in a comment, one space each side */
        snprintf(mark_b, sizeof mark_b, "/* %s */", src_regions[SRC_REGION_RBEAT_CHAIN_LEN].begin);
        snprintf(mark_e, sizeof mark_e, "/* %s */", src_regions[SRC_REGION_RBEAT_CHAIN_LEN].end);
        const char *b = strstr(text, mark_b), *e = strstr(text, mark_e);
        int64_t len[3] = {0, 0, 0};
        if (pct >= 0 && b && e && e > b && char_id >= 0) {
            b += strlen(mark_b);
            char *region = cd_tmp(util_xstrndup(b, (size_t)(e - b)));
            char *body = cd_tmp(c_data_strip_c_comments(region));
            int64_t idx = 0;
            for (const char *p = body; *p; p++) {
                if (*p < '0' || *p > '9') continue;
                char *end;
                long v = strtol(p, &end, 0);
                if (idx / 3 == char_id) len[idx % 3] = v;
                if (++idx / 3 > char_id) break;
                p = end - 1;
            }
        }
        for (int k = 0; k < 3 && pct >= 0; k++) out[k] = len[k] > 0 && len[k] <= 6 ? pct - step * (6 - len[k]) : pct;
    }
    cd_release(mk);
    if (air) {
        air[0] = out[1];
        air[1] = out[2];
    }
    return out[0];
}

bool c_data_save_rbeat_rules(const char *root, const RbeatRule *rules, size_t n)
{
    StrBuf body;
    bool ok;
    sb_init(&body);
    for (size_t i = 0; i < n; i++) {
        const RbeatRule *r = &rules[i];
        const ConstChar *c = constants_char_by_id(r->pl_type);
        char namebuf[32], symbuf[32];
        const char *char_name, *char_sym;
        if (c) {
            char_name = c->name;
            char_sym = c->sym;
        } else {
            char_name = c_data_char_name(r->pl_type, namebuf, sizeof namebuf);
            snprintf(symbuf, sizeof symbuf, "%lld", (long long)r->pl_type);
            char_sym = symbuf;
        }
        sb_puts(&body, "\t{ ");
        cd_sb_ljust(&body, char_sym, 18);
        sb_puts(&body, ", ");
        cd_sb_int(&body, r->pct);
        cd_comment_check("reverse beat", r->pl_type, r->comment);
        if (r->comment && *r->comment) sb_printf(&body, " },\t/* %s */\n", r->comment);
        else sb_printf(&body, " },\t/* %s: reverse beat */\n", char_name);
    }
    ok = cd_file_save_region(root, SRC_REGION_REVERSE_BEAT, body.s);
    sb_free(&body);
    return ok;
}

RbeatVec c_data_rbeat_rules_copy(const RbeatRule *v, size_t n)
{
    RbeatVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    out.n = out.cap = n;
    for (size_t i = 0; i < n; i++) {
        out.v[i] = v[i];
        out.v[i].comment = v[i].comment ? util_xstrdup(v[i].comment) : NULL;
    }
    return out;
}

void c_data_rbeat_rules_free(RbeatVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].comment);
    VEC_FREE(v);
}

/* ---- chain_off_rules[] and nml_from_rules[] of src/pl_com.c (rows in src/rules/chain_off_rules.h and nml_from_rules.h; chains on or off, "from" limits of the normal cancels) ----
   Read and written as rbeat_rules[] are: the save rewrites the region between the markers only, with the line ends the
   file has. */

/* the text between the markers of region, in its file (owned by the cd_tmp mark), NULL when the file or the markers are
   missing */
static char *cd_file_region_body(const char *root, SrcRegionId region)
{
    char *path = cd_tmp(cd_join(root, src_region_path(region)));
    PyReMatch *m;
    char *body;
    if (!util_file_exists(path)) return NULL;
    m = pyre_search(pyre_cached(src_regions[region].re1, PYRE_S), cd_tmp(cd_read_source_or_die(path)), 0, PYRE_END);
    if (!m) return NULL;
    body = cd_grp(m, 1);
    pyre_match_free(m);
    return body;
}

/* the rows of a region: { body } and the comment after it, the body split at its top-level commas */
typedef struct {
    StrList parts;
    char *comment;
} CdRow;
typedef VEC(CdRow) CdRows;

static CdRows cd_region_rows(const char *region)
{
    CdRows out = {0};
    StrList lines = util_py_splitlines(region, false);
    PyRe *row_re = pyre_cached("\\{((?:[^{}()]|\\([^()]*\\))*)\\}\\s*,?\\s*(?:/\\*(.*?)\\*/)?", 0);
    for (size_t li = 0; li < lines.n; li++) {
        PyReMatch *rm = pyre_search(row_re, lines.v[li], 0, PYRE_END);
        CdRow row = {0};
        StrBuf cur;
        int depth = 0;
        if (!rm) continue;
        sb_init(&cur);
        for (const char *p = cd_grp(rm, 1);; p++) {
            if (!*p || (*p == ',' && !depth)) {
                char *t = util_py_strip(cur.s ? cur.s : "");
                if (*t) strlist_push(&row.parts, t);
                free(t);
                sb_free(&cur);
                sb_init(&cur);
                if (!*p) break;
                continue;
            }
            if (*p == '(') depth++;
            if (*p == ')') depth--;
            sb_putc(&cur, *p);
        }
        sb_free(&cur);
        {
            char *cmt = cd_grp(rm, 2);
            row.comment = util_py_strip(cmt ? cmt : "");
        }
        pyre_match_free(rm);
        VEC_PUSH(&out, row);
    }
    strlist_free(&lines);
    return out;
}

static void cd_rows_free(CdRows *rows)
{
    for (size_t i = 0; i < rows->n; i++) {
        strlist_free(&rows->v[i].parts);
        free(rows->v[i].comment);
    }
    VEC_FREE(rows);
}

static int64_t cd_char_value(const char *tok)
{
    int id;
    return constants_char_sym_to_id(tok, &id) ? id : py_int0(tok);
}

static const char *cd_char_sym(int64_t pl_type, char *buf, size_t n)
{
    const ConstChar *c = constants_char_by_id(pl_type);
    if (c) return c->sym;
    snprintf(buf, n, "%lld", (long long)pl_type);
    return buf;
}

/* a symbol of syms (its index), else the number */
static int64_t cd_sym_value(const char *tok, const char *const *syms, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(tok, syms[i])) return (int64_t)i;
    return py_int0(tok);
}

/* NML_TGT( stance, pk, level ), or a number */
static int64_t cd_tgt_value(const char *tok)
{
    PyReMatch *m = pyre_search(pyre_cached("^NML_TGT\\(\\s*(\\w+)\\s*,\\s*(\\w+)\\s*,\\s*(\\w+)\\s*\\)$", 0), tok, 0, PYRE_END);
    int64_t v;
    if (!m) return py_int0(tok);
    v = nml_cancels_tgt_value(cd_sym_value(cd_grp(m, 1), nml_cancels_stance_syms, 3),
                              cd_sym_value(cd_grp(m, 2), nml_cancels_pk_syms, 2),
                              cd_sym_value(cd_grp(m, 3), nml_cancels_level_syms, 3));
    pyre_match_free(m);
    return v;
}

/* NML_DIR_ keys joined by |, NML_DIR_ANY, or numbers */
static int64_t cd_dirs_value(const char *text)
{
    StrList toks = util_py_split(text, "|");
    int64_t v = 0;
    for (size_t i = 0; i < toks.n; i++) {
        char *t = util_py_strip(toks.v[i]);
        bool found = !strcmp(t, "NML_DIR_ANY");
        if (found) v |= NML_CANCELS_DIR_ANY;
        for (size_t k = 0; !found && k < 5; k++) {
            if (!strcmp(t, nml_cancels_dir_syms[k].sym)) {
                v |= nml_cancels_dir_syms[k].bit;
                found = true;
            }
        }
        if (!found) v |= py_int0(t);
        free(t);
    }
    strlist_free(&toks);
    return v;
}

void c_data_parse_chain_off_rules(const char *root, ChainOffVec *out)
{
    size_t mk = cd_mark();
    char *region = cd_file_region_body(root, SRC_REGION_CHAIN_RULES);
    CdRows rows = cd_region_rows(region ? region : "");
    for (size_t i = 0; i < rows.n; i++) {
        ChainOffRule r;
        if (rows.v[i].parts.n < 1) continue;
        r.pl_type = cd_char_value(rows.v[i].parts.v[0]);
        if (r.pl_type == 0xFF) continue;
        r.comment = util_xstrdup(rows.v[i].comment);
        VEC_PUSH(out, r);
    }
    cd_rows_free(&rows);
    cd_release(mk);
}

bool c_data_save_chain_off_rules(const char *root, const ChainOffRule *rules, size_t n)
{
    StrBuf body;
    bool ok;
    sb_init(&body);
    sb_puts(&body, "");
    for (size_t i = 0; i < n; i++) {
        char symbuf[32], namebuf[32];
        sb_puts(&body, "\t{ ");
        sb_puts(&body, cd_char_sym(rules[i].pl_type, symbuf, sizeof symbuf));
        cd_comment_check("chains off", rules[i].pl_type, rules[i].comment);
        if (rules[i].comment && *rules[i].comment) sb_printf(&body, " },\t/* %s */\n", rules[i].comment);
        else sb_printf(&body, " },\t/* %s: chains off */\n", c_data_char_name(rules[i].pl_type, namebuf, sizeof namebuf));
    }
    ok = cd_file_save_region(root, SRC_REGION_CHAIN_RULES, body.s);
    sb_free(&body);
    return ok;
}

ChainOffVec c_data_chain_off_rules_copy(const ChainOffRule *v, size_t n)
{
    ChainOffVec out = {0};
    for (size_t i = 0; i < n; i++) {
        ChainOffRule r = {v[i].pl_type, v[i].comment ? util_xstrdup(v[i].comment) : NULL};
        VEC_PUSH(&out, r);
    }
    return out;
}

void c_data_chain_off_rules_free(ChainOffVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].comment);
    VEC_FREE(v);
}

void c_data_parse_nml_from_rules(const char *root, NmlFromVec *out)
{
    size_t mk = cd_mark();
    char *region = cd_file_region_body(root, SRC_REGION_NML_FROM_RULES);
    CdRows rows = cd_region_rows(region ? region : "");
    for (size_t i = 0; i < rows.n; i++) {
        const StrList *p = &rows.v[i].parts;
        NmlFromRule r;
        if (p->n < 4) continue;
        r.pl_type = cd_char_value(p->v[0]);
        if (r.pl_type == 0xFF) continue;
        r.tgt = cd_tgt_value(p->v[1]);
        r.dirs = cd_dirs_value(p->v[2]);
        r.src = py_int0(p->v[3]);
        r.comment = util_xstrdup(rows.v[i].comment);
        VEC_PUSH(out, r);
    }
    cd_rows_free(&rows);
    cd_release(mk);
}

bool c_data_save_nml_from_rules(const char *root, const NmlFromRule *rules, size_t n)
{
    StrBuf body;
    bool ok;
    sb_init(&body);
    sb_puts(&body, "");
    for (size_t i = 0; i < n; i++) {
        const NmlFromRule *r = &rules[i];
        char symbuf[32], namebuf[32];
        int64_t stance, pk, level;
        nml_cancels_tgt_parts(r->tgt, &stance, &pk, &level);
        sb_puts(&body, "\t{ ");
        sb_puts(&body, cd_char_sym(r->pl_type, symbuf, sizeof symbuf));
        if (stance >= 0 && stance < 3 && pk >= 0 && pk < 2 && level >= 0 && level < 3)
            sb_printf(&body, ", NML_TGT( %s, %s, %s ), ", nml_cancels_stance_syms[stance], nml_cancels_pk_syms[pk],
                      nml_cancels_level_syms[level]);
        else
            sb_printf(&body, ", %lld, ", (long long)r->tgt);
        if ((r->dirs & NML_CANCELS_DIR_ANY) == NML_CANCELS_DIR_ANY) sb_puts(&body, "NML_DIR_ANY");
        else {
            bool first = true;
            for (size_t k = 0; k < 5; k++) {
                if (!(r->dirs & nml_cancels_dir_syms[k].bit)) continue;
                sb_printf(&body, "%s%s", first ? "" : " | ", nml_cancels_dir_syms[k].sym);
                first = false;
            }
            if (first) sb_puts(&body, "0");
        }
        sb_printf(&body, ", 0x%02llx", (unsigned long long)r->src);
        cd_comment_check("From limit", r->pl_type, r->comment);
        if (r->comment && *r->comment) sb_printf(&body, " },\t/* %s */\n", r->comment);
        else sb_printf(&body, " },\t/* %s: from limit */\n", c_data_char_name(r->pl_type, namebuf, sizeof namebuf));
    }
    ok = cd_file_save_region(root, SRC_REGION_NML_FROM_RULES, body.s);
    sb_free(&body);
    return ok;
}

NmlFromVec c_data_nml_from_rules_copy(const NmlFromRule *v, size_t n)
{
    NmlFromVec out = {0};
    for (size_t i = 0; i < n; i++) {
        NmlFromRule r = v[i];
        r.comment = v[i].comment ? util_xstrdup(v[i].comment) : NULL;
        VEC_PUSH(&out, r);
    }
    return out;
}

void c_data_nml_from_rules_free(NmlFromVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].comment);
    VEC_FREE(v);
}

/* ---- pds_rules[], pds_move_opts[], and pds_exempt_installs[] of src/pl_pds.c ---- */

static const PdsInstallDef PDS_INSTALL_DEFS[] = {
    {1, 0x12, -1, "PDS_INST_HAYATO_FIELD", "Plasma Field"},
    {2, 0x05, -1, "PDS_INST_STRIDER_OUROBOROS", "Ouroboros"},
    {3, 0x07, 0x39, "PDS_INST_WOLVERINE_CHARGE", "Berserker Charge"},
    {4, 0x29, -1, "PDS_INST_JUGGERNAUT_POWERUP", "Power Up"},
    {5, 0x2F, -1, "PDS_INST_SAMURAI_ELEMENT", "Elemental Install (Fire/Ice/Thunder)"},
    {6, 0x01, -1, "PDS_INST_ZANGIEF_MECHA", "Mecha Zangief"},
    {7, 0x32, -1, "PDS_INST_COLOSSUS_ARMOR", "Super Armor"},
    {8, 0x31, -1, "PDS_INST_SPIRAL_DANCE", "Metamorphosis / Speed Up"},
    {9, 0x03, -1, "PDS_INST_MORRIGAN_MIRROR", "Astral Vision"},
    {10, 0x2D, -1, "PDS_INST_SHUMA_CHAOS", "Chaos Dimension"},
};

const PdsInstallDef *c_data_pds_install_defs(size_t *out_n)
{
    if (out_n) *out_n = sizeof PDS_INSTALL_DEFS / sizeof PDS_INSTALL_DEFS[0];
    return PDS_INSTALL_DEFS;
}

const PdsInstallDef *c_data_pds_install_for_char(int64_t char_id)
{
    for (size_t i = 0; i < sizeof PDS_INSTALL_DEFS / sizeof PDS_INSTALL_DEFS[0]; i++) {
        if (PDS_INSTALL_DEFS[i].char_id == char_id ||
            (PDS_INSTALL_DEFS[i].char_id2 >= 0 && PDS_INSTALL_DEFS[i].char_id2 == char_id))
            return &PDS_INSTALL_DEFS[i];
    }
    return NULL;
}

const PdsInstallDef *c_data_pds_install_by_id(int64_t id)
{
    for (size_t i = 0; i < sizeof PDS_INSTALL_DEFS / sizeof PDS_INSTALL_DEFS[0]; i++)
        if (PDS_INSTALL_DEFS[i].id == id) return &PDS_INSTALL_DEFS[i];
    return NULL;
}

void c_data_parse_pds(const char *root, PdsData *out)
{
    size_t mk = cd_mark();
    char *rules_reg, *opts_reg, *inst_reg;
    memset(out, 0, sizeof *out);

    rules_reg = cd_file_region_body(root, SRC_REGION_PDS_RULES);
    if (rules_reg) {
        CdRows rows = cd_region_rows(rules_reg);
        for (size_t i = 0; i < rows.n; i++) {
            const StrList *p = &rows.v[i].parts;
            PdsExemptRule r;
            if (p->n < 2) continue;
            r.pl_type = cd_char_value(p->v[0]);
            r.atck_no = py_int0(p->v[1]);
            if (r.pl_type == 0xFF && r.atck_no == 0xFF) continue;
            r.comment = util_xstrdup(rows.v[i].comment ? rows.v[i].comment : "");
            VEC_PUSH(&out->exempt, r);
        }
        cd_rows_free(&rows);
    }

    opts_reg = cd_file_region_body(root, SRC_REGION_PDS_OPTS);
    if (opts_reg) {
        CdRows rows = cd_region_rows(opts_reg);
        for (size_t i = 0; i < rows.n; i++) {
            const StrList *p = &rows.v[i].parts;
            PdsOptRule r;
            if (p->n < 4) continue;
            r.pl_type = cd_char_value(p->v[0]);
            if (r.pl_type == 0xFF) continue;
            r.atck_no = py_int0(p->v[1]);
            r.group = py_int0(p->v[2]);
            r.free_uses = py_int0(p->v[3]);
            r.comment = util_xstrdup(rows.v[i].comment ? rows.v[i].comment : "");
            VEC_PUSH(&out->opts, r);
        }
        cd_rows_free(&rows);
    }

    inst_reg = cd_file_region_body(root, SRC_REGION_PDS_INSTALLS);
    if (inst_reg) {
        StrList lines = util_py_splitlines(inst_reg, false);
        PyRe *inst_re = pyre_cached("^\\s*([A-Za-z_][A-Za-z0-9_]*|0[xX][0-9a-fA-F]+|[0-9]+)\\s*,?\\s*(?:/\\*(.*?)\\*/)?", 0);
        for (size_t li = 0; li < lines.n; li++) {
            PyReMatch *m = pyre_search(inst_re, lines.v[li], 0, PYRE_END);
            PdsInstallRule r = {0};
            char *tok;
            const PdsInstallDef *def = NULL;
            if (!m) continue;
            tok = cd_grp(m, 1);
            for (size_t k = 0; k < sizeof PDS_INSTALL_DEFS / sizeof PDS_INSTALL_DEFS[0]; k++) {
                if (!strcmp(tok, PDS_INSTALL_DEFS[k].sym)) {
                    def = &PDS_INSTALL_DEFS[k];
                    break;
                }
            }
            r.id = def ? def->id : py_int0(tok);
            if (r.id > 0) {
                char *cmt = cd_grp(m, 2);
                r.comment = util_py_strip(cmt ? cmt : "");
                VEC_PUSH(&out->installs, r);
            }
            pyre_match_free(m);
        }
        strlist_free(&lines);
    }

    cd_release(mk);
}

static void pds_append_comment(StrBuf *sb, const char *table, int64_t pl_type, const char *comment)
{
    cd_comment_check(table, pl_type, comment);
    if (comment && *comment) sb_printf(sb, "\t/* %s */\n", comment);
    else sb_putc(sb, '\n');
}

bool c_data_save_pds(const char *root, const PdsData *pds)
{
    size_t mk = cd_mark();
    CdFileEdit edits[3], *e;
    size_t n_edits = 0;
    StrBuf rbody, obody, ibody;
    size_t c1 = 0, c2 = 0, c3 = 0;
    if (!pds || !util_file_exists(cd_tmp(cd_join(root, src_region_path(SRC_REGION_PDS_RULES))))) {
        cd_release(mk);
        return false;
    }
    sb_init(&rbody);
    sb_puts(&rbody, "");
    for (size_t i = 0; i < pds->exempt.n; i++) {
        const PdsExemptRule *r = &pds->exempt.v[i];
        char symbuf[32];
        sb_printf(&rbody, "\t{ %s, 0x%02llx },", cd_char_sym(r->pl_type, symbuf, sizeof symbuf),
                  (unsigned long long)(r->atck_no & 0xff));
        pds_append_comment(&rbody, "PDS exempt", r->pl_type, r->comment);
    }
    sb_init(&obody);
    sb_puts(&obody, "");
    for (size_t i = 0; i < pds->opts.n; i++) {
        const PdsOptRule *r = &pds->opts.v[i];
        char symbuf[32];
        sb_printf(&obody, "\t{ %s, 0x%02llx, %lld, %lld },", cd_char_sym(r->pl_type, symbuf, sizeof symbuf),
                  (unsigned long long)(r->atck_no & 0xff), (long long)r->group, (long long)r->free_uses);
        pds_append_comment(&obody, "PDS option", r->pl_type, r->comment);
    }
    sb_init(&ibody);
    sb_puts(&ibody, "");
    for (size_t i = 0; i < pds->installs.n; i++) {
        const PdsInstallRule *r = &pds->installs.v[i];
        const PdsInstallDef *def = c_data_pds_install_by_id(r->id);
        if (def) sb_printf(&ibody, "\t%s,", def->sym);
        else sb_printf(&ibody, "\t%lld,", (long long)r->id);
        pds_append_comment(&ibody, "PDS install", -1, r->comment);
    }

    /* each table's region in its own file, or all three in one */
    e = cd_edit_of(edits, &n_edits, root, SRC_REGION_PDS_RULES);
    if (e->text) e->text = cd_replace_region(e->text, SRC_REGION_PDS_RULES, rbody.s, &c1);
    e = cd_edit_of(edits, &n_edits, root, SRC_REGION_PDS_OPTS);
    if (e->text) e->text = cd_replace_region(e->text, SRC_REGION_PDS_OPTS, obody.s, &c2);
    e = cd_edit_of(edits, &n_edits, root, SRC_REGION_PDS_INSTALLS);
    if (e->text) e->text = cd_replace_region(e->text, SRC_REGION_PDS_INSTALLS, ibody.s, &c3);
    sb_free(&rbody);
    sb_free(&obody);
    sb_free(&ibody);
    if (!c1 || !c2 || !c3) { /* nothing is written before every region has been found */
        cd_release(mk);
        return false;
    }
    for (size_t i = 0; i < n_edits; i++)
        if (edits[i].text && strcmp(edits[i].text, edits[i].orig)) cd_write_text(edits[i].path, edits[i].text);
    cd_release(mk);
    return true;
}

PdsData c_data_pds_copy(const PdsData *src)
{
    PdsData out = {0};
    if (!src) return out;
    for (size_t i = 0; i < src->exempt.n; i++) {
        PdsExemptRule r = src->exempt.v[i];
        r.comment = r.comment ? util_xstrdup(r.comment) : NULL;
        VEC_PUSH(&out.exempt, r);
    }
    for (size_t i = 0; i < src->opts.n; i++) {
        PdsOptRule r = src->opts.v[i];
        r.comment = r.comment ? util_xstrdup(r.comment) : NULL;
        VEC_PUSH(&out.opts, r);
    }
    for (size_t i = 0; i < src->installs.n; i++) {
        PdsInstallRule r = src->installs.v[i];
        r.comment = r.comment ? util_xstrdup(r.comment) : NULL;
        VEC_PUSH(&out.installs, r);
    }
    return out;
}

void c_data_pds_free(PdsData *pds)
{
    if (!pds) return;
    for (size_t i = 0; i < pds->exempt.n; i++) free(pds->exempt.v[i].comment);
    VEC_FREE(&pds->exempt);
    for (size_t i = 0; i < pds->opts.n; i++) free(pds->opts.v[i].comment);
    VEC_FREE(&pds->opts);
    for (size_t i = 0; i < pds->installs.n; i++) free(pds->installs.v[i].comment);
    VEC_FREE(&pds->installs);
}

static bool pds_same_str(const char *a, const char *b)
{
    return !strcmp(a ? a : "", b ? b : "");
}

bool c_data_pds_equal(const PdsData *a, const PdsData *b)
{
    if (a == b) return true;
    if (!a || !b) return false;
    if (a->exempt.n != b->exempt.n || a->opts.n != b->opts.n || a->installs.n != b->installs.n) return false;
    for (size_t i = 0; i < a->exempt.n; i++) {
        const PdsExemptRule *x = &a->exempt.v[i], *y = &b->exempt.v[i];
        if (x->pl_type != y->pl_type || x->atck_no != y->atck_no || !pds_same_str(x->comment, y->comment))
            return false;
    }
    for (size_t i = 0; i < a->opts.n; i++) {
        const PdsOptRule *x = &a->opts.v[i], *y = &b->opts.v[i];
        if (x->pl_type != y->pl_type || x->atck_no != y->atck_no || x->group != y->group ||
            x->free_uses != y->free_uses || !pds_same_str(x->comment, y->comment))
            return false;
    }
    for (size_t i = 0; i < a->installs.n; i++) {
        const PdsInstallRule *x = &a->installs.v[i], *y = &b->installs.v[i];
        if (x->id != y->id || !pds_same_str(x->comment, y->comment)) return false;
    }
    return true;
}

void c_data_parse_chain_tables(const char *root, int64_t char_id, StrMap *out)
{
    size_t mk = cd_mark();
    char name[64];
    char *path, *raw, *text;
    PyReIter *it;
    PyReMatch *m;
    smap_init(out);
    snprintf(name, sizeof name, "src/s_pl%02llx.c", (long long)char_id);
    path = cd_tmp(cd_join(root, name));
    if (!util_file_exists(path)) {
        cd_release(mk);
        return;
    }
    raw = cd_tmp(cd_read_source_or_die(path));
    text = cd_tmp(c_data_strip_c_comments(raw));
    it = pyre_finditer(pyre_cached("static\\s+Sint8\\s+(\\w+_tbl)\\s*\\[\\s*4\\s*\\]\\s*=\\s*\\{([^}]*)\\}", 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        IntVec vals = {0};
        cd_parse_int_list(cd_grp(m, 2), &vals);
        if (vals.n == 4) {
            char *key = cd_grp(m, 1);
            SmapVal old;
            IntVec *copy = util_xmalloc(sizeof *copy);
            *copy = vals;
            if (smap_get(out, key, &old)) {
                VEC_FREE((IntVec *)old.p);
                free(old.p);
            }
            smap_set(out, key, smap_val_p(copy));
        } else VEC_FREE(&vals);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    cd_release(mk);
}

void c_data_free_chain_tables(StrMap *m)
{
    size_t it = 0;
    const char *key;
    SmapVal val;
    while (smap_next(m, &it, &key, &val)) {
        VEC_FREE((IntVec *)val.p);
        free(val.p);
    }
    smap_free(m);
}

/* ---- deep-copy and free helpers for snapshots ---- */

SeqItemVec c_data_seq_items_copy(const SeqItem *items, size_t n)
{
    SeqItemVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    out.n = out.cap = n;
    for (size_t i = 0; i < n; i++) {
        out.v[i] = items[i];
        out.v[i].target = items[i].target ? util_xstrdup(items[i].target) : NULL;
    }
    return out;
}

void c_data_seq_items_free(SeqItemVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].target);
    VEC_FREE(v);
}

FrameBoxVec c_data_frame_boxes_copy(const FrameBox *v, size_t n)
{
    FrameBoxVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    memcpy(out.v, v, n * sizeof *out.v);
    out.n = out.cap = n;
    return out;
}

HitBoxVec c_data_hit_boxes_copy(const HitBox *v, size_t n)
{
    HitBoxVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    memcpy(out.v, v, n * sizeof *out.v);
    out.n = out.cap = n;
    return out;
}

HitDataVec c_data_hit_data_copy(const HitData *v, size_t n)
{
    HitDataVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    out.n = out.cap = n;
    for (size_t i = 0; i < n; i++) {
        out.v[i] = v[i];
        out.v[i].comment = v[i].comment ? util_xstrdup(v[i].comment) : NULL;
    }
    return out;
}

void c_data_hit_data_free(HitDataVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].comment);
    VEC_FREE(v);
}

BounceVec c_data_bounce_rules_copy(const BounceRule *v, size_t n)
{
    BounceVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    out.n = out.cap = n;
    for (size_t i = 0; i < n; i++) {
        out.v[i] = v[i];
        out.v[i].comment = v[i].comment ? util_xstrdup(v[i].comment) : NULL;
        out.v[i].air_note = v[i].air_note ? util_xstrdup(v[i].air_note) : NULL;
        out.v[i].ground_note = v[i].ground_note ? util_xstrdup(v[i].ground_note) : NULL;
    }
    return out;
}

void c_data_bounce_rule_free_text(BounceRule *r)
{
    free(r->comment);
    free(r->air_note);
    free(r->ground_note);
    r->comment = r->air_note = r->ground_note = NULL;
}

void c_data_bounce_rules_free(BounceVec *v)
{
    for (size_t i = 0; i < v->n; i++) c_data_bounce_rule_free_text(&v->v[i]);
    VEC_FREE(v);
}

CancelVec c_data_cancel_rules_copy(const CancelRule *v, size_t n)
{
    CancelVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    out.n = out.cap = n;
    for (size_t i = 0; i < n; i++) {
        out.v[i] = v[i];
        out.v[i].comment = v[i].comment ? util_xstrdup(v[i].comment) : NULL;
    }
    return out;
}

void c_data_cancel_rules_free(CancelVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].comment);
    VEC_FREE(v);
}

IntVec c_data_intvec_copy(const int64_t *v, size_t n)
{
    IntVec out = {0};
    if (!n) return out;
    out.v = util_xmalloc(n * sizeof *out.v);
    memcpy(out.v, v, n * sizeof *out.v);
    out.n = out.cap = n;
    return out;
}
