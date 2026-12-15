/* frame_data_assist: the assists (AssistInfo, _personal_sites, parse_assist_details), the select-screen tables, the
 * timers (TIMER_GAUGE_SOURCES, extract_timer_durations) and the move names (_move_names with the part of
 * tools/sel_move_names.py it imports: NAMES, SKIP, clean and read_moves) of tools/move_editor/frame_data.py.
 * See frame_data.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_data.h"
#include "frame_data_cmd.h"
#include "input_log.h"
#include "pyre.h"
#include "util.h"

const char *const frame_data_assist_names[3] = {"alpha", "beta", "gamma"};

static const char *fd_lh(bool has, int64_t v)
{
    if (!has) return "";
    return v == 0 ? "L" : v == 1 ? "H" : "";
}

const char *frame_data_assist_strength(const FdAssistInfo *a)
{
    return fd_lh(a->has_level, a->level);
}

const char *frame_data_assist_counter_strength(const FdAssistInfo *a)
{
    return fd_lh(a->has_counter_level, a->counter_level);
}

bool frame_data_assist_counter_differs(const FdAssistInfo *a)
{
    if (!*a->counter_macro) return false;
    if (strcmp(a->counter_macro, a->macro)) return true;
    if (a->has_counter_level != a->has_level) return true;
    return a->has_level && a->counter_level != a->level;
}

void frame_data_assists_free(FdAssists *v)
{
    for (size_t i = 0; i < v->n; i++) {
        FdAssistInfo *a = &v->v[i];
        free(a->macro);
        free(a->name);
        free(a->kind);
        strlist_free(&a->thc_macros);
        free(a->thc);
        free(a->counter_macro);
        free(a->counter_name);
    }
    VEC_FREE(v);
}

/* ---- the routines' text ---- */

bool frame_data_c_function_span(const char *src, const char *name, size_t *start, size_t *end)
{
    char *esc = pyre_escape(name), *pat;
    StrBuf sb;
    PyRe *re;
    PyReMatch *m;
    size_t len = strlen(src), i;
    int64_t depth = 1;
    sb_init(&sb);
    sb_printf(&sb, "\\bvoid\\s*%s\\s*\\([^)]*\\)\\s*\\{", esc);
    pat = sb_take(&sb);
    re = pyre_cached(pat, 0);
    m = pyre_search(re, src, 0, PYRE_END);
    free(esc);
    free(pat);
    if (!m) {
        return false;
    }
    i = (size_t)pyre_m_end(m, 0);
    *start = i;
    while (depth && i < len) {
        if (src[i] == '{') depth++;
        else if (src[i] == '}') depth--;
        i++;
    }
    *end = i;
    pyre_match_free(m);
    return true;
}

char *frame_data_c_function_body(const char *src, const char *name)
{
    size_t s, e;
    if (!frame_data_c_function_span(src, name, &s, &e)) return NULL;
    return util_xstrndup(src + s, e - s);
}

char *frame_data_brace_text(const char *text, size_t start)
{
    size_t len = strlen(text), i = start;
    int64_t depth = 0;
    while (i < len) {
        if (text[i] == '{') depth++;
        else if (text[i] == '}') depth--;
        i++;
        if (depth == 0) break;
    }
    /* text[start + 1 : i - 1] with Python's slice clamping */
    if (start + 1 >= len || i < start + 2) return util_xstrdup("");
    return util_xstrndup(text + start + 1, i - 1 - (start + 1));
}

/* ---- _personal_sites ---- */

void frame_data_personal_sites_free(FdPersonalSites *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].macro);
    VEC_FREE(v);
}

static int64_t fd_int10(const char *s)
{
    int64_t v;
    if (!util_py_int(s, 10, &v)) util_die("int(%s) raises ValueError", s);
    return v;
}

static FdPersonalSite *fd_site_get(FdPersonalSites *v, int64_t slot)
{
    FdPersonalSite s;
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].slot == slot) return &v->v[i];
    memset(&s, 0, sizeof s);
    s.slot = slot;
    s.macro = util_xstrdup("");
    VEC_PUSH(v, s);
    return &v->v[v->n - 1];
}

void frame_data_personal_sites(const char *body, int64_t char_id, FdPersonalSites *out)
{
    char pre[32], pat[160];
    PyReMatch *tm, *m;
    PyReIter *it;
    frame_data_personal_sites_free(out);
    snprintf(pre, sizeof pre, "pl%02llx_sp_\\w+", (long long)char_id);
    tm = pyre_search(pyre_cached("static\\s+Uint8\\s+\\w+\\s*\\[[^\\]]*\\](?:\\s*\\[\\s*\\d+\\s*\\])?\\s*=\\s*\\{", 0), body, 0,
                     PYRE_END);
    if (tm) {
        int64_t base = (int64_t)pyre_m_end(tm, 0), i = 0;
        char *inner = frame_data_brace_text(body, (size_t)base - 1);
        snprintf(pat, sizeof pat, "\\{\\s*(%s)\\s*,\\s*(\\d+)\\s*\\}", pre);
        it = pyre_finditer(pyre_cached(pat, 0), inner, 0, PYRE_END);
        while ((m = pyre_iter_next(it)) != NULL) {
            FdPersonalSite s;
            char *lv = pyre_m_group(m, 2);
            memset(&s, 0, sizeof s);
            s.slot = i++;
            s.macro = pyre_m_group(m, 1);
            s.macro_span[0] = base + pyre_m_start(m, 1);
            s.macro_span[1] = base + pyre_m_end(m, 1);
            s.has_level = true;
            s.level = fd_int10(lv);
            s.has_level_span = true;
            s.level_span[0] = base + pyre_m_start(m, 2);
            s.level_span[1] = base + pyre_m_end(m, 2);
            VEC_PUSH(out, s);
            free(lv);
            pyre_match_free(m);
        }
        pyre_iter_free(it);
        if (!out->n) {
            snprintf(pat, sizeof pat, "\\b(%s)\\b", pre);
            it = pyre_finditer(pyre_cached(pat, 0), inner, 0, PYRE_END);
            while ((m = pyre_iter_next(it)) != NULL) {
                FdPersonalSite s;
                memset(&s, 0, sizeof s);
                s.slot = i++;
                s.macro = pyre_m_group(m, 1);
                s.macro_span[0] = base + pyre_m_start(m, 1);
                s.macro_span[1] = base + pyre_m_end(m, 1);
                VEC_PUSH(out, s);
                pyre_match_free(m);
            }
            pyre_iter_free(it);
        }
        free(inner);
        pyre_match_free(tm);
        return;
    }
    {
        FdPersonalSites raw = {0};
        IntVec pending = {0};
        bool closed = true, has_glob = false;
        int64_t glob_level = 0, glob_span[2] = {0, 0};
        it = pyre_finditer(pyre_cached("\\bcase\\s+(\\d+)\\s*:|\\bpl_sp_type\\s*=\\s*(\\w+)|\\batck_level\\s*=\\s*(\\d+)|\\b(break)\\s*;|\\bdefault\\s*:", 0),
                           body, 0, PYRE_END);
        while ((m = pyre_iter_next(it)) != NULL) {
            if (pyre_m_start(m, 1) >= 0) {
                char *g = pyre_m_group(m, 1);
                if (closed) {
                    pending.n = 0;
                    closed = false;
                }
                VEC_PUSH(&pending, fd_int10(g));
                free(g);
            } else if (pyre_m_start(m, 2) >= 0) {
                for (size_t k = 0; k < pending.n; k++) {
                    FdPersonalSite *cur = fd_site_get(&raw, pending.v[k]);
                    free(cur->macro);
                    cur->macro = pyre_m_group(m, 2);
                    cur->macro_span[0] = pyre_m_start(m, 2);
                    cur->macro_span[1] = pyre_m_end(m, 2);
                }
            } else if (pyre_m_start(m, 3) >= 0) {
                char *g = pyre_m_group(m, 3);
                int64_t lv = fd_int10(g);
                free(g);
                if (closed || !pending.n) {
                    has_glob = true;
                    glob_level = lv;
                    glob_span[0] = pyre_m_start(m, 3);
                    glob_span[1] = pyre_m_end(m, 3);
                } else {
                    for (size_t k = 0; k < pending.n; k++) {
                        FdPersonalSite *cur = fd_site_get(&raw, pending.v[k]);
                        cur->has_level = cur->has_level_span = true;
                        cur->level = lv;
                        cur->level_span[0] = pyre_m_start(m, 3);
                        cur->level_span[1] = pyre_m_end(m, 3);
                    }
                }
            } else if (pyre_m_start(m, 4) >= 0 && pyre_m_end(m, 4) > pyre_m_start(m, 4)) {
                closed = true;
            }
            pyre_match_free(m);
        }
        pyre_iter_free(it);
        VEC_FREE(&pending);
        if (raw.n) {
            for (size_t k = 0; k < raw.n; k++) {
                FdPersonalSite s = raw.v[k];
                if (!*s.macro) {
                    free(s.macro);
                    continue;
                }
                if (!s.has_level) {
                    s.has_level = s.has_level_span = has_glob;
                    s.level = glob_level;
                    s.level_span[0] = glob_span[0];
                    s.level_span[1] = glob_span[1];
                }
                VEC_PUSH(out, s);
            }
            VEC_FREE(&raw);
            return;
        }
        VEC_FREE(&raw);
    }
    snprintf(pat, sizeof pat, "pl_sp_type\\s*=\\s*(%s)", pre);
    m = pyre_search(pyre_cached(pat, 0), body, 0, PYRE_END);
    if (m) {
        PyReMatch *lv = pyre_search(pyre_cached("atck_level\\s*=\\s*(\\d+)", 0), body, 0, PYRE_END);
        for (int64_t i = 0; i < 3; i++) {
            FdPersonalSite s;
            memset(&s, 0, sizeof s);
            s.slot = i;
            s.macro = pyre_m_group(m, 1);
            s.macro_span[0] = pyre_m_start(m, 1);
            s.macro_span[1] = pyre_m_end(m, 1);
            if (lv) {
                char *g = pyre_m_group(lv, 1);
                s.has_level = s.has_level_span = true;
                s.level = fd_int10(g);
                s.level_span[0] = pyre_m_start(lv, 1);
                s.level_span[1] = pyre_m_end(lv, 1);
                free(g);
            }
            VEC_PUSH(out, s);
        }
        pyre_match_free(lv);
        pyre_match_free(m);
    }
}

static const FdPersonalSite *fd_site_find(const FdPersonalSites *v, int64_t slot)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].slot == slot) return &v->v[i];
    return NULL;
}

/* ---- the select-screen tables (cached by repo_root) ---- */

typedef struct {
    IntVec steps;
    StrList names;
} FdSelTypes;

static StrMap fd_sel_cache;   /* str(repo_root) -> FdSelTypes * */
static StrMap fd_ofs_cache;   /* str(repo_root) + "#ofs" -> IntVec * */
static bool fd_caches_ready;

static void fd_caches_init(void)
{
    if (fd_caches_ready) return;
    smap_init(&fd_sel_cache);
    smap_init(&fd_ofs_cache);
    fd_caches_ready = true;
}

static char *fd_read_src(const char *repo_root, const char *rel)
{
    char *p = util_path_join(repo_root, rel), *t = util_read_text(p);
    if (!t) util_die("FileNotFoundError: %s", p);
    free(p);
    return t;
}

static void fd_numbers(const char *text, IntVec *out)
{
    PyReFindall f = pyre_findall(pyre_cached("-?\\d+", 0), text, 0, PYRE_END);
    for (size_t i = 0; i < f.n; i++) VEC_PUSH(out, fd_int10(f.v[i * (size_t)f.width]));
    pyre_findall_free(&f);
}

static const FdSelTypes *fd_assist_types(const char *repo_root)
{
    SmapVal v;
    FdSelTypes *st;
    char *light, *label;
    PyReMatch *m;
    fd_caches_init();
    if (smap_get(&fd_sel_cache, repo_root, &v)) {
        input_log_note_join(repo_root, "src/sel_light.c"); /* a hit reads nothing but still depends on the files */
        input_log_note_join(repo_root, "src/sel_label.c");
        return v.p;
    }
    st = util_xcalloc(1, sizeof *st);
    light = fd_read_src(repo_root, "src/sel_light.c");
    m = pyre_search(pyre_cached("sel_glow_step_tbl\\s*\\[\\s*\\d+\\s*\\]\\s*\\[\\s*3\\s*\\]\\s*=\\s*\\{", 0), light, 0, PYRE_END);
    if (m) {
        char *inner = frame_data_brace_text(light, (size_t)pyre_m_end(m, 0) - 1);
        fd_numbers(inner, &st->steps);
        free(inner);
        pyre_match_free(m);
    }
    label = fd_read_src(repo_root, "src/sel_label.c");
    m = pyre_search(pyre_cached("sel_type_name\\s*\\[[^\\]]*\\]\\s*=\\s*\\{", 0), label, 0, PYRE_END);
    if (m) {
        char *inner = frame_data_brace_text(label, (size_t)pyre_m_end(m, 0) - 1);
        PyReFindall f = pyre_findall(pyre_cached("\"([^\"]+)\"", 0), inner, 0, PYRE_END);
        for (size_t i = 0; i < f.n; i++) {
            char *n = pyre_sub(pyre_cached("\\s+Type$", 0), "", f.v[i * (size_t)f.width], 0);
            strlist_push(&st->names, n);
            free(n);
        }
        pyre_findall_free(&f);
        free(inner);
        pyre_match_free(m);
    }
    free(light);
    free(label);
    smap_set(&fd_sel_cache, repo_root, smap_val_p(st));
    return st;
}

const IntVec *frame_data_assist_steps(const char *repo_root)
{
    return &fd_assist_types(repo_root)->steps;
}

const StrList *frame_data_assist_type_list(const char *repo_root)
{
    return &fd_assist_types(repo_root)->names;
}

const IntVec *frame_data_assist_offsets(const char *repo_root)
{
    SmapVal v;
    IntVec *ofs;
    char *text;
    PyReMatch *m;
    fd_caches_init();
    if (smap_get(&fd_ofs_cache, repo_root, &v)) {
        input_log_note_join(repo_root, "src/chrdef.c");
        return v.p;
    }
    ofs = util_xcalloc(1, sizeof *ofs);
    text = fd_read_src(repo_root, "src/chrdef.c");
    m = pyre_search(pyre_cached("change_in_ofs_tbl\\s*\\[[^\\]]*\\]\\s*\\[\\s*3\\s*\\]\\s*=\\s*\\{", 0), text, 0, PYRE_END);
    if (m) {
        char *inner = frame_data_brace_text(text, (size_t)pyre_m_end(m, 0) - 1);
        fd_numbers(inner, ofs);
        free(inner);
        pyre_match_free(m);
    }
    free(text);
    smap_set(&fd_ofs_cache, repo_root, smap_val_p(ofs));
    return ofs;
}

static void fd_name_cache_clear(void);

void frame_data_clear_source_caches(void)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    frame_data_cmd_caches_clear(); /* _NML_CACHE.clear() */
    fd_name_cache_clear();
    if (!fd_caches_ready) return;
    while (smap_next(&fd_sel_cache, &it, &k, &v)) {
        FdSelTypes *st = v.p;
        VEC_FREE(&st->steps);
        strlist_free(&st->names);
        free(st);
    }
    it = 0;
    while (smap_next(&fd_ofs_cache, &it, &k, &v)) {
        IntVec *o = v.p;
        VEC_FREE(o);
        free(o);
    }
    smap_free(&fd_sel_cache);
    smap_free(&fd_ofs_cache);
    fd_caches_ready = false;
}

/* ---- the move names: tools/sel_move_names.py ---- */

typedef struct {
    const char *macro, *name;
} FdNameFix;

static const FdNameFix fd_sel_names[] = {
    {"pl05_sp_formation_b_shot", "Formation B"}, {"pl08_sp_leap", "Leaping Slash"},   {"pl0a_sp_leap", "Power Leap"},
    {"pl0a_sp_team", "Team Hyper"},              {"pl0e_sp_gamma", "Launcher"},       {"pl10_sp_throw", "Throw"},
    {"pl10_sp_kick", "Kick"},                    {"pl10_sp_fire", "Gustaff Fire"},    {"pl11_sp_heal", "Heal"},
    {"pl13_sp_throw", "Carry Throw"},            {"pl13_sp_power", "Power Up"},       {"pl14_sp_peach", "Peach"},
    {"pl15_sp_bite", "Bite"},                    {"pl18_sp_punch", "Dark Fist"},      {"pl18_sp_thunder", "Dark Thunder"},
    {"pl18_sp_ball", "Dark Balls"},              {"pl18_sp_pillar", "Dark Pillars"},  {"pl18_sp_sweep", "Sweeping Blow"},
    {"pl18_sp_rush", "Charging Rush"},           {"pl19_sp_bubble", "Bubbles"},       {"pl19_sp_storm", "Shot Storm"},
    {"pl19_sp_beam", "Beam"},                    {"pl19_sp_blast", "Side Blast"},     {"pl1a_sp_storm", "Shot Storm"},
    {"pl1a_sp_stomp", "Stomp"},                  {"pl1a_sp_jump", "Jumping Fire"},    {"pl1a_sp_wave", "Floor Wave"},
    {"pl1a_sp_spray", "Shot Spray"},             {"pl1a_sp_blast", "Blast"},          {"pl1a_sp_throw", "Leaping Throw"},
    {"pl1a_sp_flame", "Dark Flames"},            {"pl1c_sp_buster", "Mega Buster"},   {"pl2b_sp_06", "Berserker Claw"},
    {"pl30_sp_counter_a", "Variable Counter"},   {"pl30_sp_counter_g", "Variable Counter"},
    {"pl31_sp_swords", "Dancing Sword"},         {"pl35_sp_gamma", "Launcher"},
};

static const char *const fd_sel_skip[] = {"pl18_sp_change", "pl19_sp_change", "pl1a_sp_win",
                                          "pl1a_sp_win_voice", "pl1a_sp_sink", "pl1a_sp_fade"};

static char fd_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

static char fd_lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

/* sel_move_names.clean: NULL is None; malloc'ed. */
static char *fd_clean(const char *comment)
{
    PyReMatch *m = pyre_match(pyre_cached("^(standing|crouching|jumping) (light|medium|heavy) (punch|kick)\\b", PYRE_I),
                              comment, 0, PYRE_END);
    char *head, *name, *t;
    StrList parts;
    if (m) {
        char *g1 = pyre_m_group(m, 1), *g2 = pyre_m_group(m, 2), *g3 = pyre_m_group(m, 3);
        StrBuf sb;
        bool punch;
        sb_init(&sb);
        for (size_t i = 0; g1[i]; i++) sb_putc(&sb, i ? fd_lower(g1[i]) : fd_upper(g1[i]));
        sb_putc(&sb, ' ');
        sb_putc(&sb, fd_upper(g2[0]));
        for (size_t i = 0; g3[i]; i++) g3[i] = fd_lower(g3[i]);
        punch = !strcmp(g3, "punch");
        sb_putc(&sb, punch ? 'P' : 'K');
        free(g1);
        free(g2);
        free(g3);
        pyre_match_free(m);
        return sb_take(&sb);
    }
    m = pyre_fullmatch(pyre_cached("(the )?taunt", PYRE_I), comment, 0, PYRE_END);
    if (m) {
        pyre_match_free(m);
        return util_xstrdup("Taunt");
    }
    m = pyre_fullmatch(pyre_cached("(the )?snapback", PYRE_I), comment, 0, PYRE_END);
    if (m) {
        pyre_match_free(m);
        return util_xstrdup("Snapback");
    }
    parts = util_py_split(comment, ":");
    head = util_xstrdup(parts.v[0]);
    strlist_free(&parts);
    parts = util_py_split(head, ",");
    free(head);
    head = util_xstrdup(parts.v[0]);
    strlist_free(&parts);
    t = pyre_sub(pyre_cached("\\s*\\([^)]*\\)", 0), "", head, 0);
    name = util_py_strip(t);
    free(t);
    free(head);
    t = pyre_sub(pyre_cached("\\s+(with both \\w+|at its strongest)$", 0), "", name, 0);
    free(name);
    name = t;
    m = pyre_fullmatch(pyre_cached("(.+?),? in the air", 0), name, 0, PYRE_END);
    if (m) {
        char *g = pyre_m_group(m, 1);
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, "Air ");
        sb_puts(&sb, g);
        free(g);
        free(name);
        name = sb_take(&sb);
        pyre_match_free(m);
    }
    if (!*name || !(name[0] >= 'A' && name[0] <= 'Z')) {
        free(name);
        return NULL;
    }
    return name;
}

static StrMap fd_name_cache; /* repo_root -> StrMap *[59] (macro -> name) */
static bool fd_name_cache_ready;

void frame_data_sel_moves_free(FdSelMoves *v)
{
    for (size_t i = 0; i < v->n; i++) {
        free(v->v[i].macro);
        free(v->v[i].name);
    }
    free(v->v);
    memset(v, 0, sizeof *v);
}

void frame_data_sel_moves(const char *repo_root, int ch, FdSelMoves *out)
{
    PyRe *define = pyre_cached("^#define\\s+(pl([0-9a-f]{2})_sp_\\w+)\\s+(\\S+)\\s*(?:/\\*\\s*(.*?)\\s*\\*/)?", 0);
    memset(out, 0, sizeof *out);
    {
        char rel[40];
        char *text;
        StrList lines;
        snprintf(rel, sizeof rel, "include/pl%02x_def.h", ch);
        text = fd_read_src(repo_root, rel);
        lines = util_py_splitlines(text, false);
        for (size_t i = 0; i < lines.n; i++) {
            PyReMatch *m = pyre_match(define, lines.v[i], 0, PYRE_END);
            char *macro, *comment, *name = NULL, *val;
            bool skip = false;
            int64_t num;
            if (!m) continue;
            macro = pyre_m_group(m, 1);
            for (size_t k = 0; k < sizeof fd_sel_skip / sizeof *fd_sel_skip; k++)
                if (!strcmp(macro, fd_sel_skip[k])) skip = true;
            if (skip) {
                free(macro);
                pyre_match_free(m);
                continue;
            }
            comment = pyre_m_group(m, 4);
            if (!comment) comment = util_xstrdup("");
            for (size_t k = 0; k < sizeof fd_sel_names / sizeof *fd_sel_names; k++)
                if (!strcmp(macro, fd_sel_names[k].macro)) name = util_xstrdup(fd_sel_names[k].name);
            if (!name) name = fd_clean(comment);
            if (name) {
                val = pyre_m_group(m, 3);
                if (!util_py_int(val, 0, &num)) util_die("read_moves: int(%s, 0) raises ValueError", val);
                free(val);
                if (out->n == out->cap) {
                    out->cap = out->cap ? out->cap * 2 : 16;
                    out->v = util_xrealloc(out->v, out->cap * sizeof *out->v);
                }
                out->v[out->n].macro = macro;
                out->v[out->n].name = name;
                out->v[out->n].value = num;
                out->n++;
                macro = NULL;
            }
            free(macro);
            free(comment);
            pyre_match_free(m);
        }
        strlist_free(&lines);
        free(text);
    }
}

/* read_moves as the name lookup takes it: macro -> name per character (a later row of a macro wins, as dict() does) */
static StrMap **fd_read_moves(const char *repo_root)
{
    StrMap **chars = util_xcalloc(0x3B, sizeof *chars);
    for (int ch = 0; ch < 0x3B; ch++) {
        FdSelMoves rows;
        StrMap *names = util_xcalloc(1, sizeof *names);
        smap_init(names);
        chars[ch] = names;
        frame_data_sel_moves(repo_root, ch, &rows);
        for (size_t i = 0; i < rows.n; i++) {
            SmapVal old;
            if (smap_get(names, rows.v[i].macro, &old)) free(old.p);
            smap_set(names, rows.v[i].macro, smap_val_p(util_xstrdup(rows.v[i].name)));
        }
        frame_data_sel_moves_free(&rows);
    }
    return chars;
}

/* Frees every root's 59 name maps (their names, the maps and the array). */
static void fd_name_cache_clear(void)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    if (!fd_name_cache_ready) return;
    while (smap_next(&fd_name_cache, &it, &k, &v)) {
        StrMap **chars = v.p;
        for (int ch = 0; ch < 0x3B; ch++) {
            size_t nit = 0;
            const char *nk;
            SmapVal nv;
            while (smap_next(chars[ch], &nit, &nk, &nv)) free(nv.p);
            smap_free(chars[ch]);
            free(chars[ch]);
        }
        free(chars);
    }
    smap_free(&fd_name_cache);
    fd_name_cache_ready = false;
}

static const StrMap *fd_names_of(const char *repo_root, int64_t char_id)
{
    static StrMap empty;
    static bool empty_ready;
    SmapVal v;
    StrMap **chars;
    if (!fd_name_cache_ready) {
        smap_init(&fd_name_cache);
        fd_name_cache_ready = true;
    }
    if (smap_get(&fd_name_cache, repo_root, &v)) {
        chars = v.p;
    } else {
        bool was = input_log_suspend(true); /* the cache holds the names of the 59 characters; the caller depends on one */
        chars = fd_read_moves(repo_root);
        input_log_suspend(was);
        smap_set(&fd_name_cache, repo_root, smap_val_p(chars));
    }
    if (char_id >= 0 && char_id < 0x3B) {
        if (input_log_active()) { /* a hit reads nothing but the page still depends on the file of its character */
            char rel[40];
            snprintf(rel, sizeof rel, "include/pl%02x_def.h", (int)char_id);
            input_log_note_join(repo_root, rel);
        }
        return chars[char_id];
    }
    if (!empty_ready) {
        smap_init(&empty);
        empty_ready = true;
    }
    return &empty;
}

void frame_data_move_names(const char *repo_root, int64_t char_id, StrMap *out)
{
    const StrMap *src = fd_names_of(repo_root, char_id);
    size_t it = 0;
    const char *k;
    SmapVal v;
    smap_init(out);
    while (smap_next(src, &it, &k, &v)) smap_set(out, k, smap_val_p(util_xstrdup(v.p)));
}

void frame_data_move_names_free(StrMap *m)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(m, &it, &k, &v)) free(v.p);
    smap_free(m);
}

char *frame_data_humanize(const char *macro)
{
    char *a = pyre_sub(pyre_cached("^pl[0-9a-f]{2}_sp_", 0), "", macro, 0);
    bool prev_cased = false;
    for (char *p = a; *p; p++) {
        if (*p == '_') *p = ' ';
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) {
            *p = prev_cased ? fd_lower(*p) : fd_upper(*p);
            prev_cased = true;
        } else {
            prev_cased = false;
        }
    }
    return a;
}

/* ---- parse_assist_details ---- */

static char *fd_nm(const StrMap *names, const char *macro)
{
    SmapVal v;
    char *name, *t;
    if (!strcmp(macro, "pl01_sp_team")) return util_xstrdup("Team Hyper");
    if (!strcmp(macro, "pl13_sp_flammeile_team")) return util_xstrdup("Flammeile");
    if (smap_get(names, macro, &v) && *(const char *)v.p) name = util_xstrdup(v.p);
    else name = frame_data_humanize(macro);
    t = pyre_sub(pyre_cached("\\s*\\((?:team )?hyper(?![a-z])[^)]*\\)?\\s*$", PYRE_I), "", name, 0);
    if (*t) {
        free(name);
        return t;
    }
    free(t);
    return name;
}

static void fd_body_of(const char *src, int64_t char_id, const char *suffix, char **out)
{
    char fname[48];
    snprintf(fname, sizeof fname, "pl%02llx_sp_%s", (long long)char_id, suffix);
    *out = frame_data_c_function_body(src, fname);
}

static bool fd_has_str(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

static int cmp_site_slot(const void *a, const void *b)
{
    int64_t x = (*(const FdPersonalSite *const *)a)->slot, y = (*(const FdPersonalSite *const *)b)->slot;
    return x < y ? -1 : x > y;
}

void frame_data_parse_assist_details(const char *repo_root, int64_t char_id, FdAssists *out)
{
    char rel[40];
    char *p, *src, *abody = NULL, *ubody = NULL, *zbody = NULL;
    FdPersonalSites assists = {0}, unison = {0}, counters = {0};
    const StrMap *names;
    const IntVec *steps, *offs;
    const StrList *type_names;
    frame_data_assists_free(out);
    snprintf(rel, sizeof rel, "src/s_pl%02llx.c", (long long)char_id);
    p = util_path_join(repo_root, rel);
    if (!util_file_exists(p)) {
        free(p);
        return;
    }
    src = util_read_text(p);
    if (!src) util_die("cannot read %s", p);
    free(p);
    fd_body_of(src, char_id, "assist", &abody);
    if (!abody || !*abody) {
        free(abody);
        free(src);
        return;
    }
    names = fd_names_of(repo_root, char_id);
    frame_data_personal_sites(abody, char_id, &assists);
    fd_body_of(src, char_id, "unison", &ubody);
    frame_data_personal_sites(ubody ? ubody : "", char_id, &unison);
    fd_body_of(src, char_id, "zero", &zbody);
    frame_data_personal_sites(zbody ? zbody : "", char_id, &counters);
    steps = frame_data_assist_steps(repo_root);
    type_names = frame_data_assist_type_list(repo_root);
    offs = frame_data_assist_offsets(repo_root);
    for (int64_t idx = 0; idx < 3; idx++) {
        const FdPersonalSite *as = fd_site_find(&assists, idx), *cs, *us;
        FdAssistInfo info;
        int64_t t, at = util_add(util_mul(char_id, 3), idx);
        StrList macros = {0};
        if (!as) continue;
        memset(&info, 0, sizeof info);
        info.slot = frame_data_assist_names[idx];
        info.macro = util_xstrdup(as->macro);
        info.name = fd_nm(names, as->macro);
        info.has_level = as->has_level;
        info.level = as->level;
        info.kind = util_xstrdup("");
        info.thc = NULL;
        info.counter_macro = util_xstrdup("");
        info.counter_name = util_xstrdup("");
        cs = fd_site_find(&counters, idx);
        if (cs) {
            free(info.counter_macro);
            free(info.counter_name);
            info.counter_macro = util_xstrdup(cs->macro);
            info.has_counter_level = cs->has_level;
            info.counter_level = cs->level;
            info.counter_name = fd_nm(names, info.counter_macro);
        }
        t = (at >= 0 && (uint64_t)at < steps->n) ? steps->v[at] : -1;
        if (t >= 0 && (uint64_t)t < type_names->n) {
            free(info.kind);
            info.kind = util_xstrdup(type_names->v[t]);
        }
        if (at >= 0 && (uint64_t)at < offs->n) {
            info.has_offset = true;
            info.offset = offs->v[at];
        }
        if (unison.n > 3 && idx == 2) {
            const FdPersonalSite **sorted = util_xmalloc(unison.n * sizeof *sorted);
            for (size_t k = 0; k < unison.n; k++) sorted[k] = &unison.v[k];
            qsort(sorted, unison.n, sizeof *sorted, cmp_site_slot);
            for (size_t k = 0; k < unison.n; k++)
                if (sorted[k]->slot >= 2) strlist_push(&macros, sorted[k]->macro);
            free(sorted);
        } else if ((us = fd_site_find(&unison, idx)) != NULL) {
            strlist_push(&macros, us->macro);
        }
        for (size_t k = 0; k < macros.n; k++)
            if (!fd_has_str(&info.thc_macros, macros.v[k])) strlist_push(&info.thc_macros, macros.v[k]);
        {
            StrList shown = {0};
            for (size_t k = 0; k < info.thc_macros.n; k++) {
                char *n = fd_nm(names, info.thc_macros.v[k]);
                strlist_push(&shown, n);
                free(n);
            }
            info.thc = strlist_join(&shown, " / ");
            strlist_free(&shown);
        }
        strlist_free(&macros);
        VEC_PUSH(out, info);
    }
    frame_data_personal_sites_free(&assists);
    frame_data_personal_sites_free(&unison);
    frame_data_personal_sites_free(&counters);
    free(abody);
    free(ubody);
    free(zbody);
    free(src);
}

/* ---- the timers ---- */

typedef struct {
    int64_t char_id;
    const char *file, *func;
    const char *macros[3];
} FdTimerSource;

/* TIMER_GAUGE_SOURCES, in the dict's order */
static const FdTimerSource fd_timer_sources[] = {
    {0x05, "shl05_00.c", "shl05_00_init", {"pl05_sp_ouroboros"}},
    {0x07, "s_pl07.c", "charge_wait", {"pl07_sp_charge"}},
    {0x39, "s_pl39.c", "charge_wait", {"pl39_sp_charge"}},
    {0x12, "shl12_00.c", "field_grow", {"pl12_sp_field"}},
    {0x14, "s_pl14.c", "enou_grow_end", {"pl14_sp_enou", "pl14_sp_enou_auto"}},
    {0x1C, "s_pl1c.c", "drill_charge", {"pl1c_sp_drill"}},
    {0x1C, "s_pl1c.c", "beat_charge", {"pl1c_sp_beat"}},
    {0x1D, "s_pl1d.c", "drill_charge", {"pl1d_sp_drill"}},
    {0x1D, "s_pl1d.c", "beat_charge", {"pl1d_sp_beat"}},
    {0x31, "s_pl31.c", "sp_power", {"pl31_sp_power"}},
    {0x31, "s_pl31.c", "sp_speed", {"pl31_sp_speed"}},
    {0x31, "s_pl31.c", "metamor_maxspeed_move", {"pl31_sp_metamor", "pl31_sp_hmetamor"}},
    {0x32, "s_pl32.c", "sp_armor_move", {"pl32_sp_armor"}},
    {0x3A, "s_pl3a.c", "king_start", {"pl3a_sp_king", "pl3a_sp_rking"}},
    {0x2D, "s_pl2d.c", "chaos_move", {"pl2d_sp_chaos"}},
    {0x13, "shl13_00.c", "ef_power_move", {"pl13_sp_power"}},
    {0x15, "shl15_00.c", "shl15_00_bite", {"pl15_sp_bite"}},
    {0x0A, "s_pl0a.c", "power_set", {"pl0a_sp_drain"}},
    {0x2F, "s_pl2f.c", "elem_k_set", {"pl2f_sp_elem_k"}},
};

void frame_data_timer_source_files(int64_t char_id, StrList *out)
{
    strlist_free(out);
    for (size_t i = 0; i < sizeof fd_timer_sources / sizeof fd_timer_sources[0]; i++)
        if (fd_timer_sources[i].char_id == char_id) strlist_push(out, fd_timer_sources[i].file);
}

bool frame_data_timer_patchable(const FdTimerDuration *t)
{
    return t->value_line > 0;
}

char *frame_data_timer_label(const FdTimerDuration *t)
{
    StrBuf sb;
    sb_init(&sb);
    if (t->has_frames_max && t->frames_max && t->frames_max != t->frames)
        sb_printf(&sb, "Dur:%lld-%lldF", (long long)t->frames, (long long)t->frames_max);
    else sb_printf(&sb, "Dur:%lldF", (long long)t->frames);
    return sb_take(&sb);
}

void frame_data_timers_free(FdTimers *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].field);
    VEC_FREE(v);
}

bool frame_data_timer_number(const char *text, int64_t *out)
{
    if ((text[0] == '0') && (text[1] == 'x' || text[1] == 'X')) return util_py_int(text, 16, out);
    return util_py_int(text, 10, out);
}

static bool fd_function_span(const char *src, const char *name, size_t *start, size_t *end)
{
    char *esc = pyre_escape(name), *pat;
    StrBuf sb;
    PyRe *re;
    PyReMatch *m;
    size_t len = strlen(src), i;
    int64_t depth = 1;
    sb_init(&sb);
    sb_printf(&sb, "^(?:static\\s+)?(?:void|int|Sint\\d+)\\s+%s\\s*\\([^)]*\\)\\s*\\{", esc);
    pat = sb_take(&sb);
    re = pyre_cached(pat, PYRE_M);
    m = pyre_search(re, src, 0, PYRE_END);
    free(esc);
    free(pat);
    if (!m) {
        return false;
    }
    i = (size_t)pyre_m_end(m, 0);
    *start = i;
    while (depth && i < len) {
        if (src[i] == '{') depth++;
        else if (src[i] == '}') depth--;
        i++;
    }
    *end = i;
    pyre_match_free(m);
    return true;
}

static int64_t fd_timer_num(const char *s)
{
    int64_t v;
    if (!frame_data_timer_number(s, &v)) util_die("_timer_number(%s) raises ValueError", s);
    return v;
}

typedef struct {
    int64_t start, frames, s1, e1;
} FdCand;

static int fd_cand_cmp(const FdCand *a, const FdCand *b)
{
    if (a->start != b->start) return a->start < b->start ? -1 : 1;
    if (a->frames != b->frames) return a->frames < b->frames ? -1 : 1;
    if (a->s1 != b->s1) return a->s1 < b->s1 ? -1 : 1;
    if (a->e1 != b->e1) return a->e1 < b->e1 ? -1 : 1;
    return 0;
}

static int64_t fd_count_nl(const char *s, size_t n)
{
    int64_t c = 0;
    for (size_t i = 0; i < n; i++)
        if (s[i] == '\n') c++;
    return c;
}

void frame_data_extract_timer_durations(const char *repo_root, int64_t char_id, FdTimers *out)
{
    frame_data_timers_free(out);
    for (size_t si = 0; si < sizeof fd_timer_sources / sizeof *fd_timer_sources; si++) {
        const FdTimerSource *ts = &fd_timer_sources[si];
        char rel[40];
        char *path, *src, *body, *callarg, *stripped, *field, *before, *esc;
        size_t s0, s1;
        PyReMatch *call, *fm, *m;
        PyReIter *it;
        bool has_lo = false, has_hi = false;
        int64_t lo = 0, hi = 0, vline = 0, vcol = 0, vlen = 0, line;
        StrBuf sb;
        if (ts->char_id != char_id) continue;
        snprintf(rel, sizeof rel, "src/%s", ts->file);
        path = util_path_join(repo_root, rel);
        if (!util_file_exists(path)) {
            free(path);
            continue;
        }
        src = util_read_text(path);
        if (!src) util_die("cannot read %s", path);
        free(path);
        if (!fd_function_span(src, ts->func, &s0, &s1)) {
            free(src);
            continue;
        }
        body = util_xstrndup(src + s0, s1 - s0);
        call = pyre_search(pyre_cached("Timer_Gauge_Set\\s*\\(\\s*[^,]+,\\s*([^,]+),", 0), body, 0, PYRE_END);
        if (!call) {
            free(body);
            free(src);
            continue;
        }
        callarg = pyre_m_group(call, 1);
        stripped = util_py_strip(callarg);
        fm = pyre_search(pyre_cached("(\\w+)\\s*\\]?\\s*$", 0), stripped, 0, PYRE_END);
        free(callarg);
        if (!fm) {
            free(stripped);
            pyre_match_free(call);
            free(body);
            free(src);
            continue;
        }
        field = pyre_m_group(fm, 1);
        pyre_match_free(fm);
        free(stripped);
        before = util_xstrndup(body, (size_t)pyre_m_start(call, 0));
        if (!strcmp(field, "tm")) {
            PyReFindall f = pyre_findall(pyre_cached("TM_POWER_\\d+\\s*\\]\\s*=\\s*(0x[0-9a-fA-F]+|\\d+)\\s*;", 0), body, 0, PYRE_END);
            for (size_t k = 0; k < f.n; k++) {
                int64_t v = fd_timer_num(f.v[k * (size_t)f.width]);
                if (!v) continue;
                if (!has_lo || v < lo) lo = v;
                if (!has_hi || v > hi) hi = v;
                has_lo = has_hi = true;
            }
            pyre_findall_free(&f);
        } else {
            VEC(FdCand) cands = {0};
            esc = pyre_escape(field);
            sb_init(&sb);
            sb_printf(&sb, "\\b%s\\s*\\]?\\s*=\\s*(0x[0-9a-fA-F]+|\\d+)\\s*;", esc);
            {
                char *pat = sb_take(&sb);
                PyRe *re = pyre_cached(pat, 0);
                it = pyre_finditer(re, before, 0, PYRE_END);
                while ((m = pyre_iter_next(it)) != NULL) {
                    char *g = pyre_m_group(m, 1);
                    FdCand c = {pyre_m_start(m, 0), fd_timer_num(g), pyre_m_start(m, 1), pyre_m_end(m, 1)};
                    VEC_PUSH(&cands, c);
                    free(g);
                    pyre_match_free(m);
                }
                pyre_iter_free(it);
                free(pat);
            }
            free(esc);
            it = pyre_finditer(pyre_cached("\\b(?:atck_plus_set|def_plus_set)\\s*\\(\\s*[^,]+,\\s*(\\d+)\\s*,", 0), before, 0, PYRE_END);
            while ((m = pyre_iter_next(it)) != NULL) {
                char *g = pyre_m_group(m, 1);
                FdCand c = {pyre_m_start(m, 0), fd_int10(g), pyre_m_start(m, 1), pyre_m_end(m, 1)};
                VEC_PUSH(&cands, c);
                free(g);
                pyre_match_free(m);
            }
            pyre_iter_free(it);
            {
                const FdCand *best = NULL;
                for (size_t k = 0; k < cands.n; k++) {
                    if (!cands.v[k].frames) continue;
                    if (!best || fd_cand_cmp(&cands.v[k], best) > 0) best = &cands.v[k];
                }
                if (best) {
                    int64_t at = (int64_t)s0 + best->s1, nl = -1;
                    has_lo = true;
                    lo = best->frames;
                    vline = fd_count_nl(src, (size_t)at) + 1;
                    for (int64_t k = at - 1; k >= 0; k--) {
                        if (src[k] == '\n') {
                            nl = k;
                            break;
                        }
                    }
                    vcol = at - (nl + 1);
                    vlen = best->e1 - best->s1;
                }
            }
            VEC_FREE(&cands);
        }
        line = fd_count_nl(src, s0 + (size_t)pyre_m_start(call, 0)) + 1;
        pyre_match_free(call);
        if (has_lo) {
            for (int k = 0; k < 3 && ts->macros[k]; k++) {
                FdTimerDuration td;
                size_t o;
                td.macro = ts->macros[k];
                td.func = ts->func;
                td.file = ts->file;
                td.line = line;
                td.field = util_xstrdup(field);
                td.frames = lo;
                td.has_frames_max = has_hi;
                td.frames_max = hi;
                td.value_line = vline;
                td.value_col = vcol;
                td.value_len = vlen;
                for (o = 0; o < out->n; o++)
                    if (!strcmp(out->v[o].macro, td.macro)) break;
                if (o == out->n) {
                    VEC_PUSH(out, td);
                } else {
                    free(out->v[o].field);
                    out->v[o] = td;
                }
            }
        }
        free(field);
        free(before);
        free(body);
        free(src);
    }
}

/* the countdowns frame_data_editor_timer_durations adds: one explicit file, function and field each */
typedef struct {
    int64_t char_id;
    const char *file, *func, *field, *macro, *label;
} FdTimerSite;

static const FdTimerSite fd_editor_timer_sites[] = {
    {0x05, "s_pl05.c", "legion_wait", "timer0", "pl05_legion_summon_window", "Legion summon window"},
    {0x05, "s_pl05.c", "legion_move", "timer0", "pl05_legion_post_summon_hold", "Legion post-summon hold"},
};

const char *frame_data_timer_display_name(const FdTimerDuration *t)
{
    for (size_t i = 0; i < sizeof fd_editor_timer_sites / sizeof *fd_editor_timer_sites; i++)
        if (t->macro && !strcmp(t->macro, fd_editor_timer_sites[i].macro)) return fd_editor_timer_sites[i].label;
    return NULL;
}

/* the one "field = number;" of the site's function; false when the function is missing or holds none or several */
static bool fd_editor_site(const char *repo_root, const FdTimerSite *ts, FdTimerDuration *td)
{
    char rel[40];
    snprintf(rel, sizeof rel, "src/%s", ts->file);
    char *path = util_path_join(repo_root, rel);
    char *src = util_file_exists(path) ? util_read_text(path) : NULL;
    free(path);
    size_t s0, s1;
    if (!src || !fd_function_span(src, ts->func, &s0, &s1)) {
        free(src);
        return false;
    }
    char *body = util_xstrndup(src + s0, s1 - s0);
    char *esc = pyre_escape(ts->field);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "\\b%s\\s*=\\s*(0x[0-9a-fA-F]+|\\d+)\\s*;", esc);
    char *pat = sb_take(&sb);
    PyRe *re = pyre_cached(pat, 0);
    PyReIter *it = pyre_finditer(re, body, 0, PYRE_END);
    PyReMatch *m;
    size_t n = 0;
    int64_t vs = 0, ve = 0, frames = 0;
    bool number = true;
    while ((m = pyre_iter_next(it)) != NULL) {
        if (n++ == 0) {
            char *g = pyre_m_group(m, 1);
            number = frame_data_timer_number(g, &frames);
            vs = pyre_m_start(m, 1);
            ve = pyre_m_end(m, 1);
            free(g);
        }
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    free(pat);
    free(esc);
    free(body);
    bool ok = n == 1 && number && frames > 0;
    if (ok) {
        int64_t at = (int64_t)s0 + vs, nl = -1;
        for (int64_t k = at - 1; k >= 0 && nl < 0; k--)
            if (src[k] == '\n') nl = k;
        td->macro = ts->macro;
        td->func = ts->func;
        td->file = ts->file;
        td->line = fd_count_nl(src, (size_t)at) + 1;
        td->field = util_xstrdup(ts->field);
        td->frames = frames;
        td->has_frames_max = false;
        td->frames_max = 0;
        td->value_line = td->line;
        td->value_col = at - (nl + 1);
        td->value_len = ve - vs;
    }
    free(src);
    return ok;
}

void frame_data_editor_timer_durations(const char *repo_root, int64_t char_id, FdTimers *out)
{
    frame_data_extract_timer_durations(repo_root, char_id, out);
    for (size_t i = 0; i < sizeof fd_editor_timer_sites / sizeof *fd_editor_timer_sites; i++) {
        FdTimerDuration td;
        if (fd_editor_timer_sites[i].char_id == char_id && fd_editor_site(repo_root, &fd_editor_timer_sites[i], &td))
            VEC_PUSH(out, td);
    }
}

/* ---- the public accessors ---- */

void frame_data_unison_entries(const char *repo_root, int64_t char_id, FdPersonalSites *out)
{
    char rel[40], fname[40];
    char *p, *src, *body;
    frame_data_personal_sites_free(out);
    snprintf(rel, sizeof rel, "src/s_pl%02llx.c", (long long)char_id);
    p = util_path_join(repo_root, rel);
    if (!util_file_exists(p)) {
        free(p);
        return;
    }
    src = util_read_text(p);
    if (!src) util_die("cannot read %s", p);
    free(p);
    snprintf(fname, sizeof fname, "pl%02llx_sp_unison", (long long)char_id);
    body = frame_data_c_function_body(src, fname);
    frame_data_personal_sites(body ? body : "", char_id, out);
    free(body);
    free(src);
}

void frame_data_assist_type_names(const char *repo_root, StrList *out)
{
    const StrList *names = frame_data_assist_type_list(repo_root);
    strlist_free(out);
    for (size_t i = 0; i < names->n; i++) strlist_push(out, names->v[i]);
}
