/*
 * training_displays.c  Hitbox/hurtbox viewer, frame meter, input display, and combat readouts
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "rd.h"
#include "menu_sdl.h"
#include "training.h"
#include "training_keys.h"
#include "playback.h"
#include "replay.h"
#include "net_session.h"
#include "mvc2_training_api.h"
#include "frame_meter.h"
#include "input_display.h"
#include "training_displays.h"

static int td_enabled[TD_COUNT];
static int td_inited;
static int td_persist;

static MVC2_TRAINING_SNAPSHOT td_snap;
static int td_snap_valid;

static FM_STATE td_fm;
static ID_STATE td_id;

static int td_has_prev_gauge;
static int td_prev_gauge[2];
static int td_last_gauge_cost[2];
/* PDS: the flagged moves of each side's current combo, or of its last one until the next begins */
static struct { int n; struct MVC2_TR_PDS rows[MVC2_TR_PDS_MAX]; } td_pds[2];
static unsigned int td_last_fc;

static const char* const td_cfg_keys[TD_COUNT] = {
    "tr_disp_boxes",
    "tr_disp_meter",
    "tr_disp_inputs",
    "tr_disp_readouts",
};

static const char* const td_labels[TD_COUNT] = {
    "HITBOXES",
    "FRAME METER",
    "INPUT DISPLAY",
    "COMBAT READOUTS",
};

static int parse_on(const char* v) {
    if (v == NULL) {
        return 0;
    }
    return strcmp(v, "on") == 0 || strcmp(v, "1") == 0 || strcmp(v, "yes") == 0 || strcmp(v, "true") == 0;
}

void training_displays_init(void) {
    int i;
    if (!td_inited) {
        const char* env = host_env_str("MVC2_DISPLAYS");
        for (i = 0; i < TD_COUNT; i++) {
            td_enabled[i] = !td_persist ? 0 : parse_on(config_get(td_cfg_keys[i]));
        }
        if (env != NULL && env[0] != 0) {
            const char* p = env;
            while (*p != 0) {
                size_t len = strcspn(p, ",");
                if ((len == 3 && strncmp(p, "all", 3) == 0)) {
                    for (i = 0; i < TD_COUNT; i++) td_enabled[i] = 1;
                } else {
                    static const char* const names[TD_COUNT] = { "boxes", "meter", "inputs", "readouts" };
                    for (i = 0; i < TD_COUNT; i++) {
                        if (strlen(names[i]) == len && strncmp(p, names[i], len) == 0) {
                            td_enabled[i] = 1;
                        }
                    }
                }
                p += len;
                if (*p == ',') p++;
            }
        }
        fm_init(&td_fm);
        id_init(&td_id);
        td_inited = 1;
    }
}

void training_displays_set_persist(int on) {
    td_persist = on ? 1 : 0;
}

void training_displays_reset(void) {
    fm_reset(&td_fm);
    id_reset(&td_id);
    td_snap_valid = 0;
    td_has_prev_gauge = 0;
    td_prev_gauge[0] = td_prev_gauge[1] = 0;
    td_last_gauge_cost[0] = td_last_gauge_cost[1] = 0;
    memset(td_pds, 0, sizeof td_pds);
    td_last_fc = 0u;
}

int training_displays_get(TD_FLAG which) {
    training_displays_init();
    if (which < 0 || which >= TD_COUNT) {
        return 0;
    }
    return td_enabled[which];
}

void training_displays_set(TD_FLAG which, int on) {
    training_displays_init();
    if (which < 0 || which >= TD_COUNT) {
        return;
    }
    td_enabled[which] = on ? 1 : 0;
    if (td_persist) {
        config_set(td_cfg_keys[which], td_enabled[which] ? "on" : "off");
    }
}

int training_displays_saved_movelist(void) {
    training_displays_init();
    return td_persist && parse_on(config_get("tr_disp_movelist"));
}

void training_displays_save_movelist(int on) {
    if (td_persist) {
        config_set("tr_disp_movelist", on ? "on" : "off");
    }
}

void training_displays_toggle(TD_FLAG which) {
    training_displays_set(which, !training_displays_get(which));
}

const char* training_displays_label(TD_FLAG which) {
    if (which < 0 || which >= TD_COUNT) {
        return "";
    }
    return td_labels[which];
}

static int displays_mode_allowed(void) {
    const MVC2_TRAINING_API* api;
    if (netplay_session_active()) {
        return 0;
    }
    if (replay_session_is_active()) {
        return 1;
    }
    api = training_api();
    return api != NULL && api->state() == MVC2_TRAINING_FIGHT;
}

static int fetch_snapshot(MVC2_TRAINING_SNAPSHOT* out) {
    const MVC2_TRAINING_API* api = training_api();
    if (api == NULL || api->get_snapshot == NULL || !displays_mode_allowed()) {
        return 0;
    }
    if (!api->get_snapshot(out)) {
        return 0;
    }
    /* the loops that draw read out->boxes up to box_count: a count the patch filled wrong must not run past the array */
    if (out->box_count < 0) {
        out->box_count = 0;
    } else if (out->box_count > MVC2_TR_MAX_BOXES) {
        out->box_count = MVC2_TR_MAX_BOXES;
    }
    return 1;
}

void training_displays_tick(void) {
    MVC2_TRAINING_SNAPSHOT snap;
    const HOST_INPUT* hi;
    uint32_t raw_jvs[2];
    int dirs[2];
    int s;

    menu_game_poll();   /* the game's training menu's page of the F1 options (menu_sdl.c) */
    training_displays_init();
    if (!fetch_snapshot(&snap)) {
        td_snap_valid = 0;
        return;
    }

    if (td_snap_valid) {
        if (snap.frame_counter < td_last_fc || (snap.frame_counter - td_last_fc) > 4u) {
            training_displays_reset();
        }
    }

    td_snap = snap;
    td_snap_valid = 1;

    if (snap.paused) {
        return;
    }
    if (snap.frame_counter == td_last_fc && td_has_prev_gauge) {
        return;
    }
    td_last_fc = snap.frame_counter;

    fm_step(&td_fm, &snap);

    hi = host_input();
    raw_jvs[0] = hi != NULL ? hi->player[0] : 0u;
    raw_jvs[1] = hi != NULL ? hi->player[1] : 0u;
    for (s = 0; s < 2; s++) {
        int wn = snap.sides[s].point_work_no;
        dirs[s] = (wn < 6 && snap.fighters[wn].active_slot) ? snap.fighters[wn].dir : (s == 0 ? 1 : 0);
    }
    id_step(&td_id, snap.frame_counter, raw_jvs, dirs);

    for (s = 0; s < 2; s++) {
        int g = (int)snap.sides[s].gauge_level * 144 + (int)snap.sides[s].gauge;
        if (td_has_prev_gauge && g < td_prev_gauge[s]) {
            td_last_gauge_cost[s] = td_prev_gauge[s] - g;
        }
        td_prev_gauge[s] = g;
    }
    td_has_prev_gauge = 1;
}

int training_displays_has_hud(void) {
    int i;
    if (menu_game_shown()) {
        return 1;   /* the game's training menu's page of these options (menu_sdl.c) */
    }
    training_displays_init();
    if (!displays_mode_allowed()) {
        return 0;
    }
    for (i = 0; i < TD_COUNT; i++) {
        if (td_enabled[i]) {
            return 1;
        }
    }
    return 0;
}

int training_displays_key(int scancode, int ctrl_held, int repeat) {
    if (repeat || netplay_session_active()) {
        return 0;
    }
    if (scancode == TRK_DISP_BOXES_F) {
        training_displays_toggle(TD_BOXES);
        return 1;
    }
    if (ctrl_held) {
        if (scancode == TRK_DISP_BOXES) {
            training_displays_toggle(TD_BOXES);
            return 1;
        }
        if (scancode == TRK_DISP_METER) {
            training_displays_toggle(TD_METER);
            return 1;
        }
        if (scancode == TRK_DISP_INPUTS) {
            training_displays_toggle(TD_INPUTS);
            return 1;
        }
        if (scancode == TRK_DISP_READOUTS) {
            training_displays_toggle(TD_READOUTS);
            return 1;
        }
    }
    return 0;
}

int training_displays_action(const char* name) {
    if (name == NULL) {
        return 0;
    }
    if (strcmp(name, "boxes") == 0) {
        training_displays_toggle(TD_BOXES);
        return 1;
    }
    if (strcmp(name, "meter") == 0) {
        training_displays_toggle(TD_METER);
        return 1;
    }
    if (strcmp(name, "inputs") == 0) {
        training_displays_toggle(TD_INPUTS);
        return 1;
    }
    if (strcmp(name, "readouts") == 0) {
        training_displays_toggle(TD_READOUTS);
        return 1;
    }
    return 0;
}

/* ---- drawing primitives ---- */

static uint32_t blend_px(uint32_t dst, uint32_t src) {
    uint32_t a = (src >> 24) & 0xFFu;
    uint32_t inv;
    if (a == 0u) {
        return dst;
    }
    if (a == 255u) {
        return src;
    }
    inv = 255u - a;
    return 0xFF000000u |
           ((((((dst >> 16) & 0xFFu) * inv + ((src >> 16) & 0xFFu) * a) / 255u) & 0xFFu) << 16) |
           ((((((dst >> 8) & 0xFFu) * inv + ((src >> 8) & 0xFFu) * a) / 255u) & 0xFFu) << 8) |
           ((((dst & 0xFFu) * inv + (src & 0xFFu) * a) / 255u) & 0xFFu);
}

static void fill_argb(uint32_t* buf, int bw, int bh, int x, int y, int w, int h, uint32_t col) {
    int ry, rx;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > bw ? bw : (x + w);
    int y1 = (y + h) > bh ? bh : (y + h);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    for (ry = y0; ry < y1; ry++) {
        uint32_t* row = buf + (size_t)ry * (size_t)bw;
        for (rx = x0; rx < x1; rx++) {
            row[rx] = blend_px(row[rx], col);
        }
    }
}

static void rect_outline_argb(uint32_t* buf, int bw, int bh, int x0, int y0, int x1, int y1,
                              uint32_t fill_col, uint32_t edge_col) {
    int ry, rx;
    int cx0, cy0, cx1, cy1;
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    cx0 = x0 < 0 ? 0 : x0;
    cy0 = y0 < 0 ? 0 : y0;
    cx1 = x1 > bw ? bw : x1;
    cy1 = y1 > bh ? bh : y1;
    if (cx0 >= cx1 || cy0 >= cy1) {
        return;
    }
    fill_argb(buf, bw, bh, cx0, cy0, cx1 - cx0, cy1 - cy0, fill_col);
    for (rx = cx0; rx < cx1; rx++) {
        if (y0 >= 0 && y0 < bh) buf[(size_t)y0 * (size_t)bw + (size_t)rx] = blend_px(buf[(size_t)y0 * (size_t)bw + (size_t)rx], edge_col);
        if (y1 - 1 >= 0 && y1 - 1 < bh) buf[(size_t)(y1 - 1) * (size_t)bw + (size_t)rx] = blend_px(buf[(size_t)(y1 - 1) * (size_t)bw + (size_t)rx], edge_col);
    }
    for (ry = cy0; ry < cy1; ry++) {
        if (x0 >= 0 && x0 < bw) buf[(size_t)ry * (size_t)bw + (size_t)x0] = blend_px(buf[(size_t)ry * (size_t)bw + (size_t)x0], edge_col);
        if (x1 - 1 >= 0 && x1 - 1 < bw) buf[(size_t)ry * (size_t)bw + (size_t)(x1 - 1)] = blend_px(buf[(size_t)ry * (size_t)bw + (size_t)(x1 - 1)], edge_col);
    }
}

static void box_colors(const MVC2_TR_BOX* b, uint32_t* out_fill, uint32_t* out_edge) {
    switch (b->kind) {
    case MVC2_TR_BOX_ATCK:
        *out_fill = b->active ? 0x48FF2828u : 0x24A83838u;
        *out_edge = b->active ? 0xEEFF3030u : 0x99C04040u;
        break;
    case MVC2_TR_BOX_THROW:
        *out_fill = b->active ? 0x48FF38E0u : 0x24A83098u;
        *out_edge = b->active ? 0xEEFF40E8u : 0x99C048B0u;
        break;
    case MVC2_TR_BOX_HURT:
        *out_fill = b->active ? 0x2A32E058u : 0x244088FFu;
        *out_edge = b->active ? 0xCC38EE60u : 0x99509CFFu;
        break;
    case MVC2_TR_BOX_CATCH:
        *out_fill = b->active ? 0x2638D8FFu : 0x16287090u;
        *out_edge = b->active ? 0xCC40E0FFu : 0x803888AAu;
        break;
    case MVC2_TR_BOX_PUSH:
        *out_fill = b->active ? 0x1EFFD838u : 0x10B09030u;
        *out_edge = b->active ? 0xC8FFE040u : 0x70B89838u;
        break;
    case MVC2_TR_BOX_PROJ_ATCK:
        *out_fill = b->active ? 0x4CFF7820u : 0x24A85820u;
        *out_edge = b->active ? 0xEEFF8828u : 0x99C06828u;
        break;
    case MVC2_TR_BOX_PROJ_HURT:
        *out_fill = 0x2688FF60u;
        *out_edge = 0xC098FF70u;
        break;
    default:
        *out_fill = 0x20FFFFFFu;
        *out_edge = 0x80FFFFFFu;
        break;
    }
}

/* Draw pushboxes -> hurtboxes -> catchboxes -> attack/throw/proj so offensive boxes remain crisp on top */
static const unsigned char draw_order[] = {
    MVC2_TR_BOX_PUSH,
    MVC2_TR_BOX_HURT,
    MVC2_TR_BOX_PROJ_HURT,
    MVC2_TR_BOX_CATCH,
    MVC2_TR_BOX_ATCK,
    MVC2_TR_BOX_THROW,
    MVC2_TR_BOX_PROJ_ATCK,
};

static int refresh_live_boxes_snapshot(MVC2_TRAINING_SNAPSHOT* snap) {
    if (fetch_snapshot(snap)) {
        td_snap = *snap;
        td_snap_valid = 1;
        return 1;
    }
    return 0;
}

void training_displays_draw_boxes_argb(uint32_t* argb, int w, int h) {
    MVC2_TRAINING_SNAPSHOT snap;
    float scale, ox;
    size_t p;
    int i;

    if (argb == NULL || !training_displays_get(TD_BOXES) || !displays_mode_allowed()) {
        return;
    }
    if (!refresh_live_boxes_snapshot(&snap)) {
        return;
    }
    scale = (float)h / (float)RD_HEIGHT;
    ox = ((float)w - (float)RD_WIDTH * scale) * 0.5f;
    for (p = 0; p < sizeof draw_order; p++) {
        unsigned char kind = draw_order[p];
        for (i = 0; i < snap.box_count; i++) {
            const MVC2_TR_BOX* b = &snap.boxes[i];
            uint32_t fc, ec;
            int x0, y0, x1, y1;
            if (b->kind != kind) {
                continue;
            }
            box_colors(b, &fc, &ec);
            x0 = (int)floorf(ox + b->x0 * scale + 0.5f);
            y0 = (int)floorf(b->y0 * scale + 0.5f);
            x1 = (int)floorf(ox + b->x1 * scale + 0.5f);
            y1 = (int)floorf(b->y1 * scale + 0.5f);
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            rect_outline_argb(argb, w, h, x0, y0, x1, y1, fc, ec);
        }
    }
}

void training_displays_draw_view_argb(uint32_t* view_argb, int vw, int vh, const uint32_t* hud_argb, int hw, int hh) {
    float scale, ox;
    int dy, dx;
    if (view_argb == NULL || vw <= 0 || vh <= 0) {
        return;
    }
    training_displays_draw_boxes_argb(view_argb, vw, vh);
    if (hud_argb == NULL || hw <= 0 || hh <= 0) {
        return;
    }
    scale = (float)vh / (float)hh;
    ox = ((float)vw - (float)hw * scale) * 0.5f;
    for (dy = 0; dy < vh; dy++) {
        int sy = (int)((float)dy / scale);
        if (sy < 0) sy = 0;
        if (sy >= hh) sy = hh - 1;
        for (dx = 0; dx < vw; dx++) {
            int sx = (int)(((float)dx - ox) / scale);
            if (sx < 0 || sx >= hw) {
                continue;
            }
            {
                uint32_t src = hud_argb[(size_t)sy * (size_t)hw + (size_t)sx];
                if ((src >> 24) != 0u) {
                    view_argb[(size_t)dy * (size_t)vw + (size_t)dx] =
                        blend_px(view_argb[(size_t)dy * (size_t)vw + (size_t)dx], src);
                }
            }
        }
    }
}

void training_displays_draw_boxes_sdl(struct SDL_Renderer* renderer, int aspect_16_9) {
    MVC2_TRAINING_SNAPSHOT snap;
    float scale, ox, cw, ch;
    size_t p;
    int i;

    if (renderer == NULL || !training_displays_get(TD_BOXES) || !displays_mode_allowed()) {
        return;
    }
    if (!refresh_live_boxes_snapshot(&snap)) {
        return;
    }
    scale = aspect_16_9 ? 1.125f : 1.0f;
    ox = aspect_16_9 ? 120.0f : 0.0f;
    cw = aspect_16_9 ? 960.0f : (float)RD_WIDTH;
    ch = aspect_16_9 ? 540.0f : (float)RD_HEIGHT;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (p = 0; p < sizeof draw_order; p++) {
        unsigned char kind = draw_order[p];
        for (i = 0; i < snap.box_count; i++) {
            const MVC2_TR_BOX* b = &snap.boxes[i];
            uint32_t fc, ec;
            float x0 = ox + b->x0 * scale;
            float y0 = b->y0 * scale;
            float x1 = ox + b->x1 * scale;
            float y1 = b->y1 * scale;
            if (b->kind != kind || x1 < 0.0f || x0 > cw || y1 < 0.0f || y0 > ch) {
                continue;
            }
            if (x0 < 0.0f) x0 = 0.0f;
            if (y0 < 0.0f) y0 = 0.0f;
            if (x1 > cw) x1 = cw;
            if (y1 > ch) y1 = ch;
            if (x1 <= x0 || y1 <= y0) {
                continue;
            }
            box_colors(b, &fc, &ec);
#ifdef MVC2_SDL3
            {
                SDL_FRect r = { x0, y0, x1 - x0, y1 - y0 };
                SDL_SetRenderDrawColor(renderer, (fc >> 16) & 0xFF, (fc >> 8) & 0xFF, fc & 0xFF, (fc >> 24) & 0xFF);
                SDL_RenderFillRect(renderer, &r);
                SDL_SetRenderDrawColor(renderer, (ec >> 16) & 0xFF, (ec >> 8) & 0xFF, ec & 0xFF, (ec >> 24) & 0xFF);
                SDL_RenderRect(renderer, &r);
            }
#else
            {
                SDL_Rect r = { (int)x0, (int)y0, (int)(x1 - x0) + 1, (int)(y1 - y0) + 1 };
                SDL_SetRenderDrawColor(renderer, (fc >> 16) & 0xFF, (fc >> 8) & 0xFF, fc & 0xFF, (fc >> 24) & 0xFF);
                SDL_RenderFillRect(renderer, &r);
                SDL_SetRenderDrawColor(renderer, (ec >> 16) & 0xFF, (ec >> 8) & 0xFF, ec & 0xFF, (ec >> 24) & 0xFF);
                SDL_RenderDrawRect(renderer, &r);
            }
#endif
        }
    }
}

static uint32_t fm_color(FM_CLASS c) {
    switch (c) {
    case FM_ACTIONABLE:   return 0xCC222836u;
    case FM_STARTUP:      return 0xFF38D470u; /* green */
    case FM_ACTIVE:       return 0xFFFF3848u; /* bright red */
    case FM_ACTIVE_GAP:   return 0xFFFF9830u; /* amber gap inside multi-hit */
    case FM_RECOVERY:     return 0xFF3888FFu; /* blue */
    case FM_HITSTUN:      return 0xFFFFDC38u; /* yellow */
    case FM_BLOCKSTUN:    return 0xFF38E0EEu; /* cyan */
    case FM_HITSTOP:      return 0xFF98A0B0u; /* gray */
    case FM_SUPER_FREEZE: return 0xFFC058FFu; /* purple */
    case FM_LANDING:      return 0xFF7C70E8u; /* indigo */
    default:              return 0x80121620u;
    }
}

static const char* fm_cls_tag(FM_CLASS c) {
    switch (c) {
    case FM_ACTIONABLE:   return "IDLE";
    case FM_STARTUP:      return "STUP";
    case FM_ACTIVE:       return "ACTV";
    case FM_ACTIVE_GAP:   return "GAP ";
    case FM_RECOVERY:     return "REC ";
    case FM_HITSTUN:      return "HIT ";
    case FM_BLOCKSTUN:    return "BLK ";
    case FM_HITSTOP:      return "STOP";
    case FM_SUPER_FREEZE: return "FRZ ";
    case FM_LANDING:      return "LAND";
    default:              return "--- ";
    }
}

static void draw_frame_meter(uint32_t* argb, int w, int h, const MVC2_TRAINING_SNAPSHOT* snap) {
    FM_ROW_REF rows[FM_MAX_VISIBLE_ROWS];
    int n_rows = fm_visible_rows(&td_fm, snap, rows, FM_MAX_VISIBLE_ROWS);
    int panel_w = 432;
    int panel_x = (w - panel_w) / 2;
    int cells = 64;
    int cell_pitch = 4;
    int bar_x = panel_x + 42;
    int row_h = 11;
    int header_h = 12;
    int total_h, panel_y, r, i;
    char hdr[96], adv1[12], adv2[12];
    int p1wn = snap->sides[0].point_work_no < 6 ? snap->sides[0].point_work_no : 0;
    int p2wn = snap->sides[1].point_work_no < 6 ? snap->sides[1].point_work_no : 1;

    if (n_rows <= 0) {
        return;
    }
    total_h = header_h + n_rows * row_h + 4;
    panel_y = h - 50 - total_h;
    if (panel_y < 106) {
        panel_y = 106;
    }
    fill_argb(argb, w, h, panel_x, panel_y, panel_w, total_h, 0xCC0C101Au);

    if (td_fm.has_cur_advantage[0]) snprintf(adv1, sizeof adv1, "%+d", td_fm.cur_advantage[0]);
    else if (td_fm.has_advantage[0]) snprintf(adv1, sizeof adv1, "%+d", td_fm.last_advantage[0]);
    else snprintf(adv1, sizeof adv1, "--");

    if (td_fm.has_cur_advantage[1]) snprintf(adv2, sizeof adv2, "%+d", td_fm.cur_advantage[1]);
    else if (td_fm.has_advantage[1]) snprintf(adv2, sizeof adv2, "%+d", td_fm.last_advantage[1]);
    else snprintf(adv2, sizeof adv2, "--");

    if (td_fm.slots[p1wn].has_move_data) {
        snprintf(hdr, sizeof hdr, "P1 S:%d A:%d R:%d ADV:%s",
                 td_fm.slots[p1wn].last_startup, td_fm.slots[p1wn].last_active, td_fm.slots[p1wn].last_recovery, adv1);
    } else {
        snprintf(hdr, sizeof hdr, "P1 S:- A:- R:- ADV:%s", adv1);
    }
    menu_text(argb, w, h, panel_x + 4, panel_y + 2, hdr, 0xFF88D4FFu, 1);

    if (td_fm.slots[p2wn].has_move_data) {
        snprintf(hdr, sizeof hdr, "P2 S:%d A:%d R:%d ADV:%s",
                 td_fm.slots[p2wn].last_startup, td_fm.slots[p2wn].last_active, td_fm.slots[p2wn].last_recovery, adv2);
    } else {
        snprintf(hdr, sizeof hdr, "P2 S:- A:- R:- ADV:%s", adv2);
    }
    menu_text(argb, w, h, panel_x + panel_w - menu_text_width(hdr, 1) - 4, panel_y + 2, hdr, 0xFFFF9898u, 1);

    for (r = 0; r < n_rows; r++) {
        const FM_SLOT* sl = &td_fm.slots[rows[r].work_no];
        int ry = panel_y + header_h + r * row_h;
        char lbl[8], tail[28];
        FM_CLASS latest = fm_slot_cell_at(sl, 1, 0);
        uint32_t label_col = rows[r].side == 0 ? 0xFF88D4FFu : 0xFFFF9898u;

        if (rows[r].role == 0) snprintf(lbl, sizeof lbl, "P%d", rows[r].side + 1);
        else snprintf(lbl, sizeof lbl, "P%dA%d", rows[r].side + 1, rows[r].role);
        menu_text(argb, w, h, panel_x + 4, ry + 2, lbl, label_col, 1);

        for (i = 0; i < cells; i++) {
            FM_CLASS c = fm_slot_cell_at(sl, cells, i);
            fill_argb(argb, w, h, bar_x + i * cell_pitch, ry + 1, cell_pitch - 1, row_h - 2, fm_color(c));
        }
        if (sl->has_move_data) {
            snprintf(tail, sizeof tail, "%s %2d/%2d/%2d", fm_cls_tag(latest),
                     sl->last_startup, sl->last_active, sl->last_recovery);
        } else {
            snprintf(tail, sizeof tail, "%s  -/-/-", fm_cls_tag(latest));
        }
        menu_text(argb, w, h, bar_x + cells * cell_pitch + 6, ry + 2, tail, 0xFFE0E6F0u, 1);
    }
}

static void format_assist(const MVC2_TRAINING_SNAPSHOT* snap, int wn, char* dst, int cap) {
    if (wn >= 6) {
        snprintf(dst, (size_t)cap, "--");
        return;
    }
    if (snap->fighters[wn].vital <= 0) {
        snprintf(dst, (size_t)cap, "KO");
    } else if (snap->fighters[wn].vital_red_wait > 0) {
        snprintf(dst, (size_t)cap, "%df", (int)snap->fighters[wn].vital_red_wait);
    } else if (snap->fighters[wn].active_slot) {
        snprintf(dst, (size_t)cap, "OUT");
    } else {
        snprintf(dst, (size_t)cap, "OK");
    }
}

/* What a use of a flagged move lost, for the PDS rows: B its bounce, H its hard knockdown, T its refusal of the air
   recovery, S1 to S3 its hit stun cut to 3/4, 1/2 and 1/4, E it no longer combos; EXEMPT when an install kept them. */
static void format_pds_lost(unsigned lost, char* dst, int cap) {
    int cut = (int)((lost & MVC2_TR_PDS_STUN_MASK) >> MVC2_TR_PDS_STUN_SHIFT);
    char st[4] = "";

    if (lost & MVC2_TR_PDS_EXEMPT) {
        snprintf(dst, (size_t)cap, "EXEMPT");
        return;
    }
    if (cut) snprintf(st, sizeof st, "S%d", cut);
    snprintf(dst, (size_t)cap, "%s%s%s%s%s", (lost & MVC2_TR_PDS_NO_BOUNCE) ? "B" : "", (lost & MVC2_TR_PDS_NO_HARD) ? "H" : "",
             (lost & MVC2_TR_PDS_TECH) ? "T" : "", st, (lost & MVC2_TR_PDS_END) ? "E" : "");
    if (!dst[0]) snprintf(dst, (size_t)cap, "-");
}

/* PDS (src/pl_pds.c): under a side's readouts, a row for each flagged move its combo on the opponent's point character
   has used: the move's group, its uses, the percent of damage the latest dealt, its step (uses past the free ones) and
   what that use lost. The rows of the last combo stay until the next combo uses a flagged move. */
static void draw_pds(uint32_t* argb, int w, int h, const MVC2_TRAINING_SNAPSHOT* snap, int s, int rx, int ry, int rw) {
    int ow = snap->sides[s ^ 1].point_work_no < 6 ? snap->sides[s ^ 1].point_work_no : (s ^ 1);
    const MVC2_TR_FIGHTER* vt = &snap->fighters[ow];
    int i, n = vt->pds_n > MVC2_TR_PDS_MAX ? MVC2_TR_PDS_MAX : vt->pds_n;

    if (n > 0) {
        td_pds[s].n = n;
        memcpy(td_pds[s].rows, vt->pds, sizeof td_pds[s].rows);
    }
    if (td_pds[s].n <= 0) {
        return;
    }
    fill_argb(argb, w, h, rx, ry, rw, 13 + td_pds[s].n * 9, 0xC010141Eu);
    menu_text(argb, w, h, rx + 4, ry + 2, "PDS  USES DMG  STEP LOST", 0xFFFFA8E0u, 1);
    for (i = 0; i < td_pds[s].n; i++) {
        const struct MVC2_TR_PDS* p = &td_pds[s].rows[i];
        int step = p->cnt > p->free_uses ? p->cnt - p->free_uses : 0;
        char lost[12], tag[8], line[64];

        format_pds_lost(p->lost, lost, sizeof lost);
        if (p->kind == 3) {
            snprintf(tag, sizeof tag, "#%-3u", (unsigned)p->group);
        } else if (p->kind == 2) {
            snprintf(tag, sizeof tag, "S%02X ", (unsigned)p->group);
        } else {
            snprintf(tag, sizeof tag, "M%02X ", (unsigned)p->group);
        }
        snprintf(line, sizeof line, "%-4s x%-3d %3d%% %-4d %s", tag, (int)p->cnt, (int)p->pct, step, lost);
        menu_text(argb, w, h, rx + 4, ry + 11 + i * 9, line, p->lost & ~MVC2_TR_PDS_EXEMPT ? 0xFFFF9898u : 0xFFE6ECF5u, 1);
    }
}

static void draw_readouts(uint32_t* argb, int w, int h, const MVC2_TRAINING_SNAPSHOT* snap) {
    int s;
    for (s = 0; s < 2; s++) {
        const MVC2_TR_SIDE* sd = &snap->sides[s];
        int pw = sd->point_work_no < 6 ? sd->point_work_no : s;
        const MVC2_TR_FIGHTER* pt = &snap->fighters[pw];
        char l1[40], l2[40], l3[40], l4[40], a1[10], a2[10];
        const char* tag_st;
        int rx = (s == 0) ? 100 : (w - 100 - 168);
        int ry = 56;
        int rw = 168, rh = 40;
        uint32_t hdr_col = s == 0 ? 0xFF88D4FFu : 0xFFFF9898u;

        fill_argb(argb, w, h, rx, ry, rw, rh, 0xC010141Eu);
        if (sd->last_hit_chip) {
            snprintf(l1, sizeof l1, "DMG:%d C(%d) %d%%", (int)sd->combo_damage, (int)sd->last_hit_damage, (int)sd->damage_scale_pct);
        } else {
            snprintf(l1, sizeof l1, "DMG:%d (%d) %d%%", (int)sd->combo_damage, (int)sd->last_hit_damage, (int)sd->damage_scale_pct);
        }
        if (td_last_gauge_cost[s] > 0) {
            snprintf(l2, sizeof l2, "RED:%d  G:%d/%03d -%d", (int)pt->vital_red, (int)sd->gauge_level, (int)sd->gauge, td_last_gauge_cost[s]);
        } else {
            snprintf(l2, sizeof l2, "RED:%d  G:%d/%03d", (int)pt->vital_red, (int)sd->gauge_level, (int)sd->gauge);
        }
        format_assist(snap, sd->assist1_work_no, a1, sizeof a1);
        format_assist(snap, sd->assist2_work_no, a2, sizeof a2);
        snprintf(l3, sizeof l3, "A1:%-4s A2:%-4s", a1, a2);

        if (pt->active_tag_lockout) tag_st = "LOCK";
        else if (sd->active_tag_pending) tag_st = "PND";
        else tag_st = "OK";
        snprintf(l4, sizeof l4, "GB:%d WB:%d TAG:%s CT:%d", (int)pt->gb_used, (int)pt->wb_used, tag_st, (int)sd->counter_tags_left);

        menu_text(argb, w, h, rx + 4, ry + 2, l1, hdr_col, 1);
        menu_text(argb, w, h, rx + 4, ry + 11, l2, 0xFFE6ECF5u, 1);
        menu_text(argb, w, h, rx + 4, ry + 20, l3, 0xFF98F5A0u, 1);
        menu_text(argb, w, h, rx + 4, ry + 29, l4, 0xFFFFD870u, 1);
        draw_pds(argb, w, h, snap, s, rx, ry + rh + 2, rw);
    }
}

static void draw_displays_hud(uint32_t* argb, int w, int h);

void training_displays_draw_hud(uint32_t* argb, int w, int h) {
    if (menu_game_page_up()) {
        menu_game_draw(argb, w, h);     /* the page covers the fight: no displays under it */
        return;
    }
    draw_displays_hud(argb, w, h);
}

static void draw_displays_hud(uint32_t* argb, int w, int h) {
    MVC2_TRAINING_SNAPSHOT snap;

    training_displays_init();
    if (argb == NULL || w <= 0 || h <= 0 || !displays_mode_allowed()) {
        return;
    }
    if (!refresh_live_boxes_snapshot(&snap)) {
        return;
    }
    if (td_enabled[TD_INPUTS]) {
        id_draw_side(&td_id.sides[0], argb, w, h, 6, 56, 0, 12);
        id_draw_side(&td_id.sides[1], argb, w, h, w - 6, 56, 1, 12);
    }
    if (td_enabled[TD_READOUTS]) {
        draw_readouts(argb, w, h, &snap);
    }
    if (td_enabled[TD_METER]) {
        draw_frame_meter(argb, w, h, &snap);
    }
}

static void clear_display_flags(void) {
    int i;
    for (i = 0; i < TD_COUNT; i++) {
        training_displays_set((TD_FLAG)i, 0);
    }
}

static int check_replay_displays(void) {
    const char* rep_path = "display_replay_check.tmp.mvc2r";
    size_t sz = (size_t)RD_WIDTH * RD_HEIGHT;
    REPLAY_STATUS st;
    uint32_t* box_buf = NULL;
    uint32_t* hud_buf = NULL;
    uint32_t f;
    int i, fight_steps = 0, box_px = 0, hud_px = 0, ok = 0;
    int saved_discard = rd_discard;

    if (replay_run_record_cli(rep_path, 1400, 0x12345678u) != 0) {
        host_log("DISPLAY_CHECK FAIL replay_record");
        goto done;
    }
    if (!replay_session_open(rep_path)) {
        host_log("DISPLAY_CHECK FAIL replay_open");
        goto done;
    }
    rd_discard = 1;
    training_displays_reset();
    for (i = 0; i < TD_COUNT; i++) {
        training_displays_set((TD_FLAG)i, 1);
    }
    if (!displays_mode_allowed()) {
        host_log("DISPLAY_CHECK FAIL replay_allowed");
        goto done;
    }
    replay_session_get_status(&st);
    /* 30 frames of the fight at least, and on to the first the meter records: it holds while everyone is idle (fm_step),
       as the scripted players can be for the fight's first frames */
    for (f = 0; f < st.duration_frames && (fight_steps < 30 || td_fm.slots[0].count <= 0); f++) {
        if (!replay_session_step_frame(0, 0) || !pb_ran()) {
            break;
        }
        training_displays_tick();
        if (td_snap_valid) {
            fight_steps++;
        }
    }
    if (fight_steps < 30 || !td_snap_valid || td_snap.box_count <= 0 || td_fm.slots[0].count <= 0) {
        host_log("DISPLAY_CHECK FAIL replay_tick: fight_steps=%d valid=%d boxes=%d fm_count=%d",
                 fight_steps, td_snap_valid, td_snap.box_count, td_fm.slots[0].count);
        goto done;
    }
    box_buf = (uint32_t*)calloc(sz, sizeof *box_buf);
    hud_buf = (uint32_t*)calloc(sz, sizeof *hud_buf);
    if (box_buf == NULL || hud_buf == NULL) {
        goto done;
    }
    training_displays_draw_boxes_argb(box_buf, RD_WIDTH, RD_HEIGHT);
    training_displays_draw_hud(hud_buf, RD_WIDTH, RD_HEIGHT);
    for (i = 0; i < (int)sz; i++) {
        if (box_buf[i] != 0u) box_px = 1;
        if (hud_buf[i] != 0u) hud_px = 1;
        if (box_px && hud_px) break;
    }
    if (!box_px || !hud_px) {
        host_log("DISPLAY_CHECK FAIL replay_render: box_px=%d hud_px=%d", box_px, hud_px);
        goto done;
    }
    ok = 1;

done:
    free(box_buf);
    free(hud_buf);
    clear_display_flags();
    replay_session_close();
    remove(rep_path);
    rd_discard = saved_discard;
    return ok ? 0 : 1;
}

int training_displays_run_check_cli(void) {
    size_t sz = (size_t)RD_WIDTH * RD_HEIGHT;
    uint32_t* buf;
    MVC2_TRAINING_SNAPSHOT snap;
    int i, any = 0;

    if (fm_run_check_cli() != 0) {
        return 1;
    }
    if (id_run_check_cli() != 0) {
        return 1;
    }

    /* Check toggle action mapping and arrow bitmap + ARGB rendering without calling config_set */
    training_displays_set_persist(0);
    clear_display_flags();

    if (!training_displays_action("boxes") || !training_displays_get(TD_BOXES) ||
        !training_displays_key(SDL_SCANCODE_2, 1, 0) || !training_displays_get(TD_METER) ||
        !training_displays_key(SDL_SCANCODE_F12, 0, 0) || training_displays_get(TD_BOXES)) {
        host_log("DISPLAY_CHECK FAIL toggles");
        return 1;
    }

    /* Synthetic render sanity check of Frame Meter + Input Display + Readouts helpers */
    buf = (uint32_t*)calloc(sz, sizeof *buf);
    if (buf == NULL) {
        return 1;
    }
    memset(&snap, 0, sizeof snap);
    snap.vs_st = 4;
    snap.frame_counter = 100;
    snap.sides[0].point_work_no = 0;
    snap.sides[0].assist1_work_no = 2;
    snap.sides[0].assist2_work_no = 4;
    snap.sides[1].point_work_no = 1;
    snap.sides[1].assist1_work_no = 3;
    snap.sides[1].assist2_work_no = 5;
    snap.sides[0].combo_damage = 1250;
    snap.sides[0].last_hit_damage = 320;
    snap.sides[0].damage_scale_pct = 85;
    snap.sides[0].counter_tags_left = 2;
    snap.fighters[0].active_slot = 1;
    snap.fighters[0].vital = 200;
    snap.fighters[0].vital_red = 60;
    snap.fighters[1].active_slot = 1;
    snap.fighters[1].vital = 100;
    fm_init(&td_fm);
    fm_step(&td_fm, &snap);
    id_init(&td_id);
    {
        uint32_t rj[2] = { JVS_DOWN | JVS_RIGHT | JVS_B1, 0u };
        int fd[2] = { 1, 0 };
        id_step(&td_id, 100, rj, fd);
    }
    id_draw_side(&td_id.sides[0], buf, RD_WIDTH, RD_HEIGHT, 6, 56, 0, 12);
    draw_readouts(buf, RD_WIDTH, RD_HEIGHT, &snap);
    draw_frame_meter(buf, RD_WIDTH, RD_HEIGHT, &snap);
    for (i = 0; i < (int)sz; i++) {
        if (buf[i] != 0u) {
            any = 1;
            break;
        }
    }
    free(buf);
    clear_display_flags();
    if (!any) {
        host_log("DISPLAY_CHECK FAIL render: empty ARGB output");
        return 1;
    }

    if (check_replay_displays() != 0) {
        return 1;
    }

    host_log("DISPLAY_CHECK PASS all");
    return 0;
}
