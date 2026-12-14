/* app_sound: the name of the sound a frame asks for, beside the frame form's "se:" field, with Rename... and Play.
 *
 * The names are the files of tools/move_editor/sound_names/ (lib/sound_names.h): the tools' own data, not the game's, so
 * a rename is written at once and is no part of Save, undo or the Changes list. A name nobody confirmed (source "use")
 * is shown with "(?)". A number whose entry in the disc's bank (ports/build-dist/disc) plays nothing is said to, read from
 * the bank's data without making any sound; without the bank nothing is said. A file is read again when its time or size
 * changes. Play makes the sound with the port's sound code (sound/sound_render.h) from the same disc and hands it to
 * winmm, without waiting. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <mmsystem.h>

#include "app.h"
#include "constants.h"
#include "sound_render.h"

#define MARK " (?)"

/* what winmm is playing: it must stay while it plays, and the process has one player */
static unsigned char *playing;

static void stop_playing(void)
{
    if (!playing) return;
    PlaySoundA(NULL, NULL, 0);
    free(playing);
    playing = NULL;
}

static char *names_dir(const App *app)
{
    return app->sound_dir ? util_xstrdup(app->sound_dir) : util_path_join(app->repo_root, SOUND_NAMES_DIR);
}

static uint64_t file_stamp(const char *path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a)) return 0;
    return ((uint64_t)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime) ^
           (uint64_t)a.nFileSizeLow << 1;
}

/* the table of a character's voices, or of the effects; a file that cannot be read is reported once and read as empty */
static const SoundNames *table(App *app, int char_id)
{
    AppSoundTable *t = char_id == SOUND_NAMES_EFFECTS ? &app->sound_effects : &app->sound_voices;
    char *dir = names_dir(app), *path = sound_names_path(dir, char_id);
    free(dir);
    uint64_t stamp = file_stamp(path);
    if (!t->path || strcmp(t->path, path) || t->stamp != stamp) {
        char *err = NULL;
        if (!sound_names_load(path, &t->names, &err)) app_report_error(app, "Sound names not read: %s", err);
        free(err);
        free(t->path);
        t->path = path;
        t->stamp = stamp;
    } else {
        free(path);
    }
    return &t->names;
}

/* true when the disc's bank says that the number of a character's voices, or of the effects, plays nothing */
static bool plays_nothing(App *app, int char_id, int no)
{
    AppSoundBank *bank = char_id == SOUND_NAMES_EFFECTS ? &app->effect_bank : &app->voice_bank;
    char *disc = util_path_join(app->repo_root, SOUND_NAMES_DISC_DIR), *path = sound_names_bank_path(disc, char_id);
    free(disc);
    uint64_t stamp = file_stamp(path);
    if (!bank->path || strcmp(bank->path, path) || bank->stamp != stamp) {
        /* a disc that is not there is no error: the label then says nothing of silence */
        sound_names_bank_silent(path, char_id, &bank->silent, NULL);
        free(bank->path);
        bank->path = path;
        bank->stamp = stamp;
    } else {
        free(path);
    }
    return bank->silent.no[no];
}

/* The frame's sound: its kind and number, and the file that names it */
static SoundKind sound_of(const App *app, int64_t se, int *no, int *file)
{
    SoundKind kind = sound_names_kind(se, no);
    *file = kind == SOUND_EFFECT ? SOUND_NAMES_EFFECTS : app->char_id;
    return kind;
}

static const char *kind_word(SoundKind kind)
{
    return kind == SOUND_VOICE ? "voice" : "effect";
}

char *app_sound_name_of(App *app, int64_t se)
{
    int no = 0, file = 0;
    SoundKind kind = sound_of(app, se, &no, &file);
    if (kind == SOUND_NONE) return util_xstrdup("");
    const SoundName *n = sound_names_get(table(app, file), no);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s: %s", kind_word(kind), n ? n->name : "no name");
    return sb_take(&sb);
}

/* the se value of the frame on show; 0 without one */
static int64_t shown_se(App *app)
{
    const CGFrame *fr = app_current_frame(app);
    return fr ? fr->se : 0;
}

void app_sound_refresh(App *app)
{
    if (!app->sound_label) return;
    Tkc *tk = app->tk;
    int no = 0, file = 0;
    int64_t se = shown_se(app);
    SoundKind kind = sound_of(app, se, &no, &file);
    StrBuf sb;
    sb_init(&sb);
    if (kind == SOUND_NONE) {
        sb_puts(&sb, se ? "plays nothing" : "no sound");
    } else {
        const SoundName *n = sound_names_get(table(app, file), no);
        bool silent = plays_nothing(app, file, no);
        /* a number nothing names says only that it is empty */
        if (silent && (!n || (!n->heard && (!strcmp(n->name, "empty") || !strcmp(n->name, "unused")))))
            sb_printf(&sb, "%s %d: empty, plays nothing", kind_word(kind), no);
        else
            sb_printf(&sb, "%s %d: %s%s%s", kind_word(kind), no, n ? n->name : "no name", n && !n->heard ? MARK : "",
                      silent ? " (plays nothing)" : "");
    }
    tkc_var_set(tk, app->var_sound_name, sb.s);
    sb_free(&sb);
    const char *state = kind == SOUND_NONE ? "disabled" : "!disabled";
    TKC(tk, app->sound_rename_btn, "state", state);
    TKC(tk, app->sound_play_btn, "state", state);
}

void app_sound_set_names_dir(App *app, const char *dir)
{
    free(app->sound_dir);
    app->sound_dir = dir ? util_xstrdup(dir) : NULL;
    app_sound_refresh(app);
    app_changes_invalidate(app);
}

/* ---- Rename... ---- */

static void on_rename_destroy(void *ctx)
{
    App *app = ctx;
    app->sound_win = NULL;
    app->sound_entry = NULL;
}

static void on_rename_cancel(void *ctx)
{
    App *app = ctx;
    if (app->sound_win) tkc_destroy(app->tk, app->sound_win);
}

bool app_sound_rename_ok(App *app)
{
    if (!app->sound_win) return false;
    char *name = util_xstrdup(tkc_var_get(app->tk, app->var_sound_new));
    char *dir = names_dir(app), *err = NULL;
    bool ok = sound_names_rename(dir, app->sound_win_file, app->sound_win_no, name, &err);
    free(name);
    if (ok) {
        char *path = sound_names_path(dir, app->sound_win_file), status[600];
        snprintf(status, sizeof status, "Sound name written to %s", path);
        free(path);
        tkc_destroy(app->tk, app->sound_win);
        /* the same time and size would hide the write */
        app->sound_voices.stamp = app->sound_effects.stamp = 0;
        free(app->sound_voices.path);
        free(app->sound_effects.path);
        app->sound_voices.path = app->sound_effects.path = NULL;
        app_sound_refresh(app);
        app_changes_invalidate(app);
        app_set_status(app, status);
    } else {
        app_report_error(app, "Sound not renamed: %s", err ? err : "?");
    }
    free(err);
    free(dir);
    return ok;
}

static void on_rename_ok(void *ctx)
{
    app_sound_rename_ok(ctx);
}

static bool ev_rename_ok(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_sound_rename_ok(ctx);
    return true;
}

static bool ev_rename_cancel(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    on_rename_cancel(ctx);
    return true;
}

void app_sound_rename_open(App *app)
{
    Tkc *tk = app->tk;
    int no = 0, file = 0;
    SoundKind kind = sound_of(app, shown_se(app), &no, &file);
    if (kind == SOUND_NONE) return;
    if (app->sound_win) tkc_destroy(tk, app->sound_win);
    const SoundName *n = sound_names_get(table(app, file), no);
    tkc_var_set(tk, app->var_sound_new, n ? n->name : "");

    const char *win = tkc_widget(tk, "toplevel", ".", "soundname", (const char *)NULL);
    app->sound_win = win;
    app->sound_win_file = file;
    app->sound_win_no = no;
    tkc_on_destroy(tk, win, on_rename_destroy, app);
    if (TKC_TRY(tk, "wm", "state", ".") && !strcmp(tkc_result(tk), "withdrawn")) TKC(tk, "wm", "withdraw", win);
    TKC(tk, "wm", "title", win, "Rename sound");
    TKC(tk, "wm", "transient", win, ".");
    TKC(tk, "wm", "resizable", win, "0", "0");
    const char *top = TKW(tk, "ttk::frame", win, "top", "-padding", "8");
    TKC(tk, "pack", top, "-fill", "both", "-expand", "1");
    char what[96];
    if (kind == SOUND_VOICE) {
        const ConstChar *ch = constants_char_by_id(app->char_id);
        snprintf(what, sizeof what, "Name of voice %d of %s:", no, ch ? ch->name : "the character");
    } else {
        snprintf(what, sizeof what, "Name of shared effect %d (every character's):", no);
    }
    TKC(tk, "pack", TKW(tk, "ttk::label", top, "lbl", "-text", what), "-anchor", "w");
    app->sound_entry = TKW(tk, "ttk::entry", top, "name", "-textvariable", app->var_sound_new, "-width", "44");
    TKC(tk, "pack", app->sound_entry, "-fill", "x", "-pady", "4 6");
    tooltip_attach(app->tips, app->sound_entry, tooltip_field("sound_rename_entry"));
    const char *row = tkc_widget(tk, "ttk::frame", top, "row", (const char *)NULL);
    TKC(tk, "pack", row, "-fill", "x");
    const char *ok = tkc_path(tk, row, "button");
    TKC(tk, "ttk::button", ok, "-text", "Save name", "-command", tkc_command(tk, ok, on_rename_ok, app));
    TKC(tk, "pack", ok, "-side", "right", "-padx", "4 0");
    tooltip_attach(app->tips, ok, tooltip_field("sound_rename_save"));
    const char *cancel = tkc_path(tk, row, "button");
    TKC(tk, "ttk::button", cancel, "-text", "Cancel", "-command", tkc_command(tk, cancel, on_rename_cancel, app));
    TKC(tk, "pack", cancel, "-side", "right");
    tkc_bind(tk, app->sound_entry, "<Return>", false, ev_rename_ok, app);
    tkc_bind(tk, win, "<Escape>", false, ev_rename_cancel, app);
    TKC(tk, "focus", app->sound_entry);
    TKC(tk, app->sound_entry, "selection", "range", "0", "end");
}

/* ---- Play ---- */

bool app_sound_play(App *app)
{
    int no = 0, file = 0;
    SoundKind kind = sound_of(app, shown_se(app), &no, &file);
    if (kind == SOUND_NONE) return false;
    char *disc = util_path_join(app->repo_root, SOUND_NAMES_DISC_DIR), *err = NULL;
    SoundClip clip;
    bool ok = sound_render_clip(disc, app->char_id, kind, no, &clip, &err);
    free(disc);
    if (ok && !clip.frames) {
        /* the game's data, not a fault: about half the voice numbers are so */
        char status[96];
        snprintf(status, sizeof status, "%s %d plays nothing", kind == SOUND_VOICE ? "Voice" : "Effect", no);
        stop_playing();
        app->sound_played_frames = 0;
        app_set_status(app, status);
        ok = false;
    } else if (ok) {
        size_t len = 0;
        unsigned char *wav = sound_render_wav(&clip, &len);
        stop_playing();
        playing = wav;
        /* asynchronous and from memory: no window, and the editor goes on */
        if (app->sound_play_muted) {
            app_set_status_quiet(app, "Sound made (not played)");
        } else if (!PlaySoundA((LPCSTR)wav, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT)) {
            app_report_error(app, "Sound not played: Windows did not take it");
            ok = false;
        }
        app->sound_played_frames = clip.frames;
        sound_clip_free(&clip);
    } else {
        app_report_error(app, "Sound not played: %s", err ? err : "?");
    }
    free(err);
    return ok;
}

/* ---- the form's widgets ---- */

static void on_rename(void *ctx)
{
    app_sound_rename_open(ctx);
}

static void on_play(void *ctx)
{
    app_sound_play(ctx);
}

void app_sound_build(App *app, const char *group)
{
    Tkc *tk = app->tk;
    app->sound_label = TKW(tk, "ttk::label", group, "soundname", "-textvariable", app->var_sound_name);
    TKC(tk, "pack", app->sound_label, "-side", "left", "-padx", "0 5");
    tooltip_attach(app->tips, app->sound_label, tooltip_field("sound_name"));
    app->sound_play_btn = tkc_path(tk, group, "button");
    TKC(tk, "ttk::button", app->sound_play_btn, "-text", "Play", "-width", "5", "-state", "disabled", "-command",
        tkc_command(tk, app->sound_play_btn, on_play, app));
    TKC(tk, "pack", app->sound_play_btn, "-side", "left", "-padx", "0 2");
    tooltip_attach(app->tips, app->sound_play_btn, tooltip_field("sound_play"));
    app->sound_rename_btn = tkc_path(tk, group, "button");
    TKC(tk, "ttk::button", app->sound_rename_btn, "-text", "Rename...", "-state", "disabled", "-command",
        tkc_command(tk, app->sound_rename_btn, on_rename, app));
    TKC(tk, "pack", app->sound_rename_btn, "-side", "left", "-padx", "0 6");
    tooltip_attach(app->tips, app->sound_rename_btn, tooltip_field("sound_rename"));
}

void app_sound_free(App *app)
{
    stop_playing();
    free(app->sound_dir);
    app->sound_dir = NULL;
    sound_names_free(&app->sound_voices.names);
    sound_names_free(&app->sound_effects.names);
    free(app->sound_voices.path);
    free(app->sound_effects.path);
    app->sound_voices.path = app->sound_effects.path = NULL;
    free(app->voice_bank.path);
    free(app->effect_bank.path);
    app->voice_bank.path = app->effect_bank.path = NULL;
}
