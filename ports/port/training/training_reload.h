/*
 * training_reload.h  "RELOAD XX" from the running game's loopback listener (net/uri_ipc.c)
 */

#ifndef TRAINING_RELOAD_H
#define TRAINING_RELOAD_H

#include <stddef.h>

/* Reads character id's data file again into the training fight that is up. busy: why the front cannot act now (a
   menu, the pause), or NULL. out gets one line, "RELOAD XX OK: ..." or "RELOAD XX NO: why"; the same line goes to
   mvc2.log. Returns 1 when it reloaded. Call on the game thread, between frames. */
int training_reload(int id, const char* busy, char* out, size_t cap);

/* Each turn of the front: once the reset after a reload is done, mvc2.log gets the character's hurt boxes as the
   game now draws them, so that a changed box can be read back. */
void training_reload_tick(void);

#endif
