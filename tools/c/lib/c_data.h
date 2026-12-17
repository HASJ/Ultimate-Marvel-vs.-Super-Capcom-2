/* c_data: the reader, compiler and writer of a character's source data (the data files, include/plXX_def.h,
 * src/s_plXX.c), ported from tools/move_editor/c_data.py.
 *
 * The Python dataclasses become structs with the same field names in the same order. Python ints are
 * int64_t; where one would grow past 64 bits, or where Python would raise (ValueError from int(),
 * IndexError, KeyError, struct.error), the program stops with util_die, so a difference from the Python
 * is never silent. The one exception is a missing source file or a missing array in a source file,
 * which the parsers and load_character report as a false return with a malloc'ed message in *err (the
 * Python raises FileNotFoundError or ValueError there). On such a return the half-built data is
 * leaked, not freed.
 *
 * Strings are ASCII (a byte above 0x7f in a source file stops the program). Every string a function
 * returns or stores is malloc'ed and owned by the struct that holds it. Every pattern goes through
 * pyre with its Python text.
 *
 * Dict fields: a Python dict keyed by str is a StrMap (insertion order kept). A dict keyed by int is an
 * IntStrMap, and a dict keyed by (int, int) is a vector of PairIntList, both in insertion order and
 * searched linearly (they hold under a few hundred entries). A saver writes with the line ends its file has now
 * (CRLF when the file holds a CR, else LF; a new file gets LF), so a Save in a tree that holds LF changes no byte
 * but its own. */
#ifndef MVC2TOOLS_C_DATA_H
#define MVC2TOOLS_C_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "util.h"

typedef VEC(int64_t) IntVec;

/* ---- C_CONSTANTS, eval_c_int and the integer helpers ---- */

typedef struct {
    const char *name;
    int64_t value;
} CDataConst;

enum { C_DATA_N_C_CONSTANTS = 46 };
/* C_CONSTANTS in the Python order */
extern const CDataConst c_data_c_constants[C_DATA_N_C_CONSTANTS];

/* eval_c_int(expr, extra): false where Python raises ValueError from int(token, 0). extra is NULL or a StrMap of
 * name -> SmapVal.i. */
bool c_data_eval_c_int_try(const char *expr, const StrMap *extra, int64_t *out);
/* eval_c_int: dies where the Python raises. */
int64_t c_data_eval_c_int(const char *expr, const StrMap *extra);
int64_t c_data_to_s8(int64_t val);
int64_t c_data_to_u8(int64_t val);
int64_t c_data_to_s16(int64_t val);
/* _strip_c_comments: removes every C block comment (re.S, non-greedy), malloc'ed. */
char *c_data_strip_c_comments(const char *text);
/* _split_top_level_commas */
StrList c_data_split_top_level_commas(const char *text);

/* ---- the data classes ---- */

typedef struct {
    int64_t prm, ftype, ctr, end, spr, prio, shadow, atck, flag1, se, zoom, unk, flag2, rival, box;
    bool is_ef; /* kind: false is "CG_FRAME", true is "EF_FRAME" */
} CGFrame;

typedef enum { SEQ_ITEM_FRAME, SEQ_ITEM_NEXT, SEQ_ITEM_RAW } SeqItemKind;

/* SeqItem = CGFrame | CGNext | RawWord */
typedef struct {
    SeqItemKind kind;
    CGFrame frame;  /* SEQ_ITEM_FRAME */
    char *target;   /* SEQ_ITEM_NEXT: CGNext.target, a symbol name or "0" */
    int64_t value;  /* SEQ_ITEM_RAW: RawWord.value */
} SeqItem;
typedef VEC(SeqItem) SeqItemVec;

typedef struct {
    char *name;
    SeqItemVec items;
    char *comment;
} CharSequence;

typedef struct {
    int64_t atck_box, atck_box2, body_box0, body_box1, body_box2, body_box3, catch_box, catch_box2;
} FrameBox;

typedef struct {
    int64_t x, w, y, h;
} HitBox;

enum { C_DATA_HIT_DATA_FIELDS = 28 };

/* The 28 numeric fields are an array v[] and also named, in the Python field order (damage first, unk_1a_1 last). */
typedef struct {
    union {
        int64_t v[C_DATA_HIT_DATA_FIELDS];
        struct {
            int64_t damage, damage_type, atck_kind, damage_kind, piyo, hit_stop, sandbag_time, sleep_time, vector, power,
                atck_range, hit_mark, score, hit_se, shc, jug, range_box, range_box2, hit_flag, unk_13, guard_time, unk_15,
                catch_ng_time, abyss_jug, hit_cnt, cpu_answer_no, unk_1a_0, unk_1a_1;
        };
    };
    char *comment;
} HitData;

typedef struct {
    char *func_name;
    char *file_path;
    int64_t line_no;
    int64_t amount;
    char *move_hint;
    bool has_group; /* group is Python's None when false */
    int64_t group;
    IntVec anim_indices;
} WhiffGaugeEntry;

/* What a hit does to an opponent in the air, or to one on the ground, where that differs from its hit row, for one
 * version of its move: a row of air_hit_rules or of ground_hit_rules (src/rules/air_hit_rules.h, src/rules/ground_hit_rules.h). */
typedef struct {
    int64_t on;     /* the version has such a row */
    int64_t down;   /* 0 the hit row's own reaction, 1 a soft knockdown, 2 a hard one */
    int64_t launch; /* vector and power take the hit row's place (the table holds 0xff for both when 0) */
    int64_t vector, power;
} BounceAir;

/* A hit row's rules (src/rules/bounce_rules.h, air_hit_rules.h, ground_hit_rules.h): its bounce (a row of bounce_rules; prop 0: none), what it does to an
 * opponent in the air (air_hit_rules), for the light version of its move (air[0]) and the heavy (air[1]), and the same
 * for an opponent on the ground, standing or crouching (ground_hit_rules: ground[0] and ground[1]). An entry has at
 * least one of the three (c_data_bounce_rule_has_hit_rule says whether it has one of the last two). */
typedef struct {
    int64_t pl_type, atck_no, need_air, prop, no_fly_screen;
    double height;
    char *comment;
    BounceAir air[2];
    char *air_note; /* the comment of its air_hit_rules rows (malloc'ed, NULL: none) */
    BounceAir ground[2];
    char *ground_note; /* the comment of its ground_hit_rules rows (malloc'ed, NULL: none) */
} BounceRule;
typedef VEC(BounceRule) BounceVec;

/* The entry has a row of air_hit_rules or of ground_hit_rules: it stays when its bounce is taken away. */
bool c_data_bounce_rule_has_hit_rule(const BounceRule *r);
/* The knockdown ground_hit_rules gives the hit row for a version of its move (0 light, 1 heavy): 0 none (the hit row's
 * own reaction), 1 soft, 2 hard. */
int c_data_ground_down(const BounceRule *rules, size_t n, int64_t char_id, int64_t atck_no, int version);

enum { CANCEL_VERS_ALL = 0x0f };

typedef struct {
    int64_t pl_type;
    int64_t act_kind; /* 0 = atck_no, 1 = pl_sp_type */
    int64_t move_id;
    int64_t flags; /* 0x01=Jump, 0x02=Special, 0x04=Hyper */
    char *comment;
    uint8_t vers; /* LP, LK, HP, HK in bits 0 through 3; 0 means all. */
} CancelRule;
typedef VEC(CancelRule) CancelVec;

/* a row of rbeat_rules[] (src/rules/rbeat_rules.h): it overrides RBEAT_DEFAULT_PCT for one character */
typedef struct {
    int64_t pl_type;
    int64_t pct; /* 1..100: the hits after a reverse beat do pct percent; 0: reverse beat off */
    char *comment;
} RbeatRule;
typedef VEC(RbeatRule) RbeatVec;

/* a row of chain_off_rules[] (src/rules/chain_off_rules.h): the character's chains are off (its chain_tbl is never used) */
typedef struct {
    int64_t pl_type;
    char *comment;
} ChainOffRule;
typedef VEC(ChainOffRule) ChainOffVec;

/* a row of nml_from_rules[] (src/rules/nml_from_rules.h): the target normal tgt (NML_TGT), pressed with a stick class in dirs, may
 * be cancelled into from src (an atck_no); a target with rows takes a cancel only from a listed source */
typedef struct {
    int64_t pl_type, tgt, dirs, src;
    char *comment;
} NmlFromRule;
typedef VEC(NmlFromRule) NmlFromVec;

typedef struct {
    int64_t pl_type, atck_no;
    char *comment;
} PdsExemptRule;
typedef VEC(PdsExemptRule) PdsExemptVec;

typedef struct {
    int64_t pl_type, atck_no, group, free_uses;
    char *comment;
} PdsOptRule;
typedef VEC(PdsOptRule) PdsOptVec;

typedef struct {
    int64_t id;
    char *comment;
} PdsInstallRule;
typedef VEC(PdsInstallRule) PdsInstallVec;

typedef struct {
    PdsExemptVec exempt;
    PdsOptVec opts;
    PdsInstallVec installs;
} PdsData;

typedef struct {
    int64_t id;
    int64_t char_id;
    int64_t char_id2; /* -1 when single character; 0x39 (Bone Wolverine) for Wolverine */
    const char *sym;
    const char *label;
} PdsInstallDef;

typedef struct {
    int64_t group, anim_idx;
    char *seq_name;
    char *display_label;
    IntVec atck_candidates;
    /* whiff_entries share the objects of CharSourceData.whiff_gauges: pointers into that vector, which stays put once
     * load_character has built the actions */
    VEC(WhiffGaugeEntry *) whiff_entries;
    StrList routine_hints;
} ActionEntry;

typedef struct {
    int64_t row[8];
} SprPrm; /* a (int, int, int, int, int, int, int, int) tuple */

typedef struct {
    bool is_tbl; /* ("tbl", name) or ("seq", name) */
    char *name;
} DeclEntry;

typedef struct {
    int64_t key;
    char *val;
} IntStr;
typedef VEC(IntStr) IntStrMap; /* an int -> str dict in insertion order */

typedef struct {
    int64_t a, b; /* the (int, int) key */
    IntVec list;  /* the List[int] value */
} PairIntList;
typedef VEC(PairIntList) PairIntMap; /* a (int, int) -> List[int] dict in insertion order */

typedef VEC(FrameBox) FrameBoxVec;
typedef VEC(HitBox) HitBoxVec;
typedef VEC(HitData) HitDataVec;
typedef VEC(WhiffGaugeEntry) WhiffVec;

typedef struct {
    int64_t char_id;
    char *header_comment;
    /* The text inside the leading comment of data/hit_XX.c, frame_boxXX.c and hit_dtXX.c, as c_data_load_character reads
     * it (the explanatory header of the file). Its saver writes it back as it is; "" or NULL: the fixed header. */
    char *hit_header, *frame_box_header, *hit_dt_header;
    VEC(SprPrm) spr_prm;
    StrList char_tbl;
    StrMap group_tables; /* str -> StrList * (the table's targets) */
    StrMap sequences;    /* str -> CharSequence * */
    VEC(DeclEntry) decl_order;
    FrameBoxVec frame_boxes;
    HitBoxVec hit_boxes;
    HitDataVec hit_data;
    IntStrMap atck_names;
    IntStrMap sp_names;
    WhiffVec whiff_gauges;
    VEC(ActionEntry) actions;
    PairIntMap projectile_atck_map;
    int64_t orig_hit_dt_count;
} CharSourceData;

/* to_bytes: the packed size is returned (20 or 8 for a CGFrame, 16, 8 and 28 for the others); out must hold it. A value
 * that struct.pack would refuse (spr outside int32, a HitBox field outside int16) stops the program. */
size_t c_data_cgframe_to_bytes(const CGFrame *f, uint8_t out[20]);
size_t c_data_cgframe_byte_size(const CGFrame *f);
void c_data_frame_box_to_bytes(const FrameBox *fb, uint8_t out[16]);
void c_data_hit_box_to_bytes(const HitBox *hb, uint8_t out[8]);
bool c_data_hit_box_is_zero(const HitBox *hb);
void c_data_hit_data_to_bytes(const HitData *hd, uint8_t out[28]);
bool c_data_hit_data_is_empty(const HitData *hd);
size_t c_data_seq_byte_size(const CharSequence *seq);
/* CharSequence.frames(): the CGFrame items in order, as pointers into seq->items (free the array only). */
CGFrame **c_data_seq_frames(const CharSequence *seq, size_t *n);

void c_data_free(CharSourceData *d); /* release everything a load_character filled in */
/* Deep-copy / free helpers for editor undo snapshots (n == 0 returns an empty zeroed vector). */
SeqItemVec c_data_seq_items_copy(const SeqItem *items, size_t n);
void c_data_seq_items_free(SeqItemVec *v);
FrameBoxVec c_data_frame_boxes_copy(const FrameBox *v, size_t n);
HitBoxVec c_data_hit_boxes_copy(const HitBox *v, size_t n);
HitDataVec c_data_hit_data_copy(const HitData *v, size_t n);
void c_data_hit_data_free(HitDataVec *v);
BounceVec c_data_bounce_rules_copy(const BounceRule *v, size_t n);
void c_data_bounce_rules_free(BounceVec *v);
/* frees the three strings of one rule (comment, air_note, ground_note), not the struct */
void c_data_bounce_rule_free_text(BounceRule *r);
CancelVec c_data_cancel_rules_copy(const CancelRule *v, size_t n);
void c_data_cancel_rules_free(CancelVec *v);
IntVec c_data_intvec_copy(const int64_t *v, size_t n);
const char *c_data_char_name(int64_t char_id, char *buf, size_t buf_size); /* CHAR_BY_ID.get(id, (f"pl{id:02x}", ""))[0] */

/* ---- the int-keyed dicts ---- */

const char *c_data_intstr_get(const IntStrMap *m, int64_t key); /* NULL when absent */
void c_data_intstr_set(IntStrMap *m, int64_t key, const char *val); /* an existing key keeps its place */
void c_data_intstr_free(IntStrMap *m);

/* ---- editing helpers ---- */

/* count_frame_box_users: the names (copies) of the sequences that hold a frame with box == fb_idx, in dict order. */
StrList c_data_count_frame_box_users(const CharSourceData *d, int64_t fb_idx);
/* One frame that names a FrameBox row: its sequence (name and record, borrowed from d->sequences), the frame's index in
 * the sequence's items and its number among the sequence's frames, from 0. */
typedef struct {
    const char *name;
    const CharSequence *seq;
    size_t item, frame;
} CDataBoxUse;
typedef VEC(CDataBoxUse) CDataBoxUses;
/* Every frame of every sequence with box == fb_idx, in dict order and frame order (count_frame_box_users names each
 * sequence once). The caller frees the vector (VEC_FREE). */
CDataBoxUses c_data_frame_box_uses(const CharSourceData *d, int64_t fb_idx);
/* count_hit_box_users: the frame_box indices that reference hb_idx (low 13 bits); empty for hb_idx <= 0. */
IntVec c_data_count_hit_box_users(const CharSourceData *d, int64_t hb_idx);
/* allocate_hit_box: initial may be NULL (HitBox(-40, 25, -55, 20)). Returns the slot index. */
int64_t c_data_allocate_hit_box(CharSourceData *d, const HitBox *initial);
/* clone_frame_box: appends a copy of row fb_idx (a zero row when out of range) and returns the new index. */
int64_t c_data_clone_frame_box(CharSourceData *d, int64_t fb_idx);

/* ---- parsing ---- */

/* The parsers return false with a malloc'ed message in *err when the source file is missing or lacks its array. */

/* parse_pl_def_h: atck_names, sp_names and defs (str -> SmapVal.i). Each is initialised here; a missing header gives the
 * three starting values. */
void c_data_parse_pl_def_h(const char *root, int64_t char_id, IntStrMap *atck_names, IntStrMap *sp_names, StrMap *defs);
/* _parse_char_c: fills header_comment, spr_prm, char_tbl, group_tables, sequences and decl_order of d. */
bool c_data_parse_char_c(const char *path, int64_t char_id, CharSourceData *d, char **err);
bool c_data_parse_frame_box_c(const char *path, FrameBoxVec *out, char **err);
bool c_data_parse_hit_c(const char *path, HitBoxVec *out, char **err);
bool c_data_parse_hit_dt_c(const char *path, HitDataVec *out, char **err);
/* _scan_s_pl_and_shl: whiffs, anim_to_atck (the projectile map) and anim_to_hints (the PairStrList of the hints). */
typedef struct {
    int64_t a, b;
    StrList list;
} PairStrList;
typedef VEC(PairStrList) PairStrMap;
void c_data_scan_s_pl_and_shl(const char *root, int64_t char_id, const StrMap *defs, WhiffVec *whiffs, PairIntMap *anim_to_atck,
                              PairStrMap *anim_to_hints);
void c_data_pair_str_map_free(PairStrMap *m);
/* load_character: *out is filled on true. */
bool c_data_load_character(const char *root, int64_t char_id, CharSourceData *out, char **err);

/* ---- compiling Parts 5 to 8 ---- */

/* The result is malloc'ed and *len is its length. */
uint8_t *c_data_compile_char_bin(const CharSourceData *d, size_t *len);
uint8_t *c_data_compile_frame_box_bin(const FrameBox *v, size_t n, size_t *len);
uint8_t *c_data_compile_hit_box_bin(const HitBox *v, size_t n, size_t *len);
/* min_rows is 128 in the Python's default */
uint8_t *c_data_compile_hit_data_bin(const HitData *v, size_t n, size_t min_rows, size_t *len);

/* ---- the code tables: atck_gauge_tbl, bounce_rules, cancel_rules, chain tables ---- */

/* parse_atck_gauge_tbl: fills vals, returns the 1-based line (-1 and 2, 6, 8, 8 when the table is not found). */
int64_t c_data_parse_atck_gauge_tbl(const char *root, IntVec *vals);
bool c_data_save_atck_gauge_tbl(const char *root, const int64_t *values, size_t n);
/* save_whiff_gauge_entry: false when the line is out of range or holds no pl_gauge_add call. */
bool c_data_save_whiff_gauge_entry(WhiffGaugeEntry *entry, int64_t new_amount);
void c_data_parse_bounce_rules(const char *root, BounceVec *out);
bool c_data_save_bounce_rules(const char *root, const BounceRule *rules, size_t n);
void c_data_parse_cancel_rules(const char *root, CancelVec *out);
bool c_data_save_cancel_rules(const char *root, const CancelRule *rules, size_t n);
/* rbeat_rules[] between REVERSE_BEAT_BEGIN and REVERSE_BEAT_END (override rows; pct 0 turns reverse beat off); the
 * save rewrites that region only (false when the file or the markers are missing) */
void c_data_parse_rbeat_rules(const char *root, RbeatVec *out);
int64_t c_data_parse_rbeat_default(const char *root, int64_t char_id, int64_t air[2]); /* char_id's default percent on the ground (air: normal and super jump), -1 if missing */
bool c_data_save_rbeat_rules(const char *root, const RbeatRule *rules, size_t n);
RbeatVec c_data_rbeat_rules_copy(const RbeatRule *v, size_t n);
void c_data_rbeat_rules_free(RbeatVec *v);
/* chain_off_rules[] between CHAIN_RULES_BEGIN and CHAIN_RULES_END, and nml_from_rules[] between NML_FROM_RULES_BEGIN
 * and NML_FROM_RULES_END: read and saved as rbeat_rules[] are (the save rewrites its region only, with the file's line
 * ends; false when the file or the markers are missing) */
void c_data_parse_chain_off_rules(const char *root, ChainOffVec *out);
bool c_data_save_chain_off_rules(const char *root, const ChainOffRule *rules, size_t n);
ChainOffVec c_data_chain_off_rules_copy(const ChainOffRule *v, size_t n);
void c_data_chain_off_rules_free(ChainOffVec *v);
void c_data_parse_nml_from_rules(const char *root, NmlFromVec *out);
bool c_data_save_nml_from_rules(const char *root, const NmlFromRule *rules, size_t n);
NmlFromVec c_data_nml_from_rules_copy(const NmlFromRule *v, size_t n);
void c_data_nml_from_rules_free(NmlFromVec *v);
const PdsInstallDef *c_data_pds_install_defs(size_t *out_n);
const PdsInstallDef *c_data_pds_install_for_char(int64_t char_id);
const PdsInstallDef *c_data_pds_install_by_id(int64_t id);
void c_data_parse_pds(const char *root, PdsData *out);
bool c_data_save_pds(const char *root, const PdsData *pds);
PdsData c_data_pds_copy(const PdsData *src);
void c_data_pds_free(PdsData *pds);
bool c_data_pds_equal(const PdsData *a, const PdsData *b);
/* parse_chain_tables: name -> IntVec * (4 values), in insertion order. */
void c_data_parse_chain_tables(const char *root, int64_t char_id, StrMap *out);
void c_data_free_chain_tables(StrMap *m);

/* NULL, or why a comment cannot be written into a source region or a data file: it holds a comment end, a control
 * character or a byte above 0x7f. A backslash is fine (the writers escape it). The savers die with that reason and the
 * row's character before they write the file; NULL is no comment. */
const char *c_data_comment_problem(const char *text);

/* ---- the C writers ---- */

/* The _fmt_* helpers return malloc'ed strings. */
char *c_data_fmt_damage_type(int64_t v);
char *c_data_fmt_atck_kind(int64_t v);
char *c_data_fmt_damage_kind(int64_t v);
char *c_data_fmt_hit_mark(int64_t v);
char *c_data_fmt_score(int64_t v);
char *c_data_fmt_hit_se(int64_t v);
char *c_data_fmt_hit_flag(int64_t v);
char *c_data_fmt_cpu_ans(int64_t v);
char *c_data_fmt_cg_byte_hex(int64_t v);
char *c_data_fmt_end_flag(int64_t v);
char *c_data_fmt_atck_phase(int64_t v);
char *c_data_fmt_se(int64_t v);

/* save_hit_c, save_frame_box_c, save_hit_dt_c and save_char_c write data/<name>XX.c under root and return the path
 * (malloc'ed). */
char *c_data_save_hit_c(const char *root, const CharSourceData *d);
char *c_data_save_frame_box_c(const char *root, const CharSourceData *d);
char *c_data_save_hit_dt_c(const char *root, const CharSourceData *d);
char *c_data_save_char_c(const char *root, const CharSourceData *d);

#endif
