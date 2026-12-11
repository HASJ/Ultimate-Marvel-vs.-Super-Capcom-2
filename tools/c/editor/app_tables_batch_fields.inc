/* The fields of app_tables_batch.c, inside struct App (app.h): the open Scale Column or Paste Row Values window, the
 * values Copy Row Values remembered, and the attack rows table's right-click menu. */
    AppBatchDialog *batch_dialog;       /* the open window; NULL. It frees itself with its window. */
    const char *attack_menu;            /* the attack rows' right-click menu; NULL until built */
    const char *btn_attack_scale, *btn_attack_copy, *btn_attack_paste; /* the Tables workspace's buttons */
    bool batch_copied;                  /* Copy Row Values remembered a row */
    int batch_copy_char;                /* its character */
    int64_t batch_copy_row;             /* its attack row */
    int64_t batch_copy_values[APP_BATCH_MAX_FIELDS]; /* app_attack_value of each column of the row */
    char *batch_copy_texts[APP_BATCH_MAX_FIELDS];    /* app_attack_value_text of each column; owned */
    bool batch_copy_has_bounce;         /* the row had a bounce rule: batch_copy_bounce (its comment NULL) */
    BounceRule batch_copy_bounce;
