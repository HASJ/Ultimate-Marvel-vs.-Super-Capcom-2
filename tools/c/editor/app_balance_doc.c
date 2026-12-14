/* app_balance_doc: Save writes the changes it saves into the character's balance document (docs/balance/,
 * lib/balance_doc.c), as done items under the character's moves, while "Write changes to the balance document" (the
 * Build menu, var_balance_doc, remembered in the state file, on by default) is on.
 *
 * Before the Save runs, app_balance_doc_changes turns the Changes list's records (the ones Save prints and keeps for the
 * commit, app_changes_records) into the document's items: each under the move of the move tree its change belongs to
 * (app_changes_move_of: the move that plays its state, else the first move with its attack row; none: "General"),
 * named by the move's input and name, in the list's words without the part of the place the move already says ("5HK,
 * frame 3: Duration (ctr) 4 to 5" is "frame 3: Duration (ctr) 4 to 5" under "- 5HK"; "attack row 0x12 (5HK): Damage
 * on Hit 30 to 26" is "Damage on Hit 30 to 26", with "attack row 0x12: " kept when the move has more than one attack
 * row). After the Save has written its files, app_balance_doc_write puts them into the character's file in its
 * company's folder, <game root>/docs/balance/capcom/ or /marvel/ (the file and the folder made when missing), and adds
 * the line "Balance document: N lines under <heading>" to the Output pane. A document that cannot be written (no
 * docs/balance/ folder, read-only) fails nothing:
 * the error is reported once (app_report_error) and the lines not written go to the Output pane. The editor's undo
 * does not reach past a Save, so the document write has none; Revert and a restore from backup leave the document as
 * it is. app->balance_doc_pending tells the Git Commit window which characters' documents hold lines this editor wrote
 * since their last commit.
 *
 * A Save that makes a character's file also adds the character's line to the list in docs/balance/README.md, under its
 * side (balance_doc_list_add), and the "Balance document:" line says so, or why the list was left as it was; that never
 * fails the Save either. app->balance_list_pending tells the Git Commit window which characters' lines it added. */
#include "app.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"

static const char *nz(const char *s)
{
    return s ? s : "";
}

/* the number of attack rows the move's entry lists */
static size_t hit_items(const SgEntry *e)
{
    size_t n = 0;
    for (size_t i = 0; i < e->items.n; i++) n += !strcmp(e->items.v[i]->kind, "hit");
    return n;
}

/* the part of the place the move does not say (malloc'ed; "" for none) */
static char *sub_place(const SgEntry *e, const char *place)
{
    if (!e) return util_xstrdup(place);
    if (util_startswith(place, "attack row 0x")) {
        if (hit_items(e) < 2) return util_xstrdup("");
        const char *paren = strstr(place, " (");
        return paren ? util_xstrndup(place, (size_t)(paren - place)) : util_xstrdup(place);
    }
    const char *name = nz(e->name);
    size_t n = strlen(name);
    if (n && !strncmp(place, name, n) && (!place[n] || place[n] == ',')) {
        const char *rest = place + n;
        if (*rest == ',') rest++;
        while (*rest == ' ') rest++;
        return util_xstrdup(rest);
    }
    return util_xstrdup(place);
}

/* the list's line after its place */
static const char *what_of(const char *line, const char *place)
{
    size_t n = strlen(place);
    if (n && !strncmp(line, place, n)) {
        line += n;
        if (*line == ':') line++;
        while (*line == ' ') line++;
    }
    return line;
}

BalanceChangeVec app_balance_doc_changes(App *app, const StrList *records)
{
    BalanceChangeVec out = {0};
    if (!app || !records || !records->n || !app->var_balance_doc || !tkc_var_get_bool(app->tk, app->var_balance_doc))
        return out;
    const AppChangeVec *v = app_changes(app);
    for (size_t i = 0; i < records->n && i < v->n; i++) {
        char *f[5];
        if (!app_changes_record_fields(records->v[i], f)) continue;
        const SgEntry *e = app_changes_move_of(app, &v->v[i]);
        const char *input = e ? (e->input && *e->input ? e->input : e->name) : NULL;
        char *sub = sub_place(e, f[0]);
        BalanceChange c;
        balance_change_init(&c, input, e ? e->name : NULL, sub, f[1], f[2], f[3], what_of(f[4], f[0]));
        VEC_PUSH(&out, c);
        free(sub);
        for (int k = 0; k < 5; k++) free(f[k]);
    }
    return out;
}

/* The list line of the file just made for the character, and what the Output line says of it. The line links the
 * file by its path inside the README's folder ("capcom/ryu.md"). */
static void list_new_file(App *app, const char *root, const ConstChar *ch, StrBuf *sb)
{
    char *rel = balance_doc_rel_path(root, ch->name);
    const size_t dir_len = strlen(BALANCE_DOC_DIR "/");
    const char *file = strncmp(rel, BALANCE_DOC_DIR "/", dir_len) ? rel : rel + dir_len;
    const char *side = ch->side == CONST_SIDE_MARVEL ? "Marvel" : "Capcom";
    BalanceList added = balance_doc_list_add(root, ch->name, file);
    free(rel);
    switch (added) {
    case BALANCE_LIST_ADDED:
        sb_printf(sb, "; added to the list in " BALANCE_DOC_LIST " under %s", side);
        app->balance_list_pending |= UINT64_C(1) << app->char_id;
        break;
    case BALANCE_LIST_THERE:
        sb_puts(sb, "; " BALANCE_DOC_LIST " already lists it");
        break;
    case BALANCE_LIST_NO_README:
        sb_puts(sb, "; not listed: " BALANCE_DOC_LIST " is missing");
        break;
    case BALANCE_LIST_NO_GROUP:
        sb_printf(sb, "; not listed: " BALANCE_DOC_LIST " has no group for it (%s)",
                  ch->side == CONST_SIDE_NONE ? "no side" : side);
        break;
    case BALANCE_LIST_NOT_WRITTEN:
        sb_puts(sb, "; not listed: " BALANCE_DOC_LIST " cannot be written");
        break;
    }
}

void app_balance_doc_write(App *app, const char *root, const BalanceChangeVec *changes)
{
    if (!app || !changes || !changes->n) return;
    const ConstChar *ch = constants_char_by_id(app->char_id);
    char *path = balance_doc_path(root, ch ? ch->name : "");
    BalanceResult r;
    char *err = NULL;
    StrBuf sb;
    sb_init(&sb);
    if (balance_doc_update_file(path, ch ? ch->name : "", changes->v, changes->n, &r, &err)) {
        sb_printf(&sb, "Balance document: %zu line%s under %s", r.written, r.written == 1 ? "" : "s", r.heading);
        if (r.removed) sb_printf(&sb, "; %zu removed", r.removed);
        if (r.new_file && ch) list_new_file(app, root, ch, &sb);
        app_output_append(app, APP_OUT_STATUS, sb.s);
        if (r.written || r.removed) app->balance_doc_pending |= UINT64_C(1) << app->char_id;
        balance_result_free(&r);
    } else {
        app_report_error(app, "Saved, but the balance document was not written. %s", nz(err));
        sb_printf(&sb, "Balance document: %zu line%s not written:", changes->n, changes->n == 1 ? "" : "s");
        for (size_t i = 0; i < changes->n; i++) {
            const BalanceChange *c = &changes->v[i];
            sb_printf(&sb, "\n%s%s%s%s: %s", c->input ? c->input : "General", c->name ? " (" : "", nz(c->name),
                      c->name ? ")" : "", c->text);
        }
        app_output_append(app, APP_OUT_STATUS, sb.s);
    }
    sb_free(&sb);
    free(err);
    free(path);
}

char *app_balance_doc_rel_path(const App *app)
{
    const ConstChar *ch = constants_char_by_id(app->char_id);
    return balance_doc_rel_path(app->repo_root, ch ? ch->name : "");
}
