/* The fields of app_movelist.c (stage 5), inside struct App (app.h): the Movelist workspace and the override panel,
 * app.py:1920-1929, 1950-2018, 4771-4934. ov_vars, ov_flags, ov_widgets and ov_loading live in app_vars_fields.inc.
 * The paths and variable names belong to the Tkc; each is NULL until built and after its page is destroyed. */
    const char *btn_measure;      /* the Measure & Update Movelist button (a path of the Tkc); NULL until it is built */
    const char *btn_measure_whole; /* the Whole Character button beside it (Measure Whole Character) */
    const char *btn_measure_chain; /* the Save, Rebuild & Measure button beside them */
    const char *chk_update_ml;    /* "Update movelist (.ml) on Save" checkbutton */
    const char *txt_traits;       /* the Traits tk::text */
    MovelistTable *ml_table;      /* owned by its widget (freed on its <Destroy>) */
    const char *var_ov_title;     /* "::mv::ov_title" */
    const char *var_ov_note;      /* "::mv::ov_note" */
    AppField *ov_entry_fields[4]; /* the _wire_field of name, properties, input and setup (owned by their widgets) */
    struct AppOvCtx {             /* the lambda f=field of a field entry or a flag: the apply callbacks' ctx */
        struct App *app;
        const char *field;        /* a string literal */
    } ov_ctx[7];
