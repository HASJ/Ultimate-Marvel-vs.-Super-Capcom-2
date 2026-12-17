/*
 * training_jukebox.c  The training's music jukebox. The music plays on through the training's pause (src/pl_sw.c); this
 * row picks which song. The game keeps the pick (src/sound.c, training_jukebox_host) and asks for it when a fight
 * loads; the host keeps it across sessions in mvc2.cfg as tr_jukebox.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "training_jukebox.h"
#include "training.h"
#include "training_dummy.h"
#include "net_session.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "replay.h"
#include "sdl_front.h"

/* the stage each song belongs to, as the game numbers its stages (stage_no): the eight of the arcade route, the last
   one, and the training stage */
static const int jb_stage[MVC2_TR_JUKEBOX_SONGS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 11 };

static int jb_value = -1;   /* -1: mvc2.cfg not read yet */

int training_jukebox_count(void) {
    return MVC2_TR_JUKEBOX_SONGS + 1;
}

/* The game's stages have no names in its data, so each is its number, counted from 1 as the arcade's route is. */
const char* training_jukebox_label(int value) {
    static char buf[24];
    if (value <= 0 || value > MVC2_TR_JUKEBOX_SONGS) {
        return "STAGE";
    }
    if (jb_stage[value - 1] == 8) {
        return "FINAL STAGE";
    }
    if (jb_stage[value - 1] == 11) {
        return "TRAINING STAGE";
    }
    snprintf(buf, sizeof buf, "STAGE %d", jb_stage[value - 1] + 1);
    return buf;
}

static int isolated_session(void) {
    return replay_session_is_active() || netplay_session_active();
}

static int persist(void) {
    return training_dummy_persist_enabled();
}

static void load(void) {
    const char* v;
    int i, n;
    if (jb_value >= 0) {
        return;
    }
    jb_value = 0;
    /* MVC2_JUKEBOX (a test run: ignores mvc2.cfg); mvc2.cfg only where the training settings persist (not a plain headless run) */
    v = host_env_str("MVC2_JUKEBOX");
    if (v == NULL && persist()) {
        v = config_get("tr_jukebox");
    }
    if (v == NULL || strcmp(v, "stage") == 0 || *v < '0' || *v > '9') {
        return;
    }
    n = atoi(v);
    for (i = 0; i < MVC2_TR_JUKEBOX_SONGS; i++) {
        if (jb_stage[i] == n) {
            jb_value = i + 1;
        }
    }
}

int training_jukebox_get(void) {
    load();
    return jb_value;
}

void training_jukebox_set(int value) {
    const MVC2_TRAINING_API* api = training_api();
    load();
    if (value < 0 || value > MVC2_TR_JUKEBOX_SONGS || isolated_session()) {
        return;
    }
    jb_value = value;
    if (persist()) {
        char text[8];
        snprintf(text, sizeof text, "%d", value > 0 ? jb_stage[value - 1] : 0);
        config_set("tr_jukebox", value > 0 ? text : "stage");
    }
    if (api != NULL && api->jukebox != NULL) {
        api->jukebox(value, 1);
    }
}

void training_jukebox_sync(void) {
    const MVC2_TRAINING_API* api = training_api();
    load();
    if (api != NULL && api->jukebox != NULL && !isolated_session()) {
        api->jukebox(jb_value, 0);
    }
}
