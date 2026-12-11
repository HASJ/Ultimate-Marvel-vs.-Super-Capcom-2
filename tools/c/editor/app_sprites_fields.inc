/* The fields of app_sprites.c, inside struct App (app.h): the Sprites workspace. The paths belong to the Tkc; each is
 * NULL until built and after its widget is destroyed. The order, the rows and the thumbnails are owned and go at
 * app_sprites_reset (a character switch) and app_sprites_free. */
    const char *spr_body;            /* the frame holding the grid and the preview */
    const char *spr_note;            /* the sentence shown in place of the grid (no archive, the shot view) */
    const char *spr_grid;            /* the grid's canvas */
    const char *spr_vbar;            /* its scrollbar */
    const char *spr_goto_var;        /* the "Go to number" entry's variable */
    const char *spr_goto_entry;      /* the "Go to number" entry */
    const char *spr_target_lbl;      /* the label naming the frame the picker sets */
    const char *spr_btn_use, *spr_btn_back; /* "Use for Frame" and "Back" */
    const char *spr_preview;         /* the preview's canvas */
    const char *spr_preview_lbl;     /* the line under the preview */
    const char *spr_frame_spin;      /* the frame form's Sprite spinbox (app_dock.c), the path Use for Frame takes */
    const char *spr_pick_btn;        /* the "..." button beside it (app_dock.c) */
    bool spr_built;                  /* the model below is the loaded character's */
    const void *spr_arc;             /* the archive the model was built from (a Save swaps it) */
    int64_t *spr_order;              /* the sprite numbers in the grid's order: the new ones first, then the rest */
    size_t spr_n;                    /* their count */
    size_t spr_n_new;                /* how many of them are new (from the recipe's base_sprites on) */
    int64_t spr_base;                /* base_sprites of data/sprites/char_XX.txt; -1: no recipe, or no new sprite */
    struct AppSprRow *spr_rows;      /* the grid's rows, top to bottom (app_sprites.c) */
    size_t spr_n_rows;
    int spr_cols;                    /* cells per row of the last layout */
    double spr_total_h;              /* the height of all rows */
    struct AppSprThumb *spr_thumbs;  /* the thumbnails kept, at most APP_SPRITES_THUMB_MAX (least recently drawn goes) */
    size_t spr_n_thumbs;
    uint64_t spr_stamp;              /* the clock of the thumbnails' use */
    int spr_thumb_pal, spr_thumb_form; /* the palette and form the thumbnails were made with */
    size_t spr_renders;              /* thumbnails made since the App was made (the tests) */
    size_t spr_renders_since_flush;  /* since the archive's decoded cells were last freed */
    int64_t spr_draw_first, spr_draw_last; /* the rows the last draw drew (-1: none) */
    TkcTimer *spr_after;             /* the draw after a scroll or a resize */
    int64_t spr_picked;              /* the sprite picked (one click); -1: none */
    TkcImage *spr_preview_img;       /* the preview's image */
    double spr_preview_scale;        /* the preview's zoom (dots to pixels) of the last draw; 0: nothing drawn */
    size_t spr_preview_boxes;        /* the boxes the last preview drew */
