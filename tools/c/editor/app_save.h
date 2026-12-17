/* app_save.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_SAVE_H
#define MVC2EDITOR_APP_SAVE_H

#ifndef MVC2EDITOR_APP_H
#error "app_save.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_save.c, stage 6: Save (app.py:4465-4470, 4936-5086) ---- */

bool app_save_all(App *app); /* save_all: true when everything was saved */
bool app_save_recover(App *app); /* recover interrupted publication before reading repository data */
bool app_save_pending(const App *app);
void app_reload_character(App *app); /* File > Reload character and Ctrl+R */
void app_on_close(App *app);         /* window close and File > Quit: saves the state, then destroys the root */
void app_save_free(App *app);
/* What a Save of the pending edits would write, generated and not published (a draft, app_drafts.c): every writer of
 * Save on a private source mirror of root, without the preflight, the backup and the journal. */
typedef struct {
    SrcStage stage;    /* the mirror: each file at its path under stage.mirror; app_save_gen_free closes it */
    StrList rel;       /* the files generated, root-relative with '/' ("data/char_05.c"), in Save's order */
    bool code_changed; /* a src/ table, whiff or staged source file is among them */
} AppSaveGen;
/* false with *err (malloc'ed) when a writer failed; with_dat false leaves PLxx_DAT.BIN out */
bool app_save_generate(App *app, const char *root, bool with_dat, AppSaveGen *out, char **err);
void app_save_gen_free(AppSaveGen *g);

#endif
