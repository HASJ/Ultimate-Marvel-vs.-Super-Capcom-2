/* app_gauge.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_GAUGE_H
#define MVC2EDITOR_APP_GAUGE_H

#ifndef MVC2EDITOR_APP_H
#error "app_gauge.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_gauge.c, stage 5: the Tables workspace (app.py:1931-2019) and its attack rows ---- */

void app_build_gauge_workspace(App *app, const char *page);
/* Fills the attack rows table from the loaded character (nothing while one of its cells is being edited). */
void app_refresh_attack_table(App *app);
/* Go to Move (the button and Ctrl+Enter): the Move workspace with the tree's hit row of the attack row selected in the
 * Tables workspace (its first move, as Ctrl+P goes to it). Nothing but a status line when another workspace is shown,
 * no row is selected or no move uses the row. */
void app_attack_goto_move(App *app);
bool app_attack_row_goto_move(App *app, int64_t atck_no); /* false: no move uses it, or it is not in the tree */
/* One user of an attack row: a move tree entry with a hit row of it (entry and item; mv and vkey its catalog move and
 * version when the entry is an editor or catalog move; a catalog move's entry gives one user per version with a hit of
 * the row, all with the same entry and item; vkey NULL: the entry is no one version), or a catalog move and version
 * with a hit of the row that no such entry is (entry and item NULL: nowhere to go). label: the entry's name, with the
 * version for a catalog move's entry, or the move and version with ", not in the move tree"; owned. */
typedef struct {
    const SgEntry *entry;
    const SgItem *item;
    const McMove *mv;
    const char *vkey;
    char *label;
} AppRowUser;
typedef VEC(AppRowUser) AppRowUsers;
/* Every user of the attack row of the loaded character: the tree's entries in tree order (each once), then the catalog
 * moves and versions the tree does not list, in catalog order. Empty for a row out of range. The Used by column, Go to
 * Move and the hit form's Attack pick (app_select_atck_no) take its first element. */
AppRowUsers app_attack_row_users(const App *app, int64_t atck_no);
void app_attack_row_users_free(AppRowUsers *u);
/* A "Used by (N)" ttk::menubutton for the Tables workspace's selected row (form false) or the hit form's row (form
 * true): its menu, filled as it is posted, lists every user; an entry shows that user in the Move workspace with its hit
 * row selected. The caller packs it. */
const char *app_used_by_button(App *app, const char *parent, bool form);
void app_used_by_update(App *app); /* both buttons' "Used by (N)" for their rows */
/* app_apply_normal_whiff_table is app_cancel.c's (stage 4); app_gauge.c calls it. */
void app_gauge_free(App *app);
/* The attack rows table's columns, as the batch commands (app_tables_batch.c) read them: a number column is one of the
 * hit form's number fields with the form's range, a choice column one of its choices (Guard, Strength, Element,
 * Reaction Type, Bounce Property), the rest text (Row, Name, Used by). */
typedef enum { APP_ATTACK_TEXT, APP_ATTACK_NUMBER, APP_ATTACK_CHOICE } AppAttackKind;
typedef struct {
    const char *id, *heading;
    AppAttackKind kind;
    int lo, hi; /* a number column: the form's range */
} AppAttackColumn;
size_t app_attack_column_count(void);
const AppAttackColumn *app_attack_column(size_t c); /* NULL past the count */
size_t app_attack_column_index(const char *id);     /* SIZE_MAX when no column has the id */
/* The value of a cell: a number column's number as the form shows it; a choice's value (the guard bits, the strength
 * level, the element, the reaction type, the bounce rule's property); 0 for a text column or a row out of range. */
int64_t app_attack_value(const App *app, int64_t row, size_t c);
char *app_attack_value_text(const App *app, int64_t row, size_t c); /* what the cell shows; malloc'ed */
/* One value of a batch write. The Bounce Property column copies a whole bounce rule: bounce is the rule whose
 * property, two switches and height the row gets (NULL or property 0: the row has no rule). */
typedef struct {
    int64_t row;
    size_t column;
    int64_t value;
    const BounceRule *bounce;
} AppAttackWrite;
/* Writes every value, or none: each is checked first (the row exists, the column is a number or a choice, a number is
 * inside the form's range, a choice is one of its values). Refused: -1, nothing changed, the reason in the status line
 * and in why (may be NULL; the out-of-range values named with their rows: "Damage on Hit: 300 on row 0x03 is outside 0
 * to 255; nothing was changed."). Otherwise the number of rows whose data change; when that is not 0 the writes are one
 * undo step named step, the data are dirty (the bounce rules' too when one changed), the table and the hit form show
 * the new values and the Changes list follows. Bits outside a field (Throw Invuln's 0x3F, Knockback Power's 0x0F, On
 * Hit Base's 0x3F) keep their values, as in the form. */
int app_attack_rows_write(App *app, const AppAttackWrite *w, size_t n, const char *step, StrBuf *why);

#endif
