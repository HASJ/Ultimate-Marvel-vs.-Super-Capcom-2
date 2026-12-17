/*
 * training_persist.h  The native training menu's settings (training_work in the game) saved in mvc2.cfg as tr_*.
 * The game starts a training session from them and the fight rules (patch ABI 11 set_saved); the host reads what the pause menu changed
 * and writes it back. Never in a replay, netplay or a headless run without MVC2_TRAINING_PERSIST.
 */

#ifndef MVC2_TRAINING_PERSIST_H
#define MVC2_TRAINING_PERSIST_H

#include <stdint.h>

#include "mvc2_training_api.h"

void training_persist_init(void);                   /* loads the keys (after training_dummy_set_persist) */
void training_persist_tick(int state);              /* each frame: hands them to the game, saves the menu's changes */
int training_persist_wanted(void);                /* the settings are saved and loaded in this run */
/* a settings carry (training_boot_direct) gets the saved settings and the fight rules over the game's */
void training_persist_carry(uint8_t* carry, int len);
/* where the auto gauge is in a get_settings blob of len bytes, by the table of the program api belongs to (else the host's
   own numbers): the measuring harness sets it there */
int training_persist_gauge_index(const MVC2_TRAINING_API* api, int len);

#endif
