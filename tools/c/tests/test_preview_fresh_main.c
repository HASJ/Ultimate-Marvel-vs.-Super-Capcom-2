#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "code_timing.h"
#include "move_catalog_src.h"
#include "routine_run_float.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_preview_fresh_main(void);

/* In two parts (test.h), by character: a step that loads a character (each character of a loop over characters, each
 * test that previews a character's rows) runs in the part fm_char_part gives that character, so a character is loaded
 * by one part only (fm_cache) and its steps run there in the suite's order. A test that loads no character takes the
 * next step in turn (fm_mine), every part numbering those alike. fm_ran marks the characters this part ran, whose
 * expected rows it checks. */
TEST_SUITE_PARTS(2)

static size_t fm_item;
static bool fm_ran[0x40];

static bool fm_mine(void)
{
    return test_part_has(fm_item++);
}

/* The part of each character: 1 for the characters listed, 0 for the rest. The two parts are balanced by the time each
 * character's steps take in one process (its load, which is most of it, and its previews), heaviest first to the
 * lighter part. Gambit (28) and SonSon (14) share test_corner_screen_edge_rows, Anakaris (04) and
 * Spider-Man (0c) share test_camera_routes, so each pair is in one part. */
static const unsigned char fm_char_part[0x40] = {
    [0x03] = 1, [0x04] = 1, [0x06] = 1, [0x07] = 1, [0x0b] = 1, [0x0c] = 1, [0x0e] = 1, [0x0f] = 1, [0x11] = 1,
    [0x17] = 1, [0x1b] = 1, [0x1c] = 1, [0x1f] = 1, [0x21] = 1, [0x22] = 1, [0x26] = 1, [0x27] = 1, [0x29] = 1,
    [0x2c] = 1, [0x2e] = 1, [0x31] = 1, [0x32] = 1, [0x36] = 1, [0x37] = 1, [0x39] = 1, [0x3a] = 1,
};

/* Whether the steps of character id belong to this part. */
static bool fm_mine_char(int id)
{
    return id >= 0 && id < 0x40 && test_part_has(fm_char_part[id]);
}

static const struct {
    int id;
    const char *category, *label;
    int ticks, spans, group;
    struct { int anim, tick; } path[7];
    size_t path_n;
} inventory_routes[] = {
    {0x1c,"Hypers","Rush Drill",342,12,22,{{7,0},{8,96},{34,276},{15,313}},4},
    {0x1d,"Hypers","Rush Drill",358,21,22,{{7,0},{8,112},{34,292},{15,329}},4},
    {0x1c,"Hypers","Beat Plane",324,8,22,{{17,0},{18,91},{33,271},{26,308}},4},
    {0x1d,"Hypers","Beat Plane",345,15,22,{{17,0},{18,112},{33,292},{26,329}},4},
    {0x2b,"Hypers","Hyper Birdie",276,11,22,{{9,0},{10,264}},2},
    {0x2d,"Specials","Mystic Smash (LK)",61,18,21,{{3,0},{6,3},{9,7},{11,37}},4},
    {0x2d,"Specials","Mystic Smash (HK)",106,29,21,{{3,0},{6,3},{9,7},{5,31},{7,45},{9,49},{11,82}},7},
    {0x2d,"Assists","Mystic Smash",72,20,21,{{3,0},{6,3},{9,7},{5,29},{11,48}},5},
    {0x3a,"Hypers","King Kobun",783,102,22,{{5,0},{11,701}},2},
    {0x0f,"Hypers","Electric Cage",162,28,22,{{2,0},{4,134}},2},
    {0x20,"Hypers","Please Help Me",121,19,22,{{4,0}},1},
    {0x26,"Hypers","Psycho Explosion",136,11,22,{{0,0}},1},
    {0x26,"Hypers","Psycho Crusher",139,31,21,{{21,0},{40,28},{22,79},{23,109}},4},
    {0x14,"Hypers","Pow (ride the effect)",206,31,22,{{5,0}},1},
    {0x34,"Specials","Rocket Punch (LP)",67,36,21,{{0,0},{1,43}},2},
    {0x34,"Specials","Rocket Punch (HP)",64,35,21,{{0,0},{1,40}},2},
    {0x34,"Assists","Rocket Punch (L)",67,36,21,{{0,0},{1,43}},2},
    {0x15,"Hypers","Shokubutsu no Okite",156,9,22,{{3,0},{4,140}},2},
    {0x30,"Assists","Burrowing Coil (L)",48,14,21,{{61,0},{62,40}},2},
    {0x17,"Hypers","Time Flip",106,20,22,{{6,0}},1},
    /* shl14_01.c: the staff head's own fall and landing run for real; the master holds no hit stop (s_pl14.c:1657-1679) */
    {0x14,"Hypers","Tenchi Tsuukan",154,12,22,{{0,0},{1,1}},2},
    /* s_pl2f.c:1019-1043: raimei_move runs shl2f_02_start's 24 works (shl2f_02.c:66-91); the master reads none of them */
    {0x2f,"Hypers","Raimeiken",192,43,21,{{4,0},{5,174}},2},
    /* s_pl14.c: installed giant input edges, return to the giant's stand, and the timed En'Ou install. */
    {0x14,"Specials","Giant LP (downward punch)",37,7,22,{{32,0}},1},
    {0x14,"Specials","Giant HP (uppercut)",33,8,22,{{52,0}},1},
    {0x14,"Specials","Giant Rush (K)",104,36,22,{{33,0},{41,8},{37,72}},3},
    {0x14,"Hypers","En'Ou (giant monkey)",300,9,22,{{54,0},{63,67},{67,285},{61,286}},4},
    /* shl28_00.c: the shower's real master flag controls the Royal Flush transition; t9_stay cuts the fighter's hold
     * to cg_ctr 8 (src/shl28_00.c:926-928), so the move is the round-start x run's 215 (move_preview.c, anchor_shots). */
    {0x28,"Hypers","Royal Flush",215,47,22,{{0,0},{1,147}},2},
};

/* These guards give routine_run_run their own functions. The reader keys trees by
 * address, so release its references before a later source can reuse the storage
 * (e.g. raimei_move at the former address of sp_pow). */
static void free_guard_source(McSrc *src)
{
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
}

static void test_inventory_context_guards(void)
{
    static const struct {
        int id, sp_type, level;
        const char *entry, *assist_init;
        int personal;
        bool held;
    } cases[] = {
        {0x1c,4,0,"sp_drill",NULL,0,true},
        {0x1d,4,0,"sp_drill",NULL,0,true},
        {0x1c,5,0,"sp_beat",NULL,0,true},
        {0x1d,5,0,"sp_beat",NULL,0,true},
        {0x2b,1,0,"sp_birdie",NULL,0,false},
        {0x2d,0,0,"pl2d_sp_atck",NULL,0,false},
        {0x2d,0,1,"pl2d_sp_atck",NULL,0,false},
        {0x2d,1,2,"pl2d_sp_atck","pl2d_sp_assist",2,false},
        {0x3a,6,0,"sp_king",NULL,0,false},
        {0x0f,3,1,"sp_cage",NULL,0,false},
        {0x20,6,1,"help_main",NULL,0,false},
        {0x26,14,1,"sp_explosion",NULL,0,false},
        /* the rows recovered from typed tables, matrices and pointers: only their own entries and no assist */
        {0x0a,0,0,"sp_dive",NULL,0,false},
        {0x0a,0,0,"sp_shungoku","pl0a_sp_assist",0,false},
        {0x14,0,0,"sp_enou",NULL,0,false},
        {0x14,0,0,"sp_pow","pl14_sp_assist",0,false},
        {0x14,0,0,"sp_tenchi","pl14_sp_assist",0,false},
        {0x24,0,0,"sp_killerbee",NULL,0,false},
        {0x26,0,0,"sp_field",NULL,0,false},
        {0x26,0,0,"sp_crusher","pl26_sp_assist",0,false},
        {0x34,1,0,"sp_rocket",NULL,0,false},
        {0x34,0,2,"sp_rocket",NULL,0,false},
        {0x34,0,0,"pl34_sp_atck","pl34_sp_assist",1,false},
        {0x15,4,1,"sp_okite",NULL,0,false},
        {0x17,0,1,"sp_timeflip",NULL,0,false},
        {0x30,9,0,"pl30_sp_atck","pl30_sp_assist",1,false},
        /* the Wolverine (39) command drill needs its own preview_drill_cmd flag, which these cases leave off */
        {0x39,1,0,"pl39_sp_atck",NULL,0,false},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        char file[32];
        snprintf(file,sizeof file,"src/s_pl%02x.c",cases[i].id);
        char *path = util_path_join(test_root(),file);
        McSrc *src = move_catalog_src_load(path);
        free(path);
        CHECK(src && smap_get(&src->funcs,cases[i].entry,NULL));
        if (!src) continue;

        RrRunOpts opts = routine_run_opts_default();
        opts.preview = true;
        opts.preview_fresh_entry = true;
        opts.preview_corner_whiff = !cases[i].held && cases[i].id != 0x30;
        opts.has_held_switch = cases[i].held;
        opts.held_switch = 1;
        opts.airborne = 0;
        opts.has_facing = true;
        opts.facing = 1;
        opts.has_sp_type = true;
        opts.sp_type = cases[i].sp_type;
        opts.has_level = true;
        opts.level = cases[i].level;
        opts.assist_init = cases[i].assist_init;
        opts.assist_personal = cases[i].personal;
        opts.assist_sp_type = cases[i].sp_type;
        StrMap assist_constants;
        smap_init(&assist_constants);
        if (cases[i].id == 0x30) {
            /* Beta picks Omega Strike even when the caller requests Burrowing Coil. */
            smap_set(&assist_constants,"pl30_sp_strike",smap_val_i(4)); /* pl30_def.h */
        }
        FdPlDatCharData data = {.char_id=cases[i].id};
        RrRoutineRun run = {0};
        bool ok = true;
        code_timing_log_clear();
        CHECK_INT_EQ(routine_run_run(&src->funcs,&src->tables,&assist_constants,&data,cases[i].entry,&opts,&ok,&run),RS_OK);
        CHECK(!ok && !run.states.n);
        const char *reason = cases[i].held ? (!strcmp(cases[i].entry,"sp_beat") ?
            "run: invalid neutral Beat Plane context" : "run: invalid neutral Rush Drill context") : "run: invalid corner whiff context";
        if (cases[i].id == 0x30)
            reason = "run: pl30_sp_atck: assist entry did not select the catalog's special and level";
        smap_free(&assist_constants);
        CHECK(code_timing_unknown_log.n == 1 &&
              !strcmp(code_timing_unknown_log.v[0].text,reason));
        code_timing_log_clear();
        routine_run_result_free(&run);
        free_guard_source(src);
    }
}

static void test_installed_giant_context(void)
{
    const struct { int id, air, stage, type; unsigned button; bool assist, held; } invalid[] = {
        {0x0b,0,1,7,1,false,false},
        {0x14,1,1,7,1,false,false},
        {0x14,0,0,7,1,false,false},
        {0x14,0,1,6,1,false,false},
        {0x14,0,1,7,4,false,false},
        {0x14,0,1,7,1,true,false},
        {0x14,0,1,7,1,false,true},
    };
    StrMap empty;
    smap_init(&empty);
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        RrRunOpts opts = routine_run_opts_default();
        opts.preview = true;
        opts.preview_giant = invalid[i].button;
        opts.airborne = invalid[i].air;
        opts.has_sp_type = opts.has_routine_2 = true;
        opts.sp_type = invalid[i].type;
        opts.routine_2 = invalid[i].stage;
        opts.assist_init = invalid[i].assist ? "pl14_sp_assist" : NULL;
        opts.has_held_switch = invalid[i].held;
        opts.held_switch = invalid[i].held;
        FdPlDatCharData data = {.char_id=invalid[i].id};
        RrRoutineRun run = {0};
        bool ok = true;
        code_timing_log_clear();
        CHECK_INT_EQ(routine_run_run(&empty,&empty,&empty,&data,"sp_enou",&opts,&ok,&run),RS_OK);
        CHECK(!ok && !run.states.n);
        CHECK(code_timing_unknown_log.n == 1 &&
              !strcmp(code_timing_unknown_log.v[0].text,"run: invalid installed giant preview context"));
        routine_run_result_free(&run);
    }
    code_timing_log_clear();
    smap_free(&empty);
}

/* The rows recovered from typed tables, matrices and pointers hold only inside their own character, entry and scenario. */
static void test_typed_row_guards(void)
{
    static const struct { int src_id, char_id; const char *entry; int airborne; bool corner; } cases[] = {
        {0x14,0x0b,"sp_pow",0,true},        /* another character */
        {0x26,0x24,"sp_crusher",0,true},
        {0x0a,0x0b,"sp_shungoku",0,true},
        {0x14,0x14,"sp_pow",1,true},        /* in the air */
        {0x26,0x26,"sp_crusher",1,true},
        {0x0a,0x0a,"sp_shungoku",1,true},
        {0x14,0x14,"sp_pow",0,false},       /* no corner scenario: the run has no held state to read */
        {0x14,0x0b,"sp_tenchi",0,true},     /* Tenchi Tsuukan: another character, in the air, without the scenario */
        {0x14,0x14,"sp_tenchi",1,true},
        {0x14,0x14,"sp_tenchi",0,false},
        {0x26,0x26,"sp_crusher",0,false},
        {0x0a,0x0a,"sp_shungoku",0,false},
        {0x14,0x0b,"sp_wall",0,true},       /* Wall Walk, another character */
        {0x14,0x14,"sp_wall",1,true},       /* in the air */
        {0x14,0x14,"sp_wall",0,false},      /* no corner scenario: no held eye to read */
        {0x28,0x24,"sp_strike",0,true},     /* Cajun Strike and Escape, another character */
        {0x28,0x24,"sp_escape",0,true},
        {0x28,0x28,"sp_strike",1,true},     /* in the air */
        {0x28,0x28,"sp_escape",1,true},
        {0x28,0x28,"sp_strike",0,false},    /* no corner scenario */
        {0x28,0x28,"sp_escape",0,false},
        {0x0e,0x0b,"sp_bite",0,true},
        {0x0e,0x0e,"sp_bite",1,true},
        {0x0e,0x0e,"sp_bite",0,false},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        char file[32];
        snprintf(file,sizeof file,"src/s_pl%02x.c",cases[i].src_id);
        char *path = util_path_join(test_root(),file);
        McSrc *src = move_catalog_src_load(path);
        free(path);
        CHECK(src && smap_get(&src->funcs,cases[i].entry,NULL));
        if (!src) continue;
        RrRunOpts opts = routine_run_opts_default();
        opts.preview = true;
        opts.preview_fresh_entry = true;
        opts.preview_corner_whiff = cases[i].corner;
        opts.airborne = cases[i].airborne;
        opts.has_facing = true;
        opts.facing = 1;
        FdPlDatCharData data = {.char_id=cases[i].char_id};
        RrRoutineRun run = {0};
        bool ok = true;
        code_timing_log_clear();
        CHECK_INT_EQ(routine_run_run(&src->funcs,&src->tables,NULL,&data,cases[i].entry,&opts,&ok,&run),RS_OK);
        CHECK(!ok && !run.states.n);
        if (cases[i].corner || cases[i].airborne) {
            CHECK(code_timing_unknown_log.n == 1 &&
                  !strcmp(code_timing_unknown_log.v[0].text,"run: invalid corner whiff context"));
        }
        code_timing_log_clear();
        routine_run_result_free(&run);
        free_guard_source(src);
    }
}

typedef struct {
    bool loaded;
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
} FmCharCache;

static FmCharCache fm_cache[0x40];

static const FmCharCache *fm_cache_get(int id)
{
    FmCharCache *c;
    char *err = NULL;
    char *od;
    bool loaded, built;
    if (id < 0 || id >= 0x40) {
        CHECK(false);
        return NULL;
    }
    c = &fm_cache[id];
    if (c->loaded) return c;
    calc_root_set(test_root());
    loaded = c_data_load_character(test_root(), id, &c->cd, &err);
    CHECK(loaded);
    free(err);
    err = NULL;
    if (!loaded) return NULL;
    od = move_catalog_override_dir(test_root());
    c->cat = move_catalog_build_catalog(test_root(), id, NULL, true, NULL, od, &err);
    free(od);
    CHECK(c->cat != NULL);
    free(err);
    err = NULL;
    if (!c->cat) {
        c_data_free(&c->cd);
        memset(c, 0, sizeof *c);
        return NULL;
    }
    built = editor_data_build_editor_moves(test_root(), id, &c->cd, c->cat, NULL, NULL, &c->moves, &err);
    CHECK(built);
    free(err);
    if (!built) {
        editor_data_moves_free(&c->moves);
        move_catalog_catalog_free(c->cat);
        c_data_free(&c->cd);
        memset(c, 0, sizeof *c);
        return NULL;
    }
    c->loaded = true;
    return c;
}

static void fm_cache_free(void)
{
    for (int i = 0; i < 0x40; i++) {
        if (!fm_cache[i].loaded) continue;
        editor_data_moves_free(&fm_cache[i].moves);
        if (fm_cache[i].cat) move_catalog_catalog_free(fm_cache[i].cat);
        c_data_free(&fm_cache[i].cd);
        memset(&fm_cache[i], 0, sizeof fm_cache[i]);
    }
}

typedef struct { int id; const char *category, *label; } TypedRow;

/* Set by a test to run a character's rows as if they belonged to another character id. */
static int typed_row_char_override = -1;
static bool typed_row_remove_strike_box;
static bool typed_row_remove_coil_anim;
static int typed_row_remove_soul_anim = -1;
static bool typed_row_remove_heal_anim;
static bool typed_row_remove_grav_anim;
static bool typed_row_remove_lunch_anim;
static bool typed_row_lunch_collision;
static bool typed_row_remove_illusion_hand, typed_row_camera_collision;
static bool build_typed_row(const TypedRow *row, MovePreview *p)
{
    bool ok = false;
    const FmCharCache *c = fm_cache_get(row->id);
    if (!c) return false;
    FdPlDatCharData data = {0}; frame_data_from_char_data(row->id,&c->cd,&data);
    if (typed_row_remove_strike_box) frame_data_map_free(&data.omega_short_box);
    if (typed_row_remove_coil_anim) frame_data_map_set(&data.start, frame_data_ga_key(27,1), -1);
    if (typed_row_remove_soul_anim >= 0)
        frame_data_map_set(&data.start, frame_data_ga_key(27,typed_row_remove_soul_anim), -1);
    if (typed_row_remove_heal_anim) frame_data_map_set(&data.start,frame_data_ga_key(27,16),-1);
    if (typed_row_remove_grav_anim) frame_data_map_set(&data.start,frame_data_ga_key(21,1),-1);
    if (typed_row_remove_lunch_anim) frame_data_map_set(&data.start,frame_data_ga_key(23,4),-1);
    if (typed_row_remove_illusion_hand) frame_data_map_set(&data.start,frame_data_ga_key(22,25),-1);
    if (typed_row_camera_collision)
        for(size_t i=1;i<data.hit_boxes.n;i++) data.hit_boxes.v[i].w=data.hit_boxes.v[i].h=512;
    if (typed_row_lunch_collision) {
        /* An oversized attack must not be treated as a whiff merely
         * because this scenario has a hovering rival. */
        for(size_t i=1;i<data.hit_boxes.n;i++) data.hit_boxes.v[i].h=512;
    }
    if (typed_row_char_override >= 0) data.char_id = typed_row_char_override;
    int found = 0;
    for (size_t i = 0; i < c->moves.n; i++) {
        const EdMove *m = &c->moves.v[i];
        if (strcmp(m->label,row->label) || strcmp(m->category,row->category)) continue;
        char *reason = NULL;
        found++;
        ok = move_preview_build_editor_status(test_root(),test_root(),&data,m,p,&reason) == MOVE_PREVIEW_MODELED;
        if (reason) fprintf(stderr,"%02x %s: %s\n",row->id,m->label,reason);
        free(reason);
    }
    CHECK_INT_EQ(found,1);
    frame_data_free(&data);
    return ok;
}

/* Rogue (0a): Stand HK steps past the end of her five-entry step table (src/s_pl0a.c:672-686), and her stolen Shun Goku
 * Satsu runs Akuma's routine from the corner. Both are fresh entries of the editor's own rows. */
static void test_rogue_typed_rows(void)
{
    static const struct {
        TypedRow row; int ticks, spans, group, anim; bool corner, fresh; int last_first_tick;
    } cases[] = {
        {{0x0a,"Normals","Stand HK"},37,13,8,2,false,false,35},
        {{0x0a,"Hypers","Shun Goku Satsu (Akuma's power)"},37,2,22,5,true,true,4},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        MovePreview p = {0};
        CHECK(build_typed_row(&cases[i].row,&p));
        CHECK(!p.forward);
        CHECK_INT_EQ(p.corner_whiff,cases[i].corner);
        CHECK_INT_EQ(p.fresh_entry,cases[i].fresh);
        CHECK_INT_EQ(p.total,cases[i].ticks);
        CHECK_INT_EQ(p.spans.n,cases[i].spans);
        for (size_t n = 0; n < p.spans.n; n++) {
            CHECK_INT_EQ(p.spans.v[n].group,cases[i].group);
            CHECK_INT_EQ(p.spans.v[n].anim,cases[i].anim);
        }
        if (p.spans.n) CHECK_INT_EQ(p.spans.v[p.spans.n - 1].first_tick,cases[i].last_first_tick);
        CHECK(move_preview_at(&p,p.total - 1) != NULL);
        CHECK(!move_preview_at(&p,p.total));
        move_preview_free(&p);
    }
    /* The same preview of another Rogue move still has no step overrun to read: it keeps its own timeline. */
    MovePreview other = {0};
    const TypedRow row = {0x0a,"Normals","Stand HP"};
    CHECK(build_typed_row(&row,&other));
    CHECK_INT_EQ(other.total,48);
    move_preview_free(&other);
}

/* Raimeiken's constructor runs only for character 2f's own sp_raimei: the same rows under another id have no
 * shl2f_02_start to hold, so the run stops at the call as before. */
static void test_raimeiken_constructor_scope(void)
{
    const TypedRow row = {0x2f,"Hypers","Raimeiken"};
    MovePreview p = {0};
    CHECK(build_typed_row(&row,&p));
    CHECK_INT_EQ(p.total,192);
    move_preview_free(&p);
    typed_row_char_override = 0x0b;
    MovePreview other = {0};
    CHECK(!build_typed_row(&row,&other));
    typed_row_char_override = -1;
    move_preview_free(&other);
}

/* Killer Bee Assault (24) stays unmodeled: its dive follows the scrolling camera, the opponent's speed and engine angles. */
/* W4 rows recovered from the corner scenario: Cajun Strike and Escape (s_pl28.c sp_strike/sp_escape) and Wall Walk
 * (s_pl14.c sp_wall). Each follows its own source route to the landing or the end, from the held camera edge. */
static void test_corner_screen_edge_rows(void)
{
    static const struct {
        TypedRow row; int ticks, spans;
        struct { int group, anim, tick; } path[4]; size_t path_n;
    } cases[] = {
        {{0x28,"Specials","Cajun Strike"},53,19,{{21,15,0},{21,17,25},{21,19,33},{1,4,41}},4},
        {{0x28,"Specials","Cajun Escape"},89,32,{{21,15,0},{21,17,25},{21,18,33},{1,4,77}},4},
        {{0x14,"Specials","Wall Walk"},106,36,{{0,2,0},{21,28,12},{21,22,37},{21,29,82}},4},
        /* s_pl28.c:1952-2146: 22:15 until the 34th jump tick at the held edge, the wall pose 22:7 with the flash
         * (45 frozen ticks inside its third row), and the dive to pl_jump_ret. */
        {{0x28,"Hypers","Cajun Explosion"},130,34,{{22,15,0},{22,7,40}},2},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        MovePreview p = {0};
        CHECK(build_typed_row(&cases[i].row,&p));
        CHECK(p.corner_whiff && !p.forward);
        CHECK_INT_EQ(p.total,cases[i].ticks);
        CHECK_INT_EQ(p.spans.n,cases[i].spans);
        size_t next = 0;
        int last_group = -1, last_anim = -1;
        for (size_t n = 0; n < p.spans.n; n++) {
            const MovePreviewSpan *s = &p.spans.v[n];
            if (s->group == last_group && s->anim == last_anim) continue;
            last_group = s->group; last_anim = s->anim;
            CHECK(next < cases[i].path_n);
            if (next == cases[i].path_n) break;
            CHECK_INT_EQ(s->group,cases[i].path[next].group);
            CHECK_INT_EQ(s->anim,cases[i].path[next].anim);
            CHECK_INT_EQ(s->first_tick,cases[i].path[next].tick);
            next++;
        }
        CHECK_INT_EQ(next,cases[i].path_n);
        CHECK(move_preview_at(&p,p.total - 1) != NULL);
        CHECK(!move_preview_at(&p,p.total));
        move_preview_free(&p);
    }
}

/* Cajun Explosion's route holds only for Gambit's own backward hyper (sp_type 10), from the corner whiff scenario. */
static void test_cajun_explosion_guards(void)
{
    static const struct { int char_id, sp_type; bool has_sp_type, corner; int airborne; } cases[] = {
        {0x28,0,false,true,0},      /* the command's own sp_type missing */
        {0x28,14,true,true,0},      /* the forward variant (pl28_sp_explosion_f) is another command */
        {0x24,10,true,true,0},      /* another character */
        {0x28,10,true,true,1},      /* in the air */
        {0x28,10,true,false,0},     /* no corner scenario: no held eye to read */
    };
    char *path = util_path_join(test_root(),"src/s_pl28.c");
    McSrc *src = move_catalog_src_load(path);
    free(path);
    CHECK(src && smap_get(&src->funcs,"sp_explosion",NULL));
    if (!src) return;
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        RrRunOpts opts = routine_run_opts_default();
        opts.preview = true;
        opts.preview_fresh_entry = true;
        opts.preview_corner_whiff = cases[i].corner;
        opts.airborne = cases[i].airborne;
        opts.has_facing = true;
        opts.facing = 1;
        opts.has_sp_type = cases[i].has_sp_type;
        opts.sp_type = cases[i].sp_type;
        FdPlDatCharData data = {.char_id=cases[i].char_id};
        RrRoutineRun run = {0};
        bool ok = true;
        code_timing_log_clear();
        CHECK_INT_EQ(routine_run_run(&src->funcs,&src->tables,NULL,&data,"sp_explosion",&opts,&ok,&run),RS_OK);
        CHECK(!ok && !run.states.n);
        if (cases[i].corner || cases[i].airborne)
            CHECK(code_timing_unknown_log.n == 1 &&
                  !strcmp(code_timing_unknown_log.v[0].text,"run: invalid corner whiff context"));
        code_timing_log_clear();
        routine_run_result_free(&run);
    }
    free_guard_source(src);
}

static void test_omega_strike_rows(void)
{
    const struct { const char *category, *label; int ticks, spans, first, last; } cases[] = {
        {"Specials","Omega Strike (LK)",58,18,44,47},
        {"Specials","Omega Strike (HK)",54,17,43,46},
        {"Assists","Omega Strike (H)",54,17,43,46},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        TypedRow row = {0x30,cases[i].category,cases[i].label};
        MovePreview p = {0};
        CHECK(build_typed_row(&row,&p));
        CHECK(p.corner_whiff && !p.forward);
        CHECK(p.assist_attack == !strcmp(cases[i].category,"Assists"));
        CHECK_INT_EQ(p.total,cases[i].ticks);
        CHECK_INT_EQ(p.spans.n,cases[i].spans);
        if (p.spans.n) {
            CHECK_INT_EQ(p.spans.v[0].group,21);
            CHECK_INT_EQ(p.spans.v[0].anim,cases[i].first);
            CHECK_INT_EQ(p.spans.v[p.spans.n-1].group,21);
            CHECK_INT_EQ(p.spans.v[p.spans.n-1].anim,cases[i].last);
        }
        CHECK(move_preview_at(&p,p.total-1) != NULL);
        CHECK(!move_preview_at(&p,p.total));
        move_preview_free(&p);
        typed_row_char_override = 0x0b;
        MovePreview other = {0};
        CHECK(!build_typed_row(&row,&other));
        typed_row_char_override = -1;
        move_preview_free(&other);
    }
    /* The head reads a bounded word from the actual packed EF row.
     * A missing identity must reject the route, not silently lose its chain. */
    typed_row_remove_strike_box = true;
    MovePreview invalid = {0};
    CHECK(!build_typed_row(&(TypedRow){0x30,"Specials","Omega Strike (LK)"},&invalid));
    typed_row_remove_strike_box = false;
    move_preview_free(&invalid);
}

/* The released Coil preview is the actual missed-catch route, not a
 * simulated directional throw of a captured victim. Both point strengths
 * and the assist must spawn, execute and free the linked chain. */
static void test_heal_assist_lifecycle(void)
{
    TypedRow row={0x11,"Assists","Heal (H)"};
    MovePreview p={0};
    CHECK(build_typed_row(&row,&p));
    CHECK(p.assist_attack && p.fresh_entry);
    CHECK_INT_EQ(p.total,46);
    CHECK_INT_EQ(p.spans.n,6);
    CHECK(move_preview_at(&p,p.total-1)!=NULL);
    CHECK(!move_preview_at(&p,p.total));
    move_preview_free(&p);
    typed_row_remove_heal_anim=true;
    CHECK(!build_typed_row(&row,&p));
    typed_row_remove_heal_anim=false;
    move_preview_free(&p);
}

static void test_hyper_grav_lifecycle(void)
{
    const TypedRow rows[]={{0x2c,"Specials","Hyper Grav"},{0x2c,"Assists","Hyper Grav (H)"}};
    for(size_t i=0;i<sizeof rows/sizeof *rows;i++) {
        MovePreview p={0};
        CHECK(build_typed_row(&rows[i],&p));
        CHECK(p.fresh_entry && p.assist_attack==(i==1));
        /* The capture at level 1 (test_preview_grav.c carries the detail; the 70/36 no-contact path is its level-0
         * alternate). */
        CHECK_INT_EQ(p.total,i==1?28:48);
        CHECK_INT_EQ(p.spans.n,i==1?15:25);
        CHECK(p.grav.present && p.grav.capture_tick==(i==1?28:48));
        CHECK(move_preview_at(&p,p.total-1)!=NULL);
        CHECK(!move_preview_at(&p,p.total));
        move_preview_free(&p);
        typed_row_remove_grav_anim=true;
        CHECK(!build_typed_row(&rows[i],&p));
        typed_row_remove_grav_anim=false;
        move_preview_free(&p);
    }
}

static void test_soul_gem_lifecycle(void)
{
    TypedRow row={0x36,"Hypers","Soul Gem"};
    MovePreview p={0};
    CHECK(build_typed_row(&row,&p));
    CHECK_INT_EQ(p.total,162);
    CHECK_INT_EQ(p.spans.n,30);
    CHECK(p.fresh_entry);
    CHECK(move_preview_at(&p,p.total-1)!=NULL);
    CHECK(!move_preview_at(&p,p.total));
    move_preview_free(&p);
    /* Missing either the hand's six trailing pieces or its activation
     * circles must reject the route, even if the fighter can still end. */
    const int required[]={15,20};
    for (size_t i=0;i<sizeof required/sizeof *required;i++) {
        typed_row_remove_soul_anim=required[i];
        CHECK(!build_typed_row(&row,&p));
        move_preview_free(&p);
    }
    typed_row_remove_soul_anim=-1;
}

static void test_lunch_rush_lifecycle(void)
{
    TypedRow row={0x3a,"Hypers","Lunch Rush"};
    MovePreview p={0};
    CHECK(build_typed_row(&row,&p));
    CHECK(p.lunch_hover && p.corner_whiff && p.fresh_entry && !p.assist_attack);
    CHECK_INT_EQ(p.total,393);
    CHECK_INT_EQ(p.spans.n,117);
    CHECK(move_preview_at(&p,p.total-1)!=NULL);
    CHECK(!move_preview_at(&p,p.total));
    move_preview_free(&p);
    typed_row_remove_lunch_anim=true;
    CHECK(!build_typed_row(&row,&p));
    typed_row_remove_lunch_anim=false;
    move_preview_free(&p);
    typed_row_lunch_collision=true;
    CHECK(!build_typed_row(&row,&p));
    typed_row_lunch_collision=false;
    move_preview_free(&p);
}

static void test_camera_routes(void)
{
    TypedRow illusion={0x04,"Hypers","Pharaoh Illusion"}, maximum={0x0c,"Hypers","Maximum Spider"};
    MovePreview p={0};
    CHECK(build_typed_row(&illusion,&p));
    CHECK(p.corner_whiff && p.fresh_entry && !p.maximum.present);
    CHECK_INT_EQ(p.total,307); CHECK_INT_EQ(p.spans.n,16);
    move_preview_free(&p);
    typed_row_remove_illusion_hand=true;
    CHECK(!build_typed_row(&illusion,&p));
    typed_row_remove_illusion_hand=false;
    move_preview_free(&p);
    CHECK(build_typed_row(&maximum,&p));
    CHECK(!p.corner_whiff && p.fresh_entry && p.maximum.present);
    CHECK_INT_EQ(p.total,203); CHECK_INT_EQ(p.spans.n,34);
    move_preview_free(&p);
    typed_row_camera_collision=true;
    /* Oversized boxes: the bodies would push apart on the first tick, which the connecting model refuses. */
    CHECK(!build_typed_row(&maximum,&p));
    typed_row_camera_collision=false;
    move_preview_free(&p);
}

static void test_omega_coil_rows(void)
{
    const struct { const char *category, *label; int ticks, spans, first; } cases[] = {
        {"Specials","Carbonadium Coil (LP)",97,20,4},
        {"Specials","Carbonadium Coil (HP)",98,20,2},
        {"Specials","Kuuchuu Carbonadium Coil (LK)",74,17,24},
        {"Specials","Kuuchuu Carbonadium Coil (HK)",49,11,26},
        {"Assists","Carbonadium Coil",97,20,4},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        TypedRow row = {0x30,cases[i].category,cases[i].label};
        MovePreview p = {0};
        CHECK(build_typed_row(&row,&p));
        CHECK(!p.forward);
        CHECK(p.assist_attack == !strcmp(cases[i].category,"Assists"));
        CHECK_INT_EQ(p.total,cases[i].ticks);
        CHECK_INT_EQ(p.spans.n,cases[i].spans);
        if (p.spans.n) {
            CHECK_INT_EQ(p.spans.v[0].group,21);
            CHECK_INT_EQ(p.spans.v[0].anim,cases[i].first);
            CHECK_INT_EQ(p.spans.v[p.spans.n-1].anim,cases[i].first+1);
        }
        CHECK(move_preview_at(&p,p.total-1) != NULL);
        CHECK(!move_preview_at(&p,p.total));
        move_preview_free(&p);
        typed_row_remove_coil_anim = true;
        CHECK(!build_typed_row(&row,&p));
        typed_row_remove_coil_anim = false;
        move_preview_free(&p);
    }
}

/* Death Bite (0e): sp_bite runs bite_start/bite_shot/bite_wait/bite_end with its real chain of shl0e_02 shots and
 * pls0e_02 line pieces; the shots stop at the held screen edge, and the move ends when the first line piece has
 * come back (pls0e_02.c:206-216 sets bite_st to -1). */
static void test_death_bite_row(void)
{
    const TypedRow row = {0x0e,"Hypers","Death Bite"};
    static const struct { int anim, tick; } path[] = {{7,0},{8,165}};
    MovePreview p = {0};
    CHECK(build_typed_row(&row,&p));
    CHECK(p.corner_whiff && !p.forward);
    CHECK_INT_EQ(p.total,189);
    CHECK_INT_EQ(p.spans.n,43);
    size_t next = 0;
    for (size_t n = 0; n < p.spans.n; n++) {
        const MovePreviewSpan *s = &p.spans.v[n];
        CHECK_INT_EQ(s->group,22);
        if (next && s->anim == path[next-1].anim) continue;
        CHECK(next < sizeof path / sizeof *path);
        if (next == sizeof path / sizeof *path) break;
        CHECK_INT_EQ(s->anim,path[next].anim);
        CHECK_INT_EQ(s->first_tick,path[next].tick);
        next++;
    }
    CHECK_INT_EQ(next,sizeof path / sizeof *path);
    CHECK(move_preview_at(&p,p.total - 1) != NULL);
    CHECK(!move_preview_at(&p,p.total));
    move_preview_free(&p);
    /* The same row under another character id has no sp_bite entry or chain to run. */
    typed_row_char_override = 0x0b;
    MovePreview other = {0};
    CHECK(!build_typed_row(&row,&other));
    typed_row_char_override = -1;
    move_preview_free(&other);
}

/* The hit route against a living Ryu (test_preview_bee.c carries the detail): five hits, the capture and the slam. */
static void test_killer_bee_hit_route(void)
{
    MovePreview p = {0};
    CHECK(build_typed_row(&(TypedRow){0x24,"Hypers","Killer Bee Assault"},&p));
    CHECK(p.bee.present);
    CHECK_INT_EQ(p.bee.hit_n,5);
    CHECK(p.bee.catch_tick > 0 && p.bee.slam_tick > p.bee.catch_tick);
    move_preview_free(&p);
}

static void test_mystic_smash_homing(void)
{
    const FmCharCache *c = fm_cache_get(0x2d);
    if (!c) return;

    FdPlDatCharData data = {0};
    frame_data_from_char_data(0x2d,&c->cd,&data);
    StrMap empty;
    smap_init(&empty);
    RrRunOpts opts = routine_run_opts_default();
    opts.preview = opts.preview_fresh_entry = opts.preview_corner_whiff = true;
    opts.has_sp_type = true;
    opts.sp_type = 1;
    RrMachine *m = rr_machine_new(&empty,&empty,&empty,&data,&opts,routine_run_hooks());
    m->entry = calc_sym("pl2d_sp_atck");
    m->cur_func = calc_sym("smash_fly");
    RrWork *rival = routine_run_work_new(m->arena,calc_sym("rival"),NULL);
    m->preview_wall_target = rival;
    VEC_PUSH(&m->works,rival);
    CHECK_INT_EQ(routine_run_work_set(m,rival,calc_sym("be_flag"),calc_int(1)),RS_OK);
    CHECK_INT_EQ(routine_run_work_set(m,rival,calc_sym("size_top"),calc_int(60)),RS_OK);
    CHECK_INT_EQ(routine_run_work_set(m,rival,calc_sym("size_bottom"),calc_int(8)),RS_OK);
    CHECK_INT_EQ(rrf_fset(m,rival,"pos.x",calc_f32(0.0f)),RS_OK);
    CHECK_INT_EQ(rrf_fset(m,rival,"pos.y",calc_f32(0.0f)),RS_OK);
    CHECK_INT_EQ(rrf_fset(m,m->fighter,"pos.x",calc_f32(0.0f)),RS_OK);
    CHECK_INT_EQ(rrf_fset(m,m->fighter,"pos.y",calc_f32(60.0f*2.142857f)),RS_OK);

    RrLocal *local = routine_run_local_new(m->arena,m->fighter);
    routine_run_local_set(local,calc_sym("smash_type"),calc_int(0));
    CalcVal args[] = {routine_run_val_work(m->fighter),
                      routine_run_val_local(routine_run_local_new(m->arena,rival))};
    CalcVal out = calc_int(99);
    CalcSym homing = calc_sym("smash_homing");
    CHECK_INT_EQ(routine_run_call_named(m,homing,args,2,&out),RS_UNKNOWN);
    CHECK(!m->states.n);
    args[1] = routine_run_val_local(local);
    CHECK_INT_EQ(routine_run_call_named(m,homing,args,2,&out),RS_OK);
    CHECK_INT_EQ(out.kind,CV_NONE);
    CHECK(m->states.n == 1 && m->states.v[0].group == 21 && m->states.v[0].anim == 5);

    CHECK_INT_EQ(rrf_fset(m,m->fighter,"pos.x",calc_f32(500.0f)),RS_OK);
    out = calc_int(99);
    CHECK_INT_EQ(routine_run_call_named(m,homing,args,2,&out),RS_OK);
    CHECK_INT_EQ(out.kind,CV_NONE);
    CHECK(m->states.n == 2 && m->states.v[1].group == 21 && m->states.v[1].anim == 9);
    /* The body-table loader stores raw values before the homing bounds check. */
    calc_map_set(rival->fields,calc_sym("size_top"),calc_int(256));
    CHECK_INT_EQ(routine_run_call_named(m,homing,args,2,&out),RS_UNKNOWN);
    CHECK_INT_EQ(m->states.n,2);
    routine_run_err_clear();
    rr_machine_free(m);
    smap_free(&empty);
    frame_data_free(&data);
}

static void test_king_combo_reset(void)
{
    FdPlDatCharData data = {.char_id=0x3a};
    StrMap empty;
    smap_init(&empty);
    RrRunOpts opts = routine_run_opts_default();
    opts.preview = opts.preview_fresh_entry = opts.preview_corner_whiff = true;
    opts.has_sp_type = true;
    opts.sp_type = 5;
    RrMachine *m = rr_machine_new(&empty,&empty,&empty,&data,&opts,routine_run_hooks());
    m->entry = m->cur_func = calc_sym("sp_king");
    m->preview_wall_target = routine_run_work_new(m->arena,calc_sym("rival"),NULL);
    VEC_PUSH(&m->works,m->preview_wall_target);
    const char *fields[] = {"stun_ng_flag","combo_reset_flag","assist_dm_cnt","combo_dm_cnt","dm_hit_cnt"};
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++)
        CHECK_INT_EQ(routine_run_work_set(m,m->fighter,calc_sym(fields[i]),calc_int(1)),RS_OK);

    CalcVal out = calc_int(99);
    CalcVal arg = routine_run_val_work(m->preview_wall_target);
    CalcSym reset = calc_sym("combo_reset");
    CHECK_INT_EQ(routine_run_call_named(m,reset,&arg,1,&out),RS_UNKNOWN);
    arg = routine_run_val_work(m->fighter);
    CHECK_INT_EQ(routine_run_call_named(m,reset,&arg,1,&out),RS_OK);
    CHECK_INT_EQ(out.kind,CV_NONE);
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++)
        CHECK(routine_run_val_eq(routine_run_work_get(m->fighter,calc_sym(fields[i])),calc_int(0)));

    CalcSym stun = calc_sym(fields[0]);
    CHECK_INT_EQ(routine_run_work_set(m,m->fighter,stun,calc_int(1)),RS_OK);
    CalcVal vs = {.kind=CV_VSSYS,.u.vs=m->vs};
    CHECK_INT_EQ(routine_run_obj_set(m,vs,calc_sym("combo_total[1]"),calc_int(1)),RS_OK);
    CHECK_INT_EQ(routine_run_call_named(m,reset,&arg,1,&out),RS_UNKNOWN);
    CHECK(routine_run_val_eq(routine_run_work_get(m->fighter,stun),calc_int(1)));
    routine_run_err_clear();
    rr_machine_free(m);
    smap_free(&empty);
}

static void test_entry_and_input_context(void)
{
    static const struct { int id; const char *category, *label; int ticks, count; } cases[] = {
        {0x00,"Command Normals","Jumping Kick",34,1},
        {0x1e,"Command Normals","Hop Kick",27,1},
        {0x1e,"Specials","Ashura Senkuu F (LK+HP)",58,1},
        {0x1e,"Specials","Ashura Senkuu F (LP+HK)",51,1},
        {0x1e,"Specials","Ashura Senkuu B (LK+HP)",34,1},
        {0x1e,"Specials","Ashura Senkuu B (LP+HK)",38,1},
        {0x22,"Specials","Ashura Senkuu F (PP)",64,1},
        {0x22,"Specials","Ashura Senkuu F (KK)",57,1},
        {0x2f,"Normals","Stand HP",57,1},
        {0x2f,"Normals","Stand MP",53,1},
        {0x11,"Normals","Crouch HK",36,1},
        {0x1e,"Specials","Tenma Kuujinkyaku (LK)",13,1},
        {0x01,"Specials","Flying Powerbomb (LK)",79,1},
        {0x01,"Specials","Flying Powerbomb (HK)",95,1},
        {0x01,"Specials","Mecha Flying Powerbomb (LK)",95,1},
        {0x01,"Specials","Mecha Flying Powerbomb (HK)",155,1},
        {0x01,"Hypers","Final Atomic Buster",75,1},
        {0x01,"Assists","Flying Powerbomb (L)",79,1},
        {0x05,"Specials","Excalibur (LP)",99,1},
        {0x05,"Specials","Excalibur (HP)",57,1},
        {0x05,"Specials","Excalibur (LK)",22,1},
        {0x05,"Specials","Excalibur (HK)",22,1},
        {0x01,"Specials","Aerial Russian Slam (LK)",28,1},
        {0x01,"Specials","Aerial Russian Slam (HK)",44,1},
        {0x01,"Assists","Aerial Russian Slam (H)",44,1},
        {0x05,"Specials","Warp (Teleport) (LP)",23,1}, {0x05,"Specials","Warp (Teleport) (HP)",23,1},
        {0x05,"Specials","Warp (Teleport) (LK)",23,1}, {0x05,"Specials","Warp (Teleport) (HK)",23,1},
        {0x07,"Normals","Stand MP",24,1}, {0x07,"Normals","Stand MK",25,1},
        {0x07,"Command Normals","Jump Down HK (high)",35,1},
        {0x07,"Hypers","Fatal Claw",181,1},
        {0x07,"Assists","Drill Claw (H)",37,1},
        {0x11,"Specials","Cerberus Escape",51,1},
        {0x11,"Specials","Crow Escape",60,1},
        {0x3a,"Specials","Engo Kougeki, punch",70,1},
        {0x3a,"Assists","Engo Kougeki (L)",70,1},
        {0x07,"Hypers","Weapon X",122,1},
        {0x39,"Hypers","Weapon X",122,1},
        {0x07,"Specials","Berserker Barrage (LP)",42,1},
        {0x07,"Specials","Berserker Barrage (HP)",65,1},
        {0x39,"Specials","Berserker Barrage (LP)",42,1},
        {0x39,"Specials","Berserker Barrage (HP)",48,1},
        {0x07,"Hypers","Berserker Barrage X",175,1},
        {0x39,"Hypers","Berserker Barrage X",175,1},
        {0x09,"Hypers","Arctic Attack",215,1},
        {0x0c,"Hypers","Ultimate Web Throw",166,1},
        {0x1b,"Command Normals","Reishiki Kikou Ken",268,1},
        {0x21,"Hypers","Sonic Break",134,1},
        {0x0c,"Specials","Spider Sting (LP)",48,1},
        {0x0c,"Specials","Spider Sting (HP)",76,1},
        {0x0c,"Assists","Spider Sting (H)",76,1},
        {0x15,"Specials","Daichi no Kodomo (LK)",32,1},
        {0x15,"Specials","Daichi no Kodomo (HK)",32,1},
        {0x17,"Specials","Viper Beam (LP)",75,1},
        {0x17,"Specials","Viper Beam (HP)",102,1},
        {0x17,"Hypers","Hyper Viper Beam",273,1},
        {0x17,"Assists","Viper Beam (L)",75,1},
        {0x28,"Specials","Cajun Slash (LP)",41,1},
        {0x28,"Specials","Cajun Slash (HP)",70,1},
        {0x2d,"Command Normals","Dive Kick",50,1},
        {0x2e,"Command Normals","Dive Kick",24,1},
        {0x33,"Command Normals","Dive Kick",26,1},
        {0x36,"Command Normals","Jump Down HK (high)",21,1},
        {0x37,"Command Normals","Dive Kick",32,1},
        {0x39,"Command Normals","Jump Down HK (high)",36,1},
        {0x39,"Command Normals","Drill Claw",37,1},
        {0x39,"Normals","Stand MP",24,1}, {0x39,"Normals","Stand MK",25,1},
        {0x1c,"Specials","Mega Buster (charged)",46,1}, {0x1c,"Assists","Mega Buster",46,2},
        {0x1d,"Specials","Roll Buster",63,1}, {0x1d,"Assists","Roll Buster",63,1},
        {0x2d,"Normals","Stand HP",41,1}, {0x2d,"Normals","Stand HK",65,1},
        {0x2d,"Normals","Crouch HP",46,1}, {0x2d,"Normals","Crouch HK",29,1},
        {0x2d,"Normals","Jump HP",33,1}, {0x2d,"Normals","Jump HK",37,1},
        {0x2d,"Command Normals","Jump HP (stick up)",33,1},
        {0x09,"Specials","Ice Avalanche (LK)",103,1}, {0x09,"Specials","Ice Avalanche (HK)",103,1},
        {0x09,"Specials","Ice Beam (LP)",67,1}, {0x09,"Specials","Ice Beam (HP)",64,1},
        {0x09,"Assists","Ice Beam (L)",67,2}, {0x09,"Assists","Ice Avalanche (L)",103,1},
        {0x17,"Command Normals","Forward HK (step in)",50,1},
        {0x20,"Normals","Jump LP",21,1}, {0x20,"Normals","Jump MP",21,1},
        {0x20,"Normals","Jump HP",24,1}, {0x20,"Normals","Jump LK",22,1},
        {0x20,"Normals","Jump MK",18,1}, {0x20,"Normals","Jump HK",25,1},
        {0x24,"Normals","Jump LP",23,1}, {0x24,"Normals","Jump MP",15,1},
        {0x24,"Normals","Jump HP",31,1}, {0x24,"Normals","Jump LK",21,1},
        {0x24,"Normals","Jump MK",28,1}, {0x24,"Normals","Jump HK",32,1},
        {0x27,"Normals","Jump LP",19,1}, {0x27,"Normals","Jump MP",15,1},
        {0x27,"Normals","Jump HP",26,1}, {0x27,"Normals","Jump LK",17,1},
        {0x27,"Normals","Jump MK",22,1}, {0x27,"Normals","Jump HK",27,1},
        {0x27,"Command Normals","Jump Up MK",30,1}, {0x27,"Command Normals","Jump Up HK",28,1},
        {0x2a,"Normals","Jump MP",47,1}, {0x2a,"Normals","Jump HP",34,1},
        {0x2a,"Normals","Jump MK",25,1}, {0x2a,"Normals","Jump HK",34,1},
        {0x2a,"Command Normals","Jump MP (stick up)",47,1},
        {0x2a,"Command Normals","Jump MP (stick down)",50,1},
        {0x2a,"Command Normals","Lightning Attack",69,1},
        {0x2a,"Assists","Lightning Attack (L)",69,1},
        {0x2e,"Command Normals","Smart Bomb",60,1},
        {0x33,"Command Normals","Smart Bomb",65,1},
        {0x2f,"Specials","Shuriken",63,1},
        {0x2f,"Specials","Hyakuretsutou",46,1},
        {0x2f,"Assists","Shuriken (H)",63,1},
        {0x2f,"Assists","Hyakuretsutou (H)",46,1},
        {0x3a,"Specials","Bull Mover (LK)",158,1},
        {0x3a,"Specials","Bull Mover (HK)",158,1},
        {0x0b,"Specials","Shield Slash (LP)",56,1},
        {0x0b,"Specials","Shield Slash (HP)",45,1},
        {0x0b,"Assists","Shield Slash (L)",56,1},
        {0x0c,"Specials","Web Swing (LK)",66,1},
        {0x0c,"Specials","Web Swing (HK)",72,1},
        {0x0c,"Assists","Web Swing (H)",72,1},
        {0x1e,"Hypers","Shun Goku Satsu",77,1},
        {0x22,"Hypers","Shun Goku Satsu",92,1},
        {0x1f,"Hypers","Apple for You",182,1},
        {0x07,"Assists","Berserker Barrage (H)",65,1},
        {0x08,"Command Normals","Back Heavy Kick (flip)",54,1},
        {0x08,"Hypers","Psy-Thrust",174,1},
        {0x08,"Specials","Ninjutsu (L)",84,1},
        {0x08,"Specials","Ninjutsu (H)",84,1},
        {0x0f,"Normals","Jump HK",24,1},
        {0x0f,"Command Normals","Jump Down HK (high)",32,1},
        {0x10,"Normals","Crouch HK",36,1},
        {0x25,"Hypers","Yoga Inferno",235,1},
        {0x16,"Specials","Ricochet Slash (LK)",80,1},
        {0x16,"Specials","Ricochet Slash (HK)",82,1},
        {0x16,"Assists","Ricochet Slash (H)",82,1},
        {0x1c,"Specials","Weapon Activation",35,1},
        {0x1d,"Specials","Weapon Activation (LP)",41,1},
        {0x1d,"Specials","Weapon Activation (HP)",41,1},
        {0x29,"Hypers","Juggernaut Headcrush",140,1},
        {0x32,"Specials","Power Tackle (LK)",65,1},
        {0x32,"Specials","Power Tackle (HK)",79,1},
        {0x32,"Assists","Power Tackle (L)",65,1},
        {0x32,"Assists","Power Tackle (H)",79,1},
        {0x37,"Specials","Saotome Typhoon (LP)",64,1},
        {0x37,"Specials","Saotome Typhoon (HP)",80,1},
        {0x37,"Assists","Saotome Typhoon (L)",64,1},
        {0x03,"Hypers","Darkness Illusion",133,1},
        {0x05,"Specials","Kabe Hari Tsuki (LP)",352,1},
        {0x05,"Specials","Kabe Hari Tsuki (HP)",352,1},
        {0x06,"Hypers","Mega Optic Blast",189,1},
        {0x0b,"Specials","Stars & Stripes (LP)",48,1},
        {0x0b,"Specials","Stars & Stripes (HP)",73,1},
        {0x0e,"Specials","Venom Fang (LP)",52,1},
        {0x0e,"Specials","Venom Fang (HP)",66,1},
        {0x0e,"Assists","Venom Fang (L)",52,1},
        {0x15,"Hypers","Taiyou no Megumi",172,1},
        {0x16,"Hypers","Bone Burst",125,1},
        {0x25,"Normals","2MK (far)",25,1},
        {0x25,"Normals","2HK (far)",31,1},
        {0x2c,"Hypers","Magnetic Shockwave",157,1},
        {0x31,"Hypers","Power Dance / Speed Dance",81,1},
        /* An air hyper is previewed at the top of a neutral jump (the jump's peak, rrf_preview_jump_to_peak): the move
         * falls from that height to its landing, 61 frames instead of 39 from the first airborne tick, plus the flash. */
        {0x02,"Hypers","Crossfire Assault (air)",106,1},
        {0x04,"Specials","Mummy Drop (LP)",56,1},
        {0x04,"Specials","Mummy Drop (HP)",56,1},
        {0x04,"Assists","Mummy Drop (H)",56,1},
        {0x17,"Specials","Crackdown (LK)",57,1},
        {0x17,"Specials","Crackdown (HK)",64,1},
        {0x24,"Specials","Hooligan Combination (LK)",100,1},
        {0x24,"Specials","Hooligan Combination (HK)",90,1},
        {0x26,"Specials","Head Press",60,1},
        {0x26,"Specials","Somersault Skull Diver",72,1},
        {0x26,"Specials","Warp (L)",73,1},
        {0x26,"Specials","Warp (H)",73,1},
    };
    int seen[sizeof cases / sizeof *cases] = {0};
    int inventory_seen[sizeof inventory_routes / sizeof *inventory_routes] = {0};
    const int ids[] = {0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0b,0x0c,0x0e,0x0f,0x10,0x11,0x14,0x15,0x16,0x17,0x1b,0x1c,0x1d,0x1e,0x1f,0x20,0x21,0x22,0x24,0x25,0x26,0x27,0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x2e,0x2f,0x30,0x31,0x32,0x33,0x34,0x36,0x37,0x39,0x3a};
    for (size_t j = 0; j < sizeof ids / sizeof *ids; j++) {
        int id = ids[j];
        if (!fm_mine_char(id)) continue;
        fm_ran[id] = true;
        const FmCharCache *c = fm_cache_get(id);
        if (!c) continue;
        FdPlDatCharData data = {0}; frame_data_from_char_data(id,&c->cd,&data);
        for (size_t i = 0; i < c->moves.n; i++) {
            const EdMove *m = &c->moves.v[i];
            for (size_t k = 0; k < sizeof inventory_routes / sizeof *inventory_routes; k++) {
                if (inventory_routes[k].id != id || strcmp(inventory_routes[k].label,m->label) ||
                    strcmp(inventory_routes[k].category,m->category)) continue;
                inventory_seen[k]++;
                MovePreview p = {0};
                char *reason = NULL;
                MovePreviewStatus status = move_preview_build_editor_status(test_root(),test_root(),&data,m,&p,&reason);
                if (reason) fprintf(stderr,"%02x %s: %s\n",id,m->label,reason);
                CHECK_INT_EQ(status,MOVE_PREVIEW_MODELED);
                bool installed_giant = id == 0x14 && (!strncmp(m->label,"Giant",5) || !strncmp(m->label,"En'Ou",5));
                bool royal_flush = id == 0x28 && !strcmp(m->label,"Royal Flush");
                CHECK(!p.forward && p.corner_whiff == (id != 0x1c && id != 0x1d && id != 0x30 && id != 0x2f && !installed_giant && !royal_flush));
                CHECK(p.assist_attack == !strcmp(m->category,"Assists"));
                CHECK_INT_EQ(p.total,inventory_routes[k].ticks);
                CHECK_INT_EQ(p.spans.n,inventory_routes[k].spans);
                size_t next = 0;
                for (size_t n = 0; n < p.spans.n; n++) {
                    const MovePreviewSpan *span = &p.spans.v[n];
                    CHECK_INT_EQ(span->group,inventory_routes[k].group);
                    if (next && span->anim == inventory_routes[k].path[next-1].anim) continue;
                    CHECK(next < inventory_routes[k].path_n);
                    if (next == inventory_routes[k].path_n) break;
                    CHECK_INT_EQ(span->anim,inventory_routes[k].path[next].anim);
                    CHECK_INT_EQ(span->first_tick,inventory_routes[k].path[next].tick);
                    next++;
                }
                CHECK_INT_EQ(next,inventory_routes[k].path_n);
                free(reason);
                move_preview_free(&p);
            }
            for (size_t k = 0; k < sizeof cases / sizeof *cases; k++) {
                if (cases[k].id != id || strcmp(cases[k].label,m->label) || strcmp(cases[k].category,m->category)) continue;
                seen[k]++;
                MovePreview p = {0}; char *reason = NULL;
                MovePreviewStatus status = move_preview_build_editor_status(test_root(),test_root(),&data,m,&p,&reason);
                if (reason) fprintf(stderr,"%02x %s: %s\n",id,m->label,reason);
                CHECK_INT_EQ(status,MOVE_PREVIEW_MODELED);
                CHECK_INT_EQ(p.total,cases[k].ticks);
                if (!strcmp(m->category,"Assists")) CHECK(p.assist_attack);
                else if ((id == 0x09 && strcmp(m->category,"Hypers")) || id == 0x01) CHECK(p.fresh_entry);
                if (id == 0x2a && !strstr(m->label,"Lightning Attack")) CHECK(p.neutral_jump && !p.forward);
                if (id == 0x2a && strstr(m->label,"Lightning Attack")) {
                    CHECK(!p.forward && !p.neutral_jump);
                    CHECK_INT_EQ(p.spans.n,28);
                    CHECK(p.spans.n && p.spans.v[0].group == 22 && p.spans.v[0].anim == 0);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 21 && p.spans.v[p.spans.n-1].anim == 20);
                }
                if (strstr(m->label,"Smart Bomb")) {
                    CHECK(!p.forward && p.fresh_entry);
                    CHECK(p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == (id == 0x2e ? 16 : 10));
                }
                if (strstr(m->label,"Shield Slash") || strstr(m->label,"Web Swing")) {
                    CHECK(p.corner_whiff && !p.forward);
                    CHECK_INT_EQ(p.spans.n,id == 0x0b ? 14 : 18);
                }
                if (id == 0x3a && strstr(m->label,"Bull Mover")) {
                    CHECK_INT_EQ(p.spans.n,32);
                    CHECK(p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == 8);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 21 && p.spans.v[p.spans.n-1].anim == 10);
                }
                if (id == 0x3a && strstr(m->label,"Engo Kougeki")) {
                    CHECK(p.corner_whiff && !p.forward);
                    CHECK_INT_EQ(p.spans.n,18);
                    CHECK(p.spans.n && p.spans.v[0].group==21 && p.spans.v[0].anim==5);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group==21 && p.spans.v[p.spans.n-1].anim==6);
                    for (size_t n=0;n<p.spans.n;n++) CHECK(p.spans.v[n].group==21 && (p.spans.v[n].anim==5 || p.spans.v[n].anim==6));
                }
                if (id == 0x07 && !strcmp(m->label,"Drill Claw (H)")) {
                    static const int path[]={8,14,15};
                    size_t next=0;
                    CHECK(p.corner_whiff && p.assist_attack && !p.forward);
                    CHECK_INT_EQ(p.spans.n,21);
                    for (size_t n=0;n<p.spans.n;n++) {
                        const MovePreviewSpan *s=&p.spans.v[n];
                        CHECK_INT_EQ(s->group,21);
                        if(next && s->anim==path[next-1]) continue;
                        CHECK(next<sizeof path/sizeof *path);
                        if(next<sizeof path/sizeof *path) CHECK_INT_EQ(s->anim,path[next++]);
                    }
                    CHECK_INT_EQ(next,3);
                }
                if (id == 0x39 && !strcmp(m->label,"Drill Claw")) {
                    /* s_pl39.c:drill_ck/drill_init/drill_fly/drill_fall: 21:8 -> 21:14 -> 21:15 */
                    static const int path[]={8,14,15};
                    size_t next=0;
                    CHECK(p.corner_whiff && p.fresh_entry && !p.assist_attack && !p.forward);
                    CHECK_INT_EQ(p.spans.n,21);
                    for (size_t n=0;n<p.spans.n;n++) {
                        const MovePreviewSpan *s=&p.spans.v[n];
                        CHECK_INT_EQ(s->group,21);
                        if(next && s->anim==path[next-1]) continue;
                        CHECK(next<sizeof path/sizeof *path);
                        if(next<sizeof path/sizeof *path) CHECK_INT_EQ(s->anim,path[next++]);
                    }
                    CHECK_INT_EQ(next,3);
                }
                if(id==0x11 && (!strcmp(m->label,"Cerberus Escape") || !strcmp(m->label,"Crow Escape"))) {
                    bool crow=!strcmp(m->label,"Crow Escape");
                    CHECK(p.corner_whiff && !p.forward);
                    CHECK_INT_EQ(p.spans.n,crow?10:14);
                    CHECK(p.spans.n && p.spans.v[0].group==21 && p.spans.v[0].anim==(crow?4:0));
                }
                if (id == 0x2f && strstr(m->label,"Shuriken"))
                    CHECK(p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == 56);
                if (id == 0x2f && strstr(m->label,"Hyakuretsutou")) {
                    int anim = !strcmp(m->category,"Assists") ? 43 : 41;
                    CHECK(p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == anim);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 21 && p.spans.v[p.spans.n-1].anim == anim+1);
                }
                if (strstr(m->label,"Ashura Senkuu")) CHECK(p.corner_whiff && p.fresh_entry && !p.forward);
                if (id == 0x01 && (strstr(m->label,"Flying Powerbomb") || !strcmp(m->label,"Final Atomic Buster"))) {
                    CHECK(p.corner_whiff && !p.forward);
                    CHECK(p.zangief_mecha == (strstr(m->label,"Mecha") != NULL));
                }
                if (id == 0x05 && strstr(m->label,"Excalibur"))
                    CHECK(p.corner_whiff && p.neutral_jump && p.fresh_entry && !p.forward);
                if (id == 0x05 && strstr(m->label,"Kabe Hari Tsuki")) {
                    CHECK(p.corner_whiff && p.fresh_entry && !p.forward);
                    CHECK(p.spans.n && p.spans.v[0].group == 1 && p.spans.v[0].anim == 8);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 20 && p.spans.v[p.spans.n-1].anim == 3);
                }
                if (id == 0x20 || (id == 0x24 && !strcmp(m->category,"Normals")))
                    CHECK(p.directional_jump == 1 && !p.neutral_jump);
                if (id == 0x02) {
                    CHECK(p.spans.n && p.spans.v[0].group == 22 && p.spans.v[0].anim == 6);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 1 && p.spans.v[p.spans.n-1].anim == 3);
                }
                if (id == 0x04) {
                    int anim = strstr(m->label,"(LP)") ? 9 : 10;
                    CHECK(p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == anim);
                    for (size_t n=0;n<p.spans.n;n++) CHECK(p.spans.v[n].group == 21 && p.spans.v[n].anim == anim);
                }
                if (id == 0x17 && strstr(m->label,"Crackdown")) {
                    CHECK(p.corner_whiff && p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == 18);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].anim == (strstr(m->label,"(HK)") ? 20 : 19));
                }
                if (id == 0x24 && strstr(m->label,"Hooligan")) {
                    CHECK(p.corner_whiff && p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == 11);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].anim == 13);
                }
                if (id == 0x26) {
                    int first = !strcmp(m->label,"Head Press") ? 7 : !strcmp(m->label,"Somersault Skull Diver") ? 13 : 5;
                    int last = first == 7 ? 12 : first == 13 ? 15 : 6;
                    CHECK(p.corner_whiff && p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == first);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 21 && p.spans.v[p.spans.n-1].anim == last);
                }
                if (id == 0x27) CHECK(p.neutral_jump && !p.directional_jump);
                if (id == 0x08 && !strcmp(m->label,"Psy-Thrust")) {
                    static const int path[][2] = {{21,32},{21,25},{1,2},{21,14}};
                    size_t next = 0;
                    CHECK(!p.forward && !p.neutral_jump && !p.corner_whiff);
                    CHECK_INT_EQ(p.spans.n,69);
                    for (size_t n=0; n<p.spans.n; n++) {
                        const MovePreviewSpan *s = &p.spans.v[n];
                        if (next && s->group == path[next-1][0] && s->anim == path[next-1][1]) continue;
                        CHECK(next < sizeof path / sizeof *path);
                        if (next < sizeof path / sizeof *path) {
                            CHECK_INT_EQ(s->group,path[next][0]);
                            CHECK_INT_EQ(s->anim,path[next][1]);
                            next++;
                        }
                    }
                    CHECK_INT_EQ(next,sizeof path / sizeof *path);
                }
                if (id == 0x08 && strstr(m->label,"Ninjutsu")) {
                    /* The released route must actually wait for the clones'
                     * cg_type event, then display the reappearance. */
                    CHECK(!p.forward);
                    CHECK_INT_EQ(p.spans.n,25);
                    CHECK(p.spans.n && p.spans.v[0].group == 21 && p.spans.v[0].anim == 43);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 21 && p.spans.v[p.spans.n-1].anim == 44);
                }
                if (id == 0x0c && strstr(m->label,"Spider Sting") && p.spans.n) {
                    const MovePreviewSpan *last = &p.spans.v[p.spans.n - 1];
                    CHECK_INT_EQ(last->group,21);
                    CHECK_INT_EQ(last->anim,strstr(m->label,"(LP)") ? 5 : 6);
                }
                if ((id == 0x07 || id == 0x39) && !strcmp(m->label,"Weapon X")) {
                    CHECK(p.corner_whiff);
                    CHECK(p.spans.n && p.spans.v[0].group == 22);
                    CHECK(!p.forward);
                }
                if ((id == 0x07 || id == 0x39) && strstr(m->label,"Berserker Barrage")) {
                    bool hyper = !strcmp(m->category, "Hypers");
                    int level = strstr(m->label, "(HP)") != NULL || strstr(m->label, "(H)") != NULL;
                    bool alternate = false;
                    CHECK(p.corner_whiff && p.fresh_entry && !p.forward);
                    CHECK(p.spans.n && p.spans.v[0].group == (hyper ? 22 : 21));
                    CHECK(p.spans.n && p.spans.v[0].anim == (hyper ? 5 : 22 + (id == 0x07 ? level : 0)));
                    for (size_t n = 0; n < p.spans.n; n++)
                        if (p.spans.v[n].group == (hyper ? 22 : 21) &&
                            p.spans.v[n].anim == (hyper ? 8 : 28 + level)) alternate = true;
                    CHECK(alternate);
                }
                if (id == 0x17 && strstr(m->label,"Viper Beam") && p.spans.n) {
                    const MovePreviewSpan *last = &p.spans.v[p.spans.n - 1];
                    bool hyper = !strcmp(m->category,"Hypers");
                    CHECK_INT_EQ(last->group,hyper ? 22 : 21);
                    CHECK_INT_EQ(last->anim,hyper ? 2 : 5);
                }
                if (id == 0x0f) CHECK(p.corner_whiff && p.fresh_entry && p.neutral_jump && !p.forward);
                if ((id == 0x16 && strstr(m->label,"Ricochet Slash")) || id == 0x29 || id == 0x32 ||
                    (id == 0x37 && strstr(m->label,"Saotome Typhoon")))
                    CHECK(p.corner_whiff && p.fresh_entry && !p.forward);
                if ((id == 0x1c || id == 0x1d) && strstr(m->label,"Weapon Activation"))
                    CHECK(p.fresh_entry && !p.forward);
                if (id == 0x25 && !strcmp(m->label,"Yoga Inferno")) {
                    CHECK(p.fresh_entry && !p.forward);
                    CHECK(p.spans.n && p.spans.v[0].group == 22 && p.spans.v[0].anim == 0);
                    CHECK(p.spans.n && p.spans.v[p.spans.n-1].group == 22 && p.spans.v[p.spans.n-1].anim == 2);
                }
                if (id == 0x2a && !strcmp(m->category,"Command Normals") && p.spans.n && strstr(m->label,"Jump MP")) {
                    CHECK_INT_EQ(p.spans.v[0].group,11);
                    CHECK_INT_EQ(p.spans.v[0].anim,strstr(m->label,"stick up") ? 7 : 6);
                }
                CHECK(move_preview_at(&p,p.total-1) != NULL);
                CHECK(!move_preview_at(&p,p.total));
                free(reason); move_preview_free(&p);
            }
        }
        frame_data_free(&data);
    }
    for (size_t k = 0; k < sizeof cases / sizeof *cases; k++) if (fm_ran[cases[k].id]) CHECK_INT_EQ(seen[k],cases[k].count);
    for (size_t k = 0; k < sizeof inventory_routes / sizeof *inventory_routes; k++) if (fm_ran[inventory_routes[k].id]) CHECK_INT_EQ(inventory_seen[k],1);
}

/* The scenario move_preview_build takes (move_preview.c: the plain run, the forward-held run, the neutral jump's first
 * airborne tick, and the fresh-round entry only when every earlier one failed): SC_FRESH the fresh-round entry
 * (fresh_entry), SC_PLAIN the plain run with nothing held, SC_FORWARD the forward-held run (forward), SC_JUMP and
 * SC_JUMP_FORWARD the neutral jump (neutral_jump) without or with forward held. */
enum { SC_FRESH, SC_PLAIN, SC_FORWARD, SC_JUMP, SC_JUMP_FORWARD };
static const char *const scenario_names[] = {"fresh", "plain", "forward", "jump", "jump+forward"};
static int scenario_of(const MovePreview *p)
{
    if (p->fresh_entry) return SC_FRESH;
    if (p->neutral_jump) return p->forward ? SC_JUMP_FORWARD : SC_JUMP;
    return p->forward ? SC_FORWARD : SC_PLAIN;
}

void suite_preview_fresh_main(void)
{
    /* Rogue's jump normals take the neutral jump's scenario since the round-start table holds her stolen power's
     * values at 0 (power_type, glow_timer, tlocal[11..19], routine_run_round.c): pl0a_main no longer fails at its goto
     * (src/s_pl0a.c:357), which the fresh entry used to get past. Jin's Jump HK takes it since 541da58: either the
     * round-start vital_new, the full vital (routine_run_round.c; pl37_main returns at its test of it, src/s_pl37.c),
     * or the failed main's constant writes kept (rr_main_failed_poison: routine_2 = routine_3 = 0 at src/s_pl37.c:282,
     * which the fighter holds) lets the jump's run through. Both give the values the fresh entry gave, and the same
     * totals. */
    static const struct { int id; const char *label; int total, scenario; } cases[] = {
        {0x0a,"Stand HP",48,SC_FRESH}, {0x0a,"Jump LP",15,SC_JUMP}, {0x0a,"Jump MP",15,SC_JUMP},
        {0x0a,"Jump HP",26,SC_JUMP}, {0x0a,"Jump LK",23,SC_JUMP}, {0x0a,"Jump MK",24,SC_JUMP},
        {0x0a,"Jump HK",26,SC_JUMP},
        {0x0b,"Stand HP",47,SC_FRESH}, {0x0b,"Crouch MP",29,SC_FRESH}, {0x0b,"Crouch HP",40,SC_FRESH},
        {0x0b,"Jump HP",41,SC_FRESH},
        {0x12,"Back + standing HP",21,SC_FRESH}, {0x12,"Shiden (LP)",64,SC_FRESH},
        {0x12,"Shiden (HP)",67,SC_FRESH}, {0x12,"Plasma Field",72,SC_FRESH},
        {0x37,"Stand MK",48,SC_FRESH}, {0x37,"Crouch MK",46,SC_FRESH}, {0x37,"Jump HK",47,SC_JUMP},
        {0x37,"Saotome Dynamite (LP)",74,SC_FRESH}, {0x37,"Saotome Dynamite (HP)",74,SC_FRESH},
    };
    bool seen[sizeof cases / sizeof *cases] = {0};
    const int ids[] = {0x0a,0x0b,0x12,0x37};
    fm_item = 0;
    memset(fm_ran, 0, sizeof fm_ran);
    calc_root_set(test_root());
    for (size_t j = 0; j < sizeof ids / sizeof *ids; j++) {
        int id = ids[j];
        if (!fm_mine_char(id)) continue;
        fm_ran[id] = true;
        const FmCharCache *c = fm_cache_get(id);
        if (!c) continue;
        FdPlDatCharData data = {0};
        frame_data_from_char_data(id, &c->cd, &data);
        for (size_t i = 0; i < c->moves.n; i++) {
            const EdMove *m = &c->moves.v[i];
            if (!m->row) continue;
            size_t k;
            for (k = 0; k < sizeof cases / sizeof *cases; k++)
                if (cases[k].id == id && !strcmp(cases[k].label,m->label)) break;
            if (k == sizeof cases / sizeof *cases) continue;
            CHECK(!seen[k]);
            seen[k] = true;
            MovePreview p = {0};
            char *reason = NULL;
            bool ok = move_preview_build(test_root(), test_root(), &data, m->row, &p, &reason);
            if (reason) fprintf(stderr, "%02x %s: %s\n", id, m->label, reason);
            CHECK(ok && !reason);
            if (ok && scenario_of(&p) != cases[k].scenario)
                fprintf(stderr, "%02x %s: scenario %s, expected %s (peak_jump %d corner_whiff %d high_jump %d)\n", id,
                        m->label, scenario_names[scenario_of(&p)], scenario_names[cases[k].scenario], p.peak_jump,
                        p.corner_whiff, p.high_jump);
            CHECK_INT_EQ(scenario_of(&p), cases[k].scenario);
            CHECK_INT_EQ(p.total, cases[k].total);
            CHECK(p.spans.n && move_preview_at(&p, p.total - 1));
            CHECK(!move_preview_at(&p, p.total));
            free(reason);
            move_preview_free(&p);
        }
        frame_data_free(&data);
    }
    for (size_t i = 0; i < sizeof seen / sizeof *seen; i++) if (fm_ran[cases[i].id]) CHECK(seen[i]);
    memset(fm_ran, 0, sizeof fm_ran);
    test_entry_and_input_context();
    /* Each test that previews a character's rows runs in that character's part (the characters it hands to
     * build_typed_row or fm_cache_get); the others take the steps in turn. */
    if (fm_mine()) test_inventory_context_guards();
    if (fm_mine()) test_installed_giant_context();
    if (fm_mine()) test_typed_row_guards();
    if (fm_mine_char(0x2f)) test_raimeiken_constructor_scope();
    if (fm_mine_char(0x0a)) test_rogue_typed_rows();
    if (fm_mine_char(0x28)) test_corner_screen_edge_rows(); /* 28 and 14 */
    if (fm_mine()) test_cajun_explosion_guards();
    if (fm_mine_char(0x24)) test_killer_bee_hit_route();
    if (fm_mine_char(0x0e)) test_death_bite_row();
    if (fm_mine_char(0x30)) test_omega_strike_rows();
    if (fm_mine_char(0x30)) test_omega_coil_rows();
    if (fm_mine_char(0x36)) test_soul_gem_lifecycle();
    if (fm_mine_char(0x11)) test_heal_assist_lifecycle();
    if (fm_mine_char(0x2c)) test_hyper_grav_lifecycle();
    if (fm_mine_char(0x2d)) test_mystic_smash_homing();
    if (fm_mine()) test_king_combo_reset();
    if (fm_mine_char(0x3a)) test_lunch_rush_lifecycle();
    if (fm_mine_char(0x04)) test_camera_routes(); /* 04 and 0c */
    fm_cache_free();
}
