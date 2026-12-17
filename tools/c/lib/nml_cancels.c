/* nml_cancels: see nml_cancels.h. Ported from tools/move_editor/nml_cancels.py function for function, in the Python's
 * order, with the Python name in a comment. Every pattern is the Python's text, run through pyre. */
#include "nml_cancels.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backup_git.h"
#include "c_data.h"
#include "code_timing.h"
#include "constants.h"
#include "frame_data_cmd.h"
#include "move_catalog.h"
#include "move_catalog_src.h"
#include "pyre.h"
#include "src_regions.h"

/* ---- the encoding shared with src/pl_com.c ---- */

const char *const nml_cancels_stances[3] = {"stand", "crouch", "jump"};
const char *const nml_cancels_stance_syms[3] = {"NML_STAND", "NML_CROUCH", "NML_AIR"};
const char *const nml_cancels_pk_syms[2] = {"NML_P", "NML_K"};
const char *const nml_cancels_level_syms[3] = {"NML_L", "NML_M", "NML_H"};
const NmlDirSym nml_cancels_dir_syms[5] = {{"NML_DIR_N", NML_CANCELS_DIR_N},
                                           {"NML_DIR_F", NML_CANCELS_DIR_F},
                                           {"NML_DIR_B", NML_CANCELS_DIR_B},
                                           {"NML_DIR_U", NML_CANCELS_DIR_U},
                                           {"NML_DIR_D", NML_CANCELS_DIR_D}};

/* _DIR_OF_KEY, in _KEY_ORDER (nml_dir_cls takes the first one held) */
static const struct {
    const char *key;
    int64_t dir;
} KEY_ORDER[4] = {{"KEY_FORWARD", NML_CANCELS_DIR_F},
                  {"KEY_BACK", NML_CANCELS_DIR_B},
                  {"KEY_UP", NML_CANCELS_DIR_U},
                  {"KEY_DOWN", NML_CANCELS_DIR_D}};

#define ROW_RE "^\\s*\\{\\s*(PL_\\w+|0x[0-9a-fA-F]+|\\d+)\\s*,(.*?)\\}\\s*,?\\s*(?:/\\*(.*?)\\*/)?\\s*$"
#define TGT_RE "NML_TGT\\s*\\(\\s*(\\w+)\\s*,\\s*(\\w+)\\s*,\\s*(\\w+)\\s*\\)"
#define AT_SIBLING_RE "^(.*?)_(\\d+)$"

int64_t nml_cancels_tgt_value(int64_t stance, int64_t pk, int64_t level)
{
    return util_add(util_mul(util_add(util_mul(stance, 2), pk), 3), level);
}

void nml_cancels_tgt_parts(int64_t tgt, int64_t *stance, int64_t *pk, int64_t *level)
{
    *stance = util_py_floordiv(tgt, 6);
    *pk = util_py_floordiv(util_py_mod(tgt, 6), 3);
    *level = util_py_mod(tgt, 3);
}

/* ---- errors ---- */

static bool fail(SrcPatchErr *err, const char *type, const char *fmt, ...) UTIL_PRINTF(3, 4);
static bool fail(SrcPatchErr *err, const char *type, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    err->type = type;
    err->msg = sb_take(&sb);
    return false;
}

static void err_clear(SrcPatchErr *err)
{
    err->type = NULL;
    err->msg = NULL;
}

/* PermissionError: "[Errno 13] Permission denied: 'PATH'" */
static bool os_error(SrcPatchErr *err, const char *path)
{
    char *r = code_timing_py_repr_str(path);
    fail(err, "OSError", "[Errno 13] Permission denied: %s", r);
    free(r);
    return false;
}

/* repr(s), malloc'ed */
static char *repr(const char *s)
{
    StrBuf sb;
    sb_init(&sb);
    move_catalog_repr_str(&sb, s, strlen(s));
    return sb_take(&sb);
}

/* int(tok, 0)'s ValueError: "invalid literal for int() with base 0: %.200R" */
static bool int_error(SrcPatchErr *err, const char *tok)
{
    char *r = repr(tok);
    if (strlen(r) > 200) r[200] = '\0';
    fail(err, "ValueError", "invalid literal for int() with base 0: %s", r);
    free(r);
    return false;
}

/* f"{v:02x}" */
static void put_hex02(StrBuf *sb, int64_t v)
{
    uint64_t a = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
    if (v < 0) sb_printf(sb, "-%llx", (unsigned long long)a);
    else sb_printf(sb, "%02llx", (unsigned long long)a);
}

/* hex(v) */
static void put_hex(StrBuf *sb, int64_t v)
{
    uint64_t a = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
    sb_printf(sb, "%s0x%llx", v < 0 ? "-" : "", (unsigned long long)a);
}

/* ---- the file ---- */

/* str(Path(root) / "src" / "pl_com.c"): the file of the region, from the table of src_regions.h (backup_git_path_join
 * splits the table's "src/pl_com.c" at its slash, so the text is the same as joining "src" and "pl_com.c" one by one) */
static char *pl_com_path(const char *root)
{
    return backup_git_path_join(root, src_region_path(SRC_REGION_NML_CANCEL_RULES));
}

/* bytes.decode("utf-8", errors="replace") as UTF-8 bytes: an ill-formed sequence becomes U+FFFD, one per maximal
 * subpart, as CPython's decoder replaces it. */
static char *utf8_replace(const unsigned char *b, size_t len)
{
    StrBuf sb;
    size_t i = 0;
    sb_init(&sb);
    while (i < len) {
        unsigned c = b[i];
        size_t need, k = 1;
        unsigned lo = 0x80, hi = 0xBF;
        if (c < 0x80) {
            sb_putc(&sb, (char)c);
            i++;
            continue;
        }
        if (c >= 0xC2 && c <= 0xDF) {
            need = 1;
        } else if (c >= 0xE0 && c <= 0xEF) {
            need = 2;
            if (c == 0xE0) lo = 0xA0;
            if (c == 0xED) hi = 0x9F;
        } else if (c >= 0xF0 && c <= 0xF4) {
            need = 3;
            if (c == 0xF0) lo = 0x90;
            if (c == 0xF4) hi = 0x8F;
        } else {
            sb_puts(&sb, "\xEF\xBF\xBD");
            i++;
            continue;
        }
        while (k <= need && i + k < len) {
            unsigned d = b[i + k];
            if (k == 1 ? (d < lo || d > hi) : (d < 0x80 || d > 0xBF)) break;
            k++;
        }
        if (k == need + 1) sb_putn(&sb, (const char *)b + i, k);
        else sb_puts(&sb, "\xEF\xBF\xBD");
        i += k;
    }
    return sb_take(&sb);
}

/* The file's text (decoded), NULL with an OSError in *err when it exists and cannot be read. */
static char *read_text(const char *path, SrcPatchErr *err)
{
    size_t len = 0;
    unsigned char *b = util_read_bytes(path, &len);
    char *text;
    if (!b) {
        os_error(err, path);
        return NULL;
    }
    if (memchr(b, 0, len)) util_die("%s holds a NUL byte", path);
    text = utf8_replace(b, len);
    free(b);
    return text;
}

/* ---- reading the rows ---- */

/* _eval */
static bool eval_tok(const char *tok_in, int64_t *out, SrcPatchErr *err)
{
    char *tok = util_py_strip(tok_in);
    int id;
    bool ok = true;
    if (constants_atck_name_to_id(tok, &id)) *out = id;
    else if (!util_py_int(tok, 0, out)) ok = int_error(err, tok);
    free(tok);
    return ok;
}

static bool sym_index(const char *const *syms, size_t n, const char *s, int64_t *out, SrcPatchErr *err)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(syms[i], s)) {
            *out = (int64_t)i;
            return true;
        }
    return fail(err, "ValueError", "tuple.index(x): x not in tuple");
}

/* _eval_tgt */
static bool eval_tgt(const char *text, int64_t *out, SrcPatchErr *err)
{
    PyReMatch *m = pyre_search(pyre_cached(TGT_RE, 0), text, 0, PYRE_END);
    if (m) {
        char *st = pyre_m_group(m, 1), *pk = pyre_m_group(m, 2), *lv = pyre_m_group(m, 3);
        int64_t s, p, l;
        bool ok = sym_index(nml_cancels_stance_syms, 3, st, &s, err) &&
                  sym_index(nml_cancels_pk_syms, 2, pk, &p, err) && sym_index(nml_cancels_level_syms, 3, lv, &l, err);
        if (ok) *out = nml_cancels_tgt_value(s, p, l);
        free(st);
        free(pk);
        free(lv);
        pyre_match_free(m);
        return ok;
    }
    return eval_tok(text, out, err);
}

/* _eval_dirs */
static bool eval_dirs(const char *text_in, int64_t *out, SrcPatchErr *err)
{
    char *text = util_py_strip(text_in);
    StrList parts;
    bool ok = true;
    *out = 0;
    if (!strcmp(text, "NML_DIR_ANY")) {
        *out = NML_CANCELS_DIR_ANY;
        free(text);
        return true;
    }
    parts = util_py_split(text, "|");
    for (size_t i = 0; ok && i < parts.n; i++) {
        char *part = util_py_strip(parts.v[i]);
        bool sym = false;
        int64_t v;
        if (!strcmp(part, "NML_DIR_ANY")) {
            *out |= NML_CANCELS_DIR_ANY;
            sym = true;
        }
        for (size_t k = 0; !sym && k < 5; k++)
            if (!strcmp(part, nml_cancels_dir_syms[k].sym)) {
                *out |= nml_cancels_dir_syms[k].bit;
                sym = true;
            }
        if (!sym) {
            if (util_py_int(part, 0, &v)) *out |= v;
            else ok = int_error(err, part);
        }
        free(part);
    }
    strlist_free(&parts);
    free(text);
    return ok;
}

/* _split_args: the comma separated fields of a row, not splitting inside the parentheses of NML_TGT( ... ). */
static StrList split_args(const char *body)
{
    StrList raw = {0}, out = {0};
    StrBuf cur;
    int64_t depth = 0;
    sb_init(&cur);
    for (const char *p = body; *p; p++) {
        if (*p == '(') depth++;
        else if (*p == ')') depth--;
        if (*p == ',' && depth == 0) {
            strlist_push(&raw, cur.s ? cur.s : "");
            sb_clear(&cur);
        } else {
            sb_putc(&cur, *p);
        }
    }
    strlist_push(&raw, cur.s ? cur.s : "");
    sb_free(&cur);
    for (size_t i = 0; i < raw.n; i++) {
        char *s = util_py_strip(raw.v[i]);
        if (*s) VEC_PUSH(&out, s);
        else free(s);
    }
    strlist_free(&raw);
    return out;
}

/* _parse_row: 1 with (pl_type, rule) (the comment malloc'ed), 0 for None (a blank line, a comment or the 0xff
 * terminator row), -1 with *err set. */
static int parse_row(const char *line, int64_t *pl_type, NmlRule *rule, SrcPatchErr *err)
{
    PyReMatch *m = pyre_match(pyre_cached(ROW_RE, 0), line, 0, PYRE_END);
    char *pl_s, *rest, *cmt_raw;
    StrList fields = {0};
    int id, ret = 1;
    if (!m) return 0;
    pl_s = pyre_m_group(m, 1);
    rest = pyre_m_group(m, 2);
    cmt_raw = pyre_m_group(m, 3);
    pyre_match_free(m);
    memset(rule, 0, sizeof *rule);
    if (constants_char_sym_to_id(pl_s, &id)) {
        *pl_type = id;
    } else if (!util_py_int(pl_s, 0, pl_type)) {
        int_error(err, pl_s);
        ret = -1;
    }
    if (ret == 1 && *pl_type == 0xFF) ret = 0;
    if (ret == 1) {
        fields = split_args(rest);
        if (fields.n < 3) ret = 0;
    }
    if (ret == 1) {
        SrcPatchErr e;
        err_clear(&e);
        if (eval_tok(fields.v[0], &rule->src, &e) && eval_tgt(fields.v[1], &rule->tgt, &e) &&
            eval_dirs(fields.v[2], &rule->dirs, &e)) {
            rule->comment = util_py_strip(cmt_raw ? cmt_raw : "");
        } else {
            char *ls = util_py_strip(line), *r = repr(ls);
            fail(err, "SrcPatchError", "cannot read the NML_CANCEL_RULES row %s: %s", r, e.msg);
            src_patch_err_free(&e);
            free(r);
            free(ls);
            ret = -1;
        }
    }
    strlist_free(&fields);
    free(pl_s);
    free(rest);
    free(cmt_raw);
    return ret;
}

/* _region: the match of the markers, NULL with *err set. */
static PyReMatch *region(const char *text, SrcPatchErr *err)
{
    PyReMatch *m = pyre_search(pyre_cached(src_regions[SRC_REGION_NML_CANCEL_RULES].re3, PYRE_S), text, 0, PYRE_END);
    if (!m) fail(err, "SrcPatchError", "%s has no %s / %s region", src_region_path(SRC_REGION_NML_CANCEL_RULES),
                 src_regions[SRC_REGION_NML_CANCEL_RULES].begin, src_regions[SRC_REGION_NML_CANCEL_RULES].end);
    return m;
}

void nml_cancels_rules_free(NmlRuleVec *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].comment);
    VEC_FREE(v);
}

void nml_cancels_rule_map_free(NmlRuleMap *m)
{
    for (size_t i = 0; i < m->n; i++) nml_cancels_rules_free(&m->v[i].rules);
    VEC_FREE(m);
}

const NmlRuleVec *nml_cancels_rules_of(const NmlRuleMap *m, int64_t pl_type)
{
    for (size_t i = 0; i < m->n; i++)
        if (m->v[i].pl_type == pl_type) return &m->v[i].rules;
    return NULL;
}

/* read_rules */
bool nml_cancels_read_rules(const char *root, NmlRuleMap *out, SrcPatchErr *err)
{
    char *path = pl_com_path(root), *text, *body;
    PyReMatch *m;
    StrList lines;
    bool ok = true;
    memset(out, 0, sizeof *out);
    err_clear(err);
    if (!util_file_exists(path)) {
        free(path);
        return true;
    }
    text = read_text(path, err);
    free(path);
    if (!text) return false;
    m = region(text, err);
    if (!m) {
        free(text);
        return false;
    }
    body = pyre_m_group(m, 2);
    pyre_match_free(m);
    lines = util_py_splitlines(body, false);
    for (size_t i = 0; ok && i < lines.n; i++) {
        int64_t pl;
        NmlRule rule;
        int r = parse_row(lines.v[i], &pl, &rule, err);
        if (r < 0) ok = false;
        if (r > 0) {
            size_t k = 0;
            while (k < out->n && out->v[k].pl_type != pl) k++;
            if (k == out->n) {
                NmlCharRules c = {pl, {0}};
                VEC_PUSH(out, c);
            }
            VEC_PUSH(&out->v[k].rules, rule);
        }
    }
    if (!ok) nml_cancels_rule_map_free(out);
    strlist_free(&lines);
    free(body);
    free(text);
    return ok;
}

/* ---- writing the rows ---- */

/* _tgt_sym */
static bool put_tgt_sym(StrBuf *sb, int64_t tgt, SrcPatchErr *err)
{
    int64_t st, pk, lv;
    nml_cancels_tgt_parts(tgt, &st, &pk, &lv);
    if (st < 0) st += 3; /* a tuple's negative index */
    if (st < 0 || st >= 3) return fail(err, "IndexError", "tuple index out of range");
    sb_printf(sb, "NML_TGT( %s, %s, %s )", nml_cancels_stance_syms[st], nml_cancels_pk_syms[pk],
              nml_cancels_level_syms[lv]);
    return true;
}

/* _dirs_sym */
static void put_dirs_sym(StrBuf *sb, int64_t dirs)
{
    bool any = false;
    if (dirs == NML_CANCELS_DIR_ANY) {
        sb_puts(sb, "NML_DIR_ANY");
        return;
    }
    for (size_t i = 0; i < 5; i++)
        if (dirs & nml_cancels_dir_syms[i].bit) {
            sb_printf(sb, "%s%s", any ? " | " : "", nml_cancels_dir_syms[i].sym);
            any = true;
        }
    if (!any) sb_puts(sb, "0");
}

/* {0: "5", 1: "2", 2: "j."}[stance]: false with KeyError(stance) */
static bool stance_prefix(int64_t stance, const char **out, SrcPatchErr *err)
{
    static const char *const prefix[3] = {"5", "2", "j."};
    if (stance < 0 || stance > 2) return fail(err, "KeyError", "%lld", (long long)stance);
    *out = prefix[stance];
    return true;
}

/* _tgt_name */
static bool put_tgt_name(StrBuf *sb, int64_t tgt, SrcPatchErr *err)
{
    int64_t st, pk, lv;
    const char *pre;
    nml_cancels_tgt_parts(tgt, &st, &pk, &lv);
    if (!stance_prefix(st, &pre, err)) return false;
    sb_printf(sb, "%s%c%c", pre, NML_CANCELS_LEVELS[lv], "PK"[pk]);
    return true;
}

/* format_rule */
bool nml_cancels_format_rule(int64_t pl_type, const NmlRule *rule, char **out, SrcPatchErr *err)
{
    const ConstChar *cc = constants_char_by_id(pl_type);
    StrBuf name, sym, cmt, sb;
    bool ok = true;
    *out = NULL;
    err_clear(err);
    sb_init(&name);
    sb_init(&sym);
    sb_init(&cmt);
    sb_init(&sb);
    if (cc) {
        sb_puts(&name, cc->name);
        sb_puts(&sym, cc->sym);
    } else {
        sb_puts(&name, "pl");
        put_hex02(&name, pl_type);
        sb_printf(&sym, "%lld", (long long)pl_type);
    }
    if (c_data_comment_problem(rule->comment)) { /* the region could not hold it (c_data.h) */
        fail(err, "SrcPatchError", "cannot save a normal cancel row of %s: its comment %s", name.s,
             c_data_comment_problem(rule->comment));
        ok = false;
    } else if (rule->comment && *rule->comment) {
        sb_puts(&cmt, rule->comment);
    } else {
        sb_printf(&cmt, "%s 0x", name.s);
        put_hex02(&cmt, rule->src);
        sb_puts(&cmt, " -> ");
        ok = put_tgt_name(&cmt, rule->tgt, err);
    }
    if (ok) {
        sb_printf(&sb, "\t{ %s, 0x", sym.s);
        put_hex02(&sb, rule->src);
        sb_puts(&sb, ", ");
        ok = put_tgt_sym(&sb, rule->tgt, err);
    }
    if (ok) {
        sb_puts(&sb, ", ");
        put_dirs_sym(&sb, rule->dirs);
        sb_printf(&sb, " },\t/* %s */", cmt.s);
        *out = sb_take(&sb);
    }
    sb_free(&sb);
    sb_free(&name);
    sb_free(&sym);
    sb_free(&cmt);
    return ok;
}

typedef struct {
    int64_t pl; /* -1: a comment line inside the region */
    char *line;
    size_t order;
} KeptLine;

/* head (the comment lines, in order) first, then the rows sorted by character, stable */
static int kept_cmp(const void *a, const void *b)
{
    const KeptLine *x = a, *y = b;
    int hx = x->pl != -1, hy = y->pl != -1;
    if (hx != hy) return hx - hy;
    if (hx && x->pl != y->pl) return x->pl < y->pl ? -1 : 1;
    return (x->order > y->order) - (x->order < y->order);
}

/* set_rules */
bool nml_cancels_set_rules(const char *root, int64_t char_id, const NmlRule *rules, size_t n_rules, StrList *written,
                           SrcPatchErr *err)
{
    char *path = pl_com_path(root), *raw = NULL, *text = NULL, *body = NULL, *g1 = NULL, *g3 = NULL;
    const char *nl;
    PyReMatch *m = NULL;
    StrList lines = {0};
    VEC(KeptLine) kept = {0};
    bool ok = true;
    strlist_free(written);
    err_clear(err);
    if (!util_file_exists(path)) {
        ok = fail(err, "SrcPatchError", "%s not found", src_region_path(SRC_REGION_NML_CANCEL_RULES));
        goto done;
    }
    raw = read_text(path, err);
    if (!raw) {
        ok = false;
        goto done;
    }
    nl = strstr(raw, "\r\n") ? "\r\n" : "\n";
    text = util_replace(raw, "\r\n", "\n");
    m = region(text, err);
    if (!m) {
        ok = false;
        goto done;
    }
    body = pyre_m_group(m, 2);
    g1 = pyre_m_group(m, 1);
    g3 = pyre_m_group(m, 3);
    lines = util_py_split(body, "\n");
    for (size_t i = 0; ok && i < lines.n; i++) {
        char *s = util_py_strip(lines.v[i]);
        bool blank = !*s;
        int64_t pl;
        NmlRule rule;
        int r;
        free(s);
        if (blank) continue;
        r = parse_row(lines.v[i], &pl, &rule, err);
        if (r < 0) {
            ok = false;
            break;
        }
        if (r > 0) free(rule.comment);
        if (r == 0 || pl != char_id) {
            KeptLine k = {r == 0 ? -1 : pl, util_py_rstrip(lines.v[i]), kept.n};
            VEC_PUSH(&kept, k);
        }
    }
    for (size_t i = 0; ok && i < n_rules; i++) {
        char *row;
        if (!rules[i].dirs) continue;
        if (!nml_cancels_format_rule(char_id, &rules[i], &row, err)) {
            ok = false;
            break;
        }
        KeptLine k = {char_id, row, kept.n};
        VEC_PUSH(&kept, k);
    }
    if (ok) {
        StrBuf sb;
        char *new_text;
        size_t start = (size_t)pyre_m_start(m, 0), end = (size_t)pyre_m_end(m, 0);
        if (kept.n) qsort(kept.v, kept.n, sizeof *kept.v, kept_cmp);
        sb_init(&sb);
        sb_putn(&sb, text, start);
        sb_puts(&sb, g1);
        sb_puts(&sb, "\n");
        for (size_t i = 0; i < kept.n; i++) sb_printf(&sb, "%s%s", i ? "\n" : "", kept.v[i].line);
        if (kept.n) sb_puts(&sb, "\n");
        sb_puts(&sb, "\t");
        sb_puts(&sb, g3);
        sb_puts(&sb, text + end);
        new_text = sb_take(&sb); /* no kept line is empty: a blank line is skipped, the others are rstripped */
        if (strcmp(new_text, text)) {
            char *bytes = util_replace(new_text, "\n", nl);
            if (util_write_bytes(path, bytes, strlen(bytes))) strlist_push(written, path);
            else ok = os_error(err, path);
            free(bytes);
        }
        free(new_text);
    }
done:
    for (size_t i = 0; i < kept.n; i++) free(kept.v[i].line);
    VEC_FREE(&kept);
    strlist_free(&lines);
    if (m) pyre_match_free(m);
    free(g1);
    free(g3);
    free(body);
    free(text);
    free(raw);
    free(path);
    return ok;
}

/* apply_change */
bool nml_cancels_apply_change(const char *root, int64_t char_id, const NmlRule *rules, size_t n_rules,
                              StrList *written, SrcPatchErr *err)
{
    return nml_cancels_set_rules(root, char_id, rules, n_rules, written, err);
}

/* files_for */
StrList nml_cancels_files_for(void)
{
    StrList out = {0};
    strlist_push(&out, src_region_path(SRC_REGION_NML_CANCEL_RULES));
    return out;
}

/* ---- the normals of a character ---- */

void nml_cancels_normals_free(NmlNormalVec *v)
{
    for (size_t i = 0; i < v->n; i++) {
        free(v->v[i].name);
        VEC_FREE(&v->v[i].atck_nos);
    }
    VEC_FREE(v);
}

int64_t nml_cancels_normal_tgt(const NmlNormal *n)
{
    return nml_cancels_tgt_value(n->stance, n->pk, n->level);
}

bool nml_cancels_normal_button(const NmlNormal *n, char out[3])
{
    int64_t lv = n->level < 0 ? n->level + 3 : n->level, pk = n->pk < 0 ? n->pk + 2 : n->pk;
    if (lv < 0 || lv >= 3 || pk < 0 || pk >= 2) return false;
    out[0] = NML_CANCELS_LEVELS[lv];
    out[1] = "PK"[pk];
    out[2] = '\0';
    return true;
}

/* _plain_name (the stance is 0, 1 or 2 here) */
static char *plain_name(int64_t stance, int64_t pk, int64_t level)
{
    static const char *const prefix[3] = {"5", "2", "j."};
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s%c%c", prefix[stance], NML_CANCELS_LEVELS[level], "PK"[pk]);
    return sb_take(&sb);
}

/* _dirs_of_keys: the class the game files a command normal under, the first of forward, back, up, down the move tests
 * (nml_dir_cls); on the ground only forward and back are told apart. */
static int64_t dirs_of_keys(int64_t stance, const FdCommandNormal *c)
{
    for (size_t i = 0; i < 4; i++) {
        bool held = false;
        for (size_t k = 0; k < c->nkeys && !held; k++) held = !strcmp(c->keys[k], KEY_ORDER[i].key);
        if (!held) continue;
        if (stance != 2 && i >= 2) continue;
        return KEY_ORDER[i].dir;
    }
    return 0;
}

/* _sibling_hits: the later hits of a multi-hit record (pl00_at_fwd_hp_1 is followed by pl00_at_fwd_hp_2). */
static void sibling_hits(const McDefs *defs, int64_t atck_no, NmlI64Vec *out)
{
    const McDefRow *row = move_catalog_src_def_row(&defs->at_by_value, atck_no);
    PyReMatch *m = pyre_match(pyre_cached(AT_SIBLING_RE, 0), row ? row->sym : "", 0, PYRE_END);
    char *stem, *num;
    if (!m) return;
    stem = pyre_m_group(m, 1);
    num = pyre_m_group(m, 2);
    pyre_match_free(m);
    if (!strcmp(num, "1")) {
        for (int64_t n = 2;; n++) {
            StrBuf want;
            const McDefRow *hit = NULL;
            sb_init(&want);
            sb_printf(&want, "%s_%lld", stem, (long long)n);
            /* by_sym = {s: v ...}: a symbol written twice keeps the later value */
            for (size_t i = defs->at_by_value.n; i-- > 0 && !hit;)
                if (!strcmp(defs->at_by_value.v[i].sym, want.s)) hit = &defs->at_by_value.v[i];
            sb_free(&want);
            if (!hit) break;
            VEC_PUSH(out, hit->value);
        }
    }
    free(stem);
    free(num);
}

typedef struct {
    int64_t stance, pk, level, dirs;
} Taken;

/* normals */
NmlNormalVec nml_cancels_normals(const char *root, int64_t char_id)
{
    FdCommandNormalVec cmds = frame_data_extract_command_normals(root, char_id);
    McDefs *defs = move_catalog_src_parse_defs(root, (int)char_id);
    VEC(Taken) taken = {0};
    NmlNormalVec cmd_list = {0}, out = {0};
    for (size_t i = 0; i < cmds.n; i++) {
        const FdCommandNormal *c = &cmds.v[i];
        int64_t stance = -1, d;
        size_t k;
        NmlNormal n;
        for (int s = 0; s < 3; s++)
            if (!strcmp(c->stance, nml_cancels_stances[s])) stance = s;
        if (stance < 0) continue;
        d = dirs_of_keys(stance, c);
        if (!d) continue;
        for (k = 0; k < taken.n; k++)
            if (taken.v[k].stance == stance && taken.v[k].pk == c->pk && taken.v[k].level == c->kase) break;
        if (k == taken.n) {
            Taken t = {stance, c->pk, c->kase, 0};
            VEC_PUSH(&taken, t);
        }
        taken.v[k].dirs |= d;
        memset(&n, 0, sizeof n);
        n.name = util_xstrdup(c->command);
        n.stance = stance;
        n.pk = c->pk;
        n.level = c->kase;
        n.dirs = d;
        n.command = true;
        if (c->has_atck_no) {
            VEC_PUSH(&n.atck_nos, c->atck_no);
            sibling_hits(defs, c->atck_no, &n.atck_nos);
        }
        VEC_PUSH(&cmd_list, n);
    }
    for (int64_t stance = 0; stance < 3; stance++) {
        int64_t mask = stance == 2 ? NML_CANCELS_DIR_ANY : NML_CANCELS_GROUND_DIRS;
        for (int64_t pk = 0; pk < 2; pk++)
            for (int64_t level = 0; level < 3; level++) {
                int64_t t = 0;
                NmlNormal n;
                for (size_t k = 0; k < taken.n; k++)
                    if (taken.v[k].stance == stance && taken.v[k].pk == pk && taken.v[k].level == level)
                        t = taken.v[k].dirs;
                memset(&n, 0, sizeof n);
                n.name = plain_name(stance, pk, level);
                n.stance = stance;
                n.pk = pk;
                n.level = level;
                n.dirs = mask & ~t;
                VEC_PUSH(&n.atck_nos, nml_cancels_tgt_value(stance, pk, level));
                VEC_PUSH(&out, n);
            }
    }
    for (size_t i = 0; i < cmd_list.n; i++) VEC_PUSH(&out, cmd_list.v[i]);
    VEC_FREE(&cmd_list);
    VEC_FREE(&taken);
    move_catalog_src_defs_free(defs);
    frame_data_command_normals_free(&cmds);
    return out;
}

/* sources */
NmlNormalVec nml_cancels_sources(const char *root, int64_t char_id)
{
    return nml_cancels_normals(root, char_id);
}

/* source_of */
int64_t nml_cancels_source_of(const NmlNormal *n)
{
    return n->atck_nos.n ? n->atck_nos.v[0] : nml_cancels_normal_tgt(n);
}

static bool runs(const NmlNormal *n, int64_t atck_no)
{
    for (size_t i = 0; i < n->atck_nos.n; i++)
        if (n->atck_nos.v[i] == atck_no) return true;
    return false;
}

/* expand_sources */
NmlI64Vec nml_cancels_expand_sources(const char *root, int64_t char_id, int64_t src)
{
    NmlNormalVec ns = nml_cancels_normals(root, char_id);
    NmlI64Vec out = {0};
    bool found = false;
    for (size_t i = 0; i < ns.n && !found; i++)
        if (runs(&ns.v[i], src)) {
            for (size_t k = 0; k < ns.v[i].atck_nos.n; k++) VEC_PUSH(&out, ns.v[i].atck_nos.v[k]);
            found = true;
        }
    if (!found) VEC_PUSH(&out, src);
    nml_cancels_normals_free(&ns);
    return out;
}

/* ---- rules <-> the names the panel shows ---- */

/* names_for */
StrList nml_cancels_names_for(const char *root, int64_t char_id, const NmlRule *rule)
{
    NmlNormalVec ns = nml_cancels_normals(root, char_id);
    StrList out = {0};
    for (size_t i = 0; i < ns.n; i++)
        if (nml_cancels_normal_tgt(&ns.v[i]) == rule->tgt && (ns.v[i].dirs & rule->dirs))
            strlist_push(&out, ns.v[i].name);
    nml_cancels_normals_free(&ns);
    return out;
}

static int cmp_i64(int64_t a, int64_t b)
{
    return (a > b) - (a < b);
}

static int allowed_cmp(const void *a, const void *b)
{
    const NmlAllowed *const *x = a, *const *y = b;
    return cmp_i64((*x)->src, (*y)->src);
}

typedef struct {
    int64_t tgt, dirs;
} Merged;

static int merged_cmp(const void *a, const void *b)
{
    const Merged *x = a, *y = b;
    return cmp_i64(x->tgt, y->tgt);
}

/* rules_from_names */
bool nml_cancels_rules_from_names(const char *root, int64_t char_id, const NmlAllowed *allowed, size_t n_allowed,
                                  NmlRuleVec *out, SrcPatchErr *err)
{
    NmlNormalVec ns = nml_cancels_normals(root, char_id);
    const NmlAllowed **order = n_allowed ? util_xmalloc(n_allowed * sizeof *order) : NULL;
    bool ok = true;
    memset(out, 0, sizeof *out);
    err_clear(err);
    for (size_t i = 0; i < n_allowed; i++) order[i] = &allowed[i];
    if (n_allowed) qsort(order, n_allowed, sizeof *order, allowed_cmp);
    for (size_t i = 0; ok && i < n_allowed; i++) {
        VEC(Merged) merged = {0};
        NmlI64Vec hits;
        for (size_t k = 0; ok && k < order[i]->n_names; k++) {
            const char *name = order[i]->names[k];
            const NmlNormal *n = NULL;
            int64_t tgt;
            size_t j;
            for (size_t q = ns.n; q-- > 0 && !n;) /* by_name: a name listed twice keeps the later normal */
                if (!strcmp(ns.v[q].name, name)) n = &ns.v[q];
            if (!n) {
                const ConstChar *cc = constants_char_by_id(char_id);
                StrBuf who;
                sb_init(&who);
                if (cc) sb_puts(&who, cc->name);
                else put_hex(&who, char_id);
                fail(err, "SrcPatchError", "%s is not a normal of %s", name, who.s);
                sb_free(&who);
                ok = false;
                break;
            }
            tgt = nml_cancels_normal_tgt(n);
            for (j = 0; j < merged.n && merged.v[j].tgt != tgt; j++) {
            }
            if (j == merged.n) {
                Merged mg = {tgt, 0};
                VEC_PUSH(&merged, mg);
            }
            merged.v[j].dirs |= n->dirs;
        }
        if (ok) {
            if (merged.n) qsort(merged.v, merged.n, sizeof *merged.v, merged_cmp);
            hits = nml_cancels_expand_sources(root, char_id, order[i]->src);
            for (size_t h = 0; h < hits.n; h++)
                for (size_t j = 0; j < merged.n; j++) {
                    NmlRule r = {hits.v[h], merged.v[j].tgt, merged.v[j].dirs, NULL};
                    VEC_PUSH(out, r);
                }
            VEC_FREE(&hits);
        }
        VEC_FREE(&merged);
    }
    if (!ok) nml_cancels_rules_free(out);
    free(order);
    nml_cancels_normals_free(&ns);
    return ok;
}

typedef struct {
    int64_t src, st, pk;
    unsigned lvs; /* bit lv for each level a rule allows */
} WarnGroup;

static int warn_cmp(const void *a, const void *b)
{
    const WarnGroup *x = a, *y = b;
    if (x->src != y->src) return cmp_i64(x->src, y->src);
    if (x->st != y->st) return cmp_i64(x->st, y->st);
    return cmp_i64(x->pk, y->pk);
}

/* warnings */
bool nml_cancels_warnings(const char *root, int64_t char_id, const NmlRule *rules, size_t n_rules, StrList *out,
                          SrcPatchErr *err)
{
    VEC(WarnGroup) groups = {0};
    bool ok = true;
    (void)root;
    (void)char_id;
    memset(out, 0, sizeof *out);
    err_clear(err);
    for (size_t i = 0; i < n_rules; i++) {
        int64_t st, pk, lv;
        size_t k;
        nml_cancels_tgt_parts(rules[i].tgt, &st, &pk, &lv);
        for (k = 0; k < groups.n; k++)
            if (groups.v[k].src == rules[i].src && groups.v[k].st == st && groups.v[k].pk == pk) break;
        if (k == groups.n) {
            WarnGroup g = {rules[i].src, st, pk, 0};
            VEC_PUSH(&groups, g);
        }
        groups.v[k].lvs |= 1u << lv;
    }
    if (groups.n) qsort(groups.v, groups.n, sizeof *groups.v, warn_cmp);
    for (size_t i = 0; ok && i < groups.n; i++) {
        const WarnGroup *g = &groups.v[i];
        const char *pre;
        StrBuf sb;
        if ((g->lvs & 3u) != 3u) continue;
        if (!stance_prefix(g->st, &pre, err)) {
            ok = false;
            break;
        }
        sb_init(&sb);
        sb_puts(&sb, "0x");
        put_hex02(&sb, g->src);
        sb_printf(&sb, ": %s%c%c is unreachable because %s%c%c is allowed too (the light button gives the medium "
                       "whenever a rule allows it)",
                  pre, 'L', "PK"[g->pk], pre, 'M', "PK"[g->pk]);
        VEC_PUSH(out, sb_take(&sb));
    }
    if (!ok) strlist_free(out);
    VEC_FREE(&groups);
    return ok;
}
