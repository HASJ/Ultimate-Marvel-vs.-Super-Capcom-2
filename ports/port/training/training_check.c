/*
 * training_check.c  Headless CLI self-test for training mode (--training-check)
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "training.h"
#include "training_pick.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "menu_sdl.h"
#include "rd.h"
#include "savestate.h"
#include "sdl_front.h"

extern void sdl_audio_step_silent(void);

static void step_sim_frame(uint32_t p1, uint32_t p2) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = p1;
    in.player[1] = p2;
    host_set_input(&in);
    naomi_run_frame();
    sdl_audio_step_silent();
}

static int boot_training(const HOST_PROGRAM* prog) {
    int boot = 0, k;

    if (prog == NULL || prog->match == NULL) {
        host_log("TRAINING_CHECK FAIL bridge: no match API");
        return 0;
    }
    rd_discard = 1;
    while (!prog->match->is_ready() && boot < 600) {
        step_sim_frame(0, 0);
        boot++;
    }
    for (k = 0; k < 10; k++) {
        step_sim_frame(0, 0);
        boot++;
    }
    if (!prog->match->is_ready()) {
        host_log("TRAINING_CHECK FAIL bridge: Dreamcast game did not become ready within %d frames", boot);
        return 0;
    }
    dc_vmu_set_netplay_lock(1);
    host_set_netplay_canonical(1);
    host_clock_set_override(1, 946684800LL);
    prog->match->start_training();
    savestate_reset_pools();
    return 1;
}

static int reach_fight(const MVC2_TRAINING_API* api, int max_frames) {
    int f;
    for (f = 0; f < max_frames; f++) {
        if (api->state() == MVC2_TRAINING_FIGHT) {
            return 1;
        }
        step_sim_frame((f % 30) < 2 ? JVS_B1 : 0u, 0u);
    }
    return api->state() == MVC2_TRAINING_FIGHT;
}

static int check_bridge(const HOST_PROGRAM* prog) {
    const MVC2_TRAINING_API* api;
    MVC2_TRAINING_POINTS pt;

    if (prog == NULL || prog->training == NULL) {
        host_log("TRAINING_CHECK FAIL bridge: no training API");
        return 1;
    }
    api = prog->training;
    if (api->state() == MVC2_TRAINING_OFF) {
        host_log("TRAINING_CHECK FAIL bridge: state is OFF right after start_training");
        return 1;
    }
    if (!reach_fight(api, 3000)) {
        MVC2_MATCH_INFO info;
        memset(&info, 0, sizeof info);
        prog->match->get_info(&info);
        host_log("TRAINING_CHECK FAIL bridge: did not reach FIGHT within 3000 frames (state=%d r0=%u r1=%u vs=%u sel=%u fight=%u)",
                 api->state(), info.routine_0, info.routine_1, info.vs_st, info.in_select, info.in_fight);
        return 1;
    }
    api->get_points(&pt);
    if (!(pt.x[0] < pt.x[1])) {
        host_log("TRAINING_CHECK FAIL bridge: expected side 0 on left, got %.2f >= %.2f", pt.x[0], pt.x[1]);
        return 1;
    }
    if (!(pt.stage_left < pt.x[0] && pt.x[1] < pt.stage_right)) {
        host_log("TRAINING_CHECK FAIL bridge: points outside stage bounds (%.2f, %.2f, %.2f, %.2f)",
                 pt.stage_left, pt.x[0], pt.x[1], pt.stage_right);
        return 1;
    }
    host_log("TRAINING_CHECK PASS bridge");
    return 0;
}

static void expected_positions(const MVC2_TRAINING_POINTS* pt, int place, int swap, float* out_x0, float* out_x1) {
    const float gap = 120.0f;
    float px, dx;
    if (place == MVC2_TRAINING_PLACE_LEFT) {
        dx = pt->stage_left + 35.0f;
        px = dx + gap;
    } else if (place == MVC2_TRAINING_PLACE_RIGHT) {
        dx = pt->stage_right - 35.0f;
        px = dx - gap;
    } else {
        px = -213.3333f;
        dx = 213.3333f;
    }
    *out_x0 = swap ? dx : px;
    *out_x1 = swap ? px : dx;
}

static int assert_positions(const MVC2_TRAINING_API* api, const char* name, int place, int swap, const char* phase) {
    const float tol = 1.0f;
    MVC2_TRAINING_POINTS pt;
    float exp_x0, exp_x1;

    if (api->state() != MVC2_TRAINING_FIGHT) {
        host_log("TRAINING_CHECK FAIL %s: not in FIGHT (%s) state=%d", name, phase, api->state());
        return 1;
    }
    api->get_points(&pt);
    expected_positions(&pt, place, swap, &exp_x0, &exp_x1);
    if (!(fabsf(pt.x[0] - exp_x0) < tol && fabsf(pt.x[1] - exp_x1) < tol)) {
        host_log("TRAINING_CHECK FAIL %s: %s pos (%.4f, %.4f) expected (%.4f, %.4f) bounds=(%.2f, %.2f)",
                 name, phase, pt.x[0], pt.x[1], exp_x0, exp_x1, pt.stage_left, pt.stage_right);
        return 1;
    }
    return 0;
}

static int assert_facing(const MVC2_TRAINING_API* api, const char* name, const char* phase) {
    MVC2_TRAINING_POINTS pt;
    int s;

    if (api->state() != MVC2_TRAINING_FIGHT) {
        host_log("TRAINING_CHECK FAIL %s: not in FIGHT (%s) state=%d", name, phase, api->state());
        return 1;
    }
    api->get_points(&pt);
    for (s = 0; s < 2; s++) {
        int on_left = pt.x[s] < pt.x[1 - s];
        int faces_right = pt.dir[s] == 1;
        if (on_left != faces_right) {
            host_log("TRAINING_CHECK FAIL %s: %s side %d wrong facing (x=%.2f other=%.2f dir=%d)",
                     name, phase, s, pt.x[s], pt.x[1 - s], (int)pt.dir[s]);
            return 1;
        }
    }
    return 0;
}

static int run_instant_reset(const MVC2_TRAINING_API* api, const char* name, double* out_ms) {
    Uint64 t0 = SDL_GetPerformanceCounter();
    training_run_pending_reset();
    if (out_ms != NULL) {
        *out_ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
    }
    if (api->reset_pending() != 0) {
        host_log("TRAINING_CHECK FAIL %s: reset_pending()==%d after training_run_pending_reset()",
                 name, api->reset_pending());
        return 0;
    }
    if (api->state() != MVC2_TRAINING_FIGHT) {
        host_log("TRAINING_CHECK FAIL %s: state=%d after training_run_pending_reset()", name, api->state());
        return 0;
    }
    return 1;
}

static int check_reset_case(const MVC2_TRAINING_API* api, const char* name, int place, int swap, int log_ms) {
    double ms = 0.0;
    int i;

    api->request_reset(place, swap);
    if (!run_instant_reset(api, name, &ms)) {
        return 1;
    }
    if (assert_positions(api, name, place, swap, "initial") != 0) {
        return 1;
    }
    for (i = 0; i < 60; i++) {
        step_sim_frame(0u, 0u);
    }
    if (assert_positions(api, name, place, swap, "after 60f") != 0) {
        return 1;
    }
    if (log_ms) {
        host_log("TRAINING_CHECK PASS %s ms=%.2f", name, ms);
    } else {
        host_log("TRAINING_CHECK PASS %s", name);
    }
    return 0;
}

static int check_reset_twice(const MVC2_TRAINING_API* api) {
    int pending_between;

    api->request_reset(MVC2_TRAINING_PLACE_LEFT, 0);
    pending_between = api->reset_pending();
    api->request_reset(MVC2_TRAINING_PLACE_RIGHT, 0);
    if (pending_between != 1) {
        host_log("TRAINING_CHECK FAIL reset_twice: expected reset_pending()==1 between calls, got %d",
                 pending_between);
        return 1;
    }
    if (!run_instant_reset(api, "reset_twice", NULL)) {
        return 1;
    }
    if (assert_positions(api, "reset_twice", MVC2_TRAINING_PLACE_LEFT, 0, "initial") != 0) {
        return 1;
    }
    host_log("TRAINING_CHECK PASS reset_twice");
    return 0;
}

static void filter_p1(uint32_t p1, HOST_INPUT* out) {
    memset(out, 0, sizeof *out);
    out->player[0] = p1;
    training_filter_input(out);
}

/* at the start of the fight both point characters stand free; one that attacks is not idle */
static int check_side_idle(const MVC2_TRAINING_API* api) {
    int i, busy = 0;

    if (!api->side_idle(0) || !api->side_idle(1)) {
        host_log("TRAINING_CHECK FAIL side_idle: not idle at the start (%d, %d)", api->side_idle(0), api->side_idle(1));
        return 1;
    }
    if (api->side_idle(2) || api->side_idle(-1)) {
        host_log("TRAINING_CHECK FAIL side_idle: a side outside 0 and 1 was idle");
        return 1;
    }
    for (i = 0; i < 12 && !busy; i++) {
        step_sim_frame(i == 0 ? JVS_B1 : 0u, 0u);
        busy = !api->side_idle(0);
    }
    if (!busy) {
        host_log("TRAINING_CHECK FAIL side_idle: still idle after a punch");
        return 1;
    }
    for (i = 0; i < 90 && !(api->side_idle(0) && api->side_idle(1)); i++) {
        step_sim_frame(0u, 0u);
    }
    if (!api->side_idle(0) || !api->side_idle(1)) {
        host_log("TRAINING_CHECK FAIL side_idle: never idle again after the punch");
        return 1;
    }
    host_log("TRAINING_CHECK PASS side_idle");
    return 0;
}

/* a reset leaves the background music playing, without starting the song again */
static int check_reset_music(const MVC2_TRAINING_API* api) {
    unsigned starts;
    int i;

    for (i = 0; i < 900 && api->music_stat() != 3; i++) {   /* the stream takes a while to get going */
        step_sim_frame(0u, 0u);
    }
    starts = api->music_starts();
    if (api->music_stat() != 3) {
        host_log("TRAINING_CHECK FAIL reset_music: no music was playing before the reset (starts=%u stat=%d)", starts, api->music_stat());
        return 1;
    }
    api->request_reset(MVC2_TRAINING_PLACE_CENTER, 0);
    if (!run_instant_reset(api, "reset_music", NULL)) {
        return 1;
    }
    for (i = 0; i < 120; i++) {
        step_sim_frame(0u, 0u);
    }
    if (api->music_stat() != 3) {
        host_log("TRAINING_CHECK FAIL reset_music: the music stopped across the reset");
        return 1;
    }
    if (api->music_starts() != starts) {
        host_log("TRAINING_CHECK FAIL reset_music: the song was started again (%u -> %u)", starts,
                 api->music_starts());
        return 1;
    }
    host_log("TRAINING_CHECK PASS reset_music");
    return 0;
}

static int check_reset_hold(const MVC2_TRAINING_API* api) {
    int i;

    training_note_state(MVC2_TRAINING_FIGHT);
    if (training_key(SDL_SCANCODE_DELETE, JVS_DOWN) != TR_KEY_DONE) {
        host_log("TRAINING_CHECK FAIL reset_hold: Delete+Down did not return TR_KEY_DONE");
        return 1;
    }
    if (!run_instant_reset(api, "reset_hold_1", NULL)) {
        return 1;
    }
    for (i = 0; i < 14; i++) {
        training_note_held(1);
        if (api->reset_pending() != 0) {
            host_log("TRAINING_CHECK FAIL reset_hold: triggered early at tick %d", i + 1);
            return 1;
        }
    }
    training_note_held(1);
    if (api->reset_pending() != 1) {
        host_log("TRAINING_CHECK FAIL reset_hold: expected reset_pending()==1 on 15th tick, got %d",
                 api->reset_pending());
        return 1;
    }
    if (!run_instant_reset(api, "reset_hold_2", NULL)) {
        return 1;
    }
    if (assert_positions(api, "reset_hold", MVC2_TRAINING_PLACE_CENTER, 1, "swapped") != 0) {
        return 1;
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS reset_hold");
    return 0;
}

static int check_reset_tap(const MVC2_TRAINING_API* api) {
    HOST_INPUT in;
    int i;

    training_note_state(MVC2_TRAINING_FIGHT);
    if (training_key(SDL_SCANCODE_DELETE, JVS_DOWN) != TR_KEY_DONE) {
        host_log("TRAINING_CHECK FAIL reset_tap: Delete+Down did not return TR_KEY_DONE");
        return 1;
    }
    if (!run_instant_reset(api, "reset_tap", NULL)) {
        return 1;
    }
    for (i = 0; i < 3; i++) {
        training_note_held(1);
    }
    for (i = 0; i < 20; i++) {
        filter_p1(JVS_DOWN, &in);
    }
    if (api->reset_pending() != 0) {
        host_log("TRAINING_CHECK FAIL reset_tap: unexpected reset_pending()==%d after release", api->reset_pending());
        return 1;
    }
    if (assert_positions(api, "reset_tap", MVC2_TRAINING_PLACE_CENTER, 0, "kept") != 0) {
        return 1;
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS reset_tap");
    return 0;
}

static int check_reset_repeat(const MVC2_TRAINING_API* api) {
    int i;

    training_note_state(MVC2_TRAINING_FIGHT);
    if (training_key(SDL_SCANCODE_DELETE, JVS_RIGHT) != TR_KEY_DONE) {
        host_log("TRAINING_CHECK FAIL reset_repeat: Delete+Right did not return TR_KEY_DONE");
        return 1;
    }
    if (!run_instant_reset(api, "reset_repeat_1", NULL)) {
        return 1;
    }
    for (i = 0; i < 30; i++) {
        step_sim_frame(JVS_LEFT, 0u);
    }
    if (training_key(SDL_SCANCODE_DELETE, 0u) != TR_KEY_DONE || api->reset_pending() != 1) {
        host_log("TRAINING_CHECK FAIL reset_repeat: Delete alone did not trigger reset_pending()==1");
        return 1;
    }
    if (!run_instant_reset(api, "reset_repeat_2", NULL)) {
        return 1;
    }
    if (assert_positions(api, "reset_repeat", MVC2_TRAINING_PLACE_RIGHT, 0, "repeated") != 0) {
        return 1;
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS reset_repeat");
    return 0;
}

static int pad_fail(const char* why) {
    host_log("TRAINING_CHECK FAIL pad_chord: %s", why);
    return 1;
}

static int check_pad_chord(const MVC2_TRAINING_API* api) {
    HOST_INPUT in;
    int i;

    training_note_state(MVC2_TRAINING_FIGHT);
    /* Start alone is held back, then reaches the game as one tap on release */
    for (i = 0; i < 3; i++) {
        filter_p1(JVS_START, &in);
        if (in.player[0] & JVS_START) {
            return pad_fail("Start reached the game while held alone");
        }
    }
    filter_p1(0u, &in);
    if (!(in.player[0] & JVS_START) || api->reset_pending()) {
        return pad_fail("releasing Start alone gave no tap, or reset");
    }
    if (!training_gate_frame()) {
        return pad_fail("gate closed at 100% speed");
    }
    filter_p1(0u, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("the tap outlived the game frame that ran it");
    }
    /* a tap waits for a game frame while the gate is closed */
    training_toggle_pause();
    filter_p1(JVS_START, &in);
    filter_p1(0u, &in);
    if (training_gate_frame()) {
        return pad_fail("gate open while paused");
    }
    filter_p1(0u, &in);
    if (!(in.player[0] & JVS_START)) {
        return pad_fail("the tap was lost while the gate was closed");
    }
    training_toggle_pause();
    if (!training_gate_frame()) {
        return pad_fail("gate closed after unpausing");
    }
    filter_p1(0u, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("the tap outlived the unpaused frame");
    }
    /* Start + Left resets with the dummy at the left wall; Start and Left stay masked, no tap */
    filter_p1(JVS_START, &in);
    filter_p1(JVS_START | JVS_LEFT, &in);
    if (api->reset_pending() != 1) {
        return pad_fail("Start+Left did not request a reset");
    }
    if (in.player[0] & (JVS_START | JVS_LEFT)) {
        return pad_fail("Start+Left reached the game");
    }
    if (!run_instant_reset(api, "pad_chord_left", NULL)) {
        return 1;
    }
    if (assert_positions(api, "pad_chord", MVC2_TRAINING_PLACE_LEFT, 0, "start+left") != 0) {
        return 1;
    }
    filter_p1(JVS_LEFT, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("a Start tap followed a chord");
    }
    for (i = 0; i < 20; i++) {
        filter_p1(JVS_LEFT, &in);
        if (api->reset_pending()) {
            return pad_fail("holding direction without Start still swapped");
        }
    }
    filter_p1(0u, &in);
    if (api->reset_pending()) {
        return pad_fail("releasing early still swapped");
    }
    /* Left first, then Start, works too; holding Start 15 ticks swaps at the center */
    filter_p1(JVS_DOWN, &in);
    filter_p1(JVS_DOWN | JVS_START, &in);
    if (api->reset_pending() != 1) {
        return pad_fail("Down then Start did not request a reset");
    }
    if (!run_instant_reset(api, "pad_chord_center", NULL)) {
        return 1;
    }
    for (i = 0; i < 14; i++) {
        filter_p1(JVS_START, &in);
        if (api->reset_pending()) {
            return pad_fail("the swap fired before 15 ticks");
        }
    }
    filter_p1(JVS_START, &in);
    if (api->reset_pending() != 1) {
        return pad_fail("holding Start 15 ticks did not swap");
    }
    if (!run_instant_reset(api, "pad_chord_swap", NULL)) {
        return 1;
    }
    if (assert_positions(api, "pad_chord", MVC2_TRAINING_PLACE_CENTER, 1, "start held") != 0) {
        return 1;
    }
    filter_p1(0u, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("a Start tap followed the held chord");
    }
    /* Start already held when the fight resumes (closing the pause menu) is not a chord */
    training_note_state(MVC2_TRAINING_MODE);
    filter_p1(JVS_START, &in);
    training_note_state(MVC2_TRAINING_FIGHT);
    filter_p1(JVS_START | JVS_LEFT, &in);
    if (!(in.player[0] & JVS_START) || api->reset_pending()) {
        return pad_fail("a Start held over from the menu was taken as a chord");
    }
    filter_p1(0u, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("a Start held over from the menu tapped on release");
    }
    /* a button with Start passes Start through, for the taunt and the reset keys */
    filter_p1(JVS_START, &in);
    filter_p1(JVS_START | JVS_B4, &in);
    if ((in.player[0] & (JVS_START | JVS_B4)) != (JVS_START | JVS_B4)) {
        return pad_fail("Start+LK did not pass through");
    }
    filter_p1(JVS_START | JVS_B4 | JVS_LEFT, &in);
    if (api->reset_pending()) {
        return pad_fail("a direction after Start+LK reset");
    }
    filter_p1(0u, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("Start+LK tapped Start on release");
    }
    /* Taunt extra: Start and LK arrive on the same frame from IDLE */
    filter_p1(JVS_START | JVS_B4, &in);
    if ((in.player[0] & (JVS_START | JVS_B4)) != (JVS_START | JVS_B4) || api->reset_pending() != 0) {
        return pad_fail("same-frame Start+LK (taunt) did not pass through or reset");
    }
    filter_p1(0u, &in);
    if (in.player[0] & JVS_START) {
        return pad_fail("same-frame Start+LK tapped Start on release");
    }
    if (!training_gate_frame()) {
        return pad_fail("gate closed at the end");
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS pad_chord");
    return 0;
}

static int check_gate_speed(void) {
    int i, ones;

    training_note_state(MVC2_TRAINING_FIGHT);
    training_set_speed(30);
    ones = 0;
    for (i = 0; i < 10; i++) {
        ones += training_gate_frame();
    }
    if (ones != 3) {
        host_log("TRAINING_CHECK FAIL gate_speed: speed 30 gave %d/10 frames, expected 3", ones);
        return 1;
    }
    training_set_speed(100);
    ones = 0;
    for (i = 0; i < 10; i++) {
        ones += training_gate_frame();
    }
    if (ones != 10) {
        host_log("TRAINING_CHECK FAIL gate_speed: speed 100 gave %d/10 frames, expected 10", ones);
        return 1;
    }
    training_set_speed(5);
    if (training_speed() != 10) {
        host_log("TRAINING_CHECK FAIL gate_speed: speed(5) gave %d, expected 10", training_speed());
        return 1;
    }
    training_set_speed(55);
    if (training_speed() != 50) {
        host_log("TRAINING_CHECK FAIL gate_speed: speed(55) gave %d, expected 50", training_speed());
        return 1;
    }
    training_set_speed(120);
    if (training_speed() != 100) {
        host_log("TRAINING_CHECK FAIL gate_speed: speed(120) gave %d, expected 100", training_speed());
        return 1;
    }
    host_log("TRAINING_CHECK PASS gate_speed");
    return 0;
}

static int check_gate_pause(void) {
    int i;

    if (!training_paused()) {
        training_toggle_pause();
    }
    if (training_paused() != 1 || training_slow() != 1) {
        host_log("TRAINING_CHECK FAIL gate_pause: paused=%d slow=%d", training_paused(), training_slow());
        return 1;
    }
    for (i = 0; i < 5; i++) {
        if (training_gate_frame() != 0) {
            host_log("TRAINING_CHECK FAIL gate_pause: gate returned 1 while paused (iter %d)", i);
            return 1;
        }
    }
    training_step();
    if (training_gate_frame() != 1 || training_gate_frame() != 0) {
        host_log("TRAINING_CHECK FAIL gate_pause: step did not gate exactly one frame");
        return 1;
    }
    if (training_slow() != 1) {
        host_log("TRAINING_CHECK FAIL gate_pause: slow=%d while paused", training_slow());
        return 1;
    }
    host_log("TRAINING_CHECK PASS gate_pause");
    return 0;
}

static int check_leave_resets_gate(void) {
    int i;

    if (!training_paused()) {
        training_toggle_pause();
    }
    training_set_speed(30);
    training_note_state(MVC2_TRAINING_OFF);
    if (training_paused() != 0 || training_speed() != 100 || training_slow() != 0) {
        host_log("TRAINING_CHECK FAIL leave_resets_gate: paused=%d speed=%d slow=%d",
                 training_paused(), training_speed(), training_slow());
        return 1;
    }
    for (i = 0; i < 5; i++) {
        if (training_gate_frame() != 1) {
            host_log("TRAINING_CHECK FAIL leave_resets_gate: gate returned 0 in OFF");
            return 1;
        }
    }
    host_log("TRAINING_CHECK PASS leave_resets_gate");
    return 0;
}

static int check_slot_roundtrip(void) {
    uint64_t h0, h1;
    int i, rc;

    training_note_state(MVC2_TRAINING_FIGHT);
    if (training_slot_save(0) != 1) {
        host_log("TRAINING_CHECK FAIL slot_roundtrip: save failed");
        return 1;
    }
    h0 = savestate_hash();
    for (i = 0; i < 60; i++) {
        step_sim_frame(JVS_RIGHT, 0u);
    }
    h1 = savestate_hash();
    if (h1 == h0) {
        host_log("TRAINING_CHECK FAIL slot_roundtrip: hash did not change after 60 frames");
        return 1;
    }
    rc = training_slot_load(0);
    if (rc != TR_LOAD_OK) {
        host_log("TRAINING_CHECK FAIL slot_roundtrip: load returned %d", rc);
        return 1;
    }
    if (savestate_hash() != h0) {
        host_log("TRAINING_CHECK FAIL slot_roundtrip: hash mismatch after load");
        return 1;
    }
    host_log("TRAINING_CHECK PASS slot_roundtrip");
    return 0;
}

static int check_slot_empty(void) {
    int rc = training_slot_load(3);
    if (rc != TR_LOAD_EMPTY) {
        host_log("TRAINING_CHECK FAIL slot_empty: expected TR_LOAD_EMPTY, got %d", rc);
        return 1;
    }
    host_log("TRAINING_CHECK PASS slot_empty");
    return 0;
}

static int check_slot_other_build(void) {
    uint64_t h_now;
    int i, rc;

    if (training_slot_save(1) != 1) {
        host_log("TRAINING_CHECK FAIL slot_other_build: save failed");
        return 1;
    }
    for (i = 0; i < 5; i++) {
        step_sim_frame(0u, 0u);
    }
    h_now = savestate_hash();
    training_test_forge_slot_program(1, NULL);
    rc = training_slot_load(1);
    if (rc != TR_LOAD_OTHER_BUILD) {
        host_log("TRAINING_CHECK FAIL slot_other_build: expected TR_LOAD_OTHER_BUILD, got %d", rc);
        return 1;
    }
    if (savestate_hash() != h_now) {
        host_log("TRAINING_CHECK FAIL slot_other_build: savestate_hash changed after rejected load");
        return 1;
    }
    host_log("TRAINING_CHECK PASS slot_other_build");
    return 0;
}

/* slots are kept from one stay in training to the next */
static int check_slots_kept(void) {
    if (training_slot_save(2) != 1 || training_slot_used(2) != 1) {
        host_log("TRAINING_CHECK FAIL slots_kept: save(2) failed");
        return 1;
    }
    training_note_state(MVC2_TRAINING_OFF);
    training_note_state(MVC2_TRAINING_MODE);
    if (training_slot_used(2) != 1) {
        host_log("TRAINING_CHECK FAIL slots_kept: slot 2 empty after re-entering training");
        return 1;
    }
    training_clear_slots();
    host_log("TRAINING_CHECK PASS slots_kept");
    return 0;
}

static int check_slots_all(void) {
    uint64_t hashes[TR_SLOTS];
    size_t before = savestate_pool_bytes();
    int slot, i, rc;

    training_note_state(MVC2_TRAINING_FIGHT);
    for (slot = 0; slot < TR_SLOTS; slot++) {
        for (i = 0; i < 20; i++) {
            step_sim_frame((slot & 1) ? JVS_LEFT : JVS_RIGHT, 0u);
        }
        if (training_slot_save(slot) != 1) {
            host_log("TRAINING_CHECK FAIL slots_all: save(%d) failed", slot);
            return 1;
        }
        hashes[slot] = savestate_hash();
    }
    for (slot = TR_SLOTS - 1; slot >= 0; slot--) {
        rc = training_slot_load(slot);
        if (rc != TR_LOAD_OK || savestate_hash() != hashes[slot]) {
            host_log("TRAINING_CHECK FAIL slots_all: slot %d load rc=%d or hash mismatch", slot, rc);
            return 1;
        }
    }
    host_log("TRAINING_CHECK slots_all: %d slots, save-state pool %u KB before, %u KB after", TR_SLOTS,
             (unsigned)(before >> 10), (unsigned)(savestate_pool_bytes() >> 10));
    training_note_state(MVC2_TRAINING_OFF);
    training_note_state(MVC2_TRAINING_MODE);
    host_log("TRAINING_CHECK PASS slots_all");
    return 0;
}

static int check_reset_keeps_slots(const MVC2_TRAINING_API* api) {
    int f, finished = 0;

    training_tick();
    if (training_state() != MVC2_TRAINING_FIGHT) {
        host_log("TRAINING_CHECK FAIL reset_keeps_slots: expected FIGHT, got %d", training_state());
        return 1;
    }
    if (training_slot_save(0) != 1) {
        host_log("TRAINING_CHECK FAIL reset_keeps_slots: save(0) failed");
        return 1;
    }
    training_set_speed(50);
    api->request_reset(MVC2_TRAINING_PLACE_LEFT, 0);
    for (f = 0; f < 1200; f++) {
        step_sim_frame(0u, 0u);
        training_tick();
        if (training_state() == MVC2_TRAINING_OFF) {
            host_log("TRAINING_CHECK FAIL reset_keeps_slots: training_state became OFF on frame %d", f);
            return 1;
        }
        if (api->reset_pending() == 0 && api->state() == MVC2_TRAINING_FIGHT) {
            finished = 1;
            break;
        }
    }
    if (!finished) {
        host_log("TRAINING_CHECK FAIL reset_keeps_slots: reset did not finish within 1200 frames");
        return 1;
    }
    if (training_slot_used(0) != 1 || training_speed() != 50) {
        host_log("TRAINING_CHECK FAIL reset_keeps_slots: used=%d speed=%d",
                 training_slot_used(0), training_speed());
        return 1;
    }
    training_set_speed(100);
    host_log("TRAINING_CHECK PASS reset_keeps_slots");
    return 0;
}

static int check_still_after_load(void) {
    size_t count = (size_t)RD_WIDTH * (size_t)RD_HEIGHT;
    uint32_t* buf = (uint32_t*)malloc(count * sizeof(uint32_t));
    const uint32_t* still;
    size_t i;
    int rc;

    if (buf == NULL) {
        host_log("TRAINING_CHECK FAIL still_after_load: out of memory");
        return 1;
    }
    for (i = 0; i < count; i++) {
        buf[i] = 0xFF112233u;
    }
    training_slot_attach_shot(0, buf);
    free(buf);
    if (!training_paused()) {
        training_toggle_pause();
    }
    rc = training_slot_load(0);
    if (rc != TR_LOAD_OK) {
        host_log("TRAINING_CHECK FAIL still_after_load: load returned %d", rc);
        return 1;
    }
    still = training_still();
    if (still == NULL || still[0] != 0xFF112233u || still[count - 1] != 0xFF112233u) {
        host_log("TRAINING_CHECK FAIL still_after_load: still=%p first=0x%08x",
                 (const void*)still, still != NULL ? still[0] : 0u);
        return 1;
    }
    training_step();
    if (training_gate_frame() != 1) {
        host_log("TRAINING_CHECK FAIL still_after_load: gate after step returned 0");
        return 1;
    }
    if (training_still() != NULL) {
        host_log("TRAINING_CHECK FAIL still_after_load: still not cleared after frame ran");
        return 1;
    }
    if (training_paused()) {
        training_toggle_pause();
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS still_after_load");
    return 0;
}

static int check_keys_inert(void) {
    static const int all_keys[] = {
        SDL_SCANCODE_INSERT, SDL_SCANCODE_HOME, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN,
        SDL_SCANCODE_DELETE, SDL_SCANCODE_P, SDL_SCANCODE_PERIOD,
        SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_0
    };
    size_t i;

    training_note_state(MVC2_TRAINING_OFF);
    for (i = 0; i < sizeof all_keys / sizeof all_keys[0]; i++) {
        if (training_key(all_keys[i], 0u) != TR_KEY_NONE) {
            host_log("TRAINING_CHECK FAIL keys_inert: key idx %zu active in OFF", i);
            return 1;
        }
    }
    training_note_state(MVC2_TRAINING_MODE);
    if (training_key(SDL_SCANCODE_INSERT, 0u) != TR_KEY_NONE ||
        training_key(SDL_SCANCODE_HOME, 0u) != TR_KEY_NONE ||
        training_key(SDL_SCANCODE_DELETE, 0u) != TR_KEY_NONE) {
        host_log("TRAINING_CHECK FAIL keys_inert: save/load/reset active in MODE");
        return 1;
    }
    if (training_key(SDL_SCANCODE_P, 0u) != TR_KEY_DONE) {
        host_log("TRAINING_CHECK FAIL keys_inert: P did not return TR_KEY_DONE in MODE");
        return 1;
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS keys_inert");
    return 0;
}

static int check_keys_map(const MVC2_TRAINING_API* api) {
    int i;

    training_note_state(MVC2_TRAINING_FIGHT);
    for (i = 0; i < 3; i++) {
        if (training_key(SDL_SCANCODE_EQUALS, 0u) != TR_KEY_DONE) {
            host_log("TRAINING_CHECK FAIL keys_map: '=' failed");
            return 1;
        }
    }
    if (training_speed() != 100) {
        host_log("TRAINING_CHECK FAIL keys_map: speed after '=' x3 was %d, expected 100", training_speed());
        return 1;
    }
    for (i = 0; i < 3; i++) {
        if (training_key(SDL_SCANCODE_MINUS, 0u) != TR_KEY_DONE) {
            host_log("TRAINING_CHECK FAIL keys_map: '-' failed");
            return 1;
        }
    }
    if (training_speed() != 70) {
        host_log("TRAINING_CHECK FAIL keys_map: speed after '-' x3 was %d, expected 70", training_speed());
        return 1;
    }
    if (training_key(SDL_SCANCODE_0, 0u) != TR_KEY_DONE || training_speed() != 100) {
        host_log("TRAINING_CHECK FAIL keys_map: '0' gave speed %d, expected 100", training_speed());
        return 1;
    }
    for (i = 0; i < 5; i++) {
        if (training_key(SDL_SCANCODE_PAGEDOWN, 0u) != TR_KEY_DONE) {
            host_log("TRAINING_CHECK FAIL keys_map: PageDown failed");
            return 1;
        }
    }
    if (training_selected_slot() != 5) {
        host_log("TRAINING_CHECK FAIL keys_map: slot after PageDown x5 was %d, expected 5", training_selected_slot());
        return 1;
    }
    for (i = 0; i < 2; i++) {
        if (training_key(SDL_SCANCODE_PAGEUP, 0u) != TR_KEY_DONE) {
            host_log("TRAINING_CHECK FAIL keys_map: PageUp failed");
            return 1;
        }
    }
    if (training_selected_slot() != 3) {
        host_log("TRAINING_CHECK FAIL keys_map: slot after PageUp x2 was %d, expected 3", training_selected_slot());
        return 1;
    }
    if (training_key(SDL_SCANCODE_INSERT, 0u) != TR_KEY_SAVED || !training_slot_used(3)) {
        host_log("TRAINING_CHECK FAIL keys_map: Insert did not save slot 3");
        return 1;
    }
    for (i = 0; i < 4; i++) {
        training_key(SDL_SCANCODE_PAGEUP, 0u);
    }
    if (training_selected_slot() != TR_SLOTS - 1) {
        host_log("TRAINING_CHECK FAIL keys_map: slot after PageUp past 0 was %d, expected %d",
                 training_selected_slot(), TR_SLOTS - 1);
        return 1;
    }
    if (training_key(SDL_SCANCODE_DELETE, JVS_LEFT | JVS_DOWN) != TR_KEY_DONE || api->reset_pending() != 1) {
        host_log("TRAINING_CHECK FAIL keys_map: Delete did not trigger reset_pending()==1");
        return 1;
    }
    if (!run_instant_reset(api, "keys_map", NULL)) {
        return 1;
    }
    if (assert_positions(api, "keys_map", MVC2_TRAINING_PLACE_LEFT, 0, "diag left") != 0) {
        return 1;
    }
    training_note_state(MVC2_TRAINING_OFF);
    host_log("TRAINING_CHECK PASS keys_map");
    return 0;
}

static int check_hud(void) {
    size_t count = (size_t)RD_WIDTH * (size_t)RD_HEIGHT;
    uint32_t* buf = (uint32_t*)calloc(count, sizeof(uint32_t));
    size_t i;
    int any = 0;

    if (buf == NULL) {
        host_log("TRAINING_CHECK FAIL hud: out of memory");
        return 1;
    }
    training_note_state(MVC2_TRAINING_FIGHT);
    if (training_has_hud() != 0) {
        free(buf);
        host_log("TRAINING_CHECK FAIL hud: training_has_hud()!=0 when nothing shown");
        return 1;
    }
    training_key(SDL_SCANCODE_P, 0u);
    if (training_has_hud() != 1) {
        free(buf);
        host_log("TRAINING_CHECK FAIL hud: training_has_hud()!=1 after P");
        return 1;
    }
    training_draw_hud(buf, RD_WIDTH, RD_HEIGHT);
    for (i = 0; i < count; i++) {
        if (buf[i] != 0u) {
            any = 1;
            break;
        }
    }
    free(buf);
    training_note_state(MVC2_TRAINING_OFF);
    if (!any) {
        host_log("TRAINING_CHECK FAIL hud: training_draw_hud wrote no non-zero pixels");
        return 1;
    }
    host_log("TRAINING_CHECK PASS hud");
    return 0;
}

static int run_reset_and_check_10f(const MVC2_TRAINING_API* api, const char* name, int place, int swap) {
    int i;

    if (!run_instant_reset(api, name, NULL)) {
        return 1;
    }
    if (assert_facing(api, name, "right after the reset") != 0) {
        return 1;
    }
    for (i = 0; i < 10; i++) {
        step_sim_frame(0u, 0u);
    }
    if (assert_positions(api, name, place, swap, "after 10f") != 0) {
        return 1;
    }
    if (assert_facing(api, name, "after 10f") != 0) {
        return 1;
    }
    return 0;
}

static int check_reset_mid_attack(const MVC2_TRAINING_API* api) {
    int i;

    for (i = 0; i < 3; i++) {
        step_sim_frame(JVS_B3, 0u);
    }
    for (i = 0; i < 4; i++) {
        step_sim_frame(0u, 0u);
    }
    api->request_reset(MVC2_TRAINING_PLACE_LEFT, 0);
    if (run_reset_and_check_10f(api, "reset_mid_attack", MVC2_TRAINING_PLACE_LEFT, 0) != 0) {
        return 1;
    }
    host_log("TRAINING_CHECK PASS reset_mid_attack");
    return 0;
}

static int check_reset_dummy_hitstun(const MVC2_TRAINING_API* api) {
    MVC2_TRAINING_POINTS pt;
    float dummy_x0;
    int f, hit = 0, walked = 0;

    api->request_reset(MVC2_TRAINING_PLACE_CENTER, 0);
    if (!run_instant_reset(api, "reset_dummy_hitstun_prep", NULL)) {
        return 1;
    }
    for (f = 0; f < 240; f++) {
        api->get_points(&pt);
        if (fabsf(pt.x[1] - pt.x[0]) < 150.0f) {
            walked = 1;
            break;
        }
        step_sim_frame(JVS_RIGHT, 0u);
    }
    if (!walked) {
        api->get_points(&pt);
        host_log("TRAINING_CHECK FAIL reset_dummy_hitstun: did not close gap under 150 in 240f (x0=%.2f x1=%.2f)",
                 pt.x[0], pt.x[1]);
        return 1;
    }
    api->get_points(&pt);
    dummy_x0 = pt.x[1];
    for (f = 0; f < 120; f++) {
        step_sim_frame((f % 6) == 0 ? JVS_B1 : 0u, 0u);
        api->get_points(&pt);
        if (fabsf(pt.x[1] - dummy_x0) > 0.01f) {
            api->request_reset(MVC2_TRAINING_PLACE_LEFT, 0);
            hit = 1;
            break;
        }
    }
    if (!hit) {
        api->get_points(&pt);
        host_log("TRAINING_CHECK FAIL reset_dummy_hitstun: dummy x=%.2f unchanged from %.2f after LP loop (p1=%.2f)",
                 pt.x[1], dummy_x0, pt.x[0]);
        return 1;
    }
    if (run_reset_and_check_10f(api, "reset_dummy_hitstun", MVC2_TRAINING_PLACE_LEFT, 0) != 0) {
        return 1;
    }
    host_log("TRAINING_CHECK PASS reset_dummy_hitstun");
    return 0;
}

static int check_reset_projectile(const MVC2_TRAINING_API* api) {
    int i;

    for (i = 0; i < 2; i++) {
        step_sim_frame(JVS_B3 | JVS_B6, 0u);
    }
    for (i = 0; i < 20; i++) {
        step_sim_frame(0u, 0u);
    }
    api->request_reset(MVC2_TRAINING_PLACE_LEFT, 0);
    if (run_reset_and_check_10f(api, "reset_projectile", MVC2_TRAINING_PLACE_LEFT, 0) != 0) {
        return 1;
    }
    for (i = 0; i < 120; i++) {
        step_sim_frame(0u, 0u);
    }
    if (api->state() != MVC2_TRAINING_FIGHT) {
        host_log("TRAINING_CHECK FAIL reset_projectile: state=%d after 120f", api->state());
        return 1;
    }
    host_log("TRAINING_CHECK PASS reset_projectile");
    return 0;
}

extern void nlScreenPoint(float x, float y, float z, float* sx, float* sy, float* sz);

static int check_snapshot_proj(const MVC2_TRAINING_API* api) {
    static const int places[3] = {
        MVC2_TRAINING_PLACE_CENTER,
        MVC2_TRAINING_PLACE_LEFT,
        MVC2_TRAINING_PLACE_RIGHT,
    };
    int k;

    for (k = 0; k < 3; k++) {
        MVC2_TRAINING_SNAPSHOT snap;
        MVC2_TRAINING_POINTS pt;
        float sx[2], sy[2], sz[2];
        float px_cx[2] = { 0.0f, 0.0f };
        int found_push[2] = { 0, 0 };
        int i;

        api->request_reset(places[k], 0);
        if (!run_instant_reset(api, "snapshot_proj", NULL)) {
            return 1;
        }
        step_sim_frame(0u, 0u);
        if (!api->get_snapshot(&snap)) {
            host_log("TRAINING_CHECK FAIL snapshot_proj: get_snapshot returned 0 (place=%d)", places[k]);
            return 1;
        }
        api->get_points(&pt);
        for (i = 0; i < 2; i++) {
            int wn = snap.sides[i].point_work_no;
            if (wn >= 6 || !snap.fighters[wn].active_slot) {
                host_log("TRAINING_CHECK FAIL snapshot_proj: invalid point_work_no=%d", wn);
                return 1;
            }
            if (fabsf(snap.fighters[wn].x - pt.x[i]) > 0.01f || snap.fighters[wn].dir != pt.dir[i]) {
                host_log("TRAINING_CHECK FAIL snapshot_proj: fighter %d mismatch x=%.2f vs %.2f",
                         i, snap.fighters[wn].x, pt.x[i]);
                return 1;
            }
            nlScreenPoint(snap.fighters[wn].x, snap.fighters[wn].y, 0.0f, &sx[i], &sy[i], &sz[i]);
        }
        for (i = 0; i < snap.box_count && i < MVC2_TR_MAX_BOXES; i++) {
            const MVC2_TR_BOX* b = &snap.boxes[i];
            if (b->kind == MVC2_TR_BOX_PUSH && b->side < 2 && !found_push[b->side]) {
                found_push[b->side] = 1;
                px_cx[b->side] = 0.5f * (b->x0 + b->x1);
                if (!(b->x0 < b->x1 && b->y0 < b->y1)) {
                    host_log("TRAINING_CHECK FAIL snapshot_proj: inverted push box");
                    return 1;
                }
            }
        }
        if (!found_push[0] || !found_push[1]) {
            host_log("TRAINING_CHECK FAIL snapshot_proj: missing push box (%d, %d)", found_push[0], found_push[1]);
            return 1;
        }
        if (fabsf(px_cx[0] - sx[0]) > 20.0f || fabsf(px_cx[1] - sx[1]) > 20.0f) {
            host_log("TRAINING_CHECK FAIL snapshot_proj: push cx vs nlScreenPoint diff (%.2f vs %.2f, %.2f vs %.2f)",
                     px_cx[0], sx[0], px_cx[1], sx[1]);
            return 1;
        }
        host_log("TRAINING_CHECK INFO snapshot_proj place=%d p0=(%.2f vs nl=%.2f) p1=(%.2f vs nl=%.2f)",
                 places[k], px_cx[0], sx[0], px_cx[1], sx[1]);
    }
    host_log("TRAINING_CHECK PASS snapshot_proj");
    return 0;
}

static int check_snapshot(const MVC2_TRAINING_API* api) {
    MVC2_TRAINING_SNAPSHOT snap;
    int f, p0, saw_attack = 0, saw_box = 0, saw_hurt = 0, saw_hit = 0, saw_proj = 0;
    int ph_seen = 0, ph_last = 0, ph_order = 1, ph_risky = 0;
    MVC2_TR_PUNISH_INFO pun;

    api->request_reset(MVC2_TRAINING_PLACE_CENTER, 0);
    if (!run_instant_reset(api, "snapshot_prep", NULL)) {
        return 1;
    }
    if (!api->get_snapshot(&snap)) {
        host_log("TRAINING_CHECK FAIL snapshot: get_snapshot returned 0");
        return 1;
    }
    p0 = snap.sides[0].point_work_no;
    if (!snap.fighters[p0].actionable) {
        host_log("TRAINING_CHECK FAIL snapshot: point not initially actionable (act_st=%d)",
                 snap.fighters[p0].act_st);
        return 1;
    }
    for (f = 0; f < snap.box_count && f < MVC2_TR_MAX_BOXES; f++) {
        if (snap.boxes[f].kind == MVC2_TR_BOX_HURT && snap.boxes[f].side == 0) {
            saw_hurt = 1;
            break;
        }
    }
    if (!saw_hurt) {
        host_log("TRAINING_CHECK FAIL snapshot: missing initial P1 hurtbox");
        return 1;
    }

    for (f = 0; f < 180; f++) {
        MVC2_TRAINING_POINTS pt;
        api->get_points(&pt);
        if (fabsf(pt.x[1] - pt.x[0]) < 120.0f) {
            break;
        }
        step_sim_frame(JVS_RIGHT, 0u);
    }
    for (f = 0; f < 25; f++) {
        int b;
        step_sim_frame(f < 2 ? JVS_B1 : 0u, 0u);
        api->get_snapshot(&snap);
        if (snap.fighters[p0].is_attacking) {
            saw_attack = 1;
        }
        if (snap.fighters[p0].has_atck_box) {
            saw_box = 1;
        }
        for (b = 0; b < snap.box_count && b < MVC2_TR_MAX_BOXES; b++) {
            if ((snap.boxes[b].kind == MVC2_TR_BOX_ATCK || snap.boxes[b].kind == MVC2_TR_BOX_THROW) &&
                snap.boxes[b].side == 0 && snap.boxes[b].active) {
                saw_box |= 2;
            }
        }
        if (snap.sides[0].combo_count > 0 && snap.sides[0].combo_damage > 0 && snap.sides[0].last_hit_damage > 0) {
            saw_hit = 1;
        }
        if (api->get_punish_info != NULL && api->get_punish_info(&pun, (int)sizeof pun)) {
            /* ABI 15: the jab's phases come in order (startup, active, recovery), the jab is not risky, and a hit on a dummy
               that stands still is neither a punish nor a counter hit */
            int ph = pun.fighters[p0].phase;
            if (ph != 0 && ph < ph_last) {
                ph_order = 0;
            }
            if (ph != 0) {
                ph_last = ph;
                ph_seen |= 1 << ph;
                ph_risky |= pun.fighters[p0].risky;
            }
        }
    }
    if (!saw_attack || (saw_box & 3) != 3 || !saw_hit) {
        host_log("TRAINING_CHECK FAIL snapshot: attack=%d box=0x%x hit=%d", saw_attack, saw_box, saw_hit);
        return 1;
    }
    if (api->get_punish_info != NULL) {
        if (!api->get_punish_info(&pun, (int)sizeof pun) || pun.size != sizeof pun || pun.frame_counter != snap.frame_counter) {
            host_log("TRAINING_CHECK FAIL snapshot: get_punish_info size=%u (want %u) frame=%u (want %u)", pun.size,
                     (unsigned)sizeof pun, pun.frame_counter, snap.frame_counter);
            return 1;
        }
        if (ph_seen != ((1 << MVC2_TR_PHASE_STARTUP) | (1 << MVC2_TR_PHASE_ACTIVE) | (1 << MVC2_TR_PHASE_RECOVERY)) || !ph_order ||
            ph_risky || pun.sides[0].punish_count != 0 || pun.sides[0].counter_hit_count != 0) {
            host_log("TRAINING_CHECK FAIL snapshot: punish info phases=0x%x in_order=%d jab_risky=%d punishes=%u counters=%u", ph_seen,
                     ph_order, ph_risky, pun.sides[0].punish_count, pun.sides[0].counter_hit_count);
            return 1;
        }
    }

    for (f = 0; f < 90 && !(api->side_idle(0) && api->side_idle(1)); f++) {
        step_sim_frame(0u, 0u);
    }
    api->request_reset(MVC2_TRAINING_PLACE_LEFT, 0);
    if (!run_instant_reset(api, "snapshot_proj_move", NULL)) {
        return 1;
    }
    for (f = 0; f < 8; f++) {
        step_sim_frame(0u, 0u);
    }
    {
        /* Ruby Heart Sublimation (236+K), then Fantome (214+K), then Team Hyper (A1+A2) */
        uint32_t seq[10] = {
            JVS_DOWN, JVS_DOWN,
            JVS_DOWN | JVS_RIGHT, JVS_DOWN | JVS_RIGHT,
            JVS_RIGHT, JVS_RIGHT,
            JVS_RIGHT | JVS_B4, JVS_B4, 0u, 0u
        };
        int saw_sp = 0, max_box_kind = -1;
        for (f = 0; f < 160; f++) {
            int b;
            uint32_t in = (f < 10) ? seq[f] : ((f == 60 || f == 61) ? (JVS_B3 | JVS_B6) : 0u);
            step_sim_frame(in, 0u);
            api->get_snapshot(&snap);
            if (snap.fighters[p0].act_st == 21 || snap.fighters[p0].act_st == 29) {
                saw_sp = (int)snap.fighters[p0].act_st;
            }
            for (b = 0; b < snap.box_count && b < MVC2_TR_MAX_BOXES; b++) {
                if ((int)snap.boxes[b].kind > max_box_kind) {
                    max_box_kind = (int)snap.boxes[b].kind;
                }
                if (snap.boxes[b].kind == MVC2_TR_BOX_PROJ_ATCK && snap.boxes[b].side == 0) {
                    saw_proj = 1;
                    break;
                }
            }
        }
        if (!saw_proj) {
            api->get_snapshot(&snap);
            host_log("TRAINING_CHECK FAIL snapshot: missing PROJ_ATCK (char=%u act=%u saw_sp=%d max_kind=%d boxes=%d)",
                     (unsigned)snap.fighters[snap.sides[0].point_work_no].char_no,
                     (unsigned)snap.fighters[snap.sides[0].point_work_no].act_st,
                     saw_sp, max_box_kind, snap.box_count);
            return 1;
        }
    }
    host_log("TRAINING_CHECK PASS snapshot");
    return 0;
}

static int check_reset_facing_right(const MVC2_TRAINING_API* api) {
    MVC2_TRAINING_POINTS pt;

    api->request_reset(MVC2_TRAINING_PLACE_RIGHT, 0);
    if (run_reset_and_check_10f(api, "reset_facing_right", MVC2_TRAINING_PLACE_RIGHT, 0) != 0) {
        return 1;
    }
    api->get_points(&pt);
    if (!(pt.x[0] < pt.x[1])) {
        host_log("TRAINING_CHECK FAIL reset_facing_right: expected player left of dummy, got (%.2f, %.2f)",
                 pt.x[0], pt.x[1]);
        return 1;
    }
    host_log("TRAINING_CHECK PASS reset_facing_right");
    return 0;
}

/* The training menu on its own stage and on the light kick's random one (stage_lk_decide, src/sel_decide.c), whose file
   has none of the menu's pictures (training_menu_obj_ck, src/pl_sw.c): the pause, the port's page, QUIT TRAINING? and
   its NO, and back to the fight. It sees a model that is not there (put, nl_obj.c, follows its pointer) and a menu that
   does not answer; it does not see what the picture shows, so a wrong backdrop or a missing text passes. The frames with
   the pause or the menu up run with rd_discard 0, so that the models' groups are read too. Those frames go through all of
   host_present (main_sdl.c), so menu_game_poll (menu_sdl.c) gives the game the port's tabs and
   takes the page's answer, as in play, and the lists are begun again: by host_present where the picture is drawn, else
   (the window minimized) by the next frame's host_picture_invalidate. */
typedef struct {
    const HOST_PROGRAM* prog;
    const MVC2_TRAINING_API* api;
    const char* name;
    int no_tabs; /* the game is told of no tabs after each frame, over what menu_game_poll said */
    int page;    /* the page was up in the last two frames (menu_game_shown) */
    int tab;     /* the page's tab, or the cursor of QUIT TRAINING? (0 YES, 1 NO): both are training_work.cursor2 */
} MENU_STAGE;

static void menu_stage_frame(MENU_STAGE* m, uint32_t p1) {
    int row, keys;

    step_sim_frame(p1, 0u);
    m->page = menu_game_shown();
    m->api->menu_page(&m->tab, &row, &keys);    /* for the tab: menu_game_poll has taken the rest */
    if (m->no_tabs) {
        m->api->menu_page_set(NULL, 0, 0);
    }
}

static void menu_stage_frames(MENU_STAGE* m, int n) {
    while (n-- > 0) {
        menu_stage_frame(m, 0u);
    }
}

static int menu_stage_no(const MENU_STAGE* m) {
    MVC2_MATCH_INFO info;

    memset(&info, 0, sizeof info);
    m->prog->match->get_info(&info);
    return info.stage_no;
}

static int menu_stage_fail(const MENU_STAGE* m, const char* why, int frame) {
    host_log("TRAINING_CHECK FAIL %s: %s (frame=%d stage=%d state=%d page=%d tab=%d no_tabs=%d)", m->name, why, frame,
             menu_stage_no(m), m->api->state(), m->page, m->tab, m->no_tabs);
    return 0;
}

/* on to the fight as reach_fight does; with lk, the light kick is held from the select's end (its picks, and the wait for
   the computer's team, read the button) until the start demo begins (the held buttons turn the team order at its end) */
static int menu_stage_reach_fight(MENU_STAGE* m, int lk) {
    int f, held = 0;

    for (f = 0; f < 3000 && m->api->state() != MVC2_TRAINING_FIGHT; f++) {
        MVC2_MATCH_INFO info;
        uint32_t p1 = (f % 30) < 2 ? JVS_B1 : 0u;

        memset(&info, 0, sizeof info);
        m->prog->match->get_info(&info);
        if (lk && ((info.in_select && (info.routine_0 == 4 || info.routine_0 == 6)) ||
                   (info.r_no_0 == 2 && info.r_no_2 == 2 &&
                    (info.routine_0 < 2 || (info.routine_0 == 2 && info.routine_1 == 0))))) {
            p1 = JVS_B4;
            held++;
        }
        menu_stage_frame(m, p1);
    }
    if (m->api->state() != MVC2_TRAINING_FIGHT) {
        return menu_stage_fail(m, "did not reach FIGHT", f);
    }
    if (lk && held == 0) {
        return menu_stage_fail(m, "LK was never held", f);
    }
    menu_stage_frames(m, 30);
    return 1;
}

/* START, the cursor down to TRAINING MENU, and the light kick on it; drawn from here (menu_stage_fight_runs ends it) */
static int menu_stage_pick_menu(MENU_STAGE* m) {
    menu_stage_frames(m, 2);
    rd_discard = 0;
    menu_stage_frame(m, JVS_START);
    if (m->api->state() != MVC2_TRAINING_MODE) {
        return menu_stage_fail(m, "START did not pause the fight", 0);
    }
    menu_stage_frames(m, 20);   /* the window opens in 11 (pause_move) */
    menu_stage_frame(m, JVS_DOWN);
    menu_stage_frames(m, 2);
    menu_stage_frame(m, JVS_B4);
    return 1;
}

static int menu_stage_wait_page(MENU_STAGE* m, const char* why) {
    int f;

    for (f = 0; f < 60 && !m->page; f++) {
        menu_stage_frame(m, 0u);
    }
    return m->page && m->api->state() == MVC2_TRAINING_MODE ? 1 : menu_stage_fail(m, why, f);
}

/* the fight is live and not only said to be: player 1 walks (the snapshot's frame counter runs in the pause too) */
static int menu_stage_fight_runs(MENU_STAGE* m, const char* why) {
    MVC2_TRAINING_POINTS a, b;
    int f;

    for (f = 0; f < 60 && m->api->state() != MVC2_TRAINING_FIGHT; f++) {
        menu_stage_frame(m, 0u);
    }
    if (m->api->state() != MVC2_TRAINING_FIGHT) {
        return menu_stage_fail(m, why, f);
    }
    rd_discard = 1;
    for (f = 0; f < 120 && !m->api->side_idle(0); f++) {
        menu_stage_frame(m, 0u);
    }
    m->api->get_points(&a);
    for (f = 0; f < 20; f++) {
        menu_stage_frame(m, JVS_RIGHT);
    }
    m->api->get_points(&b);
    if (m->api->state() != MVC2_TRAINING_FIGHT || !(b.x[0] - a.x[0] > 5.0f)) {
        host_log("TRAINING_CHECK FAIL %s: %s, but player 1 did not walk (x %.2f -> %.2f, state=%d)", m->name, why, a.x[0],
                 b.x[0], m->api->state());
        return 0;
    }
    return 1;
}

static int run_menu_stage(const HOST_PROGRAM* prog, const MVC2_TRAINING_API* api, const char* name, int lk) {
    MENU_STAGE m = { prog, api, name, 0, 0, 0 };
    int f, stage;

    if (api->menu_page == NULL || api->menu_page_set == NULL || api->menu_native == NULL) {
        host_log("TRAINING_CHECK FAIL %s: missing training entry", name);
        return 1;
    }
    prog->match->start_training();
    savestate_reset_pools();
    if (!menu_stage_reach_fight(&m, lk)) {
        return 1;
    }
    stage = menu_stage_no(&m);
    if (lk ? stage > 7 : stage != 11) {
        menu_stage_fail(&m, lk ? "expected a stage from 0 to 7" : "expected stage 11", 0);
        return 1;
    }

    /* the page comes up and stays */
    if (!menu_stage_pick_menu(&m) || !menu_stage_wait_page(&m, "the page did not come up")) {
        return 1;
    }
    for (f = 0; f < 60; f++) {
        menu_stage_frame(&m, 0u);
        if (!m.page) {
            menu_stage_fail(&m, "the page went away", f);
            return 1;
        }
    }

    /* EXIT: the page fades out, then QUIT TRAINING? is up with its cursor on NO */
    if (api->menu_native(MVC2_TR_NM_CMD, MVC2_TR_CMD_EXIT, 0) != 1) {
        menu_stage_fail(&m, "EXIT was refused", 0);
        return 1;
    }
    for (f = 0; f < 60 && (m.page || m.tab != 1); f++) {
        menu_stage_frame(&m, 0u);
    }
    if (m.page || m.tab != 1) {
        menu_stage_fail(&m, "QUIT TRAINING? did not come up", f);
        return 1;
    }
    for (f = 0; f < 40; f++) {
        menu_stage_frame(&m, 0u);
        if (m.page || m.tab != 1 || api->state() != MVC2_TRAINING_MODE) {
            menu_stage_fail(&m, "QUIT TRAINING? did not stay", f);
            return 1;
        }
    }
    menu_stage_frame(&m, JVS_B4);
    if (!menu_stage_wait_page(&m, "NO did not bring the page back")) {
        return 1;
    }
    menu_stage_frames(&m, 30);

    if (api->menu_native(MVC2_TR_NM_CMD, MVC2_TR_CMD_RESUME, 0) != 1) {
        menu_stage_fail(&m, "RESUME was refused", 0);
        return 1;
    }
    if (!menu_stage_fight_runs(&m, "RESUME")) {
        return 1;
    }

    /* without the port's tabs only the native pages are left, all pictures: TRAINING MENU does nothing there. A native
       page would not show in menu_game_shown, but it would take the pad, so that CONTINUE could not end the pause */
    if (lk) {
        m.no_tabs = 1;
        if (!menu_stage_pick_menu(&m)) {
            return 1;
        }
        for (f = 0; f < 60; f++) {
            if (m.page || api->state() != MVC2_TRAINING_MODE) {
                menu_stage_fail(&m, "TRAINING MENU did something without tabs", f);
                return 1;
            }
            menu_stage_frame(&m, 0u);
        }
        menu_stage_frame(&m, JVS_UP);
        menu_stage_frames(&m, 2);
        menu_stage_frame(&m, JVS_B4);
        if (!menu_stage_fight_runs(&m, "CONTINUE without tabs")) {
            return 1;
        }
    }
    host_log("TRAINING_CHECK PASS %s stage=%d", name, stage);
    return 0;
}

static int check_menu_stage(const HOST_PROGRAM* prog, const MVC2_TRAINING_API* api, const char* name, int lk) {
    int failed = run_menu_stage(prog, api, name, lk);

    rd_discard = 1;     /* a failure can leave it drawing */
    return failed;
}

/* Strider whiffs LP Excalibur high above Ryu. Let him land once, then jab him on the way down. */
static int check_excalibur(const HOST_PROGRAM* prog, const MVC2_TRAINING_API* api) {
    static const int strider[] = {0x05, 0x00, 0x27}, ryu[] = {0x00, 0x05, 0x27};
    static const uint32_t motion[] = {JVS_DOWN, JVS_DOWN | JVS_RIGHT, JVS_RIGHT | JVS_B1, JVS_B1};
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_PUNISH_INFO pun;
    int pass, f, fall = 0, land = 0, bad = 0, hit = 0, ok;
    const char* why;

    if (!api->get_punish_info || !api->set_turbo_bypass || !api->set_dummy_bypass) {
        host_log("TRAINING_CHECK FAIL excalibur: missing training entry");
        return 1;
    }
    prog->match->start_training();
    savestate_reset_pools();
    why = training_pick_teams(strider, ryu);
    if (why) {
        host_log("TRAINING_CHECK FAIL excalibur: %s", why);
        return 1;
    }
    api->set_turbo_bypass(1);
    api->set_dummy_bypass(1);
    for (pass = 0; pass < 2; pass++) {
        uint32_t pad = 0;
        api->request_reset(MVC2_TRAINING_PLACE_CENTER, 0);
        if (!run_instant_reset(api, "excalibur", NULL)) return 1;
        step_sim_frame(JVS_UP, 0);
        for (f = 0; f < 14; f++) step_sim_frame(0, 0);
        for (f = 0; f < 4; f++) step_sim_frame(motion[f], 0);
        for (f = 0; f < 160; f++) {
            int a, b;
            step_sim_frame(0, pad);
            pad = 0;
            if (!api->get_snapshot(&snap) || !api->get_punish_info(&pun, sizeof pun)) {
                host_log("TRAINING_CHECK FAIL excalibur: snapshot");
                return 1;
            }
            a = snap.sides[0].point_work_no;
            b = snap.sides[1].point_work_no;
            const MVC2_TR_FIGHTER* p = &snap.fighters[a];
            const MVC2_TR_PUNISH_FIGHTER* rec = &pun.fighters[a];
            if (!pass && (p->anim_no == 0x1535 || p->anim_no == 0x151b)) {
                if (p->anim_no == 0x1535) fall++;
                else land++;
                if (rec->phase != MVC2_TR_PHASE_RECOVERY || rec->recovery_left != 1 ||
                    rec->recovery_total != fall + land ||
                    rec->recovery_elapsed != fall + land) bad++;
            }
            if (pass && p->anim_no == 0x1535) {
                float dx = p->x - snap.fighters[b].x;
                if (fabsf(dx) > 65) pad = dx > 0 ? JVS_RIGHT : JVS_LEFT;
                else if (p->y < 225) pad = JVS_B1;
            }
            if (pass && pun.sides[1].punish_count == 1 && !pun.sides[1].counter_hit_count &&
                pun.sides[1].last_anim_no == 0x1535) hit = 1;
        }
    }
    api->set_dummy_bypass(0);
    api->set_turbo_bypass(0);
    ok = fall && land && !bad && hit;
    host_log("TRAINING_CHECK %s excalibur fall=%d land=%d bad=%d punish=%d", ok ? "PASS" : "FAIL", fall, land, bad, hit);
    return !ok;
}

int training_run_check_cli(void) {
    const HOST_PROGRAM* prog = board_program();
    const MVC2_TRAINING_API* api;

    if (prog == NULL || prog->training == NULL) {
        host_log("TRAINING_CHECK FAIL bridge: no training API");
        return 1;
    }
    if (!boot_training(prog)) {
        return 1;
    }
    if (check_bridge(prog) != 0) {
        return 1;
    }
    api = prog->training;
    if (check_side_idle(api) != 0) {
        return 1;
    }
    if (check_reset_music(api) != 0) {
        return 1;
    }
    if (check_reset_case(api, "reset_left", MVC2_TRAINING_PLACE_LEFT, 0, 1) != 0) {
        return 1;
    }
    if (check_reset_case(api, "reset_left_swap", MVC2_TRAINING_PLACE_LEFT, 1, 0) != 0) {
        return 1;
    }
    if (check_reset_case(api, "reset_right", MVC2_TRAINING_PLACE_RIGHT, 0, 0) != 0) {
        return 1;
    }
    if (check_reset_case(api, "reset_center_swap", MVC2_TRAINING_PLACE_CENTER, 1, 0) != 0) {
        return 1;
    }
    if (check_reset_twice(api) != 0) {
        return 1;
    }
    if (check_reset_hold(api) != 0) {
        return 1;
    }
    if (check_reset_tap(api) != 0) {
        return 1;
    }
    if (check_reset_repeat(api) != 0) {
        return 1;
    }
    if (check_pad_chord(api) != 0) {
        return 1;
    }
    if (check_gate_speed() != 0) {
        return 1;
    }
    if (check_gate_pause() != 0) {
        return 1;
    }
    if (check_leave_resets_gate() != 0) {
        return 1;
    }
    if (check_slot_roundtrip() != 0) {
        return 1;
    }
    if (check_slot_empty() != 0) {
        return 1;
    }
    if (check_slot_other_build() != 0) {
        return 1;
    }
    if (check_slots_kept() != 0) {
        return 1;
    }
    if (check_slots_all() != 0) {
        return 1;
    }
    if (check_reset_keeps_slots(api) != 0) {
        return 1;
    }
    if (check_still_after_load() != 0) {
        return 1;
    }
    if (check_keys_inert() != 0) {
        return 1;
    }
    if (check_keys_map(api) != 0) {
        return 1;
    }
    if (check_hud() != 0) {
        return 1;
    }
    if (check_reset_mid_attack(api) != 0) {
        return 1;
    }
    if (check_reset_dummy_hitstun(api) != 0) {
        return 1;
    }
    if (check_reset_projectile(api) != 0) {
        return 1;
    }
    if (check_reset_facing_right(api) != 0) {
        return 1;
    }
    if (check_snapshot(api) != 0) {
        return 1;
    }
    if (check_snapshot_proj(api) != 0) {
        return 1;
    }
    if (check_menu_stage(prog, api, "menu_stage", 0) != 0) {
        return 1;
    }
    if (check_menu_stage(prog, api, "menu_stage_lk", 1) != 0) {
        return 1;
    }
    if (check_excalibur(prog, api)) return 1;
    host_log("TRAINING_CHECK PASS all");
    return 0;
}
