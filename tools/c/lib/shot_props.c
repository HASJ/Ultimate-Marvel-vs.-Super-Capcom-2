/* shot_props: see shot_props.h. */
#include "shot_props.h"

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backup_git.h"
#include "calc_core.h"
#include "csrc.h"
#include "routine_run.h"

#define SHOT_DOT_X 1.6666666 /* include/player.h DOT_X */
#define SHOT_DOT_Y 2.142857  /* and DOT_Y */

double shot_props_dot_scale(int axis)
{
    return axis ? SHOT_DOT_Y : SHOT_DOT_X;
}

void shot_props_sets_free(ShotSpdSets *v)
{
    for (size_t i = 0; i < v->n; i++) {
        free(v->v[i].func);
        free(v->v[i].rhs);
    }
    VEC_FREE(v);
}

static bool ident_char(char c) { return isalnum((unsigned char)c) || c == '_'; }

/* ---- what a right side is: a number, a table or computed ---- */

/* text holds only numbers (an "f" suffix allowed), DOT_X / DOT_Y, signs, parentheses and * / + -. */
static bool number_expr(const char *text)
{
    bool digit = false;
    for (const char *q = text; *q;) {
        if (!strncmp(q, "DOT_X", 5) || !strncmp(q, "DOT_Y", 5)) {
            q += 5;
        } else if (isdigit((unsigned char)*q) || (*q == '.' && isdigit((unsigned char)q[1]))) {
            digit = true;
            while (isdigit((unsigned char)*q) || *q == '.') q++;
            if (*q == 'f' || *q == 'F') q++;
            if (ident_char(*q)) return false;
        } else if (strchr(" \t()+-*/", *q)) {
            q++;
        } else {
            return false;
        }
    }
    return digit;
}

/* The pointer name is declared const in the function (its head or a line of it): "const ... *name". */
static bool const_pointer(const CFunc *f, const char *name, size_t len)
{
    for (size_t l = 0; l <= f->lines.n; l++) {
        const char *t = l < f->lines.n ? f->lines.v[l].text : f->head;
        const char *c = t ? strstr(t, "const") : NULL;
        for (const char *q = c ? strchr(c, '*') : NULL; q; q = strchr(q + 1, '*')) {
            const char *n = q + 1;
            while (*n == ' ') n++;
            if (!strncmp(n, name, len) && !ident_char(n[len])) return true;
        }
    }
    return false;
}

/* The table reads of text (an "X->field" or "*X" with X a const pointer of the function, an "X[...]" or "X.field" with
 * X a table of the file) replaced by "1"; NULL when text reads none. Malloc'ed. */
static char *tables_out(const RrShotSrc *src, const CFunc *f, const char *text)
{
    StrBuf sb;
    sb_init(&sb);
    bool any = false;
    for (const char *q = text; *q;) {
        if (!ident_char(*q) || (q > text && ident_char(q[-1]))) {
            if (*q == '*' && (q == text || strchr(" \t(+-*/", q[-1]))) { /* "*dt" or "*dt++" */
                const char *n = q + 1;
                while (*n == ' ') n++;
                const char *e = n;
                while (ident_char(*e)) e++;
                if (e > n && const_pointer(f, n, (size_t)(e - n))) {
                    if (!strncmp(e, "++", 2)) e += 2;
                    sb_puts(&sb, "1");
                    any = true;
                    q = e;
                    continue;
                }
            }
            sb_putc(&sb, *q++);
            continue;
        }
        const char *e = q;
        while (ident_char(*e)) e++;
        char *name = util_xstrndup(q, (size_t)(e - q));
        bool table = false;
        const char *after = e;
        if (!strncmp(e, "->", 2) && strcmp(name, "ew") && const_pointer(f, q, (size_t)(e - q))) {
            table = true;
            after = e + 2;
            while (ident_char(*after)) after++;
        } else if ((*e == '[' || *e == '.') && smap_get(&src->tabs, name, NULL)) {
            table = true;
            if (*e == '[') { /* the index, then a field */
                const char *z = strchr(e, ']');
                after = z ? z + 1 : e + strlen(e);
            }
            while (*after == '.' || ident_char(*after)) after++;
        }
        free(name);
        if (table) {
            sb_puts(&sb, "1");
            any = true;
            q = after;
        } else {
            sb_putn(&sb, q, (size_t)(e - q));
            q = e;
        }
    }
    if (!any) {
        sb_free(&sb);
        return NULL;
    }
    return sb_take(&sb);
}

/* The kind of one right side, without following a name. */
static ShotSpdKind rhs_kind_flat(const RrShotSrc *src, const CFunc *f, const char *rhs)
{
    /* "c ? A : B" on the facing (disp_dir): the kind of both arms when they agree */
    const char *qm = strchr(rhs, '?'), *col = qm ? strchr(qm, ':') : NULL;
    if (qm && col && strstr(rhs, "disp_dir") && strstr(rhs, "disp_dir") < qm) {
        char *a = util_xstrndup(qm + 1, (size_t)(col - qm - 1));
        ShotSpdKind ka = rhs_kind_flat(src, f, a), kb = rhs_kind_flat(src, f, col + 1);
        free(a);
        return ka == kb ? ka : ka == SHOT_SPD_COMPUTED || kb == SHOT_SPD_COMPUTED ? SHOT_SPD_COMPUTED : SHOT_SPD_TABLE;
    }
    if (number_expr(rhs)) return SHOT_SPD_NUMBER;
    char *t = tables_out(src, f, rhs);
    ShotSpdKind k = t && number_expr(t) ? SHOT_SPD_TABLE : SHOT_SPD_COMPUTED;
    free(t);
    return k;
}

/* The text after "name =" at q (q points past the name), up to ';', trimmed and malloc'ed; NULL when q is not a plain
 * assignment. A chained "a = b = 0.0f" gives its last right side. */
static char *assign_rhs(const char *q)
{
    while (*q == ' ' || *q == '\t') q++;
    if (*q != '=' || q[1] == '=') return NULL;
    q++;
    const char *semi = strchr(q, ';');
    if (!semi) return NULL;
    for (const char *e = semi - 1; e > q; e--) /* the last "=" that is not part of ==, <=, >=, != */
        if (*e == '=' && e[1] != '=' && e[-1] != '=' && e[-1] != '<' && e[-1] != '>' && e[-1] != '!') {
            q = e + 1;
            break;
        }
    char *rhs = util_xstrndup(q, (size_t)(semi - q));
    char *a = rhs, *z = rhs + strlen(rhs);
    while (*a && isspace((unsigned char)*a)) a++;
    while (z > a && isspace((unsigned char)z[-1])) *--z = '\0';
    memmove(rhs, a, strlen(a) + 1);
    return rhs;
}

/* The kind of a right side; a lone local name ("spd", "-spd") is followed through its assignments in the function f
 * (a "name = -name" turn is skipped): the kind of them all, its first line in *via_line (0 when not followed). */
static ShotSpdKind rhs_kind(const RrShotSrc *src, const CFunc *f, const char *rhs, int64_t *via_line)
{
    *via_line = 0;
    const char *n = rhs;
    while (*n == '-' || *n == ' ' || *n == '(') n++;
    const char *e = n;
    while (ident_char(*e)) e++;
    const char *rest = e;
    while (*rest == ' ' || *rest == ')') rest++;
    if (e == n || isdigit((unsigned char)*n) || *rest || !strncmp(n, "DOT_", 4)) return rhs_kind_flat(src, f, rhs);
    size_t len = (size_t)(e - n);
    char *name = util_xstrndup(n, len);
    bool any = false, table = false, computed = false;
    for (size_t l = 0; l < f->lines.n && !computed; l++) {
        const char *t = f->lines.v[l].text;
        for (const char *q = strstr(t, name); q && !computed; q = strstr(q + 1, name)) {
            if ((q > t && (ident_char(q[-1]) || q[-1] == '>' || q[-1] == '.')) || ident_char(q[len])) continue;
            /* a declaration with a value ("Float spd = 1.0f ;") counts as an assignment */
            char *r = assign_rhs(q + len);
            if (!r) continue;
            const char *self = r;
            while (*self == '-' || *self == ' ') self++;
            bool turn = !strncmp(self, name, len) && !ident_char(self[len]) && !self[len + strspn(self + len, " ")];
            if (!turn) {
                ShotSpdKind k = rhs_kind_flat(src, f, r);
                if (!*via_line) *via_line = f->lines.v[l].line;
                any = true;
                computed = k == SHOT_SPD_COMPUTED;
                table = table || k == SHOT_SPD_TABLE;
            }
            free(r);
        }
    }
    free(name);
    if (!any || computed) return SHOT_SPD_COMPUTED; /* no assignment: a parameter, or set out of sight */
    return table ? SHOT_SPD_TABLE : SHOT_SPD_NUMBER;
}

static void set_add(ShotSpdSets *v, int axis, int64_t line, int64_t via, ShotSpdKind kind)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].axis == axis && v->v[i].line == line) return;
    ShotSpdSet s = {0};
    s.axis = axis;
    s.line = line;
    s.via = via;
    s.kind = kind;
    VEC_PUSH(v, s);
}

bool shot_props_speed_sets(const char *stem, ShotSpdSets *out)
{
    shot_props_sets_free(out);
    const RrShotSrc *src = stem ? routine_run_shot_src(stem) : NULL;
    if (!src) return false;
    size_t it = 0;
    const char *fname;
    SmapVal v;
    while (smap_next(&src->funcs, &it, &fname, &v)) {
        const CFunc *f = v.p;
        for (size_t l = 0; f && l < f->lines.n; l++) {
            const CLine *ln = &f->lines.v[l];
            for (const char *q = strstr(ln->text, "ew->spd"); q; q = strstr(q + 1, "ew->spd")) {
                if (q > ln->text && ident_char(q[-1])) continue;
                const char *r = q + 7;
                int axis = -1; /* -1: the whole vector */
                if (!strncmp(r, ".x", 2) && !ident_char(r[2])) axis = 0, r += 2;
                else if (!strncmp(r, ".y", 2) && !ident_char(r[2])) axis = 1, r += 2;
                else if (ident_char(*r) || *r == '.') continue; /* spd.z, or another field */
                const char *op = r;
                while (*op == ' ' || *op == '\t') op++;
                bool compound = strchr("+-*/", *op) && op[0] && op[1] == '=';
                char *rhs = compound ? NULL : assign_rhs(r);
                if (!compound && !rhs) continue;
                int64_t via = 0;
                ShotSpdKind k = compound ? SHOT_SPD_COMPUTED : rhs_kind(src, f, rhs, &via);
                free(rhs);
                for (int a = 0; a < 2; a++)
                    if (axis < 0 || axis == a) set_add(out, a, ln->line, via, k);
            }
        }
    }
    return true;
}

/* ---- the literals of the file as written ---- */

/* One plain assignment "ew->spd.<axis> = ..." of a function, at byte offsets of the file's text. */
typedef struct {
    int axis;
    int64_t line, ordinal;
    char *func;
    size_t rhs_start, rhs_end; /* the right side, trimmed; rhs_end 0: no ';' on the line */
    /* a plain literal: */
    bool literal, has_sign, dots, is_int;
    size_t sign_at;            /* the '-', or where one goes (the start of DOT_X or of the number) */
    size_t num_start, num_end; /* the number */
    double value;              /* with its sign */
} RawAssign;
typedef VEC(RawAssign) RawAssigns;

static void raw_free(RawAssigns *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].func);
    VEC_FREE(v);
}

/* A number literal at p (decimal with an optional point, exponent and f suffix, or a hex integer): its end, or NULL. */
static const char *number_at(const char *p, double *value, bool *is_int)
{
    const char *q = p;
    if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X') && isxdigit((unsigned char)q[2])) {
        q += 2;
        while (isxdigit((unsigned char)*q)) q++;
        while (*q == 'u' || *q == 'U' || *q == 'l' || *q == 'L') q++;
        if (ident_char(*q) || *q == '.') return NULL;
        *value = (double)strtoull(p, NULL, 16);
        *is_int = true;
        return q;
    }
    bool digits = false, point = false, expo = false, suffix = false;
    while (isdigit((unsigned char)*q)) q++, digits = true;
    if (*q == '.') {
        point = true;
        q++;
        while (isdigit((unsigned char)*q)) q++, digits = true;
    }
    if (!digits) return NULL;
    if ((*q == 'e' || *q == 'E') && (isdigit((unsigned char)q[1]) || ((q[1] == '+' || q[1] == '-') && isdigit((unsigned char)q[2])))) {
        expo = true;
        q += 2;
        while (isdigit((unsigned char)*q)) q++;
    }
    if (*q == 'f' || *q == 'F') q++, suffix = true;
    if (ident_char(*q) || *q == '.') return NULL;
    char *num = util_xstrndup(p, (size_t)(q - p));
    *value = strtod(num, NULL);
    free(num);
    *is_int = !point && !expo && !suffix;
    return q;
}

static const char *skip_ws(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    return p;
}

/* Whether text[a, b) is one plain literal for the axis: [-] N, or [-] DOT_X( N ) (DOT_Y for y). */
static bool literal_of(const char *text, size_t a, size_t b, int axis, RawAssign *r)
{
    const char *p = text + a, *end = text + b;
    r->has_sign = *p == '-';
    r->sign_at = a; /* the '-', or where one goes */
    if (r->has_sign) p = skip_ws(p + 1, end);
    r->dots = false;
    if (!strncmp(p, axis ? "DOT_Y" : "DOT_X", 5)) {
        r->dots = true;
        p = skip_ws(p + 5, end);
        if (p >= end || *p != '(') return false;
        p = skip_ws(p + 1, end);
    }
    double v;
    bool is_int;
    const char *q = p < end ? number_at(p, &v, &is_int) : NULL;
    if (!q || q > end) return false;
    r->num_start = (size_t)(p - text);
    r->num_end = (size_t)(q - text);
    q = skip_ws(q, end);
    if (r->dots) {
        if (q >= end || *q != ')') return false;
        q = skip_ws(q + 1, end);
    }
    if (q != end) return false;
    r->is_int = is_int;
    r->value = r->has_sign ? -v : v;
    return true;
}

/* The plain assignments of ew->spd.x and ew->spd.y in text (the file with its comments blanked), per function in the
 * order of the functions; out is cleared first. */
static void raw_assigns(const char *text, RawAssigns *out)
{
    raw_free(out);
    /* the byte offset where each line starts (line 1 at 0) */
    VEC(size_t) starts = {0};
    size_t zero = 0;
    VEC_PUSH(&starts, zero);
    for (size_t i = 0; text[i]; i++)
        if (text[i] == '\n') {
            size_t s = i + 1;
            VEC_PUSH(&starts, s);
        }
    size_t len = strlen(text);
    StrMap funcs = csrc_parse_functions(text);
    size_t it = 0;
    const char *fname;
    SmapVal v;
    while (smap_next(&funcs, &it, &fname, &v)) {
        const CFunc *f = v.p;
        if (!f || !f->lines.n) continue;
        int64_t first = f->lines.v[0].line, last = f->lines.v[f->lines.n - 1].line;
        for (size_t l = 0; l < f->lines.n; l++) {
            if (f->lines.v[l].line < first) first = f->lines.v[l].line;
            if (f->lines.v[l].line > last) last = f->lines.v[l].line;
        }
        int64_t ord[2] = {0, 0};
        for (int64_t line = first; line <= last && line >= 1 && (size_t)line <= starts.n; line++) {
            size_t ls = starts.v[line - 1], le = (size_t)line < starts.n ? starts.v[line] - 1 : len;
            for (size_t i = ls; i + 7 <= le; i++) {
                if (strncmp(text + i, "ew->spd.", 8) || (i > ls && ident_char(text[i - 1]))) continue;
                char c = text[i + 8];
                if ((c != 'x' && c != 'y') || ident_char(text[i + 9])) continue;
                int axis = c == 'y';
                size_t e = i + 9;
                while (e < le && (text[e] == ' ' || text[e] == '\t')) e++;
                if (e >= le || text[e] != '=' || (e + 1 < le && text[e + 1] == '=')) continue;
                RawAssign r = {0};
                r.axis = axis;
                r.line = line;
                r.ordinal = ord[axis]++;
                r.func = util_xstrdup(fname);
                size_t a = e + 1, semi = a;
                while (semi < le && text[semi] != ';') semi++;
                if (semi < le) {
                    while (a < semi && isspace((unsigned char)text[a])) a++;
                    size_t b = semi;
                    while (b > a && isspace((unsigned char)text[b - 1])) b--;
                    r.rhs_start = a;
                    r.rhs_end = b;
                    r.literal = b > a && literal_of(text, a, b, axis, &r);
                }
                VEC_PUSH(out, r);
                i = e;
            }
        }
    }
    csrc_funcs_free(&funcs);
    VEC_FREE(&starts);
}

static char *file_path(const char *root, const char *stem)
{
    char rel[96];
    snprintf(rel, sizeof rel, "src/%s.c", stem);
    return backup_git_path_join(root, rel);
}

bool shot_props_read(const char *root, const char *stem, ShotSpdSets *out, SrcPatchErr *err)
{
    err->type = NULL;
    err->msg = NULL;
    if (!shot_props_speed_sets(stem, out)) {
        char *path = file_path(root, stem);
        src_patch_fail(err, "no shot file %s", path);
        free(path);
        return false;
    }
    char *path = file_path(root, stem);
    char *raw = src_patch_read(path, err);
    free(path);
    if (!raw) return false;
    char *text = csrc_strip_comments(raw);
    RawAssigns ra = {0};
    raw_assigns(text, &ra);
    for (size_t i = 0; i < out->n; i++) {
        ShotSpdSet *s = &out->v[i];
        if (s->kind != SHOT_SPD_NUMBER) continue;
        const RawAssign *hit = NULL;
        size_t n = 0;
        for (size_t k = 0; k < ra.n; k++)
            if (ra.v[k].line == s->line && ra.v[k].axis == s->axis) {
                n++;
                hit = &ra.v[k];
            }
        if (n != 1 || !hit->literal) continue; /* several on one line, or not one literal: read-only */
        s->literal = true;
        s->func = util_xstrdup(hit->func);
        s->ordinal = hit->ordinal;
        s->value = hit->value;
        s->dots = hit->dots;
        s->is_int = hit->is_int;
        s->rhs = util_xstrndup(raw + hit->rhs_start, hit->rhs_end - hit->rhs_start);
    }
    raw_free(&ra);
    free(text);
    free(raw);
    return true;
}

/* ---- writing ---- */

bool shot_props_check_value(const ShotSpdSet *s, double value, SrcPatchErr *err)
{
    err->type = NULL;
    err->msg = NULL;
    double units = s->dots ? value * shot_props_dot_scale(s->axis) : value;
    if (!isfinite(value) || fabs(units) > FLT_MAX) {
        src_patch_fail(err, "ew->spd.%c is a float: %g %s is out of its range", s->axis ? 'y' : 'x', value,
                       s->dots ? "dots" : "game units");
        return false;
    }
    return true;
}

/* The number of digits after the point in the literal text[a, b) (-1: no point) */
static int fraction_digits(const char *t, size_t n)
{
    const char *dot = memchr(t, '.', n);
    if (!dot) return -1;
    int d = 0;
    for (const char *q = dot + 1; q < t + n && isdigit((unsigned char)*q); q++) d++;
    return d;
}

/* The magnitude of value as a literal in the form of old (the old literal's text, its sign left out). */
static char *format_number(const char *old, size_t old_n, bool old_is_int, double value)
{
    double mag = fabs(value);
    char buf[64];
    bool hex = old_n > 2 && old[0] == '0' && (old[1] == 'x' || old[1] == 'X');
    if (old_is_int && mag == floor(mag) && mag < 2147483648.0) {
        if (hex) {
            bool upper = false;
            for (size_t i = 2; i < old_n; i++) upper = upper || (old[i] >= 'A' && old[i] <= 'F');
            snprintf(buf, sizeof buf, upper ? "0x%llX" : "0x%llx", (unsigned long long)mag);
        } else {
            snprintf(buf, sizeof buf, "%lld", (long long)mag);
        }
        return util_xstrdup(buf);
    }
    bool suffix = old_n && (old[old_n - 1] == 'f' || old[old_n - 1] == 'F');
    float want = (float)mag;
    int d = old_is_int ? -1 : fraction_digits(old, old_n);
    buf[0] = 0;
    if (d >= 0 && !memchr(old, 'e', old_n) && !memchr(old, 'E', old_n)) { /* the old literal's count of decimals */
        snprintf(buf, sizeof buf, "%.*f", d, mag);
        if ((float)strtod(buf, NULL) != want) buf[0] = 0;
    }
    if (!buf[0]) { /* the shortest text that gives the same float */
        for (int p = 1; p <= 17; p++) {
            snprintf(buf, sizeof buf, "%.*g", p, mag);
            if ((float)strtod(buf, NULL) == want) break;
        }
        if (!strchr(buf, '.') && !strchr(buf, 'e')) strcat(buf, ".0");
    }
    if (suffix || old_is_int) strcat(buf, old_n && old[old_n - 1] == 'F' ? "F" : "f");
    return util_xstrdup(buf);
}

char *shot_props_format(const ShotSpdSet *s, double value)
{
    const char *rhs = s->rhs ? s->rhs : "0";
    const char *p = rhs;
    while (*p && !isdigit((unsigned char)*p) && *p != '.') p++;
    double v;
    bool is_int;
    const char *q = number_at(p, &v, &is_int);
    size_t n = q ? (size_t)(q - p) : strlen(p);
    if (v == fabs(value) && q) return util_xstrndup(p, n);
    return format_number(p, n, s->is_int, value);
}

bool shot_props_set_speed(const char *root, const char *stem, const char *func, int axis, int64_t ordinal,
                          double old_value, double value, StrList *written, SrcPatchErr *err)
{
    strlist_free(written);
    err->type = NULL;
    err->msg = NULL;
    char *path = file_path(root, stem);
    char *raw = src_patch_read(path, err);
    if (!raw) {
        free(path);
        return false;
    }
    char *text = csrc_strip_comments(raw);
    RawAssigns ra = {0};
    raw_assigns(text, &ra);
    const RawAssign *hit = NULL;
    for (size_t k = 0; k < ra.n && !hit; k++)
        if (ra.v[k].axis == axis && ra.v[k].ordinal == ordinal && !strcmp(ra.v[k].func, func)) hit = &ra.v[k];
    char ax = axis ? 'y' : 'x';
    bool ok = false;
    if (!hit) {
        src_patch_fail(err, "%s: %s has no assignment %lld of ew->spd.%c any more; read the shot again", path, func,
                       (long long)ordinal + 1, ax);
    } else if (!hit->literal) {
        src_patch_fail(err, "%s:%lld: ew->spd.%c is no longer one number there; read the shot again", path,
                       (long long)hit->line, ax);
    } else if (hit->value != old_value) {
        char *now = util_xstrndup(raw + hit->rhs_start, hit->rhs_end - hit->rhs_start);
        src_patch_fail(err, "%s:%lld: ew->spd.%c there is %s, not %g as read; read the shot again", path,
                       (long long)hit->line, ax, now, old_value);
        free(now);
    } else {
        ShotSpdSet s = {0};
        s.axis = axis;
        s.dots = hit->dots;
        s.is_int = hit->is_int;
        s.value = hit->value;
        if (shot_props_check_value(&s, value, err)) {
            SrcPatchEdits edits = {0};
            bool neg = value < 0 || (value == 0 && signbit(value) && hit->has_sign);
            if (hit->has_sign && !neg) src_patch_edit_push(&edits, hit->sign_at, hit->sign_at + 1, "");
            else if (!hit->has_sign && neg) src_patch_edit_push(&edits, hit->sign_at, hit->sign_at, "-");
            const char *num = raw + hit->num_start;
            size_t nn = hit->num_end - hit->num_start;
            char *t;
            if (fabs(hit->value) == fabs(value)) t = util_xstrndup(num, nn);
            else t = format_number(num, nn, hit->is_int, value);
            src_patch_edit_push(&edits, hit->num_start, hit->num_end, t);
            free(t);
            char *new_text = src_patch_apply(raw, &edits);
            src_patch_edits_free(&edits);
            ok = src_patch_write(path, raw, new_text, written, err);
            free(new_text);
        }
    }
    raw_free(&ra);
    free(text);
    free(raw);
    free(path);
    return ok;
}

StrList shot_props_files_for(const char *root, int64_t char_id)
{
    StrList out = {0};
    char *dir = backup_git_path_join(root, "src");
    for (int k = 0; k < 2; k++) {
        char pat[32];
        snprintf(pat, sizeof pat, "%s%02llx_*.c", k ? "pls" : "shl", (long long)char_id);
        StrList names = util_list_dir(dir, pat);
        for (size_t i = 0; i < names.n; i++) {
            char rel[96];
            snprintf(rel, sizeof rel, "src/%s", names.v[i]);
            strlist_push(&out, rel);
        }
        strlist_free(&names);
    }
    free(dir);
    return out;
}
