/*
 * training_reload.c  "RELOAD XX": the running game reads a character's data file again, inside the training fight
 *
 * The editor's Push Edits to Game publishes the file and sends the message (net/uri_ipc.c); the front calls this
 * between frames. The game reads the file into every fighter that plays the character (ABI 12, src/dc/training_api.c);
 * here the save slots are emptied (each holds the whole RAM, the old data with it), the fight is reset in place and
 * the character's movelist page is read again. The fighters' sounds, pictures and portraits are not read again.
 */

#include <stdio.h>

#include "training_reload.h"
#include "training.h"
#include "training_movelist.h"
#include "net_session.h"
#include "naomi_host.h"
#include "replay.h"

static int probe_id = -1;       /* a reload's character, until its boxes are in the log */

static const char* reload_failure(int rc) {
    switch (rc) {
    case MVC2_TR_RELOAD_NOT_LIVE:
        return "no training fight is live";
    case MVC2_TR_RELOAD_ABSENT:
        return "the character is on neither team";
    case MVC2_TR_RELOAD_LOADING:
        return "the game is still reading files";
    case MVC2_TR_RELOAD_NO_FILE:
        return "its data file could not be read";
    case MVC2_TR_RELOAD_BAD_FILE:
        return "its data file is not a character file the fighter's buffer takes";
    default:
        return "the game could not take the file";
    }
}

/* whether a fighter of the character is in a move as the reload comes */
static int is_attacking(const MVC2_TRAINING_API* api, int id) {
    static MVC2_TRAINING_SNAPSHOT snap;
    int work;

    if (api->get_snapshot == NULL || !api->get_snapshot(&snap)) {
        return 0;
    }
    for (work = 0; work < 6; work++) {
        if (snap.fighters[work].char_no == id && snap.fighters[work].active_slot && snap.fighters[work].is_attacking) {
            return 1;
        }
    }
    return 0;
}

/* why nothing can be reloaded now, or NULL */
static const char* reload_refusal(const MVC2_TRAINING_API* api, int id, const char* busy, char* why, size_t cap) {
    if (id < 0 || id > 0x3a) {
        return "not a character id (00 to 3a)";
    }
    if (netplay_session_active()) {
        return "a netplay session is on";
    }
    if (replay_session_is_active()) {
        return "a replay is playing";
    }
    if (api == NULL || api->state == NULL || api->state() == MVC2_TRAINING_OFF) {
        return "the game is not in training mode";
    }
    if (busy != NULL) {
        return busy;
    }
    if (api->reset_pending != NULL && api->reset_pending()) {
        return "a training reset is running";
    }
    if (api->state() != MVC2_TRAINING_FIGHT) {
        return "no training fight is live (character select, loading, the round's start or the pause menu)";
    }
    if (api->menu_native == NULL || api->menu_native(MVC2_TR_NM_HAS_CHAR, id, -1) != 1) {
        snprintf(why, cap, "character %02x is on neither team", id);
        return why;
    }
    return NULL;
}

int training_reload(int id, const char* busy, char* out, size_t cap) {
    char why[64];
    const MVC2_TRAINING_API* api = training_api();
    const char* no = reload_refusal(api, id, busy, why, sizeof why);
    int n = 0, moving = no == NULL && is_attacking(api, id);

    if (no == NULL && api->reload_char == NULL) {
        no = "this build of the game cannot read a character again";
    }
    if (no == NULL && (n = api->reload_char(id)) <= 0) {
        no = reload_failure(n);
    }
    if (no != NULL) {
        snprintf(out, cap, "RELOAD %02X NO: %s", id, no);
        host_log("reload: %s", out);
        return 0;
    }
    if (moving) {
        host_log("reload: %02x was attacking: the reset ends the move", id);
    }
    training_data_reloaded();
    training_movelist_forget(id);
    training_toast("DATA RELOADED");
    probe_id = id;
    snprintf(out, cap, "RELOAD %02X OK: read again for %d fighter%s; fight reset, save slots cleared", id, n,
             n == 1 ? "" : "s");
    host_log("reload: %s", out);
    return 1;
}

void training_reload_tick(void) {
    static MVC2_TRAINING_SNAPSHOT snap;
    const MVC2_TRAINING_API* api = training_api();
    char line[256];
    int i, work, n = 0;

    if (probe_id < 0 || api == NULL || api->state == NULL || api->state() == MVC2_TRAINING_MODE) {
        return;     /* none, or the reset still runs */
    }
    line[0] = 0;
    if (api->state() == MVC2_TRAINING_FIGHT && api->get_snapshot != NULL && api->get_snapshot(&snap)) {
        for (work = 0; work < 6; work++) {
            if (snap.fighters[work].char_no != probe_id || !snap.fighters[work].active_slot) {
                continue;
            }
            for (i = 0; i < snap.box_count && i < MVC2_TR_MAX_BOXES && n < (int)sizeof line - 32; i++) {
                const MVC2_TR_BOX* b = &snap.boxes[i];
                if (b->work_no == work && b->kind == MVC2_TR_BOX_HURT) {
                    n += snprintf(line + n, sizeof line - n, " %.1fx%.1f", (double)(b->x1 - b->x0),
                                  (double)(b->y1 - b->y0));
                }
            }
            break;
        }
    }
    host_log("reload: %02x in the fight, hurt boxes on screen:%s", probe_id, line[0] ? line : " none (on the bench)");
    probe_id = -1;
}
