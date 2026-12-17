/*
 * training_persist.c  The native training menu's settings saved in mvc2.cfg (tr_stance ... tr_delay_hyper_free).
 *
 * The game's pause pages change training_work inside the game, where there is no mvc2.cfg, so the host watches it
 * (get_settings, the bytes a canonical boot carries) and writes each change as it happens. The other way, the
 * host hands the saved values to the game (set_saved), which starts a training session from them: training_init only
 * reads them for the training mode, so versus and netplay never see them, and a canonical boot clears them, so a
 * replay starts from the game's defaults and its own carried settings, never from mvc2.cfg; a --training launch puts
 * them into the settings it carries through its boot (training_boot_direct).
 * The auto gauge and the limitless counter-tags are the fight rules (training_gauge, training_limitless_ctags in
 * training_dummy.c); the displays, the scripted dummy and the recordings' options have their own keys.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "training_persist.h"
#include "training_dummy.h"
#include "training.h"
#include "net_session.h"
#include "naomi_host.h"
#include "replay.h"
#include "sdl_front.h"

#define TP_COUNT MVC2_TR_SAVED_AUTO_GAUGE     /* the keyed ones; the gauge and the limitless counter-tags are training_dummy.c's */
#define TP_ROWS 16                            /* the most rows of the game's table that are read */

static const char* const tp_keys[TP_COUNT] = {
    "tr_stance", "tr_dummy_guard", "tr_air_recover", "tr_dummy_change",
    "tr_damage_disp", "tr_renda_level", "tr_damage_level", "tr_game_speed", "tr_delay_hyper_free",
};
/* What each takes (0 up to max - 1), the game's default and the place in the blob's tail (the dummy mode is first, the
   auto gauge before delay_hyper_free: neither is here), as the game's table says it (src/pl_sw.c, training_setting_tbl,
   through the training API's settings_table, ABI 14). The first numbers are the host's own: a patch of an older ABI has
   no table, and training_persist_init reads mvc2.cfg before any patch is loaded. */
static const signed char tp_max_own[TP_COUNT] = { 4, 3, 2, 2, 2, 8, 4, 3, 2 };
static const signed char tp_default_own[TP_COUNT] = { 0, 0, 0, 0, 0, 1, 1, 1, 0 };
static const int tp_blob_own[TP_COUNT] = {
    MVC2_TR_BT_STANCE, MVC2_TR_BT_GUARD, MVC2_TR_BT_AIR_RECOVER, MVC2_TR_BT_CHANGE, MVC2_TR_BT_DAMAGE_DISP,
    MVC2_TR_BT_RENDA, MVC2_TR_BT_DAMAGE_LEVEL, MVC2_TR_BT_SPEED, MVC2_TR_BT_DELAY_HYPER,
};
static signed char tp_max[TP_COUNT];
static signed char tp_default[TP_COUNT];
static int tp_blob[TP_COUNT];
/* get_settings' blob ends with the training menu's tail (MVC2_TR_BLOB_TAIL bytes in mvc2_training_api.h), and the auto
   gauge is one of its bytes */
static int tp_tail = MVC2_TR_BLOB_TAIL;
static int tp_gauge_at = MVC2_TR_BT_AUTO_GAUGE;
static int (*tp_table_fn)(MVC2_TR_SETTING*, int, int*);     /* the settings_table the numbers above came from */
static int tp_table_set;

static signed char tp_cache[TP_COUNT];
static int tp_ready;

static int tp_on(void) {
    return training_dummy_persist_enabled() && tp_ready;
}

static int tp_isolated(void) {
    return replay_session_is_active() || netplay_session_active();
}

/* each key of mvc2.cfg, against the numbers of the table the run has */
static void tp_load(void) {
    int i;
    for (i = 0; i < TP_COUNT; i++) {
        const char* v = training_dummy_persist_enabled() ? config_get(tp_keys[i]) : NULL;
        int n = v != NULL ? atoi(v) : tp_default[i];
        tp_cache[i] = (signed char)(n >= 0 && n < tp_max[i] ? n : tp_default[i]);
    }
}

static void tp_own_numbers(void) {
    memcpy(tp_max, tp_max_own, sizeof tp_max);
    memcpy(tp_default, tp_default_own, sizeof tp_default);
    memcpy(tp_blob, tp_blob_own, sizeof tp_blob);
    tp_tail = MVC2_TR_BLOB_TAIL;
    tp_gauge_at = MVC2_TR_BT_AUTO_GAUGE;
}

/* The numbers of the game that runs: at the first call that finds its settings_table (a patch of ABI 14 or above), the
   table's, and mvc2.cfg is read again against them; a program without one (or another table) gets the host's own. A row
   or a tail position the host does not know is left out. */
static void tp_use(const MVC2_TRAINING_API* api) {
    MVC2_TR_SETTING rows[TP_ROWS];
    int (*fn)(MVC2_TR_SETTING*, int, int*) = api != NULL ? api->settings_table : NULL;
    int tail = 0, n, i;
    if (tp_table_set && fn == tp_table_fn) {
        return;
    }
    tp_table_set = 1;
    tp_table_fn = fn;
    tp_own_numbers();
    if (fn != NULL) {
        n = fn(rows, TP_ROWS, &tail);
        if (n > TP_ROWS) {
            n = TP_ROWS;
        }
        if (n > 0 && tail > 0 && tail <= MVC2R_CARRY_MAX) {
            tp_tail = tail;
            for (i = 0; i < n; i++) {
                const MVC2_TR_SETTING* r = &rows[i];
                if (r->saved >= 0 && r->saved < TP_COUNT && r->tail >= 0 && r->tail < tail) {
                    tp_max[r->saved] = r->max;
                    tp_default[r->saved] = r->def;
                    tp_blob[r->saved] = r->tail;
                } else if (r->saved == MVC2_TR_SAVED_AUTO_GAUGE && r->tail >= 0 && r->tail < tail) {
                    tp_gauge_at = r->tail;
                }
            }
        }
        host_log("training_persist: the game's settings table (%d rows, a tail of %d bytes)", n, tp_tail);
    }
    if (tp_ready) {
        tp_load();
    }
}

void training_persist_init(void) {
    tp_use(training_api());
    tp_load();
    tp_ready = 1;
}

int training_persist_gauge_index(const MVC2_TRAINING_API* api, int len) {
    tp_use(api);
    return len - tp_tail + tp_gauge_at;
}

static void tp_save(int i) {
    char number[8];
    snprintf(number, sizeof number, "%d", tp_cache[i]);
    config_set(tp_keys[i], number);
}

/* Once per run, at the first live fight with the settings saved: the blob's length, an FNV-1a of all of it and its
   tail in hex. How a restart's settings are read without a window (tools/c/cmd/test_training_settings.c). */
static int tp_logged;

static void tp_log_blob(const uint8_t* blob, int n) {
    uint32_t h = 2166136261u;
    char tail[MVC2_TR_BLOB_TAIL * 3 + 1];
    int i;
    for (i = 0; i < n; i++) {
        h = (h ^ blob[i]) * 16777619u;
    }
    for (i = 0; i < MVC2_TR_BLOB_TAIL; i++) {
        snprintf(tail + i * 3, 4, "%02x ", blob[n - MVC2_TR_BLOB_TAIL + i]);
    }
    tail[MVC2_TR_BLOB_TAIL * 3 - 1] = 0;
    host_log("training_persist: settings blob %d bytes, fnv1a %08x, tail %s", n, (unsigned)h, tail);
    tp_logged = 1;
}

void training_persist_tick(int state) {
    const MVC2_TRAINING_API* api = training_api();
    uint8_t blob[MVC2R_CARRY_MAX + 64];
    signed char saved[MVC2_TR_SAVED_COUNT];
    int gauge, limitless;
    int n, i;

    if (!tp_on() || api == NULL || api->set_saved == NULL) {
        return;
    }
    tp_use(api);
    if (tp_isolated()) {
        return;                         /* the game's own start: a canonical boot cleared what it held */
    }
    memcpy(saved, tp_cache, sizeof tp_cache);
    training_fight_stored(&gauge, &limitless);
    saved[MVC2_TR_SAVED_AUTO_GAUGE] = (signed char)gauge;
    saved[MVC2_TR_SAVED_LIMITLESS] = (signed char)limitless;
    api->set_saved(saved);
    if (state == MVC2_TRAINING_OFF || api->get_settings == NULL) {
        return;
    }
    n = api->get_settings(blob, (int)sizeof blob);
    if (n < MVC2_TR_BLOB_MIN || blob[0] != MVC2_TR_BLOB_VERSION || !(blob[1] & MVC2_TR_BLOB_F_TAIL)) {
        return;
    }
    if (state == MVC2_TRAINING_FIGHT && !tp_logged) {
        tp_log_blob(blob, n);
    }
    for (i = 0; i < TP_COUNT; i++) {
        int v = (signed char)blob[n - tp_tail + tp_blob[i]];
        if (v >= 0 && v < tp_max[i] && v != tp_cache[i]) {
            tp_cache[i] = (signed char)v;
            tp_save(i);
        }
    }
}

int training_persist_wanted(void) {
    return tp_on();
}

void training_persist_carry(uint8_t* carry, int len) {
    int i;
    int gauge, limitless;
    if (!tp_on() || carry == NULL || len < MVC2_TR_BLOB_MIN || carry[0] != MVC2_TR_BLOB_VERSION) {
        return;
    }
    tp_use(training_api());
    training_fight_stored(&gauge, &limitless);
    carry[1] = (uint8_t)((carry[1] & ~MVC2_TR_BLOB_F_LIMIT_CTAGS) | MVC2_TR_BLOB_F_TAIL | MVC2_TR_BLOB_F_RULES |
                         (limitless ? 0 : MVC2_TR_BLOB_F_LIMIT_CTAGS));
    for (i = 0; i < TP_COUNT; i++) {
        carry[len - tp_tail + tp_blob[i]] = (uint8_t)tp_cache[i];
    }
    carry[len - tp_tail + tp_gauge_at] = (uint8_t)gauge;
}
