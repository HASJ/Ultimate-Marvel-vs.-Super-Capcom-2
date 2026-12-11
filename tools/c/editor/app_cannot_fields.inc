/* The fields of app_cannot.c, inside struct App (app.h): the status bar's way button, shown while a command that could
 * not act offers the way to make it work. The path belongs to the Tkc. */
    const char *cannot_btn;               /* the way button (ttk::button in the status bar); packed only while offered */
    void (*cannot_way)(struct App *app);  /* what pressing it does; NULL while it is not offered */
    void (*cannot_then)(struct App *app); /* the command run again after the way; NULL for none */
