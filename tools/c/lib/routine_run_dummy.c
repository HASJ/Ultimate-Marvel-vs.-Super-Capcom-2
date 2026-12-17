/* routine_run_dummy: the dummy of a move's preview (RrRunOpts.preview_dummy), a standing Ryu in front of the attacker
 * against which the shots' attack boxes are tested (stage 2 of docs/superpowers/specs/2026-12-03-move-projectiles-
 * view-design.md).
 *
 * Mark only: the dummy never moves, reacts or animates anything the run reads. What the run does with a contact is told to
 * the shot's work alone, as src/hit.c tells an attacking work (hit_set, hit_data_set); the fighter's own work is never
 * written, so the fighter's spans, total and countdowns are the run's without a dummy. A work whose position, scale or
 * facing the run does not hold on a pass is not tested on it. */
#include <math.h>
#include <string.h>

#include "routine_run.h"
#include "routine_run_contact.h"
#include "routine_run_effects.h"
#include "routine_run_float.h"
#include "routine_run_priv.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"

#define RRX_HR_HIT ((int8_t)0x80) /* include/pl_work.h:553, hit_flag is a Sint8 (include/pl_work.h:147) */
#define RRX_HIT_OWNER 0x01        /* include/pl_work.h:556 */

/* A float the work already holds (never makes its float map). */
static bool dummy_float(RrMachine *m, RrWork *w, const char *name, float *out)
{
    CalcVal v;
    if (!w->floats) return false;
    v = rrf_fget(m, w, name);
    if (v.kind != CV_F32 || !isfinite(v.u.f)) return false;
    *out = v.u.f;
    return true;
}

/* An integer field the work holds, neither it nor its array poisoned. */
static bool dummy_int(const RrWork *w, const char *name, int64_t *out)
{
    CalcSym s = calc_sym(name);
    CalcVal v = routine_run_work_get(w, s);
    if (v.kind != CV_INT || calc_set_has(w->poisoned, s)) return false;
    *out = v.u.i;
    return true;
}

static void dummy_why(RrxFx *fx, const char *why)
{
    fx->dummy.why = calc_sym(why);
}

/* The start: the fighter stands at pos.x with disp_dir (else pl_dir) as the setup and the anchor left them (pl_sub.c:305-
 * 312: disp_dir = pl_dir at round start). The dummy faces it from distance D in front, where in front is the way the
 * fighter's boxes point: disp_dir 1 reaches toward +x (hit.c:243-246 mirrors a box's x for disp_dir 1, and the player on
 * the left, pl_no 0, starts at -213.3 with disp_dir 1, pl_data_tbl.c:150-152). */
void rrx_dummy_place(RrMachine *m, const RrRunOpts *opts)
{
    RrxFx *fx = rrx_fx(m);
    float fx_x;
    int64_t dir;
    memset(&fx->dummy, 0, sizeof fx->dummy);
    fx->dummy.enabled = true;
    fx->dummy.distance = isfinite(opts->preview_dummy_distance) ? opts->preview_dummy_distance : 0.0f;
    fx->dummy.dir = -1;
    fx->dummy.row = fx->dummy.box_no = -1;
    if (!m->fighter || !dummy_float(m, m->fighter, "pos.x", &fx_x) || calc_set_has(m->fighter->poisoned, calc_sym("pos.x"))) {
        dummy_why(fx, "the fighter's start x is not known");
        return;
    }
    if (!dummy_int(m->fighter, "disp_dir", &dir) && !dummy_int(m->fighter, "pl_dir", &dir)) {
        dummy_why(fx, "the fighter's facing is not known");
        return;
    }
    if (dir != 0 && dir != 1) {
        dummy_why(fx, "the fighter's facing is not known");
        return;
    }
    fx->dummy.x = fx_x + (dir ? fx->dummy.distance : -fx->dummy.distance);
    fx->dummy.y = 0.0f;
    fx->dummy.dir = (int8_t)(dir ^ 1);
    fx->dummy.placed = true;
}

/* Ryu's standing frame box, loaded on the first test: the loop of animation 0:0 shares one frame box (Ryu's rows 0..9 all
 * use box 1), checked here so a changed table is refused rather than guessed. */
static bool dummy_load(RrMachine *m, RrxFx *fx)
{
    RrVictim v;
    if (fx->dummy_data) return true;
    if (fx->dummy_data_tried) return false;
    fx->dummy_data_tried = true;
    memset(&v, 0, sizeof v);
    if (rrv_load_ryu(m, &v, "the dummy's Ryu data is missing") != RS_OK) {
        routine_run_err_clear();
        dummy_why(fx, "Ryu's data could not be loaded");
        return false;
    }
    if (rrv_idle_bounds(&v, RRV_IDLE_CONST_BOX | RRV_IDLE_LOOP_BACK | RRV_IDLE_CHECK_BOX_BOUNDS) != RRV_IDLE_OK) {
        dummy_why(fx, "Ryu's standing loop is not one frame box");
        return false;
    }
    fx->dummy_data = v.data;
    fx->dummy.row = (int32_t)v.idle_first;
    fx->dummy.box_no = (int32_t)v.idle_box;
    return true;
}

/* The frame box a shot work shows on its row (the same read as rrx_shows_box). -1 for none. */
static int64_t dummy_frame_box(const RrMachine *m, const RrWork *w)
{
    int64_t b;
    if (w->cur < 0 || (size_t)w->cur >= m->data->rows.n) return -1;
    b = m->data->rows.v[w->cur].box;
    if (m->preview && m->data->char_id == 0x30 && w->fx && !strcmp(w->fx->stem, "shl30_01")) {
        CalcVal box = routine_run_work_get(w, calc_sym("frame_box"));
        if (box.kind != CV_INT || box.u.i != 0x2e) return -1;
        b = box.u.i;
    }
    return b;
}

static void dummy_put_int(RrWork *w, const char *name, int64_t v)
{
    CalcSym s = calc_sym(name);
    calc_set_discard(w->poisoned, s);
    calc_map_set(w->fields, s, calc_int(v));
}

/* What src/hit.c leaves on the attacking work at a hit (hit_set :136-181, hit_data_set :183-228):
 *   hit_flag   |= (dm_flag & HIT_KIND_MASK) | HR_HIT; the dummy is a player's body, dm_flag & 6 is 0, so HR_HIT (the engine
 *                 field, read through rrx_work_engine_read from now on);
 *   at_box_no   = the attack box that met (the number in the hit box table);
 *   hit_stop    = hit_data_tbl[atck_no & 0x7f].hit_stop (hd->hit_stop), unless the row is not in the character's table;
 *   em_w, hit_data_adrs: the dummy's work and the hit data's address, which the run does not hold: they read as not
 *                 known, so a shot that reads them is lost there with that reason;
 *   HIT_OWNER: the game also writes the fighter's hit_flag and em_w (ow->...). That is the fighter's run, which stays as it
 *                 is: RrShotContact.owner says it was left out. */
static void dummy_hit(RrMachine *m, RrWork *w, const RrContact *c, int64_t atck_flag)
{
    int64_t ano;
    w->fx->contacted = true;
    w->fx->hit_val_known = true;
    w->fx->hit_val = (int8_t)(w->fx->hit_val | RRX_HR_HIT);
    dummy_put_int(w, "at_box_no", c->attack_box);
    if (!(atck_flag & 0x80) && dummy_int(w, "atck_no", &ano) && (size_t)(ano & 0x7f) < m->data->hit_data.n)
        dummy_put_int(w, "hit_stop", (int8_t)m->data->hit_data.v[ano & 0x7f].hit_stop);
    else
        calc_set_add(w->poisoned, calc_sym("hit_stop"));
    calc_set_add(w->poisoned, calc_sym("em_w"));
    calc_set_add(w->poisoned, calc_sym("hit_data_adrs"));
}

/* One pass's hit check for one shot work (src/hit.c:49-103; called by rrx_frame at the end of a pass, for a work that
 * called HIT_WORK_SET and not in a hit stop, as hit_ck_side reads the hit work list). */
void rrx_dummy_test(RrMachine *m, RrxFx *fx, RrWork *w)
{
    RrContactPose shot, body;
    RrContact c;
    int64_t atck_flag, dir, b;
    float sx = 0, sy = 0, px, py;
    RrShotContact rec;
    if (!fx->dummy.enabled || !fx->dummy.placed || !w->fx || w->fx->track < 0 || (size_t)w->fx->track >= fx->tracks.n) return;
    /* hit.c:61: a work that has hit (hit_flag set) is not checked again until its hit_flag is cleared; one whose hit_flag
     * the run no longer holds cannot be. */
    if (w->fx->contacted && (!w->fx->hit_val_known || w->fx->hit_val != 0)) return;
    if (!dummy_int(w, "atck_flag", &atck_flag) || !(atck_flag & 0xff)) return;
    if ((b = dummy_frame_box(m, w)) < 0 || (size_t)b >= m->data->frame_boxes.n) return;
    if (!dummy_float(m, w, "pos.x", &px) || !dummy_float(m, w, "pos.y", &py) || !dummy_float(m, w, "scale.x", &sx) ||
        !dummy_float(m, w, "scale.y", &sy) || !dummy_int(w, "disp_dir", &dir) || (dir != 0 && dir != 1) || sx <= 0.0f ||
        sy <= 0.0f)
        return;
    if (!dummy_load(m, fx)) return;
    shot = (RrContactPose){px, py, sx, sy, dir};
    body = (RrContactPose){fx->dummy.x, fx->dummy.y, 1.0f, 1.0f, fx->dummy.dir};
    fx->dummy.tested = true;
    if (!rr_contact_poses(&shot, &body, m->data, b, fx->dummy_data, fx->dummy.box_no, &c) || !c.body_kind) return;
    rec.tick = m->tick;
    rec.track = w->fx->track;
    rec.attack_slot = c.attack_slot;
    rec.attack_box = (int32_t)c.attack_box;
    rec.body_slot = (int32_t)c.body_kind;
    rec.body_box = (int32_t)c.body_box;
    rec.owner = (atck_flag & RRX_HIT_OWNER) != 0;
    VEC_PUSH(&fx->contacts, rec);
    dummy_hit(m, w, &c, atck_flag);
}

/* HIT_RESET on an effect work (include/pl_def.h:22-26): hit_flag becomes 0 and the work can hit again. */
void rrx_dummy_hit_reset(RrWork *w)
{
    if (w->fx && w->fx->contacted) {
        w->fx->hit_val_known = true;
        w->fx->hit_val = 0;
    }
}

/* A write of hit_flag by the work's own code, after a contact. */
void rrx_dummy_hit_write(RrWork *w, CalcVal v)
{
    if (!w->fx || !w->fx->contacted) return;
    if (v.kind == CV_INT) {
        w->fx->hit_val_known = true;
        w->fx->hit_val = (int8_t)routine_run_wrap(v.u.i, 8, true);
    } else {
        w->fx->hit_val_known = false;
    }
}

/* The dummy and the contacts go into the run's result. */
void rrx_dummy_result(RrMachine *m, RrRoutineRun *res)
{
    RrxFx *fx = m->fx;
    if (!fx || !fx->dummy.enabled) return;
    res->dummy = fx->dummy;
    VEC_FREE(&res->contacts);
    res->contacts = fx->contacts;
    memset(&fx->contacts, 0, sizeof fx->contacts);
}
