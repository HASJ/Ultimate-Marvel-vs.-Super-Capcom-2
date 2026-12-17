/* routine_run_calls_shield: Captain America's shield in a preview (shl0b_00, shl0b_01): his frame table, the shield's
 * parts and the shield request. Branches 27 to 30 of the table above routine_run_call_named (routine_run_machine.c) are
 * the entry rr_calls_shield, moved as they were and in their order; the ten statics they call (shield_frames to
 * shield_part_move) came with them, so the two places that called them are one. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "pl_dat.h"

/* Captain America's shield frames: pl_w->ef_pos_tbl is block 4 of his PL0B_DAT.BIN (src/tex_load.c:121,
 * src/am_load.c:676), an array of SHL0B_00_FRAME of 16 bytes (include/pl0b_def.h:64-70: x, y Sint16, sub_prio,
 * part_flag, anm[2] Uint8, part[2][4] Sint8), indexed by the fighter's cg_rival (src/shl0b_00.c:1055-1073). Read once
 * per repo root and thread; NULL when the file or the block cannot be read. */
static const uint8_t *shield_frames(size_t *count)
{
    static _Thread_local uint8_t *tbl; /* per thread, as move_preview_coil_request (move_preview.h) */
    static _Thread_local size_t len;
    static _Thread_local char *root_of;
    const char *root = calc_root();
    if (!root_of || strcmp(root_of, root)) {
        PlDatArchive a = {0};
        char *disc = frame_data_default_disc_dir(root), *path = frame_data_pl_dat_path(0x0b, disc), msg[256];
        free(tbl);
        tbl = NULL;
        len = 0;
        free(root_of);
        root_of = util_xstrdup(root);
        if (pl_dat_open(&a, path, msg, sizeof msg)) {
            if (a.parts[4].len >= 16) {
                len = a.parts[4].len;
                tbl = util_xmalloc(len);
                memcpy(tbl, a.parts[4].ptr, len);
            }
            pl_dat_close(&a);
        }
        free(path);
        free(disc);
    }
    *count = len / 16;
    return tbl;
}

/* An integer field of w that the run holds (neither it nor its array poisoned). */
static RrStatus shield_int(RrMachine *m, RrWork *w, const char *name, bool *ok, int64_t *out)
{
    CalcSym s = calc_sym(name);
    const char *br = strchr(name, '[');
    CalcVal v = calc_none();
    RrStatus st = routine_run_read(m, routine_run_val_work(w), s, &v);
    if (st != RS_OK) return st;
    if (v.kind != CV_INT || calc_set_has(w->poisoned, s) ||
        (br && calc_set_has(w->poisoned, calc_sym_n(name, (size_t)(br - name)))))
        *ok = false;
    else *out = v.u.i;
    return RS_OK;
}

/* nlCos / nlSin of a Sint32 angle, as the float stage answers them (routine_run_float_eval.c, rrf_preview_nlsin). */
static float shield_trig(int64_t rot, bool cosine)
{
    uint16_t ang = (uint16_t)rot;
    if (cosine) {
        int x = ang;
        if (x > 0x8000) x = 0x10000 - x;
        ang = (uint16_t)(0x4000 - x);
    }
    return rrf_preview_nlsin(ang);
}

/* The offset turned about the fighter's centre, as src/shl0b_00.c:1084-1087 and src/shl0b_01.c:181-184 do: x is
 * DOT_X( ox ) and y is -oy * 2.142857f, each kept in a Sint16, and dx, dy are Sint16 too; each float step is rounded
 * to single precision as the SH-4 does. */
static void shield_turn(int16_t ox, int16_t oy, int64_t rot, int64_t rox, int64_t roy, int16_t *dx, int16_t *dy)
{
    volatile float fx = (float)ox * 1.6666666f, fy = (float)-oy * 2.142857f;
    int16_t x = (int16_t)fx, y = (int16_t)fy;
    volatile float c = shield_trig(rot, true), s = shield_trig(rot, false);
    volatile float a = (float)(x + (int16_t)rox) * c, b = (float)(y + (int16_t)roy * 2) * s, r = a + b;
    r = r - (float)(int16_t)rox;
    *dx = (int16_t)r;
    a = (float)(-x - (int16_t)rox) * s;
    b = (float)(y + (int16_t)roy * 2) * c;
    r = a + b;
    r = r - (float)((int16_t)roy * 2);
    *dy = (int16_t)r;
}

/* The part of the fighter the shield and its parts are drawn from: pos, disp_dir, rot[2], rot_ofs_x, rot_ofs_y.
 * The last three, where the run has not given them a value (absent, not poisoned), are his round-start 0 under the
 * preview's premises (no hit lands): pl_work_clear zeroes his work (src/pl_sub.c:129,148) and pl_work_set his rot
 * (:298); pl_act_set zeroes rot[2] again at each action (src/pl_act.c:1304), Captain America's own code never writes
 * them (src/s_pl0b.c), and the other writes to a fighter's are his being caught or hit (src/pl_dm.c:25-31,68,105,
 * src/pl_main.c:2264 and the rot[2] = 0 of the damage paths) or another fighter's own code (src/s_pl03.c:2002-2014,
 * src/s_pl14.c:1811-1812, src/s_pl32.c:2279). False if he were hit or caught before the shield is drawn. */
typedef struct ShieldPl { float x, y; int64_t dir, rot, rox, roy; } ShieldPl;
static RrStatus shield_int0(RrMachine *m, RrWork *w, const char *name, bool *ok, int64_t *out)
{
    CalcVal v;
    if (!calc_map_get(w->fields, calc_sym(name), &v) && !calc_set_has(w->poisoned, calc_sym(name)) &&
        !(strchr(name, '[') && calc_set_has(w->poisoned, calc_sym_n(name, (size_t)(strchr(name, '[') - name))))) {
        *out = 0;
        return RS_OK;
    }
    return shield_int(m, w, name, ok, out);
}
static RrStatus shield_pl(RrMachine *m, RrWork *pl, bool *ok, ShieldPl *p)
{
    CalcVal x = rrf_fget(m, pl, "pos.x"), y = rrf_fget(m, pl, "pos.y");
    RrStatus st;
    if (x.kind != CV_F32 || y.kind != CV_F32) *ok = false;
    p->x = x.u.f;
    p->y = y.u.f;
    if ((st = shield_int(m, pl, "disp_dir", ok, &p->dir)) != RS_OK || (st = shield_int0(m, pl, "rot[2]", ok, &p->rot)) != RS_OK ||
        (st = shield_int0(m, pl, "rot_ofs_x", ok, &p->rox)) != RS_OK ||
        (st = shield_int0(m, pl, "rot_ofs_y", ok, &p->roy)) != RS_OK) return st;
    return RS_OK;
}

static RrStatus shield_place(RrMachine *m, RrWork *w, const ShieldPl *p, int16_t dx, int16_t dy)
{
    RrStatus st;
    if ((st = rrf_fset(m, w, "pos.x", calc_f32(p->x + (float)dx))) != RS_OK ||
        (st = rrf_fset(m, w, "pos.y", calc_f32(p->y + (float)dy))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("disp_dir"), calc_int(p->dir))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("rot[2]"), calc_int(p->rot))) != RS_OK) return st;
    return RS_OK;
}

static RrStatus shield_anim(RrMachine *m, RrWork *w, int grp, int no, int frame)
{
    CalcVal a[4] = {routine_run_val_work(w), calc_int(grp), calc_int(no), calc_int(frame)}, out;
    RrStatus st;
    if ((st = routine_run_work_set(m, w, calc_sym("char_no.b.grp"), calc_int(grp))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("char_no.b.no"), calc_int(no))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("char_no.w"), calc_int((grp & 255) << 8 | (no & 255)))) != RS_OK)
        return st;
    return routine_run_call_named(m, calc_sym("pl_char_set2"), a, 4, &out);
}

/* shl0b_00_frame_set (src/shl0b_00.c:1052-1090) with the frame table held: the shield on the fighter, at the offset of
 * his frame cg_rival, with that frame's animation and sub_prio, then its screen check (shl0b_00_disp_ck, :1043-1048,
 * run as the game's code). The frame it points at (lw->frame, read by the parts, src/shl0b_01.c:160,201) is kept as
 * its index in the own work's "frame#tbl", a name no C member has. *done false (nothing written) when the table, the
 * fighter's place or the shield's lw->no is not held. */
static RrStatus shield_frame_set(RrMachine *m, RrWork *ew, RrWork *pl, const CalcVal *args, bool *done)
{
    size_t cnt;
    const uint8_t *tbl = shield_frames(&cnt), *fr;
    bool ok = true;
    ShieldPl p;
    int64_t rival = 0;
    RrStatus st;
    CalcVal lwno, out;
    RrLocal *l;
    *done = false;
    if (!tbl || !ew->fx || !ew->fx->own) return RS_OK;
    l = routine_run_local_new(m->arena, ew->fx->own);
    lwno = routine_run_local_get(l, calc_sym("no"));
    if ((st = shield_pl(m, pl, &ok, &p)) != RS_OK || (st = shield_int(m, pl, "cg_rival", &ok, &rival)) != RS_OK) return st;
    if (!ok || lwno.kind != CV_INT) return RS_OK;
    *done = true;
    int16_t no = (int16_t)rival;
    if ((st = shield_place(m, ew, &p, 0, 0)) != RS_OK) return st;
    if (!no) {
        routine_run_local_set(l, calc_sym("no"), calc_int(0xffff));
        return routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(0));
    }
    if ((st = routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(1))) != RS_OK) return st;
    if ((int)(uint16_t)lwno.u.i != (int)no) {
        if (no < 0 || (size_t)no >= cnt) return rr_unknown("shield frame %d outside ef_pos_tbl (%u frames)", no, (unsigned)cnt);
        fr = tbl + 16 * (size_t)no;
        routine_run_local_set(l, calc_sym("no"), calc_int((uint16_t)no));
        routine_run_local_set(l, calc_sym("frame#tbl"), calc_int(no));
        routine_run_local_set(l, calc_sym("x"), calc_int((int16_t)(fr[0] | fr[1] << 8)));
        routine_run_local_set(l, calc_sym("y"), calc_int((int16_t)(fr[2] | fr[3] << 8)));
        routine_run_local_set(l, calc_sym("sub_prio"), calc_int(fr[4]));
        if ((st = shield_anim(m, ew, 26, fr[6], fr[7])) != RS_OK) return st;
    }
    CalcVal lx = routine_run_local_get(l, calc_sym("x")), ly = routine_run_local_get(l, calc_sym("y"));
    CalcVal lp = routine_run_local_get(l, calc_sym("sub_prio"));
    if (lx.kind != CV_INT || ly.kind != CV_INT || lp.kind != CV_INT) return rr_unknown("shield frame offset not held");
    if ((st = routine_run_work_set(m, ew, calc_sym("sub_prio"), calc_int((int8_t)lp.u.i))) != RS_OK) return st;
    int16_t ox = (int16_t)lx.u.i, dx, dy;
    if (p.dir) ox = (int16_t)-ox;
    shield_turn(ox, (int16_t)ly.u.i, p.rot, p.rox, p.roy, &dx, &dy);
    if ((st = shield_place(m, ew, &p, dx, dy)) != RS_OK) return st;
    return routine_run_call_named(m, calc_sym("shl0b_00_disp_ck"), args, 2, &out);
}

/* shl0b_01_rot_move and shl0b_01_norm_move (src/shl0b_01.c:158-230): a part drawn on the fighter from the shield's
 * frame (rot) or the shield's animation frame (norm), then its screen check (shl0b_01_disp_ck, :146-150, run as the
 * game's code). dbg_flag_ck( 0, 9 ) is 0 (the rule below in routine_run_call_named). norm_move takes fr->part[0]
 * into a variable it never reads, so it needs no frame. *done false (nothing written) when what it reads is not
 * held. */
static RrStatus shield_part_move(RrMachine *m, RrWork *ew, RrWork *sw, RrWork *mw, bool rot, const CalcVal *args,
                                 bool *done)
{
    size_t cnt;
    const uint8_t *tbl = shield_frames(&cnt), *fr = NULL;
    bool ok = true;
    ShieldPl p;
    int64_t sub = 0, rival = 0;
    RrStatus st;
    CalcVal out;
    *done = false;
    if ((st = shield_int(m, ew, "sub_type", &ok, &sub)) != RS_OK ||
        (st = shield_int(m, rot ? mw : sw, "cg_rival", &ok, &rival)) != RS_OK || (st = shield_pl(m, mw, &ok, &p)) != RS_OK)
        return st;
    if (rot && rival) {
        CalcVal fi = sw->fx && sw->fx->own ? routine_run_local_get(routine_run_local_new(m->arena, sw->fx->own),
                                                                   calc_sym("frame#tbl")) : calc_none();
        if (!tbl || fi.kind != CV_INT || fi.u.i < 0 || (size_t)fi.u.i >= cnt) ok = false;
        else fr = tbl + 16 * (size_t)fi.u.i;
    }
    if (!ok) return RS_OK;
    *done = true;
    if (rot ? (!rival || !fr[5]) : (sub || !rival)) /* rot: fr is read only once cg_rival is nonzero (:163) */ return routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(0));
    if (rot) {
        const int8_t *part = (const int8_t *)fr + 8 + (sub ? 4 : 0);
        int16_t ox = (int16_t)((int16_t)(fr[0] | fr[1] << 8) + part[0]), oy = (int16_t)(part[1] + (int16_t)(fr[2] | fr[3] << 8));
        int16_t dx, dy;
        if ((st = routine_run_work_set(m, ew, calc_sym("sub_prio"), calc_int(part[2]))) != RS_OK) return st;
        if (p.dir) ox = (int16_t)(~ox + 1);
        shield_turn(ox, oy, p.rot, p.rox, p.roy, &dx, &dy);
        if ((st = shield_place(m, ew, &p, dx, dy)) != RS_OK) return st;
        if ((st = routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(1))) != RS_OK ||
            (st = shield_anim(m, ew, 28, 0, part[3])) != RS_OK) return st;
    } else {
        if ((st = shield_place(m, ew, &p, 0, 0)) != RS_OK) return st;
        if ((st = routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(1))) != RS_OK ||
            (st = shield_anim(m, ew, 28, 1, (uint16_t)rival)) != RS_OK) return st;
    }
    return routine_run_call_named(m, calc_sym("shl0b_01_disp_ck"), args, 2, &out);
}

RrStatus rr_calls_shield(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    /* The shield request is implemented in its own source file, not
     * s_pl0b.c. Execute it on the same fighter-local record. */
    if (m->preview && m->data->char_id == 0x0b &&
        !strcmp(name,"shl0b_00_frame_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"shl0b_00") &&
        routine_run_val_eq(routine_run_work_get(args[0].u.work,calc_sym("type")),calc_int(0)) &&
        (!strcmp(m->entry,"sp_slash") || (m->preview_assist && !strcmp(m->entry,"pl0b_sp_atck")))) {
        /* Held shield positioning is display-only in Slash. The actual
         * throw_init resets position, direction, animation and attack data. */
        /* The shield's parts read what the skipped call writes: its disp_flag and its animation group (read at
         * src/shl0b_01.c:122,126). With the fighter's cg_rival 0 the call only hides the shield and forgets its frame
         * (src/shl0b_00.c:1062-1066); otherwise it shows it, turns its animation to group 26 and checks the screen
         * (src/shl0b_00.c:1067-1077,1088), which the run does not follow: those stay values the run does not hold
         * until the shield sets them again. */
        CalcVal rival = calc_none(), master = routine_run_work_get(args[0].u.work, calc_sym("master_w"));
        RrStatus st;
        bool done = false;
        /* With his frame table held (PL0B_DAT.BIN block 4) the call is the game's (shield_frame_set above). */
        if (routine_run_is_work(master) && master.u.work == m->fighter &&
            (st = shield_frame_set(m, args[0].u.work, master.u.work, args, &done)) != RS_OK) return st;
        if (done) {
            *out = calc_none();
            return RS_OK;
        }
        if (routine_run_is_work(master) &&
            (st = routine_run_read(m, master, calc_sym("cg_rival"), &rival)) != RS_OK) return st;
        if (rival.kind == CV_INT && rival.u.i == 0) {
            if ((st = routine_run_work_set(m, args[0].u.work, calc_sym("disp_flag"), calc_int(0))) != RS_OK) return st;
        } else {
            static const char *const wrote[] = {"disp_flag", "char_no.b.grp", "char_no.b.no", "char_no.w"};
            for (size_t i = 0; i < sizeof wrote / sizeof *wrote; i++)
                if ((st = routine_run_work_set(m, args[0].u.work, calc_sym(wrote[i]), calc_none())) != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    /* A part of the shield drawn from the shield's frame (shl0b_01_rot_move) or animation (shl0b_01_norm_move): the
     * game's code with the frame table held (shield_part_move above); otherwise as the interpreter runs it. */
    if (m->preview && m->data->char_id == 0x0b && n == 2 &&
        (!strcmp(name, "shl0b_01_rot_move") || !strcmp(name, "shl0b_01_norm_move")) &&
        routine_run_is_work(args[0]) && args[0].u.work->fx && !strcmp(args[0].u.work->fx->stem, "shl0b_01") &&
        routine_run_is_work(args[1]) && args[1].u.work->fx && !strcmp(args[1].u.work->fx->stem, "shl0b_00")) {
        CalcVal master = routine_run_work_get(args[0].u.work, calc_sym("master_w"));
        bool done = false;
        RrStatus st;
        if (routine_run_is_work(master) && master.u.work == m->fighter &&
            (st = shield_part_move(m, args[0].u.work, args[1].u.work, master.u.work, name[9] == 'r', args, &done)) !=
                RS_OK) return st;
        if (done) {
            *out = calc_none();
            return RS_OK;
        }
    }
    /* A part of the shield (shl0b_01_move, src/shl0b_01.c:110-133) whose shield's disp_flag the run does not hold (the
     * skipped frame_set above): past its end check (:115-119, routine_0 2 once the fighter's routine_0 reaches 2) and
     * the shield_st check (:120-123), every way through it, :124-132 and shl0b_01_rot_move / shl0b_01_norm_move
     * (:158-230), only writes the part's own display: disp_flag, sub_prio, pos, disp_dir, rot[2] and its animation
     * (pl_char_set2, src/pl_char.c:141-160). None frees the part, spawns or writes another work, so its life is the
     * end check's alone, and those fields stay values the run does not hold. False if a later edit of that code freed
     * the part or wrote outside it. */
    if (m->preview && m->data->char_id == 0x0b && !strcmp(name, "shl0b_01_move") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx && !strcmp(args[0].u.work->fx->stem, "shl0b_01") &&
        routine_run_is_work(args[1]) && args[1].u.work->fx && !strcmp(args[1].u.work->fx->stem, "shl0b_00")) {
        RrWork *ew = args[0].u.work, *sw = args[1].u.work, *mw = m->fighter;
        CalcVal master = routine_run_work_get(ew, calc_sym("master_w"));
        CalcVal r0 = routine_run_work_get(mw, calc_sym("routine_0"));
        CalcVal held = calc_none(), disp = routine_run_work_get(sw, calc_sym("disp_flag"));
        bool has_held = calc_map_get(mw->local, calc_sym("shield_st"), &held);
        if (routine_run_is_work(master) && master.u.work == mw &&
            r0.kind == CV_INT && r0.u.i < 2 && !calc_set_has(mw->poisoned, calc_sym("routine_0")) &&
            has_held && held.kind == CV_INT && held.u.i == 0 && !calc_set_has(mw->poisoned, calc_sym("shield_st")) &&
            (disp.kind != CV_INT || calc_set_has(sw->poisoned, calc_sym("disp_flag")))) {
            static const char *const ints[] = {"disp_flag", "sub_prio", "disp_dir", "char_no.b.grp", "char_no.b.no",
                                               "char_no.w", "cg_prm", "cg_type", "cg_ctr", "cg_end_flag", "cg_flag1",
                                               "cg_flag2", "cg_atck_flag", "cg_rival"};
            static const char *const floats[] = {"pos.x", "pos.y", "rot[2]"};
            RrStatus st;
            for (size_t i = 0; i < sizeof ints / sizeof *ints; i++)
                if ((st = routine_run_work_set(m, ew, calc_sym(ints[i]), calc_none())) != RS_OK) return st;
            for (size_t i = 0; i < sizeof floats / sizeof *floats; i++)
                if ((st = rrf_fset(m, ew, floats[i], calc_none())) != RS_OK) return st;
            ew->cur = -1; /* its animation is no longer a row the run holds */
            *out = calc_none();
            return RS_OK;
        }
    }
    if (m->preview && m->data->char_id == 0x0b &&
        !strcmp(name, "shield_req") && n == 3 && args[0].kind == CV_LOCAL &&
        args[0].u.local->work == m->fighter &&
        args[1].kind == CV_INT && args[2].kind == CV_INT &&
        ((args[1].u.i == 0 && args[2].u.i == 1) ||
         (args[1].u.i == 1 && (args[2].u.i == 1 || args[2].u.i == 2)))) {
        const RrxFile *f = routine_run_effects_file("shl0b_00");
        if (f) return rrx_in_file_call(m, rrx_fx(m), f, m->fighter, name, args, n, out);
    }
    *handled = false;
    return RS_OK;
}
