/* app_balance_doc.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_BALANCE_DOC_H
#define MVC2EDITOR_APP_BALANCE_DOC_H

#ifndef MVC2EDITOR_APP_H
#error "app_balance_doc.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_balance_doc.c: Save writes its changes into the balance document ---- */

/* The document's items for the records Save is about to write (app_changes_records, in the order of app_changes),
 * while the switch is on; empty when it is off. Call before the Save: the list is the unsaved one. */
BalanceChangeVec app_balance_doc_changes(App *app, const StrList *records);
/* After a successful Save: the items into the character's file under <root>/BALANCE_DOC_DIR, and "Balance document: N
 * lines under <heading>" to the Output pane; a failure is reported once and the lines not written go to the Output pane.
 * Never fails the Save. */
void app_balance_doc_write(App *app, const char *root, const BalanceChangeVec *changes);
/* the loaded character's document under repo_root, forward slashes (balance_doc_rel_path); malloc'ed */
char *app_balance_doc_rel_path(const App *app);
/* The look of the marked move tree rows (tag "changed": the theme's info colour, bold); the theme change calls it. */
void app_changes_apply_theme(App *app);
void app_changes_free(App *app);

#endif
