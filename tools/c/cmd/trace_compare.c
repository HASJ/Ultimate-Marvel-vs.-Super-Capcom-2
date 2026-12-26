/* trace_compare: where the move runner's preview of one move leaves the game's own per-tick trace of it.
 *
 * usage: trace_compare --trace FILE --char ID --move MOVE_ID [--pass whiff|hit|block|N] [--bound-x U] [--bound-y U]
 *                      [--bound-shot U] [--offset auto|N] [--work N] [--repo-root DIR]
 *
 * FILE is a trace of a measuring run (MVC2_MEASURE_TRACE, ports/docs/measuring.md, "The per-tick trace lines"); its E lines
 * (MVC2_MEASURE_EF) carry the shots. ID is the character in hex and MOVE_ID the move as the job file names it
 * (tools/movelist_measure_jobs/char_XX.txt), which is the editor move's move_id: the program reads the job's JOB line and the
 * chosen PASS of the trace and builds the editor's preview of the same move (editor_data and move_preview_build_editor_status,
 * as shot_coverage does). It reads the trace and the sources; it fixes nothing. docs/cmd/trace_compare.md says what is compared
 * and how the two clocks and frames are put together. Exit 0: the preview stays inside the bounds on every compared tick;
 * 1: it leaves them (the last line is "FIRST <tick> <what>"); 2: a usage or input error. */
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "editor_data.h"
#include "gen_build.h"
#include "gen_page.h"
#include "mod_version.h"
#include "move_preview.h"
#include "util.h"

#define TC_LINE_MAX 65536

/* ---- the trace of one pass ---- */

typedef struct {
    bool have;          /* a P1 line came for this tick */
    double fx, fy;      /* P1's x and y, four decimals */
    unsigned anim;      /* P1's anim_no: the char_no the game packs as group << 8 | anim */
    int actionable;     /* the T line of the tick: P1 can act (-1: no T line) */
    bool have_p2;
    double p2x;
    int ef_more;        /* the E lines of the tick were cut at 32: how many more matched */
} TcTick;

typedef struct { int k, w, hit; double x, y; } TcEntry; /* one E line of a work of P1 */

typedef struct {
    int w, first_k, last_k;
    int hit_k;        /* the first tick the work's hit_flag was not 0, -1 when never */
    int claimed;
    VEC(double) x, y; /* by k - first_k */
} TcTrack;

typedef struct {
    VEC(TcTick) ticks; /* by k */
    VEC(TcEntry) ef;
    int truncated;     /* ticks whose E lines the game cut at 32 (an "E k=.. more=.." line) */
    long line_first, line_last;
    char guard[16], far[16];
    int pass_no;
    bool found_job, found_pass;
} TcPass;

static bool tok_text(const char *line, const char *key, const char **out)
{
    size_t n = strlen(key);
    for (const char *p = strchr(line, ' '); p; p = strchr(p + 1, ' '))
        if (!strncmp(p + 1, key, n) && p[1 + n] == '=') {
            *out = p + 2 + n;
            return true;
        }
    return false;
}

static bool tok_int(const char *line, const char *key, long *out)
{
    const char *v;
    char *end;
    if (!tok_text(line, key, &v)) return false;
    *out = strtol(v, &end, 10);
    return end != v;
}

static bool tok_hex(const char *line, const char *key, unsigned long *out)
{
    const char *v;
    char *end;
    if (!tok_text(line, key, &v)) return false;
    *out = strtoul(v, &end, 16);
    return end != v;
}

static bool tok_dbl(const char *line, const char *key, double *out)
{
    const char *v;
    char *end;
    if (!tok_text(line, key, &v)) return false;
    *out = strtod(v, &end);
    return end != v;
}

/* Reads one line of at most TC_LINE_MAX bytes (the rest of a longer one is dropped); false at the end of the file. */
static bool read_line(FILE *f, char *buf)
{
    if (!fgets(buf, TC_LINE_MAX, f)) return false;
    size_t n = strlen(buf);
    if (n && buf[n - 1] == '\n') {
        buf[--n] = 0;
    } else if (!feof(f)) {
        int c;
        while ((c = fgetc(f)) != EOF && c != '\n') {}
    }
    if (n && buf[n - 1] == '\r') buf[n - 1] = 0;
    return true;
}

static TcTick *tick_at(TcPass *p, long k)
{
    while ((long)p->ticks.n <= k) {
        TcTick t = {0};
        t.actionable = -1;
        VEC_PUSH(&p->ticks, t);
    }
    return &p->ticks.v[k];
}

typedef enum { PASS_WHIFF, PASS_HIT, PASS_BLOCK, PASS_NTH } PassKind;

static bool pass_wanted(PassKind kind, int nth, int ordinal, const char *guard, const char *far)
{
    bool is_far = !strcmp(far, "1"), no_guard = !strcmp(guard, "0");
    switch (kind) {
    case PASS_WHIFF: return is_far;
    case PASS_HIT: return !is_far && no_guard;
    case PASS_BLOCK: return !is_far && !no_guard;
    case PASS_NTH: return ordinal == nth;
    }
    return false;
}

/* The chosen pass of the job `cid move_id`: the first PASS of the wanted kind. False with *err when the trace has none. */
static bool read_trace(const char *path, long cid, const char *move_id, PassKind kind, int nth, long work, TcPass *out, char **err)
{
    FILE *f = fopen(path, "rb");
    char *line = util_xmalloc(TC_LINE_MAX);
    bool in_job = false, in_pass = false, done = false;
    int ordinal = 0;
    long lineno = 0, pending_act = -1;
    if (!f) {
        *err = util_xstrdup("cannot read the trace file");
        free(line);
        return false;
    }
    while (!done && read_line(f, line)) {
        lineno++;
        if (!strncmp(line, "JOB ", 4)) {
            char *end;
            long id = strtol(line + 4, &end, 16);
            if (in_job) break;
            while (*end == ' ') end++;
            size_t n = strcspn(end, " ");
            in_job = id == cid && strlen(move_id) == n && !strncmp(end, move_id, n);
            out->found_job |= in_job;
            continue;
        }
        if (!in_job) continue;
        if (!strncmp(line, "PASS ", 5)) {
            const char *g = NULL, *r = NULL;
            ordinal++;
            if (!in_pass && tok_text(line, "guard", &g) && tok_text(line, "far", &r)) {
                char gs[16], rs[16];
                snprintf(gs, sizeof gs, "%.*s", (int)strcspn(g, " "), g);
                snprintf(rs, sizeof rs, "%.*s", (int)strcspn(r, " "), r);
                if (pass_wanted(kind, nth, ordinal, gs, rs)) {
                    in_pass = true;
                    out->found_pass = true;
                    out->pass_no = ordinal;
                    out->line_first = lineno;
                    snprintf(out->guard, sizeof out->guard, "%s", gs);
                    snprintf(out->far, sizeof out->far, "%s", rs);
                }
            }
            continue;
        }
        if (!in_pass) continue;
        if (!strncmp(line, "PASSEND ", 8)) {
            out->line_last = lineno;
            done = true;
        } else if (!strncmp(line, "T ", 2)) {
            if (!tok_int(line, "act", &pending_act)) pending_act = -1;
        } else if (!strncmp(line, "P1 ", 3)) {
            long k;
            unsigned long anim;
            TcTick *t;
            if (!tok_int(line, "k", &k) || k < 0 || k > 100000) continue;
            t = tick_at(out, k);
            if (!tok_dbl(line, "fx", &t->fx) || !tok_dbl(line, "fy", &t->fy) || !tok_hex(line, "anim", &anim)) {
                *err = util_xstrdup("the P1 lines have no fx=, fy= or anim=: the trace lacks the per-tick fields of a measuring run with MVC2_MEASURE_TRACE");
                fclose(f);
                free(line);
                return false;
            }
            t->anim = (unsigned)anim;
            t->have = true;
            t->actionable = (int)pending_act;
        } else if (!strncmp(line, "P2 ", 3)) {
            long k;
            if (tok_int(line, "k", &k) && k >= 0 && k <= 100000) {
                TcTick *t = tick_at(out, k);
                t->have_p2 = tok_dbl(line, "fx", &t->p2x);
            }
        } else if (!strncmp(line, "E ", 2)) {
            long k, w, mw, more, hit;
            TcEntry e;
            if (tok_int(line, "more", &more)) {
                if (tok_int(line, "k", &k) && k >= 0 && k <= 100000) {
                    tick_at(out, k)->ef_more = (int)more;
                    out->truncated++;
                }
                continue;
            }
            if (!tok_int(line, "k", &k)) continue;
            if (!tok_int(line, "w", &w) || !tok_int(line, "mw", &mw) || mw != work || k < 0) continue;
            e.k = (int)k;
            e.w = (int)w;
            e.hit = tok_int(line, "hit", &hit) ? (int)hit : 0;
            if (!tok_dbl(line, "x", &e.x) || !tok_dbl(line, "y", &e.y)) continue;
            VEC_PUSH(&out->ef, e);
        }
    }
    fclose(f);
    free(line);
    if (!out->found_job) {
        *err = util_xstrdup("the trace has no JOB line for this character and move");
        return false;
    }
    if (!out->found_pass) {
        *err = util_xstrdup("the job has no pass of the wanted kind");
        return false;
    }
    if (!done) out->line_last = lineno;
    return true;
}

static void pass_free(TcPass *p)
{
    VEC_FREE(&p->ticks);
    VEC_FREE(&p->ef);
}

/* The tracks of P1's works: one per run of consecutive ticks of one work number. */
typedef VEC(TcTrack) TcTracks;

static void build_tracks(const TcPass *p, TcTracks *tracks)
{
    int active[1024];
    for (int i = 0; i < 1024; i++) active[i] = -1;
    for (size_t i = 0; i < p->ef.n; i++) {
        const TcEntry *e = &p->ef.v[i];
        int w = e->w & 1023;
        TcTrack *t = active[w] >= 0 ? &tracks->v[active[w]] : NULL;
        if (!t || t->last_k != e->k - 1) {
            TcTrack n = {0};
            n.w = e->w;
            n.first_k = e->k;
            n.last_k = e->k - 1;
            n.hit_k = -1;
            VEC_PUSH(tracks, n);
            active[w] = (int)tracks->n - 1;
            t = &tracks->v[active[w]];
        }
        if (e->k != t->last_k + 1) continue; /* two lines of one work on a tick */
        VEC_PUSH(&t->x, e->x);
        VEC_PUSH(&t->y, e->y);
        if (e->hit && t->hit_k < 0) t->hit_k = e->k;
        t->last_k = e->k;
    }
}

static void tracks_free(TcTracks *tracks)
{
    for (size_t i = 0; i < tracks->n; i++) {
        VEC_FREE(&tracks->v[i].x);
        VEC_FREE(&tracks->v[i].y);
    }
    VEC_FREE(tracks);
}

/* ---- the preview ---- */

static MovePreviewStatus build_preview(const char *root, int cid, const char *move_id, MovePreview *out, char **reason, char **err)
{
    CharSourceData cd = {0};
    McCatalog *cat = NULL;
    EdMoves moves = {0};
    FdPlDatCharData data = {0};
    MovePreviewStatus st = MOVE_PREVIEW_MISSING_RECIPE;
    char *od;
    if (!c_data_load_character(root, cid, &cd, err)) goto out;
    od = move_catalog_override_dir(root);
    cat = move_catalog_build_catalog(root, cid, NULL, true, NULL, od, err);
    free(od);
    if (!cat || !editor_data_build_editor_moves(root, cid, &cd, cat, NULL, NULL, &moves, err)) goto out;
    frame_data_from_char_data(cid, &cd, &data);
    {
        const EdMove *found = NULL;
        for (size_t i = 0; i < moves.n && !found; i++)
            if (!strcmp(moves.v[i].move_id, move_id)) found = &moves.v[i];
        if (!found) {
            *err = util_xstrdup("the character has no editor move with this id");
            goto out;
        }
        st = move_preview_build_editor_status(root, root, &data, found, out, reason);
    }
out:
    frame_data_free(&data);
    editor_data_moves_free(&moves);
    if (cat) move_catalog_catalog_free(cat);
    c_data_free(&cd);
    return st;
}

/* ---- the comparison ---- */

typedef struct { double x, y; bool xk, yk; int dir; } PrevPos;

typedef struct {
    char what[64];
    int first;        /* the first tick it leaves the trace; -1 when it does not */
    char text[320];   /* the line printed after the name */
} Result;

#define MAX_RESULTS 256

typedef struct { Result v[MAX_RESULTS]; int n; } Results;

static Result *res_new(Results *rs, const char *fmt, ...) UTIL_PRINTF(2, 3);
static Result *res_new(Results *rs, const char *fmt, ...)
{
    va_list ap;
    Result *r;
    if (rs->n >= MAX_RESULTS) return &rs->v[MAX_RESULTS - 1];
    r = &rs->v[rs->n++];
    r->first = -1;
    r->text[0] = 0;
    va_start(ap, fmt);
    vsnprintf(r->what, sizeof r->what, fmt, ap);
    va_end(ap);
    return r;
}

static void set_text(Result *r, const char *fmt, ...) UTIL_PRINTF(2, 3);
static void set_text(Result *r, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->text, sizeof r->text, fmt, ap);
    va_end(ap);
}

static int face_of_dir(int dir) { return dir == 1 ? 1 : dir == 0 ? -1 : 0; }

/* A value that is a change since the first tick it was compared on, both sides. The preview's positions are not always known
 * (x_known, y_known): a tick it does not know is skipped, and a character it never knows is "unknown". */
typedef struct {
    int ref;           /* the preview tick the change is counted from; -1 before it is found */
    double pv0, tv0;
    int compared, unknown;
    double worst;      /* the largest difference seen */
} Delta;

static void run_position(Results *rs, const char *what, const MovePreview *p, const PrevPos *pos, int npos, const TcPass *tp,
                         long off, int tface, int pface, bool is_x, double bound)
{
    Result *r = res_new(rs, "%s", what);
    Delta d = {-1, 0, 0, 0, 0, 0};
    int last = -1;
    for (int t = 0; t < p->total; t++) {
        long k = off + t;
        const TcTick *tt = k >= 0 && k < (long)tp->ticks.n ? &tp->ticks.v[k] : NULL;
        bool known = t < npos && (is_x ? pos[t].xk : pos[t].yk);
        double tv, pv;
        if (!tt || !tt->have) {
            r->first = t;
            set_text(r, "the trace has no P1 line for this tick (it ends at k=%zu)", tp->ticks.n);
            return;
        }
        if (!known || (is_x && (!tface || !pface))) {
            d.unknown++;
            continue;
        }
        tv = is_x ? tt->fx : tt->fy;
        pv = is_x ? pos[t].x : pos[t].y;
        if (d.ref < 0) {
            d.ref = t;
            d.tv0 = tv;
            d.pv0 = pv;
        }
        if (is_x) {
            tv = (tv - d.tv0) * tface;
            pv = (pv - d.pv0) * pface;
        } else {
            tv -= d.tv0;
            pv -= d.pv0;
        }
        d.compared++;
        if (fabs(tv - pv) > d.worst) d.worst = fabs(tv - pv);
        last = t;
        if (fabs(tv - pv) > bound) {
            r->first = t;
            set_text(r, "FIRST tick %d: trace %.4f, preview %.4f (change since tick %d, difference %.4f, bound %g)", t, tv, pv, d.ref,
                     fabs(tv - pv), bound);
            return;
        }
    }
    if (!d.compared)
        set_text(r, "unknown (the preview does not know the fighter's %c%s)", is_x ? 'x' : 'y',
                 is_x && (!tface || !pface) ? ", or a facing" : "");
    else
        set_text(r, "ok through tick %d (%d ticks compared, %d unknown, largest difference %.4f, bound %g)", last, d.compared,
                 d.unknown, d.worst, bound);
}

static void run_anim(Results *rs, const MovePreview *p, const TcPass *tp, long off)
{
    Result *r = res_new(rs, "fighter anim");
    for (int t = 0; t < p->total; t++) {
        long k = off + t;
        const MovePreviewSpan *sp = move_preview_at(p, t);
        const TcTick *tt = k >= 0 && k < (long)tp->ticks.n ? &tp->ticks.v[k] : NULL;
        unsigned want;
        if (!tt || !tt->have) {
            r->first = t;
            set_text(r, "the trace has no P1 line for this tick (it ends at k=%zu)", tp->ticks.n);
            return;
        }
        if (!sp) continue;
        want = ((unsigned)sp->group << 8) | ((unsigned)sp->anim & 0xff);
        if (tt->anim != want) {
            r->first = t;
            set_text(r, "FIRST tick %d: trace %04x, preview %04x (group %d anim %d, row %d)", t, tt->anim, want, sp->group, sp->anim,
                     sp->row);
            return;
        }
    }
    set_text(r, "ok through tick %d (%d ticks)", p->total - 1, p->total);
}

/* The move's end: the preview's total against the first tick, after the move began, on which the game says P1 can act again
 * (the T line's act=1). */
static void run_end(Results *rs, const MovePreview *p, const TcPass *tp, long off)
{
    Result *r = res_new(rs, "end of the move");
    long end = -1;
    for (long k = off + 1; k < (long)tp->ticks.n; k++)
        if (tp->ticks.v[k].have && tp->ticks.v[k].actionable == 1) {
            end = k - off;
            break;
        }
    if (end < 0) {
        set_text(r, "unknown (P1 is not actionable again before the trace ends at k=%zu; preview total %d)", tp->ticks.n, p->total);
        return;
    }
    if (end != p->total) {
        r->first = end < p->total ? (int)end : p->total;
        set_text(r, "FIRST tick %d: the preview's total is %d, the game has P1 actionable again at tick %ld", r->first, p->total, end);
        return;
    }
    set_text(r, "ok (preview total %d, the game has P1 actionable again at tick %ld)", p->total, end);
}

static void run_shots(Results *rs, const MovePreview *p, const PrevPos *pos, int npos, const TcPass *tp, long off, int tface,
                      int pface, double bound)
{
    TcTracks tracks = {0};
    double tx0 = 0, ty0 = 0;
    bool tx0_ok = off >= 0 && off < (long)tp->ticks.n && tp->ticks.v[off].have;
    if (tx0_ok) {
        tx0 = tp->ticks.v[off].fx;
        ty0 = tp->ticks.v[off].fy;
    }
    build_tracks(tp, &tracks);
    for (size_t j = 0; j < p->shots.n; j++) {
        const MovePreviewShot *s = &p->shots.v[j];
        const char *name = s->set_func ? s->set_func : s->stem;
        Result *rx, *ry, *rl;
        TcTrack *best = NULL;
        double best_d = 1e30;
        long first_k;
        bool x_ok = npos > 0 && pos[0].xk && tx0_ok && tface && pface;
        bool y_ok = npos > 0 && pos[0].yk && tx0_ok;
        bool hit_cut = false;
        if (!s->ticks.n || !tp->ef.n || off + s->ticks.v[0].tick >= (long)tp->ticks.n) {
            rx = res_new(rs, "shot %zu %s", j, name);
            set_text(rx, !s->ticks.n ? "unknown (the preview's shot has no tick)" :
                         !tp->ef.n ? "unknown (the pass has no E line of P1's works: the trace was made without MVC2_MEASURE_EF, or its list leaves them out)" :
                                     "unknown (the shot starts after the trace's last tick)");
            continue;
        }
        first_k = off + s->ticks.v[0].tick;
        for (size_t i = 0; i < tracks.n; i++) {
            TcTrack *t = &tracks.v[i];
            double dist;
            const MovePreviewShotTick *r0 = &s->ticks.v[0];
            if (t->claimed || t->first_k != first_k) continue;
            dist = 0;
            if (r0->y_known && y_ok) dist += fabs((t->y.v[0] - ty0) - (r0->y - pos[0].y));
            if (r0->x_known && x_ok) dist += fabs((t->x.v[0] - tx0) * tface - (r0->x - pos[0].x) * pface);
            if (dist < best_d) {
                best_d = dist;
                best = t;
            }
        }
        if (!best) {
            const TcTick *ft = &tp->ticks.v[first_k];
            rx = res_new(rs, "shot %zu %s", j, name);
            if (ft->ef_more > 0) {
                set_text(rx, "unknown (the game cut that tick's E lines at 32, %d more: the shot may be among them)", ft->ef_more);
                continue;
            }
            rx->first = s->ticks.v[0].tick;
            set_text(rx, "FIRST tick %d: no work of P1 starts at tick %d (k=%ld) in the trace", rx->first, rx->first, first_k);
            continue;
        }
        rx = res_new(rs, "shot %zu %s x", j, name);
        ry = res_new(rs, "shot %zu %s y", j, name);
        rl = res_new(rs, "shot %zu %s life", j, name);
        best->claimed = 1;
        {
            int cx = 0, cy = 0, ux = 0, uy = 0;
            double wx = 0, wy = 0;
            int last_x = -1, last_y = -1;
            for (size_t i = 0; i < s->ticks.n; i++) {
                const MovePreviewShotTick *r = &s->ticks.v[i];
                long k = off + r->tick, idx = k - best->first_k;
                double tv, pv;
                if (idx < 0 || idx >= (long)best->x.n) break; /* the work is gone: the life line says when */
                if (best->hit_k >= 0 && k > best->hit_k) { /* the preview has no victim: the work has stopped on a hit */
                    hit_cut = true;
                    break;
                }
                if (r->y_known && y_ok) {
                    tv = best->y.v[idx] - ty0;
                    pv = r->y - pos[0].y;
                    cy++;
                    if (fabs(tv - pv) > wy) wy = fabs(tv - pv);
                    last_y = r->tick;
                    if (ry->first < 0 && fabs(tv - pv) > bound) {
                        ry->first = r->tick;
                        set_text(ry, "FIRST tick %d: trace %.1f, preview %.4f (change since the fighter's start y, work w=%d, difference %.4f, bound %g)", r->tick, tv, pv,
                                 best->w, fabs(tv - pv), bound);
                    }
                } else {
                    uy++;
                }
                if (r->x_known && x_ok) {
                    tv = (best->x.v[idx] - tx0) * tface;
                    pv = (r->x - pos[0].x) * pface;
                    cx++;
                    if (fabs(tv - pv) > wx) wx = fabs(tv - pv);
                    last_x = r->tick;
                    if (rx->first < 0 && fabs(tv - pv) > bound) {
                        rx->first = r->tick;
                        set_text(rx, "FIRST tick %d: trace %.1f, preview %.4f (forward of the fighter's start x, work w=%d, difference %.4f, bound %g)",
                                 r->tick, tv, pv, best->w, fabs(tv - pv), bound);
                    }
                } else {
                    ux++;
                }
            }
            if (rx->first < 0) {
                if (cx) set_text(rx, "ok through tick %d (work w=%d, %d ticks compared, %d unknown, largest difference %.4f, bound %g)",
                                 last_x, best->w, cx, ux, wx, bound);
                else set_text(rx, "unknown (the preview does not know the shot's x%s)", x_ok ? "" : ", or the fighter's x or a facing");
            }
            if (ry->first < 0) {
                if (cy) set_text(ry, "ok through tick %d (work w=%d, %d ticks compared, %d unknown, largest difference %.4f, bound %g)",
                                 last_y, best->w, cy, uy, wy, bound);
                else set_text(ry, "unknown (the preview does not know the shot's y%s)", y_ok ? "" : ", or the fighter's y");
            }
        }
        {
            /* when the work leaves: the preview's last tick against the trace's, when neither is cut off (the preview's open or
             * cut ends and a work that is still there on the pass's last tick say nothing about the end) */
            int plast = s->ticks.v[s->ticks.n - 1].tick;
            long tlast = best->last_k - off;
            bool trace_cut = best->last_k >= (long)tp->ticks.n - 1;
            bool prev_end = s->end == RR_SHOT_FREED || s->end == RR_SHOT_LEFT_SCREEN;
            if (hit_cut) {
                set_text(rl, "unknown (the work hit at tick %ld in the trace, the preview has no victim)", best->hit_k - off);
            } else if (trace_cut || !prev_end) {
                set_text(rl, "unknown (%s)", trace_cut ? "the work is still there when the trace ends" : "the preview does not end the shot");
            } else if (tlast != plast) {
                rl->first = tlast < plast ? (int)tlast : plast;
                set_text(rl, "FIRST tick %d: the preview's last tick is %d, the work's is %ld", rl->first, plast, tlast);
            } else {
                set_text(rl, "ok (last tick %d)", plast);
            }
        }
    }
    tracks_free(&tracks);
}

/* ---- the program ---- */

static const char *const usage =
    "usage: trace_compare --trace FILE --char ID --move MOVE_ID [--pass whiff|hit|block|N]\n"
    "                     [--bound-x U] [--bound-y U] [--bound-shot U] [--offset auto|N] [--work N]\n"
    "                     [--repo-root DIR]\n";

static bool parse_double(const char *s, double *out)
{
    char *end;
    *out = strtod(s, &end);
    return *s && !*end && isfinite(*out) && *out >= 0;
}

int main(int argc, char **argv)
{
    const char *trace = NULL, *cidtext = NULL, *move = NULL, *passtext = "whiff", *root_arg = NULL, *offtext = "auto";
    double bx = 1.0, by = 1.0, bs = 4.0;
    long work = 0, cid, off = 0, nth = 0;
    PassKind kind = PASS_WHIFF;
    char *root = NULL, *err = NULL, *reason = NULL, *end;
    TcPass tp = {0};
    MovePreview pv = {0};
    MovePreviewStatus st;
    Results rs = {0};
    PrevPos *pos = NULL;
    int npos = 0, code = 2, tface = 0, pface = 0;
    bool auto_off;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *val = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            fputs(usage, stdout);
            return 0;
        }
        if (!val) {
            fprintf(stderr, "trace_compare: %s needs a value\n%s", a, usage);
            return 2;
        }
        if (!strcmp(a, "--trace")) trace = val;
        else if (!strcmp(a, "--char")) cidtext = val;
        else if (!strcmp(a, "--move")) move = val;
        else if (!strcmp(a, "--pass")) passtext = val;
        else if (!strcmp(a, "--repo-root")) root_arg = val;
        else if (!strcmp(a, "--offset")) offtext = val;
        else if (!strcmp(a, "--work")) work = strtol(val, NULL, 10);
        else if (!strcmp(a, "--bound-x") || !strcmp(a, "--bound-y") || !strcmp(a, "--bound-shot")) {
            double *target = !strcmp(a, "--bound-x") ? &bx : !strcmp(a, "--bound-y") ? &by : &bs;
            if (!parse_double(val, target)) {
                fprintf(stderr, "trace_compare: %s wants a number of 0 or more: %s\n", a, val);
                return 2;
            }
        } else {
            fprintf(stderr, "trace_compare: unknown option %s\n%s", a, usage);
            return 2;
        }
        i++;
    }
    if (!trace || !cidtext || !move) {
        fputs(usage, stderr);
        return 2;
    }
    cid = strtol(cidtext, &end, 16);
    if (!*cidtext || *end || cid < 0 || cid >= GEN_ALL_CHARS) {
        fprintf(stderr, "trace_compare: not a character id: %s\n", cidtext);
        return 2;
    }
    if (!strcmp(passtext, "whiff")) kind = PASS_WHIFF;
    else if (!strcmp(passtext, "hit")) kind = PASS_HIT;
    else if (!strcmp(passtext, "block")) kind = PASS_BLOCK;
    else {
        nth = strtol(passtext, &end, 10);
        if (!*passtext || *end || nth < 1) {
            fprintf(stderr, "trace_compare: --pass is whiff, hit, block or the pass's number (1 on): %s\n", passtext);
            return 2;
        }
        kind = PASS_NTH;
    }
    auto_off = !strcmp(offtext, "auto");
    if (!auto_off) {
        off = strtol(offtext, &end, 10);
        if (!*offtext || *end || off < 0) {
            fprintf(stderr, "trace_compare: --offset is auto or a number of 0 or more: %s\n", offtext);
            return 2;
        }
    }
    if (cid == 0x18 || cid == 0x19 || cid == 0x1a) {
        fputs("trace_compare: Abyss (18, 19, 1a) is out of scope\n", stderr);
        return 2;
    }

    root = root_arg ? util_xstrdup(root_arg) : mod_version_find_root(".");
    if (!root) {
        fputs("trace_compare: no repository found above the current directory (--repo-root DIR)\n", stderr);
        return 2;
    }
    calc_root_set(root);
    gen_build_set_src_root(root);

    if (!read_trace(trace, cid, move, kind, (int)nth, work, &tp, &err)) {
        fprintf(stderr, "trace_compare: %s: %s\n", trace, err ? err : "failed");
        free(err);
        err = NULL;
        goto out;
    }
    st = build_preview(root, (int)cid, move, &pv, &reason, &err);
    if (st != MOVE_PREVIEW_MODELED) {
        fprintf(stderr, "trace_compare: no preview of %02lx:%s: %s\n", cid, move, err ? err : reason ? reason : "not modeled");
        goto out;
    }

    /* the fighter's positions by preview tick */
    npos = pv.total > 0 ? pv.total : 0;
    pos = util_xcalloc((size_t)npos + 1, sizeof *pos);
    for (size_t i = 0; i < pv.fighter_pos.n; i++) {
        const MovePreviewPos *q = &pv.fighter_pos.v[i];
        if (q->tick < 0 || q->tick >= npos) continue;
        pos[q->tick] = (PrevPos){q->x, q->y, q->x_known, q->y_known, q->dir};
    }

    /* the clocks: trace k = preview tick + off */
    if (auto_off) {
        const MovePreviewSpan *s0 = move_preview_at(&pv, 0);
        unsigned want = s0 ? ((unsigned)s0->group << 8) | ((unsigned)s0->anim & 0xff) : 0;
        off = -1;
        for (size_t k = 0; s0 && k < tp.ticks.n; k++)
            if (tp.ticks.v[k].have && tp.ticks.v[k].anim == want) {
                off = (long)k;
                break;
            }
        printf("trace_compare %02lx:%s\n", cid, move);
        printf("trace:    %s\n", trace);
        printf("pass:     %s (PASS number %d of the job, guard=%s far=%s, trace lines %ld to %ld, %zu ticks)\n", passtext, tp.pass_no,
               tp.guard, tp.far, tp.line_first, tp.line_last, tp.ticks.n);
        printf("preview:  total %d ticks, %zu spans, %zu shots\n", pv.total, pv.spans.n, pv.shots.n);
        if (off < 0) {
            printf("offset:   not found: no tick of the pass has P1's anim %04x, the preview's first animation\n", want);
            printf("FIRST 0 fighter anim\n");
            code = 1;
            goto out;
        }
        printf("offset:   %ld (trace k = preview tick + %ld; the preview's first animation %04x is the trace's at k=%ld)\n", off, off,
               want, off);
    } else {
        printf("trace_compare %02lx:%s\n", cid, move);
        printf("trace:    %s\n", trace);
        printf("pass:     %s (PASS number %d of the job, guard=%s far=%s, trace lines %ld to %ld, %zu ticks)\n", passtext, tp.pass_no,
               tp.guard, tp.far, tp.line_first, tp.line_last, tp.ticks.n);
        printf("preview:  total %d ticks, %zu spans, %zu shots\n", pv.total, pv.spans.n, pv.shots.n);
        printf("offset:   %ld (given: trace k = preview tick + %ld)\n", off, off);
    }

    /* the facings: the trace's by where P2 stands, the preview's by its dir */
    if (off < (long)tp.ticks.n && tp.ticks.v[off].have && tp.ticks.v[off].have_p2) {
        double d = tp.ticks.v[off].p2x - tp.ticks.v[off].fx;
        tface = d > 0 ? 1 : d < 0 ? -1 : 0;
    }
    for (int t = 0; t < npos && !pface; t++) /* the first tick that has a facing */
        pface = face_of_dir(pos[t].dir);
    printf("frames:   x and y are the change since the first tick both sides have (x forward: trace facing %s, preview facing %s); "
           "a shot's x is forward of the fighter's start x\n",
           tface > 0 ? "right" : tface < 0 ? "left" : "unknown", pface > 0 ? "right" : pface < 0 ? "left" : "unknown");
    printf("bounds:   fighter x %g, fighter y %g, shots %g (game units)\n", bx, by, bs);
    if (tp.truncated) printf("note:     the game cut the E lines of %d ticks at 32 (a shot of those ticks may be missing)\n", tp.truncated);

    run_position(&rs, "fighter x", &pv, pos, npos, &tp, off, tface, pface, true, bx);
    run_position(&rs, "fighter y", &pv, pos, npos, &tp, off, tface, pface, false, by);
    run_anim(&rs, &pv, &tp, off);
    run_end(&rs, &pv, &tp, off);
    if (pv.shots.n) run_shots(&rs, &pv, pos, npos, &tp, off, tface, pface, bs);
    else printf("shots:    the preview has none (the trace's works of P1 are not compared)\n");

    {
        int first = -1, which = -1;
        for (int i = 0; i < rs.n; i++) {
            printf("%-22s %s\n", rs.v[i].what, rs.v[i].text);
            if (rs.v[i].first >= 0 && (first < 0 || rs.v[i].first < first)) {
                first = rs.v[i].first;
                which = i;
            }
        }
        if (which >= 0) {
            printf("FIRST %d %s\n", first, rs.v[which].what);
            code = 1;
        } else {
            printf("MATCH\n");
            code = 0;
        }
    }
out:
    if (code == 2 && err) fprintf(stderr, "trace_compare: %s\n", err);
    pass_free(&tp);
    move_preview_free(&pv);
    free(pos);
    free(reason);
    free(err);
    free(root);
    return code;
}
