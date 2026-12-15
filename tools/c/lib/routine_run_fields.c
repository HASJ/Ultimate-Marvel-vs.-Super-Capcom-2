/* routine_run_fields: the analyses of the source that routine_run.py makes before a run (`_header_types`,
 * `foreign_lw_writes`, `file_statics`, `tlocal_statics`, `field_writes`, `main_routine_writes`, `_shot_src`, `_line_guards`,
 * `_on_hit`, `shot_master_writes`, `_shot_writes`, `_pure`, `shot_type_of`, `file_defines`, `engine_defs`) and the reach of
 * a routine (`_IDENT_CALL_RE`, `_reach`, `reach_of`). The regexes are the Python's pattern texts through pyre.
 *
 * Every file read goes through calc_root() (the Python's REPO_ROOT). A file that cannot be read gives the Python's result
 * for an OSError. The caches are those of the Python, kept for the process. foreign_lw_writes reads only the src C files
 * that hold the character's tag (routine_run_tagged_sources, found once per character), and notes them in the input log. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "input_log.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "sha256.h"

/* ---- the regexes ---- */

PyRe *rr_member_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*(Uint8|Sint8|Uint16|Sint16|Uint32|Sint32)\\s+(\\w+)\\s*(?:\\[[^\\]]*\\])?\\s*;", PYRE_M);
    return re;
}

PyRe *routine_run_foreign_write_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("->\\s*(\\w+)\\s*(?:\\[[^\\]]*\\]\\s*)*(?:[-+*/%&|^]|<<|>>)?=(?!=)|(?:\\+\\+|--)\\s*\\w+(?:\\s*->\\s*|\\s*\\.\\s*)"
                       "(\\w+)|->\\s*(\\w+)\\s*(?:\\+\\+|--)",
                       0);
    return re;
}

static PyRe *rr_static_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^static\\s+(?:const\\s+)?(?:struct\\s+)?[A-Za-z_]\\w*\\s*\\*?\\s*([A-Za-z_]\\w*)\\s*(?:=[^;{(]*)?;", PYRE_M);
    return re;
}

static PyRe *rr_field_write_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("->\\s*([A-Za-z_][\\w.]*)\\s*(?:\\[[^\\]]*\\]\\s*)*(?:[-+*/%&|^]|<<|>>)?=(?!=)"
                       "|(?:\\+\\+|--)\\s*\\w+\\s*->\\s*([A-Za-z_][\\w.]*)|->\\s*([A-Za-z_][\\w.]*)\\s*(?:\\+\\+|--)",
                       0);
    return re;
}

static PyRe *rr_alias_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b(\\w+)\\s*=\\s*(?:\\(\\s*PLAYER_WORK\\s*\\*\\s*\\)\\s*)?\\w+\\s*->\\s*master_w\\b(?!\\s*->)", 0);
    return re;
}

static PyRe *rr_hit_test_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\(*\\s*\\w+\\s*->\\s*hit_flag\\s*(?:<\\s*0|&\\s*\\w+|!=\\s*0)?\\s*\\)*$", 0);
    return re;
}

/* _TYPE_TABLE_RE.format(re.escape(name)) */
static PyRe *rr_type_table_re(const char *name)
{
    char *esc = pyre_escape(name);
    StrBuf sb;
    PyRe *re;
    sb_init(&sb);
    sb_printf(&sb, "\\b%s\\s*\\[\\s*\\w+\\s*->\\s*type\\s*\\]", esc);
    re = pyre_cached(sb.s, 0);
    sb_free(&sb);
    free(esc);
    return re;
}

static PyRe *rr_part_set_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b(\\w+_part_set\\w*)\\s*\\(\\s*\\w+\\s*,\\s*(\\d+)\\b", 0);
    return re;
}
static PyRe *rr_type_param_re(void) { return pyre_cached("\\w+\\s*->\\s*type\\s*=\\s*(\\w+)\\s*;", 0); }
static PyRe *rr_work_func_re(void) { return pyre_cached("->\\s*jmp_addr\\s*=\\s*(\\w+)\\s*;", 0); }
static PyRe *rr_define_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\\w*)[ \t]+(\\S.*?)\\s*$", PYRE_M);
    return re;
}
PyRe *rr_ident_call_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b([A-Za-z_]\\w*)\\s*\\(", 0);
    return re;
}

/* ---- helpers ---- */

/* strip_comments of root/<dir>/<name>, or NULL when it cannot be read. */
static char *read_stripped(const char *dir, const char *name)
{
    char *rel, *path, *raw, *out;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s/%s", dir, name);
    rel = sb_take(&sb);
    path = util_path_join(calc_root(), rel);
    raw = util_read_text(path);
    free(rel);
    free(path);
    if (!raw) return NULL;
    out = csrc_strip_comments(raw);
    free(raw);
    return out;
}

static char *src_name(const char *stem)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s.c", stem);
    return sb_take(&sb);
}

static char *read_src_stripped(const char *stem)
{
    char *name = src_name(stem);
    char *out = read_stripped("src", name);
    free(name);
    return out;
}

/* The first group of m that took part and is not empty (the Python's next(g for g in m.groups() if g)). */
static CalcSym first_group(const PyReMatch *m)
{
    for (int g = 1; g <= m->ngroups; g++) {
        ptrdiff_t s = pyre_m_start(m, g), e = pyre_m_end(m, g);
        if (s >= 0 && e > s) return calc_sym_n(m->subject + s, (size_t)(e - s));
    }
    util_die("routine_run: a write match with no group");
}

static bool has_func(const StrMap *funcs, const char *name) { return smap_get(funcs, name, NULL); }

static const CFunc *get_func(const StrMap *funcs, const char *name)
{
    SmapVal v;
    return smap_get(funcs, name, &v) ? v.p : NULL;
}

static int cmp_str(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

/* The members of s, sorted. Free the array (not the names). */
static const char **sorted_set(const CalcSet *s, size_t *n)
{
    size_t it = 0;
    CalcSym k;
    const char **v = util_xmalloc((calc_set_len(s) + 1) * sizeof *v);
    *n = 0;
    while (calc_set_next(s, &it, &k)) v[(*n)++] = k;
    qsort(v, *n, sizeof *v, cmp_str);
    return v;
}

/* ---- _header_types ---- */

const StrMap *rr_header_types(const char *name)
{
    static StrMap cache;
    static bool init;
    SmapVal v;
    StrMap *hit;
    char *text;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    if (smap_get(&cache, name, &v)) {
        char rel[96];
        snprintf(rel, sizeof rel, "include/%s", name); /* a hit reads nothing but still depends on the file */
        input_log_note_join(calc_root(), rel);
        return v.p;
    }
    hit = util_xmalloc(sizeof *hit);
    smap_init(hit);
    text = read_stripped("include", name);
    if (text) {
        PyReIter *it = pyre_finditer(rr_member_re(), text, 0, PYRE_END);
        PyReMatch *m;
        while ((m = pyre_iter_next(it))) {
            char *type = pyre_m_group(m, 1), *field = pyre_m_group(m, 2);
            int bits = atoi(type + 4);
            if (!smap_get(hit, field, NULL)) smap_set(hit, field, smap_val_i(ROUTINE_RUN_WIDTH(bits, type[0] == 'S')));
            free(type);
            free(field);
            pyre_match_free(m);
        }
        pyre_iter_free(it);
        free(text);
    }
    smap_set(&cache, name, smap_val_p(hit));
    return hit;
}

/* ---- foreign_lw_writes ---- */

/* The files of src (besides s_plXX.c) whose text holds the tag `PLXX_L` of char_id, in the order of the listing, and the
 * inputs a build that used only them depends on, noted at every call (a hit of a cache of the callers reads nothing and
 * still depends on them): the T entry (which files hold the tag) and each of those files. The own file s_plXX.c holds the
 * tag too and counts in the T entry, but its text is not used here. The set is found once per character in a process, like
 * the caches of the callers. */
const StrList *routine_run_tagged_sources(int char_id)
{
    typedef struct {
        bool init;
        char *dir;
        StrList names; /* without the own file */
        char hash[65]; /* the T entry: every file with the tag, the own one included */
    } TagCache;
    static TagCache cache[256];
    TagCache *c;
    if (char_id < 0 || char_id > 255) util_die("tagged_sources: char_id %d", char_id);
    c = &cache[char_id];
    if (!c->init) {
        StrList all = {0};
        char own[32];
        c->dir = util_path_join(calc_root(), "src");
        input_log_char_tag_scan(c->dir, "*.c", char_id, &all, c->hash);
        snprintf(own, sizeof own, "s_pl%02x.c", char_id);
        for (size_t i = 0; i < all.n; i++)
            if (strcmp(all.v[i], own)) strlist_push(&c->names, all.v[i]);
        strlist_free(&all);
        c->init = true;
    }
    if (input_log_active()) {
        input_log_note_char_tag(c->dir, "*.c", char_id, c->hash);
        for (size_t i = 0; i < c->names.n; i++) input_log_note_join(c->dir, c->names.v[i]);
    }
    return &c->names;
}

const CalcSet *routine_run_foreign_lw_writes(int char_id)
{
    static CalcSet *cache[256];
    CalcSet *names;
    const StrList *files = routine_run_tagged_sources(char_id);
    char *dir;
    if (cache[char_id]) return cache[char_id];
    names = calc_set_new();
    dir = util_path_join(calc_root(), "src");
    for (size_t i = 0; i < files->n; i++) {
        PyReIter *it;
        PyReMatch *m;
        char *path = util_path_join(dir, files->v[i]), *raw = util_read_text(path), *stripped;
        free(path);
        stripped = raw ? csrc_strip_comments(raw) : util_xstrdup("");
        free(raw);
        it = pyre_finditer(routine_run_foreign_write_re(), stripped, 0, PYRE_END);
        while ((m = pyre_iter_next(it))) {
            calc_set_add(names, first_group(m));
            pyre_match_free(m);
        }
        pyre_iter_free(it);
        free(stripped);
    }
    free(dir);
    cache[char_id] = names;
    return names;
}

/* ---- file_statics, tlocal_statics ---- */

const CalcSet *routine_run_file_statics(const char *stem)
{
    static StrMap cache;
    static bool init;
    SmapVal v;
    CalcSet *hit;
    char *text;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    if (smap_get(&cache, stem, &v)) {
        char rel[96];
        snprintf(rel, sizeof rel, "src/%s.c", stem);
        input_log_note_join(calc_root(), rel);
        return v.p;
    }
    hit = calc_set_new();
    text = read_src_stripped(stem);
    if (text) {
        PyReFindall fa = pyre_findall(rr_static_re(), text, 0, PYRE_END);
        for (size_t i = 0; i < fa.n; i++) calc_set_add(hit, calc_sym(fa.v[i]));
        pyre_findall_free(&fa);
        free(text);
    }
    smap_set(&cache, stem, smap_val_p(hit));
    return hit;
}

CalcSet *routine_run_tlocal_statics(const char *stem)
{
    CalcSet *out = calc_set_new();
    char *text = read_src_stripped(stem);
    const CalcSet *statics;
    size_t it = 0;
    CalcSym name;
    PyRe *tl = pyre_cached("\\(\\s*[A-Z0-9]+_LOCAL_W\\s*\\*\\s*\\)\\s*pl_w\\s*->\\s*tlocal\\s*", 0);
    if (!text) return out;
    statics = routine_run_file_statics(stem);
    while (calc_set_next(statics, &it, &name)) {
        char *esc = pyre_escape(name);
        StrBuf sb;
        PyReFindall sets;
        bool all = true;
        sb_init(&sb);
        sb_printf(&sb, "(?<![\\w>.])%s\\s*=(?!=)\\s*([^;]*);", esc);
        sets = pyre_findall(pyre_cached(sb.s, 0), text, 0, PYRE_END);
        for (size_t i = 0; i < sets.n && all; i++) {
            PyReMatch *m = pyre_fullmatch(tl, sets.v[i], 0, PYRE_END);
            all = m != NULL;
            pyre_match_free(m);
        }
        if (sets.n && all) calc_set_add(out, name);
        pyre_findall_free(&sets);
        sb_free(&sb);
        free(esc);
    }
    free(text);
    return out;
}

/* ---- field_writes, main_routine_writes ---- */

static void add_field_writes(CalcSet *out, const char *text)
{
    PyReIter *it = pyre_finditer(rr_field_write_re(), text, 0, PYRE_END);
    PyReMatch *m;
    while ((m = pyre_iter_next(it))) {
        calc_set_add(out, first_group(m));
        pyre_match_free(m);
    }
    pyre_iter_free(it);
}

CalcSet *routine_run_field_writes(const char *text)
{
    CalcSet *out = calc_set_new();
    add_field_writes(out, text);
    return out;
}

/* The writes of text into consts (name -> K) and bad (names written otherwise): a match of rr_field_write_re is a
 * constant write when it is `->name = K ;` with no index and a plain `=`, also at the end of a chain
 * (`a->x = b->y = 0 ;`); a ++/--, a compound operator, an index or any other right side is not. */
static void add_const_writes(CalcMap *consts, CalcSet *bad, const char *text)
{
    PyReIter *it = pyre_finditer(rr_field_write_re(), text, 0, PYRE_END);
    PyReMatch *m;
    while ((m = pyre_iter_next(it))) {
        CalcSym name = first_group(m);
        ptrdiff_t s0 = pyre_m_start(m, 0), e0 = pyre_m_end(m, 0);
        bool ok = pyre_m_start(m, 1) >= 0 && e0 >= 2 && text[e0 - 1] == '=' &&
                  !strchr("+-*/%&|^<>!=", text[e0 - 2]) && !memchr(text + s0, '[', (size_t)(e0 - s0));
        int64_t k = 0;
        if (ok) {
            PyReMatch *z = pyre_match(pyre_cached("\\s*(?:\\w+(?:\\s*(?:->|\\.)\\s*\\w+|\\s*\\[[^\\]]*\\])*\\s*=(?!=)\\s*)*"
                                                  "(-?(?:0[xX][0-9a-fA-F]+|[0-9]+))\\s*;",
                                                  0),
                                      text, (size_t)e0, PYRE_END);
            if (!z) ok = false;
            else {
                char *num = pyre_m_group(z, 1);
                k = num ? (int64_t)strtoll(num, NULL, 0) : 0;
                free(num);
                pyre_match_free(z);
            }
        }
        if (ok) {
            CalcVal had;
            if (calc_map_get(consts, name, &had) && !(had.kind == CV_INT && had.u.i == k)) calc_set_add(bad, name);
            else calc_map_set(consts, name, calc_int(k));
        } else
            calc_set_add(bad, name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
}

CalcMap *routine_run_main_const_writes(const StrMap *funcs, const char *main)
{
    CalcMap *consts = calc_map_new(), *out = calc_map_new();
    CalcSet *bad = calc_set_new();
    if (has_func(funcs, main)) {
        CalcSet *reach = routine_run_reach_of(funcs, main);
        size_t it = 0;
        CalcSym n;
        while (calc_set_next(reach, &it, &n)) {
            char *text = csrc_func_text(get_func(funcs, n));
            add_const_writes(consts, bad, text);
            free(text);
        }
        calc_set_free(reach);
    }
    {
        size_t it = 0;
        CalcSym k;
        CalcVal v;
        while (calc_map_next(consts, &it, &k, &v))
            if (!calc_set_has(bad, k)) calc_map_set(out, k, v);
    }
    calc_map_free(consts);
    calc_set_free(bad);
    return out;
}

/* Iceman's pl09_main writes arm_flag only as `if( lw->arm_flag && !lw->arm_hit_cnt ) lw->arm_flag = 0 ;`
 * (src/s_pl09.c:246): on a frame where a term is false the write does not run, whatever path the rest of the main
 * takes. Only the main's own body is read, where pl_w is the fighter (its parameter) and lw its tlocal (`lw = ( ... * )
 * pl_w->tlocal` or `lw = PLxx_LW( pl_w )`), and only for a name the code the main reaches writes once. */
RrMainGuardVec routine_run_main_const_guards(const StrMap *funcs, const char *main, const CalcMap *consts)
{
    RrMainGuardVec out = {0};
    CalcMap *count = calc_map_new();
    char *text;
    if (!has_func(funcs, main) || !consts) {
        calc_map_free(count);
        return out;
    }
    {
        CalcSet *reach = routine_run_reach_of(funcs, main);
        size_t it = 0;
        CalcSym n;
        while (calc_set_next(reach, &it, &n)) {
            char *t = csrc_func_text(get_func(funcs, n));
            PyReIter *wi = pyre_finditer(rr_field_write_re(), t, 0, PYRE_END);
            PyReMatch *m;
            while ((m = pyre_iter_next(wi))) {
                CalcSym name = first_group(m);
                CalcVal c;
                int64_t had = calc_map_get(count, name, &c) && c.kind == CV_INT ? c.u.i : 0;
                calc_map_set(count, name, calc_int(had + 1));
                pyre_match_free(m);
            }
            pyre_iter_free(wi);
            free(t);
        }
        calc_set_free(reach);
    }
    const CFunc *mf = get_func(funcs, main);
    text = csrc_func_text(mf);
    PyReMatch *param = mf->head ? pyre_search(pyre_cached("\\(\\s*PLAYER_WORK\\s*\\*\\s*pl_w\\s*\\)", 0), mf->head, 0,
                                              PYRE_END)
                                : NULL;
    PyReMatch *alias = pyre_search(
        pyre_cached("\\blw\\s*=\\s*(?:\\(\\s*\\w+\\s*\\*\\s*\\)\\s*pl_w\\s*->\\s*tlocal\\b|\\w+_LW\\s*\\(\\s*pl_w\\s*\\))", 0),
        text, 0, PYRE_END);
    bool own = param && alias;
    pyre_match_free(param);
    pyre_match_free(alias);
    if (own) {
        PyReIter *it = pyre_finditer(
            pyre_cached("\\bif\\s*\\(\\s*((?:!?\\s*(?:lw|pl_w)\\s*->\\s*\\w+\\s*&&\\s*){0,3}!?\\s*(?:lw|pl_w)\\s*->\\s*\\w+)"
                        "\\s*\\)\\s*(?:lw|pl_w)\\s*->\\s*(\\w+)\\s*=\\s*(-?(?:0[xX][0-9a-fA-F]+|[0-9]+))\\s*;",
                        0),
            text, 0, PYRE_END);
        PyReMatch *mt;
        while ((mt = pyre_iter_next(it))) {
            char *terms = pyre_m_group(mt, 1), *name_s = pyre_m_group(mt, 2), *num = pyre_m_group(mt, 3);
            CalcSym name = calc_sym(name_s);
            CalcVal k, c;
            if (calc_map_get(consts, name, &k) && k.kind == CV_INT && k.u.i == (int64_t)strtoll(num, NULL, 0) &&
                calc_map_get(count, name, &c) && c.kind == CV_INT && c.u.i == 1) {
                RrMainGuard g = {0};
                PyReIter *ti = pyre_finditer(pyre_cached("(!?)\\s*(lw|pl_w)\\s*->\\s*(\\w+)", 0), terms, 0, PYRE_END);
                PyReMatch *tm;
                g.name = name;
                while ((tm = pyre_iter_next(ti))) {
                    char *neg = pyre_m_group(tm, 1), *ptr = pyre_m_group(tm, 2), *mem = pyre_m_group(tm, 3);
                    if (g.n < 4) {
                        g.t[g.n].member = calc_sym(mem);
                        g.t[g.n].local = !strcmp(ptr, "lw");
                        g.t[g.n].neg = neg && *neg;
                        g.n++;
                    }
                    free(neg);
                    free(ptr);
                    free(mem);
                    pyre_match_free(tm);
                }
                pyre_iter_free(ti);
                if (g.n) VEC_PUSH(&out, g);
            }
            free(terms);
            free(name_s);
            free(num);
            pyre_match_free(mt);
        }
        pyre_iter_free(it);
    }
    free(text);
    calc_map_free(count);
    return out;
}

CalcSet *routine_run_main_routine_writes(const StrMap *funcs, const char *main)
{
    CalcSet *names = calc_set_new();
    if (has_func(funcs, main)) {
        CalcSet *reach = routine_run_reach_of(funcs, main);
        size_t it = 0;
        CalcSym n;
        while (calc_set_next(reach, &it, &n)) {
            char *text = csrc_func_text(get_func(funcs, n));
            add_field_writes(names, text);
            free(text);
        }
        calc_set_free(reach);
    }
    return names;
}

/* ---- _reach, reach_of ---- */

const CalcSet *rr_reach(const StrMap *funcs, const char *name, StrMap *memo)
{
    SmapVal v;
    CalcSet *out;
    VEC(CalcSym) todo = {0};
    if (smap_get(memo, name, &v)) return v.p;
    out = calc_set_new();
    VEC_PUSH(&todo, calc_sym(name));
    while (todo.n) {
        CalcSym n = todo.v[--todo.n];
        const CFunc *fn;
        const StrMap *tabs;
        char *text;
        PyReFindall calls;
        if (calc_set_has(out, n) || !(fn = get_func(funcs, n))) continue;
        calc_set_add(out, n);
        text = csrc_func_text(fn);
        calls = pyre_findall(rr_ident_call_re(), text, 0, PYRE_END);
        for (size_t i = 0; i < calls.n; i++)
            if (has_func(funcs, calls.v[i])) VEC_PUSH(&todo, calc_sym(calls.v[i]));
        pyre_findall_free(&calls);
        free(text);
        if (code_timing_local_tables(fn, &tabs) == CT_OK) { /* any refusal adds no entries (the Python's except Exception) */
            size_t it = 0;
            const char *tname;
            SmapVal tv;
            while (smap_next(tabs, &it, &tname, &tv)) {
                const StrList *entries = tv.p;
                for (size_t i = 0; i < entries->n; i++)
                    if (has_func(funcs, entries->v[i])) VEC_PUSH(&todo, calc_sym(entries->v[i]));
            }
        } else {
            code_timing_err_clear();
        }
    }
    VEC_FREE(&todo);
    smap_set(memo, name, smap_val_p(out));
    return out;
}

void rr_reach_memo_free(StrMap *memo)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(memo, &it, &k, &v)) calc_set_free(v.p);
    smap_free(memo);
}

CalcSet *routine_run_reach_of(const StrMap *funcs, const char *name)
{
    StrMap memo;
    CalcSet *out;
    smap_init(&memo);
    out = calc_set_copy(rr_reach(funcs, name, &memo));
    rr_reach_memo_free(&memo);
    return out;
}

/* ---- _shot_src ---- */

static bool rr_ident_ch(char c) { return c == '_' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

/* A one-parameter statement macro, "#define NAME( p ) { ... }" (backslash lines allowed), expanded in place at each
 * "NAME( arg ) ;" call, as the C preprocessor does. It takes ownership of text and returns the expanded text (the same
 * pointer when nothing applies). The define lines become blanks and the expansion stays on the
 * call's line, so the line numbers of the routines do not move. Nothing is changed unless the define has exactly that
 * shape. */
char *routine_run_expand_stmt_macro(char *text, const char *macro)
{
    size_t mlen = strlen(macro);
    char *def = NULL;
    for (char *p = text; (p = strstr(p, "#define")) != NULL; p += 7) {
        char *q = p + 7;
        while (*q == ' ' || *q == '\t') q++;
        if (!strncmp(q, macro, mlen) && !rr_ident_ch(q[mlen])) { def = p; break; }
    }
    if (!def) return text;
    char *q = def + 7;
    while (*q == ' ' || *q == '\t') q++;
    q += mlen;
    while (*q == ' ' || *q == '\t') q++;
    if (*q != '(') return text;
    q++;
    while (*q == ' ' || *q == '\t') q++;
    char *ps = q;
    while (rr_ident_ch(*q)) q++;
    size_t plen = (size_t)(q - ps);
    if (!plen) return text;
    char *param = util_xstrndup(ps, plen);
    while (*q == ' ' || *q == '\t') q++;
    if (*q != ')') { free(param); return text; }
    q++;
    StrBuf body;
    sb_init(&body);
    char *end = q;
    while (*end && !(*end == '\n' && (end == q || end[-1] != '\\'))) {
        if (*end == '\\' && end[1] == '\n') { sb_putc(&body, ' '); end += 2; continue; }
        if (*end == '\\' && end[1] == '\r' && end[2] == '\n') { sb_putc(&body, ' '); end += 3; continue; }
        if (*end != '\r') sb_putc(&body, *end == '\t' ? ' ' : *end);
        end++;
    }
    size_t b0 = 0, b1 = body.len;
    while (b0 < b1 && body.s[b0] == ' ') b0++;
    while (b1 > b0 && body.s[b1 - 1] == ' ') b1--;
    if (b1 - b0 < 2 || body.s[b0] != '{' || body.s[b1 - 1] != '}') { sb_free(&body); free(param); return text; }
    char *btxt = util_xstrndup(body.s + b0, b1 - b0);
    sb_free(&body);

    StrBuf out;
    sb_init(&out);
    for (char *p = text; *p;) {
        if (p == def) {
            for (; p < end; p++) sb_putc(&out, *p == '\n' ? '\n' : ' ');
            continue;
        }
        if (!strncmp(p, macro, mlen) && !rr_ident_ch(p[mlen]) && (p == text || !rr_ident_ch(p[-1]))) {
            char *c = p + mlen;
            while (*c == ' ' || *c == '\t') c++;
            if (*c == '(') {
                int depth = 0;
                char *a0 = c + 1, *a1 = NULL;
                for (char *s = c; *s; s++) {
                    if (*s == '(') depth++;
                    else if (*s == ')' && --depth == 0) { a1 = s; break; }
                }
                if (a1) {
                    char *arg = util_xstrndup(a0, (size_t)(a1 - a0));
                    size_t s0 = 0, s1 = strlen(arg);
                    while (s0 < s1 && (arg[s0] == ' ' || arg[s0] == '\t')) s0++;
                    while (s1 > s0 && (arg[s1 - 1] == ' ' || arg[s1 - 1] == '\t')) s1--;
                    bool simple = s1 > s0;
                    for (size_t i = s0; i < s1; i++) if (!rr_ident_ch(arg[i])) simple = false;
                    if (simple) {
                        for (char *b = btxt; *b;) {
                            if (!strncmp(b, param, plen) && !rr_ident_ch(b[plen]) && (b == btxt || !rr_ident_ch(b[-1]))) {
                                sb_putn(&out, arg + s0, s1 - s0);
                                b += plen;
                            } else sb_putc(&out, *b++);
                        }
                        char *after = a1 + 1;
                        while (*after == ' ' || *after == '\t') after++;
                        if (*after == ';') after++;
                        free(arg);
                        p = after;
                        continue;
                    }
                    free(arg);
                }
            }
        }
        sb_putc(&out, *p++);
    }
    free(btxt);
    free(param);
    free(text);
    return sb_take(&out);
}

/* A shot file's copy macros, "#define SHLxx_yy_COPY( ew, mw )" or PLSxx_yy_COPY (shl28_00.c:23-33, shl05_03.c:9-21,
 * pls37_00.c:108-119, ...): statement lists without braces that copy the master's display fields onto the part
 * (CHAR_PART_COPY first). Each call "NAME( args ) ;" whose arguments are reads (an identifier, or one followed by
 * ->members: ew->master_w) becomes "{ body with the arguments ; }" on the call's own line, as the C preprocessor does
 * (an argument that is a read gives the same value each time it is repeated). The define lines become blanks, so the
 * routines' line numbers do not move. A define of another shape, or a call with another argument shape, is left as it
 * is. Takes ownership of text. */
static bool rr_copy_macro_name(const char *s, size_t n)
{
    if (n != 13 || (strncmp(s, "SHL", 3) && strncmp(s, "PLS", 3))) return false;
    for (int i = 3; i < 5; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'A' && s[i] <= 'F'))) return false;
    return s[5] == '_' && s[6] >= '0' && s[6] <= '9' && s[7] >= '0' && s[7] <= '9' && !strncmp(s + 8, "_COPY", 5);
}

/* A read argument: an identifier with optional ->member links, spaces around. Returns its end, or NULL. */
static const char *rr_read_arg(const char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    const char *a = s;
    while (rr_ident_ch(*s)) s++;
    if (s == a) return NULL;
    for (;;) {
        const char *t = s;
        while (*t == ' ' || *t == '\t') t++;
        if (t[0] != '-' || t[1] != '>') break;
        t += 2;
        while (*t == ' ' || *t == '\t') t++;
        const char *b = t;
        while (rr_ident_ch(*t)) t++;
        if (t == b) return NULL;
        s = t;
    }
    while (*s == ' ' || *s == '\t') s++;
    return s;
}

static char *rr_expand_copy_one(char *text, char *def, const char *name, size_t mlen)
{
    char *q = def + 7;
    while (*q == ' ' || *q == '\t') q++;
    q += mlen;
    while (*q == ' ' || *q == '\t') q++;
    if (*q != '(') return text;
    q++;
    char *params[3] = {NULL, NULL, NULL};
    int count = 0;
    for (;;) {
        while (*q == ' ' || *q == '\t') q++;
        char *ps = q;
        while (rr_ident_ch(*q)) q++;
        if (q == ps || count == 3) { for (int j = 0; j < count; j++) free(params[j]); return text; }
        params[count++] = util_xstrndup(ps, (size_t)(q - ps));
        while (*q == ' ' || *q == '\t') q++;
        if (*q == ',') { q++; continue; }
        if (*q == ')') { q++; break; }
        for (int j = 0; j < count; j++) free(params[j]);
        return text;
    }
    StrBuf body;
    sb_init(&body);
    char *end = q;
    while (*end && !(*end == '\n' && (end == q || end[-1] != '\\'))) {
        if (*end == '\\' && end[1] == '\n') { sb_putc(&body, ' '); end += 2; continue; }
        if (*end == '\\' && end[1] == '\r' && end[2] == '\n') { sb_putc(&body, ' '); end += 3; continue; }
        if (*end != '\r') sb_putc(&body, *end == '\t' ? ' ' : *end);
        end++;
    }
    char *btxt = sb_take(&body);
    size_t plen[3] = {0};
    for (int j = 0; j < count; j++) plen[j] = strlen(params[j]);
    StrBuf out;
    sb_init(&out);
    for (char *p = text; *p;) {
        if (p == def) {
            for (; p < end; p++) sb_putc(&out, *p == '\n' ? '\n' : ' ');
            continue;
        }
        if (!strncmp(p, name, mlen) && !rr_ident_ch(p[mlen]) && (p == text || !rr_ident_ch(p[-1]))) {
            const char *c = p + mlen;
            while (*c == ' ' || *c == '\t') c++;
            if (*c == '(') {
                const char *a[3] = {NULL}, *ae[3] = {NULL};
                const char *s = c + 1;
                bool good = true;
                for (int ai = 0; ai < count && good; ai++) {
                    const char *e = rr_read_arg(s);
                    if (!e || *e != (ai + 1 < count ? ',' : ')')) { good = false; break; }
                    a[ai] = s;
                    ae[ai] = e;
                    s = e + 1;
                }
                const char *after = s;
                while (*after == ' ' || *after == '\t') after++;
                if (good && *after == ';') {
                    sb_putn(&out, "{ ", 2);
                    for (char *b = btxt; *b;) {
                        bool replaced = false;
                        for (int j = 0; j < count; j++) {
                            if (!strncmp(b, params[j], plen[j]) && !rr_ident_ch(b[plen[j]]) &&
                                (b == btxt || !rr_ident_ch(b[-1]))) {
                                sb_putn(&out, a[j], (size_t)(ae[j] - a[j]));
                                b += plen[j];
                                replaced = true;
                                break;
                            }
                        }
                        if (!replaced) sb_putc(&out, *b++);
                    }
                    sb_putn(&out, " ; }", 4);
                    p = (char *)after + 1;
                    continue;
                }
            }
        }
        sb_putc(&out, *p++);
    }
    free(btxt);
    for (int j = 0; j < count; j++) free(params[j]);
    free(text);
    return sb_take(&out);
}

static char *rr_expand_copy_macros(char *text)
{
    for (size_t at = 0;;) {
        char *p = strstr(text + at, "#define");
        if (!p) break;
        size_t off = (size_t)(p - text);
        char *q = p + 7;
        while (*q == ' ' || *q == '\t') q++;
        char *n = q;
        while (rr_ident_ch(*q)) q++;
        if (rr_copy_macro_name(n, (size_t)(q - n))) {
            char name[16];
            memcpy(name, n, 13);
            name[13] = 0;
            text = rr_expand_copy_one(text, text + off, name, 13);
        }
        at = off + 7;
    }
    return text;
}

/* A two- or three-parameter statement-list macro (not wrapped in braces), expanded at call sites whose
 * arguments are plain identifiers: shl30_03.c:27-37 SHL30_03_PART_SET( d, s ). The definition's
 * lines are blanked so later line numbers stay the same; a call with any other argument shape is left
 * untouched (and the effect then fails as before). */
static char *rr_expand_stmts_macro(char *text, const char *macro, int count)
{
    size_t mlen = strlen(macro);
    char *def = NULL;
    for (char *p = text; (p = strstr(p, "#define")) != NULL; p += 7) {
        char *q = p + 7;
        while (*q == ' ' || *q == '\t') q++;
        if (!strncmp(q, macro, mlen) && !rr_ident_ch(q[mlen])) { def = p; break; }
    }
    if (!def) return text;
    char *q = def + 7;
    while (*q == ' ' || *q == '\t') q++;
    q += mlen;
    while (*q == ' ' || *q == '\t') q++;
    if (*q != '(') return text;
    q++;
    char *params[3] = {NULL};
    for (int pi = 0; pi < count; pi++) {
        while (*q == ' ' || *q == '\t') q++;
        char *ps = q;
        while (rr_ident_ch(*q)) q++;
        if (q == ps) { for (int j = 0; j < count; j++) free(params[j]); return text; }
        params[pi] = util_xstrndup(ps, (size_t)(q - ps));
        while (*q == ' ' || *q == '\t') q++;
        if (*q != (pi + 1 < count ? ',' : ')')) { for (int j = 0; j < count; j++) free(params[j]); return text; }
        q++;
    }
    StrBuf body;
    sb_init(&body);
    char *end = q;
    while (*end && !(*end == '\n' && (end == q || end[-1] != '\\'))) {
        if (*end == '\\' && end[1] == '\n') { sb_putc(&body, ' '); end += 2; continue; }
        if (*end == '\\' && end[1] == '\r' && end[2] == '\n') { sb_putc(&body, ' '); end += 3; continue; }
        if (*end != '\r') sb_putc(&body, *end == '\t' ? ' ' : *end);
        end++;
    }
    char *btxt = sb_take(&body);
    size_t plen[3] = {0}; for (int j = 0; j < count; j++) plen[j] = strlen(params[j]);
    StrBuf out;
    sb_init(&out);
    for (char *p = text; *p;) {
        if (p == def) {
            for (; p < end; p++) sb_putc(&out, *p == '\n' ? '\n' : ' ');
            continue;
        }
        if (!strncmp(p, macro, mlen) && !rr_ident_ch(p[mlen]) && (p == text || !rr_ident_ch(p[-1]))) {
            char *c = p + mlen;
            while (*c == ' ' || *c == '\t') c++;
            if (*c == '(') {
                char *a[3] = {NULL};
                size_t alen[3] = {0};
                char *s = c + 1;
                bool good = true;
                for (int ai = 0; ai < count && good; ai++) {
                    while (*s == ' ' || *s == '\t') s++;
                    char *as = s;
                    /* shl36_04.c root/part creation passes the already
                     * held player through this exact overlay expression.
                     * Its evaluation is a read, just like a plain id. */
                    const char *soul_owner = "SHL36_04_LW( gw )->pl_w";
                    if (ai == 1 && !strcmp(macro,"SHL36_04_PART_SET") &&
                        !strncmp(s,soul_owner,strlen(soul_owner))) s += strlen(soul_owner);
                    else while (rr_ident_ch(*s)) s++;
                    a[ai] = as;
                    alen[ai] = (size_t)(s - as);
                    while (*s == ' ' || *s == '\t') s++;
                    if (!alen[ai] || *s != (ai + 1 < count ? ',' : ')')) good = false;
                    else s++;
                }
                if (good) {
                    for (char *b = btxt; *b;) {
                        bool replaced = false;
                        for (int j = 0; j < count; j++) {
                            if (!strncmp(b, params[j], plen[j]) && !rr_ident_ch(b[plen[j]]) && (b == btxt || !rr_ident_ch(b[-1]))) {
                                sb_putn(&out, a[j], alen[j]);
                                b += plen[j];
                                replaced = true;
                                break;
                            }
                        }
                        if (!replaced) sb_putc(&out, *b++);
                    }
                    while (*s == ' ' || *s == '\t') s++;
                    if (*s == ';') s++;
                    sb_putc(&out, ';');
                    p = s;
                    continue;
                }
            }
        }
        sb_putc(&out, *p++);
    }
    free(btxt);
    for (int j = 0; j < count; j++) free(params[j]);
    free(text);
    return sb_take(&out);
}

char *routine_run_expand_stmts2_macro(char *text, const char *macro)
{
    return rr_expand_stmts_macro(text, macro, 2);
}

/* The other function-like macros a shot file defines for itself, expanded at their calls as the C preprocessor does
 * (C99 6.10.3: each parameter replaced by the argument's text): an expression macro (src/pls1f_00.c:66-67
 * PLS1F_00_ELEM0, src/shl13_00.c:8 DEG_ANG, src/pls10_05.c:17 PLS10_05_ANG) becomes "( body )" in place; a statement
 * macro (src/shl22_00.c:28-32 SHL22_00_FLY, src/pls10_00.c:24-27 PLS10_00_POS, src/shl14_00.c:21-22 SHL14_00_MOVE,
 * src/pls10_03.c:13 PLS10_03_SAVE) becomes "{ body ; }" in place of "NAME( args ) ;". A macro that is a pointer cast
 * of a work field (`( ( T * )&( w )->obj_mtx )`, `( *( T ** )&( w )->ef_w )`, src/shl36_00.c:24 SHL36_00_HEAD) stays a
 * call: the run models those as views of the work. So does a body with # or ##, and a statement macro called where no
 * ";" follows. The define lines are blanked and the newlines of a call that spans lines follow its expansion, so the
 * routines' line numbers do not move. */
typedef struct RrFileMacro {
    char *name, *body;
    char *params[6];
    int count;
    bool stmt;
} RrFileMacro;

/* The end of a call's argument list from just after "(": the arguments' starts and ends at depth 0 commas. */
static const char *rr_macro_args(const char *s, const char **as, const char **ae, int max, int *n)
{
    int depth = 0;
    *n = 0;
    as[0] = s;
    for (; *s; s++) {
        if (*s == '(' || *s == '[' || *s == '{') depth++;
        else if ((*s == ')' || *s == ']' || *s == '}') && depth) depth--;
        else if (*s == ')' || (*s == ',' && !depth)) {
            if (*n >= max) return NULL;
            ae[(*n)++] = s;
            if (*s == ')') return s + 1;
            as[*n] = s + 1;
        } else if (*s == '"' || *s == '\'') return NULL;
    }
    return NULL;
}

static bool rr_macro_is_view(const char *body)
{
    /* ( ( T * ... or ( *( T ** ... : a pointer cast, which the run reads as a view; except a work pointer a field keeps,
     * ( ( PLAYER_WORK * )( w )->work3 ) (src/shl36_00.c:24,64 SHL36_00_HEAD), which is the value the field holds */
    PyReMatch *mm = pyre_search(pyre_cached("^\\s*\\(\\s*\\*?\\s*\\(\\s*\\w+\\s*\\*", 0), body, 0, PYRE_END);
    PyReMatch *wk = pyre_search(pyre_cached("^\\s*\\(\\s*\\(\\s*PLAYER_WORK\\s*\\*\\s*\\)\\s*\\(\\s*\\w+\\s*\\)\\s*->\\s*\\w+\\s*\\)\\s*$", 0),
                                body, 0, PYRE_END);
    bool view = mm && !wk;
    if (mm) pyre_match_free(mm);
    if (wk) pyre_match_free(wk);
    return view;
}

static char *rr_expand_file_macros(char *text)
{
    VEC(RrFileMacro) macs = {0};
    StrBuf out;
    /* the macros, with their define lines blanked */
    for (char *p = text; (p = strstr(p, "#define")) != NULL; p += 7) {
        char *q = p + 7, *nm, *end;
        RrFileMacro mac = {0};
        bool ok = true;
        if (p != text && p[-1] != '\n' && p[-1] != ' ' && p[-1] != '\t') continue;
        while (*q == ' ' || *q == '\t') q++;
        nm = q;
        while (rr_ident_ch(*q)) q++;
        if (q == nm || *q != '(') continue; /* object-like, or not a define C reads as function-like */
        q++;
        for (;;) {
            char *ps;
            while (*q == ' ' || *q == '\t') q++;
            ps = q;
            while (rr_ident_ch(*q)) q++;
            if (q == ps || mac.count == 6) { ok = false; break; }
            mac.params[mac.count++] = util_xstrndup(ps, (size_t)(q - ps));
            while (*q == ' ' || *q == '\t') q++;
            if (*q == ',') { q++; continue; }
            if (*q == ')') { q++; break; }
            ok = false;
            break;
        }
        StrBuf body;
        sb_init(&body);
        end = q;
        while (*end && *end != '\n') {
            if (*end == '\\' && end[1] == '\n') { sb_putc(&body, ' '); end += 2; continue; }
            if (*end == '\\' && end[1] == '\r' && end[2] == '\n') { sb_putc(&body, ' '); end += 3; continue; }
            if (*end != '\r') sb_putc(&body, *end == '\t' ? ' ' : *end);
            end++;
        }
        mac.body = sb_take(&body);
        mac.name = util_xstrndup(nm, (size_t)(strlen(nm) - strlen(strchr(nm, '('))));
        if (ok && (strchr(mac.body, '#') || rr_macro_is_view(mac.body))) ok = false;
        if (ok) {
            const char *b = mac.body;
            while (*b == ' ') b++;
            mac.stmt = strchr(mac.body, ';') || *b == '{' || (!strncmp(b, "if", 2) && !rr_ident_ch(b[2]));
            for (char *c = p; c < end; c++)
                if (*c != '\n') *c = ' ';
            VEC_PUSH(&macs, mac);
        } else {
            for (int j = 0; j < mac.count; j++) free(mac.params[j]);
            free(mac.body);
            free(mac.name);
        }
    }
    if (!macs.n) return text;
    /* the calls; a body that calls another of the file's macros is expanded on the next pass */
    for (int pass = 0; pass < 4; pass++) {
        bool changed = false;
        sb_init(&out);
        for (char *p = text; *p;) {
            const RrFileMacro *hit = NULL;
            if (rr_ident_ch(*p) && (p == text || !rr_ident_ch(p[-1])))
                for (size_t i = 0; i < macs.n && !hit; i++) {
                    size_t ml = strlen(macs.v[i].name);
                    if (!strncmp(p, macs.v[i].name, ml) && !rr_ident_ch(p[ml])) hit = &macs.v[i];
                }
            if (!hit) { sb_putc(&out, *p++); continue; }
            const char *c = p + strlen(hit->name), *as[6], *ae[6], *after;
            int n = 0, lines = 0;
            while (*c == ' ' || *c == '\t') c++;
            after = *c == '(' ? rr_macro_args(c + 1, as, ae, 6, &n) : NULL;
            if (after && n == 1 && hit->count == 1 && ae[0] == as[0]) after = NULL;
            if (after && n != hit->count) after = NULL;
            if (after && hit->stmt) {
                while (*after == ' ' || *after == '\t') after++;
                if (*after != ';') after = NULL;
                else after++;
            }
            if (!after) {
                size_t ml = strlen(hit->name);
                sb_putn(&out, p, ml);
                p += ml;
                continue;
            }
            for (const char *t = p; t < after; t++) lines += *t == '\n';
            sb_putn(&out, hit->stmt ? "{ " : "( ", 2);
            for (const char *b = hit->body; *b;) {
                bool replaced = false;
                if (rr_ident_ch(*b) && (b == hit->body || !rr_ident_ch(b[-1])))
                    for (int j = 0; j < hit->count; j++) {
                        size_t pl = strlen(hit->params[j]);
                        if (!strncmp(b, hit->params[j], pl) && !rr_ident_ch(b[pl])) {
                            for (const char *t = as[j]; t < ae[j]; t++) sb_putc(&out, *t == '\n' || *t == '\r' ? ' ' : *t);
                            b += pl;
                            replaced = true;
                            break;
                        }
                    }
                if (!replaced) sb_putc(&out, *b++);
            }
            sb_putn(&out, hit->stmt ? " ; }" : " )", hit->stmt ? 4 : 2);
            while (lines--) sb_putc(&out, '\n');
            p = (char *)after;
            changed = true;
        }
        free(text);
        text = sb_take(&out);
        if (!changed) break;
    }
    for (size_t i = 0; i < macs.n; i++) {
        for (int j = 0; j < macs.v[i].count; j++) free(macs.v[i].params[j]);
        free(macs.v[i].body);
        free(macs.v[i].name);
    }
    VEC_FREE(&macs);
    return text;
}

/* ---- the shot files of a run on a staged source root ---- */

static char *shot_root;     /* NULL: calc_root() */
static StrMap shot_keys;    /* stem -> its key under shot_root (computed once per root) */
static bool shot_keys_init;

static void shot_keys_clear(void)
{
    if (!shot_keys_init) return;
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&shot_keys, &it, &k, &v)) free(v.p);
    smap_free(&shot_keys);
    shot_keys_init = false;
}

char *routine_run_shot_root_swap(const char *root)
{
    char *old = shot_root;
    shot_root = root && strcmp(root, calc_root()) ? util_xstrdup(root) : NULL;
    shot_keys_clear();
    return old;
}

void routine_run_shot_root_restore(char *old)
{
    free(shot_root);
    shot_root = old;
    shot_keys_clear();
}

const char *routine_run_shot_file_root(const char *stem, const char **key)
{
    *key = stem;
    if (!shot_root) return calc_root();
    if (!shot_keys_init) {
        smap_init(&shot_keys);
        shot_keys_init = true;
    }
    SmapVal v;
    if (!smap_get(&shot_keys, stem, &v)) {
        char rel[96];
        snprintf(rel, sizeof rel, "src/%s.c", stem);
        char *path = util_path_join(shot_root, rel), *k = NULL;
        size_t n = 0;
        unsigned char *bytes = util_read_bytes(path, &n);
        free(path);
        if (bytes) { /* the stem and the file's hash: an edited copy is parsed once per content */
            char hex[65];
            sha256_hex_of(bytes, n, hex);
            k = util_xmalloc(strlen(stem) + 67);
            sprintf(k, "%s\x1f%s", stem, hex);
            free(bytes);
        }
        v = smap_val_p(k);
        smap_set(&shot_keys, stem, v);
    }
    if (!v.p) return calc_root(); /* not in the staged root */
    *key = v.p;
    return shot_root;
}

const RrShotSrc *routine_run_shot_src(const char *stem)
{
    static StrMap cache;
    static bool init;
    static StrMap empty;
    SmapVal v;
    RrShotSrc *src;
    char *text;
    size_t it = 0;
    const char *name;
    SmapVal fv;
    if (!init) {
        smap_init(&cache);
        smap_init(&empty);
        init = true;
    }
    const char *key;
    const char *root = routine_run_shot_file_root(stem, &key);
    if (smap_get(&cache, key, &v)) {
        char rel[96];
        snprintf(rel, sizeof rel, "src/%s.c", stem);
        input_log_note_join(root, rel);
        return v.p;
    }
    if (root == calc_root()) {
        text = read_src_stripped(stem);
    } else {
        char rel[96];
        snprintf(rel, sizeof rel, "src/%s.c", stem);
        char *path = util_path_join(root, rel), *raw = util_read_text(path);
        free(path);
        text = raw ? csrc_strip_comments(raw) : NULL;
        free(raw);
    }
    if (!text) {
        smap_set(&cache, key, smap_val_p(NULL));
        return NULL;
    }
    /* shl14_02.c:17-18: the shot's move step is a statement macro, not a routine. */
    if (!strcmp(stem, "shl14_02")) text = routine_run_expand_stmt_macro(text, "SHL14_02_MOVE");
    /* shl14_01.c:21-23: Tenchi Tsuukan's staff move step is the same kind of statement macro. */
    if (!strcmp(stem, "shl14_01")) text = routine_run_expand_stmt_macro(text, "SHL14_01_MOVE");
    if (!strcmp(stem, "shl30_03")) text = routine_run_expand_stmts2_macro(text, "SHL30_03_PART_SET");
    if (!strcmp(stem, "shl36_04")) text = routine_run_expand_stmts2_macro(text, "SHL36_04_PART_SET");
    /* The copy macros of every shot file (shl28_00.c:23-33, shl05_03.c:9-21, pls37_00.c:108-119, ...). */
    text = rr_expand_copy_macros(text);
    if (!strcmp(stem, "shl30_01")) text = rr_expand_stmts_macro(text, "SHL30_01_CHAR_SET", 3);
    text = rr_expand_file_macros(text);
    src = util_xmalloc(sizeof *src);
    src->funcs = csrc_parse_functions(text);
    smap_init(&src->tabs);
    while (smap_next(&src->funcs, &it, &name, &fv)) {
        const StrMap *tabs;
        StrMap *copy = util_xmalloc(sizeof *copy);
        size_t ti = 0;
        const char *tname;
        SmapVal tv;
        if (code_timing_local_tables(fv.p, &tabs) != CT_OK) { /* a table the reader cannot parse adds no entries */
            code_timing_err_clear();
            tabs = &empty;
        }
        smap_init(copy);
        while (smap_next(tabs, &ti, &tname, &tv)) {
            const StrList *rows = tv.p;
            StrList *l = util_xcalloc(1, sizeof *l);
            for (size_t i = 0; i < rows->n; i++) strlist_push(l, rows->v[i]);
            smap_set(copy, tname, smap_val_p(l));
        }
        smap_set(&src->tabs, name, smap_val_p(copy));
    }
    free(text);
    smap_set(&cache, key, smap_val_p(src));
    return src;
}

/* ---- _line_guards, _on_hit ---- */

CGuards rr_line_guards(const CFunc *fn, int64_t ln, const char *text)
{
    CGuards g = csrc_enclosing_guards(fn, ln);
    PyReMatch *m = pyre_match(pyre_cached("\\s*(?:else\\s+)?if\\s*\\(", 0), text, 0, PYRE_END);
    if (m) {
        int64_t start = pyre_m_end(m, 0);
        int64_t end = csrc_balanced_paren(text, start - 1);
        if (end > 0) {
            char *inner = util_xstrndup(text + start, (size_t)(end - start));
            CGuard x = {util_py_strip(inner), true};
            free(inner);
            VEC_PUSH(&g, x);
        }
        pyre_match_free(m);
    }
    return g;
}

bool rr_on_hit(const CGuards *guards)
{
    for (size_t i = 0; i < guards->n; i++) {
        if (guards->v[i].truth) {
            PyReMatch *m = pyre_match(rr_hit_test_re(), guards->v[i].cond, 0, PYRE_END);
            if (m) {
                pyre_match_free(m);
                return true;
            }
        }
    }
    return false;
}

static bool line_on_hit(const CFunc *fn, int64_t ln, const char *text)
{
    CGuards g = rr_line_guards(fn, ln, text);
    bool hit = rr_on_hit(&g);
    csrc_guards_free(&g);
    return hit;
}

/* ---- shot_master_writes ---- */

typedef struct { CalcSym caller; int64_t ln; const char *text; } CallSite;
typedef VEC(CallSite) CallSites;
typedef VEC(int64_t) I64Vec;
typedef VEC(CalcSym) SymVec;

static bool i64_has(const I64Vec *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

static int cmp_i64(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return x < y ? -1 : x > y;
}

static bool sym_in(const SymVec *v, CalcSym x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

static void callers_free(StrMap *callers)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(callers, &it, &k, &v)) {
        CallSites *c = v.p;
        VEC_FREE(c);
        free(c);
    }
    smap_free(callers);
}

static void out_append(StrMap *out, CalcSym key, const char *item)
{
    SmapVal v;
    StrList *l;
    if (smap_get(out, key, &v)) {
        l = v.p;
    } else {
        l = util_xcalloc(1, sizeof *l);
        smap_set(out, key, smap_val_p(l));
    }
    strlist_push(l, item);
}

void routine_run_shot_writes_free(StrMap *w)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    if (!w) return;
    while (smap_next(w, &it, &k, &v)) {
        strlist_free(v.p);
        free(v.p);
    }
    smap_free(w);
    free(w);
}

static StrMap *new_writes(void)
{
    StrMap *out = util_xmalloc(sizeof *out);
    smap_init(out);
    return out;
}

static StrMap *shot_master_writes(const char *stem, bool has_type, int64_t shot_type, CalcSet *seen)
{
    const RrShotSrc *src;
    const StrMap *funcs;
    StrMap *out;
    char *set_name;
    SymVec starts = {0};
    size_t nsets, it;
    const char *name;
    SmapVal fv;
    I64Vec types = {0};
    CalcSet *reached = NULL, *tabled = NULL, *hit_only;
    StrMap callers;
    bool changed;
    const char **order;
    size_t norder;
    StrBuf sb;

    if (calc_set_has(seen, calc_sym(stem))) return new_writes();
    calc_set_add(seen, calc_sym(stem));
    src = routine_run_shot_src(stem);
    if (!src) return new_writes();
    funcs = &src->funcs;
    sb_init(&sb);
    if (!strcmp(stem, "shl38_00")) sb_puts(&sb, "Shl38_set");
    else sb_printf(&sb, "%s_set", stem);
    set_name = sb_take(&sb);
    it = 0;
    while (smap_next(funcs, &it, &name, &fv))
        if (util_startswith(name, set_name)) VEC_PUSH(&starts, calc_sym(name));
    nsets = starts.n;
    for (size_t i = 0; i < nsets; i++) {
        char *text = csrc_func_text(get_func(funcs, starts.v[i]));
        PyReFindall wf = pyre_findall(rr_work_func_re(), text, 0, PYRE_END);
        for (size_t j = 0; j < wf.n; j++)
            if (has_func(funcs, wf.v[j])) VEC_PUSH(&starts, calc_sym(wf.v[j]));
        pyre_findall_free(&wf);
        free(text);
    }
    if (has_type) VEC_PUSH(&types, shot_type);
    smap_init(&callers);
    for (;;) {
        SymVec todo = {0};
        bool grown = false;
        calc_set_free(reached);
        calc_set_free(tabled);
        callers_free(&callers);
        smap_init(&callers);
        reached = calc_set_new();
        tabled = calc_set_new();
        for (size_t i = 0; i < starts.n; i++) VEC_PUSH(&todo, starts.v[i]);
        while (todo.n) {
            CalcSym n = todo.v[--todo.n];
            const CFunc *fn;
            SmapVal tv;
            char *fntext;
            size_t ti = 0;
            const char *tname;
            if (calc_set_has(reached, n) || !(fn = get_func(funcs, n))) continue;
            calc_set_add(reached, n);
            for (size_t li = 0; li < fn->lines.n; li++) {
                const char *text = fn->lines.v[li].text;
                PyReFindall calls = pyre_findall(rr_ident_call_re(), text, 0, PYRE_END);
                for (size_t j = 0; j < calls.n; j++) {
                    CalcSym c = calc_sym(calls.v[j]);
                    if (has_func(funcs, c) && c != n) {
                        SmapVal cv;
                        CallSites *cs;
                        CallSite site = {n, fn->lines.v[li].line, text};
                        if (smap_get(&callers, c, &cv)) {
                            cs = cv.p;
                        } else {
                            cs = util_xcalloc(1, sizeof *cs);
                            smap_set(&callers, c, smap_val_p(cs));
                        }
                        VEC_PUSH(cs, site);
                        VEC_PUSH(&todo, c);
                    }
                }
                pyre_findall_free(&calls);
                if (has_type) {
                    PyReIter *pi = pyre_finditer(rr_part_set_re(), text, 0, PYRE_END);
                    PyReMatch *pm;
                    while ((pm = pyre_iter_next(pi))) {
                        char *g = pyre_m_group(pm, 2);
                        int64_t t;
                        if (!util_py_int(g, 10, &t)) util_die("shot_master_writes: %s", g);
                        if (!i64_has(&types, t)) {
                            VEC_PUSH(&types, t);
                            grown = true;
                        }
                        free(g);
                        pyre_match_free(pm);
                    }
                    pyre_iter_free(pi);
                }
            }
            smap_get(&src->tabs, n, &tv);
            fntext = csrc_func_text(fn);
            while (smap_next(tv.p, &ti, &tname, &fv)) {
                const StrList *entries = fv.p;
                PyReMatch *tm = has_type ? pyre_search(rr_type_table_re(tname), fntext, 0, PYRE_END) : NULL;
                if (tm) {
                    int64_t *sorted = util_xmalloc((types.n + 1) * sizeof *sorted);
                    memcpy(sorted, types.v, types.n * sizeof *sorted);
                    qsort(sorted, types.n, sizeof *sorted, cmp_i64);
                    for (size_t j = 0; j < types.n; j++) {
                        int64_t t = sorted[j];
                        if (t >= 0 && (size_t)t < entries->n && has_func(funcs, entries->v[t])) {
                            calc_set_add(tabled, calc_sym(entries->v[t]));
                            VEC_PUSH(&todo, calc_sym(entries->v[t]));
                        }
                    }
                    free(sorted);
                    pyre_match_free(tm);
                } else {
                    for (size_t j = 0; j < entries->n; j++) {
                        if (has_func(funcs, entries->v[j])) {
                            calc_set_add(tabled, calc_sym(entries->v[j]));
                            VEC_PUSH(&todo, calc_sym(entries->v[j]));
                        }
                    }
                }
            }
            free(fntext);
        }
        VEC_FREE(&todo);
        if (!grown) break;
    }
    /* a routine runs only on a hit when every call of it is under a hit test or inside such a routine */
    hit_only = calc_set_new();
    changed = true;
    while (changed) {
        size_t ri = 0;
        CalcSym n;
        changed = false;
        while (calc_set_next(reached, &ri, &n)) {
            SmapVal cv;
            const CallSites *cs;
            bool all = true;
            if (calc_set_has(hit_only, n) || calc_set_has(tabled, n) || sym_in(&starts, n) || !smap_get(&callers, n, &cv)) continue;
            cs = cv.p;
            for (size_t j = 0; j < cs->n && all; j++)
                all = calc_set_has(hit_only, cs->v[j].caller) || line_on_hit(get_func(funcs, cs->v[j].caller), cs->v[j].ln, cs->v[j].text);
            if (all) {
                calc_set_add(hit_only, n);
                changed = true;
            }
        }
    }
    out = new_writes();
    order = sorted_set(reached, &norder);
    for (size_t oi = 0; oi < norder; oi++) {
        CalcSym n = order[oi];
        const CFunc *fn;
        char *fntext, *who;
        CalcSet *aliases;
        const char **anames;
        size_t na;
        PyReFindall fa;
        PyRe *wre;
        if (calc_set_has(hit_only, n)) continue;
        fn = get_func(funcs, n);
        fntext = csrc_func_text(fn);
        aliases = calc_set_new();
        calc_set_add(aliases, calc_sym("pl_w"));
        fa = pyre_findall(rr_alias_re(), fntext, 0, PYRE_END);
        for (size_t j = 0; j < fa.n; j++)
            if (strcmp(fa.v[j], "master_w") != 0) calc_set_add(aliases, calc_sym(fa.v[j]));
        pyre_findall_free(&fa);
        anames = sorted_set(aliases, &na);
        sb_init(&sb);
        sb_puts(&sb, "(?:\\w+\\s*->\\s*master_w|");
        for (size_t j = 0; j < na; j++) {
            char *esc = pyre_escape(anames[j]);
            if (j) sb_putc(&sb, '|');
            sb_puts(&sb, esc);
            free(esc);
        }
        sb_putc(&sb, ')');
        who = sb_take(&sb);
        sb_printf(&sb,
                  "\\b%s\\s*->\\s*([A-Za-z_][\\w.]*)\\s*(?:\\[[^\\]]*\\]\\s*)*(?:[-+*/%%&|^]|<<|>>)?=(?!=)"
                  "|(?:\\+\\+|--)\\s*%s\\s*->\\s*([A-Za-z_][\\w.]*)|\\b%s\\s*->\\s*([A-Za-z_][\\w.]*)\\s*(?:\\+\\+|--)",
                  who, who, who);
        wre = pyre_cached(sb.s, 0);
        sb_free(&sb);
        for (size_t li = 0; li < fn->lines.n; li++) {
            const char *text = fn->lines.v[li].text;
            int64_t ln = fn->lines.v[li].line;
            int on_hit = -1;
            PyReIter *wi = pyre_finditer(wre, text, 0, PYRE_END);
            PyReMatch *m;
            PyReFindall calls;
            while ((m = pyre_iter_next(wi))) {
                if (on_hit < 0) on_hit = line_on_hit(fn, ln, text) ? 1 : 0;
                if (!on_hit) {
                    char item[300];
                    snprintf(item, sizeof item, "%s.c:%lld", stem, (long long)ln);
                    out_append(out, first_group(m), item);
                }
                pyre_match_free(m);
            }
            pyre_iter_free(wi);
            calls = pyre_findall(rr_ident_call_re(), text, 0, PYRE_END);
            for (size_t j = 0; j < calls.n; j++) {
                const char *c = calls.v[j];
                PyReMatch *sm, *om;
                if (has_func(funcs, c)) continue;
                sm = pyre_match(rr_spawn_re(), c, 0, PYRE_END);
                if (!sm) continue;
                pyre_match_free(sm);
                om = pyre_match(pyre_cached("^((?:shl|pls)[0-9a-f]{2}_[0-9a-f]{2})", 0), c, 0, PYRE_END);
                if (om) {
                    char *other = pyre_m_group(om, 1);
                    if (strcmp(other, stem) != 0) {
                        StrMap *sub = shot_master_writes(other, false, 0, seen);
                        size_t si = 0;
                        const char *k;
                        SmapVal sv;
                        while (smap_next(sub, &si, &k, &sv)) {
                            const StrList *l = sv.p;
                            for (size_t x = 0; x < l->n; x++) out_append(out, k, l->v[x]); /* no list is empty */
                        }
                        routine_run_shot_writes_free(sub);
                    }
                    free(other);
                    pyre_match_free(om);
                }
            }
            pyre_findall_free(&calls);
        }
        free(who);
        free(anames);
        calc_set_free(aliases);
        free(fntext);
    }
    free(order);
    calc_set_free(hit_only);
    calc_set_free(reached);
    calc_set_free(tabled);
    callers_free(&callers);
    VEC_FREE(&starts);
    VEC_FREE(&types);
    free(set_name);
    return out;
}

StrMap *routine_run_shot_master_writes(const char *stem, bool has_type, int64_t shot_type)
{
    CalcSet *seen = calc_set_new();
    StrMap *out = shot_master_writes(stem, has_type, shot_type, seen);
    calc_set_free(seen);
    return out;
}

const StrMap *routine_run_shot_writes(const char *stem, bool has_type, int64_t shot_type)
{
    static StrMap reads; /* key -> InputLog *: what computing the entry read */
    static StrMap cache;
    static bool init;
    SmapVal v;
    StrBuf key;
    StrMap *w;
    InputLog *log;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    sb_init(&key);
    if (has_type) sb_printf(&key, "%s|%lld", stem, (long long)shot_type);
    else sb_printf(&key, "%s|None", stem);
    if (smap_get(&cache, key.s, &v)) {
        input_log_capture_replay(&reads, key.s);
        sb_free(&key);
        return v.p;
    }
    log = input_log_capture_begin();
    w = routine_run_shot_master_writes(stem, has_type, shot_type);
    input_log_capture_end(&reads, key.s, log);
    smap_set(&cache, key.s, smap_val_p(w));
    sb_free(&key);
    return w;
}

/* ---- _pure ---- */

bool rr_pure(const RrExpr *node)
{
    VEC(const RrExpr *) stack = {0};
    bool pure = true;
    VEC_PUSH(&stack, node);
    while (stack.n && pure) {
        const RrExpr *x = stack.v[--stack.n];
        if (x->kind == RX_ASSIGN || x->kind == RX_PRE || x->kind == RX_POST || x->kind == RX_CALL) {
            pure = false;
            break;
        }
        /* the children in the tuple's order, the lists (a comma's items, a call's arguments) included as the Python
         * extends its stack with them; the order of the walk does not change the answer */
        if (x->a) VEC_PUSH(&stack, x->a);
        if (x->b) VEC_PUSH(&stack, x->b);
        if (x->c) VEC_PUSH(&stack, x->c);
        for (size_t i = 0; i < x->n; i++) VEC_PUSH(&stack, x->items[i]);
    }
    VEC_FREE(&stack);
    return pure;
}

/* ---- shot_type_of ---- */

bool routine_run_shot_type_of(const char *stem, const CalcVal *args, size_t n, int64_t *out)
{
    const RrShotSrc *src = routine_run_shot_src(stem);
    const CFunc *fn;
    char *name, *text, *param;
    PyReMatch *m;
    StrList params;
    StrBuf sb;
    bool ok = false;
    if (!src) return false;
    sb_init(&sb);
    sb_printf(&sb, "%s_set", stem);
    name = sb_take(&sb);
    fn = get_func(&src->funcs, name);
    free(name);
    if (!fn) return false;
    text = csrc_func_text(fn);
    m = pyre_search(rr_type_param_re(), text, 0, PYRE_END);
    if (!m) {
        free(text);
        return false;
    }
    param = pyre_m_group(m, 1);
    pyre_match_free(m);
    free(text);
    params = code_timing_params(fn);
    for (size_t i = 0; i < params.n; i++) {
        if (!strcmp(params.v[i], param)) {
            if (i < n && args[i].kind == CV_INT) {
                *out = args[i].u.i;
                ok = true;
            }
            break;
        }
    }
    strlist_free(&params);
    free(param);
    return ok;
}

/* ---- file_defines, engine_defs ---- */

static void add_defines(StrMap *out, const char *text)
{
    PyReIter *it = pyre_finditer(rr_define_re(), text, 0, PYRE_END);
    PyReMatch *m;
    while ((m = pyre_iter_next(it))) {
        char *k = pyre_m_group(m, 1);
        if (!smap_get(out, k, NULL)) smap_set(out, k, smap_val_p(pyre_m_group(m, 2)));
        free(k);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
}

StrMap routine_run_file_defines(const char *text)
{
    StrMap out;
    smap_init(&out);
    add_defines(&out, text);
    return out;
}

void routine_run_defines_free(StrMap *d)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(d, &it, &k, &v)) free(v.p);
    smap_free(d);
}

const StrMap *routine_run_engine_defs(void)
{
    static StrMap cache;
    static bool init;
    static const char *const headers[] = {"pl_def.h", "pl_work.h", "key.h", "char_tbl.h", "scr.h", "vs_sys.h"};
    char rel[64];
    for (size_t i = 0; i < sizeof headers / sizeof headers[0] && input_log_active(); i++) {
        snprintf(rel, sizeof rel, "include/%s", headers[i]); /* read once, but every call depends on them */
        input_log_note_join(calc_root(), rel);
    }
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    if (!smap_len(&cache)) {
        for (size_t i = 0; i < sizeof headers / sizeof headers[0]; i++) {
            char *text = read_stripped("include", headers[i]);
            if (!text) continue;
            add_defines(&cache, text);
            free(text);
        }
    }
    return &cache;
}
