/* rule_rows: the mod's 17 rule tables of the game's source (src/pl_com.c, src/pl_bounce.c, src/pl_pds.c), read as text, so
 * that a move of their rows into files of their own (src/rules/NAME.h, item C1) can be proved to change nothing the tools see.
 *
 * - rule_rows_read: the rows of one table, comments cut and white space collapsed, one row a string, as the compiler sees them
 *   (the file is read with its `#include "rules/NAME.h"` lines spliced in: src_read_spliced). Independent of every reader
 *   of the tools and of the marker regions.
 * - rule_rows_dump: one text file per table (NAME.txt, one row a line, the sentinel included) and, for the tables a tool
 *   reads, one file of what that reader returns (reader_NAME.txt), into a folder. Two dumps of trees that differ only in
 *   where the rows are written are equal, file by file.
 * - rule_rows_dups: the same-key check. A first-match table whose two rows have the same key lets the first win and the
 *   second never run: a union merge of two branches' rows keeps both, so this finds it; rbeat_chain_len is indexed by
 *   pl_type, so its rows must follow the types in order (the hex number each row's comment starts with).
 *
 * The table list below is the one place that names the 17 tables; the file each one is in comes from lib/src_regions.h. */
#ifndef MVC2TOOLS_RULE_ROWS_H
#define MVC2TOOLS_RULE_ROWS_H

#include <stdbool.h>
#include <stddef.h>

#include "src_regions.h"
#include "util.h"

typedef enum {
    RULE_CANCEL_RULES,
    RULE_NML_CANCEL_RULES,
    RULE_RBEAT_CHAIN_LEN,
    RULE_RBEAT_RULES,
    RULE_CHAIN_OFF_RULES,
    RULE_NML_FROM_RULES,
    RULE_RBEAT_CMD_NMLS,
    RULE_BOUNCE_RULES,
    RULE_LAUNCH_RULES,
    RULE_HARD_DOWN_RULES,
    RULE_SOFT_DOWN_RULES,
    RULE_AIR_HIT_RULES,
    RULE_GROUND_HIT_RULES,
    RULE_CATCH_BOUNCE_RULES,
    RULE_PDS_RULES,
    RULE_PDS_MOVE_OPTS,
    RULE_PDS_EXEMPT_INSTALLS,
    RULE_COUNT
} RuleTableId;

/* How the game reads the rows. */
typedef enum {
    RULE_ORDER_FREE,  /* any row that matches decides: the order does not matter */
    RULE_FIRST_MATCH, /* the first row that matches decides: the order is the rule */
    RULE_POSITION     /* the row's position is its key (rbeat_chain_len, by pl_type) */
} RuleOrder;

typedef struct {
    const char *name; /* "cancel_rules" */
    const char *decl; /* "cancel_rules[]": what the table's declaration is searched by (before ` = {`) */
    SrcFileId head;   /* the engine file that holds its declaration, its sentinel and, after the move, the include */
    RuleOrder order;
} RuleTable;

extern const RuleTable rule_tables[RULE_COUNT];

typedef struct {
    char *text;    /* the row without comments, white space collapsed: "{ PL_KEN, 1, 0, 0x06 }" */
    char *comment; /* the comment after the row on its line, without its brackets and edge spaces ("" if none) */
} RuleRow;
typedef VEC(RuleRow) RuleRows;

/* Reads the table's rows (the sentinel row included) into *out (empty on false). False when root's head file or the
 * table's declaration is missing. */
bool rule_rows_read(const char *root, RuleTableId id, RuleRows *out);
void rule_rows_free(RuleRows *rows);

/* Writes the dump of root into dir (made if missing): NAME.txt for each of the 17 tables, and reader_NAME.txt for the readers
 * (cancel_rules, nml_cancel_rules, rbeat_chain_len, rbeat_rules, chain_off_rules, nml_from_rules, bounce (the three
 * tables of c_data_parse_bounce_rules), pds, hit_audit). A table that cannot be read gives an empty file whose first line
 * says so ("# not found"). False, with a message in *err, when a file cannot be written. */
bool rule_rows_dump(const char *root, const char *dir, char **err);

/* The same-key check over root's 17 tables: one line in *out for each finding (table, the two rows' numbers, their text).
 * Returns the number of findings; a table that cannot be read is a finding too. */
size_t rule_rows_dups(const char *root, StrList *out);

#endif
