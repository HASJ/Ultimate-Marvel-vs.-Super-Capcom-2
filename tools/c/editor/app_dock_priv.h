/* app_dock_priv.h: what the four files of the dock share and nothing else uses: app_dock.c (the build, the callbacks,
 * the move timeline, the folded groups), app_dock_strip.c (the strip model, its drawing and input, Copy and Paste
 * Boxes), app_dock_frame.c (the frame fields and their sync, the flag1 jump, Duplicate and Delete Frame) and
 * app_dock_play.c (the live readout and the playback). The public functions of all four are in app_dock.h; the
 * names here carry the prefix dock_ because the editor library is one static archive. */
#ifndef MVC2EDITOR_APP_DOCK_PRIV_H
#define MVC2EDITOR_APP_DOCK_PRIV_H

#include "app.h"

/* The spawn flag of a frame's ftype (app.py:181). */
#define FRAME_TYPE_SPAWN ((int64_t)0x80)

/* The frame strip's height in pixels, and the same as a Tk option value. */
#define TIMELINE_H 50
#define TIMELINE_H_S "50"

/* One animation state of the strip (see "The animation strip" in app_dock_strip.c). */
typedef struct {
    const ActionEntry *act;
    CharSequence *seq;
    size_t first, nframes; /* the flat index of the state's first frame and its frame count, split declarations included */
} StripPart;

/* Reads a Tk variable as a yes/no value; on anything else reports it (app_report_error) and returns false. */
bool dock_read_boolvar(App *app, const char *var, bool *out);
/* The debounce's callback of app_schedule_live_readout: runs app_flush_live_readout (app_dock_play.c). */
void dock_cb_flush_live(void *ctx);
/* The declarations one animation plays, first one first (app_dock_strip.c). */
void dock_anim_seqs(const CharSourceData *cd, CharSequence *first, CharSequence ***out, size_t *n);
/* The declarations of the whole strip, and its parts when parts is not NULL; the caller frees them (app_dock_strip.c). */
void dock_strip_seqs(const App *app, CharSequence ***seqs, size_t *ns, StripPart **parts, size_t *np);
/* Puts current_action and current_seq where the strip's cursor is (app_dock_strip.c). */
void dock_strip_sync_cursor(App *app);
/* The declaration that holds frame idx of the strip, its item index there and its frame count (app_dock_strip.c). */
CharSequence *dock_current_frame_owner(App *app, int64_t idx, size_t *item, size_t *owner_frames);
/* True when the current state is an effect's (app_dock_frame.c). */
bool dock_current_state_is_effect(const App *app);
/* The flag1 button: jumps to the frame the flag1 names (app_dock_frame.c). */
void dock_jump_to_flag1_atck(App *app);
/* The previous tick of the playback (app_dock_play.c). */
void dock_prev_tick(App *app);

#endif
