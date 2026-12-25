/* test_registry: see test_registry.h. */
#include "test_registry.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "test_files.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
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
    if (!what || !what[1]) return fail(r, "reads \"%s\": not one of game: tool: dist: file:", word);
    what++;
    read = util_xstrdup(word);
    if (util_startswith(word, "game:")) {
        ok = strcmp(what, "shared") == 0 || strcmp(what, "team") == 0 || strcmp(what, "char/{part}") == 0 ||
             (util_startswith(what, "char/") && char_id(what + 5, strlen(what + 5)) >= 0);
    } else if (util_startswith(word, "tool:")) {
        ok = is_name(what);
    } else if (util_startswith(word, "file:") || util_startswith(word, "dist:")) {
        for (char *p = read; *p; p++)
            if (*p == '\\') *p = '/';
        what = read + 5;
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
    if (t->parts.n) ok = fail(r, "a second parts line");
    if (ok && words.n == 1 && strcmp(words.v[0], "char") == 0) {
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

static bool read_line(Reader *r, TestDef *t, const char *word, const char *value)
{
    static const char *const KINDS[] = {"check", "measurement"}, *const WHENS[] = {"change", "merge", "release"};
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
    static const char *const RUN_MARKS[] = {"part", "out", "root", "dist"};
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
    if (dist && !game) return fail(r, "it runs in {dist}, so its reads must name the game (game:shared and who plays)");
    if (!dist && game && t->jobs > 1 && t->parts.n > 1)
        return fail(r, "several games at once would write over each other in one folder: use {dist} in the run line");
    for (size_t i = 0; i < t->parts.n; i++) {
        const char *part = t->parts.v[i];
        bool members[CHAR_REACH_CHARS];
        char *text = NULL;
        bool ok = test_registry_team(t, part, members, &text), given = text != NULL;
        free(text);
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
        Reader r = {.file = files.v[i]};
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
