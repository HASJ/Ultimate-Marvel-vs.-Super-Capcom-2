/* app_drafts.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_DRAFTS_H
#define MVC2EDITOR_APP_DRAFTS_H

#ifndef MVC2EDITOR_APP_H
#error "app_drafts.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_drafts.c: unsaved edits kept in a draft per character ---- */

/* The folder of the drafts, char_XX under it (NULL: none is written or read). The start-up gives
 * <repo>/backups/move_editor/drafts only when it remembers state; the tests give a folder under test_tmp(). */
void app_drafts_set_dir(App *app, const char *dir);
/* Every refresh of the status bar (an edit, undo, redo, Save, load): with unsaved edits, the draft is written
 * APP_DRAFT_DELAY_MS after the last of them; with none, the character's draft is deleted. */
enum { APP_DRAFT_DELAY_MS = 3000 };
void app_drafts_note(App *app);
/* Writes the draft of the shown character now (deletes it when nothing is unsaved). False when it could not be written
 * (the status says why) or there is no folder. */
bool app_drafts_write_now(App *app);
/* The draft folder of a character (dir/char_xx), malloc'ed; NULL without a folder. */
char *app_drafts_path(const App *app, int char_id);
bool app_drafts_exists(const App *app, int char_id); /* a complete draft (its index is there) */
bool app_drafts_delete(App *app, int char_id);       /* true when none is left */
/* app_load_char's hooks: before the read (writes the shown character's draft unless discard), after it (restores the
 * loaded character's draft, when it has one and ok). */
void app_drafts_before_load(App *app, bool discard);
void app_drafts_after_load(App *app, bool ok);
/* Restores the shown character's complete draft as one undo step ("restore draft") and says so; the parts whose
 * files changed since the draft was written are not restored and reported. False when there was none to restore. */
bool app_drafts_restore(App *app);
/* "from a draft of 14:02" while the unsaved state came from a draft (until it is saved or clean); "" otherwise */
const char *app_drafts_from_text(const App *app);
/* File > Discard Draft: after one confirmation listing what is lost, the draft is deleted and the character reloaded
 * from the saved files. False when the modder said no or there was nothing to discard. */
bool app_drafts_discard(App *app);
/* The prompt of a character switch or reload with unsaved edits while drafts are on: keep them as a draft (Yes, the
 * default), discard them (No), or Cancel. */
typedef enum { APP_DRAFT_KEEP, APP_DRAFT_DISCARD, APP_DRAFT_CANCEL } AppDraftChoice;
AppDraftChoice app_drafts_ask_switch(App *app, int char_id);
void app_drafts_free(App *app);

#endif
