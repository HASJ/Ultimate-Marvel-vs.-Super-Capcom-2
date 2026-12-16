/* c_data_load.c: the readers of c_data.py: plXX_def.h, char_XX.c, frame_boxXX.c, hit_XX.c, hit_dtXX.c, the scan of
 * s_plXX.c, shlXX_*.c and plsXX_*.c, and load_character. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "c_data_priv.h"
#include "constants.h"
#include "pyre.h"

/* ---- small helpers ---- */

static int64_t int0(const char *s)
{
    int64_t v;
    if (!util_py_int(s, 0, &v)) util_die("ValueError: invalid literal for int() with base 0: '%s'", s);
    return v;
}

static void set_err(char **err, const char *fmt, ...) UTIL_PRINTF(2, 3);
static void set_err(char **err, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    *err = sb_take(&sb);
}

static bool match_hex_or_dec(const char *s)
{
    PyReMatch *m = pyre_fullmatch(pyre_cached("0x[0-9a-fA-F]+|\\d+", 0), s, 0, PYRE_END);
    if (!m) return false;
    pyre_match_free(m);
    return true;
}

static bool match_dec_or_hex(const char *s)
{
    PyReMatch *m = pyre_fullmatch(pyre_cached("\\d+|0x[0-9a-fA-F]+", 0), s, 0, PYRE_END);
    if (!m) return false;
    pyre_match_free(m);
    return true;
}

static bool in_intvec(const IntVec *l, int64_t v)
{
    for (size_t i = 0; i < l->n; i++)
        if (l->v[i] == v) return true;
    return false;
}

/* ---- parse_pl_def_h ---- */

void c_data_parse_pl_def_h(const char *root, int64_t char_id, IntStrMap *atck_names, IntStrMap *sp_names, StrMap *defs)
{
    size_t mk = cd_mark();
    char name[64];
    char *path, *text;
    StrList lines;
    PyRe *re;
    memset(atck_names, 0, sizeof *atck_names);
    memset(sp_names, 0, sizeof *sp_names);
    smap_init(defs);
    for (size_t i = 0; i < CONSTANTS_N_STANDARD_ATCK; i++) c_data_intstr_set(atck_names, constants_standard_atck_names[i].id, constants_standard_atck_names[i].name);
    for (size_t i = 0; i < CONSTANTS_N_STANDARD_ATCK; i++) {
        int id = 0;
        constants_atck_name_to_id(constants_standard_atck_names[i].name, &id);
        smap_set(defs, constants_standard_atck_names[i].name, smap_val_i(id));
    }
    snprintf(name, sizeof name, "include/pl%02llx_def.h", (long long)char_id);
    path = cd_tmp(cd_join(root, name));
    if (!util_file_exists(path)) {
        cd_release(mk);
        return;
    }
    text = cd_tmp(cd_read_source_or_die(path));
    lines = util_py_splitlines(text, false);
    re = pyre_cached("^\\s*#\\s*define\\s+(\\w+)\\s+(0x[0-9a-fA-F]+|\\d+)\\s*(?:/\\*(.*?)\\*/)?", 0);
    for (size_t i = 0; i < lines.n; i++) {
        PyReMatch *m = pyre_match(re, lines.v[i], 0, PYRE_END);
        char *sym, *val_s, *cmt, *entry;
        int64_t val;
        if (!m) continue;
        sym = cd_grp(m, 1);
        val_s = cd_grp(m, 2);
        cmt = cd_grp(m, 3);
        cmt = cmt ? cd_strip(cmt) : cd_strip("");
        val = int0(val_s);
        smap_set(defs, sym, smap_val_i(val));
        if (strstr(sym, "_sp_")) {
            entry = *cmt ? cd_fmt("%s (%s)", sym, cmt) : sym;
            c_data_intstr_set(sp_names, val, entry);
        } else if (strstr(sym, "_at_")) {
            entry = *cmt ? cd_fmt("%s: %s", sym, cmt) : sym;
            c_data_intstr_set(atck_names, val, entry);
        }
        pyre_match_free(m);
    }
    strlist_free(&lines);
    cd_release(mk);
}

/* ---- _parse_char_c ---- */

static void *map_replace(StrMap *m, const char *key, void *val)
{
    SmapVal old;
    void *prev = NULL;
    if (smap_get(m, key, &old)) prev = old.p;
    smap_set(m, key, smap_val_p(val));
    return prev;
}

static void free_sequence(CharSequence *s)
{
    for (size_t i = 0; i < s->items.n; i++) free(s->items.v[i].target);
    VEC_FREE(&s->items);
    free(s->name);
    free(s->comment);
    free(s);
}

static CGFrame make_frame(const StrList *args, bool ef)
{
    CGFrame f;
    size_t need = ef ? 5 : 15;
    int64_t a[15];
    if (args->n < need) util_die("IndexError: %s has %zu arguments, needs %zu", ef ? "EF_FRAME" : "CG_FRAME", args->n, need);
    for (size_t i = 0; i < need; i++) a[i] = c_data_eval_c_int(args->v[i], NULL);
    memset(&f, 0, sizeof f);
    f.prm = a[0];
    f.ftype = a[1];
    f.ctr = a[2];
    f.end = a[3];
    f.spr = a[4];
    if (!ef) {
        f.prio = a[5];
        f.shadow = a[6];
        f.atck = a[7];
        f.flag1 = a[8];
        f.se = a[9];
        f.zoom = a[10];
        f.unk = a[11];
        f.flag2 = a[12];
        f.rival = a[13];
        f.box = a[14];
    }
    f.is_ef = ef;
    return f;
}

bool c_data_parse_char_c(const char *path, int64_t char_id, CharSourceData *d, char **err)
{
    size_t mk = cd_mark();
    char *raw = cd_tmp(cd_read_source(path, err));
    PyReMatch *m_hdr, *m_spr, *m_ctbl;
    PyRe *decl_re, *frame_re, *cmt_re;
    PyReIter *it;
    PyReMatch *m;
    const char *tail;
    int g_comments, g_ptr, g_name, g_body;
    if (!raw) {
        cd_release(mk);
        return false;
    }
    m_hdr = pyre_match(pyre_cached("^\\s*/\\*(.*?)\\*/", PYRE_S), raw, 0, PYRE_END);
    if (m_hdr) {
        d->header_comment = pyre_m_group(m_hdr, 1);
        pyre_match_free(m_hdr);
    } else d->header_comment = util_xstrdup("");

    /* spr_prm_XX */
    m_spr = pyre_search(pyre_cached("const\\s+SPR_PRM\\s+spr_prm_[0-9a-f]+\\s*\\[\\s*\\d*\\s*\\]\\s*=\\s*\\{(.*?)\\};", PYRE_S), raw, 0, PYRE_END);
    if (!m_spr) {
        set_err(err, "Could not find spr_prm_%02llx in %s", (long long)char_id, path);
        cd_release(mk);
        return false;
    }
    {
        char *body = cd_grp(m_spr, 1);
        pyre_match_free(m_spr);
        it = pyre_finditer(pyre_cached("\\{([^}]*)\\}", 0), body, 0, PYRE_END);
        while ((m = pyre_iter_next(it)) != NULL) {
            IntVec vals = {0};
            cd_parse_int_list(cd_grp(m, 1), &vals);
            if (vals.n == 8) {
                SprPrm row;
                for (int i = 0; i < 8; i++) row.row[i] = vals.v[i] & 0xFFFF;
                VEC_PUSH(&d->spr_prm, row);
            }
            VEC_FREE(&vals);
            pyre_match_free(m);
        }
        pyre_iter_free(it);
    }

    /* char_tbl_XX */
    m_ctbl = pyre_search(pyre_cached("const\\s+Sint32\\s+\\*const\\s+\\*const\\s+char_tbl_[0-9a-f]+\\s*\\[\\s*\\]\\s*=\\s*\\{(.*?)\\};", PYRE_S), raw, 0,
                         PYRE_END);
    if (!m_ctbl) {
        set_err(err, "Could not find char_tbl_%02llx in %s", (long long)char_id, path);
        cd_release(mk);
        return false;
    }
    {
        char *body = cd_tmp(c_data_strip_c_comments(cd_grp(m_ctbl, 1)));
        cd_split_commas_nonempty(body, &d->char_tbl);
    }
    tail = raw + pyre_m_end(m_ctbl, 0);
    pyre_match_free(m_ctbl);

    decl_re = pyre_cached("(?P<comments>(?:\\s*/\\*.*?\\*/\\s*)*)"
                          "const\\s+Sint32\\s+(?P<ptr>\\*const\\s+)?(?P<name>\\w+)\\s*\\[\\s*\\]\\s*=\\s*\\{(?P<body>.*?)\\};",
                          PYRE_S);
    frame_re = pyre_cached("(CG_FRAME|EF_FRAME|CG_NEXT)\\s*\\(([^)]*)\\)|(0x[0-9a-fA-F]+|-?\\d+)", 0);
    cmt_re = pyre_cached("/\\*(.*?)\\*/", PYRE_S);
    g_comments = pyre_group_index(decl_re, "comments");
    g_ptr = pyre_group_index(decl_re, "ptr");
    g_name = pyre_group_index(decl_re, "name");
    g_body = pyre_group_index(decl_re, "body");

    it = pyre_finditer(decl_re, tail, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        size_t mk2 = cd_mark();
        char *name = cd_grp(m, g_name);
        bool is_ptr = pyre_m_start(m, g_ptr) >= 0;
        char *body = cd_grp(m, g_body);
        char *comments_raw = cd_grp(m, g_comments);
        char *clean_body = cd_tmp(c_data_strip_c_comments(body));
        DeclEntry de;
        if (!comments_raw) comments_raw = cd_strip("");
        if (is_ptr) {
            StrList *ptrs = util_xcalloc(1, sizeof *ptrs);
            StrList *old;
            cd_split_commas_nonempty(clean_body, ptrs);
            old = map_replace(&d->group_tables, name, ptrs);
            if (old) {
                strlist_free(old);
                free(old);
            }
            de.is_tbl = true;
            de.name = util_xstrdup(name);
            VEC_PUSH(&d->decl_order, de);
        } else {
            StrList meaningful = {0};
            char *joined, *seq_cmt;
            CharSequence *seq = util_xcalloc(1, sizeof *seq);
            CharSequence *old;
            PyReIter *ci = pyre_finditer(cmt_re, comments_raw, 0, PYRE_END);
            PyReIter *fi;
            PyReMatch *cm, *fm;
            while ((cm = pyre_iter_next(ci)) != NULL) {
                char *c = cd_grp(cm, 1);
                if (!strstr(c, "Shadow") && !strstr(c, "prm  type")) strlist_push(&meaningful, cd_strip(c));
                pyre_match_free(cm);
            }
            pyre_iter_free(ci);
            joined = cd_tmp(strlist_join(&meaningful, "\n"));
            seq_cmt = cd_strip(joined);
            strlist_free(&meaningful);

            seq->name = util_xstrdup(name);
            seq->comment = util_xstrdup(seq_cmt);
            fi = pyre_finditer(frame_re, clean_body, 0, PYRE_END);
            while ((fm = pyre_iter_next(fi)) != NULL) {
                char *kind = cd_grp(fm, 1);
                char *args_s = cd_grp(fm, 2);
                char *raw_tok = cd_grp(fm, 3);
                SeqItem item;
                memset(&item, 0, sizeof item);
                if (kind && !strcmp(kind, "CG_FRAME")) {
                    StrList args = util_py_split(args_s, ",");
                    item.kind = SEQ_ITEM_FRAME;
                    item.frame = make_frame(&args, false);
                    strlist_free(&args);
                    VEC_PUSH(&seq->items, item);
                } else if (kind && !strcmp(kind, "EF_FRAME")) {
                    StrList args = util_py_split(args_s, ",");
                    item.kind = SEQ_ITEM_FRAME;
                    item.frame = make_frame(&args, true);
                    strlist_free(&args);
                    VEC_PUSH(&seq->items, item);
                } else if (kind && !strcmp(kind, "CG_NEXT")) {
                    item.kind = SEQ_ITEM_NEXT;
                    item.target = util_py_strip(args_s);
                    VEC_PUSH(&seq->items, item);
                } else if (raw_tok) {
                    item.kind = SEQ_ITEM_RAW;
                    item.value = int0(raw_tok) & 0xFFFFFFFF;
                    VEC_PUSH(&seq->items, item);
                }
                pyre_match_free(fm);
            }
            pyre_iter_free(fi);
            old = map_replace(&d->sequences, name, seq);
            if (old) free_sequence(old);
            de.is_tbl = false;
            de.name = util_xstrdup(name);
            VEC_PUSH(&d->decl_order, de);
        }
        pyre_match_free(m);
        cd_release(mk2);
    }
    pyre_iter_free(it);
    cd_release(mk);
    return true;
}

/* ---- _parse_frame_box_c, _parse_hit_c, _parse_hit_dt_c ---- */

bool c_data_parse_frame_box_c(const char *path, FrameBoxVec *out, char **err)
{
    size_t mk = cd_mark();
    char *raw = cd_tmp(cd_read_source(path, err));
    char *text;
    PyReMatch *m;
    PyReIter *it;
    char *body;
    if (!raw) {
        cd_release(mk);
        return false;
    }
    text = cd_tmp(c_data_strip_c_comments(raw));
    m = pyre_search(pyre_cached("const\\s+FRAME_BOX\\s+\\w+\\s*\\[\\s*\\]\\s*=\\s*\\{(.*?)\\};", PYRE_S), text, 0, PYRE_END);
    if (!m) {
        set_err(err, "Could not find FRAME_BOX array in %s", path);
        cd_release(mk);
        return false;
    }
    body = cd_grp(m, 1);
    pyre_match_free(m);
    it = pyre_finditer(pyre_cached("\\{([^}]*)\\}", 0), body, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        IntVec vals = {0};
        FrameBox fb;
        cd_eval_int_list(cd_grp(m, 1), &vals);
        while (vals.n < 8) VEC_PUSH(&vals, 0);
        fb.atck_box = vals.v[0];
        fb.atck_box2 = vals.v[1];
        fb.body_box0 = vals.v[2];
        fb.body_box1 = vals.v[3];
        fb.body_box2 = vals.v[4];
        fb.body_box3 = vals.v[5];
        fb.catch_box = vals.v[6];
        fb.catch_box2 = vals.v[7];
        VEC_PUSH(out, fb);
        VEC_FREE(&vals);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    cd_release(mk);
    return true;
}

bool c_data_parse_hit_c(const char *path, HitBoxVec *out, char **err)
{
    size_t mk = cd_mark();
    char *raw = cd_tmp(cd_read_source(path, err));
    char *text;
    PyReMatch *m;
    PyReIter *it;
    char *body;
    if (!raw) {
        cd_release(mk);
        return false;
    }
    text = cd_tmp(c_data_strip_c_comments(raw));
    m = pyre_search(pyre_cached("const\\s+HIT_BOX\\s+\\w+\\s*\\[\\s*\\]\\s*=\\s*\\{(.*?)\\};", PYRE_S), text, 0, PYRE_END);
    if (!m) {
        set_err(err, "Could not find HIT_BOX array in %s", path);
        cd_release(mk);
        return false;
    }
    body = cd_grp(m, 1);
    pyre_match_free(m);
    it = pyre_finditer(pyre_cached("\\{([^}]*)\\}", 0), body, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        IntVec vals = {0};
        HitBox hb;
        cd_parse_int_list(cd_grp(m, 1), &vals);
        while (vals.n < 4) VEC_PUSH(&vals, 0);
        hb.x = vals.v[0];
        hb.w = vals.v[1];
        hb.y = vals.v[2];
        hb.h = vals.v[3];
        VEC_PUSH(out, hb);
        VEC_FREE(&vals);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    cd_release(mk);
    return true;
}

bool c_data_parse_hit_dt_c(const char *path, HitDataVec *out, char **err)
{
    size_t mk = cd_mark();
    char *raw = cd_tmp(cd_read_source(path, err));
    PyReMatch *m;
    char *body;
    size_t pos = 0, n;
    if (!raw) {
        cd_release(mk);
        return false;
    }
    m = pyre_search(pyre_cached("const\\s+HIT_DATA\\s+\\w+\\s*\\[\\s*\\]\\s*=\\s*\\{(.*?)\\};", PYRE_S), raw, 0, PYRE_END);
    if (!m) {
        set_err(err, "Could not find HIT_DATA array in %s", path);
        cd_release(mk);
        return false;
    }
    body = cd_grp(m, 1);
    pyre_match_free(m);
    n = strlen(body);
    while (pos < n) {
        if (body[pos] == '{') {
            int depth = 1;
            size_t start = pos + 1, eol;
            char *inner, *rest_line, *cmt, *flat, *stripped, *f1;
            PyReMatch *cm;
            IntVec vals = {0};
            HitData hd;
            pos++;
            while (pos < n && depth > 0) {
                if (body[pos] == '{') depth++;
                else if (body[pos] == '}') depth--;
                pos++;
            }
            inner = cd_tmp(util_xstrndup(body + start, pos - 1 - start));
            {
                const char *nl = strchr(body + pos, '\n');
                eol = nl ? (size_t)(nl - body) : n;
            }
            rest_line = cd_tmp(util_xstrndup(body + pos, eol - pos));
            cm = pyre_search(pyre_cached("/\\*(.*?)\\*/", 0), rest_line, 0, PYRE_END);
            if (cm) {
                cmt = cd_strip(cd_grp(cm, 1));
                pyre_match_free(cm);
            } else cmt = cd_strip("");

            stripped = cd_tmp(c_data_strip_c_comments(inner));
            f1 = cd_tmp(util_replace(stripped, "{", ""));
            flat = cd_tmp(util_replace(f1, "}", ""));
            cd_eval_int_list(flat, &vals);
            memset(&hd, 0, sizeof hd);
            if (vals.n <= 1 && (vals.n == 0 || vals.v[0] == 0)) {
                hd.comment = util_xstrdup(cmt);
            } else {
                while (vals.n < C_DATA_HIT_DATA_FIELDS) VEC_PUSH(&vals, 0);
                for (int i = 0; i < C_DATA_HIT_DATA_FIELDS; i++) hd.v[i] = i == 8 ? c_data_to_s8(vals.v[i]) : (vals.v[i] & 0xFF);
                hd.comment = util_xstrdup(cmt);
            }
            VEC_PUSH(out, hd);
            VEC_FREE(&vals);
        } else pos++;
    }
    cd_release(mk);
    return true;
}

/* ---- _scan_s_pl_and_shl ---- */

static PairIntList *pil_setdefault(PairIntMap *m, int64_t a, int64_t b)
{
    PairIntList e;
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].a == a && m->v[i].b == b) return &m->v[i];
    memset(&e, 0, sizeof e);
    e.a = a;
    e.b = b;
    VEC_PUSH(m, e);
    return &m->v[m->n - 1];
}

static PairStrList *psl_setdefault(PairStrMap *m, int64_t a, int64_t b)
{
    PairStrList e;
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].a == a && m->v[i].b == b) return &m->v[i];
    memset(&e, 0, sizeof e);
    e.a = a;
    e.b = b;
    VEC_PUSH(m, e);
    return &m->v[m->n - 1];
}

static void push_unique(IntVec *l, int64_t v)
{
    if (!in_intvec(l, v)) VEC_PUSH(l, v);
}

static bool defs_get(const StrMap *defs, const char *key, int64_t *v)
{
    SmapVal sv;
    if (!smap_get(defs, key, &sv)) return false;
    *v = sv.i;
    return true;
}

/* Scan s_plXX.c: the whiff gauge calls and what each pl_char_set is followed by. */
static void scan_s_pl(const char *s_pl_path, const StrMap *defs, WhiffVec *whiffs, PairIntMap *anim_to_atck, PairStrMap *anim_to_hints)
{
    size_t mk = cd_mark();
    char *text = cd_tmp(cd_read_source_or_die(s_pl_path));
    StrList lines = util_py_splitlines(text, false);
    char *cur_func = util_xstrdup("<top>");
    IntVec last_atcks = {0}, func_whiffs = {0};
    bool has_last_char = false;
    int64_t last_grp = 0, last_no = 0, brace_depth = 0;
    PyRe *func_re = pyre_cached("^(?:static\\s+)?(?:void|int|Uint\\d+|Sint\\d+|PLAYER_WORK\\s*\\*)\\s*\\*?\\s*(\\w+)\\s*\\(", 0);
    PyRe *atck_re = pyre_cached("atck_no\\s*=\\s*([^;]+);", 0);
    PyRe *off_re = pyre_cached("(?:atck_level|nml_no|sub_type)\\s*\\+\\s*(0x[0-9a-fA-F]+|\\d+)", 0);
    PyRe *cset_re = pyre_cached("pl_char_set\\s*\\(\\s*\\w+\\s*,\\s*([^,]+),\\s*([^)]+)\\)", 0);
    PyRe *lvl_re = pyre_cached("(?:atck_level|nml_no)\\s*\\+\\s*(0x[0-9a-fA-F]+|\\d+)", 0);
    PyRe *plus_re = pyre_cached("\\+\\s*(0x[0-9a-fA-F]+|\\d+)", 0);
    PyRe *gauge_re = pyre_cached("pl_gauge_add\\s*\\(\\s*\\w+\\s*,\\s*(-?\\d+)\\s*\\)", 0);
    for (size_t li = 0; li < lines.n; li++) {
        size_t mk2 = cd_mark();
        const char *line = lines.v[li];
        char *stripped = cd_strip(line);
        PyReMatch *m;
        if (brace_depth == 0) {
            PyReMatch *fm = pyre_match(func_re, stripped, 0, PYRE_END);
            if (fm && !util_endswith(stripped, ";")) {
                free(cur_func);
                cur_func = pyre_m_group(fm, 1);
                last_atcks.n = 0;
                has_last_char = false;
                func_whiffs.n = 0;
            }
            if (fm) pyre_match_free(fm);
        }
        brace_depth += (int64_t)util_count(line, "{") - (int64_t)util_count(line, "}");

        /* atck_no assignments */
        m = pyre_search(atck_re, line, 0, PYRE_END);
        if (m) {
            char *rhs = cd_strip(cd_grp(m, 1));
            int64_t dv;
            pyre_match_free(m);
            if (defs_get(defs, rhs, &dv)) VEC_PUSH(&last_atcks, dv & 0x7F);
            else if (match_hex_or_dec(rhs)) VEC_PUSH(&last_atcks, int0(rhs) & 0x7F);
            else {
                PyReMatch *om = pyre_search(off_re, rhs, 0, PYRE_END);
                if (om) {
                    int64_t base = int0(cd_grp(om, 1));
                    pyre_match_free(om);
                    for (int lv = 0; lv < 3; lv++) VEC_PUSH(&last_atcks, (base + lv) & 0x7F);
                }
            }
        }

        /* pl_char_set(pl_w, Group, no) */
        m = pyre_search(cset_re, line, 0, PYRE_END);
        if (m) {
            char *grp_tok = cd_strip(cd_grp(m, 1));
            char *no_tok = cd_strip(cd_grp(m, 2));
            int gid = 0;
            bool has_grp = false;
            int64_t grp = 0, nos[3];
            size_t n_nos = 0;
            pyre_match_free(m);
            if (constants_anim_group_sym_to_id(grp_tok, &gid)) {
                has_grp = true;
                grp = gid;
            }
            if (!has_grp && match_hex_or_dec(grp_tok)) {
                has_grp = true;
                grp = int0(grp_tok);
            }
            if (has_grp) {
                PyReMatch *lm;
                if (match_hex_or_dec(no_tok)) nos[n_nos++] = int0(no_tok);
                else if ((lm = pyre_search(lvl_re, no_tok, 0, PYRE_END)) != NULL) {
                    PyReMatch *om = pyre_search(plus_re, no_tok, 0, PYRE_END);
                    int64_t b = 0;
                    pyre_match_free(lm);
                    if (om) {
                        b = int0(cd_grp(om, 1));
                        pyre_match_free(om);
                    }
                    nos[n_nos++] = b;
                    nos[n_nos++] = b + 1;
                    nos[n_nos++] = b + 2;
                } else if (!strcmp(no_tok, "pl_w->atck_level") || !strcmp(no_tok, "atck_level")) {
                    nos[n_nos++] = 0;
                    nos[n_nos++] = 1;
                    nos[n_nos++] = 2;
                }
                for (size_t k = 0; k < n_nos; k++) {
                    int64_t n = nos[k];
                    PairStrList *hl;
                    has_last_char = true;
                    last_grp = grp;
                    last_no = n;
                    hl = psl_setdefault(anim_to_hints, grp, n);
                    strlist_push(&hl->list, cur_func);
                    for (size_t ai = 0; ai < last_atcks.n; ai++) {
                        PairIntList *al = pil_setdefault(anim_to_atck, grp, n);
                        push_unique(&al->list, last_atcks.v[ai]);
                    }
                    for (size_t wi = 0; wi < func_whiffs.n; wi++) {
                        WhiffGaugeEntry *w = &whiffs->v[func_whiffs.v[wi]];
                        if (!w->has_group) {
                            w->has_group = true;
                            w->group = grp;
                        }
                        push_unique(&w->anim_indices, n);
                    }
                }
            }
        }

        /* pl_gauge_add(pl_w, N) */
        m = pyre_search(gauge_re, line, 0, PYRE_END);
        if (m) {
            int64_t amt;
            WhiffGaugeEntry e;
            char *amt_s = cd_grp(m, 1);
            pyre_match_free(m);
            if (!util_py_int(amt_s, 10, &amt)) util_die("ValueError: invalid literal for int(): '%s'", amt_s);
            memset(&e, 0, sizeof e);
            e.func_name = util_xstrdup(cur_func);
            e.file_path = util_xstrdup(s_pl_path);
            e.line_no = (int64_t)li + 1;
            e.amount = amt;
            e.move_hint = util_xstrdup(cur_func);
            if (has_last_char) {
                e.has_group = true;
                e.group = last_grp;
                VEC_PUSH(&e.anim_indices, last_no);
            }
            VEC_PUSH(&func_whiffs, (int64_t)whiffs->n);
            VEC_PUSH(whiffs, e);
        }

        if (brace_depth <= 0) {
            brace_depth = 0;
            free(cur_func);
            cur_func = util_xstrdup("<top>");
        }
        cd_release(mk2);
    }
    free(cur_func);
    VEC_FREE(&last_atcks);
    VEC_FREE(&func_whiffs);
    strlist_free(&lines);
    cd_release(mk);
}

/* A file name without its last suffix, as Path.stem. */
static char *file_stem(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot && dot != name && dot[1]) return util_xstrndup(name, (size_t)(dot - name));
    return util_xstrdup(name);
}

static void scan_shl_pls(const char *root, int64_t char_id, const StrMap *defs, PairIntMap *anim_to_atck, PairStrMap *anim_to_hints)
{
    size_t mk = cd_mark();
    char *src_dir = cd_tmp(cd_join(root, "src"));
    char pat[64];
    PyRe *tbl_re = pyre_cached("\\{\\s*(-?\\d+)\\s*,\\s*(-?\\d+)\\s*,\\s*(-?\\d+)\\s*,\\s*(-?\\d+)\\s*,\\s*(\\d+|0x[0-9a-f]+)\\s*,\\s*([^}]+)\\}", 0);
    PyRe *efc_re = pyre_cached("(?:ef_char_set|pl_char_set)\\s*\\(\\s*\\w+\\s*,\\s*([^,]+),\\s*(\\d+|0x[0-9a-f]+)", 0);
    PyRe *atk_re = pyre_cached("atck_no\\s*=\\s*([A-Za-z0-9_]+)\\s*;", 0);
    for (int which = 0; which < 2; which++) {
        StrList files;
        snprintf(pat, sizeof pat, "%s%02llx_*.c", which == 0 ? "shl" : "pls", (long long)char_id);
        files = util_list_dir(src_dir, pat);
        for (size_t fi = 0; fi < files.n; fi++) {
            size_t mk2 = cd_mark();
            char *sp = cd_tmp(cd_join(src_dir, files.v[fi]));
            char *stem = cd_tmp(file_stem(files.v[fi]));
            char *raw = cd_tmp(cd_read_source_or_die(sp));
            char *stext = cd_tmp(c_data_strip_c_comments(raw));
            PyReIter *it;
            PyReMatch *rm;
            IntVec found_atcks = {0};
            PyReFindall ef_chars, at_assigns;
            it = pyre_finditer(tbl_re, stext, 0, PYRE_END);
            while ((rm = pyre_iter_next(it)) != NULL) {
                int64_t cno = int0(cd_grp(rm, 5)), ano = 0;
                char *at_tok = cd_strip(cd_grp(rm, 6));
                bool have = defs_get(defs, at_tok, &ano);
                pyre_match_free(rm);
                if (!have && match_hex_or_dec(at_tok)) {
                    have = true;
                    ano = int0(at_tok);
                }
                if (have) {
                    PairIntList *al = pil_setdefault(anim_to_atck, 23, cno);
                    PairStrList *hl;
                    push_unique(&al->list, ano & 0x7F);
                    hl = psl_setdefault(anim_to_hints, 23, cno);
                    strlist_push(&hl->list, stem);
                }
            }
            pyre_iter_free(it);
            ef_chars = pyre_findall(efc_re, stext, 0, PYRE_END);
            at_assigns = pyre_findall(atk_re, stext, 0, PYRE_END);
            for (size_t k = 0; k < at_assigns.n; k++) {
                const char *tok = at_assigns.v[k];
                int64_t dv;
                if (defs_get(defs, tok, &dv)) VEC_PUSH(&found_atcks, dv & 0x7F);
                else if (match_hex_or_dec(tok)) VEC_PUSH(&found_atcks, int0(tok) & 0x7F);
            }
            for (size_t k = 0; k < ef_chars.n; k++) {
                char *grp_s = cd_strip(ef_chars.v[k * 2]);
                const char *no_s = ef_chars.v[k * 2 + 1];
                int gid = 0;
                bool has_grp = false;
                int64_t grp = 0;
                if (constants_anim_group_sym_to_id(grp_s, &gid)) {
                    has_grp = true;
                    grp = gid;
                }
                if (!has_grp && match_dec_or_hex(grp_s)) {
                    has_grp = true;
                    grp = int0(grp_s);
                }
                if (has_grp) {
                    int64_t no = int0(no_s);
                    PairStrList *hl = psl_setdefault(anim_to_hints, grp, no);
                    strlist_push(&hl->list, stem);
                    for (size_t a = 0; a < found_atcks.n; a++) {
                        PairIntList *al = pil_setdefault(anim_to_atck, grp, no);
                        push_unique(&al->list, found_atcks.v[a]);
                    }
                }
            }
            pyre_findall_free(&ef_chars);
            pyre_findall_free(&at_assigns);
            VEC_FREE(&found_atcks);
            cd_release(mk2);
        }
        strlist_free(&files);
    }
    cd_release(mk);
}

void c_data_scan_s_pl_and_shl(const char *root, int64_t char_id, const StrMap *defs, WhiffVec *whiffs, PairIntMap *anim_to_atck,
                              PairStrMap *anim_to_hints)
{
    size_t mk = cd_mark();
    char name[64];
    char *s_pl_path;
    memset(whiffs, 0, sizeof *whiffs);
    memset(anim_to_atck, 0, sizeof *anim_to_atck);
    memset(anim_to_hints, 0, sizeof *anim_to_hints);
    snprintf(name, sizeof name, "src/s_pl%02llx.c", (long long)char_id);
    s_pl_path = cd_tmp(cd_join(root, name));
    if (util_file_exists(s_pl_path)) scan_s_pl(s_pl_path, defs, whiffs, anim_to_atck, anim_to_hints);
    scan_shl_pls(root, char_id, defs, anim_to_atck, anim_to_hints);
    cd_release(mk);
}

/* ---- load_character ---- */

static const PairIntList *pil_get(const PairIntMap *m, int64_t a, int64_t b)
{
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].a == a && m->v[i].b == b) return &m->v[i];
    return NULL;
}

static const PairStrList *psl_get(const PairStrMap *m, int64_t a, int64_t b)
{
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].a == a && m->v[i].b == b) return &m->v[i];
    return NULL;
}

/* The text inside the leading comment of the source file at path (what c_data_parse_char_c keeps as header_comment),
 * malloc'ed; "" when the file has none or cannot be read (its parser has already said so). */
static char *file_header(const char *path)
{
    size_t mk = cd_mark();
    char *err = NULL;
    char *raw = cd_tmp(cd_read_source(path, &err));
    PyReMatch *m;
    char *out;
    free(err);
    if (!raw) {
        cd_release(mk);
        return util_xstrdup("");
    }
    m = pyre_match(pyre_cached("^\\s*/\\*(.*?)\\*/", PYRE_S), raw, 0, PYRE_END);
    out = m ? pyre_m_group(m, 1) : util_xstrdup("");
    if (m) pyre_match_free(m);
    cd_release(mk);
    return out;
}

bool c_data_load_character(const char *root, int64_t char_id, CharSourceData *out, char **err)
{
    size_t mk = cd_mark();
    char name[64];
    CharSourceData d;
    StrMap defs;
    PairStrMap anim_hints;
    char *path;
    memset(&d, 0, sizeof d);
    smap_init(&d.group_tables);
    smap_init(&d.sequences);
    d.char_id = char_id;
    c_data_parse_pl_def_h(root, char_id, &d.atck_names, &d.sp_names, &defs);

    snprintf(name, sizeof name, "data/char_%02llx.c", (long long)char_id);
    path = cd_tmp(cd_join(root, name));
    if (!c_data_parse_char_c(path, char_id, &d, err)) {
        cd_release(mk);
        return false;
    }
    snprintf(name, sizeof name, "data/frame_box%02llx.c", (long long)char_id);
    path = cd_tmp(cd_join(root, name));
    if (!c_data_parse_frame_box_c(path, &d.frame_boxes, err)) {
        cd_release(mk);
        return false;
    }
    d.frame_box_header = file_header(path);
    snprintf(name, sizeof name, "data/hit_%02llx.c", (long long)char_id);
    path = cd_tmp(cd_join(root, name));
    if (!c_data_parse_hit_c(path, &d.hit_boxes, err)) {
        cd_release(mk);
        return false;
    }
    d.hit_header = file_header(path);
    snprintf(name, sizeof name, "data/hit_dt%02llx.c", (long long)char_id);
    path = cd_tmp(cd_join(root, name));
    if (!c_data_parse_hit_dt_c(path, &d.hit_data, err)) {
        cd_release(mk);
        return false;
    }
    d.hit_dt_header = file_header(path);
    d.orig_hit_dt_count = (int64_t)d.hit_data.n;
    while (d.hit_data.n < 128) {
        HitData z;
        memset(&z, 0, sizeof z);
        z.comment = util_xstrdup("");
        VEC_PUSH(&d.hit_data, z);
    }
    c_data_scan_s_pl_and_shl(root, char_id, &defs, &d.whiff_gauges, &d.projectile_atck_map, &anim_hints);

    /* enrich empty HitData comments with the plXX_def.h names */
    for (size_t idx = 0; idx < d.hit_data.n; idx++) {
        HitData *hd = &d.hit_data.v[idx];
        const char *nm;
        if (*hd->comment) continue;
        nm = c_data_intstr_get(&d.atck_names, (int64_t)idx);
        if (nm) {
            free(hd->comment);
            hd->comment = util_xstrdup(nm);
        }
    }

    /* an ActionEntry for every (group, anim_idx) slot of char_tbl_XX */
    for (size_t grp_idx = 0; grp_idx < d.char_tbl.n; grp_idx++) {
        const char *tbl_sym = d.char_tbl.v[grp_idx];
        SmapVal sv;
        const StrList *ptrs;
        const ConstIdNameDesc *gm;
        const char *grp_sym;
        if (!strcmp(tbl_sym, "0") || !smap_get(&d.group_tables, tbl_sym, &sv)) continue;
        ptrs = sv.p;
        gm = constants_anim_group_by_id((int64_t)grp_idx);
        grp_sym = gm ? gm->name : cd_fmt("Grp_%zu", grp_idx);
        for (size_t anim_idx = 0; anim_idx < ptrs->n; anim_idx++) {
            size_t mk2 = cd_mark();
            const char *seq_sym = ptrs->v[anim_idx];
            const CharSequence *seq;
            const ConstNormalAnim *na;
            const char *nm = "";
            IntVec cands = {0};
            const PairIntList *pl;
            const PairStrList *ph;
            StrList hints = {0};
            char *cmt_line;
            const char *hint_short = "";
            ActionEntry act;
            StrBuf label;
            CGFrame **frames;
            size_t nframes;
            if (!strcmp(seq_sym, "0") || !smap_get(&d.sequences, seq_sym, &sv)) continue;
            seq = sv.p;
            na = constants_normal_anim_to_atck((int64_t)grp_idx, (int64_t)anim_idx);
            if (na) {
                push_unique(&cands, na->atck_no);
                nm = na->name;
            }
            pl = pil_get(&d.projectile_atck_map, (int64_t)grp_idx, (int64_t)anim_idx);
            if (pl)
                for (size_t i = 0; i < pl->list.n; i++) push_unique(&cands, pl->list.v[i]);
            frames = c_data_seq_frames(seq, &nframes);
            for (size_t i = 0; i < nframes; i++) {
                const CGFrame *fr = frames[i];
                if ((fr->atck & 0xC0) && fr->flag1 > 0) {
                    int64_t a_id = fr->flag1 & 0x7F;
                    if (a_id < (int64_t)d.hit_data.n && !c_data_hit_data_is_empty(&d.hit_data.v[a_id])) push_unique(&cands, a_id);
                }
            }
            free(frames);
            ph = psl_get(&anim_hints, (int64_t)grp_idx, (int64_t)anim_idx);
            if (ph)
                for (size_t i = 0; i < ph->list.n; i++) strlist_push(&hints, ph->list.v[i]);

            cmt_line = cd_strip("");
            {
                StrList cl = util_py_splitlines(seq->comment, false);
                char *pat = cd_fmt("\\b%s\\s+%zu\\b", cd_tmp(pyre_escape(grp_sym)), anim_idx);
                PyRe *re = pyre_cached(pat, 0);
                for (size_t i = 0; i < cl.n; i++) {
                    PyReMatch *m = pyre_search(re, cl.v[i], 0, PYRE_END);
                    if (m) {
                        pyre_match_free(m);
                        cmt_line = cd_strip(cl.v[i]);
                        break;
                    }
                }
                if (!*cmt_line && *seq->comment) {
                    if (cl.n == 0) util_die("IndexError: splitlines of a non-empty comment is empty");
                    cmt_line = cd_strip(cl.v[0]);
                }
                strlist_free(&cl);
            }
            if (*cmt_line) strlist_push(&hints, cmt_line);

            if (*nm) hint_short = nm;
            else if (*cmt_line) {
                PyReMatch *pm = pyre_search(pyre_cached("\\(([^)]+)\\)", 0), cmt_line, 0, PYRE_END);
                if (pm) {
                    hint_short = cd_grp(pm, 1);
                    pyre_match_free(pm);
                } else if (strchr(cmt_line, ':')) {
                    hint_short = cd_strip(strchr(cmt_line, ':') + 1);
                }
            } else if (hints.n) hint_short = hints.v[0];
            if (!*hint_short && cands.n) {
                const char *an = c_data_intstr_get(&d.atck_names, cands.v[0]);
                if (an) hint_short = an;
            }

            sb_init(&label);
            sb_printf(&label, "[%02zu:%02zu] %s #%zu \xe2\x80\x94 %s", grp_idx, anim_idx, grp_sym, anim_idx, seq_sym);
            if (*hint_short) {
                size_t hl = strlen(hint_short);
                sb_puts(&label, "  (");
                sb_putn(&label, hint_short, hl < 48 ? hl : 48);
                sb_putc(&label, ')');
            }

            memset(&act, 0, sizeof act);
            act.group = (int64_t)grp_idx;
            act.anim_idx = (int64_t)anim_idx;
            act.seq_name = util_xstrdup(seq_sym);
            act.display_label = sb_take(&label);
            act.atck_candidates = cands;
            act.routine_hints = hints;
            for (size_t i = 0; i < d.whiff_gauges.n; i++) {
                WhiffGaugeEntry *w = &d.whiff_gauges.v[i];
                if (w->has_group && w->group == (int64_t)grp_idx && (w->anim_indices.n == 0 || in_intvec(&w->anim_indices, (int64_t)anim_idx))) {
                    VEC_PUSH(&act.whiff_entries, w);
                }
            }
            VEC_PUSH(&d.actions, act);
            cd_release(mk2);
        }
    }
    smap_free(&defs);
    c_data_pair_str_map_free(&anim_hints);
    *out = d;
    cd_release(mk);
    return true;
}
