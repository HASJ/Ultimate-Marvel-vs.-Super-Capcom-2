/* The fields of app_group_edit.c, inside struct App (app.h): the switch of the group edit and the state of a canvas drag
 * that edits the selected frames together. */
    const char *var_group_edit; /* "Edit selected frames together" (a Tk boolean; app_vars.c makes it, default 1) */
    bool group_drag;            /* the drag under way edits group_drag_targets (from its first motion to the release) */
    AppGroupTargets group_drag_targets; /* owned; freed at the release and by app_group_edit_free */
