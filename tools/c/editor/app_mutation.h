/* app_mutation.h: the section of app.h that the banner below names. app.h includes it, at its end, and nothing else
 * does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_MUTATION_H
#define MVC2EDITOR_APP_MUTATION_H

#ifndef MVC2EDITOR_APP_H
#error "app_mutation.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_mutation.c: one writer of the repository at a time, and the note that sources were saved and the
 * EXE needs a rebuild ---- */

/* app_mutation.c: serialize repository writers on the UI thread, including modal reentry. */
bool app_repository_lock(App *app);
void app_repository_unlock(App *app);
bool app_mutation_begin(App *app, const char *operation);
void app_mutation_end(App *app);
bool app_mutation_busy(const App *app);
void app_note_sources_saved(App *app);
bool app_rebuild_needed(const App *app);
bool app_mark_rebuild_needed(const App *app);
bool app_clear_rebuild_needed(const App *app);

#endif
