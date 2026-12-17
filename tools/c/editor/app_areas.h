/* app_areas: the editor's rule tables and the game source files they are saved to, each listed once.
 *
 * Seven tables live in the App (bounce rules, cancel rules, reverse beat, chain rules, From rules, PDS and the normals'
 * on-whiff gauge table), each with a field, a dirty flag, five library functions (parse, copy, free, equality, save), a
 * kind of Changes line, a key in a draft's index and an area name. Four source files hold them: src/pl_act.c,
 * src/pl_bounce.c, src/pl_com.c (four of the seven) and src/pl_pds.c. app_areas[] is the one list of the tables, in the
 * order of the status bar's areas; src_files[] (lib/src_regions.h) is the one list of the files, in the order Save
 * writes and backs them up (pl_act, pl_bounce, pl_com, pl_pds), each in both spellings. The orders are pinned by
 * tests and stay apart: never derive the file order from the table order, and a draft keeps its own order of parts
 * (app_drafts.c).
 *
 * A snapshot (app_undo.c) and a kept character (NavLoad, char_keep.h) hold the tables as an AppTableSet, whose fields
 * have the App's names: the offsets of both are columns of the row. The functions at the end walk the list for the
 * places that used to name the seven tables one by one: capture, restore, free, parse, detach and attach.
 *
 * A new table costs one row of app_areas[] (app_areas.c) and, for a new file, one of src_files[]
 * (lib/src_regions.c); with the table's field, flag and field of AppTableSet, its AppChangeKind and diff function in
 * app_changes.c, its five functions in the library (c_data.c) and its panel. */
#ifndef MVC2EDITOR_APP_AREAS_H
#define MVC2EDITOR_APP_AREAS_H

#include "app.h"
#include "src_regions.h"

typedef enum {
    APP_AREA_BOUNCE,
    APP_AREA_CANCEL,
    APP_AREA_RBEAT,
    APP_AREA_CHAINS,
    APP_AREA_FROM,
    APP_AREA_PDS,
    APP_AREA_GAUGE,
    APP_AREA_COUNT
} AppAreaId;

typedef struct {
    const char *name; /* the area as the status bar, the Changes list and the draft's notes name it ("bounces") */
    const char *key;  /* its key in the "dirty" object of a draft's index ("bounce") */
    SrcRegionId regions[4]; /* the marked regions it is saved to (lib/src_regions.h), ended by SRC_REGION_COUNT: each region's file is its file */
    AppChangeKind kind; /* the kind of its Changes lines */
    size_t app_table;   /* offsetof(App, table) */
    size_t app_flag;    /* offsetof(App, dirty flag) */
    size_t set_table;   /* offsetof(AppTableSet, table) */
    size_t size;        /* sizeof the table */
    void (*parse)(const char *root, void *table);      /* reads the table from root's source into an empty one */
    void (*copy)(void *to, const void *from);          /* *to becomes a deep copy of *from (what *to held is not freed) */
    void (*free)(void *table);                         /* frees what the table owns and empties it */
    bool (*equal)(const void *a, const void *b);       /* the rows are the same (the order of independent bounce keys aside) */
    bool (*save)(const char *root, const void *table); /* writes the table into root's source; false when it no longer matches */
} AppArea;

/* The tables, indexed by AppAreaId. */
extern const AppArea app_areas[APP_AREA_COUNT];

/* The App's table and flag of a row. */
static inline void *app_area_table(App *app, const AppArea *a)
{
    return (char *)app + a->app_table;
}

static inline const void *app_area_table_ro(const App *app, const AppArea *a)
{
    return (const char *)app + a->app_table;
}

static inline bool *app_area_flag(App *app, const AppArea *a)
{
    return (bool *)((char *)app + a->app_flag);
}

static inline bool app_area_dirty(const App *app, const AppArea *a)
{
    return *(const bool *)((const char *)app + a->app_flag);
}

/* A set's table of a row. */
static inline void *app_set_table(AppTableSet *set, const AppArea *a)
{
    return (char *)set + a->set_table;
}

static inline const void *app_set_table_ro(const AppTableSet *set, const AppArea *a)
{
    return (const char *)set + a->set_table;
}

/* One of the table's regions is in the file (a table saved to several regions, as the bounce rules are, is in each file). */
static inline bool app_area_in_file(const AppArea *a, SrcFileId file)
{
    for (int k = 0; k < 4 && a->regions[k] != SRC_REGION_COUNT; k++)
        if (src_regions[a->regions[k]].file == file) return true;
    return false;
}

/* A table of the file has its flag set: the file is one a Save writes, and Test in Game stages. */
bool app_areas_file_dirty(const App *app, SrcFileId file);
/* The row's file is the repo-relative path rel (either slash), or -1 when rel is none of the four. */
int app_src_file_of(const char *rel);

/* Writes the dirty tables of the rows first..last (AppAreaId order) into root's sources, one after another. Returns the
 * row whose table no longer matches the source (the tables before it are written), or -1; *wrote (when not NULL) says
 * whether any table was written. */
int app_areas_write(const App *app, const char *root, int first, int last, bool *wrote);

/* The App's own tables: read from root's sources into the empty ones (app_vars.c), freed. */
void app_areas_parse(App *app, const char *root);
void app_areas_free(App *app);

/* A set of tables: deep copies of the App's, restored into the App (what it held is freed), parsed from root, freed. */
void app_tables_capture(AppTableSet *set, const App *app);
void app_tables_restore(App *app, const AppTableSet *set);
void app_tables_parse(AppTableSet *set, const char *root);
void app_tables_free(AppTableSet *set);
/* The tables move: detach takes them out of the App (which is left with empty ones), attach puts a set's into an App
 * whose own are empty (the set is left empty). */
void app_tables_detach(AppTableSet *set, App *app);
void app_tables_attach(App *app, AppTableSet *set);
/* A table of the file differs between the two sets. */
bool app_tables_file_differs(const AppTableSet *a, const AppTableSet *b, SrcFileId file);

#endif
