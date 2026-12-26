/* code_timing_priv.h: the private names of code_timing that another file of the module uses (Part 8, rule 3).
 * CT1 fills the reader's part; CT2 adds the interpreter's. */
#ifndef MVC2TOOLS_CODE_TIMING_PRIV_H
#define MVC2TOOLS_CODE_TIMING_PRIV_H

#include <stdbool.h>
#include <stdint.h>

#include "calc_core.h"
#include "code_timing.h"
#include "input_log.h"
#include "pyre.h"
#include "util.h"

/* ---- constants (ct 604-614) ---- */

#define CT_MAX_STATES 4000
#define CT_MAX_STEPS 400000
#define CT_MAX_DEPTH 8
#define CT_MAX_LOOP 64
#define CT_OBJ "O"
#define CT_N_ASSIGN_OPS 10
extern const char *const CT_ASSIGN_OPS[CT_N_ASSIGN_OPS]; /* "<<=" ">>=" "+=" "-=" "*=" "/=" "%=" "&=" "|=" "^=" */
#define CT_N_KEYWORDS 7
extern const char *const CT_KEYWORDS[CT_N_KEYWORDS]; /* if while for switch return sizeof case */
#define CT_N_ENGINE_CALLS 4
extern const char *const CT_ENGINE_CALLS[CT_N_ENGINE_CALLS]; /* pl_char_move pl_char_set pl_char_set2 pl_char_move2 */
bool ct_is_keyword(const char *name);
bool ct_is_engine_call(const char *name);

/* The C recursion this module allows before it stops the program; Python's limit is 1000 frames. */
#define CT_MAX_RECURSION 900

/* ---- the error slot ---- */

/* Raise Unsupported(text): sets code_timing_err.text (formatted) and returns CT_UNSUPPORTED. */
CtStatus ct_unsupported(const char *fmt, ...) UTIL_PRINTF(1, 2);
/* Raise a built-in exception: sets code_timing_err.cls and .repr = cls(repr(msg)), returns CT_INTERNAL. */
CtStatus ct_internal(const char *cls, const char *msg);

/* ---- the regexes ---- */

PyRe *ct_word_re(void);       /* _WORD_RE */
PyRe *ct_tok_re(void);        /* _TOK_RE */
PyRe *ct_lv_re(void);         /* _LV_RE */
PyRe *ct_id_re(void);         /* _ID_RE */
PyRe *ct_call_re(void);       /* _CALL_RE */
PyRe *ct_end_re(void);        /* _END_RE */
PyRe *ct_ptr_cast_re(void);   /* _PTR_CAST_RE */
PyRe *ct_alias_name_re(void); /* _ALIAS_NAME_RE */

/* ---- the reader's helpers ---- */

/* _param_names. */
StrList ct_param_names(const char *text);
/* _tokens: false where the Python raises _NoEval. */
bool ct_tokens(const char *text, StrList *out);
/* _split_top(text, sep). */
StrList ct_split_top(const char *text, char sep);
/* _match_close: CT_UNSUPPORTED "unbalanced brackets" when no bracket closes. */
CtStatus ct_match_close(const char *text, int64_t i, int64_t *out);
/* _unparen and _strip_ptr_cast: malloc'ed text; CT_UNSUPPORTED from _match_close. */
CtStatus ct_unparen(const char *t, char **out);
CtStatus ct_strip_ptr_cast(const char *text, char **out);
/* _paren_segments. */
StrList ct_paren_segments(const char *text);
/* `is_obj(name)` of _refuse_alias. */
typedef bool (*CtIsObj)(void *ctx, const char *name);
/* _refuse_alias: CT_OK, or CT_UNSUPPORTED when the fighter is copied into a name. */
CtStatus ct_refuse_alias(const char *text, CtIsObj is_obj, void *ctx, bool deep);
/* _leaves. */
bool ct_leaves(const CtNode *n);
/* _end_arg: *out malloc'ed, or NULL for None. */
CtStatus ct_end_arg(const char *text, char **out);
/* _top_index and _colon_of: -1 for none. */
int64_t ct_top_index(const char *text, char ch);
int64_t ct_colon_of(const char *text, int64_t q);
/* _split_op. */
StrList ct_split_op(const char *text, const char *op);

/* _split_assign: the (left side, operator) pairs and the last part. */
typedef struct CtAssignPart {
    char *lv;
    char *op; /* "" for a plain `=` */
} CtAssignPart;
typedef struct CtAssign {
    VEC(CtAssignPart) lvs;
    char *rhs;
} CtAssign;
CtAssign ct_split_assign(const char *text);
void ct_assign_free(CtAssign *a);

/* ---- the reader's internals used by the evaluator file ---- */

/* _directive_value: CT_OK with *out, or CT_UNSUPPORTED. */
CtStatus ct_directive_value(const char *expr, bool *out);

/* _preprocess: the lines the build compiles. The texts point into the CFunc's lines (not copied). */
typedef struct CtPLine {
    int64_t line;
    const char *text;
} CtPLine;
typedef VEC(CtPLine) CtPLineVec;
/* CT_OK with *out (free with VEC_FREE), or CT_UNSUPPORTED with *out empty. */
CtStatus ct_preprocess(const CLineVec *lines, CtPLineVec *out);

/* ---- the path runner (CT2, code_timing_interp.c): _State, _Frame, _Out, _Interp ---- */

typedef struct CtInterp CtInterp;

/* A call stack (the _Frame's names), kept in the interpreter's arena. */
typedef struct CtStack {
    size_t n;
    const CalcSym *names;
} CtStack;

typedef struct CtEnvEnt {
    CalcSym key; /* "O.field" or "<depth>:<name>" */
    bool known;  /* false: the Python's None */
    int64_t val;
} CtEnvEnt;

/* armed = (certain, line, func, ended, cond, econd) */
typedef struct CtArmed {
    bool certain;
    int64_t line;
    CalcSym func;
    bool ended, cond, econd;
} CtArmed;

/* stepped = (line, func, stack) */
typedef struct CtStepped {
    int64_t line;
    CalcSym func;
    const CtStack *stack;
} CtStepped;

/* _State. A state is shared by every list that holds it (Part 5): refs counts them, and a change in place shows in all.
 * The env is sorted by the key's address, so that two equal envs are equal arrays. */
typedef struct CtState {
    size_t refs;
    size_t slot; /* its place in the interpreter's registry */
    VEC(CtEnvEnt) env;
    bool has_armed;
    CtArmed armed;
    bool has_stepped;
    CtStepped stepped;
    bool moved, replaced, ended, cond, econd, past;
    CalcSym taint; /* NULL for None */
} CtState;

/* A list of states: each element holds one reference. */
typedef VEC(CtState *) CtStates;

/* _Out: fall through, break, return, continue. */
typedef struct CtOut {
    CtStates fall, brk, ret, cont;
} CtOut;

/* _Frame. */
typedef struct CtFrame {
    CalcSym name;
    const CFunc *fn;
    const StrMap *bind; /* name -> CalcSym: CT_OBJ or "?<depth><param>" */
    int64_t depth;
    const CtStack *stack;
    const StrMap *tables; /* _local_tables(fn) */
} CtFrame;

/* A new state with an empty env and every flag false, holding one reference. */
CtState *ct_state_new(CtInterp *it);
CtState *ct_state_copy(CtInterp *it, const CtState *s);
void ct_state_free(CtInterp *it, CtState *s); /* lets go of one reference */
void ct_states_free(CtInterp *it, CtStates *l);
/* _State.key() equality and a hash of it. */
bool ct_state_key_equal(const CtState *a, const CtState *b);
uint32_t ct_state_key_hash(const CtState *s);

/* _Interp(funcs, tables, consts, target, zero, unknown_fields, mark). funcs: name -> CFunc*; tables: name -> CTable* or
 * NULL; consts: name -> SmapVal.i or NULL; target NULL for None. The maps must outlive the interpreter. */
CtInterp *ct_interp_new(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const CtAnim *target, bool zero,
                        const StrList *unknown_fields, const CtNode *mark);
void ct_interp_free(CtInterp *it); /* frees every state it made, too */
/* run_entry(name, state): *out holds the final states (free with ct_states_free). state NULL for a fresh one. */
CtStatus ct_interp_run_entry(CtInterp *it, const char *name, CtState *state, CtStates *out);
/* marks: whether it holds True and whether it holds False; returns whether it is not empty. */
bool ct_interp_marks(const CtInterp *it, bool *has_true, bool *has_false);
/* it.steps: the statements the runs of it have stepped so far. */
int64_t ct_interp_steps(const CtInterp *it);
/* _Interp.refine(text, st, fr, truth): records in st the values the outcome truth of the condition text fixes. */
CtStatus ct_interp_refine(CtInterp *it, const char *text, CtState *st, const CtFrame *fr, bool truth);

/* A subclass of _Interp (shot_hit's _RegInterp): the methods it overrides, each optional, called with ctx.
 *   reaches      replaces reaches(name).
 *   lookup_in    runs when the base lookup_in gives None (value, bump and assign all go through it).
 *   assign       runs after the base assign, on the same states.
 *   call_func    runs before the base call_func.
 *   engine_call  runs after the base engine_call, with its input states and its output.
 *   opaque       runs before the base opaque: *out (each element one reference) takes the place of the states.
 * A subclass that overrides the method entirely (rearm's _ShortCircuit and _Watch) uses these; it calls the base itself:
 *   value          replaces value (ct_interp_value_base is super().value).
 *   run            runs at the top of run, before the base run, with its node and its input states.
 *   opaque_replace replaces opaque (ct_interp_opaque_base is super().opaque); the opaque hook is then not called. */
typedef struct CtInterpHooks {
    void *ctx;
    bool (*reaches)(void *ctx, const char *name);
    bool (*lookup_in)(void *ctx, const CtState *st, const CtFrame *fr, const char *name, int64_t *out);
    CtStatus (*assign)(void *ctx, CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr);
    void (*call_func)(void *ctx, const char *name, const StrList *args);
    CtStatus (*engine_call)(void *ctx, CtInterp *it, const char *name, const StrList *args, const CtStates *states,
                            const CtFrame *fr, CtStates *out);
    CtStatus (*opaque)(void *ctx, CtInterp *it, const char *name, const StrList *args, const CtStates *states,
                       const CtFrame *fr, CtStates *out);
    bool (*value)(void *ctx, const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out);
    void (*run)(void *ctx, CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr);
    CtStatus (*opaque_replace)(void *ctx, CtInterp *it, const char *name, const StrList *args, const CtStates *states,
                               const CtFrame *fr, CtStates *out);
} CtInterpHooks;
/* The hooks stay the caller's and must outlive the runs; NULL removes them. */
void ct_interp_set_hooks(CtInterp *it, const CtInterpHooks *hooks);
/* value(text, st, fr): false for None. It goes through the value hook when there is one. */
bool ct_interp_value_of(const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out);
/* _Interp.value, the base the value hook replaces: false for None. */
bool ct_interp_value_base(const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out);
/* _Interp.opaque, the base the opaque_replace hook replaces: *out holds one reference on each state. */
CtStatus ct_interp_opaque_base(CtInterp *it, const char *name, const StrList *args, const CtStates *states, const CtFrame *fr,
                               CtStates *out);
/* uniq, in place. */
CtStatus ct_interp_uniq_states(CtInterp *it, CtStates *l);
/* list(states): one more reference on each. */
CtStates ct_states_dup(const CtStates *l);
/* env.get: false when the key is absent; *known false for None. */
bool ct_state_get(const CtState *s, CalcSym key, bool *known, int64_t *val);
/* env[key] = val, or None when known is false. */
void ct_state_set(CtState *s, CalcSym key, bool known, int64_t val);

/* ---- _RepoIndex and _repo_touches ---- */

PyRe *ct_def_head_re(void); /* _DEF_HEAD_RE */
PyRe *ct_macro_re(void);    /* _MACRO_RE */

/* A frozenset of parameter indexes: neg for -1 (a macro that returns or jumps), bit i for index i. */
typedef struct CtReach {
    bool neg;
    uint64_t bits;
} CtReach;

typedef struct CtRepoIndex CtRepoIndex;
CtRepoIndex *ct_repo_index_new(const char *root); /* _RepoIndex(root) */
CtRepoIndex *ct_repo_index_empty(void);
void ct_repo_index_macros(CtRepoIndex *idx, const char *text); /* _RepoIndex.macros */
/* idx.defs[name].append((params, body, is_macro)), with copies, for a test's hand-given index; before the first
 * touches. */
void ct_repo_index_add(CtRepoIndex *idx, const char *name, const StrList *params, const char *body, bool is_macro);
void ct_repo_index_solve(CtRepoIndex *idx);
/* touches: false for None. */
bool ct_repo_index_touches(CtRepoIndex *idx, const char *name, CtReach *out);
void ct_repo_index_free(CtRepoIndex *idx);
/* _repo_touches: the index of code_timing_source_root(), cached by that root. */
bool ct_repo_touches(const char *name, CtReach *out);
/* _repo_cache[str(SOURCE_ROOT)], built as _repo_touches builds it when it is not there. */
CtRepoIndex *ct_repo_index_current(void);
/* How many page-build indexes ct_repo_index_current has made so far (a new root makes a new one). */
unsigned long long ct_repo_index_generation(void);
/* True when the current page-build index exists and every file and listing its scan read is still as the scan saw it: then the
 * answers it gave (the V entries of a stamp, repo_values.h) are what a new scan of the disk would give. */
bool ct_repo_index_reads_current(void);
/* The root of that cached index (what code_timing_source_root gave when it was built); NULL before the first. */
const char *ct_repo_index_root(void);
/* The files and listings the scan of an index read, noted while it was built (the index owns the log). */
const InputLog *ct_repo_index_reads(const CtRepoIndex *idx);
/* idx.defs.get(name): false when the name is not there, else *n definitions. */
bool ct_repo_index_defs(const CtRepoIndex *idx, const char *name, size_t *n);
/* The body of the i-th definition of name. */
const char *ct_repo_index_def_body(const CtRepoIndex *idx, const char *name, size_t i);

/* ---- the answers' helpers (code_timing_answers.c) ---- */

/* _work_entries: entry -> StrList* of setters, in order; CT_UNSUPPORTED as the Python raises. Free with
 * ct_work_entries_free, also after a refusal. */
CtStatus ct_work_entries(const StrMap *funcs, StrMap *out);
void ct_work_entries_free(StrMap *m);
/* A test's stand-in for a mock of _work_entries that raises Unsupported("edited data"): while on, ct_work_entries
 * gives that refusal. */
void ct_test_set_work_entries_unsupported(bool on);
/* _node_text, malloc'ed. */
char *ct_node_text(const CtNode *n);

/* ---- the answers' helpers that flash_call.c uses (code_timing_answers.c) ---- */

/* _refused(name, err): logs the refusal the status stands for in unknown_log (Unsupported: its text; a built-in error:
 * "internal: <repr>") and clears code_timing_err. */
void ct_refused(const char *name, CtStatus st);
/* _and_terms: the spans (start, end) of the `&&` terms; false for None. */
typedef struct CtSpan {
    int64_t a, b;
} CtSpan;
typedef VEC(CtSpan) CtSpans;
bool ct_and_terms(const char *text, CtSpans *out);
/* _flag_test(text, start, end, masked): (plain, value or None, bits). */
typedef struct CtFlagTest {
    bool plain;
    bool has_value;
    int64_t value;
    int64_t bits;
} CtFlagTest;
CtStatus ct_flag_test(const char *text, int64_t start, int64_t end, bool masked, CtFlagTest *out);
/* _walk: the nodes in pre-order (the node, a, b, then the items), appended to out. */
typedef VEC(const CtNode *) CtNodeRefs;
void ct_walk_nodes(const CtNode *n, CtNodeRefs *out);
/* _fields_written(funcs, start): the field names, added to the set out (name -> 1). */
void ct_fields_written(const StrMap *funcs, const char *start, StrMap *out);

#endif
