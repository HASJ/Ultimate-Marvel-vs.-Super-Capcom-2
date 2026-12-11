/* The fields of app_gauge.c (stage 5), inside struct App (app.h): the Tables workspace (app.py:1931-1948, and the
 * attack rows).
 * atck_gauge_tbl, var_whiff_normal, n_whiff_normal and normal_whiff_dirty live in app_vars_fields.inc. The paths belong
 * to the Tkc; each is NULL until built and after the frame is destroyed. */
    const char *gauge_frame;       /* the outer ttk::labelframe */
    const char *gauge_spins[4];    /* the L, M, H and Ex ttk::spinbox; NULL past n_whiff_normal */
    const char *btn_apply_normals; /* the "Apply Normals" ttk::button */
    const char *attack_box;        /* the "Attack rows" ttk::labelframe */
    MovelistTable *attack_table;   /* its table, one row per attack row; NULL until built and after the box is destroyed */
    const char *btn_goto_move;     /* its "Go to Move" ttk::button */
