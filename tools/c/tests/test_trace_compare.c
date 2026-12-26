/* trace_compare (cmd/trace_compare.c): the first tick where the runner's preview of one move leaves the game's trace of it.
 * No game run: the test builds the preview of Ryu's Hadouken (LP), writes the trace the game would print if it played exactly
 * that preview (the JOB and PASS lines, a T and a P1 line per tick, the E lines of the Hadouken's work and of a work of P1 that
 * stays), and runs the built program on it. The trace that follows the preview gives MATCH; the same trace with one value moved
 * on a known tick gives that tick. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "editor_data.h"
#include "move_preview.h"
#include "proc.h"
#include "test.h"
#include "util.h"

void suite_trace_compare(void);

#define TC_MOVE "sp_hadou:LP"
#define TC_LEAD 3 /* ticks of the input before the move's first animation: the program finds this offset itself */

/* what the written trace gets wrong, and from which preview tick on */
typedef enum { TC_NONE, TC_Y_SHIFT, TC_ANIM_EARLY, TC_SHOT_X_SHIFT } TcDefect;

static bool preview_of_move(MovePreview *p)
{
    CharSourceData cd = {0};
    McCatalog *cat = NULL;
    EdMoves moves = {0};
    FdPlDatCharData data = {0};
    char *err = NULL, *reason = NULL, *od;
    bool ok = false;
    calc_root_set(test_root());
    if (!c_data_load_character(test_root(), 0, &cd, &err)) goto out;
    od = move_catalog_override_dir(test_root());
    cat = move_catalog_build_catalog(test_root(), 0, NULL, true, NULL, od, &err);
    free(od);
    if (!cat || !editor_data_build_editor_moves(test_root(), 0, &cd, cat, NULL, NULL, &moves, &err)) goto out;
    frame_data_from_char_data(0, &cd, &data);
    for (size_t i = 0; i < moves.n && !ok; i++)
        if (!strcmp(moves.v[i].move_id, TC_MOVE))
            ok = move_preview_build_editor_status(test_root(), test_root(), &data, &moves.v[i], p, &reason) == MOVE_PREVIEW_MODELED;
out:
    free(reason);
    free(err);
    frame_data_free(&data);
    editor_data_moves_free(&moves);
    if (cat) move_catalog_catalog_free(cat);
    c_data_free(&cd);
    return ok;
}

static const MovePreviewPos *pos_at(const MovePreview *p, int tick)
{
    for (size_t i = 0; i < p->fighter_pos.n; i++)
        if (p->fighter_pos.v[i].tick == tick) return &p->fighter_pos.v[i];
    return NULL;
}

/* One tick of the trace: the T line (can P1 act?), then P1, P2 and the E lines. */
static void write_tick(StrBuf *sb, int k, int actionable, unsigned anim, double fx, double fy)
{
    sb_printf(sb, "T in=00000 st=0 atk=0 box=0 hs=0 act=%d ano=00 anim=%04x | mv=0 sa=0 hmd=0 su=0 | seg=0 clk=0 cbox=0 p2hs=0 p2st=0 p2bl=0 hy=0 x=0/0 y=0\n",
              actionable, anim);
    sb_printf(sb, "P1 k=%d act=0 x=%.2f y=%.2f cc=0 sd=0 ch=00 rnd=0000 anim=%04x fx=%.4f fy=%.4f\n", k, fx, fy, anim, fx, fy);
    sb_printf(sb, "P2 k=%d r1=0 r2=0 dm=0 st=0 act=0 vit=200 x=213.3 y=0.0 anim=0000 gb=0 wb=0 hs=0 at=0 gt=0 g1=0 fx=213.3333 fy=0.0000\n", k);
}

static char *write_trace(const MovePreview *p, TcDefect defect, int from)
{
    StrBuf sb;
    int ticks = TC_LEAD + p->total + 2;
    const MovePreviewShot *shot = p->shots.n ? &p->shots.v[0] : NULL;
    sb_init(&sb);
    sb_puts(&sb, "JOB 00 " TC_MOVE " input=236+LP guard=auto setup=close\n");
    sb_puts(&sb, "PASS " TC_MOVE " guard=0 far=1 lead=0 tight=0 setup=close\n");
    for (int k = 0; k < ticks; k++) {
        int t = k - TC_LEAD;
        const MovePreviewSpan *sp = t >= 0 ? move_preview_at(p, t) : NULL;
        const MovePreviewPos *ps = t >= 0 ? pos_at(p, t) : NULL;
        unsigned anim = sp ? ((unsigned)sp->group << 8) | ((unsigned)sp->anim & 0xff) : t < 0 ? 0x0300 : 0;
        double fx = ps && ps->x_known ? ps->x : -213.3333, fy = ps && ps->y_known ? ps->y : 0.0;
        if (defect == TC_Y_SHIFT && t >= from) fy += 5.0;
        if (defect == TC_ANIM_EARLY && t == from && sp) anim ^= 0x0100; /* another group's animation on that tick */
        write_tick(&sb, k, t < 0 || t >= p->total, anim, fx, fy);
        /* the work of P1 that stays (a shadow): it is no shot and the program must not take it for one */
        sb_printf(&sb, "E k=%d w=1 ef=0000 pl=0 r0=1 r1=0 x=-213.3 y=0.0 disp=0 hit=0 anim=1200 mw=0\n", k);
        if (shot)
            for (size_t i = 0; i < shot->ticks.n; i++) {
                const MovePreviewShotTick *r = &shot->ticks.v[i];
                double x = r->x;
                if (r->tick + TC_LEAD != k) continue;
                if (defect == TC_SHOT_X_SHIFT && r->tick >= from) x += 12.0;
                sb_printf(&sb, "E k=%d w=135 ef=0000 pl=0 r0=1 r1=0 x=%.1f y=%.1f disp=1 hit=0 anim=150b mw=0\n", k, x, r->y);
            }
    }
    sb_puts(&sb, "PASSEND " TC_MOVE " guard=0 far=1 started=1 st=0 act=0 hits=0 rec=0 p2stun=0 p2blk=0 box1=0 mv1=0 mvlast=0 mvf=0 boxf=0 land=0/0/0 dy=0.0 ast=0 chc=0\n");
    return sb_take(&sb);
}

/* Runs the built program on the trace; the exit code and the text of its standard output. */
static bool run_program(const char *trace_path, int *code, char **out)
{
    char *exe = util_path_join(test_build_dir(), "trace_compare.exe");
    const char *argv[] = {exe, "--trace", trace_path, "--char", "00", "--move", TC_MOVE, "--repo-root", test_root()};
    ProcOptions opt = {.timeout_ms = 120000, .kill_tree_on_close = true};
    ProcResult res;
    char *err = NULL;
    bool ran = proc_run(argv, sizeof argv / sizeof *argv, &opt, &res, &err, NULL);
    if (ran) {
        *out = proc_text(res.out, res.out_len, NULL);
        *code = res.code;
        if (res.code == 2) fprintf(stderr, "%s", res.err);
        proc_result_free(&res);
    } else if (err) {
        fprintf(stderr, "trace_compare: %s\n", err);
    }
    free(err);
    free(exe);
    return ran;
}

static void check_case(const MovePreview *p, const char *name, TcDefect defect, int from, int want_code, const char *want_line,
                       const char *also)
{
    char *path = util_path_join(test_tmp(), name);
    char *text = write_trace(p, defect, from), *out = NULL;
    int code = -1;
    CHECK(util_write_text(path, text));
    if (run_program(path, &code, &out)) {
        CHECK_INT_EQ(code, want_code);
        CHECK(out && strstr(out, want_line) != NULL);
        CHECK(!also || (out && strstr(out, also) != NULL));
        if (!out || !strstr(out, want_line) || (also && !strstr(out, also)))
            fprintf(stderr, "wanted %s and %s in:\n%s\n", want_line, also ? also : "-", out ? out : "(none)");
    } else {
        CHECK(false);
    }
    free(out);
    free(text);
    free(path);
}

void suite_trace_compare(void)
{
    MovePreview p = {0};
    bool ok = preview_of_move(&p);
    char offset[96];
    CHECK(ok);
    if (!ok) return;
    CHECK(p.total > 40 && p.shots.n >= 1 && p.shots.v[0].ticks.n > 30);
    CHECK(p.fighter_pos.n > 0 && pos_at(&p, 0) && pos_at(&p, 0)->x_known);

    /* the trace is the preview: every quantity is ok, and the offset the program finds is the lead */
    snprintf(offset, sizeof offset, "offset:   %d (trace k = preview tick + %d;", TC_LEAD, TC_LEAD);
    check_case(&p, "trace_compare_match.txt", TC_NONE, 0, 0, "MATCH\n", offset);

    /* the trace parts from the preview on a known tick: the program names that tick and the quantity */
    check_case(&p, "trace_compare_y.txt", TC_Y_SHIFT, 20, 1, "FIRST 20 fighter y\n", NULL);
    check_case(&p, "trace_compare_anim.txt", TC_ANIM_EARLY, 10, 1, "FIRST 10 fighter anim\n", NULL);
    check_case(&p, "trace_compare_shot.txt", TC_SHOT_X_SHIFT, 30, 1, "FIRST 30 shot 0 shl00_00_set x\n", NULL);
    move_preview_free(&p);
}
