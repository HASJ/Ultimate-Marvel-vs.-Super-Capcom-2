/* frame_data: the frame-data engine of tools/move_editor/frame_data.py. This header holds the loader half (Task FD0): a
 * character's animation rows, frame boxes and hit data, read from the disc's PLXX_DAT.BIN or from the data source files,
 * and the two row tests frame_duration and frame_is_active. The timing half follows in a later task.
 *
 * Python ints are int64_t. A Python dict keyed by int is an FdI64Map (insertion order kept, hashed); a dict keyed by
 * (group, anim) is an FdI64Map keyed by frame_data_ga_key(group, anim). Where the Python raises on a file (a missing or
 * unreadable file, a file that is too small, a source array that is not found), the loader returns an FdStatus and a
 * malloc'ed error text; frame_data_status_exc names the Python exception. Where the Python would raise on data it has
 * read (KeyError, IndexError, struct.error), the program stops with util_die, so a difference is never silent.
 *
 * Two places differ from the Python's object model, neither of which the Python's output shows:
 * - The Python's anims share one list between the (group, anim) keys that point at one sequence, and from_char_data's
 *   view shares the source's CGFrame, FrameBox and HitData objects with the CharSourceData. The C copies them, so an
 *   edit of the CharSourceData after from_char_data does not show in the view.
 * - The Python's group_tables share one list between the groups whose char_tbl entries are equal (`_is_alias_group`
 *   tests that identity with `is`). The C keeps the lists once in FdGroupTables.lists and gives each group the index of
 *   its list, so the identity is an equal index. */
#ifndef MVC2TOOLS_FRAME_DATA_H
#define MVC2TOOLS_FRAME_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "c_data.h"
#include "util.h"

/* ---- the constants of frame_data.py lines 63 to 76 ---- */

#define FRAME_DATA_SPR_PRM_ROWS_SENTINEL 32
#define FRAME_DATA_SPR_PRM_ROWS 16
#define FRAME_DATA_SPR_PRM_ROW_BYTES 16
#define FRAME_DATA_CG_FRAME_SIZE 20
#define FRAME_DATA_EF_FRAME_SIZE 8
#define FRAME_DATA_ANIM_GROUPS 29
#define FRAME_DATA_GROUP_EFFECT 23
#define FRAME_DATA_FIRST_EXTRA_GROUP 27
#define FRAME_DATA_GROUP_DAMAGE 13
#define FRAME_DATA_MAX_FRAMES 256
#define FRAME_DATA_HOLD_DUR 30
#define FRAME_DATA_CHAR_SENTINEL 0x34
enum { FRAME_DATA_N_EF_GROUPS = 3 };
extern const int64_t frame_data_ef_groups[FRAME_DATA_N_EF_GROUPS]; /* EF_GROUPS = (23, 27, 28) */
bool frame_data_is_spr_char_id(int64_t char_id);                   /* char_id in SPR_CHAR_IDS ({CHAR_SENTINEL}) */

/* ---- an int -> int dict in insertion order ---- */

typedef struct {
    int64_t key, val;
} FdI64Pair;

/* A zeroed struct is an empty map. Keys are never deleted. */
typedef struct {
    FdI64Pair *ent; /* the entries in insertion order */
    size_t n, cap;
    uint32_t *slots; /* open addressing: entry index + 1, 0 for empty */
    size_t nslots;
} FdI64Map;

bool frame_data_map_get(const FdI64Map *m, int64_t key, int64_t *out); /* false when absent; out may be NULL */
bool frame_data_map_has(const FdI64Map *m, int64_t key);
void frame_data_map_set(FdI64Map *m, int64_t key, int64_t val); /* an existing key keeps its place */
void frame_data_map_free(FdI64Map *m);
void frame_data_map_copy(FdI64Map *dst, const FdI64Map *src); /* dst must be uninitialised; keeps the order */

/* The key of a (group, anim) tuple: group << 32 | anim. Both must be in 0 .. 2^31 - 1 (the program stops otherwise). */
int64_t frame_data_ga_key(int64_t group, int64_t anim);
int64_t frame_data_ga_group(int64_t key);
int64_t frame_data_ga_anim(int64_t key);

/* ---- the data ---- */

typedef VEC(CGFrame) FdFrames;
typedef VEC(SprPrm) FdSprPrmVec;

/* group_tables: Dict[int, List[int]] (group -> animation offsets). */
typedef struct {
    int64_t group;
    size_t list; /* index into FdGroupTables.lists; two groups with one index share the Python's list object */
} FdGroup;

typedef struct {
    VEC(IntVec) lists;
    VEC(FdGroup) groups; /* in the dict's order */
    FdI64Map index;      /* group -> position in groups */
} FdGroupTables;

/* group_tables[g], NULL when g is not a key */
const IntVec *frame_data_group_table(const FdGroupTables *gt, int64_t group);
void frame_data_group_tables_free(FdGroupTables *gt);

/* anims: Dict[Tuple[int, int], List[CGFrame]] */
typedef struct {
    int64_t group, anim;
    FdFrames frames;
} FdAnim;

typedef struct {
    VEC(FdAnim) v;  /* in the dict's order */
    FdI64Map index; /* frame_data_ga_key -> position in v */
} FdAnims;

const FdAnim *frame_data_anims_get(const FdAnims *a, int64_t group, int64_t anim); /* NULL when absent */
void frame_data_anims_free(FdAnims *a);

/* The (rows, start, loop) triple that read_flat_rows_binary and read_flat_rows_source return. */
typedef struct {
    FdFrames rows;
    FdI64Map start; /* frame_data_ga_key(group, anim) -> flat index of the animation's row 0 */
    FdI64Map loop;  /* flat index of an END row -> flat index it goes on from, -1 for none */
} FdFlatRows;

void frame_data_flat_rows_free(FdFlatRows *f);

/* PlDatCharData: every field of the Python dataclass, in its order. */
typedef struct {
    int64_t char_id;
    const char *source; /* "binary" or "source" (static strings) */
    FdSprPrmVec spr_prm;
    IntVec char_tbl; /* empty for the source */
    FdGroupTables group_tables;
    FdAnims anims;
    FrameBoxVec frame_boxes;
    HitDataVec hit_data; /* every comment malloc'ed */
    char *path;          /* NULL is None */
    FdFrames rows;
    FdI64Map start;
    FdI64Map loop;
    bool has_image; /* false is None */
    uint8_t *image; /* Part 5 (malloc'ed, image_len bytes, NULL when empty) */
    size_t image_len;
    HitBoxVec hit_boxes; /* source geometry for explicit catch previews */
    FdI64Map omega_short_box; /* slot 30: bounded CHAR_DATA cast of Strike head's EF row */
} FdPlDatCharData;

void frame_data_free(FdPlDatCharData *d);

/* The methods of PlDatCharData. */
const FdFrames *frame_data_frames(const FdPlDatCharData *d, int64_t group, int64_t anim); /* an empty list when absent */
bool frame_data_has_anim(const FdPlDatCharData *d, int64_t group, int64_t anim);
FrameBox frame_data_frame_box(const FdPlDatCharData *d, int64_t idx); /* a zero FrameBox when out of range */
const HitData *frame_data_hit(const FdPlDatCharData *d, int64_t atck_no); /* NULL is None */
int64_t frame_data_anim_count(const FdPlDatCharData *d, int64_t group);

/* ---- the binary reader ---- */

/* _parse_cg_frame and _parse_ef_frame: the row at buf[pos]; the program stops where struct.unpack_from would raise. */
CGFrame frame_data_parse_cg_frame(const uint8_t *buf, size_t len, int64_t pos);
CGFrame frame_data_parse_ef_frame(const uint8_t *buf, size_t len, int64_t pos);
/* _read_frames: false is the Python's None. limit < 0 is limit=None. On true, frames holds the rows (it is cleared
 * first), *end the end position and *ended whether an END_OF_DATA row ended them. size is 20 or 8. */
bool frame_data_read_frames(const uint8_t *buf, size_t len, int64_t off, int64_t size, int64_t limit, FdFrames *frames,
                            int64_t *end, bool *ended);
/* _read_char_tbl: out is cleared first. */
void frame_data_read_char_tbl(const uint8_t *buf, size_t len, int64_t spr_end, IntVec *out);
/* _read_group_tables: out must be zeroed. */
void frame_data_read_group_tables(const uint8_t *buf, size_t len, const int64_t *char_tbl, size_t n_char_tbl,
                                  FdGroupTables *out);
/* _is_alias_group: the program stops when g is not a key (the Python's KeyError). */
bool frame_data_is_alias_group(const FdGroupTables *gt, int64_t g);

/* read_char_part: the (spr_prm, char_tbl, group_tables, anims) tuple. */
typedef struct {
    FdSprPrmVec spr_prm;
    IntVec char_tbl;
    FdGroupTables group_tables;
    FdAnims anims;
} FdCharPart;

void frame_data_read_char_part(const uint8_t *buf, size_t len, int64_t char_id, FdCharPart *out); /* out is overwritten */
void frame_data_char_part_free(FdCharPart *p);

void frame_data_read_flat_rows_binary(const uint8_t *buf, size_t len, const FdGroupTables *gt, const FdAnims *anims,
                                      FdFlatRows *out);
void frame_data_read_flat_rows_source(const CharSourceData *cd, const FdAnims *anims, FdFlatRows *out);
void frame_data_read_frame_boxes(const uint8_t *buf, size_t len, FrameBoxVec *out); /* out is cleared first */
void frame_data_read_hit_data(const uint8_t *buf, size_t len, HitDataVec *out);     /* out is cleared first; comments "" */
void frame_data_hit_data_free(HitDataVec *v);                                        /* frees the comments and the array */

/* ---- loading ---- */

typedef enum {
    FD_OK = 0,
    FD_ERR_NOT_FOUND, /* FileNotFoundError: a data file of the source fallback is missing */
    FD_ERR_VALUE,     /* ValueError: a PLXX_DAT.BIN under 64 bytes, or an array the source reader does not find */
    FD_ERR_OS         /* OSError (another subclass than FileNotFoundError): a PLXX_DAT.BIN that exists but cannot be read */
} FdStatus;

const char *frame_data_status_exc(FdStatus st); /* "ok", "FileNotFoundError", "ValueError" or "OSError" */

char *frame_data_default_disc_dir(const char *repo_root);           /* <root>/ports/build-dist/disc, malloc'ed */
char *frame_data_pl_dat_path(int64_t char_id, const char *disc_dir); /* <disc>/PLXX_DAT.BIN (upper-case hex), malloc'ed */

/* load_char_binary: disc_dir NULL or "" is the default disc folder. On FD_OK *out is filled; otherwise *err holds a
 * malloc'ed text and *out is zeroed. */
FdStatus frame_data_load_char_binary(const char *repo_root, int64_t char_id, const char *disc_dir, FdPlDatCharData *out,
                                     char **err);
/* from_char_data: *out is filled from copies of cd's rows, boxes and hit data. */
void frame_data_from_char_data(int64_t char_id, const CharSourceData *cd, FdPlDatCharData *out);

/* ---- the row tests ---- */

/* frame_duration: the ticks of one row; *is_hold (may be NULL) is the hold sentinel flag. */
int64_t frame_data_frame_duration(const CGFrame *fr, int64_t hold_dur, bool *is_hold);
bool frame_data_frame_is_active(const CGFrame *fr, const FrameBox *frame_boxes, size_t n_frame_boxes, bool count_atk_flag);

/* ==== Task FD1: the timing of a sequence, the advantage, the assists and the timers (frame_data.py lines 471 to 617
 * and 907 to 1810; compute_move_timing is at the end of this header, the command normals in frame_data_cmd.h) ====
 *
 * A Python Optional[int] is a has_ flag beside the int. Where the Python raises on data it has read, the program stops
 * with util_die, as in the loader half. */

/* ---- frame_data_timing.c: TimingResult, compute_sequence_timing, the move chain, the invulnerability ---- */

typedef struct {
    int64_t ticks, prm, end;
} FdRow; /* one (ticks, prm, end flag) tuple of TimingResult.rows */
typedef VEC(FdRow) FdRows;

/* TimingResult: every field of the dataclass, in its order. chain_note and flash_cite are malloc'ed (never NULL once
 * initialised). image is borrowed (TimingResult shares the PlDatCharData's bytes); has_image false is None. */
typedef struct {
    bool has_startup;
    int64_t startup;
    int64_t active, active_hits, active_gaps, recovery, total, last_active_end, hit_tick, run_count, frame_count;
    bool hold_before_active, hold_after_active, has_hold;
    int64_t recovery_legacy;
    bool projectile;
    char *chain_note;
    FdRows rows;
    int64_t hit_row;
    char *flash_cite;
    int64_t eff_start;
    bool has_raw_recovery;
    int64_t raw_recovery;
    bool has_image;
    const uint8_t *image;
    size_t image_len;
    int64_t image_ofs;
} FdTiming;

void frame_data_timing_init(FdTiming *t); /* TimingResult(): the defaults */
void frame_data_timing_free(FdTiming *t);
void frame_data_timing_copy(FdTiming *dst, const FdTiming *src); /* dst must be uninitialised */
bool frame_data_timing_is_attack(const FdTiming *t);
int64_t frame_data_timing_remaining(const FdTiming *t);

/* compute_sequence_timing: *out is initialised here. */
void frame_data_compute_sequence_timing(const CGFrame *frames, size_t n_frames, const FrameBox *frame_boxes, size_t n_boxes,
                                        int64_t hold_dur, bool count_atk_flag, FdTiming *out);
/* _first_tick_spent: *out is initialised here. False where the Python returns t itself (out is then a copy of t). */
bool frame_data_first_tick_spent(const FdTiming *t, FdTiming *out);
void frame_data_shifted(const FdTiming *t, int64_t ticks, FdTiming *out); /* _shifted; *out is initialised here */

typedef struct {
    int64_t group, anim;
    bool eff;
} FdState; /* one (group, anim, is_effect) of a move's states */

typedef struct {
    int64_t group, anim;
} FdGA;
typedef VEC(FdGA) FdGAVec;

typedef struct {
    int64_t first, last;
} FdSpan;
typedef VEC(FdSpan) FdSpanVec;

bool frame_data_body_free(const FrameBox *fb); /* _body_free */
/* move_chain and invuln_spans: out is cleared first. */
void frame_data_move_chain(const FdPlDatCharData *d, const FdState *states, size_t n_states, int64_t hold_dur, FdGAVec *out);
void frame_data_invuln_spans(const FdPlDatCharData *d, const FdState *states, size_t n_states, int64_t hold_dur,
                             FdSpanVec *out);
char *frame_data_invuln_label(const FdSpan *spans, size_t n); /* malloc'ed */
/* damage_durations: anim -> ticks of group 13, in the anims' order; out must be zeroed. */
void frame_data_damage_durations(const FdPlDatCharData *d, FdI64Map *out);

/* ---- frame_data_adv.c: code defense, reactions, the hit stop, the advantage, the properties ---- */

typedef struct {
    char *name;
    StrList list;
} FdNamedList; /* one str -> List[str] entry */
typedef VEC(FdNamedList) FdNamedLists;
void frame_data_named_lists_free(FdNamedLists *l);

/* _function_bodies: name -> body, in the dict's order (a later definition of a name replaces the body in place). */
void frame_data_function_bodies(const char *src, StrMap *out); /* out is initialised here; values are malloc'ed char * */
void frame_data_function_bodies_free(StrMap *m);
/* code_defense: {move macro: flags}; out is cleared first. */
void frame_data_code_defense(const char *repo_root, int64_t char_id, int64_t depth, FdNamedLists *out);

/* The reaction a hit row's hit has in the game, where the rule tables of src/pl_bounce.c change the row's own
 * (pl_bounce_on_damage_pre), on a standing opponent and at the move's first use in a combo: a bounce that needs no
 * airborne opponent (a rule of bounce_rules) makes it the launch without the air recovery (2), ending in a hard
 * knockdown where hard_down_rules has the row (given as 21); without a bounce, a row of soft_down_rules makes it 2
 * as well. A hold, a dizzy and a snapback (3, 5, 6, 12, 19) take no bounce. ground_down: the knockdown ground_hit_rules
 * gives the row for the version asked (c_data_ground_down: 0 none, 1 soft, 2 hard): where the reaction ends lying
 * down it reads 2 or, hard, 21. */
int64_t frame_data_rule_reaction(int64_t char_id, int64_t atck_no, int64_t dm_no, const BounceRule *rules, size_t n_rules,
                                 bool soft_down, bool hard_down, int ground_down);
/* The same for an opponent in the air. air_dm is the reaction whose standing handler the air stance gives dm_no
 * (dm_tbl's third row, src/pl_dmg.c: a push-back launches, a sweep is the launch without the air recovery), -1 when it
 * has none of its own. Any bounce of bounce_rules applies, one that needs an airborne opponent included. The knockdown
 * of air_hit_rules is not in it: it hangs on the move's version, and the row's properties name it (Soft KD vs Air,
 * Hard KD vs Air). */
int64_t frame_data_air_reaction(int64_t char_id, int64_t atck_no, int64_t dm_no, int64_t air_dm, const BounceRule *rules,
                                size_t n_rules, bool soft_down, bool hard_down);


/* The reactions of a character's hit rows, known by their place among them: dm[i] is what rows[i]'s hit does. While
 * one is in use, dm_no_of and reaction_tag answer from it for a hit row of `rows` (and so do the on-hit column and
 * the properties). frame_data_reactions_use returns the one it replaces (NULL: none), to be put back.
 * dm_heavy: the same for the heavy version of the row's move, where a rule gives the two versions another knockdown
 * (ground_hit_rules' level column); NULL: every row is as dm says. dm is the light version's, and what a row whose
 * move has no version reads. */
typedef struct {
    const HitData *rows;
    size_t n;
    uint8_t *dm;
    uint8_t *dm_heavy;
    uint8_t *dm_air;
    uint8_t *dm_down;
} FdReactions;
const FdReactions *frame_data_reactions_use(const FdReactions *reactions);
/* The version of the move dm_no_of and reaction_tag answer for while a row is built (0 light, else heavy). Returns
 * the one it replaces, to be put back. */
int frame_data_reactions_version(int version);
/* dm_no_of: the hit's reaction: the row's own number, or its place's in the reactions in use, for the version in
 * use. dm_no_of_version: the same for the version given. */
int64_t frame_data_dm_no_of(const HitData *hit);
int64_t frame_data_dm_no_of_version(const HitData *hit, int version);
/* reaction_tag: NULL is None; the text is a static string or "DM<n>" written into buf. */
const char *frame_data_reaction_tag(const HitData *hit, char buf[24]);
int64_t frame_data_damage_anim_no(const HitData *hit, bool crouching);
/* hit_stop_gain: has_image false is image=None. */
int64_t frame_data_hit_stop_gain(const FdRow *rows, size_t n_rows, int64_t hit_row, int64_t stop, bool has_image,
                                 const uint8_t *image, size_t image_len, int64_t image_ofs);
const char *frame_data_format_signed(int64_t v, char buf[24]); /* returns buf */

typedef struct {
    bool has_blockstun;
    int64_t blockstun;
    bool has_hitstun;
    int64_t hitstun;
    char on_block[24], on_hit[24];
    bool has_reaction;
    char reaction[24];
    char air_reaction[24];
    char down_reaction[24];
} FdAdvantage;

/* row_starts: false is None; out is cleared first. */
bool frame_data_row_starts(const FdTiming *t, IntVec *out);

/* The fields of shot_hit.ShotHit that compute_advantage reads. owner_stop: -1 None, 0 False, 1 True. */
typedef struct {
    int owner_stop;
    bool has_lag;
    int64_t lag;
    bool has_rearm_hits;
    int64_t rearm_hits;
    bool has_rearm_period;
    int64_t rearm_period;
    bool rearm_pre_dec;
} FdShotHit;

/* compute_advantage. hit NULL is None. hit_tick 0 is None (the Python tests it for truth only); has_hit_row false is
 * hit_row=None. other_hits may hold NULL (None) entries. shot NULL is None. */
void frame_data_compute_advantage(const FdTiming *t, const HitData *hit, const FdI64Map *ref_damage, int64_t hit_tick,
                                  bool has_hit_row, int64_t hit_row, const HitData *const *other_hits, size_t n_other,
                                  const FdShotHit *shot, bool stop_steps, FdAdvantage *out);
/* derive_properties: hit NULL is None; out is cleared first (its strings are copies). has_level and level: the
 * version of the move the row is for (0 light, else heavy), for the knockdown a rule gives one version only: the
 * hit's own ("Hard KD", from ground_hit_rules through the reactions in use) and what it does to an opponent in the
 * air only ("Hard KD vs Air"); without one, both versions are named where they differ ("Hard KD (H)", "Hard KD vs
 * Air (L)"). A bounce rule is "Ground Bounce" or "Wall Bounce", and "... vs Air" when only an opponent in the air
 * takes it (need_air). */
void frame_data_derive_properties(int64_t char_id, int64_t atck_no, const HitData *hit, const BounceRule *rules,
                                  size_t n_rules, bool has_level, int64_t level, StrList *out);

/* ---- frame_data_assist.c: assists, timers and move names ---- */

extern const char *const frame_data_assist_names[3]; /* ASSIST_NAMES */

/* sel_move_names.read_moves()[ch]: the rows (macro, name, value) of include/plXX_def.h in file order, after SKIP, NAMES
 * and clean. Read each time (not cached); out is cleared first; free with frame_data_sel_moves_free. */
typedef struct {
    char *macro;
    char *name;
    int64_t value;
} FdSelMove;
typedef struct {
    FdSelMove *v;
    size_t n, cap;
} FdSelMoves;
void frame_data_sel_moves(const char *repo_root, int ch, FdSelMoves *out);
void frame_data_sel_moves_free(FdSelMoves *v);

/* AssistInfo: every field of the dataclass in its order; the strings are malloc'ed, slot is static. */
typedef struct {
    const char *slot;
    char *macro;
    char *name;
    bool has_level;
    int64_t level;
    char *kind;
    StrList thc_macros;
    char *thc;
    bool has_offset;
    int64_t offset;
    char *counter_macro;
    char *counter_name;
    bool has_counter_level;
    int64_t counter_level;
} FdAssistInfo;
typedef VEC(FdAssistInfo) FdAssists; /* the {slot: AssistInfo} dict in its order */

const char *frame_data_assist_strength(const FdAssistInfo *a);         /* "L", "H" or "" */
const char *frame_data_assist_counter_strength(const FdAssistInfo *a); /* "L", "H" or "" */
bool frame_data_assist_counter_differs(const FdAssistInfo *a);
void frame_data_assists_free(FdAssists *v);

/* _c_function_span: false is None; *start just after the `{`, *end just after the `}`. */
bool frame_data_c_function_span(const char *src, const char *name, size_t *start, size_t *end);
char *frame_data_c_function_body(const char *src, const char *name); /* NULL is None; malloc'ed */
char *frame_data_brace_text(const char *text, size_t start);         /* _brace_text; malloc'ed */

/* PersonalSite; the spans are (start, end) offsets in the routine's text. */
typedef struct {
    int64_t slot; /* the dict key (pl_personal) */
    char *macro;
    int64_t macro_span[2];
    bool has_level;
    int64_t level;
    bool has_level_span;
    int64_t level_span[2];
} FdPersonalSite;
typedef VEC(FdPersonalSite) FdPersonalSites; /* the dict in its order */
void frame_data_personal_sites(const char *body, int64_t char_id, FdPersonalSites *out); /* out is cleared first */
void frame_data_personal_sites_free(FdPersonalSites *v);

/* _assist_types and _assist_offsets, cached by repo_root as the Python caches them. The pointers stay valid until
 * frame_data_clear_source_caches. The program stops where the Python raises (a missing file). */
const IntVec *frame_data_assist_steps(const char *repo_root);
const StrList *frame_data_assist_type_list(const char *repo_root);
const IntVec *frame_data_assist_offsets(const char *repo_root);
/* clear_source_caches: forget what was read from src/, the select-screen tables and offsets (_SEL_TYPE_CACHE) and the
 * command normals' source (_NML_CACHE, frame_data_cmd_caches_clear): call it after the source files change. */
void frame_data_clear_source_caches(void);

/* parse_assist_details and parse_assists (out cleared first). parse_assists is the macro and name of each slot of
 * parse_assist_details, so it shares the type. */
void frame_data_parse_assist_details(const char *repo_root, int64_t char_id, FdAssists *out);

/* TimerDuration; func, file and field are static or malloc'ed as noted. */
typedef struct {
    const char *macro; /* the dict key (static, from TIMER_GAUGE_SOURCES) */
    const char *func;  /* static */
    const char *file;  /* static */
    int64_t line;
    char *field; /* malloc'ed */
    int64_t frames;
    bool has_frames_max;
    int64_t frames_max;
    int64_t value_line, value_col, value_len;
} FdTimerDuration;
typedef VEC(FdTimerDuration) FdTimers;

bool frame_data_timer_patchable(const FdTimerDuration *t);
char *frame_data_timer_label(const FdTimerDuration *t); /* malloc'ed */
void frame_data_extract_timer_durations(const char *repo_root, int64_t char_id, FdTimers *out); /* out cleared first */
/* TIMER_GAUGE_SOURCES[char_id]: the file names (e.g. "shl05_00.c", "s_pl1c.c") of the character's timer sources, in the
 * dict's order, repeats kept; out is cleared first and stays empty for a character with none. */
void frame_data_timer_source_files(int64_t char_id, StrList *out);
void frame_data_timers_free(FdTimers *v);
/* The editor's timers: extract_timer_durations' Timer_Gauge_Set installs, then a few countdowns that a move's own code
 * sets with one literal and that have no gauge (Strider's Legion: legion_wait's timer0 = 111, the summon window, and
 * legion_move's timer0 = 40, the hold before legion_keep goes to 22:33). Each is one explicit file, function and field;
 * a site whose function does not hold exactly one "field = number;" is left out. Its macro is the operation key
 * (pl05_legion_summon_window, pl05_legion_post_summon_hold), and line is the line of the number.
 * extract_timer_durations itself (the movelists and the dumps) does not return them. out is cleared first. */
void frame_data_editor_timer_durations(const char *repo_root, int64_t char_id, FdTimers *out);
/* the display name of one of those countdowns ("Legion summon window"), NULL for a Timer_Gauge_Set timer */
const char *frame_data_timer_display_name(const FdTimerDuration *t);
/* _timer_number: false where int() raises. */
bool frame_data_timer_number(const char *text, int64_t *out);

char *frame_data_humanize(const char *macro); /* _humanize; malloc'ed */
/* move_names: {macro: name} of one character (out is initialised here; values malloc'ed char *). The Python reads the
 * headers of the tree its own file is in, whatever repo_root is; the C reads repo_root's (the same tree in every call
 * the tools make). */
void frame_data_move_names(const char *repo_root, int64_t char_id, StrMap *out);
void frame_data_move_names_free(StrMap *m);

/* unison_entries: {entry: (macro, level)}, as personal sites without the spans. */
void frame_data_unison_entries(const char *repo_root, int64_t char_id, FdPersonalSites *out);
/* assist_type_names: a copy (out is cleared first). */
void frame_data_assist_type_names(const char *repo_root, StrList *out);

/* ==== Task FD4: frame_data_move.c, from `class SpawnHint` to the end of compute_move_timing ==== */

typedef struct {
    int64_t mask;
    bool has_value; /* false is None */
    int64_t value;
} FdFlagPrior; /* one (mask, value) of SpawnHint.flag_prior */

typedef struct {
    int64_t group, anim, flag;
} FdEffStep; /* one (group, anim, 1) of SpawnHint.eff_step; flag is read for truth */

/* SpawnHint: every field of the frozen dataclass, in its order (see the Python's docstring). A zeroed struct is
 * SpawnHint(): a NULL string reads as "", has_ false is None, and the arrays are borrowed from the caller. */
typedef struct {
    int64_t step, rival;
    const char *signal;
    int64_t delay, late;
    bool flagged;
    bool has_step_state;
    FdGA step_state;
    const FdEffStep *eff_step;
    size_t n_eff_step;
    const FdGA *end_entered;
    size_t n_end_entered;
    int64_t type_mask;
    const char *flag_field; /* "", "type", "flag1", "prm" or "rival" */
    bool has_flag_value;
    int64_t flag_value;
    const FdFlagPrior *flag_prior;
    size_t n_flag_prior;
} FdSpawnHint;

struct FcCall; /* flash_call.h's FlashCall */

/* compute_move_timing(data, states, hold_dur, has_hit, spawn, flash): spawn and flash NULL are None. *out is initialised
 * here; its image is borrowed from d. The program stops where the Python raises (an IndexError of group_tables[g][a]). */
void frame_data_compute_move_timing(const FdPlDatCharData *d, const FdState *states, size_t n_states, int64_t hold_dur,
                                    bool has_hit, const FdSpawnHint *spawn, const struct FcCall *flash, FdTiming *out);

#endif
