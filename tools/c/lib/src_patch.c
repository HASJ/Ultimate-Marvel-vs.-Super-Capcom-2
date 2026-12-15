/* src_patch: see src_patch.h. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backup_git.h"
#include "code_timing.h"
#include "pyre.h"
#include "src_patch.h"

int src_patch_write_calls = 0;

void src_patch_err_free(SrcPatchErr *e)
{
    free(e->msg);
    e->msg = NULL;
    e->type = NULL;
}

static bool sp_fail(SrcPatchErr *err, const char *fmt, ...) UTIL_PRINTF(2, 3);
static bool sp_fail(SrcPatchErr *err, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    err->type = "SrcPatchError";
    err->msg = sb_take(&sb);
    return false;
}

/* str(Path(root) / a / b) */
static char *sp_path(const char *root, const char *a, const char *b)
{
    char *p = backup_git_path_join(root, a), *q = backup_git_path_join(p, b);
    free(p);
    return q;
}

static const char *sp_basename(const char *path)
{
    const char *s = strrchr(path, '\\'), *t = strrchr(path, '/');
    if (t && (!s || t > s)) s = t;
    return s ? s + 1 : path;
}

/* ---- reading and writing ---- */

/* _read: the file's bytes (latin-1 text, line endings untouched). NULL with *err set when it cannot be read. */
static char *sp_read(const char *path, SrcPatchErr *err)
{
    size_t len;
    unsigned char *b = util_read_bytes(path, &len);
    if (!b) {
        char *r = code_timing_py_repr_str(path);
        if (util_file_exists(path)) sp_fail(err, "cannot read %s: [Errno 13] Permission denied: %s", path, r);
        else sp_fail(err, "cannot read %s: [Errno 2] No such file or directory: %s", path, r);
        free(r);
        return NULL;
    }
    if (memchr(b, 0, len)) util_die("%s holds a NUL byte", path);
    return (char *)b;
}

static bool sp_write(const char *path, const char *old, const char *new_text, StrList *written, SrcPatchErr *err)
{
    src_patch_write_calls++;
    if (!strcmp(old, new_text)) return true;
    if (!util_write_bytes(path, new_text, strlen(new_text))) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "cannot write %s", path);
        err->type = "OSError";
        err->msg = sb_take(&sb);
        return false;
    }
    frame_data_clear_source_caches();
    strlist_push(written, path);
    return true;
}

static void sp_begin(StrList *written, SrcPatchErr *err)
{
    strlist_free(written);
    err->type = NULL;
    err->msg = NULL;
}

static bool sp_slot(SrcPatchSlot slot, int64_t *idx, SrcPatchErr *err)
{
    if (slot.name) {
        char *r;
        for (int i = 0; i < 3; i++)
            if (!strcmp(slot.name, src_patch_slot_names[i])) {
                *idx = i;
                return true;
            }
        r = code_timing_py_repr_str(slot.name);
        sp_fail(err, "unknown assist slot %s (expected one of %s, %s, %s)", r, src_patch_slot_names[0],
                src_patch_slot_names[1], src_patch_slot_names[2]);
        free(r);
        return false;
    }
    if (!(0 <= slot.index && slot.index < 3))
        return sp_fail(err, "assist slot %lld is not 0, 1 or 2", (long long)slot.index);
    *idx = slot.index;
    return true;
}

static bool sp_check_char(int64_t char_id, SrcPatchErr *err)
{
    if (!(0 <= char_id && char_id <= 0x3A))
        return sp_fail(err, "character id %lld is outside 0x00-0x3a", (long long)char_id);
    return true;
}

typedef SrcPatchEdit SpEdit;
typedef SrcPatchEdits SpEdits;

static void sp_edit_push(SpEdits *v, size_t start, size_t end, const char *text)
{
    SpEdit e;
    e.start = start;
    e.end = end;
    e.text = util_xstrdup(text);
    VEC_PUSH(v, e);
}

static void sp_edits_free(SpEdits *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].text);
    VEC_FREE(v);
}

/* sorted(edits, reverse=True): by start, then end, then the text, largest first */
static int sp_edit_cmp(const void *a, const void *b)
{
    const SpEdit *x = a, *y = b;
    if (x->start != y->start) return x->start < y->start ? 1 : -1;
    if (x->end != y->end) return x->end < y->end ? 1 : -1;
    return -strcmp(x->text, y->text);
}

/* _apply: text[:start] + new + text[end:] for each edit, last first. Malloc'ed. */
static char *sp_apply(const char *text, SpEdits *edits)
{
    char *cur = util_xstrdup(text);
    if (edits->n > 1) qsort(edits->v, edits->n, sizeof *edits->v, sp_edit_cmp);
    for (size_t i = 0; i < edits->n; i++) {
        size_t len = strlen(cur), s = edits->v[i].start, e = edits->v[i].end;
        StrBuf sb;
        if (s > len) s = len;
        if (e > len) e = len;
        if (e < s) e = s;
        sb_init(&sb);
        sb_putn(&sb, cur, s);
        sb_puts(&sb, edits->v[i].text);
        sb_puts(&sb, cur + e);
        free(cur);
        cur = sb_take(&sb);
    }
    return cur;
}

/* "[key, a, b]": [key] + sorted(shared) as Python prints the list */
static char *sp_slot_list(int64_t key, const IntVec *shared)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "[%lld", (long long)key);
    for (size_t i = 0; i < shared->n; i++) sb_printf(&sb, ", %lld", (long long)shared->v[i]);
    sb_putc(&sb, ']');
    return sb_take(&sb);
}

static int sp_i64_cmp(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return x < y ? -1 : x > y;
}

/* sorted(n for n, s in sites.items() if n != key and s.<macro|level>_span == span) */
static void sp_shared(const FdPersonalSites *sites, int64_t key, bool level, const int64_t span[2], IntVec *out)
{
    out->n = 0;
    for (size_t i = 0; i < sites->n; i++) {
        const FdPersonalSite *s = &sites->v[i];
        if (s->slot == key) continue;
        if (level) {
            if (!s->has_level_span || s->level_span[0] != span[0] || s->level_span[1] != span[1]) continue;
        } else if (s->macro_span[0] != span[0] || s->macro_span[1] != span[1]) {
            continue;
        }
        VEC_PUSH(out, s->slot);
    }
    if (out->n > 1) qsort(out->v, out->n, sizeof *out->v, sp_i64_cmp);
}

static const FdPersonalSite *sp_site(const FdPersonalSites *sites, int64_t key)
{
    for (size_t i = 0; i < sites->n; i++)
        if (sites->v[i].slot == key) return &sites->v[i];
    return NULL;
}

/* str() of an Optional[int], into buf */
static const char *sp_opt_str(bool has, int64_t v, char buf[24])
{
    if (!has) return "None";
    snprintf(buf, 24, "%lld", (long long)v);
    return buf;
}

/* ---- assist and team-hyper moves ---- */

/* _macro_defined: a character without include/plXX_def.h is not checked. */
static bool sp_macro_defined(const char *root, int64_t char_id, const char *macro, bool *defined, SrcPatchErr *err)
{
    char name[32], *header, *text, *esc, *pat;
    StrBuf sb;
    PyRe *re;
    PyReMatch *m;
    snprintf(name, sizeof name, "pl%02llx_def.h", (long long)char_id);
    header = sp_path(root, "include", name);
    if (!util_file_exists(header)) {
        free(header);
        *defined = true;
        return true;
    }
    text = sp_read(header, err);
    free(header);
    if (!text) return false;
    esc = pyre_escape(macro);
    sb_init(&sb);
    sb_printf(&sb, "^[ \\t]*#[ \\t]*define[ \\t]+%s\\b", esc);
    pat = sb_take(&sb);
    re = pyre_cached(pat, PYRE_M);
    m = pyre_search(re, text, 0, PYRE_END);
    *defined = m != NULL;
    pyre_match_free(m);
    free(pat);
    free(esc);
    free(text);
    return true;
}

static bool sp_level_differs(SrcPatchOpt level, const FdPersonalSite *site)
{
    return level.set && (!site->has_level || level.v != site->level);
}

/* _twin_edits: appends to out */
static bool sp_twin_edits(const char *text, int64_t char_id, int64_t key, const char *routine, const char *twin_routine,
                          const FdPersonalSite *site, const char *macro, SrcPatchOpt level, SpEdits *out,
                          SrcPatchErr *err)
{
    char func[96], tfunc[96], hint[96], num[24], b1[24], b2[24];
    size_t ts, te;
    char *tbody, *l;
    FdPersonalSites tsites = {0};
    const FdPersonalSite *tsite;
    IntVec shared = {0};
    bool ok = false;
    snprintf(func, sizeof func, "pl%02llx_sp_%s", (long long)char_id, routine);
    snprintf(tfunc, sizeof tfunc, "pl%02llx_sp_%s", (long long)char_id, twin_routine);
    snprintf(hint, sizeof hint, "; twin=False changes %s alone", routine);
    if (!frame_data_c_function_span(text, tfunc, &ts, &te)) return sp_fail(err, "%s does not exist%s", tfunc, hint);
    tbody = util_xstrndup(text + ts, te - ts);
    frame_data_personal_sites(tbody, char_id, &tsites);
    free(tbody);
    tsite = sp_site(&tsites, key);
    if (!tsite) {
        sp_fail(err, "%s names no move for slot %lld, %s does%s", tfunc, (long long)key, func, hint);
        goto done;
    }
    if (strcmp(tsite->macro, site->macro) || tsite->has_level != site->has_level ||
        (site->has_level && tsite->level != site->level)) {
        sp_fail(err, "slot %lld: %s holds (%s, %s) but %s holds (%s, %s)%s", (long long)key, func, site->macro,
                sp_opt_str(site->has_level, site->level, b1), tfunc, tsite->macro,
                sp_opt_str(tsite->has_level, tsite->level, b2), hint);
        goto done;
    }
    if (macro && strcmp(macro, site->macro)) {
        sp_shared(&tsites, key, false, tsite->macro_span, &shared);
        if (shared.n) {
            l = sp_slot_list(key, &shared);
            sp_fail(err, "%s: slots %s share one `pl_sp_type =`, %s does not%s", tfunc, l, func, hint);
            free(l);
            goto done;
        }
        sp_edit_push(out, ts + (size_t)tsite->macro_span[0], ts + (size_t)tsite->macro_span[1], macro);
    }
    if (sp_level_differs(level, site)) {
        if (!tsite->has_level_span) {
            sp_fail(err, "%s: slot %lld has no `atck_level` number to change%s", tfunc, (long long)key, hint);
            goto done;
        }
        sp_shared(&tsites, key, true, tsite->level_span, &shared);
        if (shared.n) {
            l = sp_slot_list(key, &shared);
            sp_fail(err, "%s: slots %s share one `atck_level`, %s does not%s", tfunc, l, func, hint);
            free(l);
            goto done;
        }
        snprintf(num, sizeof num, "%lld", (long long)level.v);
        sp_edit_push(out, ts + (size_t)tsite->level_span[0], ts + (size_t)tsite->level_span[1], num);
    }
    ok = true;
done:
    VEC_FREE(&shared);
    frame_data_personal_sites_free(&tsites);
    return ok;
}

/* _set_personal */
static bool sp_set_personal(const char *root, int64_t char_id, SrcPatchSlot slot, const char *routine,
                            const char *macro, SrcPatchOpt level, SrcPatchOpt entry, const char *twin_routine,
                            StrList *written, SrcPatchErr *err)
{
    int64_t idx, key, maxk = 0;
    char pat[64], name[32], func[96], num[24], *path = NULL, *text = NULL, *body, *new_text, *l;
    size_t s, e;
    FdPersonalSites sites = {0};
    const FdPersonalSite *site;
    SpEdits edits = {0};
    IntVec shared = {0};
    bool ok = false, defined;
    sp_begin(written, err);
    if (!sp_check_char(char_id, err)) return false;
    if (!sp_slot(slot, &idx, err)) return false;
    if (macro) {
        PyRe *re;
        PyReMatch *m;
        snprintf(pat, sizeof pat, "pl%02llx_sp_\\w+", (long long)char_id);
        re = pyre_cached(pat, 0);
        m = pyre_fullmatch(re, macro, 0, PYRE_END);
        if (!m) {
            char *r = code_timing_py_repr_str(macro);
            sp_fail(err, "%s is not a pl%02llx_sp_* move", r, (long long)char_id);
            free(r);
            return false;
        }
        pyre_match_free(m);
        if (!sp_macro_defined(root, char_id, macro, &defined, err)) return false;
        if (!defined) return sp_fail(err, "%s is not defined in include/pl%02llx_def.h", macro, (long long)char_id);
    }
    if (level.set && !(0 <= level.v && level.v <= 255))
        return sp_fail(err, "atck_level %lld does not fit a Uint8", (long long)level.v);
    snprintf(name, sizeof name, "s_pl%02llx.c", (long long)char_id);
    path = sp_path(root, "src", name);
    text = sp_read(path, err);
    if (!text) goto done;
    snprintf(func, sizeof func, "pl%02llx_sp_%s", (long long)char_id, routine);
    if (!frame_data_c_function_span(text, func, &s, &e)) {
        sp_fail(err, "%s has no %s", sp_basename(path), func);
        goto done;
    }
    body = util_xstrndup(text + s, e - s);
    frame_data_personal_sites(body, char_id, &sites);
    free(body);
    for (size_t i = 0; i < sites.n; i++)
        if (i == 0 || sites.v[i].slot > maxk) maxk = sites.v[i].slot;
    if (!sites.n) maxk = 0;
    key = entry.set ? entry.v : idx;
    if (!entry.set && idx == 2 && maxk > 2) {
        sp_fail(err, "%s: slot 2 picks one of %lld moves (entries 2..%lld); name one with entry=", func,
                (long long)(maxk - 1), (long long)maxk);
        goto done;
    }
    site = sp_site(&sites, key);
    if (!site) {
        sp_fail(err, "%s names no move for slot %lld", func, (long long)key);
        goto done;
    }
    if (macro && strcmp(macro, site->macro)) {
        sp_shared(&sites, key, false, site->macro_span, &shared);
        if (shared.n) {
            l = sp_slot_list(key, &shared);
            sp_fail(err, "%s: slots %s share one `pl_sp_type =`; one slot cannot change alone", func, l);
            free(l);
            goto done;
        }
        sp_edit_push(&edits, s + (size_t)site->macro_span[0], s + (size_t)site->macro_span[1], macro);
    }
    if (sp_level_differs(level, site)) {
        if (!site->has_level_span) {
            sp_fail(err, "%s: slot %lld has no `atck_level` number to change", func, (long long)key);
            goto done;
        }
        sp_shared(&sites, key, true, site->level_span, &shared);
        if (shared.n) {
            l = sp_slot_list(key, &shared);
            sp_fail(err, "%s: slots %s share one `atck_level`; one slot cannot change alone", func, l);
            free(l);
            goto done;
        }
        snprintf(num, sizeof num, "%lld", (long long)level.v);
        sp_edit_push(&edits, s + (size_t)site->level_span[0], s + (size_t)site->level_span[1], num);
    }
    if (twin_routine && edits.n &&
        !sp_twin_edits(text, char_id, key, routine, twin_routine, site, macro, level, &edits, err))
        goto done;
    new_text = sp_apply(text, &edits);
    ok = sp_write(path, text, new_text, written, err);
    free(new_text);
done:
    VEC_FREE(&shared);
    sp_edits_free(&edits);
    frame_data_personal_sites_free(&sites);
    free(text);
    free(path);
    return ok;
}

bool src_patch_set_assist(const char *root, int64_t char_id, SrcPatchSlot slot, const char *macro, SrcPatchOpt level,
                          bool twin, StrList *written, SrcPatchErr *err)
{
    return sp_set_personal(root, char_id, slot, "assist", macro, level, SRC_PATCH_NONE, twin ? "zero" : NULL, written,
                           err);
}

bool src_patch_set_unison(const char *root, int64_t char_id, SrcPatchSlot slot, const char *macro, SrcPatchOpt level,
                          SrcPatchOpt entry, bool twin, StrList *written, SrcPatchErr *err)
{
    return sp_set_personal(root, char_id, slot, "unison", macro, level, entry, twin ? "gattai" : NULL, written, err);
}

bool src_patch_set_counter(const char *root, int64_t char_id, SrcPatchSlot slot, const char *macro, SrcPatchOpt level,
                           StrList *written, SrcPatchErr *err)
{
    return sp_set_personal(root, char_id, slot, "zero", macro, level, SRC_PATCH_NONE, NULL, written, err);
}

/* ---- tables of numbers ---- */

static bool sp_set_table_entry(const char *root, const char *filename, const char *table_re, const char *table_name,
                               int64_t index, int64_t value, int64_t lo, int64_t hi, StrList *written, SrcPatchErr *err)
{
    char *path, *text, *inner;
    PyReMatch *m, *hit = NULL, *nm;
    PyReIter *it;
    size_t count = 0, base;
    bool ok = false;
    if (!(lo <= value && value <= hi))
        return sp_fail(err, "%s entry %lld is outside %lld..%lld", table_name, (long long)value, (long long)lo,
                       (long long)hi);
    path = sp_path(root, "src", filename);
    text = sp_read(path, err);
    if (!text) {
        free(path);
        return false;
    }
    m = pyre_search(pyre_cached(table_re, 0), text, 0, PYRE_END);
    if (!m) {
        sp_fail(err, "%s has no %s", filename, table_name);
        free(text);
        free(path);
        return false;
    }
    base = (size_t)pyre_m_end(m, 0);
    inner = frame_data_brace_text(text, base - 1);
    it = pyre_finditer(pyre_cached("-?\\d+", 0), inner, 0, PYRE_END);
    while ((nm = pyre_iter_next(it))) {
        if ((int64_t)count == index) hit = nm;
        else pyre_match_free(nm);
        count++;
    }
    pyre_iter_free(it);
    if (index >= (int64_t)count) {
        sp_fail(err, "%s has %zu numbers; entry %lld is not there", table_name, count, (long long)index);
    } else {
        SpEdits edits = {0};
        char num[24], *new_text;
        snprintf(num, sizeof num, "%lld", (long long)value);
        sp_edit_push(&edits, base + (size_t)pyre_m_start(hit, 0), base + (size_t)pyre_m_end(hit, 0), num);
        new_text = sp_apply(text, &edits);
        ok = sp_write(path, text, new_text, written, err);
        free(new_text);
        sp_edits_free(&edits);
    }
    pyre_match_free(hit);
    free(inner);
    pyre_match_free(m);
    free(text);
    free(path);
    return ok;
}

bool src_patch_set_entry_offset(const char *root, int64_t char_id, SrcPatchSlot slot, int64_t value, StrList *written,
                                SrcPatchErr *err)
{
    int64_t idx;
    sp_begin(written, err);
    if (!sp_check_char(char_id, err)) return false;
    if (!sp_slot(slot, &idx, err)) return false;
    return sp_set_table_entry(root, "chrdef.c", "change_in_ofs_tbl\\s*\\[[^\\]]*\\]\\s*\\[\\s*3\\s*\\]\\s*=\\s*\\{",
                              "change_in_ofs_tbl", char_id * 3 + idx, value, -32768, 32767, written, err);
}

bool src_patch_set_assist_type(const char *root, int64_t char_id, SrcPatchSlot slot, int64_t value, StrList *written,
                               SrcPatchErr *err)
{
    int64_t idx, hi;
    const StrList *names;
    sp_begin(written, err);
    if (!sp_check_char(char_id, err)) return false;
    frame_data_clear_source_caches();
    names = frame_data_assist_type_list(root);
    hi = names->n ? (int64_t)names->n - 1 : 127;
    if (!sp_slot(slot, &idx, err)) return false;
    return sp_set_table_entry(root, "sel_light.c",
                              "sel_glow_step_tbl\\s*\\[\\s*\\d+\\s*\\]\\s*\\[\\s*3\\s*\\]\\s*=\\s*\\{",
                              "sel_glow_step_tbl", char_id * 3 + idx, value, 0, hi, written, err);
}

/* ---- timer lengths ---- */

bool src_patch_set_timer_frames(const char *root, FdTimerDuration *td, int64_t frames, StrList *written,
                                SrcPatchErr *err)
{
    char *path, *text, *line, *old, *new_num, *new_text;
    size_t nlines = 1, line_start = 0, line_end, col;
    int64_t got;
    PyReMatch *m;
    StrBuf sb;
    bool ok, is_hex;
    sp_begin(written, err);
    if (!frame_data_timer_patchable(td)) {
        char *label = frame_data_timer_label(td);
        sp_fail(err, "%s (%s) has no single number to change (%s)", td->func, td->file, label);
        free(label);
        return false;
    }
    if (!(1 <= frames && frames <= 32767))
        return sp_fail(err, "a timer of %lld frames does not fit a Sint16 (1..32767)", (long long)frames);
    path = sp_path(root, "src", td->file);
    text = sp_read(path, err);
    if (!text) {
        free(path);
        return false;
    }
    for (const char *p = text; *p; p++)
        if (*p == '\n') nlines++;
    if (!(1 <= td->value_line && td->value_line <= (int64_t)nlines)) {
        sp_fail(err, "%s has no line %lld; read the timers again", td->file, (long long)td->value_line);
        free(text);
        free(path);
        return false;
    }
    for (int64_t i = 1; i < td->value_line; i++) line_start = (size_t)(strchr(text + line_start, '\n') - text) + 1;
    line_end = line_start;
    while (text[line_end] && text[line_end] != '\n') line_end++;
    line = util_xstrndup(text + line_start, line_end - line_start); /* a "\r" stays at the end of its line */
    col = td->value_col < 0 ? 0 : (size_t)td->value_col;
    m = pyre_match(pyre_cached("0[xX][0-9a-fA-F]+|\\d+", 0), line, col, PYRE_END);
    old = m ? pyre_m_group(m, 0) : NULL;
    if (!m || pyre_m_end(m, 0) - pyre_m_start(m, 0) != td->value_len || !frame_data_timer_number(old, &got) ||
        got != td->frames) {
        sp_fail(err, "%s:%lld no longer holds %lld at column %lld; read the timers again", td->file,
                (long long)td->value_line, (long long)td->frames, (long long)td->value_col);
        free(old);
        pyre_match_free(m);
        free(line);
        free(text);
        free(path);
        return false;
    }
    sb_init(&sb);
    is_hex = old[0] == '0' && (old[1] == 'x' || old[1] == 'X');
    if (is_hex) {
        bool lower = true, alpha = false;
        for (const char *d = old + 2; *d; d++) {
            if (*d >= 'A' && *d <= 'F') lower = false;
            if ((*d >= 'a' && *d <= 'f') || (*d >= 'A' && *d <= 'F')) alpha = true;
        }
        sb_putn(&sb, old, 2);
        if (lower && alpha) sb_printf(&sb, "%llx", (unsigned long long)frames);
        else sb_printf(&sb, "%llX", (unsigned long long)frames);
    } else {
        sb_printf(&sb, "%lld", (long long)frames);
    }
    new_num = sb_take(&sb);
    sb_init(&sb);
    sb_putn(&sb, text, line_start + (size_t)pyre_m_start(m, 0));
    sb_puts(&sb, new_num);
    sb_puts(&sb, text + line_start + (size_t)pyre_m_end(m, 0));
    new_text = sb_take(&sb);
    ok = sp_write(path, text, new_text, written, err);
    if (ok) {
        td->frames = frames;
        td->value_len = (int64_t)strlen(new_num);
    }
    free(new_text);
    free(new_num);
    free(old);
    pyre_match_free(m);
    free(line);
    free(text);
    free(path);
    return ok;
}

/* ---- the helpers char_props shares ---- */

void src_patch_edit_push(SrcPatchEdits *v, size_t start, size_t end, const char *text)
{
    sp_edit_push(v, start, end, text);
}

void src_patch_edits_free(SrcPatchEdits *v)
{
    sp_edits_free(v);
}

char *src_patch_apply(const char *text, SrcPatchEdits *edits)
{
    return sp_apply(text, edits);
}

char *src_patch_read(const char *path, SrcPatchErr *err)
{
    return sp_read(path, err);
}

bool src_patch_write(const char *path, const char *old, const char *new_text, StrList *written, SrcPatchErr *err)
{
    return sp_write(path, old, new_text, written, err);
}

bool src_patch_check_char(int64_t char_id, SrcPatchErr *err)
{
    return sp_check_char(char_id, err);
}

bool src_patch_fail(SrcPatchErr *err, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    err->type = "SrcPatchError";
    err->msg = sb_take(&sb);
    return false;
}
