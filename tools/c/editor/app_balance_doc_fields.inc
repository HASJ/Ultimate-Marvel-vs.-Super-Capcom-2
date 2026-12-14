/* The fields of app_balance_doc.c, inside struct App (app.h): the switch of the balance document write and what the
 * Git Commit window reads of it. */
const char *var_balance_doc; /* "::mv::balance_doc": "Write changes to the balance document" (Build menu), "1" */
uint64_t balance_doc_pending; /* bit n: a Save wrote lines into character n's balance document since the last Git Commit
                               * that had it */
uint64_t balance_list_pending; /* bit n: a Save added character n's line to docs/balance/README.md since the last Git
                                * Commit that had the README */
const char *chk_balance_doc; /* its check box in the Movelist workspace, beside "Update movelist (.ml) on Save" */
