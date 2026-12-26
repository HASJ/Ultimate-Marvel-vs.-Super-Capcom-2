/* move_catalog: the command readers of tools/move_editor/move_catalog.py (lines 360 to 655): `_BUTTON_NAMES`, `CommandInfo`,
 * `_key_token`, `_all_sw_button`, `_format_command`, `parse_command_infos`, `_parse_commands`, `_twin_commands`,
 * `_sp_type_compared`, `_parse_sp_table` and `_clean_table_comment`. See move_catalog.h. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "move_catalog.h"

/* ---- _BUTTON_NAMES ---- */

static const struct {
    const char *name, *label;
    uint32_t pks;
} BUTTON_NAMES[] = {
    {"KEY_PUNCH", "P", 1u},     {"KEY_KICK", "K", 2u},   {"KEY_ATCK", "P/K", 3u}, {"KEY_LP", "LP", 1u},       {"KEY_HP", "HP", 1u},
    {"KEY_LK", "LK", 2u},       {"KEY_HK", "HK", 2u},    {"KEY_LIGHT", "LP/LK", 3u}, {"KEY_START", "Start", 3u},
};

bool move_catalog_button_name(const char *name, const char **label, uint32_t *pks)
{
    for (size_t i = 0; i < sizeof BUTTON_NAMES / sizeof BUTTON_NAMES[0]; i++) {
        if (!strcmp(name, BUTTON_NAMES[i].name)) {
            if (label) *label = BUTTON_NAMES[i].label;
            if (pks) *pks = BUTTON_NAMES[i].pks;
            return true;
        }
    }
    return false;
}

/* The words of `parts` that are button names, in order and with repeats: `[p for p in parts if p in _BUTTON_NAMES]`. */
typedef VEC(const char *) NameVec;

static NameVec buttons_of(const StrList *parts)
{
    NameVec out = {0};
    for (size_t i = 0; i < parts->n; i++)
        if (move_catalog_button_name(parts->v[i], NULL, NULL)) VEC_PUSH(&out, parts->v[i]);
    return out;
}

static const char *label_of(const char *button)
{
    const char *l = NULL;
    move_catalog_button_name(button, &l, NULL);
    return l;
}

static uint32_t pks_of(const char *button)
{
    uint32_t p = 0;
    move_catalog_button_name(button, NULL, &p);
    return p;
}

static char *join_labels(const NameVec *btn)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < btn->n; i++) {
        if (i) sb_putc(&sb, '+');
        sb_puts(&sb, label_of(btn->v[i]));
    }
    return sb_take(&sb);
}

#define DIR_UP 1u
#define DIR_DOWN 2u
#define DIR_FWD 4u
#define DIR_BACK 8u

char *move_catalog_key_token(const StrList *parts)
{
    NameVec btn = buttons_of(parts);
    unsigned dirs = 0;
    if (btn.n) {
        char *r = btn.n == 1 ? util_xstrdup(label_of(btn.v[0])) : join_labels(&btn);
        VEC_FREE(&btn);
        return r;
    }
    VEC_FREE(&btn);
    for (size_t i = 0; i < parts->n; i++) {
        int d;
        if (!move_catalog_key_to_digit(parts->v[i], &d)) continue;
        dirs |= d == 8 ? DIR_UP : d == 2 ? DIR_DOWN : d == 6 ? DIR_FWD : DIR_BACK;
    }
    if (!dirs) return NULL;
    if (dirs == (DIR_DOWN | DIR_FWD)) return util_xstrdup("3");
    if (dirs == (DIR_DOWN | DIR_BACK)) return util_xstrdup("1");
    if (dirs == (DIR_UP | DIR_FWD)) return util_xstrdup("9");
    if (dirs == (DIR_UP | DIR_BACK)) return util_xstrdup("7");
    if (dirs == DIR_UP) return util_xstrdup("8");
    if (dirs == DIR_DOWN) return util_xstrdup("2");
    if (dirs == DIR_FWD) return util_xstrdup("6");
    if (dirs == DIR_BACK) return util_xstrdup("4");
    return NULL;
}

char *move_catalog_all_sw_button(const StrList *parts)
{
    NameVec btn;
    for (size_t i = 0; i < parts->n; i++) {
        if (!strcmp(parts->v[i], "KEY_PUNCH")) return util_xstrdup("PP");
        if (!strcmp(parts->v[i], "KEY_KICK")) return util_xstrdup("KK");
        if (!strcmp(parts->v[i], "KEY_ATCK")) return util_xstrdup("PP/KK");
    }
    btn = buttons_of(parts);
    if (btn.n > 1) {
        char *r = join_labels(&btn);
        VEC_FREE(&btn);
        return r;
    }
    VEC_FREE(&btn);
    return NULL;
}

char *move_catalog_format_command(const char *kind, int64_t window, const char *flags, const StrList *keys, size_t nkeys, uint32_t *pks_out)
{
    bool all_sw = strstr(flags, "COM_ALL_SW") != NULL;
    uint32_t pks = 3u;
    char *buttons = util_xstrdup("");
    StrBuf sb;
    StrList digits = {0};
    bool neutral_between = false; /* a neutral step (the key `0`) after the first direction: the second tap of a double tap */
    char *motion, *result;

    if (!strcmp(kind, "seq")) {
        StrList toks = {0};
        for (size_t k = 0; k < nkeys; k++) {
            char *t = move_catalog_key_token(&keys[k]);
            NameVec btn;
            if (!t) continue;
            strlist_push(&toks, t);
            free(t);
            btn = buttons_of(&keys[k]);
            if (btn.n) pks = pks_of(btn.v[0]);
            VEC_FREE(&btn);
        }
        result = strlist_join(&toks, ", ");
        strlist_free(&toks);
        free(buttons);
        *pks_out = pks;
        return result;
    }
    for (size_t k = 0; k < nkeys; k++) {
        NameVec btn = buttons_of(&keys[k]);
        if (btn.n) {
            char *sw = all_sw ? move_catalog_all_sw_button(&keys[k]) : NULL;
            bool atck = false;
            free(buttons);
            buttons = (sw && sw[0]) ? sw : util_xstrdup(label_of(btn.v[0]));
            if (sw && buttons != sw) free(sw);
            pks = 0;
            for (size_t i = 0; i < btn.n; i++) {
                pks |= pks_of(btn.v[i]);
                if (!strcmp(btn.v[i], "KEY_ATCK")) atck = true;
            }
            if (atck) pks = 3u;
            VEC_FREE(&btn);
            continue;
        }
        VEC_FREE(&btn);
        {
            char *t = move_catalog_key_token(&keys[k]);
            if (t) {
                strlist_push(&digits, t);
                free(t);
            } else if (digits.n == 1 && keys[k].n == 1 && !strcmp(keys[k].v[0], "0")) {
                neutral_between = true;
            }
        }
    }
    if (!strcmp(kind, "rot")) {
        char tmp[40];
        snprintf(tmp, sizeof tmp, "%lld", (long long)util_mul(window, 90));
        motion = util_xstrdup(tmp);
    } else if (!strcmp(kind, "tame") && digits.n) {
        sb_init(&sb);
        sb_putc(&sb, '[');
        sb_puts(&sb, digits.v[0]);
        sb_putc(&sb, ']');
        for (size_t i = 1; i < digits.n; i++) sb_puts(&sb, digits.v[i]);
        motion = sb_take(&sb);
    } else {
        bool two_taps = !strcmp(kind, "nml") && digits.n == 2;
        if (two_taps && !neutral_between)
            for (size_t i = 0; i < digits.n; i++)
                if (!strstr("46", digits.v[i])) two_taps = false; /* `d in "46"` is a substring test */
        motion = strlist_join(&digits, two_taps ? "," : "");
    }
    strlist_free(&digits);
    if (!strcmp(kind, "renda")) {
        char *t;
        sb_init(&sb);
        sb_printf(&sb, "%s mash", buttons);
        t = sb_take(&sb);
        result = util_py_strip(t);
        free(t);
    } else if (!strcmp(kind, "hold")) {
        if (buttons[0]) {
            sb_init(&sb);
            sb_printf(&sb, "[%s] release", buttons);
            result = sb_take(&sb);
        } else {
            result = util_xstrdup("");
        }
    } else {
        char *t;
        if (!strcmp(buttons, "P/K")) {
            free(buttons);
            buttons = util_xstrdup("any button");
        }
        if (motion[0] && buttons[0]) {
            sb_init(&sb);
            sb_printf(&sb, "%s+%s", motion, buttons);
            t = sb_take(&sb);
        } else {
            t = util_xstrdup(motion[0] ? motion : buttons);
        }
        result = util_py_strip(t);
        free(t);
    }
    free(motion);
    free(buttons);
    *pks_out = pks;
    return result;
}

/* ---- parse_command_infos ---- */

void move_catalog_command_infos_free(McCommandInfoVec *v)
{
    for (size_t i = 0; i < v->n; i++) {
        free(v->v[i].name);
        free(v->v[i].kind);
        free(v->v[i].sp_sym);
        free(v->v[i].notation);
        free(v->v[i].func);
    }
    VEC_FREE(v);
}

typedef struct {
    char *kind, *fname;
} CallRec;

#define COM_RE_TEXT "(?:static\\s+)?Uint16\\s+(com_\\w+)\\s*\\[\\s*\\]\\s*=\\s*\\{([^}]*)\\}"
/* com_nml_ck and the other checks of src/pl_com.c, and Shuma-Gorath's own tame_punch_ck (src/s_pl2d.c), a com_tame_ck
 * that leaves out the punch a Sniper is charged with. */
#define CHECK_CALL_RE_TEXT "\\b(?:com_)?(nml|tame|seq|rot|renda|hold)(?:_punch)?_ck\\s*\\(\\s*\\w+\\s*,\\s*(com_\\w+)"
#define SP_TYPE_SET_RE_TEXT "\\b(?:delay_sp_type|pl_sp_type)\\s*=\\s*(\\w+)"

static bool is_word_ch(unsigned char c)
{
    return isalnum(c) || c == '_';
}

/* The number of matches of `\bname\b` in text. */
static size_t count_word(const char *name, const char *text)
{
    size_t len = strlen(name), n = 0;
    if (!len) return 0;
    for (const char *p = text; (p = strstr(p, name)) != NULL;) {
        if ((p == text || !is_word_ch((unsigned char)p[-1])) && !is_word_ch((unsigned char)p[len])) {
            n++;
            p += len;
        } else {
            p++;
        }
    }
    return n;
}

McCommandInfoVec move_catalog_parse_command_infos(const char *stripped, const McDefs *defs, const StrMap *funcs)
{
    StrMap calls, sets;
    McCommandInfoVec out = {0};
    PyRe *check_re = pyre_cached(CHECK_CALL_RE_TEXT, 0);
    PyRe *set_re = pyre_cached(SP_TYPE_SET_RE_TEXT, 0);
    bool have_funcs = funcs && smap_len(funcs) > 0;
    PyReIter *it;
    PyReMatch *m;

    smap_init(&calls);
    smap_init(&sets);
    if (funcs) {
        size_t pos = 0;
        const char *fname;
        SmapVal fv;
        while (smap_next(funcs, &pos, &fname, &fv)) {
            const CFunc *fn = fv.p;
            char *text = csrc_func_text(fn);
            PyReIter *fi = pyre_finditer(check_re, text, 0, PYRE_END);
            PyReMatch *cm;
            while ((cm = pyre_iter_next(fi)) != NULL) {
                char *kind = pyre_m_group(cm, 1);
                char *name = pyre_m_group(cm, 2);
                if (!smap_get(&calls, name, NULL)) {
                    CallRec *rec = util_xmalloc(sizeof *rec);
                    rec->kind = kind;
                    rec->fname = util_xstrdup(fname);
                    smap_set(&calls, name, smap_val_p(rec));
                    kind = NULL;
                }
                if (!smap_get(&sets, name, NULL)) {
                    /* the type the function sets after a successful check (first assignment that follows the call) */
                    const char *tail = text + pyre_m_end(cm, 0);
                    PyReMatch *nxt = pyre_search(check_re, tail, 0, PYRE_END);
                    char *seg = nxt ? util_xstrndup(tail, (size_t)pyre_m_start(nxt, 0)) : util_xstrdup(tail);
                    PyReMatch *s = pyre_search(set_re, seg, 0, PYRE_END);
                    if (s) smap_set(&sets, name, smap_val_p(pyre_m_group(s, 1)));
                    if (s) pyre_match_free(s);
                    if (nxt) pyre_match_free(nxt);
                    free(seg);
                }
                free(kind);
                free(name);
                pyre_match_free(cm);
            }
            pyre_iter_free(fi);
            free(text);
        }
    }

    it = pyre_finditer(pyre_cached(COM_RE_TEXT, 0), stripped, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *name = pyre_m_group(m, 1);
        char *whole = pyre_m_group(m, 0);
        char *body = pyre_m_group(m, 2);
        StrList raw_items, items = {0};
        char *lw = util_py_lstrip(whole);
        bool skip = false;
        if (have_funcs && util_startswith(lw, "static") && count_word(name, stripped) == 1) skip = true; /* read by nothing */
        free(lw);
        free(whole);
        if (skip) goto next_match;
        raw_items = util_py_split(body, ",");
        for (size_t i = 0; i < raw_items.n; i++) {
            char *t = util_py_strip(raw_items.v[i]);
            if (t[0]) strlist_push(&items, t);
            free(t);
        }
        strlist_free(&raw_items);
        if (items.n < 5) {
            strlist_free(&items);
            goto next_match;
        }
        {
            const char *window_s = items.v[0], *flags = items.v[1];
            int64_t window = 0, sp_type = 0, tmp;
            bool has_sp = false;
            char *sym = util_xstrdup(items.v[2]);
            SmapVal sv;
            SmapVal calls_v, sets_v;
            const char *kind = "nml", *fname = "";
            StrList *keys;
            size_t nkeys = items.n - 4;
            McCommandInfo c;
            uint32_t pks;

            if (!util_py_int(window_s, 0, &window)) window = 0;
            if (smap_get(&calls, name, &calls_v)) {
                kind = ((CallRec *)calls_v.p)->kind;
                fname = ((CallRec *)calls_v.p)->fname;
            }
            if (smap_get(&defs->values, sym, &sv)) {
                has_sp = true;
                sp_type = sv.i;
            } else if (util_py_int(sym, 0, &tmp)) {
                has_sp = true;
                sp_type = tmp;
                sym[0] = '\0'; /* a number, not a symbol */
            }
            if (has_sp && sym[0] == '\0' && sp_type == 0) has_sp = false; /* slot 2 is 0: the calling function sets pl_sp_type */
            if (!has_sp && smap_get(&sets, name, &sets_v)) {
                const char *s = sets_v.p;
                has_sp = smap_get(&defs->values, s, &sv);
                sp_type = has_sp ? sv.i : 0;
                free(sym);
                sym = util_xstrdup(s);
            }
            keys = util_xcalloc(nkeys, sizeof *keys);
            for (size_t k = 0; k < nkeys; k++) {
                StrList parts = util_py_split(items.v[4 + k], "|");
                for (size_t i = 0; i < parts.n; i++) {
                    char *p = util_py_strip(parts.v[i]);
                    strlist_push(&keys[k], p);
                    free(p);
                }
                strlist_free(&parts);
            }
            memset(&c, 0, sizeof c);
            c.notation = move_catalog_format_command(kind, window, flags, keys, nkeys, &pks);
            for (size_t k = 0; k < nkeys; k++) strlist_free(&keys[k]);
            free(keys);
            c.name = util_xstrdup(name);
            c.kind = util_xstrdup(kind);
            c.has_sp_type = has_sp;
            c.sp_type = sp_type;
            c.sp_sym = sym;
            c.pks = pks;
            c.is_hyper = strstr(flags, "COM_HYPER") != NULL;
            c.is_air = strstr(flags, "COM_AIR") != NULL;
            c.func = util_xstrdup(fname);
            c.window = window;
            c.is_ground = strstr(flags, "COM_GROUND") != NULL;
            VEC_PUSH(&out, c);
            strlist_free(&items);
        }
    next_match:
        free(name);
        free(body);
        pyre_match_free(m);
    }
    pyre_iter_free(it);

    {
        size_t pos = 0;
        const char *k;
        SmapVal v;
        while (smap_next(&calls, &pos, &k, &v)) {
            CallRec *rec = v.p;
            free(rec->kind);
            free(rec->fname);
            free(rec);
        }
        pos = 0;
        while (smap_next(&sets, &pos, &k, &v)) free(v.p);
    }
    smap_free(&calls);
    smap_free(&sets);
    return out;
}

/* ---- _parse_commands, _twin_commands ---- */

void move_catalog_command_free(McCommand *c)
{
    free(c->notation);
    c->notation = NULL;
}

McCommand move_catalog_command_copy(const McCommand *c)
{
    McCommand r = *c;
    r.notation = util_xstrdup(c->notation);
    return r;
}

const McCommand *move_catalog_commands_get(const McCommandMap *m, int64_t sp_type)
{
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].sp_type == sp_type) return &m->v[i].cmd;
    return NULL;
}

void move_catalog_commands_free(McCommandMap *m)
{
    for (size_t i = 0; i < m->n; i++) move_catalog_command_free(&m->v[i].cmd);
    VEC_FREE(m);
}

StrList *move_catalog_alts_get(McAlts *a, int64_t sp_type)
{
    for (size_t i = 0; i < a->n; i++)
        if (a->v[i].sp_type == sp_type) return &a->v[i].list;
    return NULL;
}

void move_catalog_alts_free(McAlts *a)
{
    for (size_t i = 0; i < a->n; i++) strlist_free(&a->v[i].list);
    VEC_FREE(a);
}

#define TWIN_RE_TEXT "^(air )?(\\d+)\\+([PK]{1,2})$"
/* a second command of a twin's sp_type that names its buttons exactly: Captain Commando's Commando Strike with HP and LK
   together (com_strike_pk, src/s_pl38.c:53), beside 236+K. It joins as an alternative so that the override's
   `command_versions` can give it its own row. */
#define COMBO_RE_TEXT "^(air )?(\\d+)\\+[LMH][PK](\\+[LMH][PK])+$"

McCommandMap move_catalog_parse_commands(const char *stripped, const McDefs *defs, const StrMap *funcs, McAlts *alts, McIncludeFn include,
                                         void *ctx)
{
    McCommandMap out = {0};
    McCommandInfoVec infos = move_catalog_parse_command_infos(stripped, defs, funcs);
    PyRe *twin = pyre_cached(TWIN_RE_TEXT, 0);

    for (size_t i = 0; i < infos.n; i++) {
        const McCommandInfo *c = &infos.v[i];
        McCommandEntry *first = NULL;
        char *notation;
        if (!c->has_sp_type || (include && !include(ctx, c->name))) continue;
        if (c->is_air && c->notation[0]) {
            notation = util_xcalloc(strlen(c->notation) + 5, 1);
            strcpy(notation, "air ");
            strcat(notation, c->notation);
        } else {
            notation = util_xstrdup(c->notation);
        }
        for (size_t k = 0; k < out.n; k++)
            if (out.v[k].sp_type == c->sp_type) first = &out.v[k];
        if (!first) {
            McCommandEntry e;
            e.sp_type = c->sp_type;
            e.cmd.notation = notation;
            e.cmd.pks = c->pks;
            e.cmd.is_hyper = c->is_hyper;
            e.cmd.is_air = c->is_air;
            VEC_PUSH(&out, e);
            continue;
        }
        {
            bool join = false;
            if (alts) {
                PyReMatch *m1 = pyre_match(twin, first->cmd.notation, 0, PYRE_END);
                join = m1 != NULL;
                if (m1) pyre_match_free(m1);
                if (join) {
                    PyReMatch *m2 = pyre_match(twin, notation, 0, PYRE_END);
                    if (!m2) m2 = pyre_match(pyre_cached(COMBO_RE_TEXT, 0), notation, 0, PYRE_END);
                    join = m2 != NULL;
                    if (m2) pyre_match_free(m2);
                }
                join = join && first->cmd.is_hyper == c->is_hyper && first->cmd.is_air == c->is_air && strcmp(notation, first->cmd.notation) != 0;
                if (join) {
                    StrList *list = move_catalog_alts_get(alts, c->sp_type);
                    if (!list) {
                        McAltEntry ae;
                        memset(&ae, 0, sizeof ae);
                        ae.sp_type = c->sp_type;
                        VEC_PUSH(alts, ae);
                        list = &alts->v[alts->n - 1].list;
                    }
                    {
                        bool present = false;
                        for (size_t k = 0; k < list->n; k++)
                            if (!strcmp(list->v[k], notation)) present = true;
                        if (!present) {
                            strlist_push(list, notation); /* alts[type].append(notation), in the list's own order */
                            first->cmd.pks |= c->pks;
                        }
                    }
                }
            }
        }
        free(notation);
    }
    move_catalog_command_infos_free(&infos);
    return out;
}

/* a `_TWIN_RE` match as (has "air ", digits, first button letter): false when the text does not match */
typedef struct {
    bool ok;
    bool air;
    char *digits;
    char btn0;
} Twin;

static Twin twin_of(const char *notation)
{
    Twin t = {0};
    PyReMatch *m = pyre_match(pyre_cached(TWIN_RE_TEXT, 0), notation, 0, PYRE_END);
    if (!m) return t;
    t.ok = true;
    t.air = pyre_m_start(m, 1) >= 0;
    t.digits = pyre_m_group(m, 2);
    {
        char *b = pyre_m_group(m, 3);
        t.btn0 = b[0];
        free(b);
    }
    pyre_match_free(m);
    return t;
}

McCommand move_catalog_twin_commands(const McCommand *first, const McTwinOther *others, size_t nothers, StrList *alts, McComparedFn compared,
                                     void *ctx)
{
    Twin m0 = twin_of(first->notation);
    McCommand res;
    uint32_t pks;
    bool early = !m0.ok;
    if (!early) {
        for (size_t i = 0; i < nothers && !early; i++)
            if (others[i].cmd == first && compared(ctx, others[i].sp_type)) early = true;
    }
    if (early) {
        free(m0.digits);
        return move_catalog_command_copy(first);
    }
    pks = first->pks;
    for (size_t i = 0; i < nothers; i++) {
        const McCommand *c = others[i].cmd;
        Twin m;
        bool skip;
        if (c == first) continue;
        m = twin_of(c->notation);
        skip = !m.ok || c->is_hyper != first->is_hyper || c->is_air != first->is_air || compared(ctx, others[i].sp_type);
        if (!skip && (m.air != m0.air || strcmp(m.digits, m0.digits) != 0 || m.btn0 == m0.btn0)) skip = true;
        if (!skip) {
            bool present = false;
            for (size_t k = 0; k < alts->n; k++)
                if (!strcmp(alts->v[k], c->notation)) present = true;
            if (!present) {
                strlist_push(alts, c->notation);
                pks |= c->pks;
            }
        }
        free(m.digits);
    }
    free(m0.digits);
    res = move_catalog_command_copy(first);
    res.pks = pks;
    return res;
}

bool move_catalog_sp_type_compared(const char *stripped, const McDefs *defs, int64_t sp_type)
{
    const McDefRow *row = move_catalog_src_def_row(&defs->sp_by_value, sp_type);
    const char *sym = row ? row->sym : "";
    char *n, *pat;
    PyReMatch *m;
    bool found;
    if (!sym[0]) return true; /* an unnamed type cannot be told apart: treat it as compared */
    n = pyre_escape(sym);
    pat = util_xcalloc(strlen(n) * 2 + 40, 1);
    sprintf(pat, "(?:[!=]=\\s*%s\\b|\\b%s\\s*[!=]=)", n, n);
    m = pyre_search(pyre_cached(pat, 0), stripped, 0, PYRE_END);
    found = m != NULL;
    if (m) pyre_match_free(m);
    free(n);
    free(pat);
    return found;
}

McSpTable move_catalog_parse_sp_table(const char *raw, const char *stripped)
{
    McSpTable out = {0};
    StrMap tables = csrc_parse_tables(stripped, raw);
    SmapVal v;
    const CTable *tbl = NULL;
    if (smap_get(&tables, "pl_sp_tbl", &v)) tbl = v.p;
    else if (smap_get(&tables, "sp_atck_jmp", &v)) tbl = v.p;
    if (!tbl) {
        PyReMatch *m = pyre_search(pyre_cached("\\b(\\w+)\\s*(?:\\[[^\\]]*\\]\\s*)?\\[\\s*(?:\\w+\\s*->\\s*)?pl_sp_type\\s*\\]", 0), stripped, 0,
                                   PYRE_END);
        if (m) {
            char *nm = pyre_m_group(m, 1);
            if (smap_get(&tables, nm, &v)) tbl = v.p;
            free(nm);
            pyre_match_free(m);
        }
    }
    if (tbl) {
        for (size_t i = 0; i < tbl->rows.n; i++) {
            StrList row = {0};
            for (size_t k = 0; k < tbl->rows.v[i].n; k++) strlist_push(&row, tbl->rows.v[i].v[k]);
            VEC_PUSH(&out.rows, row);
        }
        if (tbl->entry_comments.n && tbl->entry_comments.v[0].n)
            for (size_t k = 0; k < tbl->entry_comments.v[0].n; k++) strlist_push(&out.cmts, tbl->entry_comments.v[0].v[k]);
    }
    csrc_tables_free(&tables);
    return out;
}

void move_catalog_sp_table_free(McSpTable *t)
{
    for (size_t i = 0; i < t->rows.n; i++) strlist_free(&t->rows.v[i]);
    VEC_FREE(&t->rows);
    strlist_free(&t->cmts);
}

char *move_catalog_clean_table_comment(const char *cmt)
{
    char *s = pyre_sub(pyre_cached("^\\s*\\d+\\s*", 0), "", cmt, 0);
    char *r = util_py_strip(s);
    free(s);
    return r;
}
