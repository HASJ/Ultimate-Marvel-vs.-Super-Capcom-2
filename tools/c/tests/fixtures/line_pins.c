/* line_pins: see line_pins.h. */
#include "line_pins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "test.h"
#include "util.h"

static bool lp_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool lp_ident(char c)
{
    return lp_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

/* The token that starts at s[d]: an optional `@` and digits. The end of it, or d when there is no number. */
static size_t lp_token_end(const char *s, size_t len, size_t d)
{
    size_t e = d;
    if (e < len && s[e] == '@') e++;
    if (e >= len || !lp_digit(s[e])) return d;
    while (e < len && lp_digit(s[e])) e++;
    return e;
}

size_t line_pins_numbers(const char *s, size_t len, bool escaped, LinePinsNum *out, size_t cap)
{
    size_t n = 0, i = 0;
    bool prev_ident = false;
    while (i < len) {
        size_t d = 0, e = 0;
        if (escaped && s[i] == '\\' && i + 1 < len) {
            i += 2;
            prev_ident = false;
            continue;
        }
        if (i + 5 < len && !strncmp(s + i, "line=", 5)) {
            e = lp_token_end(s, len, i + 5);
            if (e != i + 5) d = i + 5;
        } else if (s[i] == ':' && prev_ident && i + 1 < len) {
            e = lp_token_end(s, len, i + 1);
            if (e != i + 1) d = i + 1;
        }
        if (d) {
            if (n < cap) {
                out[n].start = d;
                out[n].len = e - d;
            }
            n++;
            i = e;
            prev_ident = true; /* the last character was a digit */
            continue;
        }
        prev_ident = lp_ident(s[i]);
        i++;
    }
    return n;
}

bool line_pins_same_but_lines(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    size_t na = line_pins_numbers(a, la, false, NULL, 0), nb = line_pins_numbers(b, lb, false, NULL, 0);
    LinePinsNum *xa, *xb;
    size_t pa = 0, pb = 0;
    bool ok = true;
    if (na != nb) return false;
    if (!na) return la == lb && !memcmp(a, b, la);
    xa = util_xmalloc(na * sizeof *xa);
    xb = util_xmalloc(nb * sizeof *xb);
    line_pins_numbers(a, la, false, xa, na);
    line_pins_numbers(b, lb, false, xb, nb);
    for (size_t k = 0; ok && k <= na; k++) {
        size_t ea = k < na ? xa[k].start : la, eb = k < nb ? xb[k].start : lb;
        if (ea - pa != eb - pb || memcmp(a + pa, b + pb, ea - pa)) {
            ok = false;
        } else if (k < na) {
            pa = xa[k].start + xa[k].len;
            pb = xb[k].start + xb[k].len;
        }
    }
    free(xa);
    free(xb);
    return ok;
}

bool line_pins_has_relative(const char *s)
{
    size_t len = strlen(s), n = line_pins_numbers(s, len, false, NULL, 0);
    LinePinsNum *x = n ? util_xmalloc(n * sizeof *x) : NULL;
    bool found = false;
    if (n) line_pins_numbers(s, len, false, x, n);
    for (size_t k = 0; k < n && !found; k++) found = s[x[k].start] == '@';
    free(x);
    return found;
}

char *line_pins_repin_row(const char *row, const char *old_ans, const char *new_ans)
{
    static const char MARK[] = "(const char *const[]){\"", END[] = "\", NULL}}";
    const char *reg, *end, *p;
    LinePinsNum *xo, *xn, *xr;
    size_t n, rlen, pos = 0;
    StrBuf sb;
    bool ok = true;
    if (!line_pins_same_but_lines(old_ans, new_ans)) return NULL;
    reg = strstr(row, MARK);
    if (!reg) return NULL;
    reg += sizeof MARK - 1;
    end = NULL;
    for (p = strstr(reg, END); p; p = strstr(p + 1, END)) end = p;
    if (!end) return NULL;
    rlen = (size_t)(end - reg);
    n = line_pins_numbers(old_ans, strlen(old_ans), false, NULL, 0);
    if (line_pins_numbers(reg, rlen, true, NULL, 0) != n) return NULL;
    if (!n) return util_xstrdup(row);
    xo = util_xmalloc(n * sizeof *xo);
    xn = util_xmalloc(n * sizeof *xn);
    xr = util_xmalloc(n * sizeof *xr);
    line_pins_numbers(old_ans, strlen(old_ans), false, xo, n);
    line_pins_numbers(new_ans, strlen(new_ans), false, xn, n);
    line_pins_numbers(reg, rlen, true, xr, n);
    sb_init(&sb);
    sb_putn(&sb, row, (size_t)(reg - row));
    for (size_t k = 0; k < n; k++) {
        if (xr[k].len != xo[k].len || memcmp(reg + xr[k].start, old_ans + xo[k].start, xo[k].len)) ok = false;
        sb_putn(&sb, reg + pos, xr[k].start - pos);
        sb_putn(&sb, new_ans + xn[k].start, xn[k].len);
        pos = xr[k].start + xr[k].len;
    }
    sb_puts(&sb, reg + pos);
    free(xo);
    free(xn);
    free(xr);
    if (!ok) {
        sb_free(&sb);
        return NULL;
    }
    return sb_take(&sb);
}

/* ---- the relative form ---- */

/* The function the number at token t belongs to: the name in `func="X"` right after a `line=N`, or that or `fn="X"` right before it, or
 * the identifier before the colon of `X:N` (not a file name: no `.` before it). Copied into name; false when there is
 * none. */
static bool lp_owner(const char *s, size_t len, const LinePinsNum *t, char *name, size_t cap)
{
    size_t a, b;
    if (t->start >= 5 && !strncmp(s + t->start - 5, "line=", 5)) {
        size_t p = t->start - 5;
        static const char AFTER[] = " func=\"";
        size_t e = t->start + t->len;
        if (e + sizeof AFTER - 1 < len && !strncmp(s + e, AFTER, sizeof AFTER - 1)) {
            a = e + sizeof AFTER - 1;
            b = a;
            while (b < len && s[b] != '"') b++;
            if (b >= len) return false;
        } else if (p >= 8 && s[p - 1] == ' ' && s[p - 2] == '"') {
            b = p - 2;
            a = b;
            while (a > 0 && s[a - 1] != '"') a--;
            /* `func="X"`, or `fn="X"` as the move catalog's dump writes it */
            if (!(a >= 6 && !strncmp(s + a - 6, "func=\"", 6)) && !(a >= 4 && !strncmp(s + a - 4, "fn=\"", 4))) return false;
        } else {
            return false;
        }
    } else {
        b = t->start - 1; /* the colon */
        a = b;
        while (a > 0 && lp_ident(s[a - 1])) a--;
        if (a == b || (a > 0 && s[a - 1] == '.')) return false;
    }
    if (b - a == 0 || b - a >= cap) return false;
    memcpy(name, s + a, b - a);
    name[b - a] = 0;
    return true;
}

char *line_pins_relativize(const char *answer, const StrMap *funcs, LinePinsStats *stats)
{
    size_t len = strlen(answer), n = line_pins_numbers(answer, len, false, NULL, 0), pos = 0;
    LinePinsNum *x = n ? util_xmalloc(n * sizeof *x) : NULL;
    LinePinsStats none = {0};
    StrBuf sb;
    if (!stats) stats = &none;
    if (n) line_pins_numbers(answer, len, false, x, n);
    sb_init(&sb);
    for (size_t k = 0; k < n; k++) {
        char name[160], num[40];
        const CFunc *fn = NULL;
        long long v;
        if (answer[x[k].start] == '@') continue; /* already relative */
        if (x[k].len >= sizeof num) continue;
        memcpy(num, answer + x[k].start, x[k].len);
        num[x[k].len] = 0;
        v = atoll(num);
        if (lp_owner(answer, len, &x[k], name, sizeof name)) fn = csrc_func_get(funcs, name);
        if (!fn || !fn->lines.n) {
            stats->other++;
            continue;
        }
        if (v < fn->line_start || v > fn->lines.v[fn->lines.n - 1].line) {
            stats->outside++;
            continue;
        }
        sb_putn(&sb, answer + pos, x[k].start - pos);
        sb_printf(&sb, "@%lld", v - (long long)fn->line_start);
        pos = x[k].start + x[k].len;
        stats->made++;
    }
    sb_puts(&sb, answer + pos);
    free(x);
    return sb_take(&sb);
}

/* ---- the rewrite of a case file ---- */

bool line_pins_env(const char *name)
{
    const char *v = getenv(name);
    return v && *v && strcmp(v, "0");
}

bool line_pins_repin_open(LinePinsRepin *rp, const char *tag, const char *root, const char *rel_path, const char *head,
                          size_t want_rows)
{
    const char *text, *p;
    size_t pos, cap = 0;
    memset(rp, 0, sizeof *rp);
    rp->tag = util_xstrdup(tag);
    rp->path = util_path_join(root, rel_path);
    rp->data = util_read_bytes(rp->path, &rp->len);
    if (!rp->data) {
        fprintf(stderr, "%s: CT_REPIN: cannot read %s; nothing is re-pinned\n", tag, rp->path);
        return false;
    }
    text = (const char *)rp->data;
    p = strstr(text, head);
    if (p) p = memchr(p, '\n', rp->len - (size_t)(p - text));
    if (!p) {
        fprintf(stderr, "%s: CT_REPIN: no `%s` line in %s; nothing is re-pinned\n", tag, head, rp->path);
        return false;
    }
    pos = (size_t)(p - text) + 1;
    while (pos < rp->len && strncmp(text + pos, "};", 2)) {
        const char *nl = memchr(text + pos, '\n', rp->len - pos);
        if (rp->n == cap) {
            cap = cap ? cap * 2 : 1024;
            rp->off = realloc(rp->off, cap * sizeof *rp->off);
            if (!rp->off) util_die("out of memory");
        }
        rp->off[rp->n++] = pos;
        pos = nl ? (size_t)(nl - text) + 1 : rp->len;
    }
    if (pos >= rp->len || rp->n != want_rows) {
        fprintf(stderr,
                "%s: CT_REPIN: %s has %zu rows after `%s` but the compiled array has %zu; nothing is re-pinned\n", tag,
                rp->path, rp->n, head, want_rows);
        return false;
    }
    rp->fresh = calloc(rp->n, sizeof *rp->fresh);
    if (!rp->fresh) util_die("out of memory");
    return true;
}

void line_pins_repin_note(LinePinsRepin *rp, size_t i, const char *got, const char *want)
{
    const char *text = (const char *)rp->data, *nl;
    size_t len;
    char *row, *fresh;
    if (!strcmp(got, want) || !line_pins_same_but_lines(got, want)) return;
    nl = memchr(text + rp->off[i], '\n', rp->len - rp->off[i]);
    len = nl ? (size_t)(nl - text) - rp->off[i] : rp->len - rp->off[i];
    row = util_xmalloc(len + 1);
    memcpy(row, text + rp->off[i], len);
    row[len] = 0;
    fresh = line_pins_repin_row(row, want, got);
    free(row);
    if (!fresh) {
        fprintf(stderr, "%s: CT_REPIN: case %zu cannot be re-pinned: its numbers are not in the row\n", rp->tag, i);
        return;
    }
    rp->fresh[i] = fresh;
    rp->changed++;
}

void line_pins_repin_finish(LinePinsRepin *rp)
{
    if (rp->fresh && rp->changed) {
        StrBuf sb;
        size_t pos = 0;
        const char *text = (const char *)rp->data;
        sb_init(&sb);
        for (size_t i = 0; i < rp->n; i++) {
            const char *nl = memchr(text + rp->off[i], '\n', rp->len - rp->off[i]);
            size_t end = nl ? (size_t)(nl - text) : rp->len;
            sb_putn(&sb, text + pos, rp->off[i] - pos);
            if (rp->fresh[i]) sb_puts(&sb, rp->fresh[i]);
            else sb_putn(&sb, text + rp->off[i], end - rp->off[i]);
            pos = end;
        }
        sb_putn(&sb, text + pos, rp->len - pos);
        if (util_write_bytes(rp->path, sb.s, sb.len)) {
            fprintf(stderr,
                    "%s: CT_REPIN: re-pinned %zu case(s) in %s. The compiled array still has the old numbers, so "
                    "this run may report those cases as failures: build the tests and run them again.\n",
                    rp->tag, rp->changed, rp->path);
        } else {
            fprintf(stderr, "%s: CT_REPIN: cannot write %s\n", rp->tag, rp->path);
            CHECK(0 && "CT_REPIN wrote its case file");
        }
        sb_free(&sb);
    }
    if (rp->fresh)
        for (size_t i = 0; i < rp->n; i++) free(rp->fresh[i]);
    free(rp->fresh);
    free(rp->off);
    free(rp->data);
    free(rp->path);
    free(rp->tag);
}
