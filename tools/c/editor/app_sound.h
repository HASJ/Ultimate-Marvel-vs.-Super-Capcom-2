/* app_sound.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_SOUND_H
#define MVC2EDITOR_APP_SOUND_H

#ifndef MVC2EDITOR_APP_H
#error "app_sound.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_sound.c: the name of the frame's sound, Rename... and Play ---- */

/* the label and the buttons in the frame form's Sound group */
void app_sound_build(App *app, const char *group);
/* the label and the buttons for the frame on show */
void app_sound_refresh(App *app);
/* what a se value of the loaded character asks for, "voice: Hadouken" or "effect: swing, light"; "" for nothing.
 * Malloc'ed. */
char *app_sound_name_of(App *app, int64_t se);
/* the folder the names are read from and written to; NULL: SOUND_NAMES_DIR under the repository (the tests name a copy) */
void app_sound_set_names_dir(App *app, const char *dir);
/* the Rename... window for the sound on show; its Save (false: nothing open, or refused and reported) */
void app_sound_rename_open(App *app);
bool app_sound_rename_ok(App *app);
/* Play: the sound on show made and handed to Windows without waiting; false: no sound, or reported */
bool app_sound_play(App *app);
void app_sound_free(App *app);
void app_on_spawn_toggled(App *app);                        /* _on_spawn_toggled (3066) */

#endif
