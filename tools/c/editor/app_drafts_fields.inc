/* The fields of app_drafts.c (unsaved edits kept in a draft per character), inside struct App (app.h). */
    char *drafts_dir;        /* the drafts' folder (char_XX under it); owned; NULL: no draft is written or read */
    TkcTimer *draft_after;   /* the idle write APP_DRAFT_DELAY_MS after the last edit */
    int drafts_quiet;        /* a load or a restore runs: the status bar's refresh neither writes nor deletes a draft */
    bool drafts_discarding;  /* the next load's start deletes the shown character's draft instead of writing it */
    char *draft_from;        /* "2026-12-11 14:02" of the draft the unsaved state came from; owned; NULL: none */
    int draft_from_char;     /* its character */
    char *draft_from_line;   /* "from a draft of 14:02" (app_drafts_from_text); owned */
    char *draft_error;       /* the last write failure reported, so it is reported once; owned */
