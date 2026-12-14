/* The fields of app_test_game.c (stage 6), inside struct App (app.h): Test in Game, app.py:5392-5557. The state of
 * __init__ (test_proc, test_backup, test_ml_backup) is in app_vars_fields.inc; game_root, the root of the files it
 * patches, builds and launches, is in app_jobs_fields.inc. */
    TkcTimer *test_after_id;      /* the 250 ms poll of the test game; NULL: none */
    bool test_preparing;         /* prevent modal/idle reentry during preparation, its build job included */
    struct AppTestPrep *test_prep; /* the preparation waiting for its build job (app_jobs.c); NULL: none */
    StrList test_built_edits;    /* the compile-needing edits the test game was built with (compile_edits) */
    const char *test_temp_parent; /* borrowed test path: the folder of the mvc2_test_ folders; NULL: the system's */
    /* the launch of the test game; NULL: proc_spawn (the tests give a fake) */
    bool (*test_spawn)(const char *const *argv, size_t argc, const ProcSpawnOptions *opt, ProcChild *child, char **err,
                       unsigned long *winerr);
