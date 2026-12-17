/* src_regions: the game source files and the marked regions the tools and the move editor read and write, listed once.
 *
 * The marker regions are `slash-star NAME_BEGIN star-slash` ... `slash-star NAME_END star-slash` pairs in the game's source.
 * The move editor writes eleven of them by the path of their file (RBEAT_CHAIN_LEN is read and never written; LAUNCH_RULES,
 * HARD_DOWN_RULES, SOFT_DOWN_RULES, CATCH_BOUNCE_RULES and RBEAT_CMD_NMLS are read by the tools only); the game reads each
 * with the code beside it. A region moves to another file by changing its row here. This table holds the paths and the
 * marker names the readers and writers match as text, and the two regex texts built from the names; it holds no line
 * number and no value.
 *
 * Every region sits in the row file of its table, src/rules/NAME.h, which the game's source file includes inside the
 * table's initializer (src/pl_com.c, src/pl_bounce.c, src/pl_pds.c; the table's declaration and its sentinel stay there).
 * Region, writer, tool reader and game reader of each row (read from the code of 2026-12-17), file in brackets:
 *   CANCEL_RULES      [cancel_rules.h]       c_data_save_cancel_rules / c_data_parse_cancel_rules / cancel_rule_flags
 *   NML_CANCEL_RULES  [nml_cancel_rules.h]   nml_cancels_set_rules / nml_cancels region reader / nml_cancel_rules
 *   RBEAT_CHAIN_LEN   [rbeat_chain_len.h]    (no writer) / c_data_parse_rbeat_default / pl_rbeat_pct
 *   REVERSE_BEAT      [rbeat_rules.h]        c_data_save_rbeat_rules / c_data_parse_rbeat_rules / pl_rbeat_pct
 *   CHAIN_RULES       [chain_off_rules.h]    c_data_save_chain_off_rules / c_data_parse_chain_off_rules / pl_chain_on
 *   NML_FROM_RULES    [nml_from_rules.h]     c_data_save_nml_from_rules / c_data_parse_nml_from_rules / pl_nml_from_ck
 *   RBEAT_CMD_NMLS    [rbeat_cmd_nmls.h]     (no writer) / rule_rows / pl_rbeat_cmd_key, pl_rbeat_cmd_atck_key
 *   BOUNCE_RULES, AIR_HIT_RULES, GROUND_HIT_RULES  [bounce_rules.h, air_hit_rules.h, ground_hit_rules.h]
 *                     c_data_save_bounce_rules / c_data_parse_bounce_rules / bounce_rule_find and hit_rule_find of pl_bounce.c
 *   LAUNCH_RULES      [launch_rules.h]       (no writer) / the canvas's air_launch_get (app_canvas.c) / bounce_launch_set
 *   HARD_DOWN_RULES   [hard_down_rules.h]    (no writer) / hit_audit (scan_tables) / hard_down_find
 *   SOFT_DOWN_RULES   [soft_down_rules.h]    (no writer) / hit_audit (scan_tables) / soft_down_ck
 *   CATCH_BOUNCE_RULES  [catch_bounce_rules.h]  (no writer) / hit_audit (scan_tables) / pl_bounce_on_catch_release
 *   PDS_RULES, PDS_OPTS, PDS_INSTALLS  [pds_rules.h, pds_move_opts.h, pds_exempt_installs.h]
 *                     c_data_save_pds / c_data_parse_pds / the loops of pl_pds.c
 * Two more rows have a file and no marker: atck_gauge_tbl and the pl_gauge_add line of src/pl_act.c.
 *
 * The files are listed by their own ids in Save's order: the four engine files (pl_act, pl_bounce, pl_com, pl_pds), then
 * each row file, each in both spellings and with its home, the engine file that includes it: the move editor's Save, Test
 * in Game, baseline, drafts and undo name them through it (editor/app_areas.h). A reader that needs a table's head and
 * its rows in one text reads the home file through src_read_spliced; a test's scratch root is written with src_write_split.
 * What is not here: the data files' names (data/char_XX.c and the others), the files whose sites are read by name
 * (char_props_read_site_files, state_groups.c: not regions) and the tests' sample roots. */
#ifndef MVC2TOOLS_SRC_REGIONS_H
#define MVC2TOOLS_SRC_REGIONS_H

#include "util.h"

typedef enum {
    SRC_FILE_ACT,
    SRC_FILE_BOUNCE,
    SRC_FILE_COM,
    SRC_FILE_PDS,
    /* the row files of src/rules/, each included inside the table of its home file */
    SRC_FILE_RULES_CANCEL_RULES,
    SRC_FILE_RULES_NML_CANCEL_RULES,
    SRC_FILE_RULES_RBEAT_CHAIN_LEN,
    SRC_FILE_RULES_RBEAT_RULES,
    SRC_FILE_RULES_CHAIN_OFF_RULES,
    SRC_FILE_RULES_NML_FROM_RULES,
    SRC_FILE_RULES_RBEAT_CMD_NMLS,
    SRC_FILE_RULES_AIR_HIT_RULES,
    SRC_FILE_RULES_GROUND_HIT_RULES,
    SRC_FILE_RULES_BOUNCE_RULES,
    SRC_FILE_RULES_LAUNCH_RULES,
    SRC_FILE_RULES_HARD_DOWN_RULES,
    SRC_FILE_RULES_SOFT_DOWN_RULES,
    SRC_FILE_RULES_CATCH_BOUNCE_RULES,
    SRC_FILE_RULES_PDS_RULES,
    SRC_FILE_RULES_PDS_MOVE_OPTS,
    SRC_FILE_RULES_PDS_EXEMPT_INSTALLS,
    SRC_FILE_COUNT
} SrcFileId;

typedef struct {
    const char *slash; /* "src/pl_com.c": repo-relative, forward slashes */
    const char *back;  /* "src\\pl_com.c": as the editor's journal manifest and Test in Game spell it */
    SrcFileId home;    /* the engine file the rows of a row file (src/rules/NAME.h) are included in; its own id for an engine file */
} SrcFile;

/* The files in Save's order (the four engine files first, then each row file), indexed by SrcFileId. */
extern const SrcFile src_files[SRC_FILE_COUNT];

typedef enum {
    SRC_REGION_CANCEL_RULES,
    SRC_REGION_NML_CANCEL_RULES,
    SRC_REGION_RBEAT_CHAIN_LEN,
    SRC_REGION_REVERSE_BEAT,
    SRC_REGION_CHAIN_RULES,
    SRC_REGION_NML_FROM_RULES,
    SRC_REGION_RBEAT_CMD_NMLS,
    SRC_REGION_BOUNCE_RULES,
    SRC_REGION_LAUNCH_RULES,
    SRC_REGION_HARD_DOWN_RULES,
    SRC_REGION_SOFT_DOWN_RULES,
    SRC_REGION_CATCH_BOUNCE_RULES,
    SRC_REGION_AIR_HIT_RULES,
    SRC_REGION_GROUND_HIT_RULES,
    SRC_REGION_PDS_RULES,
    SRC_REGION_PDS_OPTS,
    SRC_REGION_PDS_INSTALLS,
    /* no markers: the file only */
    SRC_REGION_GAUGE_TBL,         /* atck_gauge_tbl */
    SRC_REGION_GAUGE_ADD,         /* the pl_gauge_add line */
    SRC_REGION_COUNT
} SrcRegionId;

typedef struct {
    SrcFileId file;
    const char *begin; /* "CANCEL_RULES_BEGIN": the marker's name, no comment brackets; NULL: no markers */
    const char *end;
    /* The regexes the code matches the markers with (the pyre dialect, used with PYRE_S), each marker written as a
     * comment that holds the name between optional white space, built from the names above:
     * re3 has three groups (the begin marker, the text between, the end marker), for the writers that keep the markers;
     * re1 has one (the text between), for the readers. NULL: no markers. */
    const char *re3;
    const char *re1;
} SrcRegion;

/* The regions, indexed by SrcRegionId. */
extern const SrcRegion src_regions[SRC_REGION_COUNT];

/* The repo-relative path (forward slashes) of the file a region is in. */
const char *src_region_path(SrcRegionId id);

/* The text between the markers of region id in root's copy of its file (the markers' own lines left out; line ends as
 * util_read_text gives them), malloc'ed; NULL when the file cannot be read or the region has no markers or no such pair. */
char *src_region_text(const char *root, SrcRegionId id);

/* The text of root/rel (line ends as util_read_text gives them) with every line `#include "rules/NAME.h"` replaced by that
 * file's text (found beside rel), as the compiler sees a table whose rows are in a file of their own. For a reader that
 * needs a table's head and its rows in one text (hit_audit, rule_rows). Each file spliced in is pushed to *included as a
 * repo-relative path (NULL: not wanted). NULL when rel cannot be read; an include that cannot be read stays as it is.
 * map (NULL: not wanted; then included may be NULL too) gets one entry for each line of the result: the file it comes from
 * (0: rel itself, k: the k-th path pushed to *included, which must have been empty at the call) and its line number there,
 * from 1, so that a reader which reports file and line can name the row file. */
typedef struct {
    int file, line;
} SrcLineOrigin;
typedef VEC(SrcLineOrigin) SrcLineMap;
char *src_read_spliced(const char *root, const char *rel, StrList *included, SrcLineMap *map);

/* For the tests' scratch roots: writes text as root/rel and, for each table of the file that the table of regions puts in a
 * row file, moves its region (its two marker lines and what is between them) out of the text into root's copy of that row
 * file, leaving the `#include "rules/NAME.h"` line of the real source in its place; src_read_spliced gives the text back as
 * it was written. A text without the markers of a region keeps it in place. */
bool src_write_split(const char *root, const char *rel, const char *text);

#endif
