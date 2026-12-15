/* The fields of app_canvas.c (stage 4), inside struct App (app.h): the sprite and hitbox canvas, app.py:1324-1385,
 * 3388-3769 (and key_actions.py:359-387). */

    const char *canvas; /* the canvas (app.py:1370); NULL until stage 4 builds it. Declared by Task 3.4 because
                         * stage 3's key dispatcher reads it (the canvas pane and its scoped keys) */
    bool view_auto;     /* the view follows the area: set by app_center_canvas, ended by a pan by hand */
    int64_t view_w, view_h;  /* the canvas size the view was last centred on; 0 while it waits for a real one */
    double view_sx, view_sy; /* the dot scales it was last centred on */
    bool view_measured;      /* that centring had a sprite to measure */
    /* box picking: a press on the box that was already selected, with more boxes under the pointer, takes the next of
     * them on a release without a drag (app_on_canvas_lrelease) */
    bool pick_cycle;          /* the press was such a press */
    bool drag_past_slop;      /* the pointer went more than 3 pixels from the press: the drag moves the box */
    double pick_px[2];        /* where the press was */
    /* the hover readout, a text item tagged "readout" in the canvas's top-left corner (app_on_canvas_hover) */
    bool readout_on;          /* the pointer is over the canvas */
    double readout_px[2];     /* where it is, in canvas pixels */
    int wheel_rest;           /* wheel %D not yet a whole notch (120): finer wheels add up to a zoom step */
    /* app_defer_redraws: while set, app_redraw_canvas and app_refresh_projectiles only note that they are owed */
    bool redraws_deferred;
    bool canvas_owed, proj_owed, proj_owed_force;
