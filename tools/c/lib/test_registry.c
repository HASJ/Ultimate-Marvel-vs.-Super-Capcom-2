/* test_registry: see test_registry.h. */
#include "test_registry.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "proc.h"
#include "test_files.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define CHECK_TABLE "ports/port/sdl/check_flags.h"
#define TOOLS "tools/c/build"

typedef struct {
    const char *root;
    const char *file; /* for messages */
    size_t line;
    char *err;
} Reader;

static bool fail(Reader *r, const char *fmt, ...) UTIL_PRINTF(2, 3);
static bool fail(Reader *r, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    if (r->err) return false;
    sb_init(&sb);
    sb_printf(&sb, "%s/%s", TEST_REGISTRY_FOLDER, r->file);
    if (r->line) sb_printf(&sb, ", line %zu", r->line);
    sb_puts(&sb, ": ");
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    r->err = sb_take(&sb);
    return false;
}

static bool is_name(const char *s)
{
    size_t n = strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-");
    return n && n <= 60 && !s[n] && s[0] != '.' && s[n - 1] != '.';
}

static bool same_name(const char *a, const char *b) /* as the folders of the store tell them apart */
{
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

static int char_id(const char *s, size_t n)
{
    static const char HEX[] = "0123456789abcdef";
    const char *a, *b;
    int id;
    if (n != 2 || !s[0] || !s[1] || !(a = strchr(HEX, s[0])) || !(b = strchr(HEX, s[1]))) return -1;
    id = (int)(a - HEX) * 16 + (int)(b - HEX);
    return id < CHAR_REACH_CHARS ? id : -1;
}

int test_registry_char(const char *part)
{
    return char_id(part, strlen(part));
}

char *test_registry_fill(const char *text, const char *name, const char *value)
{
    char *mark = test_files_format("{%s}", name), *out = util_replace(text, mark, value);
    free(mark);
    return out;
}

StrList test_registry_words(const char *run)
{
    StrList l = {0};
    StrBuf sb;
    bool quoted = false, any = false;
    sb_init(&sb);
    for (const char *p = run;; p++) {
        if (!*p || (!quoted && (*p == ' ' || *p == '\t'))) {
            if (any) strlist_push(&l, sb.s);
            sb_clear(&sb);
            any = false;
            if (!*p) break;
        } else if (*p == '"') {
            quoted = !quoted;
            any = true;
        } else {
            sb_putc(&sb, *p);
            any = true;
        }
    }
    sb_free(&sb);
    return l;
}

/* ---- the team ---- */

/* "A,B" into members: at least min and at most max ids. The end of them, or NULL. */
static const char *read_ids(const char *p, int min, int max, bool members[CHAR_REACH_CHARS])
{
    int n = 0;
    for (;;) {
        int id = char_id(p, strlen(p) < 2 ? 0 : 2);
        if (id < 0) return NULL;
        members[id] = true;
        n++;
        p += 2;
        if (*p != ',') break;
        p++;
    }
    return n >= min && n <= max && (!*p || *p == ' ') ? p : NULL;
}

static bool read_team(const char *text, bool members[CHAR_REACH_CHARS])
{
    const char *p = read_ids(text, 1, 1, members);
    if (!p || strncmp(p, " with ", 6) != 0) return false;
    p = read_ids(p + 6, 1, 2, members);
    if (!p || strncmp(p, " against ", 9) != 0) return false;
    p = read_ids(p + 9, 1, 3, members);
    return p && !*p;
}

bool test_registry_team(const TestDef *t, const char *part, bool members[CHAR_REACH_CHARS], char **text)
{
    const char *line = NULL;
    char *full;
    bool ok;
    if (text) *text = NULL;
    memset(members, 0, CHAR_REACH_CHARS * sizeof *members);
    for (size_t i = 0; i < t->teams.n; i++) {
        const char *s = t->teams.v[i];
        if (s[0] == ' ') {
            if (!line) line = s + 1;
        } else if (strncmp(s, part, 2) == 0 && !part[2]) {
            line = s + 4;
            break;
        }
    }
    if (!line) return false;
    full = test_registry_fill(line, "part", part);
    ok = read_team(full, members);
    if (text) *text = full;
    else free(full);
    return ok;
}

/* ---- the lines ---- */

/* "team {part} with ..." or "team XX: ...", with single blanks */
static bool add_team(Reader *r, TestDef *t, const char *value)
{
    StrList words = util_py_split_ws(value);
    char *text = strlist_join(&words, " "), *entry;
    bool own = strlen(text) > 4 && text[2] == ':' && text[3] == ' ';
    strlist_free(&words);
    if (own && char_id(text, 2) < 0) {
        free(text);
        return fail(r, "team %s: no such character", value);
    }
    for (size_t i = 0; i < t->teams.n; i++)
        if (own ? strncmp(t->teams.v[i], text, 3) == 0 : t->teams.v[i][0] == ' ') {
            free(text);
            return fail(r, "a second team line for the same part");
        }
    entry = own ? util_xstrdup(text) : test_files_format(" %s", text);
    VEC_PUSH(&t->teams, entry);
    free(text);
    return true;
}

static bool add_read(Reader *r, TestDef *t, const char *word)
{
    const char *what = strchr(word, ':');
    char *read;
    bool ok = true;
    if (!what || !what[1]) return fail(r, "reads \"%s\": not one of game: tool: dist: file: beside:", word);
    what++;
    read = util_xstrdup(word);
    if (util_startswith(word, "game:")) {
        ok = strcmp(what, "shared") == 0 || strcmp(what, "team") == 0 || strcmp(what, "all") == 0 ||
             strcmp(what, "char/{part}") == 0 ||
             (util_startswith(what, "char/") && char_id(what + 5, strlen(what + 5)) >= 0);
    } else if (util_startswith(word, "tool:")) {
        ok = is_name(what);
    } else if (util_startswith(word, "file:") || util_startswith(word, "dist:") || util_startswith(word, "beside:")) {
        for (char *p = read; *p; p++)
            if (*p == '\\') *p = '/';
        what = strchr(read, ':') + 1;
        ok = what[0] != '/' && !strchr(what, ':') && !strstr(what, "//") && strncmp(what, "../", 3) != 0 &&
             !strstr(what, "/../") && strncmp(what, "./", 2) != 0;
        if (util_startswith(what, "ports/build-dist/") || strcmp(what, "ports/build-dist") == 0) ok = false; /* dist: */
    } else {
        ok = false;
    }
    if (!ok) {
        free(read);
        return fail(r, "reads \"%s\": there is no such input", word);
    }
    VEC_PUSH(&t->reads, read);
    return true;
}

static bool add_parts(Reader *r, TestDef *t, const char *value)
{
    StrList words = util_py_split_ws(value);
    bool ok = words.n > 0 || fail(r, "parts: which?");
    if (t->parts.n || t->from.n) ok = fail(r, "a second parts line");
    if (ok && (strcmp(words.v[0], "suites") == 0 || (words.n == 1 && strcmp(words.v[0], "checks") == 0))) {
        for (size_t i = 0; ok && i < words.n; i++) {
            strlist_push(&t->from, words.v[i]);
            if (!is_name(words.v[i])) ok = fail(r, "parts suites: \"%s\" is no program of tools/c", words.v[i]);
        }
        if (ok && words.n == 1 && words.v[0][0] == 's') ok = fail(r, "parts suites: of which test runners?");
    } else if (ok && words.n == 1 && strcmp(words.v[0], "char") == 0) {
        for (int c = 0; c < CHAR_REACH_CHARS; c++) {
            char id[16];
            snprintf(id, sizeof id, "%02x", (unsigned)c);
            if (c < 0x18 || c > 0x1a) strlist_push(&t->parts, id); /* Abyss is no part of any test */
        }
    } else {
        for (size_t i = 0; ok && i < words.n; i++) {
            if (!is_name(words.v[i])) ok = fail(r, "\"%s\" is no name for a part", words.v[i]);
            for (size_t k = 0; ok && k < t->parts.n; k++)
                if (same_name(t->parts.v[k], words.v[i])) ok = fail(r, "the part %s twice", words.v[i]);
            if (ok) strlist_push(&t->parts, words.v[i]);
        }
    }
    strlist_free(&words);
    return ok;
}

static bool set_text(Reader *r, char **field, const char *word, const char *value)
{
    if (*field) return fail(r, "a second %s line", word);
    if (!*value) return fail(r, "%s: nothing after it", word);
    *field = util_xstrdup(value);
    return true;
}

static bool set_choice(Reader *r, int *field, const char *word, const char *value, const char *const *names, size_t n)
{
    if (*field >= 0) return fail(r, "a second %s line", word);
    for (size_t i = 0; i < n; i++)
        if (strcmp(value, names[i]) == 0) *field = (int)i;
    return *field >= 0 || fail(r, "%s \"%s\": there is no such %s", word, value, word);
}

/* A whole number from 1 to 99999 and the blanks after it; the rest of the text, or NULL. */
static const char *read_number(const char *s, long *out)
{
    size_t n = strspn(s, "0123456789");
    if (!n || n > 5) return NULL;
    *out = strtol(s, NULL, 10);
    return *out > 0 ? s + n + strspn(s + n, " \t") : NULL;
}

static bool set_limit(Reader *r, TestDef *t, const char *value)
{
    long n = 0;
    const char *unit = read_number(value, &n);
    size_t len = unit ? strcspn(unit, " \t") : 0;
    if (t->limit_s) return fail(r, "a second limit line");
    if (len == 3 && strncmp(unit, "min", 3) == 0) n *= 60;
    else if (len != 1 || *unit != 's') return fail(r, "limit \"%s\": a number and s or min", value);
    unit += len + strspn(unit + len, " \t");
    if (*unit && strcmp(unit, "for all parts") != 0) return fail(r, "limit \"%s\": what is \"%s\"?", value, unit);
    t->limit_s = n;
    return true;
}

static bool set_pc(Reader *r, TestDef *t, const char *value)
{
    StrList l = util_py_split(value, ",");
    bool ok = true;
    if (t->jobs || t->alone) ok = fail(r, "a second pc line");
    for (size_t i = 0; ok && i < l.n; i++) {
        char *s = util_py_strip(l.v[i]);
        long n = 0;
        const char *rest = read_number(s, &n);
        if (strcmp(s, "alone") == 0) t->alone = true;
        else if (rest && strcmp(rest, "at once") == 0 && n <= 64) t->jobs = (int)n;
        else ok = fail(r, "pc \"%s\": \"N at once\" or \"alone\"", value);
        free(s);
    }
    strlist_free(&l);
    return ok;
}

/* "FLAG: text" */
static bool add_named(Reader *r, StrList *l, const char *word, const char *value)
{
    const char *colon = strstr(value, ": ");
    size_t n = colon ? (size_t)(colon - value) : 0;
    if (!n || memchr(value, ' ', n) || !colon[2]) return fail(r, "%s \"%s\": the flag, \": \" and what it says", word, value);
    for (size_t i = 0; i < l->n; i++)
        if (strncmp(l->v[i], value, n + 1) == 0) return fail(r, "a second %s line for %.*s", word, (int)n, value);
    strlist_push(l, value);
    return true;
}

static const char *named(const StrList *l, const char *name)
{
    size_t n = strlen(name);
    for (size_t i = 0; i < l->n; i++)
        if (strncmp(l->v[i], name, n) == 0 && l->v[i][n] == ':') return l->v[i] + n + 2;
    return NULL;
}

const char *test_registry_passes(const TestDef *t, const char *part)
{
    return named(&t->passes, part);
}

const char *test_registry_runner(const TestDef *t, const char *part)
{
    for (size_t i = 0; i < t->runners.n && i < t->parts.n; i++)
        if (strcmp(t->parts.v[i], part) == 0) return t->runners.v[i];
    return "";
}

/* Is part the suite of that name, or a part of it? */
static bool of_suite(const char *part, const char *suite)
{
    size_t n = strlen(suite);
    return strncmp(part, suite, n) == 0 && (!part[n] || part[n] == '#');
}

bool test_registry_traced(const TestDef *t, const char *part)
{
    if (!t->lists || t->unknown) return false;
    for (size_t i = 0; i < t->declared.n; i++)
        if (of_suite(part, t->declared.v[i])) return false;
    return true;
}

bool test_registry_loud(const TestDef *t, const char *part)
{
    for (size_t i = 0; i < t->loud.n; i++)
        if (strcmp(t->loud.v[i], part) == 0) return true;
    return t->needs != NULL;
}

static bool read_line(Reader *r, TestDef *t, const char *word, const char *value)
{
    static const char *const KINDS[] = {"check", "measurement"}, *const WHENS[] = {"change", "merge", "release", "asked"};
    if (strcmp(word, "name") == 0) return set_text(r, &t->name, word, value);
    if (strcmp(word, "asks") == 0) return set_text(r, &t->asks, word, value);
    if (strcmp(word, "run") == 0) return set_text(r, &t->run, word, value);
    if (strcmp(word, "accepted") == 0) return set_text(r, &t->accepted, word, value);
    if (strcmp(word, "kind") == 0) return set_choice(r, &t->kind, word, value, KINDS, N(KINDS));
    if (strcmp(word, "when") == 0) return set_choice(r, &t->when, word, value, WHENS, N(WHENS));
    if (strcmp(word, "limit") == 0) return set_limit(r, t, value);
    if (strcmp(word, "pc") == 0) return set_pc(r, t, value);
    if (strcmp(word, "team") == 0) return add_team(r, t, value);
    if (strcmp(word, "parts") == 0) return add_parts(r, t, value);
    if (strcmp(word, "without") == 0) return add_named(r, &t->without, word, value);
    if (strcmp(word, "passes") == 0) return add_named(r, &t->passes, word, value);
    if (strcmp(word, "declared") == 0) {
        StrList words = util_py_split_ws(value);
        bool ok = words.n > 0 || fail(r, "declared: which suites?");
        for (size_t i = 0; ok && i < words.n; i++) {
            for (size_t k = 0; ok && k < t->declared.n; k++)
                if (strcmp(t->declared.v[k], words.v[i]) == 0) ok = fail(r, "the suite %s is declared twice", words.v[i]);
            if (ok) strlist_push(&t->declared, words.v[i]);
        }
        strlist_free(&words);
        return ok;
    }
    if (strcmp(word, "needs") == 0) {
        if (strncmp(value, "sound: ", 7) != 0) return fail(r, "needs \"%s\": \"sound: \" and the reason", value);
        return set_text(r, &t->needs, word, value);
    }
    if (strcmp(word, "reads") == 0) {
        StrList words = util_py_split_ws(value);
        bool ok = words.n > 0 || fail(r, "reads: nothing after it");
        for (size_t i = 0; ok && i < words.n; i++) ok = add_read(r, t, words.v[i]);
        strlist_free(&words);
        return ok;
    }
    return fail(r, "unknown word \"%s\"", word);
}

/* ---- parts that are listed elsewhere ---- */

/* The arguments of one X(...) of a macro table, from the text after its '('. The text after its ')', or NULL. */
static const char *table_row(const char *p, StrList *args)
{
    StrBuf sb;
    int depth = 0;
    sb_init(&sb);
    for (; *p; p++) {
        if (*p == '"') { /* a string, with its marks */
            do {
                sb_putc(&sb, *p);
                if (*p == '\\' && p[1]) sb_putc(&sb, *++p);
                p++;
            } while (*p && *p != '"');
            if (!*p) break;
        }
        if (depth == 0 && (*p == ',' || *p == ')')) {
            char *s = util_py_strip(sb.s);
            strlist_push(args, s);
            free(s);
            sb_clear(&sb);
            if (*p == ')') {
                sb_free(&sb);
                return p + 1;
            }
            continue;
        }
        if (*p == '(') depth++;
        if (*p == ')') depth--;
        if (*p != '\\' && *p != '\n') sb_putc(&sb, *p);
    }
    sb_free(&sb);
    return NULL;
}

/* parts checks: every row of the game's table of flags that has a function. A check that the file neither leaves out nor
 * says how to judge is an error, so that a new one cannot be forgotten. */
static bool list_checks(Reader *r, TestDef *t)
{
    char *path = test_files_join(r->root, CHECK_TABLE), *text = test_files_read_text(path);
    const char *p = text ? strstr(text, "#define CHECK_ROWS(X)") : NULL, *end, *last = p;
    StrList known = {0};
    bool ok = true;
    if (p) p = strchr(p, '\n');
    while (last && (last = strchr(last, '\n')) != NULL && last[-1] == '\\') last++; /* the end of the macro */
    while (ok && p && *(p += strspn(p, " \\\n")) == 'X' && p[1] == '(') { /* id, kind, name, args, test_run, keeps_sound, var, run, what */
        StrList a = {0};
        char *flag;
        end = table_row(p + 2, &a);
        if (!end || a.n != 9 || strlen(a.v[2]) < 3 || a.v[2][0] != '"') {
            ok = fail(r, "parts checks: a row of %s cannot be read", CHECK_TABLE);
        } else if (strcmp(a.v[7], "0") != 0) {
            flag = util_xstrndup(a.v[2] + 1, strlen(a.v[2]) - 2);
            strlist_push(&known, flag);
            if (!is_name(flag)) {
                ok = fail(r, "parts checks: \"%s\" is no name for a part", flag);
            } else if (named(&t->without, flag)) {
                if (named(&t->passes, flag)) ok = fail(r, "%s has a without line and a passes line", flag);
            } else if (!named(&t->passes, flag)) {
                ok = fail(r, "%s has the check --%s: say how it passes (passes %s: TEXT OF ITS LOG LINE) or why it is no part "
                             "(without %s: WHY)", CHECK_TABLE, flag, flag, flag);
            } else {
                strlist_push(&t->parts, flag);
                if (strcmp(a.v[5], "0") != 0) strlist_push(&t->loud, flag);
            }
            free(flag);
        }
        strlist_free(&a);
        p = end;
    }
    if (ok && (!t->parts.n || !p || !last || p < last)) ok = fail(r, "parts checks: %s cannot be read whole, or has no check", CHECK_TABLE);
    for (size_t l = 0; ok && l < 2; l++) {
        const StrList *lines = l ? &t->passes : &t->without;
        for (size_t i = 0; ok && i < lines->n; i++) {
            size_t n = strcspn(lines->v[i], ":"), k = 0;
            while (k < known.n && (strlen(known.v[k]) != n || strncmp(known.v[k], lines->v[i], n) != 0)) k++;
            if (k == known.n) ok = fail(r, "%s %.*s: %s has no such check", l ? "passes" : "without", (int)n, lines->v[i], CHECK_TABLE);
        }
    }
    strlist_free(&known);
    free(text);
    free(path);
    return ok;
}

/* parts suites: what each runner's --list calls slow; a suite split in parts gives one part for each. A runner that is
 * not built, or is too old to know --list, leaves t->unknown. */
static bool list_suites(Reader *r, TestDef *t)
{
    bool ok = true;
    for (size_t i = 1; ok && !t->unknown && i < t->from.n; i++) {
        const char *runner = t->from.v[i];
        char *name = test_files_format(TOOLS "/%s.exe", runner), *path = test_files_join(r->root, name);
        const char *argv[] = {path, "--list"};
        ProcOptions opt = {.timeout_ms = 60000, .kill_tree_on_close = true};
        ProcResult res = {0};
        StrList lines = {0};
        size_t n = 0;
        bool ran = test_files_state(path) == TEST_FILES_FILE && proc_run(argv, 2, &opt, &res, NULL, NULL);
        if (ran && res.code == 0) lines = util_py_splitlines(res.out, false);
        for (size_t k = 0; ok && k < lines.n; k++) {
            StrList f = util_py_split(lines.v[k], "\t");
            int64_t parts = 0;
            if (f.n != 3 || !is_name(f.v[0]) || !util_py_int(f.v[1], 10, &parts) || parts < 1 || parts > 99 ||
                (strcmp(f.v[2], "fast") != 0 && strcmp(f.v[2], "slow") != 0)) {
                ok = fail(r, "%s --list says \"%s\", which is no suite", runner, lines.v[k]);
            } else if (f.v[2][0] == 's') {
                for (int64_t q = 1; ok && q <= parts; q++) {
                    char *part = parts == 1 ? util_xstrdup(f.v[0]) : test_files_format("%s#%d", f.v[0], (int)q);
                    for (size_t m = 0; ok && m < t->parts.n; m++)
                        if (same_name(t->parts.v[m], part)) ok = fail(r, "two runners have a suite %s", part);
                    strlist_push(&t->parts, part);
                    strlist_push(&t->runners, runner);
                    free(part);
                }
            }
            n++;
            strlist_free(&f);
        }
        if (ok && !n) t->unknown = test_files_format("%s cannot say which suites it has: build first", runner);
        strlist_free(&lines);
        if (ran) proc_result_free(&res);
        free(path);
        free(name);
    }
    if (ok && t->unknown) {
        strlist_free(&t->parts);
        strlist_free(&t->runners);
        strlist_push(&t->parts, TEST_ONE_PART);
        strlist_push(&t->runners, t->from.v[1]);
    }
    return ok && (t->parts.n || fail(r, "parts suites: there is no slow suite"));
}

/* ---- the whole file ---- */

bool test_registry_uses_game(const TestDef *t)
{
    for (size_t i = 0; i < t->reads.n; i++)
        if (util_startswith(t->reads.v[i], "game:")) return true;
    return false;
}

/* Every {word} of a text is one of names. */
static bool check_marks(Reader *r, const char *word, const char *text, const char *const *names, size_t n)
{
    for (const char *p = text; p && (p = strchr(p, '{')); p++) {
        const char *end = strchr(p, '}');
        bool known = false;
        for (size_t i = 0; end && i < n; i++)
            known |= strlen(names[i]) == (size_t)(end - p) - 1 && strncmp(p + 1, names[i], strlen(names[i])) == 0;
        if (!known) return fail(r, "%s: \"%s\" is not replaced by anything", word, p);
    }
    return true;
}

static bool check_def(Reader *r, TestDef *t)
{
    static const char *const RUN_MARKS[] = {"part", "out", "root", "dist", "runner", "parts", "declared"};
    char *stem = util_xstrndup(r->file, strlen(r->file) - 4);
    bool named = t->name && strcmp(t->name, stem) == 0 && is_name(t->name), game = test_registry_uses_game(t), dist;
    StrList words;
    free(stem);
    r->line = 0;
    if (!t->name) return fail(r, "no name line");
    if (!named) return fail(r, "the name \"%s\" is not the file's, or has other signs than letters, digits, '.', '_', '-'", t->name);
    if (!t->asks) return fail(r, "no asks line: which question does it answer?");
    if (!t->run) return fail(r, "no run line");
    if (t->kind < 0) return fail(r, "no kind line");
    if (t->when < 0) return fail(r, "no when line");
    if ((t->kind == TEST_KIND_MEASUREMENT) != (t->accepted != NULL))
        return fail(r, "accepted goes with kind measurement, and only with it");
    if (util_count(t->run, "\"") % 2) return fail(r, "run: a \" without its pair");
    t->together = strstr(t->run, "{parts}") != NULL;
    named = t->from.n && t->from.v[0][0] == 's'; /* parts suites */
    if ((t->together || strstr(t->run, "{runner}")) != named) return fail(r, "{runner} and {parts} go with parts suites, and only with it");
    if (named && (!t->together || util_startswith(t->run, "{runner} ") == false || strstr(t->run, "{part}") || strstr(t->run, "{dist}")))
        return fail(r, "parts suites wants a run line \"{runner} ... {parts}\", without {part} and {dist}");
    t->lists = strstr(t->run, "{declared}") != NULL;
    if (t->lists && !named) return fail(r, "{declared} goes with parts suites");
    if (t->declared.n && !t->lists) return fail(r, "declared: the run line has no {declared}");
    if (named && !list_suites(r, t)) return false;
    for (size_t i = 0; i < t->declared.n && !t->unknown; i++) { /* a name that fits nothing would leave a suite to its list */
        size_t k = 0;
        while (k < t->parts.n && !of_suite(t->parts.v[k], t->declared.v[i])) k++;
        if (k == t->parts.n) return fail(r, "declared: there is no slow suite %s", t->declared.v[i]);
    }
    if (t->from.n && !named && !list_checks(r, t)) return false;
    if (!(t->from.n && !named) && (t->without.n || t->passes.n)) return fail(r, "without and passes go with parts checks");
    if (!t->parts.n) {
        strlist_push(&t->parts, TEST_ONE_PART);
        t->whole = true;
    }
    if (!t->jobs) t->jobs = 1;
    if (!t->limit_s) t->limit_s = TEST_LIMIT_S;
    words = test_registry_words(t->run);
    named = words.n > 0;
    strlist_free(&words);
    if (!named || !check_marks(r, "run", t->run, RUN_MARKS, N(RUN_MARKS))) return fail(r, "no run line");
    if (!check_marks(r, "accepted", t->accepted, RUN_MARKS, 1)) return false;
    for (size_t i = 0; i < t->teams.n; i++)
        if (!check_marks(r, "team", t->teams.v[i], RUN_MARKS, 1)) return false;
    for (size_t i = 0; i < t->reads.n; i++)
        if (!check_marks(r, "reads", t->reads.v[i], RUN_MARKS, 1)) return false;
    dist = strstr(t->run, "{dist}") != NULL;
    if (!dist && t->passes.n) return fail(r, "passes looks into the log in {dist}: use that in the run line");
    if (dist && !game) return fail(r, "it runs in {dist}, so its reads must name the game (game:shared and who plays)");
    if (!dist && game && t->jobs > 1 && t->parts.n > 1)
        return fail(r, "several games at once would write over each other in one folder: use {dist} in the run line");
    for (size_t i = 0; i < t->parts.n; i++) {
        const char *part = t->parts.v[i];
        bool members[CHAR_REACH_CHARS];
        char *text = NULL;
        bool ok = test_registry_team(t, part, members, &text), given = text != NULL;
        free(text);
        if (t->kind == TEST_KIND_MEASUREMENT && test_registry_char(part) < 0)
            return fail(r, "a measurement's parts are characters, and %s is none", part);
        if (given && !ok) return fail(r, "the team of part %s is not \"A with B,C against X,Y,Z\"", part);
        for (size_t k = 0; k < t->reads.n; k++) {
            if (strcmp(t->reads.v[k], "game:team") == 0 && !ok) return fail(r, "game:team, but no team line for part %s", part);
            if (strcmp(t->reads.v[k], "game:char/{part}") == 0 && char_id(part, strlen(part)) < 0)
                return fail(r, "game:char/{part}, but the part %s is no character", part);
        }
    }
    for (size_t i = 0; i < t->teams.n; i++) {
        bool used = t->teams.v[i][0] == ' ';
        for (size_t k = 0; k < t->parts.n; k++) used |= strlen(t->parts.v[k]) == 2 && strncmp(t->teams.v[i], t->parts.v[k], 2) == 0;
        if (!used) return fail(r, "team %s: there is no such part", t->teams.v[i]);
    }
    return true;
}

static bool read_def(Reader *r, const char *path, TestDef *t)
{
    char *text = test_files_read_text(path);
    StrList lines;
    bool ok = true;
    memset(t, 0, sizeof *t);
    t->kind = t->when = -1;
    if (!text) return fail(r, "the file cannot be read");
    lines = util_py_split(strncmp(text, "\xEF\xBB\xBF", 3) == 0 ? text + 3 : text, "\n");
    for (size_t i = 0; ok && i < lines.n; i++) {
        char *s = lines.v[i], *line, *word;
        size_t n;
        for (char *p = s; *p; p++) {
            if (*p != '#' || (p > s && p[-1] != ' ' && p[-1] != '\t')) continue;
            *p = '\0'; /* a comment */
            break;
        }
        line = util_py_strip(s);
        if (*line) {
            r->line = i + 1;
            n = strcspn(line, " \t");
            word = util_xstrndup(line, n);
            ok = read_line(r, t, word, line + n + strspn(line + n, " \t"));
            free(word);
        }
        free(line);
    }
    strlist_free(&lines);
    free(text);
    return ok && check_def(r, t);
}

static void free_def(TestDef *t)
{
    free(t->name);
    free(t->asks);
    free(t->run);
    free(t->accepted);
    free(t->needs);
    strlist_free(&t->reads);
    strlist_free(&t->parts);
    strlist_free(&t->teams);
    strlist_free(&t->from);
    strlist_free(&t->without);
    strlist_free(&t->passes);
    strlist_free(&t->loud);
    strlist_free(&t->declared);
    strlist_free(&t->runners);
    free(t->unknown);
}

void test_registry_free(TestDef *defs, size_t n)
{
    for (size_t i = 0; i < n; i++) free_def(&defs[i]);
    free(defs);
}

bool test_registry_load(const char *root, TestDef **defs, size_t *n, char **err)
{
    char *dir = test_files_join(root, TEST_REGISTRY_FOLDER);
    VEC(TestDef) all = {0};
    StrList files = {0};
    TestFilesState state = test_files_state(dir);
    bool ok = true;
    *defs = NULL;
    *n = 0;
    if (state != TEST_FILES_NONE && !(ok = test_files_list(dir, false, &files)))
        *err = test_files_format("%s cannot be listed", TEST_REGISTRY_FOLDER);
    for (size_t i = 0; ok && i < files.n; i++) {
        Reader r = {.root = root, .file = files.v[i]};
        char *path;
        TestDef t;
        if (!util_endswith(files.v[i], ".txt")) continue;
        path = test_files_join(dir, files.v[i]);
        ok = read_def(&r, path, &t);
        if (ok && strcmp(t.name, "probe") == 0) ok = fail(&r, "\"probe\" is the store's folder for probes: take another name");
        if (!ok) *err = r.err;
        VEC_PUSH(&all, t);
        free(path);
    }
    strlist_free(&files);
    free(dir);
    if (!ok) {
        test_registry_free(all.v, all.n);
        return false;
    }
    *defs = all.v;
    *n = all.n;
    return true;
}

const TestDef *test_registry_find(const TestDef *defs, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(defs[i].name, name) == 0) return &defs[i];
    return NULL;
}
