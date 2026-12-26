/*
 * training.h  Training mode tools and CLI self-test
 */

#ifndef TRAINING_H
#define TRAINING_H

#include <stddef.h>
#include <stdint.h>
#include "mvc2_training_api.h"
#include "naomi_input.h"

#define TR_SLOTS 16
#define TR_LOAD_OK 0
#define TR_LOAD_EMPTY 1
#define TR_LOAD_OTHER_BUILD 2
#define TR_LOAD_FAILED 3

#define TR_KEY_NONE  0
#define TR_KEY_DONE  1
#define TR_KEY_SAVED 2

int training_run_check_cli(void);

const MVC2_TRAINING_API* training_api(void);
void training_tick(void);
void training_filter_input(HOST_INPUT* in);
void training_note_state(int state);
void training_note_held(int reset_held);
int training_run_pending_reset(void); /* the game frames it ran, 0 when no reset was pending */
void training_request_reset(int place, int swap);
void training_clear_slots(void);
void training_data_reloaded(void);     /* the slots emptied and the fight reset (training_reload.c) */
int  training_boot_direct(void);      /* --training: a canonical boot into training, the settings carried */
void training_toast(const char* msg);
int  training_state(void);
int  training_gate_frame(void);
int  training_slow(void);
void training_set_speed(int pct);
int  training_speed(void);
void training_toggle_pause(void);
int  training_paused(void);
void training_step(void);
int  training_selected_slot(void);
void training_select_slot(int delta);
void training_set_slot_picture_hooks(const uint32_t* (*capture)(void), void (*show)(const uint32_t*));
int  training_slot_save(int slot);
int  training_slot_load(int slot);
int  training_slot_used(int slot);
void training_slot_attach_shot(int slot, const uint32_t* argb);
const uint32_t* training_still(void);
void training_invalidate_still(void);
void training_test_forge_slot_program(int slot, const void* prog);

int  training_key(int scancode, uint32_t p1_bits);
void training_inject_keys(unsigned display_tick);
int  training_has_hud(void);
void training_draw_hud(uint32_t* argb, int w, int h);

#endif
