/* app_baseline: the files a Save of the pending edits writes (app_save_targets, which Save's own list of destinations
 * is), so that Save and the check of the saved baseline cannot disagree about them.
 *
 * A Save writes, in this order: PLxx_DAT.BIN when it is installed, the four data files of the character
 * (data/char_xx.c, frame_boxxx.c, hit_xx.c, hit_dtxx.c: every Save makes them again from the editor's character data,
 * edited or not), the file of each edited special's on-whiff entry, src/pl_act.c when the normals' on-whiff table is
 * edited, src/pl_bounce.c when a bounce rule is, src/pl_com.c when a cancel, reverse beat, chains or From rule is, each
 * file the staged source edits change (src_stage_backup_files), and the character's movelist overrides file when an
 * override is edited.
 *
 * Outside changes (a git pull, another tool, a hand edit): app_baseline_settle compares the disk with the saved baseline
 * (app_baseline_drift, app_undo.c). A changed file that neither the pending edits nor the caller's extra list writes is
 * accepted: app_baseline_accept (app_undo.c) makes its content the baseline's and reads again what the editor shows from
 * it, and the status line and the Output pane say so. When any changed file is written, nothing is accepted and the
 * caller refuses: Save through app_baseline_refuse_save (a yes/no box naming the files and the Changes lines that write
 * them, offering Reload, which loses every unsaved change it lists, or keep editing), an undo or redo with a status
 * line. Text is never merged and an outside change is never written over. While drafts are on (app_drafts.c) the
 * refusal adds that the unsaved changes of the other files come back after the Reload, from the draft. */
#include "app.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

/* the same file for the paths Save builds: '/' is '\', ASCII case does not count */
bool app_same_path(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a == '/' ? '\\' : *a, y = *b == '/' ? '\\' : *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return false;
        if (!x) return true;
    }
}

static bool in_list(const StrList *l, const char *p)
{
    for (size_t i = 0; i < l->n; i++)
        if (app_same_path(l->v[i], p)) return true;
    return false;
}

StrList app_save_targets(const App *app, const char *root)
{
    StrList files = {0};
    if (!app || !root) return files;
    char hx[8], HX[8];
    snprintf(hx, sizeof hx, "%02x", (unsigned)(app->char_id & 0xff));
    snprintf(HX, sizeof HX, "%02X", (unsigned)(app->char_id & 0xff));
    char *dat = fmt("%s\\ports\\build-dist\\disc\\PL%s_DAT.BIN", root, HX);
    DWORD attr = GetFileAttributesA(dat);
    if (attr != INVALID_FILE_ATTRIBUTES) strlist_push(&files, dat);
    free(dat);
    static const char *const data[4] = {"data\\char_%s.c", "data\\frame_box%s.c", "data\\hit_%s.c", "data\\hit_dt%s.c"};
    for (int i = 0; i < 4; i++) {
        char *rel = fmt(data[i], hx);
        char *p = util_path_join(root, rel);
        free(rel);
        strlist_push(&files, p);
        free(p);
    }
    for (size_t i = 0; i < app->edited_whiffs.n; i++) {
        const char *fp = app->edited_whiffs.v[i].entry ? app->edited_whiffs.v[i].entry->file_path : NULL;
        if (fp && !in_list(&files, fp)) strlist_push(&files, fp);
    }
    static const char *const srcs[4] = {"src\\pl_act.c", "src\\pl_bounce.c", "src\\pl_com.c", "src\\pl_pds.c"};
    const bool dirty[4] = {app->normal_whiff_dirty, app->bounce_dirty,
                           app->cancel_dirty || app->rbeat_dirty || app->chain_dirty || app->from_dirty, app->pds_dirty};
    for (int i = 0; i < 4; i++) {
        if (!dirty[i]) continue;
        char *p = util_path_join(root, srcs[i]);
        if (!in_list(&files, p)) strlist_push(&files, p);
        free(p);
    }
    if (app->src_stage) {
        StrList bf = src_stage_backup_files(app->src_stage);
        for (size_t i = 0; i < bf.n; i++)
            if (!in_list(&files, bf.v[i])) strlist_push(&files, bf.v[i]);
        strlist_free(&bf);
    }
    if (app_overrides_dirty(app)) {
        char *dir = move_catalog_override_dir(root);
        char *ov = move_catalog_override_path(dir, app->char_id);
        strlist_push(&files, ov);
        free(ov);
        free(dir);
    }
    return files;
}

/* ---- outside changes ---- */

/* "src/pl_bounce.c, src/pl_com.c" */
static char *joined(const StrList *rels)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < rels->n; i++) sb_printf(&sb, "%s%s", i ? ", " : "", rels->v[i]);
    return sb_take(&sb);
}

AppSettle app_baseline_settle(App *app, const StrList *also_written, StrList *conflicts)
{
    *conflicts = (StrList){0};
    StrList drift;
    if (!app_baseline_drift(app, &drift)) return APP_SETTLE_BROKEN;
    if (!drift.n) return APP_SETTLE_SAME;
    const char *root = app_baseline_root(app);
    StrList targets = app_save_targets(app, root), accept = {0};
    for (size_t i = 0; i < drift.n; i++) {
        char *p = util_path_join(root, drift.v[i]);
        bool written = in_list(&targets, p) || (also_written && in_list(also_written, p));
        free(p);
        strlist_push(written ? conflicts : &accept, drift.v[i]);
    }
    strlist_free(&targets);
    strlist_free(&drift);
    AppSettle result = APP_SETTLE_CONFLICT;
    if (!conflicts->n) { /* nothing the pending edits write changed: the outside changes are taken as they are */
        char *err = NULL;
        if (app_baseline_accept(app, &accept, &err)) {
            char *list = joined(&accept);
            char *msg = fmt("Accepted outside changes to %s (not touched by your edits).", list);
            app_set_status(app, msg);
            free(msg);
            free(list);
            result = APP_SETTLE_ACCEPTED;
        } else {
            char *msg = fmt("Could not take the outside changes: %s.", err ? err : "?");
            app_set_status(app, msg);
            free(msg);
            result = APP_SETTLE_BROKEN;
        }
        free(err);
    }
    strlist_free(&accept);
    return result;
}

/* ---- the refusal ---- */

enum { REFUSE_LINES = 6 };

/* the change kinds whose lines write the file rel (repo-relative); APP_CH_OTHER, which the list cannot place, always */
static void kinds_writing(const App *app, const char *rel, bool kinds[APP_CH_KINDS])
{
    memset(kinds, 0, APP_CH_KINDS * sizeof kinds[0]);
    kinds[APP_CH_OTHER] = true;
    char data[4][32], ov[64];
    snprintf(data[0], sizeof data[0], "data/char_%02x.c", (unsigned)app->char_id);
    snprintf(data[1], sizeof data[1], "data/frame_box%02x.c", (unsigned)app->char_id);
    snprintf(data[2], sizeof data[2], "data/hit_%02x.c", (unsigned)app->char_id);
    snprintf(data[3], sizeof data[3], "data/hit_dt%02x.c", (unsigned)app->char_id);
    snprintf(ov, sizeof ov, "tools/move_editor/move_overrides/char_%02x.json", (unsigned)app->char_id);
    bool is_data = util_startswith(rel, "ports/build-dist/disc/");
    for (int i = 0; i < 4; i++) is_data |= app_same_path(rel, data[i]);
    if (is_data) kinds[APP_CH_FRAME] = kinds[APP_CH_BOX] = kinds[APP_CH_BOX_SET] = kinds[APP_CH_HIT_ROW] = true;
    if (app_same_path(rel, "src/pl_bounce.c")) kinds[APP_CH_BOUNCE] = true;
    if (app_same_path(rel, "src/pl_com.c"))
        kinds[APP_CH_CANCEL] = kinds[APP_CH_RBEAT] = kinds[APP_CH_CHAINS] = kinds[APP_CH_FROM] = true;
    if (app_same_path(rel, "src/pl_pds.c")) kinds[APP_CH_PDS] = true;
    if (app_same_path(rel, "src/pl_act.c")) kinds[APP_CH_GAUGE] = true;
    if (app_same_path(rel, ov)) kinds[APP_CH_MOVELIST] = true;
    for (size_t i = 0; app->src_stage && i < app->src_stage->touched.n; i++)
        if (app_same_path(rel, app->src_stage->touched.v[i])) kinds[APP_CH_SOURCE] = true;
    const char *root = app_baseline_root(app);
    char *abs = root ? util_path_join(root, rel) : NULL;
    for (size_t i = 0; abs && i < app->edited_whiffs.n; i++) {
        const WhiffGaugeEntry *e = app->edited_whiffs.v[i].entry;
        if (e && e->file_path && app_same_path(e->file_path, abs)) kinds[APP_CH_WHIFF] = true;
    }
    free(abs);
}

bool app_baseline_refuse_save(App *app, const StrList *conflicts)
{
    bool kinds[APP_CH_KINDS] = {0};
    for (size_t i = 0; i < conflicts->n; i++) {
        bool k[APP_CH_KINDS];
        kinds_writing(app, conflicts->v[i], k);
        for (int j = 0; j < APP_CH_KINDS; j++) kinds[j] |= k[j];
    }
    const AppChangeVec *changes = app_changes(app);
    size_t total = changes->n, writing = 0;
    StrBuf lines;
    sb_init(&lines);
    for (size_t i = 0; i < changes->n; i++) {
        if (!kinds[changes->v[i].kind]) continue;
        if (writing++ < REFUSE_LINES) sb_printf(&lines, "\n%s", changes->v[i].line);
    }
    if (writing > REFUSE_LINES) sb_printf(&lines, "\nand %zu more", writing - REFUSE_LINES);
    char *files = joined(conflicts);
    bool several = conflicts->n > 1;
    StrBuf q;
    sb_init(&q);
    sb_printf(&q, "%s changed outside the editor after it was loaded or saved, and %s.%s\n\n", files,
              writing ? (several ? "your unsaved edits write them" : "your unsaved edits write it")
                      : (several ? "every Save writes them" : "every Save writes it"),
              lines.s);
    sb_puts(&q, "Nothing was saved: the editor does not write over a change made outside it.\n\n");
    char *lost = app_changes_summary(app, 12);
    sb_printf(&q, "Reload the character from the files and lose %s %zu unsaved change%s?%s%s\n\n",
              total == 1 ? "this" : "these", total, total == 1 ? "" : "s", *lost ? "\n\n" : "", lost);
    sb_puts(&q, "Yes: reload. No: keep editing; the edits stay unsaved, and their values can be copied out.");
    if (app->drafts_dir) /* the reload keeps a draft (app_drafts.c): only the changes of the files above are lost */
        sb_puts(&q, "\n\nThe unsaved changes of other files are kept in the draft and come back after the reload.");
    free(lost);
    bool reload = tkc_msg_yesno(app->tk, NULL, "Save refused", q.s);
    char *status = fmt("Save refused: %s changed outside the editor%s.", files,
                       reload ? "; reloading the character" : "; edits remain unsaved");
    app_set_status(app, status);
    free(status);
    sb_free(&q);
    sb_free(&lines);
    free(files);
    return reload;
}
