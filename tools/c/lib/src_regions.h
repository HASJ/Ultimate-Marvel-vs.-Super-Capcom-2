/* src_regions: the game source files and the marked regions the tools and the move editor read and write, listed once.
 *
 * The marker regions are `slash-star NAME_BEGIN star-slash` ... `slash-star NAME_END star-slash` pairs in the game's source.
 * The move editor writes ten of them (RBEAT_CHAIN_LEN is read and never written) by the path of their file; the game reads
 * each with the code beside it. A region moves to another file by changing its row here. This table holds the paths and
 * the marker names the readers and writers match as text, and the two regex texts built from the names; it holds no
 * line number and no value.
 *
 * Region, writer, tool reader and game reader of each row (read from the code of 2026-12-16):
 *   CANCEL_RULES      src/pl_com.c   c_data_save_cancel_rules / c_data_parse_cancel_rules / cancel_rule_flags
 *   NML_CANCEL_RULES  src/pl_com.c   nml_cancels_set_rules / nml_cancels region reader / nml_cancel_rules
 *   RBEAT_CHAIN_LEN   src/pl_com.c   (no writer) / c_data_parse_rbeat_default / pl_rbeat_pct
 *   REVERSE_BEAT      src/pl_com.c   c_data_save_rbeat_rules / c_data_parse_rbeat_rules / pl_rbeat_pct
 *   CHAIN_RULES       src/pl_com.c   c_data_save_chain_off_rules / c_data_parse_chain_off_rules / pl_chain_on
 *   NML_FROM_RULES    src/pl_com.c   c_data_save_nml_from_rules / c_data_parse_nml_from_rules / pl_nml_from_ck
 *   AIR_HIT_RULES     src/pl_bounce.c  c_data_save_bounce_rules / c_data_parse_bounce_rules / the row finder of pl_bounce.c
 *   GROUND_HIT_RULES  src/pl_bounce.c  (the same)
 *   PDS_RULES, PDS_OPTS, PDS_INSTALLS  src/pl_pds.c  c_data_save_pds / c_data_parse_pds / the loops of pl_pds.c
 * Three more rows have a file and no marker: the bounce_rules[] declaration of src/pl_bounce.c (a declaration pattern), and
 * atck_gauge_tbl and the pl_gauge_add line of src/pl_act.c.
 *
 * The four files are listed by their own ids in Save's order (pl_act, pl_bounce, pl_com, pl_pds), each in both spellings:
 * the move editor's Save, Test in Game, baseline, drafts and undo name them through it (editor/app_areas.h).
 * What is not here: the data files' names (data/char_XX.c and the others), the files whose sites are read by name
 * (char_props_read_site_files, state_groups.c: not regions) and the tests' sample roots. */
#ifndef MVC2TOOLS_SRC_REGIONS_H
#define MVC2TOOLS_SRC_REGIONS_H

#include "util.h"

typedef enum { SRC_FILE_ACT, SRC_FILE_BOUNCE, SRC_FILE_COM, SRC_FILE_PDS, SRC_FILE_COUNT } SrcFileId;

typedef struct {
    const char *slash; /* "src/pl_com.c": repo-relative, forward slashes */
    const char *back;  /* "src\\pl_com.c": as the editor's journal manifest and Test in Game spell it */
} SrcFile;

/* The four files in Save's order, indexed by SrcFileId. */
extern const SrcFile src_files[SRC_FILE_COUNT];

typedef enum {
    SRC_REGION_CANCEL_RULES,
    SRC_REGION_NML_CANCEL_RULES,
    SRC_REGION_RBEAT_CHAIN_LEN,
    SRC_REGION_REVERSE_BEAT,
    SRC_REGION_CHAIN_RULES,
    SRC_REGION_NML_FROM_RULES,
    SRC_REGION_AIR_HIT_RULES,
    SRC_REGION_GROUND_HIT_RULES,
    SRC_REGION_PDS_RULES,
    SRC_REGION_PDS_OPTS,
    SRC_REGION_PDS_INSTALLS,
    /* no markers: the file only */
    SRC_REGION_BOUNCE_RULES_DECL, /* static const BOUNCE_RULE bounce_rules[] = { ... }; */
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

/* The text of root/rel (line ends as util_read_text gives them) with every line `#include "rules/NAME.h"` replaced by that
 * file's text (found beside rel), as the compiler sees a table whose rows are in a file of their own. For a reader that
 * needs a table's head and its rows in one text (hit_audit, rule_rows). Each file spliced in is pushed to *included as a
 * repo-relative path (NULL: not wanted). NULL when rel cannot be read; an include that cannot be read stays as it is. */
char *src_read_spliced(const char *root, const char *rel, StrList *included);

#endif
