/* csrc: the C source reader of tools/move_editor/csrc.py, everything before `class FunctionWalker`.
 *
 * It is not a C parser. It reads the decompiled-source style of src/s_plXX.c and src/shlXX_YY.c: tab-indented code, one
 * statement per line, `(*tbl[])(...) = {...}` jump tables, integer tables. Every pattern is the Python's text, run through
 * pyre. The walker (Task 6, csrc_walk.c) is built on this header, so the helpers it calls are here too.
 *
 * Conventions:
 *   - Line numbers and offsets are int64_t. Strings are malloc'ed and owned by the structure that holds them; each
 *     structure has a free function. A "dict" is a StrMap in insertion order whose values are pointers to the structure.
 *   - Python's Optional[...] returns are a bool (false for None) with the value in an out parameter, or a NULL string.
 *   - Integers die on int64 overflow (util_die), as util.h says. c_eval lets nothing else die: it returns a status.
 *   - c_eval keeps the quirks of the Python (see csrc_eval.c), but for negative right operands: they are computed like any
 *     other, and a shift by a negative count is Unknown, where the Python raised ValueError for every operator but `&&` and `||`.
 *
 * Limits: an expression nested more than CSRC_MAX_DEPTH levels deep stops the program (Python raises RecursionError at a
 * depth that depends on its frame count); a `/` whose operands pass 2^53 in size stops the program (Python's int true
 * division is correctly rounded there, the C double division is not). */
#ifndef MVC2TOOLS_CSRC_H
#define MVC2TOOLS_CSRC_H

#include <stdbool.h>
#include <setjmp.h>
#include <stdint.h>

#include "pyre.h"
#include "util.h"

#define CSRC_MAX_DEPTH 400

/* ---- comments ---- */

/* strip_comments: every comment becomes spaces, newlines kept. Strings are not special, as in the Python. Malloc'ed. */
char *csrc_strip_comments(const char *text);

/* ---- functions ---- */

typedef struct {
    int64_t line; /* 1-based file line */
    char *text;   /* the line without comments */
} CLine;
typedef VEC(CLine) CLineVec;

typedef struct {
    char *name;
    int64_t line_start;
    CLineVec lines;
    char *head; /* the line with the name and the parameters */
} CFunc;

/* CFunc.text: the line texts joined with "\n". Malloc'ed. */
char *csrc_func_text(const CFunc *fn);
/* parse_functions: name -> CFunc*, in source order (a repeated name replaces the earlier value in its place). */
StrMap csrc_parse_functions(const char *stripped);
void csrc_funcs_free(StrMap *funcs); /* frees every CFunc and the map */
/* funcs[name], or NULL. */
const CFunc *csrc_func_get(const StrMap *funcs, const char *name);
/* A function built from text for tests and callers that have none from parse_functions: the lines are numbered from 1. */
CFunc *csrc_func_new(const char *name, const char *text);
void csrc_func_free(CFunc *fn);

/* ---- jump tables ---- */

typedef VEC(StrList) CRowVec;

typedef struct {
    char *name;
    CRowVec rows;           /* 1-D tables have a single row */
    CRowVec entry_comments; /* the raw comment text after each entry; one list per row */
    int64_t pos;            /* character offset of the table definition inside the stripped text */
    int64_t end;
} CTable;

/* parse_tables: name -> CTable*. `raw` is the unstripped text (same offsets), or NULL. */
StrMap csrc_parse_tables(const char *stripped, const char *raw);
void csrc_tables_free(StrMap *tables);

/* ---- integer tables ---- */

/* A nested list of C expression texts. A leaf has `text`; a list has text == NULL and `n` items. */
typedef struct CItem CItem;
struct CItem {
    char *text;
    CItem *items;
    size_t n;
    unsigned pointer_bits; /* reviewed integer element width; zero otherwise */
    bool pointer_unsigned;
};

/* _brace_items: the items of a `{ ... }` body (the text between the outer braces). The result is a list. */
CItem csrc_brace_items(const char *body);
void csrc_item_free(CItem *it); /* frees what the item owns, not the item itself */
/* parse_int_tables: name -> CItem* (each a list), in source order. */
StrMap csrc_parse_int_tables(const char *stripped);
/* Preview-only aliases used by the normal attack chain tables. Only accept
 * arrays of pointers to known integer arrays; returned items are owned. */
StrMap csrc_parse_chain_ptr_tables(const char *stripped, const StrMap *int_tables);
void csrc_int_tables_free(StrMap *tables);

/* ---- expression evaluation ---- */

#define CSRC_TABLES_KEY "__tables__" /* the name TABLES_KEY has in the Python; the C env keeps the tables apart */

/* The Python env: names with their values, and the integer tables `name[i][j]` may index (name -> CItem*; may be NULL).
 * Neither map is owned or changed. */
typedef struct {
    const StrMap *vars; /* SmapVal.i; may be NULL for no names */
    const StrMap *tables;
} CEnv;

typedef enum {
    CEVAL_OK,      /* value */
    CEVAL_UNKNOWN, /* the Python raises Unknown(msg) */
    CEVAL_ERROR    /* another Python exception escapes; err names it */
} CEvalStatus;

typedef struct {
    CEvalStatus status;
    int64_t value;   /* CEVAL_OK */
    char *msg;       /* CEVAL_UNKNOWN: the Unknown's message, malloc'ed */
    const char *err; /* CEVAL_ERROR: the exception's name, a string literal ("TypeError") */
} CEvalResult;

/* c_eval. Free the result with csrc_eval_free. */
CEvalResult csrc_c_eval(const char *expr, const CEnv *env);
void csrc_eval_free(CEvalResult *r);
/* normalize_expr: casts dropped, `obj->` prefixes dropped, member dots flattened to `_`, stripped. Malloc'ed. */
char *csrc_normalize_expr(const char *expr);
/* _tokenize. False when the Python raises Unknown (then *msg is its message, malloc'ed). */
bool csrc_tokenize(const char *expr, StrList *toks, char **msg);
/* _split_logic: the text cut at the `&&` or `||` outside any brackets, each part stripped. */
StrList csrc_split_logic(const char *text, const char *op);

/* c_eval on an env whose names come from `layers` as well: a name is looked up in env->vars, then in layers[0], layers[1], ...
 * (the first map that has it wins; a NULL layer is skipped). The walker builds the Python's merged dict (defs, the version's
 * values, the combo, the form) as layers instead of copying it. */
CEvalResult csrc_c_eval_layered(const char *expr, const CEnv *env, const StrMap *const *layers, size_t nlayers);

/* ---- small text helpers ---- */

/* _match_brace: the index of the `}` that closes the `{` at open_pos, or the last index when none does. */
int64_t csrc_match_brace(const char *text, int64_t open_pos);
/* Whether name is in _NOT_FUNC (`if`, `for`, `while`, `switch`, `return`, `typedef`, `struct`, `sizeof`). */
bool csrc_in_not_func(const char *name);

/* split_top_level: the parts of text cut at `sep` outside brackets, stripped; a last empty part is dropped. */
StrList csrc_split_top_level(const char *text, char sep);

typedef struct {
    char *cond, *a, *b;
} CTernary;
/* ternary_branches: false for None. Free a result with csrc_ternary_free. */
bool csrc_ternary_branches(const char *expr, CTernary *out);
void csrc_ternary_free(CTernary *t);
/* balanced_paren: the index of the `)` matching the `(` at open_idx, or -1. */
int64_t csrc_balanced_paren(const char *text, int64_t open_idx);

/* ---- versions and events (Task 6 fills them) ---- */

typedef struct {
    int level; /* atck_level: 0 light / 1 heavy */
    int pk;    /* atck_pk: 0 punch / 1 kick */
} CVer;

typedef struct {
    char *name;
    int64_t value;
} CTag;

typedef struct {
    const char *kind; /* "atck" | "char" | "spawn" | "timer" | "vercode" (a string literal) */
    char *func;
    int64_t line;
    CVer ver;
    int64_t value; /* atck_no, anim number, timer value */
    int64_t group; /* char: animation group */
    char *name;    /* spawn: effect function name; timer: field name */
    VEC(int64_t) args; /* spawn: evaluated arguments after the work pointer */
    VEC(CTag) tag;     /* extra variable bindings used (e.g. sub_type) */
    char *obj;         /* work pointer the event applies to (`pl_w`, `ew`, ...) */
    char *text;        /* original source line, for notes */
} CEvent;

/* Event(kind, func, line, ver) with the Python's defaults: value 0, group -1, empty strings and lists. */
void csrc_event_init(CEvent *e, const char *kind, const char *func, int64_t line, CVer ver);
void csrc_event_free(CEvent *e);

/* ---- the module's regexes ---- */

typedef struct {
    PyRe *block, *line, *func_head, *table_head, *int_table, *token, *cast;
    PyRe *if_re, *assign, *compound, *char_set, *spawn, *cond_spawn, *timer, *ret;
    PyRe *stance_test, *stance_switch, *stance_set, *stance_switch_header, *case_re, *dispatch;
    PyRe *value_switch, *vc_test, *header, *braceless_header;
} CsrcRegexes;
/* The compiled regexes (built on the first call). _IF_RE is `if_re`, _RETURN_RE is `ret`. */
const CsrcRegexes *csrc_res(void);
/* The module-level patterns in a fixed order, for the dump that checks their text. False past the last. */
bool csrc_pattern_info(size_t i, const char **name, const char **pattern, int *flags);

/* One-off tests with a pattern given as text (compiled once and cached): re.match, re.search and re.fullmatch of the
 * pattern on s, true when there is a match. */
bool csrc_re_match(const char *pattern, int flags, const char *s);
bool csrc_re_search(const char *pattern, int flags, const char *s);
bool csrc_re_fullmatch(const char *pattern, int flags, const char *s);

/* _uses_version: whether expr names atck_level or atck_pk. */
bool csrc_uses_version(const char *expr);
/* _STANCE_OF: STANCE_STAND -> "ground", STANCE_CROUCH -> "crouch", STANCE_AIR -> "air"; NULL for any other name. */
const char *csrc_stance_of(const char *sym);
/* _STANCE_LABEL: the reverse; NULL for any other name. */
const char *csrc_stance_label(const char *stance);

/* ---- conditions ---- */

/* The groups of _COND_SPAWN_RE: the shot or effect prefix (`shl03_00`), what follows it before `_set`, and the call's
 * arguments. */
typedef struct {
    char *prefix, *mid, *args;
} CSpawn;
/* cond_spawn: false for None. */
bool csrc_cond_spawn(const char *cond, CSpawn *out);
/* The three groups of a match of _SPAWN_RE or _COND_SPAWN_RE as a CSpawn (the walker's `m.group(1), (2), (3)`). */
CSpawn csrc_spawn_from_match(const PyReMatch *m);
void csrc_spawn_free(CSpawn *s);
/* _vc_test and _stance_test: -1 for None, 1 for True (`==`), 0 for False (`!=`). */
int csrc_vc_test(const char *cond);
int csrc_stance_test(const char *cond);

/* ---- scanning a function ---- */

typedef struct {
    char *cond;
    bool truth;
} CGuard;
typedef VEC(CGuard) CGuards;

/* enclosing_guards. Free with csrc_guards_free. */
CGuards csrc_enclosing_guards(const CFunc *fn, int64_t lineno);
void csrc_guards_free(CGuards *g);
/* enclosing_blocks. */
StrList csrc_enclosing_blocks(const CFunc *fn, int64_t lineno);
/* is_control_header. */
bool csrc_is_control_header(const char *text);
/* braceless_header_before: the header as a malloc'ed string, or NULL for None. */
char *csrc_braceless_header_before(const CFunc *fn, int64_t lineno);

/* A set of line numbers, sorted and without repeats. */
typedef VEC(int64_t) CLineSet;
void csrc_lineset_add(CLineSet *s, int64_t line);
bool csrc_lineset_has(const CLineSet *s, int64_t line);
void csrc_lineset_union(CLineSet *dst, const CLineSet *src);

/* The result of a switch scan: the lines that do not run, and the line after which nothing more of the function runs. */
typedef struct {
    CLineSet skip;
    bool has_stop;
    int64_t stop;
} CSkips;
void csrc_skips_free(CSkips *s);

/* _stance_switch_skips: false for None. stance is "ground", "crouch" or "air". */
bool csrc_stance_switch_skips(const CFunc *fn, const char *stance, CSkips *out);

/* A switch's value for _value_switch_skips: false for None (not decided). */
typedef bool (*CValueOf)(void *ctx, const char *expr, int64_t *value);
/* _value_switch_skips. True with *out filled. False when a case label's c_eval raises something other than Unknown (the
 * Python lets it escape): *err names it and *out is empty. */
bool csrc_value_switch_skips(const CFunc *fn, CValueOf value_of, void *ctx, const CEnv *defs, CSkips *out, const char **err);

/* ---- the function walker (csrc_walk.c): class FunctionWalker and referenced_functions ---- */

typedef VEC(CEvent) CEventVec;
void csrc_events_free(CEventVec *ev); /* frees every event and the array */

/* `extra` of the constructor and `bindings` of referenced_functions: name -> a list of ints, in order. */
typedef struct {
    const char *name;
    const int64_t *vals;
    size_t n;
} CNameVals;
/* `level_map`: the atck_level the command check enters with, per (level, pk). */
typedef struct {
    CVer ver;
    int64_t level;
} CLevelEntry;

/* The constructor's arguments. A zeroed struct (memset 0) is `FunctionWalker(defs, versions)` with every option off; set
 * `defs` and `versions`. The walker copies every map and list except `defs`, which it keeps by pointer as the Python does
 * (its values are SmapVal.i; it must outlive the walker). The tables (name -> CItem*) are copied as maps; the items stay with
 * their owner. */
typedef struct {
    const StrMap *defs;
    const CVer *versions;
    size_t nversions;
    const CNameVals *extra; /* NULL: no extra */
    size_t nextra;
    const StrMap *form_env; /* NULL: none; name -> SmapVal.i */
    const StrMap *tables;   /* NULL: none */
    bool refs;
    bool ternary_targets;
    const StrMap *atck_tables; /* NULL: none */
    bool has_sp_type;
    int64_t sp_type;
    const CLevelEntry *level_map; /* NULL: none */
    size_t nlevel_map;
    bool track_level;
    const char *stance; /* "ground", "crouch", "air"; NULL or any other text is None */
    const StrMap *start; /* NULL: none; name -> SmapVal.i */
    bool standard;
} CWalkerOpts;

/* A set of the walker's versions: bit i stands for CWalker.vers[i]. */
typedef uint64_t CVerSet;

typedef struct {
    int64_t line; /* the key of FunctionWalker.dispatch: (file line, table, index expression) */
    char *table;
    char *idx;
    bool unknown; /* the value None: the walk does not know the indices */
    CLineSet vals;
    char *fn; /* dispatch_fn[key] */
} CDispatch;

typedef struct {
    bool has_none; /* None is among the values */
    CLineSet vals;
} CAssigned;

typedef struct {
    char *func;
    int64_t line;
} CUnread;

typedef struct CWalker CWalker;
struct CWalker {
    /* The state the callers read after a walk. */
    StrMap live;                 /* function name -> CLineSet*: the lines that run for at least one version */
    VEC(CDispatch) dispatch;     /* in insertion order */
    StrMap assigned;             /* field name -> CAssigned* */
    VEC(CUnread) unread_chars;   /* without repeats, in insertion order */
    CVer *vers;                  /* the distinct versions, sorted */
    size_t nvers;
    StrMap *env;                 /* env[i] holds the fields of vers[i] (name -> SmapVal.i), in insertion order */
    const char *stance;          /* the stance the walk is in now: "ground", "crouch", "air" or NULL */
    char *inline_guard;          /* the `if( c )` condition of the one-line statement being handled, or NULL (_inline_guard) */
    bool inline_guard_truth;
    bool stance_direct;          /* _stance_direct */
    StrList switch_decided;      /* the functions whose stance switches the walk decides */

    /* Private. */
    const StrMap *defs;
    size_t norder;
    size_t *order;               /* indices into vers of `versions`, as given (repeats kept) */
    CNameVals *extra;            /* a deep copy; keys in the Python dict's order */
    size_t nextra;
    StrMap form_env;
    bool has_form_env;           /* form_env is not empty */
    StrMap tables, atck_tables;
    bool refs, ternary_targets;
    StrMap empty;               /* {} */
    StrMap tbl, atck_tbl;        /* _tbl, _atck_tbl of the walk in progress */
    StrMap own_tables;           /* parse_int_tables of the function being walked (owned); valid when has_own */
    bool has_own;
    bool has_sp_type;
    int64_t sp_type;
    StrMap sp_map;               /* {pl_sp_type: sp_type} */
    bool *has_level;             /* level_map per version */
    StrMap *level_maps;          /* {atck_level: level} per version with one */
    bool track_level;
    StrMap start;
    bool standard;
    StrMap *combos;              /* _combos(): one map per product row ({} when there is no extra) */
    size_t ncombos;
    CEventVec *cur_events;       /* the walk in progress, for cleanup after a raised exception */
    void *cur_locals;
    jmp_buf jb;
    const char *raised;          /* the exception a c_eval raised */
};

/* FunctionWalker(...). Free with csrc_walker_free. */
CWalker *csrc_walker_new(const CWalkerOpts *opts);
void csrc_walker_free(CWalker *w);
/* walk(fn, base_allowed). `base` is a list of versions (all of them must be among the walker's) or NULL for None. True with
 * the events in *events (free them with csrc_events_free). False when a c_eval raised something other than Unknown: *err names
 * the exception, *events is empty, and the walker keeps the state the walk had reached, as the Python's does. */
bool csrc_walker_walk(CWalker *w, const CFunc *fn, const CVer *base, size_t nbase, CEventVec *events, const char **err);
/* live.get(name): NULL when the walk has no entry for the function. */
const CLineSet *csrc_walker_live(const CWalker *w, const char *name);

/* referenced_functions(fn, funcs, tables, bindings, live, indices). `live` is NULL for None. `indices` is the walker's
 * `dispatch` as a list of keys with their values (the caller keeps only the known ones). The names come back in order of first
 * appearance. */
typedef struct {
    int64_t line;
    const char *table;
    const char *idx;
    const CLineSet *vals;
} CIndexKey;
StrList csrc_referenced_functions(const CFunc *fn, const StrMap *funcs, const StrMap *tables, const CNameVals *bindings, size_t nbindings,
                                  const CLineSet *live, const CIndexKey *indices, size_t nindices);

#endif
