/* The suite theme: tools/c/editor/theme.c, the colour roles and the light / dark theme of the move editor. There is no
 * Python test of Theme alone: the values are those of tools/move_editor/theme.py. The plan's five cases, then a case
 * for each behaviour of theme.py they leave out: the classes recolor treats and the ones it leaves, the title-bar call
 * on a withdrawn root in both modes, a listener that changes the mode from inside, and theme_free before tkc_free and
 * after it. Every root is withdrawn and every case sets its error handler first, so the default handler (a message
 * box) is never reached; no case shows a window or takes the focus. */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "theme.h"
#include "tkc.h"
#include "util.h"

void suite_theme(void);

static char msg[512];
static int handled;

static void record(void *ctx, const char *m)
{
    snprintf(ctx, sizeof msg, "%s", m);
    handled++;
}

static void start(Tkc *tk)
{
    msg[0] = '\0';
    handled = 0;
    tkc_set_error_handler(tk, record, msg);
}

static bool dark_now;
static bool fake_dark(void)
{
    return dark_now;
}

static Theme *th;     /* the theme of the plan's cases, on the suite's root */
static const char *t; /* a text widget made while th was light */

static bool is_colour(const char *s)
{
    if (strlen(s) != 7 || s[0] != '#') return false;
    for (size_t i = 1; i < 7; i++)
        if (!strchr("0123456789abcdef", s[i])) return false;
    return true;
}

static void test_the_two_palettes_are_complete(Tkc *tk)
{
    start(tk);
    CHECK_INT_EQ(THEME_N_ROLES, 44);
    CHECK_STR_EQ(THEME_ROLES[0], "bg");
    CHECK_STR_EQ(THEME_ROLES[42], "tl_throw");
    CHECK_STR_EQ(THEME_ROLES[43], "tl_marker_edge");
    CHECK_STR_EQ(theme_light("bg"), "#f0f0f0");
    CHECK_STR_EQ(theme_dark("bg"), "#202124");
    CHECK_STR_EQ(theme_light("canvas_bg"), "#f3f4f8");
    CHECK_STR_EQ(theme_dark("tl_bg"), "#22252c");
    size_t bad = 0;
    for (size_t i = 0; i < THEME_N_ROLES; i++) {
        if (is_colour(theme_light(THEME_ROLES[i])) && is_colour(theme_dark(THEME_ROLES[i]))) continue;
        const char *r = THEME_ROLES[i];
        if (bad++ < 5) printf("  %s: %s / %s\n", r, theme_light(r), theme_dark(r));
    }
    CHECK_INT_EQ(bad, 0);
}

static void test_a_forced_mode_sets_the_styles_and_the_option_database(Tkc *tk)
{
    start(tk);
    dark_now = true;
    th = theme_new(tk, "light", fake_dark); /* fake_dark says true: a forced mode does not ask */
    CHECK(!theme_is_dark(th));
    TKC(tk, "ttk::style", "theme", "use");
    CHECK_STR_EQ(tkc_result(tk), "clam");
    TKC(tk, ".", "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#f0f0f0");
    TKC(tk, "ttk::style", "lookup", ".", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#f0f0f0");
    TKC(tk, "ttk::style", "lookup", "TButton", "-padding");
    CHECK_STR_EQ(tkc_result(tk), "6 2");
    TKC(tk, "ttk::style", "lookup", "Treeview", "-rowheight");
    CHECK_STR_EQ(tkc_result(tk), "20");
    TKC(tk, "ttk::style", "lookup", "Status.TLabel", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#e1e1e1");
    TKC(tk, "ttk::style", "lookup", "Muted.TLabel", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), "#555555");
    TKC(tk, "ttk::style", "lookup", "TEntry", "-fieldbackground", "invalid");
    CHECK_STR_EQ(tkc_result(tk), "#ffd0d0");
    t = TKW(tk, "text", ".", "t", "-height", "1");
    TKC(tk, t, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#ffffff");
    CHECK_INT_EQ(handled, 0);
}

static void test_a_change_of_mode_recolours(Tkc *tk)
{
    start(tk);
    theme_set_mode(th, "dark");
    CHECK(theme_is_dark(th));
    CHECK_STR_EQ(theme_c(th, "field_bg"), "#2b2d31");
    TKC(tk, "ttk::style", "lookup", ".", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#202124");
    TKC(tk, t, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#ffffff"); /* made before */
    theme_recolor(th, ".");
    TKC(tk, t, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#2b2d31");
    theme_set_mode(th, "pink");
    CHECK_STR_EQ(theme_mode(th), "dark");
    CHECK_INT_EQ(handled, 0);
}

static void test_follow_reads_windows_again_on_refresh(Tkc *tk)
{
    start(tk);
    dark_now = false;
    Theme *f = theme_new(tk, NULL, fake_dark);
    CHECK(!strcmp(theme_mode(f), "follow") && !theme_is_dark(f));
    CHECK(!theme_refresh(f));
    dark_now = true;
    CHECK(theme_refresh(f) && theme_is_dark(f));
    theme_set_mode(f, "light");
    CHECK(!theme_refresh(f) && !theme_is_dark(f));
    theme_free(f);
    f = theme_new(tk, "sepia", fake_dark); /* an unknown mode is follow */
    CHECK(!strcmp(theme_mode(f), "follow") && theme_is_dark(f));
    theme_free(f);
    CHECK_INT_EQ(handled, 0);
}

static void note(StrBuf *log, const char *tag, Theme *t_)
{
    sb_printf(log, "%s%s ", tag, theme_c(t_, "bg"));
}

static void note1(void *ctx, Theme *t_)
{
    note(ctx, "1", t_);
}

static void note2(void *ctx, Theme *t_)
{
    note(ctx, "2", t_);
}

static void test_listeners_run_after_every_apply_in_order(Tkc *tk)
{
    start(tk);
    StrBuf log;
    sb_init(&log);
    theme_listen(th, note1, &log);
    theme_listen(th, note2, &log);
    theme_set_mode(th, "light");
    CHECK_STR_EQ(log.s, "1#f0f0f0 2#f0f0f0 ");
    theme_free(th); /* its listeners hold log */
    th = NULL;
    sb_free(&log);
    CHECK_INT_EQ(handled, 0);
}

static char *cget(Tkc *tk, const char *w, const char *opt)
{
    TKC(tk, w, "cget", opt);
    return util_xstrdup(tkc_result(tk));
}

#define CHECK_CGET(tk, w, opt, want)       \
    do {                                   \
        char *got_ = cget((tk), (w), (opt)); \
        CHECK_STR_EQ(got_, want);          \
        free(got_);                        \
    } while (0)

/* Theme.recolor: a Text gets five options and a Menu four, a child inside a frame is reached, a Listbox, a Label and a
 * Frame are left as they are, and a widget that does not exist is nothing. */
static void test_recolor_treats_text_and_menu_and_leaves_the_rest(Tkc *tk)
{
    start(tk);
    Theme *a = theme_new(tk, "light", fake_dark);
    const char *f = TKW(tk, "frame", ".", "f", "-width", "1");
    const char *tx = TKW(tk, "text", f, "tx", "-height", "1");
    const char *m = tkc_widget(tk, "menu", ".", "m", (const char *)NULL);
    const char *lb = TKW(tk, "listbox", ".", "lb", "-height", "1");
    const char *lab = TKW(tk, "label", ".", "lab", "-text", "x");
    char *frame_bg = cget(tk, f, "-background"), *label_bg = cget(tk, lab, "-background");
    CHECK_CGET(tk, lb, "-background", "#ffffff"); /* *Listbox.background of light */
    CHECK_CGET(tk, m, "-background", "#f0f0f0");
    theme_set_mode(a, "dark");
    theme_recolor(a, ".");
    CHECK_CGET(tk, tx, "-background", "#2b2d31");
    CHECK_CGET(tk, tx, "-foreground", "#e8eaed");
    CHECK_CGET(tk, tx, "-insertbackground", "#e8eaed");
    CHECK_CGET(tk, tx, "-selectbackground", "#2d6cdf");
    CHECK_CGET(tk, tx, "-selectforeground", "#ffffff");
    CHECK_CGET(tk, m, "-background", "#202124");
    CHECK_CGET(tk, m, "-foreground", "#e8eaed");
    CHECK_CGET(tk, m, "-activebackground", "#2d6cdf");
    CHECK_CGET(tk, m, "-activeforeground", "#ffffff");
    CHECK_CGET(tk, lb, "-background", "#ffffff"); /* recolor does not treat a Listbox */
    CHECK_CGET(tk, f, "-background", frame_bg);
    CHECK_CGET(tk, lab, "-background", label_bg);
    theme_recolor(a, ".no.such.widget");
    theme_recolor(a, tx); /* a widget with no children */
    CHECK_CGET(tk, tx, "-background", "#2b2d31");
    free(frame_bg);
    free(label_bg);
    theme_free(a);
    CHECK_INT_EQ(handled, 0);
}

/* ---- the title bars, through a fake of the DWM call ---- */

static struct {
    uintptr_t hwnd;
    bool dark;
} dwm[64];
static size_t dwm_n;
static uintptr_t dwm_ok_hwnd; /* the one frame the fake says yes to */

static bool fake_dwm(uintptr_t hwnd, bool dark)
{
    if (dwm_n < sizeof dwm / sizeof *dwm) {
        dwm[dwm_n].hwnd = hwnd;
        dwm[dwm_n].dark = dark;
        dwm_n++;
    }
    return hwnd == dwm_ok_hwnd;
}

static uintptr_t frame_of(Tkc *tk, const char *w)
{
    TKC(tk, "wm", "frame", w);
    return (uintptr_t)strtoull(tkc_result(tk), NULL, 16);
}

/* the calls for w's frame since dwm_n was last set to 0; *dark: what the last one asked */
static int dwm_calls_for(Tkc *tk, const char *w, bool *dark)
{
    uintptr_t hwnd = frame_of(tk, w);
    int n = 0;
    for (size_t i = 0; i < dwm_n; i++) {
        if (dwm[i].hwnd != hwnd) continue;
        *dark = dwm[i].dark;
        n++;
    }
    return n;
}

static void check_title_bar(Tkc *tk, const char *w, bool want)
{
    bool dark = !want;
    CHECK_INT_EQ(dwm_calls_for(tk, w, &dark), 1);
    CHECK_INT_EQ(dark, want);
}

static void test_every_titled_window_gets_the_title_bar_of_the_theme(Tkc *tk)
{
    start(tk);
    theme_dwm_call = fake_dwm;
    dwm_ok_hwnd = frame_of(tk, ".");
    Theme *a = theme_new(tk, "dark", fake_dark);
    static const char *const wins[3] = {".tb_made", ".tb_other", ".tb_tip"};
    for (int i = 0; i < 3; i++) {
        TKC(tk, "toplevel", wins[i]);
        TKC(tk, "wm", "withdraw", wins[i]);
    }
    TKC(tk, "wm", "overrideredirect", ".tb_tip", "1"); /* as a tooltip: no title bar */

    /* when it is made: that window alone, with the theme of now */
    dwm_n = 0;
    (void)theme_window_title_bar(a, ".tb_made");
    CHECK_INT_EQ(dwm_n, 1);
    check_title_bar(tk, ".tb_made", true);

    /* on a change: the root first, then every titled toplevel; title_bar_ok is the root's answer */
    static const char *const modes[2] = {"light", "dark"};
    for (int i = 0; i < 2; i++) {
        dwm_n = 0;
        theme_set_mode(a, modes[i]);
        CHECK_INT_EQ(dwm_n, 3);
        CHECK(dwm_n > 0 && dwm[0].hwnd == frame_of(tk, "."));
        check_title_bar(tk, ".", i == 1);
        check_title_bar(tk, ".tb_made", i == 1);
        check_title_bar(tk, ".tb_other", i == 1);
        CHECK(theme_title_bar_ok(a));
    }

    TKC(tk, "destroy", ".tb_made");
    dwm_n = 0;
    CHECK(!theme_window_title_bar(a, ".tb_made"));
    CHECK_INT_EQ(dwm_n, 0);
    theme_set_mode(a, "light");
    CHECK_INT_EQ(dwm_n, 2);
    check_title_bar(tk, ".tb_other", false);

    TKC(tk, "destroy", ".tb_other", ".tb_tip");
    theme_free(a);
    theme_dwm_call = NULL;
    CHECK_INT_EQ(handled, 0);
}

/* set_dark_title_bar on a withdrawn root, in both modes and through apply: it may be false (the root has no frame
 * of its own yet), but it does not fail and the root stays withdrawn. */
static void test_the_title_bar_call_does_not_fail_on_a_withdrawn_root(Tkc *tk)
{
    start(tk);
    (void)theme_set_dark_title_bar(tk, true);
    (void)theme_set_dark_title_bar(tk, false);
    Theme *d = theme_new(tk, "dark", fake_dark);
    CHECK(theme_is_dark(d));
    (void)theme_title_bar_ok(d);
    theme_set_mode(d, "light");
    CHECK(!theme_is_dark(d));
    TKC(tk, "wm", "state", ".");
    CHECK_STR_EQ(tkc_result(tk), "withdrawn");
    theme_free(d);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    StrBuf log;
    bool switched;
} Flip;

static void flip1(void *ctx, Theme *t_)
{
    Flip *f = ctx;
    note(&f->log, "1", t_);
    if (!f->switched) {
        f->switched = true;
        theme_set_mode(t_, "dark");
    }
}

static void flip2(void *ctx, Theme *t_)
{
    note(&((Flip *)ctx)->log, "2", t_);
}

/* A listener that changes the mode: as Theme.apply's "for fn in list(self._listeners)", the nested apply runs every
 * listener with the new colours, then the outer loop goes on with the listeners after the one that changed it, which
 * see the new colours too. */
static void test_a_listener_that_changes_the_mode(Tkc *tk)
{
    start(tk);
    Flip f = {.switched = false};
    sb_init(&f.log);
    Theme *a = theme_new(tk, "light", fake_dark);
    theme_listen(a, flip1, &f);
    theme_listen(a, flip2, &f);
    theme_set_mode(a, "light");
    CHECK_STR_EQ(f.log.s, "1#f0f0f0 1#202124 2#202124 2#202124 ");
    CHECK(!strcmp(theme_mode(a), "dark") && theme_is_dark(a));
    theme_free(a);
    sb_free(&f.log);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    Theme *th;
    int fired, calls;
    StrBuf log;
} Idle;

static void idle_to_light(void *ctx)
{
    Idle *s = ctx;
    s->fired++;
    theme_set_mode(s->th, "light");
}

static void count(void *ctx, Theme *t_)
{
    Idle *s = ctx;
    s->calls++;
    note(&s->log, "", t_);
}

/* An idle handler that changes the mode inside the title bar's "update idletasks": the inner change is what stays,
 * and the outer apply stops there (theme.h: the Python would set the stale mode's title bar and call the listeners
 * again). */
static void test_an_apply_interrupted_by_an_idle_change_of_mode(Tkc *tk)
{
    start(tk);
    Idle s = {.fired = 0, .calls = 0};
    sb_init(&s.log);
    s.th = theme_new(tk, "light", fake_dark);
    theme_listen(s.th, count, &s);
    TKC(tk, "update", "idletasks");
    TKC(tk, "after", "idle", tkc_command(tk, NULL, idle_to_light, &s));
    theme_set_mode(s.th, "dark");
    CHECK_INT_EQ(s.fired, 1);
    CHECK_STR_EQ(theme_mode(s.th), "light");
    CHECK(!theme_is_dark(s.th));
    TKC(tk, "ttk::style", "lookup", ".", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#f0f0f0");
    CHECK_INT_EQ(s.calls, 1);
    CHECK_STR_EQ(s.log.s, "#f0f0f0 ");
    theme_free(s.th);
    sb_free(&s.log);
    CHECK_INT_EQ(handled, 0);
}

static jmp_buf die_jmp;
static char die_msg[600];

static void on_die(const char *m)
{
    snprintf(die_msg, sizeof die_msg, "%s", m);
    longjmp(die_jmp, 1);
}

/* Theme.c[None] is a KeyError: theme_c with a NULL role dies with that text and reads no role. */
static void test_a_null_role_is_a_key_error(Tkc *tk)
{
    start(tk);
    Theme *a = theme_new(tk, "light", fake_dark);
    volatile int died = 0;
    die_msg[0] = '\0';
    void (*before)(const char *) = util_die_hook;
    util_die_hook = on_die;
    if (setjmp(die_jmp) == 0) (void)theme_c(a, NULL);
    else died = 1;
    util_die_hook = before;
    CHECK(died);
    CHECK_STR_EQ(die_msg, "theme: KeyError: '(null)'");
    theme_free(a);
    CHECK_INT_EQ(handled, 0);
}

/* theme_free makes no Tk call: before tkc_free, after it, and on NULL. */
static void test_theme_free_before_and_after_tkc_free(void)
{
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    CHECK(tk != NULL);
    free(err);
    if (!tk) return;
    start(tk);
    Theme *a = theme_new(tk, "dark", fake_dark);
    theme_free(a);
    tkc_free(tk);
    err = NULL;
    tk = tkc_new(true, &err);
    CHECK(tk != NULL);
    free(err);
    if (!tk) return;
    start(tk);
    a = theme_new(tk, "light", fake_dark);
    tkc_free(tk);
    theme_free(a);
    theme_free(NULL);
    CHECK_INT_EQ(handled, 0);
}

void suite_theme(void)
{
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    CHECK(tk != NULL);
    if (!tk) {
        printf("tkc_new: %s\n", err ? err : "?");
        free(err);
        return;
    }
    test_the_two_palettes_are_complete(tk);
    test_a_forced_mode_sets_the_styles_and_the_option_database(tk);
    test_a_change_of_mode_recolours(tk);
    test_follow_reads_windows_again_on_refresh(tk);
    test_listeners_run_after_every_apply_in_order(tk);
    test_recolor_treats_text_and_menu_and_leaves_the_rest(tk);
    test_the_title_bar_call_does_not_fail_on_a_withdrawn_root(tk);
    test_every_titled_window_gets_the_title_bar_of_the_theme(tk);
    test_a_listener_that_changes_the_mode(tk);
    test_an_apply_interrupted_by_an_idle_change_of_mode(tk);
    test_a_null_role_is_a_key_error(tk);
    tkc_free(tk);
    test_theme_free_before_and_after_tkc_free();
}
