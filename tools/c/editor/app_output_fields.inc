/* The fields of app_output.c, inside struct App (app.h): the Output pane between the workspaces and the status bar, and
 * the day's log file. The widget paths belong to the Tkc; the rest is owned here and freed by app_output_free. */
    struct FoldGroup *output_fold; /* the pane: a fold group titled "Output"; NULL until app_build_output_pane */
    const char *output_notebook;   /* the pane's ttk::notebook: the "Output" tab, then the "Changes" tab (app_changes.c) */
    const char *output_text;       /* the read-only text of the "Output" tab */
    char *output_last;             /* the text appended last (any kind), as given; owned; NULL: none yet */
    StrList output_pending;        /* lines appended before the pane was built: the kind's letter, then the line */
    int output_max_lines;          /* lines the text keeps (the oldest go first); tests may lower it */
    char *output_log_dir;          /* the folder of the YYYY-MM-DD.log files; owned; NULL: no file is written */
