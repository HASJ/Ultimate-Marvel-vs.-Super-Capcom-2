/* The fields of app_jobs.c (stage 6), inside struct App (app.h): Measure & Update Movelist and Rebuild EXE,
 * app.py:5091-5224 (and its part of 1064-1094). The jobs' state of __init__ (measure_thread, measure_queue,
 * measure_pending, measure_char, rebuild_thread, rebuild_queue, rebuild_pending, bg_t0) is in app_vars_fields.inc. */
    TkcTimer *measure_after_id; /* the 200 ms poll of the measurement; NULL: none */
    TkcTimer *rebuild_after_id; /* the 250 ms poll of the rebuild; NULL: none */
    /* Test in Game's temporary build (app_test_game.c starts it, app_jobs.c runs it): its poll, queue, thread, and
     * the busy flag that stays set until a poll has taken the result */
    TkcTimer *testbuild_after_id;
    struct AppTestBuildQueue *testbuild_queue;
    struct AppTestBuildThread *testbuild_thread;
    bool testbuild_pending;
    /* Push Edits to Game's job (app_test_game.c composes it, app_jobs.c runs it): its poll, queue and thread */
    TkcTimer *push_after_id;
    struct AppPushQueue *push_queue; /* not NULL while a push runs */
    struct AppPushThread *push_thread;
    const char *btn_job_cancel; /* the status bar's Cancel, packed beside the progress bar while a job runs */
    bool job_cancel_off;        /* Cancel is disabled for the running job (installing, writing results, asked) */
    char *measure_cancel_file;  /* the running measurement's cancel file (Cancel creates it); owned; NULL: none */
    char *measure_last;         /* _measure_last: the newest progress line, stripped, cut to 140; owned; NULL: none */
    StrList measure_moves;      /* the move ids of the measurement being started or running; empty: whole character */
    char *measure_what;         /* its name in the result lines (a move's name); owned; NULL: the whole character */
    /* Save, Rebuild & Measure (app_jobs.c): the step that runs (0: no chain; Save, Rebuild, Measure), and what is done */
    int chain_step;
    bool chain_saved;
    char *chain_rebuild_time; /* "m:ss" of a rebuild the chain ran; owned; NULL: none */
    const char *rebuild_cmake;  /* borrowed test override of the cmake program (NULL: "cmake"); copied at each start */
    /* borrowed test path: the root whose ports/build-dist, ports/build and src the jobs and Test in Game use (the
     * installed EXE, the measured page, the build, the patched data, the staged sources); NULL: repo_root */
    const char *game_root;
