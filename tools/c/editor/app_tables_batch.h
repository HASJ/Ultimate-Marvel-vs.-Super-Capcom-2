/* app_tables_batch.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_TABLES_BATCH_H
#define MVC2EDITOR_APP_TABLES_BATCH_H

#ifndef MVC2EDITOR_APP_H
#error "app_tables_batch.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_tables_batch.c: Scale Column, Copy and Paste Row Values on the selected attack rows (Tables, stage 2) ---- */

/* The buttons "Scale Column...", "Copy Row Values" and "Paste Row Values..." packed into the attack rows' bar. */
void app_build_attack_batch_buttons(App *app, const char *bar);
/* The attack rows' right-click menu (Scale Column..., Copy Row Values, Paste Row Values..., Go to Move), bound on the
 * table's view: a right click selects as movelist_table_point does, then posts it. */
void app_build_attack_batch_menu(App *app);
/* Scale Column...: the window for the selected rows (the caller checked there are some): the column (the number
 * columns; the column last clicked preselected), "Scale by" a percent (-100 to +1000, an optional sign and decimals;
 * rounded to the nearest whole number, halves away from zero; a row at 0 stays 0) or "Set to" a whole number, and a
 * preview of every row's old and new value (an unchanged row greyed, one out of the form's range in the error colour).
 * Apply is disabled while the input is not a number, nothing changes or any row is out of range (the window names the
 * rows and the range); it writes the changed rows as one undo step ("scale Damage on Hit by -10% on 12 rows", "set
 * Hitstop to 12 on 3 rows") through app_attack_rows_write, says what it did in the status line and closes. */
void app_attack_scale_open(App *app);
/* Copy Row Values: the selected row's values of every number and choice column (and its bounce rule) are remembered
 * with the character; the status line says so. The row's name and note are not. */
void app_attack_copy_row(App *app);
/* Paste Row Values...: the window for the selected rows (the caller checked a copy of this character exists and rows
 * are selected): a check button per field (the numbers ticked, the choices not), and per row what would change.
 * Apply writes it as one undo step ("paste row 0x12 onto 3 rows"); refused when the character changed since. */
void app_attack_paste_open(App *app);
/* Apply of the open window, as its button (false: refused or nothing open; the window says why). */
bool app_attack_batch_apply(App *app);
void app_attack_batch_close(App *app); /* closes the open window, if any */
void app_tables_batch_free(App *app);

#endif
