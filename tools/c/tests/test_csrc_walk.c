/* Tests of csrc_walk.c (FunctionWalker and referenced_functions of tools/move_editor/csrc.py), with the loaders of
 * move_catalog_src.c. Two kinds of check:
 *   - Hand-written cases: each expected text came from running the Python FunctionWalker on the same input
 *     (handoff/py/walk_cases.py prints them). An event is written `kind:line:level.pk:value:group:name:args:tags`.
 *   - The Python tests that need only csrc, _src_from_text and _parse_defs: tests/test_catalog_forms.py (WalkerFormTests, the
 *     spawn and switch tests, SpTypeBranchStateTests, VariableCounterRowTests) and GuardedTableReadTests of test_movelists.py.
 * The sweep over src is `reader_dump --section walk` (lib/dump_walk.c). The replay of the real calls is the scratch program
 * handoff/walk_replay.c, which is untracked and not part of the build. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "move_catalog_src.h"
#include "test.h"
#include "util.h"

void suite_csrc_walk(void);

/* ---- helpers ---- */

static const CVer V2[] = {{0, 0}, {1, 0}};
static const CVer V1[] = {{0, 0}};

typedef struct {
    StrMap defs;
    StrMap tables; /* an integer table map for atck_tables, owned */
    char *tables_text;
} Fixture;

/* The defs the hand-written cases use. */
static void fixture_init(Fixture *f)
{
    smap_init(&f->defs);
    smap_set(&f->defs, "Char_Special", smap_val_i(21));
    smap_set(&f->defs, "SLASH", smap_val_i(3));
    smap_set(&f->defs, "SLASH2", smap_val_i(8));
    smap_set(&f->defs, "OTHER", smap_val_i(5));
    f->tables_text = csrc_strip_comments("static Uint8 tbl[] = { 53, 54, 58 } ;\n");
    f->tables = csrc_parse_int_tables(f->tables_text);
}

static void fixture_free(Fixture *f)
{
    smap_free(&f->defs);
    csrc_int_tables_free(&f->tables);
    free(f->tables_text);
}

static CWalkerOpts opts_for(const StrMap *defs, const CVer *vers, size_t n)
{
    CWalkerOpts o;
    memset(&o, 0, sizeof o);
    o.defs = defs;
    o.versions = vers;
    o.nversions = n;
    return o;
}

static void put_ints(StrBuf *sb, const int64_t *v, size_t n)
{
    for (size_t i = 0; i < n; i++) sb_printf(sb, "%s%lld", i ? "," : "", (long long)v[i]);
}

/* The text of the events, space separated. */
static char *fmt_events(const CEventVec *ev)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < ev->n; i++) {
        const CEvent *e = &ev->v[i];
        if (i) sb_putc(&sb, ' ');
        sb_printf(&sb, "%s:%lld:%d.%d:%lld:%lld:%s:", e->kind, (long long)e->line, e->ver.level, e->ver.pk, (long long)e->value,
                  (long long)e->group, e->name ? e->name : "");
        put_ints(&sb, e->args.v, e->args.n);
        sb_putc(&sb, ':');
        for (size_t t = 0; t < e->tag.n; t++) sb_printf(&sb, "%s%s=%lld", t ? "," : "", e->tag.v[t].name, (long long)e->tag.v[t].value);
    }
    return sb_take(&sb);
}

/* The "atck" and "char" events as `kind:line:level.pk:value`, space separated (the form tests). */
static char *fmt_kinds(const CEventVec *ev)
{
    StrBuf sb;
    sb_init(&sb);
    bool first = true;
    for (size_t i = 0; i < ev->n; i++) {
        const CEvent *e = &ev->v[i];
        if (strcmp(e->kind, "atck") && strcmp(e->kind, "char")) continue;
        sb_printf(&sb, "%s%s:%lld:%d.%d:%lld", first ? "" : " ", e->kind, (long long)e->line, e->ver.level, e->ver.pk, (long long)e->value);
        first = false;
    }
    return sb_take(&sb);
}

static void put_lines(StrBuf *sb, const CLineSet *s)
{
    if (!s) return;
    for (size_t i = 0; i < s->n; i++) sb_printf(sb, "%s%lld", i ? "," : "", (long long)s->v[i]);
}

/* The function `name` with `body` inside, read as _src_from_text reads it. */
static McSrc *src_of_body(const char *name, const char *param, const char *body)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "static void %s( PLAYER_WORK *%s )\n{\n%s}\n", name, param, body);
    char *text = sb_take(&sb);
    McSrc *src = move_catalog_src_from_text(text, NULL);
    free(text);
    return src;
}

static const CFunc *func_of(const McSrc *src, const char *name)
{
    SmapVal v;
    CHECK(smap_get(&src->funcs, name, &v));
    return (const CFunc *)v.p;
}

/* Walks `body` once. The result is the events, then " | live <lines>" when `live` is set. NULL (and *err set) when the walk raises. */
static char *walk_body(const char *body, const CWalkerOpts *o, const CVer *base, size_t nbase, bool live, const char **err)
{
    McSrc *src = src_of_body("g_init", "pl_w", body);
    const CFunc *fn = func_of(src, "g_init");
    CWalker *w = csrc_walker_new(o);
    CEventVec ev;
    memset(&ev, 0, sizeof ev);
    const char *e = NULL;
    char *out = NULL;
    if (csrc_walker_walk(w, fn, base, nbase, &ev, &e)) {
        char *s = fmt_events(&ev);
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, s);
        free(s);
        if (live) {
            sb_puts(&sb, " | live ");
            put_lines(&sb, csrc_walker_live(w, "g_init"));
        }
        out = sb_take(&sb);
        csrc_events_free(&ev);
    } else if (err) {
        *err = e;
    }
    csrc_walker_free(w);
    move_catalog_src_free(src);
    return out;
}

static void check_walk(int line, const char *body, const CWalkerOpts *o, const CVer *base, size_t nbase, bool live, const char *want)
{
    const char *err = NULL;
    char *got = walk_body(body, o, base, nbase, live, &err);
    if (!got) {
        test_check(__FILE__, line, 0, "the walk raised");
        printf("  raised %s\n", err ? err : "?");
        return;
    }
    test_check_str(__FILE__, line, got, want, "walk", "expected");
    free(got);
}
#define CHECK_WALK(body, o, live, want) check_walk(__LINE__, (body), (o), NULL, 0, (live), (want))

static char *replace_once(const char *s, const char *from, const char *to)
{
    const char *p = strstr(s, from);
    if (!p) util_die("replace_once: %s not found", from);
    StrBuf sb;
    sb_init(&sb);
    sb_putn(&sb, s, (size_t)(p - s));
    sb_puts(&sb, to);
    sb_puts(&sb, p + strlen(from));
    return sb_take(&sb);
}

/* ---- the scope cases of the brief ---- */

static const char IFELSE[] =
    "\tif( pl_w->atck_level == 0 ){\n\t\tpl_char_set( pl_w, Char_Special, 1 ) ;\n\t} else {\n\t\tpl_char_set( pl_w, Char_Special, 2 ) ;\n\t}\n"
    "\tpl_char_set( pl_w, Char_Special, 3 ) ;\n";

static void test_scopes(const Fixture *f)
{
    CWalkerOpts o = opts_for(&f->defs, V2, 2);
    CHECK_WALK(IFELSE, &o, true, "char:4:0.0:1:21::: char:6:1.0:2:21::: char:8:0.0:3:21::: char:8:1.0:3:21::: | live 3,4,6,8");
    /* base_allowed narrows the walk to the versions it names */
    const CVer base[] = {{1, 0}};
    check_walk(__LINE__, IFELSE, &o, base, 1, true, "char:6:1.0:2:21::: char:8:1.0:3:21::: | live 3,6,8");
    /* a condition the walk cannot decide runs both branches for both versions */
    char *unknown = replace_once(IFELSE, "pl_w->atck_level == 0", "pl_w->timer0");
    CHECK_WALK(unknown, &o, true,
               "char:4:0.0:1:21::: char:4:1.0:1:21::: char:6:0.0:2:21::: char:6:1.0:2:21::: char:8:0.0:3:21::: char:8:1.0:3:21::: | live 3,4,6,8");
    free(unknown);
    char *elseif = replace_once(IFELSE, "} else {", "} else if( pl_w->atck_level == 1 ){");
    CHECK_WALK(elseif, &o, true, "char:4:0.0:1:21::: char:6:1.0:2:21::: char:8:0.0:3:21::: char:8:1.0:3:21::: | live 3,4,5,6,8");
    free(elseif);
}

static void test_return(const Fixture *f)
{
    CWalkerOpts o = opts_for(&f->defs, V2, 2);
    static const char RET[] =
        "\tif( pl_w->atck_level == 1 ){\n\t\tpl_char_set( pl_w, Char_Special, 5 ) ;\n\t\treturn ;\n\t}\n"
        "\tpl_char_set( pl_w, Char_Special, 6 ) ;\n";
    CHECK_WALK(RET, &o, true, "char:4:1.0:5:21::: char:7:0.0:6:21::: | live 3,4,5,7");
    char *unknown = replace_once(RET, "pl_w->atck_level == 1", "pl_w->timer0");
    CHECK_WALK(unknown, &o, true, "char:4:0.0:5:21::: char:4:1.0:5:21::: char:7:0.0:6:21::: char:7:1.0:6:21::: | live 3,4,5,7");
    free(unknown);
}

static void test_stance_switch(const Fixture *f)
{
    static const char SW[] =
        "\tswitch( pl_w->pl_stance ){\n\tcase STANCE_AIR :\n\t\tpl_char_set( pl_w, Char_Special, 2 ) ;\n\t\treturn ;\n"
        "\tcase STANCE_STAND :\n\t\tpl_char_set( pl_w, Char_Special, 0 ) ;\n\t\tbreak ;\n\t}\n\tpl_char_set( pl_w, Char_Special, 9 ) ;\n";
    static const struct {
        const char *stance, *want;
    } cases[] = {
        {"air", "char:5:0.0:2:21::: | live 3,5,6"},
        {"ground", "char:8:0.0:0:21::: char:11:0.0:9:21::: | live 3,8,11"},
        {"crouch", "char:11:0.0:9:21::: | live 3,11"},
        {NULL, "char:5:0.0:2:21::: char:8:0.0:0:21::: char:11:0.0:9:21::: | live 3,4,5,6,7,8,9,11"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CWalkerOpts o = opts_for(&f->defs, V1, 1);
        o.stance = cases[i].stance;
        CHECK_WALK(SW, &o, true, cases[i].want);
    }
    /* the walker notes the functions whose switch it decided */
    McSrc *src = src_of_body("g_init", "pl_w", SW);
    for (int decided = 0; decided < 2; decided++) {
        CWalkerOpts o = opts_for(&f->defs, V1, 1);
        o.stance = decided ? "air" : NULL;
        CWalker *w = csrc_walker_new(&o);
        CEventVec ev;
        memset(&ev, 0, sizeof ev);
        const char *err = NULL;
        CHECK(csrc_walker_walk(w, func_of(src, "g_init"), NULL, 0, &ev, &err));
        CHECK_INT_EQ(w->switch_decided.n, decided ? 1 : 0);
        if (decided && w->switch_decided.n) CHECK_STR_EQ(w->switch_decided.v[0], "g_init");
        csrc_events_free(&ev);
        csrc_walker_free(w);
    }
    move_catalog_src_free(src);
}

static void test_ternary(const Fixture *f)
{
    static const char TERN[] = "\tpl_char_set( pl_w, Char_Special, pl_w->atck_level ? 8 : 9 ) ;\n";
    static const char TERN2[] = "\tpl_char_set( pl_w, Char_Special, pl_w->timer0 ? 8 : 9 ) ;\n";
    static const char TERN3[] = "\tpl_char_set( pl_w, Char_Special, pl_w->pl_stance == STANCE_AIR ? 16 : 14 ) ;\n";
    CWalkerOpts o = opts_for(&f->defs, V2, 2);
    /* a condition the version decides is read with or without ternary_targets */
    CHECK_WALK(TERN, &o, true, "char:3:0.0:9:21::: char:3:1.0:8:21::: | live 3");
    /* a condition it does not know gives no state, or both branches with ternary_targets */
    CHECK_WALK(TERN2, &o, true, " | live 3");
    o.ternary_targets = true;
    CHECK_WALK(TERN, &o, true, "char:3:0.0:9:21::: char:3:1.0:8:21::: | live 3");
    CHECK_WALK(TERN2, &o, true, "char:3:0.0:8:21::: char:3:0.0:9:21::: char:3:1.0:8:21::: char:3:1.0:9:21::: | live 3");
    /* a stance ternary picks its branch in a walk of one stance (judgement_move) */
    CWalkerOpts s = opts_for(&f->defs, V1, 1);
    s.stance = "air";
    CHECK_WALK(TERN3, &s, true, "char:3:0.0:16:21::: | live 3");
    s.stance = "ground";
    CHECK_WALK(TERN3, &s, true, "char:3:0.0:14:21::: | live 3");
    s.stance = NULL;
    CHECK_WALK(TERN3, &s, true, " | live 3");
}

static void test_spawn_and_timer(const Fixture *f)
{
    CWalkerOpts o = opts_for(&f->defs, V2, 2);
    CHECK_WALK("\tshl05_00_set( pl_w, 1, pl_w->atck_level ) ;\n", &o, true,
               "spawn:3:0.0:0:-1:shl05_00_set:1,0: spawn:3:1.0:0:-1:shl05_00_set:1,1: | live 3");
    /* a statement spawn keeps its event when an argument is unread; a condition spawn does not */
    CHECK_WALK("\tshl05_00_set( pl_w, height ) ;\n", &o, true, "spawn:3:0.0:0:-1:shl05_00_set:: spawn:3:1.0:0:-1:shl05_00_set:: | live 3");
    CHECK_WALK("\tif( shl05_00_set( pl_w, height ) ) f( ) ;\n", &o, true, " | live 3");
    CHECK_WALK("\tif( shl05_00_set( pl_w, pl_w->atck_level ) ) f( ) ;\n", &o, true,
               "spawn:3:0.0:0:-1:shl05_00_set:0: spawn:3:1.0:0:-1:shl05_00_set:1: | live 3");
    /* an argument the routine steps (`++ pl_w->timer0`) is not read: no shot */
    CHECK_WALK("\tpl_w->timer0 = 0 ;\n\tif( ++ pl_w->timer0 >= 4 ) return ;\n\tif( ew = shl04_01_set( pl_w, pl_w->timer0 ) ) f( ew ) ;\n", &o, true,
               "timer:3:0.0:0:-1:timer0:: timer:3:1.0:0:-1:timer0:: | live 3,4,5");
    /* the call in the condition runs in every walk (task 4.5b item 1) */
    CWalkerOpts g = opts_for(&f->defs, V1, 1);
    static const char COND[] = "\tif( shl05_00_set( pl_w, 0 ) ){\n\t\tpl_w->timer0 = 1 ;\n\t}\n";
    static const char COND_WANT[] = "spawn:3:0.0:0:-1:shl05_00_set:0: timer:4:0.0:1:-1:timer0:: | live 3,4";
    CHECK_WALK(COND, &g, true, COND_WANT);
    g.stance = "ground";
    CHECK_WALK(COND, &g, true, COND_WANT);
    StrMap start;
    smap_init(&start);
    smap_set(&start, "routine_2", smap_val_i(0));
    g.start = &start;
    CHECK_WALK(COND, &g, true, COND_WANT);
    smap_free(&start);

    /* timers */
    CHECK_WALK("\tpl_w->timer0 = 12 ;\n\tpl_w->timer1 = pl_w->atck_level + 4 ;\n\tcancel_timer = 3 ;\n", &o, true,
               "timer:3:0.0:12:-1:timer0:: timer:3:1.0:12:-1:timer0:: timer:4:0.0:4:-1:timer1:: timer:4:1.0:5:-1:timer1:: "
               "vercode:4:0.0:0:-1:timer1:: vercode:4:1.0:0:-1:timer1:: timer:5:0.0:3:-1:cancel_timer:: timer:5:1.0:3:-1:cancel_timer:: | live 3,4,5");
    /* the level the command check enters with replaces atck_level (the vercode event stays) */
    const CLevelEntry lm[] = {{{0, 0}, 2}, {{1, 0}, 1}};
    CWalkerOpts l = opts_for(&f->defs, V2, 2);
    l.level_map = lm;
    l.nlevel_map = 2;
    l.track_level = true;
    CHECK_WALK("\tpl_w->timer0 = pl_w->atck_level ;\n", &l, true,
               "timer:3:0.0:0:-1:timer0:: timer:3:1.0:1:-1:timer0:: vercode:3:0.0:0:-1:timer0:: vercode:3:1.0:0:-1:timer0:: | live 3");
}

/* ---- a jump-table dispatch, and referenced_functions ---- */

static const char JMP[] =
    "static void f0( PLAYER_WORK *pl_w )\n{\n\tpl_char_set( pl_w, Char_Special, 0 ) ;\n}\n"
    "static void f1( PLAYER_WORK *pl_w )\n{\n\tpl_char_set( pl_w, Char_Special, 1 ) ;\n}\n"
    "static void sp_thing( PLAYER_WORK *pl_w )\n{\n\tstatic void ( *t_jmp[])( PLAYER_WORK *pl_w ) = {\n\t\tf0, f1,\n\t} ;\n\n"
    "\tt_jmp[pl_w->routine_2]( pl_w ) ;\n}\n";

static char *join_names(const StrList *l)
{
    return strlist_join(l, ",");
}

/* The dispatch entries of a walker as `line,table,index,fn=name,values` joined by `;`. */
static char *fmt_dispatch(const CWalker *w)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < w->dispatch.n; i++) {
        const CDispatch *d = &w->dispatch.v[i];
        sb_printf(&sb, "%s%lld,%s,%s,fn=%s,", i ? ";" : "", (long long)d->line, d->table, d->idx, d->fn);
        if (d->unknown) sb_puts(&sb, "none");
        else put_lines(&sb, &d->vals);
    }
    return sb_take(&sb);
}

static void check_names(int line, const StrList *l, const char *want)
{
    char *got = join_names(l);
    test_check_str(__FILE__, line, got, want, "names", "expected");
    free(got);
}

static void test_jump_table(const Fixture *f)
{
    McSrc *src = move_catalog_src_from_text(JMP, NULL);
    const CFunc *fn = func_of(src, "sp_thing");
    static const struct {
        bool has;
        int64_t start;
        const char *disp, *fixed;
    } cases[] = {
        {true, 1, "15,t_jmp,routine_2,fn=sp_thing,1", "f1"},
        {true, 0, "15,t_jmp,routine_2,fn=sp_thing,0", "f0"},
        {false, 0, "", "f0,f1"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        StrMap start;
        smap_init(&start);
        CWalkerOpts o = opts_for(&f->defs, V1, 1);
        o.refs = true;
        if (cases[i].has) {
            smap_set(&start, "routine_2", smap_val_i(cases[i].start));
            o.start = &start;
        }
        CWalker *w = csrc_walker_new(&o);
        CEventVec ev;
        memset(&ev, 0, sizeof ev);
        const char *err = NULL;
        CHECK(csrc_walker_walk(w, fn, NULL, 0, &ev, &err));
        char *evs = fmt_events(&ev);
        CHECK_STR_EQ(evs, "call:11:0.0:0:-1:void::");
        free(evs);
        StrBuf sb;
        sb_init(&sb);
        put_lines(&sb, csrc_walker_live(w, "sp_thing"));
        CHECK_STR_EQ(sb.s, "11,12,13,15");
        sb_free(&sb);
        char *disp = fmt_dispatch(w);
        CHECK_STR_EQ(disp, cases[i].disp);
        free(disp);

        /* referenced_functions: all, with the live lines, and with the walker's known dispatch values */
        StrList all = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, NULL, NULL, 0);
        check_names(__LINE__, &all, "f0,f1");
        strlist_free(&all);
        const CLineSet *live = csrc_walker_live(w, "sp_thing");
        StrList lv = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, live, NULL, 0);
        check_names(__LINE__, &lv, "f0,f1");
        strlist_free(&lv);
        CIndexKey keys[4];
        size_t nk = 0;
        for (size_t k = 0; k < w->dispatch.n && nk < 4; k++) {
            const CDispatch *d = &w->dispatch.v[k];
            if (d->unknown) continue;
            keys[nk].line = d->line;
            keys[nk].table = d->table;
            keys[nk].idx = d->idx;
            keys[nk].vals = &d->vals;
            nk++;
        }
        StrList fx = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, live, keys, nk);
        check_names(__LINE__, &fx, cases[i].fixed);
        strlist_free(&fx);
        csrc_events_free(&ev);
        csrc_walker_free(w);
        smap_free(&start);
    }

    /* referenced_functions on its own */
    int64_t one[] = {1}, odd[] = {7, -1, 0};
    CNameVals b1 = {"routine_2", one, 1}, b2 = {"routine_2", odd, 3};
    StrList r = csrc_referenced_functions(fn, &src->funcs, &src->tables, &b1, 1, NULL, NULL, 0);
    check_names(__LINE__, &r, "f1");
    strlist_free(&r);
    r = csrc_referenced_functions(fn, &src->funcs, &src->tables, &b2, 1, NULL, NULL, 0);
    check_names(__LINE__, &r, "f0"); /* an index outside the row is dropped */
    strlist_free(&r);
    CLineSet none;
    memset(&none, 0, sizeof none);
    r = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, &none, NULL, 0); /* an empty live set filters everything */
    check_names(__LINE__, &r, "");
    strlist_free(&r);
    CLineSet l15;
    memset(&l15, 0, sizeof l15);
    csrc_lineset_add(&l15, 15);
    r = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, &l15, NULL, 0);
    check_names(__LINE__, &r, "f0,f1");
    strlist_free(&r);
    CLineSet l11;
    memset(&l11, 0, sizeof l11);
    csrc_lineset_add(&l11, 11);
    r = csrc_referenced_functions(func_of(src, "f0"), &src->funcs, &src->tables, NULL, 0, &l11, NULL, 0);
    check_names(__LINE__, &r, "");
    strlist_free(&r);
    /* indices: the key's line, table and index expression must all match */
    CLineSet v0, v01, v5;
    memset(&v0, 0, sizeof v0);
    memset(&v01, 0, sizeof v01);
    memset(&v5, 0, sizeof v5);
    csrc_lineset_add(&v0, 0);
    csrc_lineset_add(&v01, 0);
    csrc_lineset_add(&v01, 1);
    csrc_lineset_add(&v5, 5);
    static const struct {
        int line;
        const char *table, *idx;
        int vals; /* 0: {0}, 1: {0, 1}, 5: {5} */
        const char *want;
    } idx[] = {
        {15, "t_jmp", "routine_2", 0, "f0"},      {15, "t_jmp", "routine_2", 1, "f0,f1"}, {15, "t_jmp", "routine_2", 5, ""},
        {15, "t_jmp", "routine_3", 0, "f0,f1"},   {14, "t_jmp", "routine_2", 0, "f0,f1"},
    };
    for (size_t i = 0; i < sizeof idx / sizeof idx[0]; i++) {
        CIndexKey k = {idx[i].line, idx[i].table, idx[i].idx, idx[i].vals == 0 ? &v0 : idx[i].vals == 1 ? &v01 : &v5};
        r = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, NULL, &k, 1);
        check_names(__LINE__, &r, idx[i].want);
        strlist_free(&r);
    }
    /* an empty index list is None */
    r = csrc_referenced_functions(fn, &src->funcs, &src->tables, NULL, 0, NULL, NULL, 0);
    check_names(__LINE__, &r, "f0,f1");
    strlist_free(&r);
    VEC_FREE(&l15);
    VEC_FREE(&l11);
    VEC_FREE(&v0);
    VEC_FREE(&v01);
    VEC_FREE(&v5);
    move_catalog_src_free(src);
}

/* ---- pl_sp_type guards (GuardedTableReadTests of test_movelists.py) ---- */

static void test_guarded_tables(const Fixture *f)
{
    static const char GAMBIT[] =
        "if( pl_w->pl_sp_type == SLASH2 ){\n\tpl_w->atck_no = tbl[2] ;\n} else {\n\tpl_w->atck_no = tbl[pl_w->atck_level] ;\n}\n";
    CWalkerOpts o = opts_for(&f->defs, V2, 2);
    o.atck_tables = &f->tables;
    /* the branch of the move's type is read: row 53 for the light version, 54 for the heavy one, never the two-button 58 */
    o.has_sp_type = true;
    o.sp_type = 3;
    CHECK_WALK(GAMBIT, &o, false, "atck:6:0.0:53:-1::: atck:6:1.0:54:-1:::");
    o.sp_type = 8;
    CHECK_WALK(GAMBIT, &o, false, "atck:4:0.0:58:-1::: atck:4:1.0:58:-1:::");
    /* a guard that cannot be decided reads no table */
    o.has_sp_type = false;
    CHECK_WALK(GAMBIT, &o, false, "");
    o.has_sp_type = true;
    o.sp_type = 3;
    char *undefined = replace_once(GAMBIT, "SLASH2", "NOT_DEFINED");
    CHECK_WALK(undefined, &o, false, "");
    free(undefined);

    static const char CHAIN[] =
        "if( pl_w->pl_sp_type == OTHER ){\n\tpl_w->atck_no = tbl[0] ;\n"
        "} else if( pl_w->pl_sp_type == SLASH2 ){\n\tpl_w->atck_no = tbl[2] ;\n"
        "} else {\n\tpl_w->atck_no = tbl[1] ;\n}\n";
    static const struct {
        int64_t type;
        const char *want;
    } chain[] = {
        {5, "atck:4:0.0:53:-1::: atck:4:1.0:53:-1:::"},
        {8, "atck:6:0.0:58:-1::: atck:6:1.0:58:-1:::"},
        {3, "atck:8:0.0:54:-1::: atck:8:1.0:54:-1:::"},
    };
    for (size_t i = 0; i < sizeof chain / sizeof chain[0]; i++) {
        o.sp_type = chain[i].type;
        CHECK_WALK(CHAIN, &o, false, chain[i].want);
    }
    static const char INLINE[] = "if( pl_w->pl_sp_type == SLASH2 ) pl_w->atck_no = tbl[2] ; else pl_w->atck_no = tbl[0] ;\n";
    o.sp_type = 8;
    CHECK_WALK(INLINE, &o, false, "atck:3:0.0:58:-1::: atck:3:1.0:58:-1:::");
    o.sp_type = 3;
    CHECK_WALK(INLINE, &o, false, "atck:3:0.0:53:-1::: atck:3:1.0:53:-1:::");
    /* a statement after a closed block is not under its guard */
    CHECK_WALK("if( pl_w->pl_sp_type == SLASH2 ){\n\tpl_w->hit_stop = 1 ;\n}\npl_w->atck_no = tbl[1] ;\n", &o, false,
               "atck:6:0.0:54:-1::: atck:6:1.0:54:-1:::");
    /* a guard that is not about the type is left to the walk */
    o.has_sp_type = false;
    CHECK_WALK("if( pl_w->team_type == 3 ){\n\tpl_w->atck_no = tbl[2] ;\n} else {\n\tpl_w->atck_no = tbl[0] ;\n}\n", &o, false,
               "atck:4:0.0:58:-1::: atck:4:1.0:58:-1::: atck:6:0.0:53:-1::: atck:6:1.0:53:-1:::");
    /* the command check's level indexes the table */
    CHECK_WALK("pl_w->atck_no = tbl[pl_w->atck_level] ;\n", &o, false, "atck:3:0.0:53:-1::: atck:3:1.0:54:-1:::");
    const CLevelEntry lm[] = {{{0, 0}, 2}, {{1, 0}, 1}};
    o.level_map = lm;
    o.nlevel_map = 2;
    CHECK_WALK("pl_w->atck_no = tbl[pl_w->atck_level] ;\n", &o, false, "atck:3:0.0:58:-1::: atck:3:1.0:54:-1:::");
}

/* ---- the walker's state and its limits ---- */

static void test_raised_walk(const Fixture *f)
{
    /* a c_eval error other than Unknown leaves the walk; the walker keeps the live lines it had reached. The name `__tables__`
     * raises when the walk has tables, which a walk with a pinned form does */
    StrMap form;
    smap_init(&form);
    smap_set(&form, "obj_flag", smap_val_i(0));
    CWalkerOpts o = opts_for(&f->defs, V2, 2);
    o.refs = true;
    o.form_env = &form;
    o.tables = &f->tables;
    McSrc *src = src_of_body("g_init", "pl_w",
                             "\tpl_char_set( pl_w, Char_Special, 4 ) ;\n\tpl_char_set( pl_w, Char_Special, __tables__ ) ;\n"
                             "\tpl_char_set( pl_w, Char_Special, 5 ) ;\n");
    CWalker *w = csrc_walker_new(&o);
    CEventVec ev;
    memset(&ev, 0, sizeof ev);
    const char *err = NULL;
    CHECK(!csrc_walker_walk(w, func_of(src, "g_init"), NULL, 0, &ev, &err));
    CHECK(err != NULL);
    if (err) CHECK_STR_EQ(err, "TypeError");
    StrBuf sb;
    sb_init(&sb);
    put_lines(&sb, csrc_walker_live(w, "g_init"));
    CHECK_STR_EQ(sb.s, "3,4");
    sb_free(&sb);
    csrc_walker_free(w);
    move_catalog_src_free(src);
    smap_free(&form);
}

static void test_state_reads(const Fixture *f)
{
    /* the versions are the distinct sorted ones; the walker reads `assigned` and `env` the callers use */
    const CVer rep[] = {{1, 0}, {0, 0}, {1, 0}};
    CWalkerOpts o = opts_for(&f->defs, rep, 3);
    CWalker *w = csrc_walker_new(&o);
    CHECK_INT_EQ(w->nvers, 2);
    CHECK_INT_EQ(w->vers[0].level, 0);
    CHECK_INT_EQ(w->vers[1].level, 1);
    CHECK_INT_EQ(w->norder, 3);
    csrc_walker_free(w);
}

/* ---- the tests of test_catalog_forms.py and test_movelists.py that read the real sources ---- */

static void test_sakura_forms(void)
{
    McDefs *defs = move_catalog_src_parse_defs(test_root(), 0x22);
    char *path = util_path_join(test_root(), "src/s_pl22.c");
    McSrc *src = move_catalog_src_load(path);
    free(path);
    CHECK(src != NULL);
    if (!src) {
        move_catalog_src_defs_free(defs);
        return;
    }
    static const struct {
        int form;
        const char *want;
    } forms[] = {
        {0, "atck:1807:0.0:68 atck:1807:1.0:70 char:1809:0.0:17 char:1809:1.0:18"},
        {1, "atck:1807:0.0:109 atck:1807:1.0:110 char:1809:0.0:45 char:1809:1.0:46"},
    };
    for (size_t i = 0; i < 2; i++) {
        StrMap form;
        smap_init(&form);
        smap_set(&form, "obj_flag", smap_val_i(forms[i].form));
        CWalkerOpts o = opts_for(&defs->values, V2, 2);
        o.form_env = &form;
        o.tables = &src->int_tables;
        CWalker *w = csrc_walker_new(&o);
        CEventVec ev;
        memset(&ev, 0, sizeof ev);
        const char *err = NULL;
        CHECK(csrc_walker_walk(w, func_of(src, "hadou_init"), NULL, 0, &ev, &err));
        char *s = fmt_kinds(&ev);
        CHECK_STR_EQ(s, forms[i].want); /* the hadouken follows the form (test_hadouken_follows_the_form) */
        free(s);
        csrc_events_free(&ev);
        csrc_walker_free(w);
        smap_free(&form);
    }
    /* the form variable cannot be reassigned: `obj_flag ^= 1` must not turn the walk into the other form */
    StrMap form;
    smap_init(&form);
    smap_set(&form, "obj_flag", smap_val_i(0));
    CWalkerOpts o = opts_for(&defs->values, V1, 1);
    o.form_env = &form;
    o.tables = &src->int_tables;
    CWalker *w = csrc_walker_new(&o);
    CEventVec ev;
    memset(&ev, 0, sizeof ev);
    const char *err = NULL;
    CHECK(csrc_walker_walk(w, func_of(src, "sp_dark"), NULL, 0, &ev, &err));
    CHECK_INT_EQ(smap_len(&w->form_env), 1);
    SmapVal v;
    CHECK(smap_get(&w->form_env, "obj_flag", &v));
    CHECK_INT_EQ(v.i, 0);
    csrc_events_free(&ev);
    csrc_walker_free(w);
    smap_free(&form);
    move_catalog_src_free(src);
    move_catalog_src_defs_free(defs);
}

/* The spawn events of `body` as `name:level.pk:args` joined by `;`. */
static char *spawns_of(const McDefs *defs, const char *body, const CWalkerOpts *base)
{
    McSrc *src = src_of_body("g_init", "pl_w", body);
    CWalkerOpts o = *base;
    o.defs = &defs->values;
    CWalker *w = csrc_walker_new(&o);
    CEventVec ev;
    memset(&ev, 0, sizeof ev);
    const char *err = NULL;
    CHECK(csrc_walker_walk(w, func_of(src, "g_init"), NULL, 0, &ev, &err));
    StrBuf sb;
    sb_init(&sb);
    bool first = true;
    for (size_t i = 0; i < ev.n; i++) {
        const CEvent *e = &ev.v[i];
        if (strcmp(e->kind, "spawn")) continue;
        sb_printf(&sb, "%s%s:%d.%d:", first ? "" : ";", e->name, e->ver.level, e->ver.pk);
        put_ints(&sb, e->args.v, e->args.n);
        first = false;
    }
    csrc_events_free(&ev);
    csrc_walker_free(w);
    move_catalog_src_free(src);
    return sb_take(&sb);
}

static void test_spider_spawns(void)
{
    McDefs *defs = move_catalog_src_parse_defs(test_root(), 0x0C);
    /* test_every_walk_reads_a_spawn_in_a_condition */
    static const char COND[] = "\tif( shl05_00_set( pl_w, 0 ) ){\n\t\tpl_w->timer0 = 1 ;\n\t}\n";
    StrMap start;
    smap_init(&start);
    smap_set(&start, "routine_2", smap_val_i(0));
    for (int k = 0; k < 3; k++) {
        CWalkerOpts o = opts_for(&defs->values, V1, 1);
        if (k == 0) {
            o.stance = "ground";
            o.start = &start;
        } else if (k == 1) {
            o.stance = "ground";
        }
        char *s = spawns_of(defs, COND, &o);
        CHECK_STR_EQ(s, "shl05_00_set:0.0:0");
        free(s);
    }
    smap_free(&start);

    /* ConditionSpawnTests */
    CWalkerOpts o2 = opts_for(&defs->values, V2, 2);
    char *s = spawns_of(defs, "\tpl_w->timer0 = 0 ;\n\tif( ++ pl_w->timer0 >= 4 ) return ;\n\tif( ew = shl04_01_set( pl_w, pl_w->timer0 ) ) f( ew ) ;\n", &o2);
    CHECK_STR_EQ(s, "");
    free(s);
    s = spawns_of(defs, "\tif( shl05_00_set( pl_w, height ) ) f( ) ;\n", &o2);
    CHECK_STR_EQ(s, "");
    free(s);
    s = spawns_of(defs, "\tif( shl05_00_set( pl_w, pl_w->atck_level ) ) f( ) ;\n", &o2);
    CHECK_STR_EQ(s, "shl05_00_set:0.0:0;shl05_00_set:1.0:1");
    free(s);
    /* only the condition spawn needs its arguments; a statement keeps its event with no arguments */
    s = spawns_of(defs, "\tshl05_00_set( pl_w, height ) ;\n", &o2);
    CHECK_STR_EQ(s, "shl05_00_set:0.0:;shl05_00_set:1.0:");
    free(s);

    /* VariableCounterRowTests.test_a_standard_walk_skips_the_variable_counter_arm */
    static const char VC[] =
        "\tno = pl_w->atck_level + 0x31 ;\n\tif( pl_w->team_type == 3 ) no = 0x41 ;\n\tpl_w->atck_no = no ;\n"
        "\tif( pl_w->team_type != 3 ){\n\t\tpl_char_set( pl_w, Char_Special, 1 ) ;\n\t}else{\n\t\tpl_char_set( pl_w, Char_Special, 2 ) ;\n\t}\n";
    for (int standard = 1; standard >= 0; standard--) {
        CWalkerOpts o = opts_for(&defs->values, V1, 1);
        o.standard = standard != 0;
        McSrc *src = src_of_body("g_init", "pl_w", VC);
        CWalker *w = csrc_walker_new(&o);
        CEventVec ev;
        memset(&ev, 0, sizeof ev);
        const char *err = NULL;
        CHECK(csrc_walker_walk(w, func_of(src, "g_init"), NULL, 0, &ev, &err));
        int atck_ok = 1, natck = 0, char1 = 0, char2 = 0;
        for (size_t i = 0; i < ev.n; i++) {
            if (!strcmp(ev.v[i].kind, "atck")) {
                if (ev.v[i].value != (standard ? 0x31 : 0x41)) atck_ok = 0;
                natck++;
            }
            if (!strcmp(ev.v[i].kind, "char")) {
                if (ev.v[i].value == 1) char1 = 1;
                if (ev.v[i].value == 2) char2 = 1;
            }
        }
        CHECK(natck >= 1);
        CHECK(atck_ok);
        CHECK_INT_EQ(char1, 1);
        CHECK_INT_EQ(char2, standard ? 0 : 1);
        csrc_events_free(&ev);
        csrc_walker_free(w);
        move_catalog_src_free(src);
    }
    move_catalog_src_defs_free(defs);
}

/* ShotSwitchTests and SpTypeBranchStateTests: the (group value) pairs of the char events. */
static char *char_pairs(const McDefs *defs, const McSrc *src, const CWalkerOpts *base, bool sorted_unique)
{
    CWalkerOpts o = *base;
    o.defs = &defs->values;
    CWalker *w = csrc_walker_new(&o);
    CEventVec ev;
    memset(&ev, 0, sizeof ev);
    const char *err = NULL;
    CHECK(csrc_walker_walk(w, func_of(src, "g_init"), NULL, 0, &ev, &err));
    int64_t pairs[64][2];
    size_t n = 0;
    for (size_t i = 0; i < ev.n && n < 64; i++) {
        if (strcmp(ev.v[i].kind, "char")) continue;
        pairs[n][0] = ev.v[i].group;
        pairs[n][1] = ev.v[i].value;
        n++;
    }
    if (sorted_unique) {
        for (size_t i = 1; i < n; i++) /* insertion sort */
            for (size_t j = i; j > 0 && (pairs[j][0] < pairs[j - 1][0] || (pairs[j][0] == pairs[j - 1][0] && pairs[j][1] < pairs[j - 1][1])); j--) {
                int64_t t0 = pairs[j][0], t1 = pairs[j][1];
                pairs[j][0] = pairs[j - 1][0];
                pairs[j][1] = pairs[j - 1][1];
                pairs[j - 1][0] = t0;
                pairs[j - 1][1] = t1;
            }
    }
    StrBuf sb;
    sb_init(&sb);
    bool first = true;
    for (size_t i = 0; i < n; i++) {
        if (sorted_unique && i && pairs[i][0] == pairs[i - 1][0] && pairs[i][1] == pairs[i - 1][1]) continue;
        sb_printf(&sb, "%s(%lld %lld)", first ? "" : " ", (long long)pairs[i][0], (long long)pairs[i][1]);
        first = false;
    }
    csrc_events_free(&ev);
    csrc_walker_free(w);
    return sb_take(&sb);
}

static void test_shot_switch(void)
{
    McDefs *defs = move_catalog_src_parse_defs(test_root(), 0x22);
    static const char SW[] =
        "\tstatic Uint8 tbl[] = { 6, 8, 28 } ;\n\tUint8 no ;\n"
        "\tswitch( ew->type ){\n\tcase 0:\n\t\tno = 0 ;\n\t\tif( !ew->disp_dir ) ew->pos.x = 1 ;\n\t\tbreak ;\n"
        "\tcase 1:\n\t\tno = 1 ;\n\t\tbreak ;\n\tdefault:\n\t\tno = 2 ;\n\t\tbreak ;\n\t}\n"
        "\tpl_char_set( ew, 23, tbl[no] ) ;\n";
    McSrc *src = src_of_body("g_init", "ew", SW);
    static const struct {
        int64_t t[2];
        size_t n;
        const char *want;
    } types[] = {
        {{0, 0}, 1, "(23 6)"}, {{1, 0}, 1, "(23 8)"}, {{5, 0}, 1, "(23 28)"}, {{0, 1}, 2, "(23 28)"}, {{0, 0}, 0, ""},
    };
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        CNameVals extra[1] = {{"type", types[i].t, types[i].n}};
        CWalkerOpts o = opts_for(&defs->values, V1, 1);
        if (types[i].n) {
            o.extra = extra;
            o.nextra = 1;
        }
        char *s = char_pairs(defs, src, &o, types[i].n == 2); /* two types: one event per combo, compared as a set */
        CHECK_STR_EQ(s, types[i].want);
        free(s);
    }
    move_catalog_src_free(src);
    /* a switch the reader does not understand is walked as before */
    char *bad[3];
    bad[0] = replace_once(SW, "\t\tno = 1 ;\n", "\t\tno = 1 ; {\n\t\t}\n");
    bad[1] = replace_once(SW, "case 1:", "case k:");
    bad[2] = replace_once(SW, "\t\tno = 0 ;\n", "\t\tno = 0 ;\n\t\tif( ew->x ) break ;\n");
    for (int i = 0; i < 3; i++) {
        McSrc *b = src_of_body("g_init", "ew", bad[i]);
        int64_t zero[1] = {0};
        CNameVals extra[1] = {{"type", zero, 1}};
        CWalkerOpts o = opts_for(&defs->values, V1, 1);
        o.extra = extra;
        o.nextra = 1;
        char *s = char_pairs(defs, b, &o, false);
        CHECK_STR_EQ(s, "(23 28)");
        free(s);
        move_catalog_src_free(b);
        free(bad[i]);
    }
    /* pl_char_set2 counts only from frame zero */
    static const struct {
        const char *call, *want;
    } set2[] = {
        {"\tpl_char_set2( ew, 23, 3, 0 ) ;\n", "(23 3)"},
        {"\tpl_char_set2( ew, 23, 3, ew->dir / 2 ) ;\n", ""},
        {"\tpl_char_set2( ew, 23, 3, 12 ) ;\n", ""},
    };
    for (size_t i = 0; i < 3; i++) {
        McSrc *b = src_of_body("g_init", "ew", set2[i].call);
        CWalkerOpts o = opts_for(&defs->values, V1, 1);
        char *s = char_pairs(defs, b, &o, false);
        CHECK_STR_EQ(s, set2[i].want);
        free(s);
        move_catalog_src_free(b);
    }
    /* SpTypeBranchStateTests: the branch of the move walked is taken */
    static const char SPT[] =
        "\tif( pl_w->pl_sp_type == 8 ){\n\t\tpl_char_set( pl_w, 21, 14 ) ;\n\t} else {\n\t\tpl_char_set( pl_w, 21, 12 ) ;\n\t}\n"
        "\tif( pl_w->pl_sp_type == pl_w->x ) pl_char_set( pl_w, 21, 20 ) ;\n";
    McSrc *sp = src_of_body("g_init", "pl_w", SPT);
    static const struct {
        bool has;
        int64_t type;
        const char *want;
    } spt[] = {
        {true, 3, "(21 12) (21 20)"}, {true, 8, "(21 14) (21 20)"}, {false, 0, "(21 12) (21 14) (21 20)"},
    };
    for (size_t i = 0; i < 3; i++) {
        CWalkerOpts o = opts_for(&defs->values, V1, 1);
        o.has_sp_type = spt[i].has;
        o.sp_type = spt[i].type;
        char *s = char_pairs(defs, sp, &o, true);
        CHECK_STR_EQ(s, spt[i].want);
        free(s);
    }
    move_catalog_src_free(sp);
    move_catalog_src_defs_free(defs);
}

/* ---- move_catalog_src ---- */

static void test_move_catalog_src(void)
{
    McSrc *src = move_catalog_src_from_text(JMP, NULL);
    CHECK_INT_EQ(smap_len(&src->funcs), 3);
    CHECK_STR_EQ(src->path, "<text>");
    CHECK(smap_get(&src->tables, "t_jmp", NULL));
    move_catalog_src_free(src);
    char *missing = util_path_join(test_root(), "src/no_such_file.c");
    CHECK(move_catalog_src_load(missing) == NULL);
    free(missing);
    McDefs *d = move_catalog_src_parse_defs(test_root(), 0x22);
    CHECK(smap_len(&d->values) > 0);
    SmapVal v;
    CHECK(smap_get(&d->values, "Char_Special", &v) || smap_len(&d->pl_values) > 0);
    move_catalog_src_defs_free(d);
}

void suite_csrc_walk(void)
{
    Fixture f;
    fixture_init(&f);
    test_scopes(&f);
    test_return(&f);
    test_stance_switch(&f);
    test_ternary(&f);
    test_spawn_and_timer(&f);
    test_jump_table(&f);
    test_guarded_tables(&f);
    test_raised_walk(&f);
    test_state_reads(&f);
    fixture_free(&f);
    test_sakura_forms();
    test_spider_spawns();
    test_shot_switch();
    test_move_catalog_src();
}
