/*
 * training.c  Training mode state, save slots, speed gate, pause and frame step
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "training.h"
#include "training_keys.h"
#include "training_displays.h"
#include "training_movelist.h"
#include "training_dummy.h"
#include "training_jukebox.h"
#include "training_persist.h"
#include "net_session.h"
#include "menu_sdl.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "patch_dll.h"
#include "rd.h"
#include "replay.h"
#include "savestate.h"
#include "sdl_front.h"

extern void sdl_audio_notify_rollback(void);
extern void sdl_audio_step_silent(void);

typedef struct TR_SLOT {
    SAVESTATE* st;
    const HOST_PROGRAM* prog;
    uint32_t* shot;
    int used;
} TR_SLOT;

static TR_SLOT tr_slots[TR_SLOTS];
static int tr_state = MVC2_TRAINING_OFF;
static int tr_speed = 100;
static int tr_accum = 0;
static int tr_paused = 0;
static int tr_step = 0;
static int tr_selected_slot = 0;
static const uint32_t* tr_still = NULL;
static char tr_toast[64];
static uint64_t tr_toast_until_ms;
static int tr_last_place = MVC2_TRAINING_PLACE_CENTER;
static int tr_hold_place = MVC2_TRAINING_PLACE_CENTER;
#define TR_HOLD_NONE 0
#define TR_HOLD_KEY  1
#define TR_HOLD_PAD  2
static int tr_hold_source = TR_HOLD_NONE;
static int tr_hold_ticks = 0;
static int tr_hold_player = 0;

/* Start + direction on a pad: Start is held back from the game until it is
   released; a direction while it is held resets, and a bare press reaches the
   game as one Start tap on release. A button held with Start passes Start
   through, so the taunt (Start+LK) and the reset keys (Start+attacks) still work. */
#define TR_PAD_BUTTONS (JVS_B1 | JVS_B2 | JVS_B3 | JVS_B4 | JVS_B5 | JVS_B6)
#define TR_PAD_DIRS (JVS_UP | JVS_DOWN | JVS_LEFT | JVS_RIGHT)
#define TR_CHORD_IDLE 0
#define TR_CHORD_WAIT 1
#define TR_CHORD_DONE 2
#define TR_CHORD_PASS 3
static int tr_chord[2];
static int tr_start_prev[2];
static int tr_start_tap[2];

static void set_toast(const char* msg) {
    snprintf(tr_toast, sizeof tr_toast, "%s", msg != NULL ? msg : "");
    tr_toast_until_ms = (uint64_t)SDL_GetTicks() + 2000u;
}

void training_toast(const char* msg) {
    set_toast(msg);
}

static int toast_active(void) {
    return tr_toast[0] != 0 && (uint64_t)SDL_GetTicks() < tr_toast_until_ms;
}

void training_clear_slots(void) {
    int i;
    tr_still = NULL;
    tr_selected_slot = 0;
    for (i = 0; i < TR_SLOTS; i++) {
        if (tr_slots[i].st != NULL) {
            savestate_free(tr_slots[i].st);
            tr_slots[i].st = NULL;
        }
        free(tr_slots[i].shot);
        tr_slots[i].shot = NULL;
        tr_slots[i].prog = NULL;
        tr_slots[i].used = 0;
    }
}

const MVC2_TRAINING_API* training_api(void) {
    const HOST_PROGRAM* prog = board_program();
    return prog != NULL ? prog->training : NULL;
}

/* --training: a canonical boot through the active patch into training (its character select). The player's settings (the options,
   the button config and the training menu's, with the saved tr_* ones over them) are read before the boot, which
   forgets them, and given back after it */
int training_boot_direct(void) {
    const MVC2_TRAINING_API* api = training_api();
    uint8_t carry[MVC2R_CARRY_MAX];
    int carry_len = 0;

    if (api != NULL && api->get_settings != NULL) {
        carry_len = api->get_settings(carry, (int)sizeof carry);
    }
    if (!replay_boot_canonical_match(patch_dll_active_id(), 1u, 946684800LL, MVC2R_START_FIGHT)) {
        host_log("training: no canonical boot through the patch; the built-in program's instead");
        return replay_boot_canonical_match(NULL, 1u, 0, MVC2R_START_FIGHT);
    }
    api = training_api();       /* the booted program's */
    if (api != NULL && api->get_settings != NULL && training_persist_wanted()) {
        if (carry_len <= 0) {
            carry_len = api->get_settings(carry, (int)sizeof carry);
        }
        training_persist_carry(carry, carry_len);
    }
    if (carry_len > 0 && api != NULL && api->set_settings != NULL) {
        api->set_settings(carry, carry_len);
    }
    return 1;
}

static int reset_dir_from_bits(uint32_t p1_bits, int* out_place) {
    if ((p1_bits & JVS_LEFT) && !(p1_bits & JVS_RIGHT)) {
        *out_place = MVC2_TRAINING_PLACE_LEFT;
        return 1;
    }
    if ((p1_bits & JVS_RIGHT) && !(p1_bits & JVS_LEFT)) {
        *out_place = MVC2_TRAINING_PLACE_RIGHT;
        return 1;
    }
    if (p1_bits & JVS_DOWN) {
        *out_place = MVC2_TRAINING_PLACE_CENTER;
        return 1;
    }
    return 0;
}

static const char* reset_toast_name(int place, int swap) {
    if (place == MVC2_TRAINING_PLACE_LEFT) {
        return swap ? "RESET LEFT SWAP" : "RESET LEFT";
    }
    if (place == MVC2_TRAINING_PLACE_RIGHT) {
        return swap ? "RESET RIGHT SWAP" : "RESET RIGHT";
    }
    return swap ? "RESET CENTER SWAP" : "RESET CENTER";
}

/* a fighter's data was read again (training_reload.c): the slots hold the whole RAM as it was, so a load would bring
   the old data back, and the fighters still point into it until the fight is reset where the last reset put it */
void training_data_reloaded(void) {
    training_clear_slots();
    training_request_reset(tr_last_place, 0);
}

/* every request_reset call of the port goes through here */
void training_request_reset(int place, int swap) {
    const MVC2_TRAINING_API* api = training_api();
    if (api == NULL || api->request_reset == NULL) {
        return;
    }
    api->request_reset(place, swap);
}

/* request a reset at place; holding the reset source arms the hold-to-swap */
static int begin_reset(int place, int hold_source, int player) {
    const MVC2_TRAINING_API* api = training_api();
    int busy;
    if (api == NULL || api->request_reset == NULL) {
        return 0;
    }
    busy = api->reset_pending != NULL && api->reset_pending();
    training_request_reset(place, 0);
    if (busy || api->reset_pending == NULL || !api->reset_pending()) {
        return 0;
    }
    tr_last_place = place;
    tr_hold_place = place;
    tr_hold_source = hold_source;
    tr_hold_ticks = hold_source != TR_HOLD_NONE ? 15 : 0;
    tr_hold_player = player;
    set_toast(reset_toast_name(place, 0));
    return 1;
}

void training_note_state(int state) {
    if (tr_state == MVC2_TRAINING_OFF && state != MVC2_TRAINING_OFF) {
        training_movelist_session_start();
        tr_last_place = MVC2_TRAINING_PLACE_CENTER;
        tr_hold_source = TR_HOLD_NONE;
        tr_hold_ticks = 0;
    }
    if (state != MVC2_TRAINING_FIGHT && tr_state == MVC2_TRAINING_FIGHT) {
        training_dummy_reset_runtime(1);
    }
    if (state == MVC2_TRAINING_OFF) {
        tr_paused = 0;
        tr_step = 0;
        tr_speed = 100;
        tr_accum = 0;
        tr_still = NULL;
        tr_toast[0] = 0;
        tr_toast_until_ms = 0;
        tr_last_place = MVC2_TRAINING_PLACE_CENTER;
        tr_hold_source = TR_HOLD_NONE;
        tr_hold_ticks = 0;
    }
    tr_state = state;
}

void training_note_held(int reset_held) {
    if (tr_hold_ticks <= 0 || tr_hold_source == TR_HOLD_NONE) {
        return;
    }
    if (tr_state != MVC2_TRAINING_FIGHT) {
        return;
    }
    if (!reset_held) {
        tr_hold_source = TR_HOLD_NONE;
        tr_hold_ticks = 0;
        return;
    }
    if (--tr_hold_ticks == 0) {
        const MVC2_TRAINING_API* api = training_api();
        int place = tr_hold_place;
        tr_hold_source = TR_HOLD_NONE;
        if (api != NULL && api->request_reset != NULL) {
            int busy = api->reset_pending != NULL && api->reset_pending();
            training_request_reset(place, 1);
            if (!busy) {
                set_toast(reset_toast_name(place, 1));
            }
        }
    }
}

int training_run_pending_reset(void) {
    const MVC2_TRAINING_API* api = training_api();
    HOST_INPUT saved_in, zero_in;
    int saved_discard, n;

    if (api == NULL || api->reset_pending == NULL || !api->reset_pending() ||
        netplay_session_active() || replay_session_is_active()) {
        return 0;
    }
    saved_in = *host_input();
    memset(&zero_in, 0, sizeof zero_in);
    host_set_input(&zero_in);
    saved_discard = rd_discard;
    rd_discard = 1;
    for (n = 0; n < 900 && api->reset_pending(); n++) {
        naomi_run_frame();
        sdl_audio_step_silent();
    }
    rd_discard = saved_discard;
    tr_still = NULL;
    naomi_run_frame();
    sdl_audio_step_silent();
    host_set_input(&saved_in);
    sdl_audio_notify_rollback();
    training_dummy_reset_runtime(0);
    return n + 1;
}

void training_tick(void) {
    const MVC2_TRAINING_API* api = training_api();
    int state = MVC2_TRAINING_OFF;
    if (api != NULL && !netplay_session_active() && !replay_session_is_active()) {
        state = api->state();
    }
    training_persist_tick(state);
    if (state != MVC2_TRAINING_OFF) {
        training_fight_sync(tr_state == MVC2_TRAINING_OFF);
        if (tr_state == MVC2_TRAINING_OFF) {
            training_jukebox_sync();
        }
    }
    training_note_state(state);
}

void training_filter_input(HOST_INPUT* in) {
    int p;

    if (in == NULL) {
        return;
    }
    if (tr_hold_source == TR_HOLD_KEY) {
        training_note_held(key_held(SDL_SCANCODE_DELETE));
    } else if (tr_hold_source == TR_HOLD_PAD) {
        training_note_held((in->player[tr_hold_player] & JVS_START) != 0);
    }
    for (p = 0; p < 2; p++) {
        uint32_t bits = in->player[p];
        int start = (bits & JVS_START) != 0;
        int fresh = start && !tr_start_prev[p];
        tr_start_prev[p] = start;
        if (tr_chord[p] == TR_CHORD_IDLE) {
            if (fresh && tr_state == MVC2_TRAINING_FIGHT) {
                tr_chord[p] = (bits & TR_PAD_BUTTONS) ? TR_CHORD_PASS : TR_CHORD_WAIT;
            }
        } else if (!start) {
            if (tr_chord[p] == TR_CHORD_WAIT && tr_state == MVC2_TRAINING_FIGHT) {
                tr_start_tap[p] = 1;
            }
            tr_chord[p] = TR_CHORD_IDLE;
        } else if (tr_chord[p] == TR_CHORD_WAIT && (bits & TR_PAD_BUTTONS)) {
            tr_chord[p] = TR_CHORD_PASS;
        }
        if (tr_chord[p] == TR_CHORD_WAIT && tr_state == MVC2_TRAINING_FIGHT) {
            int place;
            if (reset_dir_from_bits(bits, &place) && begin_reset(place, TR_HOLD_PAD, p)) {
                tr_chord[p] = TR_CHORD_DONE;
            }
        }
        if (tr_chord[p] == TR_CHORD_WAIT || tr_chord[p] == TR_CHORD_DONE) {
            in->player[p] &= ~(uint32_t)(JVS_START | TR_PAD_DIRS);
        }
        if (tr_start_tap[p]) {
            in->player[p] |= JVS_START;
        }
    }
}

int training_state(void) {
    return tr_state;
}

static int gate_open(void);

/* a Start tap is held until a game frame has run with it */
int training_gate_frame(void) {
    int run = gate_open();
    if (run) {
        tr_start_tap[0] = 0;
        tr_start_tap[1] = 0;
    }
    return run;
}

static int gate_open(void) {
    if (tr_state == MVC2_TRAINING_OFF) {
        tr_still = NULL;
        return 1;
    }
    if (tr_paused) {
        if (tr_step) {
            tr_step = 0;
            tr_still = NULL;
            return 1;
        }
        return 0;
    }
    tr_accum += tr_speed;
    if (tr_accum >= 100) {
        tr_accum -= 100;
        tr_still = NULL;
        return 1;
    }
    return 0;
}

int training_slow(void) {
    return tr_state != MVC2_TRAINING_OFF && (tr_paused || tr_speed < 100);
}

void training_set_speed(int pct) {
    if (pct < 10) {
        pct = 10;
    } else if (pct > 100) {
        pct = 100;
    }
    tr_speed = (pct / 10) * 10;
    tr_accum = 0;
}

int training_speed(void) {
    return tr_speed;
}

void training_toggle_pause(void) {
    tr_paused = !tr_paused;
    if (!tr_paused) {
        tr_step = 0;
    }
}

int training_paused(void) {
    return tr_paused;
}

void training_step(void) {
    if (tr_paused) {
        tr_step = 1;
    }
}

int training_selected_slot(void) {
    return tr_selected_slot;
}

void training_select_slot(int delta) {
    int next = (tr_selected_slot + delta) % TR_SLOTS;
    if (next < 0) {
        next += TR_SLOTS;
    }
    tr_selected_slot = next;
}

static const uint32_t* (*slot_capture)(void);
static void (*slot_show)(const uint32_t*);

void training_set_slot_picture_hooks(const uint32_t* (*capture)(void), void (*show)(const uint32_t*)) {
    slot_capture = capture;
    slot_show = show;
}

int training_slot_save(int slot) {
    const HOST_PROGRAM* prog = board_program();
    TR_SLOT* s;
    if (slot < 0 || slot >= TR_SLOTS || prog == NULL) {
        return 0;
    }
    s = &tr_slots[slot];
    if (s->st == NULL) {
        s->st = savestate_alloc();
        if (s->st == NULL) {
            return 0;
        }
    }
    if (!savestate_save(s->st)) {
        return 0;
    }
    s->prog = prog;
    s->used = 1;
    training_slot_attach_shot(slot, slot_capture != NULL ? slot_capture() : NULL);
    return 1;
}

int training_slot_load(int slot) {
    const TR_SLOT* s;
    if (slot < 0 || slot >= TR_SLOTS) {
        return TR_LOAD_FAILED;
    }
    s = &tr_slots[slot];
    if (!s->used || s->st == NULL) {
        return TR_LOAD_EMPTY;
    }
    if (s->prog != board_program()) {
        return TR_LOAD_OTHER_BUILD;
    }
    if (!savestate_load(s->st)) {
        return TR_LOAD_FAILED;
    }
    sdl_audio_notify_rollback();
    tr_still = tr_paused ? s->shot : NULL;
    if (s->shot != NULL && slot_show != NULL) {
        slot_show(s->shot);
    }
    training_dummy_reset_runtime(0);
    return TR_LOAD_OK;
}

int training_slot_used(int slot) {
    if (slot < 0 || slot >= TR_SLOTS) {
        return 0;
    }
    return tr_slots[slot].used;
}

void training_slot_attach_shot(int slot, const uint32_t* argb) {
    size_t bytes = (size_t)RD_WIDTH * (size_t)RD_HEIGHT * sizeof(uint32_t);
    TR_SLOT* s;
    if (slot < 0 || slot >= TR_SLOTS) {
        return;
    }
    s = &tr_slots[slot];
    if (argb == NULL) {
        if (tr_still == s->shot) {
            tr_still = NULL;
        }
        free(s->shot);
        s->shot = NULL;
        return;
    }
    if (s->shot == NULL) {
        s->shot = (uint32_t*)malloc(bytes);
        if (s->shot == NULL) {
            return;
        }
    }
    memcpy(s->shot, argb, bytes);
}

const uint32_t* training_still(void) {
    return tr_still;
}

void training_invalidate_still(void) {
    tr_still = NULL;
}

void training_test_forge_slot_program(int slot, const void* prog) {
    if (slot >= 0 && slot < TR_SLOTS) {
        tr_slots[slot].prog = (const HOST_PROGRAM*)prog;
    }
}

int training_key(int scancode, uint32_t p1_bits) {
    char msg[64];

    if (tr_state == MVC2_TRAINING_OFF) {
        return TR_KEY_NONE;
    }
    switch (scancode) {
    case TRK_SAVE:
        if (tr_state != MVC2_TRAINING_FIGHT) {
            return TR_KEY_NONE;
        }
        if (training_slot_save(tr_selected_slot)) {
            snprintf(msg, sizeof msg, "SAVED %d", tr_selected_slot + 1);
            set_toast(msg);
            return TR_KEY_SAVED;
        }
        set_toast("SAVE FAILED");
        return TR_KEY_DONE;
    case TRK_LOAD: {
        int rc;
        if (tr_state != MVC2_TRAINING_FIGHT) {
            return TR_KEY_NONE;
        }
        rc = training_slot_load(tr_selected_slot);
        if (rc == TR_LOAD_OK) {
            snprintf(msg, sizeof msg, "LOADED %d", tr_selected_slot + 1);
        } else if (rc == TR_LOAD_EMPTY) {
            snprintf(msg, sizeof msg, "SLOT %d EMPTY", tr_selected_slot + 1);
        } else if (rc == TR_LOAD_OTHER_BUILD) {
            snprintf(msg, sizeof msg, "SLOT %d OTHER BUILD", tr_selected_slot + 1);
        } else {
            snprintf(msg, sizeof msg, "LOAD %d FAILED", tr_selected_slot + 1);
        }
        set_toast(msg);
        return TR_KEY_DONE;
    }
    case TRK_SLOT_PREV:
        training_select_slot(-1);
        snprintf(msg, sizeof msg, "SLOT %d", tr_selected_slot + 1);
        set_toast(msg);
        return TR_KEY_DONE;
    case TRK_SLOT_NEXT:
        training_select_slot(1);
        snprintf(msg, sizeof msg, "SLOT %d", tr_selected_slot + 1);
        set_toast(msg);
        return TR_KEY_DONE;
    case TRK_RESET: {
        int place;
        if (tr_state != MVC2_TRAINING_FIGHT) {
            return TR_KEY_NONE;
        }
        if (!reset_dir_from_bits(p1_bits, &place)) {
            place = tr_last_place;
        }
        begin_reset(place, TR_HOLD_KEY, 0);
        return TR_KEY_DONE;
    }
    case TRK_PAUSE:
        training_toggle_pause();
        return TR_KEY_DONE;
    case TRK_STEP:
        training_step();
        return TR_KEY_DONE;
    case TRK_SLOWER:
        training_set_speed(training_speed() - 10);
        return TR_KEY_DONE;
    case TRK_FASTER:
        training_set_speed(training_speed() + 10);
        return TR_KEY_DONE;
    case TRK_SPEED_NORMAL:
        training_set_speed(100);
        return TR_KEY_DONE;
    default:
        return TR_KEY_NONE;
    }
}

void training_inject_keys(unsigned display_tick) {
    static const struct {
        const char* name;
        int scancode;
        uint32_t bits;
    } map[] = {
        { "save", TRK_SAVE, 0u },
        { "load", TRK_LOAD, 0u },
        { "slotprev", TRK_SLOT_PREV, 0u },
        { "slotnext", TRK_SLOT_NEXT, 0u },
        { "reset", TRK_RESET, 0u },
        { "resetleft", TRK_RESET, JVS_LEFT },
        { "resetright", TRK_RESET, JVS_RIGHT },
        { "resetcenter", TRK_RESET, JVS_DOWN },
        { "pause", TRK_PAUSE, 0u },
        { "step", TRK_STEP, 0u },
        { "slower", TRK_SLOWER, 0u },
        { "faster", TRK_FASTER, 0u },
        { "speed100", TRK_SPEED_NORMAL, 0u },
    };
    const char* p;
    static struct {
        unsigned at;
        char name[32];
    }* list;
    static int list_n = -1;     /* -1: MVC2_TRAINING_KEYS not read yet; it is read once, as a list of tick:name entries */
    int k;

    if (!host_is_headless()) {
        return;
    }
    if (list_n < 0) {
        int cap = 0;
        list_n = 0;
        for (p = host_env_str("MVC2_TRAINING_KEYS"); p != NULL && *p != 0;) {
            unsigned at = 0;
            char name[32];
            if (sscanf(p, "%u:%31[^,]", &at, name) == 2) {
                if (list_n == cap) {
                    void* grown;
                    cap = cap != 0 ? cap * 2 : 32;
                    grown = realloc(list, (size_t)cap * sizeof *list);
                    if (grown == NULL) {
                        break;
                    }
                    list = grown;
                }
                list[list_n].at = at;
                memcpy(list[list_n].name, name, sizeof name);
                list_n++;
            }
            p = strchr(p, ',');
            p = p != NULL ? p + 1 : NULL;
        }
    }
    for (k = 0; k < list_n; k++) {
        if (display_tick == list[k].at) {
            const char* name = list[k].name;
            size_t i;
            if (!training_displays_action(name) && !training_dummy_action(name) && !training_movelist_action(name) &&
                !menu_headless_action(name)) {
                for (i = 0; i < sizeof map / sizeof map[0]; i++) {
                    if (strcmp(name, map[i].name) == 0) {
                        training_key(map[i].scancode, map[i].bits);
                        break;
                    }
                }
            }
        }
    }
}

int training_has_hud(void) {
    if (tr_state == MVC2_TRAINING_OFF) {
        return 0;
    }
    return tr_paused || tr_speed != 100 || toast_active();
}

static void draw_centered_text(uint32_t* argb, int w, int h, int y, const char* s, uint32_t color, int scale) {
    int tw = menu_text_width(s, scale);
    int x = (w - tw) / 2;
    if (x < 2) {
        x = 2;
    }
    menu_text(argb, w, h, x + 1, y + 1, s, 0xFF000000u, scale);
    menu_text(argb, w, h, x, y, s, color, scale);
}

void training_draw_hud(uint32_t* argb, int w, int h) {
    char status[64];

    if (argb == NULL || w <= 0 || h <= 0 || tr_state == MVC2_TRAINING_OFF) {
        return;
    }
    status[0] = 0;
    if (tr_paused && tr_speed != 100) {
        snprintf(status, sizeof status, "PAUSED  SPEED %d%%", tr_speed);
    } else if (tr_paused) {
        snprintf(status, sizeof status, "PAUSED");
    } else if (tr_speed != 100) {
        snprintf(status, sizeof status, "SPEED %d%%", tr_speed);
    }
    if (status[0] != 0) {
        draw_centered_text(argb, w, h, 8, status, 0xFFFFD040u, 2);
    }
    if (toast_active()) {
        draw_centered_text(argb, w, h, 28, tr_toast, 0xFFFFFFFFu, 2);
    }
}
