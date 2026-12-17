/* routine_run_coil_jump: see routine_run_coil_jump.h. */
#include "routine_run_coil_jump.h"
#include "routine_run_victim.h"
#include "char_props.h"
#include <string.h>

enum { CHAR_STAND = 0, CHAR_JUMP = 1 }; /* pl_def.h:106-107, pl_data.h */

/* The step of pl_char_set's and pl_char_move's loops (pl_char.c:103-107,
   125-131): past an END row the animation goes on from its loop row. */
static bool row_next(RrCoilJump *j, int *end)
{
    int64_t next;
    bool ended;
    RrVictimAnimResult result = rrv_anim_next(j->d, j->cur, &next, &ended);
    *end = ended;
    if (result != RRV_ANIM_OK) return false;
    j->cur = next;
    j->ctr = (int)(j->d->rows.v[next].ctr & 0xff);
    return true;
}

/* pl_char_set, pl_char.c:116-134 */
static bool char_set(RrCoilJump *j, int group, int no)
{
    int64_t row;
    int end;
    if (!frame_data_map_get(&j->d->start, frame_data_ga_key(group, no), &row) || row < 0 || (uint64_t)row >= j->d->rows.n)
        return false;
    j->cur = row;
    j->ctr = (int)(j->d->rows.v[row].ctr & 0xff);
    for (int guard = 0; !j->ctr; guard++)
        if (guard > 64 || !row_next(j, &end)) return false;
    return true;
}

/* pl_char_move, pl_char.c:97-111: *end is set when the step passed an END row */
static bool char_move(RrCoilJump *j, int *end)
{
    *end = 0;
    j->ctr = (j->ctr - 1) & 0xff;
    if (j->ctr) return true;
    for (int guard = 0; guard == 0 || !j->ctr; guard++)
        if (guard > 64 || !row_next(j, end)) return false;
    return true;
}

bool rr_coil_jump_init(RrCoilJump *j, const FdPlDatCharData *ryu, const char *root, const char **why)
{
    CharPropsInts speed = {0}, limits = {0};
    SrcPatchErr err = {0};
    bool ok = false;
    memset(j, 0, sizeof *j);
    j->d = ryu;
    j->cur = -1;
    /* jump_spd_from (pl_sub.c:793-816): Ryu is pl_type 0 and a vertical
       jump is jump_dir -1, so the record is jump_spd_tbl[0..3]; no speed-up
       and no dash before it. pl_jump_move (pl_sub.c:889-920) keeps spd.x
       inside jump_limit_tbl[0..1]. */
    if (!ryu || ryu->char_id != 0 || !root ||
        !char_props_table_values(root, "src/chrmove.c", "jump_spd_tbl", &speed, &err) ||
        !char_props_table_values(root, "src/chrmove.c", "jump_limit_tbl", &limits, &err) || speed.n < 4 || limits.n < 2)
        *why = "Ryu's jump tables are unavailable";
    else if (speed.v[0] <= 0 || speed.v[1] >= 0)
        *why = "Ryu's vertical jump does not rise and fall";
    else if (speed.v[2] || speed.v[3] || limits.v[0] > 0 || limits.v[1] < 0)
        *why = "Ryu's vertical jump moves sideways";
    else {
        volatile float s = (float)speed.v[0] * 2.142857f, a = (float)speed.v[1] * 2.142857f;
        s = s / 256.0f;
        a = a / 256.0f;
        j->jump_spd = s;
        j->jump_acc = a;
        ok = true;
    }
    src_patch_err_free(&err);
    VEC_FREE(&speed);
    VEC_FREE(&limits);
    return ok;
}

/* pl_act_set( N_JUMP ) (pl_act.c:1291-1310) and its act_jump (1366-1397):
   sjump_ck (1775-1784) leaves a fighter on the ground there, the stick has
   neither side, so jump_dir is -1 and the animation Char_Jump 0. */
static bool jump_set(RrCoilJump *j, const char **why)
{
    j->act = RR_CJ_JUMP;
    j->stance = RR_CJ_STANCE_STAND;
    if (j->y != 0.0f) { *why = "Ryu's jump starts off the ground"; return false; }
    if (!char_set(j, CHAR_JUMP, 0)) { *why = "Ryu has no vertical jump animation"; return false; }
    j->spd_y = j->jump_spd;
    j->acc_y = j->jump_acc;
    j->start = j->frames;
    j->land = 0;
    return true;
}

/* One player_move of a free Ryu: pl_normal's act (pl_main.c:298-319).
   *again: pl_act_set raised move_again_flag (pl_act.c:1307), so
   pl_work_move runs him once more this frame (pl_tag.c:196-199). */
static bool player_move(RrCoilJump *j, bool up, bool *again, const char **why)
{
    int end;
    *again = false;
    switch (j->act) {
    case RR_CJ_STAND:
        /* act_stand, pl_main.c:334-377. With the stick up alone,
           act_stand_ck (404-417) reaches pl_jump_ck (pl_act.c:324-329). */
        if (up) { *again = true; return jump_set(j, why); }
        if (j->cur >= 0 && !char_move(j, &end)) { *why = "Ryu's idle animation is broken"; return false; }
        return true;
    case RR_CJ_JUMP:
        /* act_jump, pl_main.c:529-543: "!cg_type & 0x0f" is 1 only for a
           cg_type of 0; any other row is stepped, and the take-off waits
           while the low four bits stay set. */
        j->stance = RR_CJ_STANCE_STAND;
        if (j->d->rows.v[j->cur].ftype != 0) {
            if (!char_move(j, &end)) { *why = "Ryu's take-off animation is broken"; return false; }
            if (j->d->rows.v[j->cur].ftype & 0x0f) return true;
        }
        j->stance = RR_CJ_STANCE_AIR;
        j->act = RR_CJ_JUMP_AIR;   /* act_jump calls act_jump_air (540) */
        /* fall through */
    case RR_CJ_JUMP_AIR: {
        /* act_jump_air, pl_main.c:524-542: no button, no guard, Ryu has
           no wall jump or air jump (pl_def.h:43-46, air_jump_max_tbl);
           pl_char_move, pl_jump_move (pl_sub.c:895-896), pl_land_ck
           (pl_act.c:1043-1065) and pl_land_set (1100-1120). */
        if (!char_move(j, &end)) { *why = "Ryu's jump animation is broken"; return false; }
        volatile float y = j->y + j->spd_y, s = j->spd_y + j->acc_y;
        j->y = y;
        j->spd_y = s;
        if (j->y > 0.0f) { j->stance = RR_CJ_STANCE_AIR; return true; }
        j->y = 0.0f;
        j->stance = RR_CJ_STANCE_STAND;
        j->spd_y = j->acc_y = 0.0f;
        j->act = RR_CJ_LAND;
        j->land = j->frames;
        if (!char_set(j, CHAR_JUMP, 3)) { *why = "Ryu has no landing animation"; return false; }
        return true;
    }
    case RR_CJ_LAND:
        /* act_land, pl_main.c:547-562 */
        if (up) { *again = true; return jump_set(j, why); }
        if (!char_move(j, &end)) { *why = "Ryu's landing animation is broken"; return false; }
        if (end) {
            /* pl_act_set( N_STAND ) and its act_stand (pl_act.c:1313-1345) */
            j->act = RR_CJ_STAND;
            j->stance = RR_CJ_STANCE_STAND;
            if (!char_set(j, CHAR_STAND, 0)) { *why = "Ryu has no standing animation"; return false; }
            *again = true;
        }
        return true;
    }
    *why = "Ryu is in an act the jump model does not hold";
    return false;
}

bool rr_coil_jump_frame(RrCoilJump *j, bool up, const char **why)
{
    bool again;
    j->frames++;
    if (!player_move(j, up, &again, why)) return false;
    if (again && !player_move(j, up, &again, why)) return false;
    return true;
}
