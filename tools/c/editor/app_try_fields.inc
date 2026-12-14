/* The fields of app_try.c (Try This Move), inside struct App (app.h). The run itself uses app_jobs.c's measurement
 * slot (measure_queue, measure_thread, measure_pending, measure_cancel_file). Paths belong to the Tkc. */
    bool try_running;      /* a Try runs (app_jobs.c's measurement slot holds its job; the "Test" mutation is held) */
    char *try_out_dir;     /* the running Try's results folder (backups\move_editor\try\run_<pid>_<n>); owned */
    char *try_p2;          /* the running Try's --p2 ("2a,05,27"); owned; NULL: the game's default victim */
    char *try_run_key;     /* the editor key of the move the running Try measures; owned */
    char *try_run_name;    /* its name in the result line; owned */
    char *try_run_against; /* the victim's name in the result line; owned */
    unsigned try_run_serial;  /* try_serial when the running Try started */
    unsigned try_serial;      /* counts the data changes (an edit, an undo or redo, a Save, a load) */
    char *try_key;            /* the editor key of the move the shown tried rows belong to; owned; NULL: none */
    int try_char;             /* their character */
    GenMeasurements try_rows; /* the tried rows the Live grid's [M] row shows ("[M] unsaved data") */
    int try_victim;           /* the "Against" choice: a character id; 0 (Ryu, the game's default victim): no --p2 */
    const char *btn_try;          /* the Try This Move button beside the Live grid; NULL until the dock is built */
    const char *cb_try_against;   /* the "Against" drop-down */
    const char *var_try_against;  /* its text variable */
    const char *live_m_label;     /* the Live grid's [M] row label */
    const char *live_measured_label; /* the status line under the grid (var_live_measured): in the warning colour while live_outcome_diff */
    bool live_outcome_diff;       /* the measured outcome against an opponent in the air or lying down is not what the data gives */

