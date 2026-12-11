/* The fields of app_changes.c, inside struct App (app.h): the cached list of unsaved changes and the views that show
 * it. The list is owned here and freed by app_changes_free; the widget paths belong to the Tkc. */
    AppChangeVec changes;     /* the list as last computed; valid while changes_valid */
    bool changes_valid;       /* false: app_changes computes the list again */
    TkcTimer *changes_after;  /* the pending refresh of the views (150 ms after the last invalidation); NULL: none */
    const char *changes_tab;  /* the "Changes" tab of the Output pane's notebook; NULL until app_build_changes_tab */
    const char *changes_view; /* its ttk::treeview: one row "c<i>" per line of the list, its text the line */
    bool changes_closed;      /* app_changes_free has run: nothing is scheduled any more */
    IntVec changes_states;    /* the states the list touches, (group, anim) pairs, computed with the list */
    IntVec changes_rows;      /* the attack rows the list touches, computed with the list */
    bool changes_marker_set;  /* the move tree has the marker (tag "changed") */
    const char *var_show_saved; /* "::mv::show_saved": the "Saved" switch of the canvas (ghosts of the saved boxes), "1" */
    size_t changes_ghosts;      /* the ghost boxes the last redraw drew (for the tests) */
    char *changes_dir;          /* the folder of the char_XX.txt files of saved changes; owned; NULL: none is written */
