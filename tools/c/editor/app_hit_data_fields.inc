/* The fields of app_hit_data.c (stage 4), inside struct App (app.h): the HitData fields, app.py:3968-4250. Filled by
 * its stage 4 task. */
    /* "Against an Airborne Opponent" and "Against a Grounded Opponent": the hit row their Version choices were last
     * picked for (a choice is kept while the same row stays on show), and each block's widgets that are disabled while
     * the version has no values of its own */
    int64_t air_pick_char, air_pick_row;
    bool air_picked;
    const char *air_widgets[5];
    const char *ground_widgets[5];
    /* "Also Decided Outside This Hit Row": the findings of lib/hit_audit.h, read from the game's source the first
     * time a hit row is shown and kept for the run */
    struct HitAudit *hit_audit;
    /* the tip of the canvas's own airborne launch arrow, which a drag moves (app_canvas.c) */
    bool air_tip_on;
    double air_tip_px[2], air_start_px[2];
