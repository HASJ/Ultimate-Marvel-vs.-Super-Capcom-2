/* The suite tkc_events: the callbacks of the Tk bridge (tools/c/editor/tkc.c): commands, bindings, traces, timers and
 * the recovery from a die inside one. Every root is withdrawn and every case sets its error handler before anything
 * can die, so the default handler (tk_messageBox) is never reached; no case shows a window or takes the focus. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "pl_dat.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_tkc_events(void);

static char msg[512];
static int handled; /* how many messages record got */

static void bump(void *ctx)
{
    *(int *)ctx += 1;
}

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

/* tkc_update and Sleep(5) until *n changes or 2 s pass. */
static void pump(Tkc *tk, const int *n)
{
    int was = *n;
    for (int i = 0; i < 400 && *n == was; i++) {
        tkc_update(tk);
        if (*n == was) Sleep(5);
    }
}

static size_t count_commands(Tkc *tk)
{
    TKC(tk, "info", "commands", "::mv::*");
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static void test_a_command_runs_its_function(Tkc *tk)
{
    int n = 0;
    start(tk);
    const char *c = tkc_command(tk, NULL, bump, &n);
    TKC(tk, c);
    TKC(tk, c);
    CHECK_INT_EQ(n, 2);
    const char *b = TKW(tk, "ttk::button", ".", "b", "-command", c);
    TKC(tk, b, "invoke");
    CHECK_INT_EQ(n, 3);
}

typedef struct {
    int seen;
    bool stop;
    TkcEvent ev;
    char widget[64];
} Seen;

static bool on_ev(void *ctx, const TkcEvent *ev)
{
    Seen *s = ctx;
    s->seen++;
    s->ev = *ev;
    snprintf(s->widget, sizeof s->widget, "%s", ev->widget);
    return s->stop;
}

static void test_a_binding_gets_the_event_and_can_break(Tkc *tk)
{
    Seen first = {0}, second = {0}, wheel = {0}, conf = {0};
    start(tk);
    first.stop = true;
    tkc_bind(tk, ".", "<<Ping>>", false, on_ev, &first);
    tkc_bind(tk, "all", "<<Ping>>", false, on_ev, &second);
    TKC(tk, "event", "generate", ".", "<<Ping>>", "-x", "7", "-y", "9", "-rootx", "70", "-rooty", "90");
    CHECK(first.seen == 1 && first.ev.x == 7 && first.ev.y == 9 && first.ev.x_root == 70 && first.ev.y_root == 90);
    CHECK_STR_EQ(first.widget, "."); /* a copy: ev's strings end with the call */
    CHECK_INT_EQ(second.seen, 0);
    first.stop = false;
    TKC(tk, "event", "generate", ".", "<<Ping>>");
    CHECK_INT_EQ(second.seen, 1);
    tkc_bind(tk, ".", "<MouseWheel>", false, on_ev, &wheel);
    TKC(tk, "event", "generate", ".", "<MouseWheel>", "-delta", "-120", "-state", "4");
    CHECK(wheel.seen == 1 && wheel.ev.delta == -120 && wheel.ev.state == 4);
    tkc_bind(tk, ".", "<Configure>", false, on_ev, &conf);
    TKC(tk, "event", "generate", ".", "<Configure>", "-width", "300", "-height", "200");
    CHECK(conf.seen == 1 && conf.ev.width == 300 && conf.ev.height == 200);
    CHECK_INT_EQ(handled, 0);
}

static void dies(void *ctx)
{
    (void)ctx;
    util_die("boom %d", 7);
}

static void test_destroying_the_owner_drops_its_commands(Tkc *tk)
{
    int n = 0;
    start(tk);
    const char *f = TKW(tk, "ttk::frame", ".", "f", "-width", "10");
    const char *inner = TKW(tk, "ttk::frame", f, "g", "-width", "5");
    const char *c1 = tkc_command(tk, inner, bump, &n);
    tkc_destroy(tk, f);
    TKC(tk, "info", "commands", c1);
    CHECK_STR_EQ(tkc_result(tk), "");
}

/* ---- not in the plan ---- */

typedef struct {
    Tkc *tk;
    const char *owner;
    const char *cmd;
    int ran, after, gone_inside;
    char widget[64];
} Closer;

static void close_owner(void *ctx)
{
    Closer *c = ctx;
    c->ran++;
    tkc_destroy(c->tk, c->owner);
    TKC(c->tk, "info", "commands", c->cmd); /* marked dead, still listed: deleted at idle */
    c->gone_inside = !strcmp(tkc_result(c->tk), "");
    c->after++;
}

static bool close_widget(void *ctx, const TkcEvent *ev)
{
    Closer *c = ctx;
    c->ran++;
    tkc_destroy(c->tk, ev->widget);
    snprintf(c->widget, sizeof c->widget, "%s", ev->widget); /* the event's strings outlive the destroy */
    c->after++;
    return true;
}

/* A dialog's button closes the dialog and a binding's function destroys its widget: each function runs to its end
 * and its command is gone after the next update (inside the function it is still listed). */
static void test_a_callback_can_destroy_its_own_owner(Tkc *tk)
{
    start(tk);
    size_t before = count_commands(tk);
    const char *dlg = TKW(tk, "toplevel", ".", "dlg", "-width", "10");
    TKC(tk, "wm", "withdraw", dlg);
    Closer c = {tk, dlg, NULL, 0, 0, 0, ""};
    c.cmd = tkc_command(tk, dlg, close_owner, &c);
    const char *b = TKW(tk, "ttk::button", dlg, "ok", "-command", c.cmd);
    TKC(tk, b, "invoke");
    CHECK(c.ran == 1 && c.after == 1 && !c.gone_inside);
    TKC(tk, "winfo", "exists", dlg);
    CHECK_STR_EQ(tkc_result(tk), "0");
    tkc_update(tk);
    TKC(tk, "info", "commands", c.cmd);
    CHECK_STR_EQ(tkc_result(tk), "");
    CHECK(count_commands(tk) == before);

    Closer w = {tk, NULL, NULL, 0, 0, 0, ""};
    const char *f = TKW(tk, "ttk::frame", ".", "victim", "-width", "10");
    tkc_bind(tk, f, "<<Kill>>", false, close_widget, &w);
    CHECK(count_commands(tk) == before + 1);
    TKC(tk, "event", "generate", f, "<<Kill>>");
    CHECK(w.ran == 1 && w.after == 1);
    CHECK_STR_EQ(w.widget, f);
    TKC(tk, "winfo", "exists", f);
    CHECK_STR_EQ(tkc_result(tk), "0");
    tkc_update(tk);
    CHECK(count_commands(tk) == before);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    Tkc *tk;
    bool rebind; /* true: tkc_bind without add on the same widget and event; false: tkc_destroy of the widget */
    int ran;
    Seen *second, *third;
} Link;

static bool first_link(void *ctx, const TkcEvent *ev)
{
    Link *l = ctx;
    l->ran++;
    if (l->rebind) tkc_bind(l->tk, ev->widget, "<<Chain>>", false, on_ev, l->third);
    else tkc_destroy(l->tk, ev->widget);
    return false; /* no break: Tk goes on to the second line of the "+" chain */
}

/* Two functions bound with add on one widget and one event; the first destroys the widget, or binds the event again
 * without add, and does not break. The second line of the chain finds its command dead: it runs nothing, no message
 * reaches the handler, and after an update the commands are back to where they were. */
static void test_a_chain_link_that_drops_the_next_one(Tkc *tk)
{
    start(tk);
    size_t before = count_commands(tk);
    Seen second = {0}, third = {0};
    Link l = {tk, false, 0, &second, &third};
    const char *f = TKW(tk, "ttk::frame", ".", "chain", "-width", "10");
    tkc_bind(tk, f, "<<Chain>>", true, first_link, &l);
    tkc_bind(tk, f, "<<Chain>>", true, on_ev, &second);
    TKC(tk, "event", "generate", f, "<<Chain>>");
    CHECK(l.ran == 1 && second.seen == 0);
    tkc_update(tk);
    CHECK_INT_EQ(handled, 0);
    CHECK(count_commands(tk) == before);

    l.rebind = true;
    l.ran = 0;
    f = TKW(tk, "ttk::frame", ".", "chain", "-width", "10");
    tkc_bind(tk, f, "<<Chain>>", true, first_link, &l);
    tkc_bind(tk, f, "<<Chain>>", true, on_ev, &second);
    TKC(tk, "event", "generate", f, "<<Chain>>");
    CHECK(l.ran == 1 && second.seen == 0 && third.seen == 0);
    tkc_update(tk);
    CHECK_INT_EQ(handled, 0);
    CHECK(count_commands(tk) == before + 1); /* the binding the first one made */
    TKC(tk, "event", "generate", f, "<<Chain>>");
    CHECK(l.ran == 1 && second.seen == 0 && third.seen == 1);
    tkc_destroy(tk, f);
    CHECK(count_commands(tk) == before);
}

/* tkc_destroy of "" or of a path without a leading "." destroys what Tk destroys and deletes no command. */
static void test_a_path_without_a_dot_deletes_no_command(Tkc *tk)
{
    int n = 0;
    start(tk);
    const char *w = TKW(tk, "ttk::frame", ".", "kept", "-width", "10");
    const char *c = tkc_command(tk, w, bump, &n);
    const char *x = tkc_command(tk, "x", bump, &n);
    tkc_destroy(tk, "");
    tkc_destroy(tk, "x");
    TKC(tk, "winfo", "exists", w);
    CHECK_STR_EQ(tkc_result(tk), "1");
    TKC(tk, "info", "commands", c);
    CHECK_STR_EQ(tkc_result(tk), c);
    TKC(tk, "info", "commands", x);
    CHECK_STR_EQ(tkc_result(tk), x);
    tkc_destroy(tk, w);
    TKC(tk, "info", "commands", c);
    CHECK_STR_EQ(tkc_result(tk), "");
    CHECK_INT_EQ(handled, 0);
}

/* tkc_destroy of "." deletes the commands of the owners that start with "." and no other. */
static void test_destroying_the_root_spares_owners_without_a_dot(void)
{
    int n = 0;
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    CHECK(tk != NULL);
    if (!tk) {
        free(err);
        return;
    }
    start(tk);
    const char *w = TKW(tk, "ttk::frame", ".", "w", "-width", "10");
    const char *under = tkc_command(tk, w, bump, &n);
    const char *never = tkc_command(tk, "nowidget", bump, &n);
    const char *none = tkc_command(tk, NULL, bump, &n);
    tkc_destroy(tk, ".");
    TKC(tk, "info", "commands", under);
    CHECK_STR_EQ(tkc_result(tk), "");
    TKC(tk, "info", "commands", never);
    CHECK_STR_EQ(tkc_result(tk), never);
    TKC(tk, "info", "commands", none);
    CHECK_STR_EQ(tkc_result(tk), none);
    CHECK_INT_EQ(handled, 0);
    tkc_free(tk);
}

typedef struct {
    Tkc *tk;
    const char *widget, *owned;
    int listed_inside; /* "info commands" of the owned command after the update inside */
} Progress;

static void destroy_then_update(void *ctx)
{
    Progress *p = ctx;
    tkc_destroy(p->tk, p->widget); /* its commands are marked dead and flush_dead is scheduled */
    tkc_update(p->tk);             /* flush_dead runs at depth 1 and parks the Tkc */
    TKC(p->tk, "info", "commands", p->owned);
    p->listed_inside = !strcmp(tkc_result(p->tk), p->owned);
}

/* A command destroys a widget that owns commands, then calls tkc_update from inside itself (progress during a long
 * job): the dead commands stay listed and run nothing until the outermost entry has ended; one tkc_update after it
 * deletes them, and tkc_free afterwards leaves no Tkc waiting (an entry of another Tkc then runs as usual). */
static void test_an_update_inside_a_callback_defers_the_deletion(Tkc *other)
{
    int n = 0;
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    CHECK(tk != NULL);
    if (!tk) {
        free(err);
        return;
    }
    start(tk);
    size_t before = count_commands(tk);
    const char *w = TKW(tk, "ttk::frame", ".", "job", "-width", "10");
    Progress p = {tk, w, tkc_command(tk, w, bump, &n), 0};
    tkc_bind(tk, w, "<<Tick>>", false, on_ev, &(Seen){0});
    const char *run = tkc_command(tk, NULL, destroy_then_update, &p);
    CHECK(count_commands(tk) == before + 3);
    TKC(tk, run);
    CHECK(p.listed_inside);
    CHECK_INT_EQ(handled, 0);
    TKC(tk, "info", "commands", p.owned);
    CHECK_STR_EQ(tkc_result(tk), p.owned); /* still listed between the end of the entry and the update */
    TKC(tk, p.owned);
    CHECK_INT_EQ(n, 0); /* dead: runs nothing */
    tkc_update(tk);
    CHECK(count_commands(tk) == before + 1); /* run, which has no owner, stays */
    CHECK_INT_EQ(handled, 0);
    tkc_free(tk);

    int m = 0;
    start(other);
    TKC(other, tkc_command(other, NULL, bump, &m));
    tkc_update(other);
    CHECK_INT_EQ(m, 1);
    CHECK_INT_EQ(handled, 0);
}

static void frees_its_tkc(void *ctx)
{
    tkc_free(ctx);
}

/* tkc_free inside a callback of the same Tkc dies: the handler has the message and the Tkc still works. */
static void test_tkc_free_inside_a_callback_dies(Tkc *tk)
{
    start(tk);
    TKC(tk, tkc_command(tk, NULL, frees_its_tkc, tk));
    CHECK_STR_EQ(msg, "tk: tkc_free inside a callback of the same Tkc");
    TKC(tk, "winfo", "exists", ".");
    CHECK_STR_EQ(tkc_result(tk), "1");
}

typedef struct {
    Tkc *tk;
    TkcTimer *slot;
    int n, limit;
} Poller;

static void poll_again(void *ctx)
{
    Poller *p = ctx;
    p->n++;
    if (p->n < p->limit) tkc_after(p->tk, &p->slot, 1, poll_again, p);
}

static void arm_and_cancel(void *ctx)
{
    Poller *p = ctx;
    p->n++;
    tkc_after_cancel(p->tk, &p->slot); /* NULL already: nothing */
    tkc_after(p->tk, &p->slot, 1, arm_and_cancel, p);
    tkc_after_cancel(p->tk, &p->slot);
}

/* A polling loop arms its own slot from inside its function, and a function arms its slot and cancels it. */
static void test_a_timer_can_arm_and_cancel_its_own_slot(Tkc *tk)
{
    start(tk);
    Poller p = {tk, NULL, 0, 3};
    tkc_after(tk, &p.slot, 1, poll_again, &p);
    for (int i = 0; i < 3 && p.n < 3; i++) pump(tk, &p.n);
    CHECK(p.n == 3 && p.slot == NULL);
    Sleep(50);
    tkc_update(tk);
    CHECK_INT_EQ(p.n, 3);

    Poller q = {tk, NULL, 0, 0};
    tkc_after(tk, &q.slot, 1, arm_and_cancel, &q);
    pump(tk, &q.n);
    CHECK(q.n == 1 && q.slot == NULL);
    Sleep(50);
    tkc_update(tk);
    CHECK_INT_EQ(q.n, 1);
    CHECK_INT_EQ(handled, 0);
}

/* 100 rebinds without add leave one command and only the last function runs; 100 widgets made with a command and a
 * binding and destroyed leave none. */
static void test_rebinding_and_destroying_leave_no_commands(Tkc *tk)
{
    static Seen seen[100];
    int n = 0;
    start(tk);
    memset(seen, 0, sizeof seen);
    size_t before = count_commands(tk);
    for (int i = 0; i < 100; i++) tkc_bind(tk, ".", "<<Re>>", false, on_ev, &seen[i]);
    CHECK(count_commands(tk) == before + 1);
    TKC(tk, "event", "generate", ".", "<<Re>>");
    int earlier = 0;
    for (int i = 0; i < 99; i++) earlier += seen[i].seen;
    CHECK(earlier == 0 && seen[99].seen == 1);
    TKC(tk, "bind", ".", "<<Re>>", "");

    size_t mid = count_commands(tk);
    for (int i = 0; i < 100; i++) {
        const char *path = tkc_path(tk, ".", "w");
        TKC(tk, "ttk::button", path, "-command", tkc_command(tk, path, bump, &n));
        tkc_bind(tk, path, "<<Hit>>", false, on_ev, &seen[0]);
        TKC(tk, path, "invoke");
        tkc_destroy(tk, path);
    }
    CHECK_INT_EQ(n, 100);
    CHECK(count_commands(tk) == mid);
}

static int late_fires; /* what fired after its Tkc was freed */

static void late(void *ctx)
{
    (void)ctx;
    late_fires++;
}

static bool late_ev(void *ctx, const TkcEvent *ev)
{
    (void)ctx;
    (void)ev;
    late_fires++;
    return false;
}

/* tkc_free with a timer pending, a trace set and commands and bindings alive: nothing fires into the freed Tkc (and
 * no <Destroy> binding runs during tkc_free); a second Tkc made afterwards pumps events. */
static void test_free_with_work_pending(void)
{
    static TkcTimer *slot;
    char *err = NULL;
    Tkc *a = tkc_new(true, &err);
    CHECK(a != NULL);
    if (!a) {
        free(err);
        return;
    }
    start(a);
    late_fires = 0;
    tkc_after(a, &slot, 1, late, NULL);
    tkc_after(a, NULL, 1, late, NULL);
    const char *v = tkc_var(a, "pending");
    tkc_var_trace(a, v, late, NULL);
    const char *f = TKW(a, "ttk::frame", ".", "f", "-width", "10");
    TKC(a, "ttk::button", tkc_path(a, f, "b"), "-command", tkc_command(a, f, late, NULL));
    tkc_command(a, NULL, late, NULL);
    tkc_bind(a, "all", "<Destroy>", false, late_ev, NULL);
    tkc_bind(a, f, "<Destroy>", true, late_ev, NULL);
    tkc_free(a);
    CHECK(slot == NULL);
    CHECK_INT_EQ(late_fires, 0);

    Tkc *b = tkc_new(true, &err);
    CHECK(b != NULL);
    if (!b) {
        free(err);
        return;
    }
    start(b);
    int n = 0;
    tkc_after(b, NULL, 20, bump, &n);
    pump(b, &n); /* waits for the timer itself */
    CHECK_INT_EQ(n, 1);
    CHECK_INT_EQ(late_fires, 0);
    CHECK_INT_EQ(handled, 0);
    tkc_free(b);
}

static int handler_calls;

static void dying_handler(void *ctx, const char *m)
{
    (void)ctx;
    (void)m;
    handler_calls++;
    util_die("the handler fails too");
}

/* A die inside the error handler: the handler's die is caught as well (a line on stderr), the entry returns to Tk
 * as a success, the hook is put back, and the next die reaches a working handler. */
static void test_a_die_inside_the_error_handler(Tkc *tk)
{
    start(tk);
    void (*before)(const char *) = util_die_hook;
    handler_calls = 0;
    tkc_set_error_handler(tk, dying_handler, NULL);
    const char *d = tkc_command(tk, NULL, dies, NULL);
    printf("(a line \"error: the error handler died: ...\" follows on stderr)\n");
    fflush(stdout);
    CHECK(TKC_TRY(tk, d));
    fflush(stderr);
    CHECK_INT_EQ(handler_calls, 1);
    CHECK(util_die_hook == before);
    tkc_set_error_handler(tk, record, msg);
    TKC(tk, d);
    CHECK_STR_EQ(msg, "boom 7");
    CHECK(util_die_hook == before);
}

static void expr_inside(void *ctx)
{
    TKC(ctx, "expr", "1+1");
}

/* A trace whose function dies: the write stands, tkc_var_set returns, the handler has the message. A trace that runs
 * commands leaves the writer's tkc_result as it was. */
static void test_a_die_in_a_trace(Tkc *tk)
{
    start(tk);
    void (*before)(const char *) = util_die_hook;
    const char *v = tkc_var(tk, "dying");
    tkc_var_trace(tk, v, dies, NULL);
    tkc_var_set(tk, v, "kept");
    CHECK_STR_EQ(msg, "boom 7");
    CHECK(util_die_hook == before);
    CHECK_STR_EQ(tkc_var_get(tk, v), "kept");
    msg[0] = '\0';
    CHECK(TKC_TRY(tk, "set", v, "again") && !strcmp(msg, "boom 7"));

    const char *w = tkc_var(tk, "busy");
    tkc_var_trace(tk, w, expr_inside, tk);
    TKC(tk, "expr", "6*7");
    const char *r = tkc_result(tk);
    tkc_var_set(tk, w, "x");
    CHECK_STR_EQ(tkc_result(tk), "42");
    CHECK(r == tkc_result(tk));
}

static void bump_and_die(void *ctx)
{
    bump(ctx);
    util_die("boom %d", 7);
}

/* A timer whose function dies: its slot is NULL, the handler has the message, the hook is put back. */
static void test_a_die_in_a_timer(Tkc *tk)
{
    int n = 0;
    TkcTimer *slot = NULL;
    start(tk);
    void (*before)(const char *) = util_die_hook;
    tkc_after(tk, &slot, 1, bump_and_die, &n);
    pump(tk, &n);
    CHECK(n == 1 && slot == NULL);
    CHECK_STR_EQ(msg, "boom 7");
    CHECK(util_die_hook == before);
}

typedef struct {
    Tkc *tk;
    const char *self;
    int level, deepest, returned;
} Nest;

static void nest(void *ctx)
{
    Nest *s = ctx;
    int mine = ++s->level;
    if (mine > s->deepest) s->deepest = mine;
    if (mine == 16) util_die("deep %d", mine);
    TKC(s->tk, s->self);
    s->returned++;
}

/* 16 nested entries each have a recovery point: a die in the 16th returns to the 15th, and the 15 outer ones end. */
static void test_sixteen_nested_entries_recover(Tkc *tk)
{
    start(tk);
    Nest s = {tk, NULL, 0, 0, 0};
    s.self = tkc_command(tk, NULL, nest, &s);
    TKC(tk, s.self);
    CHECK(s.deepest == 16 && s.returned == 15);
    CHECK_STR_EQ(msg, "deep 16");
}

/* A Tcl background error (an after script that fails) goes to the error handler, not to Tk's dialog. */
static void test_a_background_error_goes_to_the_handler(Tkc *tk)
{
    start(tk);
    TKC(tk, "after", "0", "error {late trouble}");
    for (int i = 0; i < 400 && !handled; i++) {
        tkc_update(tk);
        if (!handled) Sleep(5);
    }
    CHECK_INT_EQ(handled, 1);
    CHECK_STR_EQ(msg, "late trouble");
}

typedef struct {
    StrBuf log;
} ArgsLog;

static void note_args(void *ctx, int argc, const char *const *argv)
{
    ArgsLog *a = ctx;
    sb_printf(&a->log, "%d:", argc);
    for (int i = 0; i < argc; i++) sb_printf(&a->log, "<%s>", argv[i]);
}

static void test_a_command_gets_the_words_tk_appends(Tkc *tk)
{
    start(tk);
    ArgsLog a;
    sb_init(&a.log);
    const char *c = tkc_command_args(tk, NULL, note_args, &a);
    TKC(tk, c);
    CHECK_STR_EQ(a.log.s, "0:");
    TKC(tk, c, "0.25", "0.75");
    CHECK_STR_EQ(a.log.s, "0:2:<0.25><0.75>");
    sb_clear(&a.log);
    TKC(tk, c, "a b", "{", "$x [y]", "");
    CHECK_STR_EQ(a.log.s, "4:<a b><{><$x [y]><>");
    sb_free(&a.log);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    Tkc *tk;
    TkcTimer *slot;
    int n;
    int limit;
} IdleArm;

static void idle_rearm(void *ctx)
{
    IdleArm *p = ctx;
    p->n++;
    if (p->n < p->limit) tkc_after_idle(p->tk, &p->slot, idle_rearm, p);
}

static void test_an_idle_call_runs_once_when_tk_is_idle(Tkc *tk)
{
    int n = 0;
    TkcTimer *slot = NULL;
    start(tk);
    tkc_after_idle(tk, &slot, bump, &n);
    CHECK(slot != NULL && n == 0);
    TKC(tk, "update", "idletasks");
    CHECK(slot == NULL && n == 1);
    TKC(tk, "update", "idletasks");
    CHECK_INT_EQ(n, 1);

    tkc_after_idle(tk, &slot, bump, &n);
    tkc_after_cancel(tk, &slot);
    CHECK(slot == NULL);
    TKC(tk, "update", "idletasks");
    CHECK_INT_EQ(n, 1);

    IdleArm arm = {tk, NULL, 0, 5};
    tkc_after_idle(tk, &arm.slot, idle_rearm, &arm);
    TKC(tk, "update", "idletasks");
    CHECK(arm.n == 1 && arm.slot != NULL);
    TKC(tk, "update", "idletasks");
    CHECK(arm.n == 2 && arm.slot != NULL);
    tkc_after_cancel(tk, &arm.slot);
    CHECK(arm.slot == NULL);
    CHECK_INT_EQ(handled, 0);

    char *err = NULL;
    Tkc *b = tkc_new(true, &err);
    CHECK(b != NULL);
    if (!b) {
        free(err);
        return;
    }
    start(b);
    late_fires = 0;
    TkcTimer *pending = NULL;
    tkc_after_idle(b, &pending, late, NULL);
    CHECK(pending != NULL);
    tkc_free(b);
    CHECK(pending == NULL);
    CHECK_INT_EQ(late_fires, 0);
}

typedef struct {
    Tkc *tk;
    const char *var;
    int calls;
} DropTrace;

static void drop_own_var(void *ctx)
{
    DropTrace *d = ctx;
    d->calls++;
    tkc_var_drop(d->tk, d->var);
}

static size_t count_vars(Tkc *tk)
{
    TKC(tk, "info", "vars", "::mv::*");
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static void test_a_dropped_variable_has_no_trace(Tkc *tk)
{
    int n = 0;
    start(tk);
    const char *v = tkc_var(tk, "goto_var");
    tkc_var_trace(tk, v, bump, &n);
    tkc_var_set(tk, v, "a");
    CHECK_INT_EQ(n, 1);
    tkc_var_drop(tk, v);
    TKC(tk, "info", "exists", v);
    CHECK_STR_EQ(tkc_result(tk), "0");
    TKC(tk, "set", v, "b");
    CHECK_INT_EQ(n, 1);
    TKC(tk, "unset", "-nocomplain", v);
    tkc_var_drop(tk, "::not_from_tkc_var"); /* no-op */

    int second = 0;
    const char *v2 = tkc_var(tk, "self_drop");
    DropTrace dt = {tk, v2, 0};
    /* Tcl runs the most recently added trace first, so register second before drop_own_var. */
    tkc_var_trace(tk, v2, bump, &second);
    tkc_var_trace(tk, v2, drop_own_var, &dt);
    tkc_var_set(tk, v2, "x");
    CHECK(dt.calls == 1 && second == 0);
    TKC(tk, "info", "exists", v2);
    CHECK_STR_EQ(tkc_result(tk), "0");

    size_t before = count_vars(tk);
    for (int i = 0; i < 1000; i++) {
        int m = 0;
        const char *tmp = tkc_var(tk, "round_var");
        tkc_var_trace(tk, tmp, bump, &m);
        tkc_var_drop(tk, tmp);
    }
    CHECK(count_vars(tk) == before);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    Tkc *tk;
    const char *target;
    int *log;
    int id;
} DestroyChain;

static void log_id(void *ctx)
{
    DestroyChain *dc = ctx;
    dc->log[dc->id]++;
}

static void destroy_other(void *ctx)
{
    DestroyChain *dc = ctx;
    dc->log[dc->id]++;
    tkc_destroy(dc->tk, dc->target);
}

static void test_on_destroy_runs_once_however_the_widget_goes(Tkc *tk)
{
    start(tk);

    int c1 = 0;
    const char *f1 = TKW(tk, "ttk::frame", ".", "od1", "-width", "10");
    tkc_on_destroy(tk, f1, bump, &c1);
    tkc_destroy(tk, f1);
    CHECK_INT_EQ(c1, 1);

    int c2 = 0;
    const char *outer_f = TKW(tk, "ttk::frame", ".", "od_outer", "-width", "10");
    const char *inner_f = TKW(tk, "ttk::frame", outer_f, "od_inner", "-width", "5");
    tkc_on_destroy(tk, inner_f, bump, &c2);
    tkc_destroy(tk, outer_f);
    CHECK_INT_EQ(c2, 1);

    int c3 = 0;
    const char *f3 = TKW(tk, "ttk::frame", ".", "od3", "-width", "10");
    tkc_on_destroy(tk, f3, bump, &c3);
    TKC(tk, "destroy", f3);
    CHECK_INT_EQ(c3, 1);

    int top_hits = 0;
    const char *top = TKW(tk, "toplevel", ".", "od_top", "-width", "10");
    TKC(tk, "wm", "withdraw", top);
    TKW(tk, "ttk::frame", top, "c1", "-width", "5");
    TKW(tk, "ttk::frame", top, "c2", "-width", "5");
    TKW(tk, "ttk::frame", top, "c3", "-width", "5");
    tkc_on_destroy(tk, top, bump, &top_hits);
    tkc_destroy(tk, top);
    CHECK_INT_EQ(top_hits, 1);

    Seen before_b = {0}, after_b = {0};
    int mid_hits = 0;
    const char *f4 = TKW(tk, "ttk::frame", ".", "od4", "-width", "10");
    tkc_bind(tk, f4, "<Destroy>", false, on_ev, &before_b);
    tkc_on_destroy(tk, f4, bump, &mid_hits);
    tkc_bind(tk, f4, "<Destroy>", true, on_ev, &after_b);
    tkc_destroy(tk, f4);
    CHECK(before_b.seen == 1 && mid_hits == 1 && after_b.seen == 1);

    int chain_hits[2] = {0, 0};
    const char *fa = TKW(tk, "ttk::frame", ".", "oda", "-width", "10");
    const char *fb = TKW(tk, "ttk::frame", ".", "odb", "-width", "10");
    DestroyChain dc_a = {tk, fb, chain_hits, 0};
    DestroyChain dc_b = {tk, NULL, chain_hits, 1};
    tkc_on_destroy(tk, fa, destroy_other, &dc_a);
    tkc_on_destroy(tk, fb, log_id, &dc_b);
    tkc_destroy(tk, fa);
    CHECK(chain_hits[0] == 1 && chain_hits[1] == 1);

    int two_a = 0, two_b = 0;
    const char *f5 = TKW(tk, "ttk::frame", ".", "od5", "-width", "10");
    tkc_on_destroy(tk, f5, bump, &two_a);
    tkc_on_destroy(tk, f5, bump, &two_b);
    tkc_destroy(tk, f5);
    CHECK(two_a == 1 && two_b == 1);

    char *err = NULL;
    Tkc *other = tkc_new(true, &err);
    CHECK(other != NULL);
    if (!other) {
        free(err);
        return;
    }
    start(other);
    late_fires = 0;
    const char *fw = TKW(other, "ttk::frame", ".", "od_free", "-width", "10");
    tkc_on_destroy(other, fw, late, NULL);
    tkc_free(other);
    CHECK_INT_EQ(late_fires, 0);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    int count;
    TkcMsgKind kind;
    char parent[64], title[64], msg[128];
    TkcMsgResult reply;
} MsgHookLog;

static TkcMsgResult fake_msg_hook(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *m)
{
    MsgHookLog *log = ctx;
    log->count++;
    log->kind = kind;
    snprintf(log->parent, sizeof log->parent, "%s", parent);
    snprintf(log->title, sizeof log->title, "%s", title);
    snprintf(log->msg, sizeof log->msg, "%s", m);
    return log->reply;
}

static void test_msg_hook_and_var_untrace(Tkc *tk)
{
    start(tk);
    MsgHookLog log = {0};
    tkc_set_msg_hook(tk, fake_msg_hook, &log);

    log.reply = TKC_MSG_OK;
    tkc_msg_info(tk, NULL, "Info", "hello {a} $b [c]");
    CHECK_INT_EQ(log.count, 1);
    CHECK_INT_EQ(log.kind, TKC_MSG_INFO);
    CHECK_STR_EQ(log.parent, ".");
    CHECK_STR_EQ(log.title, "Info");
    CHECK_STR_EQ(log.msg, "hello {a} $b [c]");

    tkc_msg_error(tk, ".dlg", "Err", "bad");
    CHECK_INT_EQ(log.count, 2);
    CHECK_INT_EQ(log.kind, TKC_MSG_ERROR);
    CHECK_STR_EQ(log.parent, ".dlg");

    log.reply = TKC_MSG_YES;
    CHECK(tkc_msg_yesno(tk, NULL, "Ask", "Continue?"));
    CHECK_INT_EQ(log.kind, TKC_MSG_YESNO);

    log.reply = TKC_MSG_NO;
    CHECK(!tkc_msg_yesno(tk, NULL, "Ask", "Continue?"));
    CHECK_INT_EQ(tkc_msg_yesnocancel(tk, NULL, "Save", "Save first?"), TKC_MSG_NO);
    CHECK_INT_EQ(log.kind, TKC_MSG_YESNOCANCEL);

    log.reply = TKC_MSG_CANCEL;
    CHECK_INT_EQ(tkc_msg_yesnocancel(tk, NULL, "Save", "Save first?"), TKC_MSG_CANCEL);
    tkc_set_msg_hook(tk, NULL, NULL);

    /* tkc_var_untrace removes only the matching (fn, ctx) trace while leaving sibling traces active */
    const char *v = tkc_var(tk, "untrace_var");
    int a = 0, b = 0;
    tkc_var_trace(tk, v, bump, &a);
    tkc_var_trace(tk, v, bump, &b);
    tkc_var_set(tk, v, "1");
    CHECK(a == 1 && b == 1);
    tkc_var_untrace(tk, v, bump, &a);
    tkc_var_set(tk, v, "2");
    CHECK(a == 1 && b == 2);
    tkc_var_untrace(tk, v, bump, &b);
    tkc_var_drop(tk, v);
    CHECK_INT_EQ(handled, 0);
}

static size_t count_images(Tkc *tk)
{
    TKC(tk, "image", "names");
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static bool image_exists(Tkc *tk, const char *name)
{
    TKC(tk, "image", "names");
    StrList l = tkc_result_list(tk);
    bool found = false;
    for (size_t i = 0; i < l.n; i++) {
        if (!strcmp(l.v[i], name)) {
            found = true;
            break;
        }
    }
    strlist_free(&l);
    return found;
}

static void test_photo_png_reads_back_its_pixels(Tkc *tk)
{
    static const uint8_t rgba[2 * 2 * 4] = {
        0, 0, 0, 0,       10, 20, 30, 255,
        40, 50, 60, 255,  70, 80, 90, 255,
    };
    start(tk);
    size_t len = 0;
    uint8_t *png = pl_dat_rgba_to_png_bytes(2, 2, rgba, &len);
    CHECK(png != NULL && len > 0);
    TkcImage *slot = NULL;
    const char *name = tkc_photo_png(tk, &slot, png, len);
    free(png);
    CHECK(slot != NULL);
    CHECK_STR_EQ(tkc_image_name(slot), name);
    TKC(tk, "image", "width", name);
    CHECK_STR_EQ(tkc_result(tk), "2");
    TKC(tk, "image", "height", name);
    CHECK_STR_EQ(tkc_result(tk), "2");
    TKC(tk, "image", "type", name);
    CHECK_STR_EQ(tkc_result(tk), "photo");
    TKC(tk, name, "get", "1", "0");
    CHECK_STR_EQ(tkc_result(tk), "10 20 30");
    TKC(tk, name, "transparency", "get", "0", "0");
    CHECK_STR_EQ(tkc_result(tk), "1");
    TKC(tk, name, "transparency", "get", "1", "0");
    CHECK_STR_EQ(tkc_result(tk), "0");
    tkc_image_delete(tk, &slot);
    CHECK_INT_EQ(handled, 0);
}

static void test_photo_png_on_a_used_slot_deletes_the_old_image(Tkc *tk)
{
    static const uint8_t rgba[4] = {12, 34, 56, 255};
    start(tk);
    size_t len = 0;
    uint8_t *png = pl_dat_rgba_to_png_bytes(1, 1, rgba, &len);
    CHECK(png != NULL && len > 0);
    TkcImage *slot = NULL;
    const char *first = tkc_photo_png(tk, &slot, png, len);
    CHECK(image_exists(tk, first));
    const char *second = tkc_photo_png(tk, &slot, png, len);
    free(png);
    CHECK(slot != NULL);
    CHECK_STR_EQ(tkc_image_name(slot), second);
    CHECK(strcmp(first, second) != 0);
    CHECK(!image_exists(tk, first));
    CHECK(image_exists(tk, second));
    tkc_image_delete(tk, &slot);
    CHECK_INT_EQ(handled, 0);
}

static void test_image_delete_removes_the_name_and_clears_the_slot(Tkc *tk)
{
    static const uint8_t rgba[4] = {99, 88, 77, 255};
    start(tk);
    size_t len = 0;
    uint8_t *png = pl_dat_rgba_to_png_bytes(1, 1, rgba, &len);
    CHECK(png != NULL && len > 0);
    TkcImage *slot = NULL;
    const char *name = tkc_photo_png(tk, &slot, png, len);
    free(png);
    CHECK(image_exists(tk, name));
    tkc_image_delete(tk, &slot);
    CHECK(slot == NULL);
    CHECK(!image_exists(tk, name));
    tkc_image_delete(tk, &slot);
    tkc_image_delete(NULL, &slot);
    CHECK(slot == NULL);
    CHECK_INT_EQ(handled, 0);
}

typedef struct {
    Tkc *tk;
    TkcImage *slot;
} BadPngCtx;

static void make_bad_png(void *ctx)
{
    static const uint8_t junk[8] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
    BadPngCtx *b = ctx;
    tkc_photo_png(b->tk, &b->slot, junk, sizeof junk);
}

static void test_unreadable_png_dies_in_a_callback_and_the_window_stays(Tkc *tk)
{
    static const uint8_t rgba[4] = {1, 2, 3, 255};
    start(tk);
    size_t before = count_images(tk);
    BadPngCtx b = {tk, NULL};
    const char *cmd = tkc_command(tk, NULL, make_bad_png, &b);
    TKC(tk, cmd);
    CHECK_INT_EQ(handled, 1);
    CHECK(!strncmp(msg, "tk: ", 4));
    CHECK(b.slot == NULL);
    TKC(tk, "winfo", "exists", ".");
    CHECK_STR_EQ(tkc_result(tk), "1");
    CHECK(count_images(tk) == before);

    /* Also when the slot already held an image: old image is deleted and slot ends NULL. */
    size_t len = 0;
    uint8_t *png = pl_dat_rgba_to_png_bytes(1, 1, rgba, &len);
    const char *prev = tkc_photo_png(tk, &b.slot, png, len);
    free(png);
    CHECK(image_exists(tk, prev));
    msg[0] = '\0';
    TKC(tk, cmd);
    CHECK_INT_EQ(handled, 2);
    CHECK(!strncmp(msg, "tk: ", 4));
    CHECK(b.slot == NULL);
    CHECK(!image_exists(tk, prev));
    CHECK(count_images(tk) == before);
}

static void test_tkc_free_deletes_the_images_and_clears_their_slots(void)
{
    static const uint8_t rgba[4] = {5, 6, 7, 255};
    char *err = NULL;
    Tkc *b = tkc_new(true, &err);
    CHECK(b != NULL);
    if (!b) {
        free(err);
        return;
    }
    start(b);
    size_t len = 0;
    uint8_t *png = pl_dat_rgba_to_png_bytes(1, 1, rgba, &len);
    CHECK(png != NULL && len > 0);
    TkcImage *s1 = NULL, *s2 = NULL;
    const char *n1 = tkc_photo_png(b, &s1, png, len);
    const char *n2 = tkc_photo_png(b, &s2, png, len);
    free(png);
    CHECK(s1 != NULL && s2 != NULL);
    CHECK(image_exists(b, n1) && image_exists(b, n2));
    tkc_free(b);
    CHECK(s1 == NULL && s2 == NULL);
    /* After tkc_free, deleting a NULL slot must not read b. */
    tkc_image_delete(b, &s1);
    tkc_image_delete(b, &s2);
    CHECK_INT_EQ(handled, 0);
}

void suite_tkc_events(void)
{
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    CHECK(tk != NULL);
    if (!tk) {
        printf("tkc_new: %s\n", err ? err : "?");
        free(err);
        return;
    }
    test_a_command_runs_its_function(tk);
    test_a_binding_gets_the_event_and_can_break(tk);
    test_destroying_the_owner_drops_its_commands(tk);
    test_a_callback_can_destroy_its_own_owner(tk);
    test_a_timer_can_arm_and_cancel_its_own_slot(tk);
    test_rebinding_and_destroying_leave_no_commands(tk);
    test_a_die_inside_the_error_handler(tk);
    test_a_die_in_a_trace(tk);
    test_a_die_in_a_timer(tk);
    test_sixteen_nested_entries_recover(tk);
    test_a_background_error_goes_to_the_handler(tk);
    test_a_chain_link_that_drops_the_next_one(tk);
    test_a_path_without_a_dot_deletes_no_command(tk);
    test_tkc_free_inside_a_callback_dies(tk);
    test_an_update_inside_a_callback_defers_the_deletion(tk);
    test_a_command_gets_the_words_tk_appends(tk);
    test_an_idle_call_runs_once_when_tk_is_idle(tk);
    test_a_dropped_variable_has_no_trace(tk);
    test_on_destroy_runs_once_however_the_widget_goes(tk);
    test_msg_hook_and_var_untrace(tk);
    test_photo_png_reads_back_its_pixels(tk);
    test_photo_png_on_a_used_slot_deletes_the_old_image(tk);
    test_image_delete_removes_the_name_and_clears_the_slot(tk);
    test_unreadable_png_dies_in_a_callback_and_the_window_stays(tk);
    tkc_free(tk);
    test_free_with_work_pending();
    test_destroying_the_root_spares_owners_without_a_dot();
    test_tkc_free_deletes_the_images_and_clears_their_slots();
}
