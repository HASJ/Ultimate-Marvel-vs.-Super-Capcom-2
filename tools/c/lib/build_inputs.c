/* build_inputs: see build_inputs.h.
 *
 * Three files of a Ninja build folder say what it read:
 *   build.ninja   the edges: what each command reads and writes, as far as CMake knows
 *   .ninja_deps   the headers each compile opened, read here directly (ninja -t deps may rewrite the file, and this runs
 *                 inside a build)
 *   .ninja_log    when each command ran
 * The walk starts at the programs and follows every input, order-only ones too, back to files that no command makes.
 *
 * Times: ninja writes an empty file when it starts a command and logs that file's time, so the log and the files share
 * one clock and one resolution (the build folder lies inside the repository). For a command that may leave its output
 * alone (restat) it logs the output's own time when that is later; then the start is only known to be no earlier than
 * that time less the command's duration, and that is what counts.
 *
 * What each command is known to have read is kept in the build folder (RUNS_FILE), as facts about one run of it: "the run
 * with this record in ninja's log read this content of this file". Such a fact stays true whatever happens later, so a
 * file whose change time alone is newer than the run (a hard link to it, another attribute) is sure again by it.
 *
 * Of a static library a program holds only the members that the linker took, and the map of the link (-Wl,-Map=FILE) says
 * which. Where it does not, the whole library counts. */
#include "build_inputs.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "code_hash.h"
#include "proc.h"
#include "sha256.h"
#include "util.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define FIRST_LINE "MVC2BUILDINPUTS 1"
#define TICKS_PER_MS 10000
/* Ninja's times are FILETIMEs counted from 2001. */
#define NINJA_EPOCH 126227704000000000LL
#define UNKNOWN_TIME INT64_MIN /* any file may have changed since */
/* Written by the CMakeLists.txt files as their first step: its time is when the configure began to read. */
#define CONFIGURE_STAMP "CMakeFiles/configure_started"
/* The facts, a file of the build folder:
 *   MVC2BUILDRUNS 1
 *   F <file> <hash>               one line per content read, sorted, counted from 0; 64 zeros when a list found the file
 *                                 changed after the run, so that nobody can tell any more what it read
 *   R <output> <run> <numbers>    a run of the command that makes the output, and which of those lines it read
 *   E <hash>                      the SHA-256 of all before this line
 * A file of another form counts as none. */
#define RUNS_FILE "build_inputs_runs.txt"
#define RUNS_TITLE "MVC2BUILDRUNS 1\n"
static const char UNKNOWN_CONTENT[] = "0000000000000000000000000000000000000000000000000000000000000000";

/* Under the repository, but not what a program is made from: the version, which every commit changes, and the borrowed
 * libraries (SDL counts as the installed DLL). */
static const char VERSION_FILE[] = "version";
static const char BORROWED[] = "ports/build-deps/";
/* Paths of the build folder, whose names can hold the checkout's own path (even shortened to a hash). */
static const char *const PATH_VARS[] = {
    "in",         "in_newline",      "out",        "DEP_FILE",           "OBJECT_DIR",
    "RSP_FILE",   "OBJECT_FILE_DIR", "TARGET_PDB", "TARGET_COMPILE_PDB", "TARGET_SUPPORT_DIR",
};

typedef struct {
    char *name, *val;
} Binding;
typedef VEC(Binding) Bindings;

typedef struct {
    char *name;
    Bindings vars; /* not expanded */
} Rule;

typedef struct Scope {
    struct Scope *parent;
    StrMap vars;  /* char *, expanded */
    StrMap rules; /* Rule * */
} Scope;

typedef struct Edge Edge;
typedef struct Build Build;

/* What the facts file says about one run: numbers of its F lines, ascending. */
typedef struct {
    char *id;
    unsigned *v;
    size_t n;
} OldRun;

typedef struct {
    const char *key, *hex; /* a file and its content */
} Fact;

typedef enum { TOLD_NOTHING, TOLD_SAME, TOLD_OTHER } Told;

/* The last run of a command, or of the configure. */
typedef struct {
    char *key, *id;    /* what it makes; what tells this run from every other one, NULL when unknown */
    int64_t time;      /* when it started, at the earliest */
    const OldRun *old; /* the same run in the facts file */
    bool closed;       /* facts is whole */
    VEC(Fact) facts;   /* what it is known to have read */
} Run;

typedef struct {
    char *path; /* absolute, with '/' */
    char *key;  /* the same in lower case (ASCII) */
    Edge *edge; /* the one that makes it, or NULL */
} Node;

/* The members that a link took from a library of its build. */
typedef struct {
    Edge *lib;
    VEC(Node *) objects;
} Members;

struct Edge {
    Build *build;
    const Rule *rule; /* NULL for phony */
    const Scope *scope;
    Bindings vars;
    Node **out, **in; /* in: the explicit ones, the implicit ones up to nin, the order-only ones up to nall */
    size_t nout, nexplicit, nin, nall;
    unsigned walked;         /* the walk that took it */
    unsigned phony_ordered;  /* the walk that expanded it as an order-only input */
    size_t phony_reader;     /* the edge (number) it was expanded for as an input */
    unsigned partly;         /* the walk that took some members of this library */
    bool prepared;           /* run, nested, options and library are known */
    bool library;            /* it makes a static library of its explicit inputs, all objects, with ar */
    bool map_read;           /* members is known */
    VEC(Members) members;    /* the libraries that its map tells about */
    Run run;
    Build *nested;           /* the build that its command runs */
    unsigned nested_reached; /* the walk that reached a file of that build */
    char *options;
};

typedef struct {
    int64_t start, end, mtime;
} LogRec;

typedef struct {
    int64_t mtime;
    const unsigned char *ids; /* n little-endian numbers */
    size_t n;
} DepsRec;

struct Build {
    char *dir, *key; /* absolute, with '/' */
    StrMap nodes;    /* key: Node * */
    VEC(Edge *) edges;
    VEC(Scope *) scopes;
    VEC(Rule *) rules;
    Edge *generator; /* makes build.ninja again */
    StrMap log;      /* key: LogRec * */
    unsigned char *deps_file;
    VEC(Node *) deps_nodes;
    StrMap deps; /* key: DepsRec * */
    Run configure;
};

typedef struct {
    char hex[65];
    int64_t written, time; /* the last write; the last change of any kind */
    bool ok;     /* it could be read */
    bool steady; /* and did not change meanwhile */
} FileInfo;

typedef struct {
    Node *node;
    bool unsure;
    bool spare; /* only of members that the program does not hold */
} Listed;

struct BuildGraph {
    char *root, *root_key;
    Build *main;
    VEC(Build *) builds;
    StrMap files;     /* key: FileInfo * */
    StrMap compilers; /* program: char *, its version line */
    char *err;
    unsigned walk;
    size_t nedges;
    StrList old_contents; /* the F lines of the facts file, without the F */
    StrMap old_files;   /* a file: the number of its first such line */
    StrMap old_runs;      /* key: OldRun * */
    /* the walk that runs */
    bool spare; /* it is among the members that the program does not hold */
    VEC(Edge *) todo, taken, partial;
    StrMap listed; /* key: Listed * */
};

static bool fail(BuildGraph *g, const char *fmt, ...) UTIL_PRINTF(2, 3);
static bool fail(BuildGraph *g, const char *fmt, ...)
{
    if (!g->err) { /* the first one says what is wrong */
        StrBuf sb;
        va_list ap;
        sb_init(&sb);
        va_start(ap, fmt);
        sb_vprintf(&sb, fmt, ap);
        va_end(ap);
        g->err = sb_take(&sb);
    }
    return false;
}

/* ---- text and files ---- */

static wchar_t *wide(const char *s, UINT code_page)
{
    int n = MultiByteToWideChar(code_page, 0, s, -1, NULL, 0);
    wchar_t *w = util_xmalloc((size_t)(n > 0 ? n : 1) * sizeof *w);
    w[0] = 0;
    if (n > 0) MultiByteToWideChar(code_page, 0, s, -1, w, n);
    return w;
}

static char *utf8(const wchar_t *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = util_xmalloc((size_t)(n > 0 ? n : 1));
    s[0] = '\0';
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

/* A ninja without the UTF-8 code page keeps paths in the ANSI one: such a text (malloc'ed) is made UTF-8. */
static char *to_utf8(char *s)
{
    wchar_t *w;
    char *r;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0) > 0) return s;
    w = wide(s, CP_ACP);
    r = utf8(w);
    free(w);
    free(s);
    return r;
}

/* The file's bytes with a NUL after them; NULL when it cannot be read whole. */
static char *read_bytes(const char *path, size_t *len)
{
    wchar_t *w = wide(path, CP_UTF8);
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER size;
    char *buf;
    DWORD got = 0;
    free(w);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 0x40000000) {
        CloseHandle(h);
        return NULL;
    }
    buf = util_xmalloc((size_t)size.QuadPart + 1);
    if (!ReadFile(h, buf, (DWORD)size.QuadPart, &got, NULL) || got != (DWORD)size.QuadPart) {
        free(buf);
        buf = NULL;
    } else {
        buf[got] = '\0';
        *len = got;
    }
    CloseHandle(h);
    return buf;
}

/* A text file as UTF-8 with LF line ends; NULL when it cannot be read or holds a NUL. */
static char *read_text(const char *path)
{
    size_t n = 0, k = 0;
    char *s = read_bytes(path, &n);
    if (!s || strlen(s) != n) {
        free(s);
        return NULL;
    }
    for (size_t i = 0; i < n; i++)
        if (s[i] != '\r' || s[i + 1] != '\n') s[k++] = s[i];
    s[k] = '\0';
    return to_utf8(s);
}

/* The last write of a file in ninja's unit, and its last change of any kind: a file put in place with its old time (a
 * copy, a rename) shows only in the second. False when there is no such file. */
static bool file_times(const char *path, int64_t *written, int64_t *changed)
{
    wchar_t *w = wide(path, CP_UTF8);
    HANDLE h = CreateFileW(w, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    FILE_BASIC_INFO info;
    bool ok;
    free(w);
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = GetFileInformationByHandleEx(h, FileBasicInfo, &info, sizeof info) != 0;
    CloseHandle(h);
    if (!ok) return false;
    *written = info.LastWriteTime.QuadPart - NINJA_EPOCH;
    *changed = info.ChangeTime.QuadPart - NINJA_EPOCH;
    return true;
}

static bool is_absolute(const char *p)
{
    return p[0] == '/' || p[0] == '\\' || (p[0] && p[1] == ':');
}

/* The path with '/', without "." and "..", absolute (against dir when it is not). */
static char *absolute(const char *dir, const char *path)
{
    size_t nd = is_absolute(path) ? 0 : strlen(dir), np = strlen(path), k = 0, first;
    char *s = util_xmalloc(nd + np + 2);
    memcpy(s, dir, nd);
    s[nd] = '/';
    memcpy(s + (nd ? nd + 1 : 0), path, np + 1);
    for (char *p = s; *p; p++)
        if (*p == '\\') *p = '/';
    first = s[0] == '/' ? (s[1] == '/' ? 2 : 1) : 0; /* a share's two slashes stay */
    k = first;
    for (size_t i = first; s[i];) {
        size_t n = strcspn(s + i, "/");
        if (n == 0 || (n == 1 && s[i] == '.')) {
            /* nothing */
        } else if (n == 2 && s[i] == '.' && s[i + 1] == '.') {
            while (k > first && s[k - 1] != '/') k--;
            if (k > first) k--;
        } else {
            if (k > first) s[k++] = '/';
            memmove(s + k, s + i, n);
            k += n;
        }
        i += n;
        if (s[i]) i++;
    }
    s[k] = '\0';
    return s;
}

static char *lower(const char *s)
{
    char *r = util_xstrdup(s);
    for (char *p = r; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    return r;
}

/* Is the key the folder itself or something in it? */
static bool inside(const char *key, const char *folder_key)
{
    size_t n = strlen(folder_key);
    return strncmp(key, folder_key, n) == 0 && (key[n] == '\0' || key[n] == '/');
}

/* The folder's full name with long names instead of 8.3 ones; NULL when there is no such folder. */
static char *full_folder(const char *path)
{
    wchar_t *w = wide(path, CP_UTF8), full[4096], longer[4096];
    DWORD n = GetFullPathNameW(w, N(full), full, NULL);
    DWORD attr = n > 0 && n < N(full) ? GetFileAttributesW(full) : INVALID_FILE_ATTRIBUTES;
    char *s, *r;
    free(w);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) return NULL;
    n = GetLongPathNameW(full, longer, N(longer));
    s = utf8(n > 0 && n < N(longer) ? longer : full);
    r = absolute("", s);
    free(s);
    return r;
}

static Node *node_of(Build *b, const char *path)
{
    char *abs = absolute(b->dir, path), *key = lower(abs);
    SmapVal v;
    Node *n;
    if (smap_get(&b->nodes, key, &v)) {
        free(abs);
        free(key);
        return v.p;
    }
    n = util_xcalloc(1, sizeof *n);
    n->path = abs;
    n->key = key;
    smap_set(&b->nodes, key, smap_val_p(n));
    return n;
}

/* ---- build.ninja ---- */

typedef struct {
    BuildGraph *g;
    Build *b;
    Scope *scope;
    const char *file, *text, *p;
} Parser;

static bool parse_fail(Parser *ps, const char *what)
{
    int line = 1;
    for (const char *q = ps->text; q < ps->p; q++)
        if (*q == '\n') line++;
    return fail(ps->g, "%s:%d: %s", ps->file, line, what);
}

static bool is_name(char c, bool dot)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
           (dot && c == '.');
}

static const char *binding(const Bindings *b, const char *name)
{
    for (size_t i = b->n; i-- > 0;)
        if (strcmp(b->v[i].name, name) == 0) return b->v[i].val;
    return NULL;
}

/* How expand looks a name up: in the scope; with e also in the edge; with rule also in its rule; with blank the paths of
 * the build folder are empty. */
typedef struct {
    const Scope *scope;
    const Edge *e;
    bool rule, blank;
    int depth;
} Names;

static bool expand(BuildGraph *g, const char *raw, Names names, StrBuf *out);

static bool look_up(BuildGraph *g, const char *name, Names names, StrBuf *out)
{
    const char *v;
    SmapVal sv;
    if (names.e) {
        if (names.blank)
            for (size_t i = 0; i < N(PATH_VARS); i++)
                if (strcmp(name, PATH_VARS[i]) == 0) return true;
        if ((v = binding(&names.e->vars, name)) != NULL) {
            sb_puts(out, v);
            return true;
        }
        if (names.rule && names.e->rule && (v = binding(&names.e->rule->vars, name)) != NULL) {
            if (names.depth > 32) return fail(g, "rule %s: its variables name each other", names.e->rule->name);
            names.depth++;
            return expand(g, v, names, out);
        }
    }
    for (const Scope *s = names.scope; s; s = s->parent)
        if (smap_get(&s->vars, name, &sv)) {
            sb_puts(out, sv.p);
            return true;
        }
    return true; /* as in ninja, a name that nobody set is empty */
}

static bool expand(BuildGraph *g, const char *raw, Names names, StrBuf *out)
{
    for (const char *p = raw; *p;) {
        const char *q;
        char *name;
        bool ok;
        if (*p != '$') {
            size_t n = strcspn(p, "$");
            sb_putn(out, p, n);
            p += n;
            continue;
        }
        p++;
        if (*p == '$' || *p == ' ' || *p == ':') {
            sb_putc(out, *p++);
            continue;
        }
        if (*p == '\n') {
            for (p++; *p == ' ';) p++;
            continue;
        }
        q = p;
        if (*p == '{') {
            for (q = ++p; is_name(*q, true);) q++;
            if (*q != '}') return fail(g, "an unknown use of $ in \"%.60s\"", raw);
        } else {
            while (is_name(*q, false)) q++;
        }
        if (q == p) return fail(g, "an unknown use of $ in \"%.60s\"", raw);
        name = util_xstrndup(p, (size_t)(q - p));
        ok = look_up(g, name, names, out);
        free(name);
        if (!ok) return false;
        p = *q == '}' && p[-1] == '{' ? q + 1 : q;
    }
    return true;
}

/* A variable of an edge, expanded; NULL when that fails. */
static char *edge_var(BuildGraph *g, const Edge *e, const char *name, bool blank)
{
    Names names = {e->scope, e, true, blank, 0};
    StrBuf sb;
    sb_init(&sb);
    if (!look_up(g, name, names, &sb)) {
        sb_free(&sb);
        return NULL;
    }
    return sb_take(&sb);
}

static void skip_blanks(Parser *ps)
{
    while (*ps->p == ' ' || (ps->p[0] == '$' && ps->p[1] == '\n')) ps->p += *ps->p == '$' ? 2 : 1;
}

/* The rest of the line, not expanded; the parser stands at the next line after it. */
static char *rest_of_line(Parser *ps)
{
    const char *start;
    char *s;
    skip_blanks(ps);
    start = ps->p;
    while (*ps->p && *ps->p != '\n') ps->p += ps->p[0] == '$' && ps->p[1] ? 2 : 1;
    s = util_xstrndup(start, (size_t)(ps->p - start));
    if (*ps->p) ps->p++;
    return s;
}

/* A name; NULL when there is none. */
static char *read_name(Parser *ps)
{
    const char *start;
    skip_blanks(ps);
    start = ps->p;
    while (is_name(*ps->p, true)) ps->p++;
    return ps->p == start ? NULL : util_xstrndup(start, (size_t)(ps->p - start));
}

static bool end_of_line(Parser *ps)
{
    skip_blanks(ps);
    if (*ps->p && *ps->p != '\n') return parse_fail(ps, "the line goes on where it should end");
    if (*ps->p) ps->p++;
    return true;
}

static bool comment_line(Parser *ps)
{
    const char *q = ps->p + strspn(ps->p, " ");
    if (*q != '#') return false;
    q += strcspn(q, "\n");
    ps->p = *q ? q + 1 : q;
    return true;
}

/* The indented "name = value" lines that follow; expanded in the scope when expanded is true. */
static bool read_bindings(Parser *ps, Bindings *out, bool expanded)
{
    for (;;) {
        Binding b;
        if (comment_line(ps)) continue;
        if (*ps->p != ' ' || ps->p[strspn(ps->p, " ")] == '\n') return true;
        b.name = read_name(ps);
        skip_blanks(ps);
        if (!b.name || *ps->p != '=') {
            free(b.name);
            return parse_fail(ps, "an indented line that is no \"name = value\"");
        }
        ps->p++;
        b.val = rest_of_line(ps);
        if (expanded) {
            Names names = {ps->scope, NULL, false, false, 0};
            StrBuf sb;
            bool ok;
            sb_init(&sb);
            ok = expand(ps->g, b.val, names, &sb);
            free(b.val);
            b.val = sb_take(&sb);
            if (!ok) {
                free(b.name);
                free(b.val);
                return false;
            }
        }
        VEC_PUSH(out, b);
    }
}

static void free_bindings(Bindings *b)
{
    for (size_t i = 0; i < b->n; i++) {
        free(b->v[i].name);
        free(b->v[i].val);
    }
    VEC_FREE(b);
}

static const Rule *find_rule(const Scope *s, const char *name)
{
    SmapVal v;
    for (; s; s = s->parent)
        if (smap_get(&s->rules, name, &v)) return v.p;
    return NULL;
}

/* "outs [| outs]: rule ins [| ins] [|| order-only] [|@ validations]" and its bindings, after the word build. */
static bool parse_build(Parser *ps)
{
    enum { AT_OUT, AT_OUT_IMPLICIT, AT_IN, AT_IN_IMPLICIT, AT_IN_ORDER, AT_VALIDATION, AT_NPARTS };
    StrList raw[AT_NPARTS] = {{0}};
    int part = AT_OUT;
    char *rule = NULL;
    Edge *e = util_xcalloc(1, sizeof *e);
    size_t nin = 0;
    bool ok = true;
    const char *start = ps->p;
    e->build = ps->b;
    e->scope = ps->scope;
    VEC_PUSH(&ps->b->edges, e);
    ps->g->nedges++;
    for (;;) {
        const char *q;
        skip_blanks(ps);
        q = ps->p;
        if (*q == '\0' || *q == '\n') {
            if (*q) ps->p++;
            break;
        }
        if (*q == ':') {
            if (rule) return parse_fail(ps, "a second ':'");
            ps->p++;
            rule = read_name(ps);
            if (!rule) return parse_fail(ps, "no rule after ':'");
            part = AT_IN;
            continue;
        }
        if (*q == '|') {
            int next = q[1] == '|' ? AT_IN_ORDER : q[1] == '@' ? AT_VALIDATION : part == AT_OUT ? AT_OUT_IMPLICIT : AT_IN_IMPLICIT;
            if (next <= part || (!rule && next != AT_OUT_IMPLICIT)) {
                free(rule);
                return parse_fail(ps, "a '|' where none belongs");
            }
            part = next;
            ps->p += q[1] == '|' || q[1] == '@' ? 2 : 1;
            continue;
        }
        while (*ps->p && !strchr(" :|\n", *ps->p)) ps->p += ps->p[0] == '$' && ps->p[1] ? 2 : 1;
        strlist_push_n(&raw[part], q, (size_t)(ps->p - q));
    }
    if (!rule || raw[AT_OUT].n + raw[AT_OUT_IMPLICIT].n == 0) {
        ps->p = start;
        ok = parse_fail(ps, "a build line without an output or a rule");
    } else if (strcmp(rule, "phony") != 0) {
        e->rule = find_rule(ps->scope, rule);
        ok = e->rule || fail(ps->g, "%s: the rule %s is not there", ps->file, rule);
    }
    ok = ok && read_bindings(ps, &e->vars, true);
    for (int k = AT_IN; k <= AT_IN_ORDER; k++) nin += raw[k].n;
    e->out = util_xcalloc(raw[AT_OUT].n + raw[AT_OUT_IMPLICIT].n + 1, sizeof *e->out);
    e->in = util_xcalloc(nin + 1, sizeof *e->in);
    for (int k = AT_OUT; ok && k < AT_VALIDATION; k++) {
        for (size_t i = 0; ok && i < raw[k].n; i++) {
            Names names = {ps->scope, e, false, false, 0};
            StrBuf sb;
            sb_init(&sb);
            ok = expand(ps->g, raw[k].v[i], names, &sb);
            if (ok) {
                Node *n = node_of(ps->b, sb.s);
                if (k <= AT_OUT_IMPLICIT) {
                    if (n->edge && n->edge != e) ok = fail(ps->g, "%s: two commands make %s", ps->file, n->path);
                    n->edge = e;
                    e->out[e->nout++] = n;
                } else {
                    e->in[e->nall++] = n;
                }
            }
            sb_free(&sb);
        }
        if (k == AT_IN) e->nexplicit = e->nin = e->nall;
        if (k == AT_IN_IMPLICIT) e->nin = e->nall;
    }
    for (int k = 0; k < AT_NPARTS; k++) strlist_free(&raw[k]);
    free(rule);
    return ok;
}

static Scope *new_scope(Build *b, Scope *parent)
{
    Scope *s = util_xcalloc(1, sizeof *s);
    s->parent = parent;
    smap_init(&s->vars);
    smap_init(&s->rules);
    VEC_PUSH(&b->scopes, s);
    return s;
}

static bool parse_file(BuildGraph *g, Build *b, Scope *scope, const char *path, int depth);

static bool parse_statement(Parser *ps, const char *word, int depth)
{
    Names names = {ps->scope, NULL, false, false, 0};
    if (strcmp(word, "build") == 0) return parse_build(ps);
    if (strcmp(word, "rule") == 0 || strcmp(word, "pool") == 0) {
        char *name = read_name(ps);
        Rule *r = util_xcalloc(1, sizeof *r);
        bool ok = name ? end_of_line(ps) && read_bindings(ps, &r->vars, false) : parse_fail(ps, "no name");
        r->name = name;
        VEC_PUSH(&ps->b->rules, r);
        if (ok && word[0] == 'r') smap_set(&ps->scope->rules, name, smap_val_p(r));
        return ok;
    }
    if (strcmp(word, "default") == 0) {
        free(rest_of_line(ps));
        return true;
    }
    if (strcmp(word, "include") == 0 || strcmp(word, "subninja") == 0) {
        char *raw = rest_of_line(ps), *path;
        StrBuf sb;
        bool ok;
        sb_init(&sb);
        ok = expand(ps->g, raw, names, &sb);
        path = absolute(ps->b->dir, sb.s);
        ok = ok && parse_file(ps->g, ps->b, word[0] == 's' ? new_scope(ps->b, ps->scope) : ps->scope, path, depth + 1);
        free(path);
        free(raw);
        sb_free(&sb);
        return ok;
    }
    skip_blanks(ps);
    if (*ps->p == '=') {
        StrBuf sb;
        char *raw;
        SmapVal old;
        bool ok;
        ps->p++;
        raw = rest_of_line(ps);
        sb_init(&sb);
        ok = expand(ps->g, raw, names, &sb);
        free(raw);
        if (smap_get(&ps->scope->vars, word, &old)) free(old.p);
        smap_set(&ps->scope->vars, word, smap_val_p(sb_take(&sb)));
        return ok;
    }
    return parse_fail(ps, "a statement this reader does not know");
}

static bool parse_file(BuildGraph *g, Build *b, Scope *scope, const char *path, int depth)
{
    char *text = depth > 16 ? NULL : read_text(path);
    Parser ps = {g, b, scope, path, text, text};
    bool ok = true;
    if (!text) return fail(g, "%s cannot be read", path);
    while (ok && *ps.p) {
        char *word;
        if (comment_line(&ps)) continue;
        if (ps.p[strspn(ps.p, " ")] == '\n') {
            ps.p += strspn(ps.p, " ") + 1;
            continue;
        }
        word = *ps.p == ' ' ? NULL : read_name(&ps);
        ok = word ? parse_statement(&ps, word, depth) : parse_fail(&ps, "a line this reader does not know");
        free(word);
    }
    free(text);
    return ok;
}

/* ---- .ninja_log and .ninja_deps ---- */

/* Both readers return 1 for a good file, 0 after fail(), and -1 for one that ends in the middle of a record. */

static int read_log(BuildGraph *g, Build *b, const char *path)
{
    char *text = read_text(path);
    size_t n = text ? strlen(text) : 0;
    int line = 1;
    char *p;
    if (!text) return fail(g, "%s cannot be read", path);
    if (n == 0 || text[n - 1] != '\n') {
        free(text);
        return -1;
    }
    /* v7 is what ninja 1.13 writes; an older one may hold the outputs' times instead of the commands' */
    if (strncmp(text, "# ninja log v7\n", 15) != 0) {
        fail(g, "%s is not a ninja log of version 7", path);
        free(text);
        return 0;
    }
    for (p = strchr(text, '\n') + 1; *p;) {
        char *eol = strchr(p, '\n'), *field[5], *end = p;
        LogRec r;
        size_t k = 0;
        line++;
        *eol = '\0';
        for (char *q = p; q && k < 5; k++) {
            field[k] = q;
            q = strchr(q, '\t');
            if (q) *q++ = '\0';
            end = q;
        }
        if (k == 5 && !end && *field[0] && *field[1] && *field[2] && *field[3]) {
            char *e0, *e1, *e2;
            r.start = strtoll(field[0], &e0, 10);
            r.end = strtoll(field[1], &e1, 10);
            r.mtime = strtoll(field[2], &e2, 10);
            if (!*e0 && !*e1 && !*e2 && r.end >= r.start) {
                Node *node = node_of(b, field[3]);
                SmapVal v;
                if (smap_get(&b->log, node->key, &v)) {
                    *(LogRec *)v.p = r;
                } else {
                    LogRec *copy = util_xmalloc(sizeof *copy);
                    *copy = r;
                    smap_set(&b->log, node->key, smap_val_p(copy));
                }
                p = eol + 1;
                continue;
            }
        }
        fail(g, "%s:%d is damaged: `ninja -t recompact` in that folder makes the log again", path, line);
        free(text);
        return 0;
    }
    free(text);
    return 1;
}

static uint32_t u32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Version 4: after the first line and the version, records of a size (the top bit marks a record of dependencies) and
 * that many bytes. A path: its bytes, up to three NULs, and the complement of its number. Dependencies: the number of the
 * output, its time in eight bytes, the numbers of what it read. A later record for an output replaces the earlier. */
static int read_deps(BuildGraph *g, Build *b, const char *path)
{
    static const char HEAD[] = "# ninjadeps\n";
    size_t n = 0, i = sizeof HEAD - 1 + 4;
    unsigned char *s = (unsigned char *)read_bytes(path, &n);
    b->deps_file = s;
    if (!s) return fail(g, "%s cannot be read", path);
    if (n < i) return -1;
    if (memcmp(s, HEAD, sizeof HEAD - 1) != 0 || u32(s + sizeof HEAD - 1) != 4)
        return fail(g, "%s is not a ninja dependency log of version 4", path);
    while (i < n) {
        uint32_t size;
        bool deps;
        if (n - i < 4) return -1;
        size = u32(s + i);
        deps = size >> 31;
        size &= 0x7fffffff;
        i += 4;
        if (size > n - i) return size >= (1u << 19) ? fail(g, "%s is damaged", path) : -1;
        if (size % 4 != 0 || size < (deps ? 12u : 8u)) return fail(g, "%s is damaged", path);
        if (deps) {
            uint32_t out = u32(s + i);
            DepsRec *r;
            SmapVal v;
            for (size_t k = i + 12; k < i + size; k += 4)
                if (u32(s + k) >= b->deps_nodes.n) return fail(g, "%s is damaged", path);
            if (out >= b->deps_nodes.n) return fail(g, "%s is damaged", path);
            if (smap_get(&b->deps, b->deps_nodes.v[out]->key, &v)) {
                r = v.p;
            } else {
                r = util_xmalloc(sizeof *r);
                smap_set(&b->deps, b->deps_nodes.v[out]->key, smap_val_p(r));
            }
            r->mtime = (int64_t)((uint64_t)u32(s + i + 8) << 32 | u32(s + i + 4));
            r->ids = s + i + 12;
            r->n = (size - 12) / 4;
        } else {
            size_t len = size - 4;
            char *text;
            if (u32(s + i + size - 4) != ~(uint32_t)b->deps_nodes.n) return fail(g, "%s is damaged", path);
            for (int k = 0; k < 3 && len > 0 && s[i + len - 1] == '\0'; k++) len--;
            text = to_utf8(util_xstrndup((const char *)s + i, len));
            VEC_PUSH(&b->deps_nodes, node_of(b, text));
            free(text);
        }
        i += size;
    }
    return 1;
}

static void clear_map(StrMap *m)
{
    size_t it = 0;
    const char *key;
    SmapVal v;
    while (smap_next(m, &it, &key, &v)) free(v.p);
    smap_free(m);
    smap_init(m);
}

/* While other commands still run, ninja may be in the middle of a record: a cut end is read again for a second. */
static bool read_records(BuildGraph *g, Build *b, const char *name, int (*reader)(BuildGraph *, Build *, const char *))
{
    char *path = absolute(b->dir, name);
    int r = -1;
    for (int tries = 0; r < 0 && tries < 10; tries++) {
        if (tries) Sleep(100);
        clear_map(reader == read_log ? &b->log : &b->deps);
        if (reader == read_deps) {
            b->deps_nodes.n = 0;
            free(b->deps_file);
            b->deps_file = NULL;
        }
        r = reader(g, b, path);
    }
    if (r < 0) fail(g, "%s ends in the middle of a record", path);
    free(path);
    return r > 0;
}

/* The build in a folder, read once. dir is absolute, with '/'. */
static Build *open_build(BuildGraph *g, const char *dir)
{
    char *key = lower(dir), *path;
    Build *b;
    SmapVal v;
    for (size_t i = 0; i < g->builds.n; i++)
        if (strcmp(g->builds.v[i]->key, key) == 0) {
            free(key);
            return g->builds.v[i];
        }
    b = util_xcalloc(1, sizeof *b);
    b->dir = util_xstrdup(dir);
    b->key = key;
    smap_init(&b->nodes);
    smap_init(&b->log);
    smap_init(&b->deps);
    VEC_PUSH(&g->builds, b);
    path = absolute(dir, "build.ninja");
    if (!parse_file(g, b, new_scope(b, NULL), path, 0) || !read_records(g, b, ".ninja_log", read_log) ||
        !read_records(g, b, ".ninja_deps", read_deps)) {
        free(path);
        return NULL;
    }
    free(path);
    path = lower(dir);
    path = util_xrealloc(path, strlen(path) + sizeof "/build.ninja");
    strcat(path, "/build.ninja");
    if (smap_get(&b->nodes, path, &v)) b->generator = ((Node *)v.p)->edge;
    free(path);
    return b;
}

/* ---- the options ---- */

/* Text with '/' for '\', the build folder as <build>, the repository as <root>, the borrowed libraries as <deps>, and
 * the names of object files left out. */
static char *normalised(const BuildGraph *g, const char *text)
{
    char *s = util_xstrdup(text), *key;
    const char *const from[] = {g->main->key, g->root_key};
    static const char *const TO[] = {"<build>", "<root>"};
    static const char LIBS[] = "/ports/build-deps/";
    StrBuf out;
    for (char *p = s; *p; p++)
        if (*p == '\\') *p = '/';
    for (size_t k = 0; k < N(from); k++) {
        size_t n = strlen(from[k]);
        const char *p = s, *at;
        key = lower(s);
        sb_init(&out);
        while ((at = strstr(key + (p - s), from[k])) != NULL) {
            sb_putn(&out, p, (size_t)(at - key) - (size_t)(p - s));
            sb_puts(&out, TO[k]);
            p = s + (at - key) + n;
        }
        sb_puts(&out, p);
        free(key);
        free(s);
        s = sb_take(&out);
    }
    sb_init(&out);
    for (const char *p = s; *p;) {
        const char *at = strstr(p, LIBS), *start;
        if (!at) {
            sb_puts(&out, p);
            break;
        }
        for (start = at; start > p && start[-1] != ':' && start[-1] != '"' && start[-1] != '>';) start--;
        if (start > p + 1 && start[-1] == ':') start -= 2; /* the drive */
        if (start > p && start[-1] == '>') start -= strlen("<root>");
        sb_putn(&out, p, (size_t)(start - p));
        sb_puts(&out, "<deps>/");
        p = at + sizeof LIBS - 1;
    }
    free(s);
    s = sb_take(&out);
    sb_init(&out);
    for (const char *p = s; *p;) {
        size_t n = strcspn(p, " ");
        if (strncmp(p, "CMakeFiles/", 11) != 0 || !(memcmp(p + n - 4, ".obj", 4) == 0 || memcmp(p + n - 2, ".o", 2) == 0))
            sb_putn(&out, p, n);
        p += n;
        if (*p) sb_putc(&out, *p++);
    }
    free(s);
    return sb_take(&out);
}

/* The first line the compiler prints for --version; NULL after fail(). */
static const char *compiler_version(BuildGraph *g, const char *command)
{
    const char *end = command[0] == '"' ? strchr(command + 1, '"') : command + strcspn(command, " ");
    char *program = util_xstrndup(command + (command[0] == '"'), end ? (size_t)(end - command) - (command[0] == '"') : 0);
    char *base = lower(program), *line = NULL, *why = NULL;
    const char *name = base, *argv[2];
    ProcOptions opt = {0};
    ProcResult res = {0};
    SmapVal v;
    if (smap_get(&g->compilers, program, &v)) {
        free(program);
        free(base);
        return v.p;
    }
    for (const char *p = base; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    argv[0] = program;
    argv[1] = "--version";
    opt.timeout_ms = 30000;
    opt.kill_tree_on_close = true;
    if (!*name || strcmp(name, "cmd.exe") == 0 || strcmp(name, "cmd") == 0) {
        fail(g, "no compiler can be made out in the command \"%.120s\"", command);
    } else if (!proc_run(argv, 2, &opt, &res, &why, NULL)) {
        fail(g, "%s does not start: %s", program, why ? why : "?");
    } else if (res.code != 0 || !res.out || !*res.out || *res.out == '\r' || *res.out == '\n') {
        fail(g, "%s --version says nothing (exit code %d)", program, res.code);
        proc_result_free(&res);
    } else {
        line = util_xstrndup(res.out, strcspn(res.out, "\r\n"));
        smap_set(&g->compilers, program, smap_val_p(line));
        proc_result_free(&res);
    }
    free(why);
    free(program);
    free(base);
    return line;
}

/* ---- the walk ---- */

static bool edge_flag(BuildGraph *g, const Edge *e, const char *name, bool *set)
{
    char *v = edge_var(g, e, name, false);
    if (!v) return false;
    *set = *v != '\0';
    free(v);
    return true;
}

/* When the edge's command started, at the earliest. */
static int64_t edge_time(const Edge *e)
{
    int64_t t = INT64_MAX;
    for (size_t i = 0; i < e->nout; i++) {
        SmapVal v;
        const LogRec *r;
        if (!smap_get(&e->build->log, e->out[i]->key, &v)) return UNKNOWN_TIME;
        r = v.p;
        if (r->mtime <= 0) return UNKNOWN_TIME;
        if (r->mtime < t) t = r->mtime;
        for (size_t k = 0; k < e->nout; k++) {
            int64_t written, changed;
            if (file_times(e->out[k]->path, &written, &changed) && written == r->mtime) {
                int64_t low = r->mtime - (r->end - r->start + 1) * TICKS_PER_MS;
                if (low < t) t = low;
            }
        }
    }
    return t;
}

/* The run that the facts file knows by this key and id, when it does. Takes both. */
static void set_run(const BuildGraph *g, Run *run, char *key, char *id, int64_t time)
{
    SmapVal v;
    run->key = key;
    run->id = id;
    run->time = time;
    if (id && smap_get(&g->old_runs, key, &v) && strcmp(((OldRun *)v.p)->id, id) == 0) run->old = v.p;
}

/* The last run of the edge's command, told by ninja's records of all it makes: the times of its start and end and the
 * time of the file that ninja wrote when it started it, in 100 ns. Another run has another one. */
static void find_run(const BuildGraph *g, Edge *e)
{
    int64_t time = edge_time(e);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; time != UNKNOWN_TIME && i < e->nout; i++) {
        SmapVal v = {0};
        const LogRec *r;
        smap_get(&e->build->log, e->out[i]->key, &v); /* edge_time found it */
        r = v.p;
        sb_printf(&sb, "%s%lld %lld %lld", i ? "," : "", (long long)r->start, (long long)r->end, (long long)r->mtime);
    }
    if (time == UNKNOWN_TIME) sb_free(&sb);
    set_run(g, &e->run, util_xstrdup(e->out[0]->key), time == UNKNOWN_TIME ? NULL : sb_take(&sb), time);
}

/* The configure that made build.ninja. */
static Run *configure_run(const BuildGraph *g, Build *b)
{
    char *stamp, *made, *id = NULL;
    int64_t t = UNKNOWN_TIME, start, end, changed;
    if (b->configure.key) return &b->configure;
    stamp = absolute(b->key, CONFIGURE_STAMP);
    made = absolute(b->dir, "build.ninja");
    /* a stamp later than build.ninja is from a configure that failed */
    if (file_times(stamp, &start, &changed) && file_times(made, &end, &changed) && start <= end) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%lld %lld", (long long)start, (long long)end);
        id = sb_take(&sb);
        t = start;
    }
    free(made);
    set_run(g, &b->configure, stamp, id, t);
    return &b->configure;
}

/* Does the edge make a static library of its explicit inputs, all of them objects, with ar? */
static bool is_library(const Edge *e, const char *command)
{
    if (e->nout != 1 || !e->nexplicit || !util_endswith(e->out[0]->path, ".a") ||
        !(strstr(command, "ar.exe qc ") || strstr(command, "ar qc ")))
        return false;
    for (size_t i = 0; i < e->nexplicit; i++)
        if (!util_endswith(e->in[i]->path, ".obj") && !util_endswith(e->in[i]->path, ".o")) return false;
    return true;
}

/* Reads the build that the edge's command runs with `cmake --build FOLDER`, if it does. */
static bool find_nested(BuildGraph *g, Edge *e, const char *command)
{
    static const char FLAG[] = " --build ";
    const char *p = strstr(command, FLAG);
    char *path, *dir, *key;
    if (!p) return true;
    p += sizeof FLAG - 1;
    path = *p == '"' ? util_xstrndup(p + 1, strcspn(p + 1, "\"")) : util_xstrndup(p, strcspn(p, " \""));
    dir = absolute(e->build->dir, path);
    key = lower(dir);
    if (inside(key, g->main->key))
        e->nested = open_build(g, dir);
    else
        fail(g, "the build of %s runs another in %s, outside its folder", e->out[0]->path, dir);
    free(path);
    free(dir);
    free(key);
    return e->nested != NULL;
}

/* Is the program that a compile starts the compiler through ccache, with nothing but settings after it (NAME=VALUE)?
 * ccache gives an object only for the same compiler, options, source, headers and list of header names (ports/port/cmake/ccache.cmake),
 * and ninja the names of the headers it was made from. */
static bool is_ccache(const char *launcher)
{
    size_t n = launcher[0] == '"' ? strcspn(launcher + 1, "\"") + 1 : strcspn(launcher, " ");
    char *program = util_xstrndup(launcher + (launcher[0] == '"'), n - (launcher[0] == '"')), *base = lower(program);
    const char *name = base, *p = launcher + n + (launcher[0] == '"' && launcher[n] == '"');
    bool ok;
    for (const char *q = base; *q; q++)
        if (*q == '/' || *q == '\\') name = q + 1;
    ok = strcmp(name, "ccache") == 0 || strcmp(name, "ccache.exe") == 0;
    while (ok && *(p += strspn(p, " "))) {
        size_t word = strcspn(p, " "), key = strcspn(p, "= ");
        ok = key > 0 && key < word;
        p += word;
    }
    free(program);
    free(base);
    return ok;
}

/* What does not change from walk to walk: refuses what is not understood, finds the nested build, the time and the
 * options. */
static bool prepare(BuildGraph *g, Edge *e)
{
    bool deps, depfile, dyndep, check;
    char *command, *blank = NULL, *rsp = NULL, *id, *text, *launcher = NULL;
    StrBuf sb;
    bool ok;
    if (e->prepared) return true;
    if (!edge_flag(g, e, "deps", &deps) || !edge_flag(g, e, "depfile", &depfile) || !edge_flag(g, e, "dyndep", &dyndep) ||
        !edge_flag(g, e, "CODE_CHECK", &check) || !(launcher = edge_var(g, e, "LAUNCHER", false)))
        return false;
    if (dyndep || (depfile && !deps)) {
        free(launcher);
        if (dyndep) return fail(g, "%s has inputs that are found during the build (dyndep)", e->out[0]->path);
        return fail(g, "%s has a depfile that ninja keeps no record of", e->out[0]->path);
    }
    if (deps && (check || (*launcher && !is_ccache(launcher)))) {
        free(launcher);
        return fail(g, "%s is compiled through another program", e->out[0]->path);
    }
    command = edge_var(g, e, "command", false);
    ok = command && find_nested(g, e, command);
    if (ok) {
        blank = edge_var(g, e, "command", true);
        /* ccache is no part of what the object is made from: the compiler and its options are the text behind it */
        if (deps && blank) {
            size_t n = strlen(launcher);
            if (strncmp(command, launcher, n) == 0) memmove(command, command + n, strlen(command + n) + 1);
            if (strncmp(blank, launcher, n) == 0) memmove(blank, blank + n, strlen(blank + n) + 1);
        }
        rsp = edge_var(g, e, "rspfile_content", true);
        ok = blank && rsp;
    }
    if (ok) {
        const char *version = deps ? compiler_version(g, command) : "";
        ok = version != NULL;
        sb_init(&sb);
        /* a compile by its source, because the name of its object can hold the checkout's path */
        id = normalised(g, deps && e->nexplicit ? e->in[0]->path : e->out[0]->path);
        sb_printf(&sb, "%s\n%s\n%s\n", e->rule->name, id, version ? version : "");
        text = normalised(g, blank);
        sb_printf(&sb, "%s\n", text);
        free(text);
        text = normalised(g, rsp);
        sb_printf(&sb, "%s\n", text);
        free(text);
        free(id);
        e->options = sb_take(&sb);
        e->library = !e->nested && !deps && is_library(e, command);
    }
    free(launcher);
    free(command);
    free(blank);
    free(rsp);
    if (ok) find_run(g, e);
    e->prepared = ok;
    return ok;
}

/* The file's hash and time, read once. */
static const FileInfo *file_info(BuildGraph *g, const Node *n)
{
    SmapVal v;
    FileInfo *f;
    int64_t w0 = 0, c0 = 0, w1 = 0, c1 = 0;
    if (smap_get(&g->files, n->key, &v)) return v.p;
    f = util_xcalloc(1, sizeof *f);
    f->ok = file_times(n->path, &w0, &c0) && code_hash_file(n->path, code_hash_kind_of(n->path), f->hex) &&
            file_times(n->path, &w1, &c1);
    if (!f->ok) {
        memset(f->hex, '0', 64);
        f->hex[64] = '\0';
    }
    f->steady = f->ok && w0 == w1 && c0 == c1;
    f->written = w0;
    f->time = w0 > c0 ? w0 : c0;
    smap_set(&g->files, n->key, smap_val_p(f));
    return f;
}

/* What the facts file says that this very run read of a file. */
static Told told(const BuildGraph *g, const Run *run, const Node *n, const FileInfo *f)
{
    const OldRun *old = run->old;
    SmapVal v;
    size_t lo = 0, hi = old ? old->n : 0, first;
    if (!old || !smap_get(&g->old_files, n->key, &v)) return TOLD_NOTHING;
    first = (size_t)v.i; /* the lines of a file follow each other */
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (old->v[mid] < first) lo = mid + 1;
        else hi = mid;
    }
    if (lo < old->n) {
        const char *line = g->old_contents.v[old->v[lo]];
        size_t len = strlen(n->key);
        if (strncmp(line, n->key, len) == 0 && line[len] == '\t') return strcmp(line + len + 1, f->hex) == 0 ? TOLD_SAME : TOLD_OTHER;
    }
    return TOLD_NOTHING;
}

/* A file that no command makes, read by a run; NULL for an order-only input: ninja does not run a command again for one,
 * so its time says nothing. */
static bool add_file(BuildGraph *g, Build *b, Node *n, Run *run)
{
    const FileInfo *f;
    Listed *l;
    SmapVal v;
    const char *rel;
    Told what;
    bool sure;
    if (inside(n->key, g->main->key)) {
        if (b->generator || strcmp(n->key, g->main->key) == 0) return true; /* made by the configure, or the folder */
        return fail(g, "nothing says what %s was made from", n->path);
    }
    if (!inside(n->key, g->root_key) || strcmp(n->key, g->root_key) == 0) return true;
    rel = n->key + strlen(g->root_key) + 1;
    if (strcmp(rel, VERSION_FILE) == 0 || strncmp(rel, BORROWED, sizeof BORROWED - 1) == 0) return true;
    if (strpbrk(n->path, "\t\n")) return fail(g, "a file name with a tab: %s", n->path);
    f = file_info(g, n);
    if (smap_get(&g->listed, n->key, &v)) {
        l = v.p;
        if (strcmp(n->path, l->node->path) < 0) l->node = n; /* two spellings of one name: always the same one */
    } else {
        l = util_xcalloc(1, sizeof *l);
        l->node = n;
        l->spare = g->spare;
        smap_set(&g->listed, n->key, smap_val_p(l));
    }
    /* A change time alone says that something happened to the file or its name, not what: its content may be the one the
     * run read, or an older one put in its place. And CopyFile gives the copy both times of the original: such a one
     * shows only by a content that the run is known not to have read, or by a change seen before it. */
    what = run ? told(g, run, n, f) : TOLD_NOTHING;
    sure = f->steady && (!run || (what == TOLD_SAME ? f->written : what == TOLD_NOTHING ? f->time : INT64_MAX) < run->time);
    if (!sure) l->unsure = true;
    if (run && run->id && !run->closed && f->steady && what == TOLD_NOTHING) {
        Fact fact = {n->key, sure ? f->hex : UNKNOWN_CONTENT};
        VEC_PUSH(&run->facts, fact);
    }
    return true;
}

static void take_edge(BuildGraph *g, Edge *e)
{
    if (e->walked == g->walk) return;
    e->walked = g->walk;
    VEC_PUSH(&g->todo, e);
    if (e->partly != g->walk) VEC_PUSH(&g->taken, e);
}

/* What stands in the place of an input: itself, or for a phony name what it stands for. run: see add_file. */
static bool feed(BuildGraph *g, Build *b, Node *n, Run *run, size_t reader)
{
    Edge *e = n->edge;
    /* CMake writes a phony line without inputs for each file it read, so that a missing one is no error */
    if (!e || (!e->rule && e->nall == 0 && !inside(n->key, g->main->key))) return add_file(g, b, n, run);
    if (e->rule) {
        if (!prepare(g, e)) return false;
        take_edge(g, e);
        if (e->nested) {
            SmapVal v;
            if (smap_get(&e->nested->nodes, n->key, &v) && ((Node *)v.p)->edge) {
                e->nested_reached = g->walk;
                return feed(g, e->nested, v.p, NULL, 0);
            }
        }
        return true;
    }
    if (!run) {
        if (e->phony_ordered == g->walk) return true;
        e->phony_ordered = g->walk;
    } else {
        if (e->phony_reader == reader) return true;
        e->phony_reader = reader;
    }
    for (size_t i = 0; i < e->nall; i++)
        if (!feed(g, b, e->in[i], i < e->nin ? run : NULL, reader)) return false;
    return true;
}

/* A resource script: windres tells ninja nothing about what it read, so the files the script names are inputs here. */
static bool feed_resource_script(BuildGraph *g, Build *b, const char *path, Run *run, size_t reader, int depth)
{
    char *text = read_text(path), *folder = util_xstrdup(path), *slash = strrchr(folder, '/');
    bool ok = text != NULL && depth < 8;
    if (!ok) fail(g, "%s cannot be read", path);
    if (slash) *slash = '\0';
    for (char *line = text; ok && line && *line;) {
        char *next = strchr(line, '\n'), *p = line + strspn(line, " \t"), *open, *close;
        bool include;
        if (next) *next++ = '\0';
        include = *p == '#';
        line = next;
        if (strncmp(p, "VALUE", 5) == 0 || strncmp(p, "BLOCK", 5) == 0 || (include && !strstr(p, "include"))) continue;
        open = strchr(p, '"');
        close = open ? strchr(open + 1, '"') : NULL;
        if (close) {
            char *name, *full;
            int64_t w, c;
            *close = '\0';
            name = util_replace(open + 1, "\\\\", "/");
            full = absolute(folder, name);
            if (file_times(full, &w, &c)) {
                ok = feed(g, b, node_of(b, full), run, reader) &&
                     (!include || feed_resource_script(g, b, full, run, reader, depth + 1));
            } else if (include || strchr(name, '.')) {
                ok = fail(g, "%s names \"%s\", which is not beside it", path, name);
            }
            free(name);
            free(full);
        }
    }
    free(folder);
    free(text);
    return ok;
}

/* The headers of a compile, from ninja's record. */
static bool feed_deps(BuildGraph *g, Edge *e, size_t reader)
{
    for (size_t i = 0; i < e->nout; i++) {
        const Node *out = e->out[i];
        const DepsRec *r;
        SmapVal v;
        int64_t written, changed;
        if (!smap_get(&e->build->deps, out->key, &v)) {
            if (i > 0) continue; /* ninja keeps one record for an edge, under its first output */
            return fail(g, "ninja has no record of what %s was compiled from", out->path);
        }
        r = v.p;
        if (!file_times(out->path, &written, &changed)) return fail(g, "%s is missing", out->path);
        if (written != r->mtime) return fail(g, "ninja's record of what %s was compiled from is of another build of it", out->path);
        for (size_t k = 0; k < r->n; k++)
            if (!feed(g, e->build, e->build->deps_nodes.v[u32(r->ids + 4 * k)], &e->run, reader)) return false;
        if (r->n == 0) {
            const char *src = e->nexplicit ? e->in[0]->path : "";
            if (!util_endswith(src, ".rc")) return fail(g, "ninja's record of what %s was compiled from is empty", out->path);
            if (!feed_resource_script(g, e->build, src, &e->run, reader, 0)) return false;
        }
    }
    return true;
}

/* ---- the members of a static library ---- */

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* The next place after p where the map names this library, alone on its line but for a word before (mark '\n') or with a
 * member (mark '('); NULL when there is none. The map writes the path as the command line had it, so its last part is
 * what counts: another library of that name can only add members. */
static const char *next_mention(const char *text, const char *p, const char *name, char mark)
{
    size_t n = strlen(name);
    while ((p = strstr(p, name)) != NULL) {
        bool starts = p == text || strchr("/\\ \t\n", p[-1]) != NULL;
        p += n;
        if (starts && *p == mark) return p;
    }
    return NULL;
}

static bool map_loads(const char *text, const char *name)
{
    for (const char *p = text; (p = next_mention(text, p, name, '\n')) != NULL;) {
        const char *line = p - 1;
        while (line > text && line[-1] != '\n') line--;
        if (strncmp(line, "LOAD ", 5) == 0) return true;
    }
    return false;
}

/* The one map file that the command asks the linker for; NULL when none or several. */
static char *map_path(const Edge *e, const char *command)
{
    static const char FLAG[] = "-Map=";
    const char *p = strstr(command, FLAG), *start;
    char *name, *path;
    if (!p || strstr(p + 1, FLAG)) return NULL;
    for (start = p; start > command && start[-1] != ' ' && start[-1] != '"';) start--;
    p += sizeof FLAG - 1;
    name = util_xstrndup(p, strcspn(p, start > command && start[-1] == '"' ? "\"" : " \","));
    path = absolute(e->build->dir, name);
    free(name);
    return path;
}

/* The text of the map that the last run of this link wrote; NULL when there is none or it cannot be relied on. */
static char *read_map(BuildGraph *g, const Edge *e)
{
    static const char TITLE[] = "Archive member included ";
    char *command = edge_var(g, e, "command", false), *rsp = edge_var(g, e, "rspfile_content", false);
    char *path = command ? map_path(e, command) : NULL, *text = NULL, *output;
    int64_t written, changed;
    bool ok = path && rsp && e->run.id;
    SmapVal v;
    /* link-time optimisation makes other objects of the members; --whole-archive takes them all without saying so */
    ok = ok && !strstr(command, "-flto") && !strstr(rsp, "-flto") && !strstr(command, "whole-archive") &&
         !strstr(rsp, "whole-archive");
    /* written during this very run: another one may have taken other members */
    ok = ok && smap_get(&e->build->log, e->out[0]->key, &v) && file_times(path, &written, &changed);
    if (ok) {
        const LogRec *r = v.p;
        ok = written >= e->run.time && written <= r->mtime + (r->end - r->start + 2000) * TICKS_PER_MS;
    }
    if (ok) text = read_text(path);
    if (text) {
        /* the list of members comes first and the name of the program last */
        const char *head = text + strspn(text, "\n"), *end = strstr(text, "\nOUTPUT(");
        output = util_xcalloc(strlen(e->out[0]->path) + 2, 1);
        sprintf(output, "%s ", base_name(e->out[0]->path));
        ok = strncmp(head, TITLE, sizeof TITLE - 1) == 0 && end && !strstr(end + 1, "\nOUTPUT(") &&
             !strstr(text, ".ltrans") && !strstr(text, ".lto.");
        if (ok) {
            const char *name = strstr(end, output);
            ok = name && !memchr(end + 1, '\n', (size_t)(name - end - 1)) && strchr("(/\\", name[-1]) != NULL;
        }
        free(output);
        if (!ok) {
            free(text);
            text = NULL;
        }
    }
    free(command);
    free(rsp);
    free(path);
    return text;
}

/* What the map says that the link took from the library. False when it cannot be told. */
static bool find_members(const char *map, const Edge *lib, Members *out)
{
    const char *name = base_name(lib->out[0]->path);
    bool ok = map_loads(map, name);
    char head[8] = "";
    wchar_t *w = wide(lib->out[0]->path, CP_UTF8);
    FILE *f = _wfopen(w, L"rb");
    free(w);
    /* a thin library holds paths, and the map then names the objects without it */
    ok = f && fread(head, 1, sizeof head, f) == sizeof head && memcmp(head, "!<arch>\n", sizeof head) == 0 && ok;
    if (f) fclose(f);
    for (const char *p = map; ok && (p = next_mention(map, p, name, '(')) != NULL;) {
        size_t n = strcspn(++p, ")\n"), found = 0;
        Node *object = NULL;
        bool had = false;
        for (size_t i = 0; i < out->objects.n && !had; i++) {
            const char *base = base_name(out->objects.v[i]->path);
            had = strlen(base) == n && memcmp(base, p, n) == 0;
        }
        if (had) continue;
        for (size_t i = 0; i < lib->nexplicit; i++) {
            const char *base = base_name(lib->in[i]->path);
            if (strlen(base) != n || memcmp(base, p, n) != 0) continue;
            object = lib->in[i];
            found++;
        }
        ok = found == 1; /* none: not a member that this build put there; two: one name for both */
        if (ok) VEC_PUSH(&out->objects, object);
    }
    return ok;
}

/* Once for each edge: the libraries among its inputs whose members its map tells. */
static bool prepare_members(BuildGraph *g, Edge *e)
{
    char *map = NULL;
    bool tried = false;
    if (e->map_read) return true;
    e->map_read = true;
    for (size_t i = 0; i < e->nin; i++) {
        Edge *lib = e->in[i]->edge;
        Members m = {0};
        bool known = false;
        if (!lib || !lib->rule || !util_endswith(e->in[i]->path, ".a")) continue;
        if (!prepare(g, lib)) return false;
        for (size_t k = 0; k < e->members.n; k++) known |= e->members.v[k].lib == lib;
        if (!lib->library || known) continue;
        if (!tried) map = read_map(g, e);
        tried = true;
        m.lib = lib;
        if (map && find_members(map, lib, &m)) VEC_PUSH(&e->members, m);
        else VEC_FREE(&m.objects);
    }
    free(map);
    return true;
}

/* The members that a link took from a library, in the place of the library. */
static bool feed_members(BuildGraph *g, const Members *m, size_t reader)
{
    Edge *lib = m->lib;
    if (lib->walked != g->walk && lib->partly != g->walk) {
        lib->partly = g->walk;
        VEC_PUSH(&g->taken, lib); /* the options it was made with count */
        VEC_PUSH(&g->partial, lib);
    }
    for (size_t i = 0; i < m->objects.n; i++)
        if (!feed(g, lib->build, m->objects.v[i], &lib->run, reader)) return false;
    for (size_t i = lib->nexplicit; i < lib->nall; i++) {
        const Edge *other = lib->in[i]->edge;
        if (i >= lib->nin && other && other->rule && util_endswith(lib->in[i]->path, ".a")) continue; /* see walk_edge */
        if (!feed(g, lib->build, lib->in[i], i < lib->nin ? &lib->run : NULL, reader)) return false;
    }
    return true;
}

static bool walk_edge(BuildGraph *g, Edge *e, size_t reader)
{
    bool deps;
    if (!prepare_members(g, e)) return false;
    for (size_t i = 0; i < e->nall; i++) {
        const Edge *made = e->in[i]->edge;
        const Members *m = NULL;
        for (size_t k = 0; k < e->members.n && !m; k++)
            if (e->members.v[k].lib == made) m = &e->members.v[k];
        if (m) {
            if (!feed_members(g, m, reader)) return false;
            continue;
        }
        /* a library that waits for another one holds nothing of it: ar reads the objects it is given */
        if (i >= e->nin && e->library && made && made->rule && util_endswith(e->in[i]->path, ".a")) continue;
        if (!feed(g, e->build, e->in[i], i < e->nin ? &e->run : NULL, reader)) return false;
    }
    if (!edge_flag(g, e, "deps", &deps) || (deps && !feed_deps(g, e, reader))) return false;
    e->run.closed = true;
    return true;
}

static int by_text(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int by_path(const void *a, const void *b)
{
    return strcmp(((const BuildInput *)a)->path, ((const BuildInput *)b)->path);
}

/* The first n edges taken. */
static void hash_options(const BuildGraph *g, size_t n, char hex[65])
{
    char **v = util_xcalloc(n + 1, sizeof *v);
    unsigned char digest[32];
    Sha256 c;
    for (size_t i = 0; i < n; i++) v[i] = g->taken.v[i]->options;
    qsort(v, n, sizeof *v, by_text);
    sha256_init(&c);
    for (size_t i = 0; i < n; i++) sha256_update(&c, v[i], strlen(v[i]) + 1);
    sha256_final(&c, digest);
    sha256_hex(digest, hex);
    free(v);
}

/* Walks the edges that are to do, and the files that the configure of each build reached was made from. */
static bool walk_all(BuildGraph *g)
{
    static size_t reader; /* a new number for each edge walked, never 0 */
    size_t next = 0;
    while (next < g->todo.n) {
        while (next < g->todo.n)
            if (!walk_edge(g, g->todo.v[next++], ++reader)) return false;
        /* a build inside this one that something waits for without saying for which of its files: all of them */
        for (size_t i = 0; i < g->taken.n; i++) {
            Edge *e = g->taken.v[i];
            if (!e->nested || e->nested_reached == g->walk) continue;
            for (size_t k = 0; k < e->nout; k++)
                if (!feed(g, e->build, e->out[k], NULL, 0)) return false;
            if (e->nested_reached != g->walk) return fail(g, "what the build in %s makes is not known", e->nested->dir);
        }
    }
    g->todo.n = 0;
    for (size_t i = 0; i < g->builds.n; i++) {
        Build *b = g->builds.v[i];
        bool reached = false;
        for (size_t k = 0; k < g->taken.n && !reached; k++) reached = g->taken.v[k]->build == b;
        if (!reached || !b->generator) continue;
        for (size_t k = 0; k < b->generator->nall; k++)
            if (!inside(b->generator->in[k]->key, g->main->key) && !add_file(g, b, b->generator->in[k], configure_run(g, b)))
                return false;
        configure_run(g, b)->closed = true;
    }
    return true;
}

static bool walk(BuildGraph *g, const char *const *outputs, size_t noutputs, BuildInputs *out)
{
    size_t it = 0, ntaken;
    const char *key;
    SmapVal v;
    g->walk++;
    g->todo.n = g->taken.n = g->partial.n = 0;
    g->spare = false;
    clear_map(&g->listed);
    for (size_t i = 0; i < noutputs; i++) {
        Node *n = node_of(g->main, outputs[i]);
        if (!n->edge || !n->edge->rule) return fail(g, "the build in %s does not make %s", g->main->dir, outputs[i]);
        if (!feed(g, g->main, n, NULL, 0)) return false;
    }
    if (!walk_all(g)) return false;
    /* The other members of its libraries: an edit of one can make the next link take it, so they are named as well. */
    ntaken = g->taken.n;
    g->spare = true;
    for (size_t i = 0; i < g->partial.n; i++) take_edge(g, g->partial.v[i]);
    if (!walk_all(g)) return false;

    out->v = util_xcalloc(smap_len(&g->listed) + 1, sizeof *out->v);
    while (smap_next(&g->listed, &it, &key, &v)) {
        const Listed *l = v.p;
        BuildInput *in = &out->v[out->n++];
        in->path = util_xstrdup(l->node->path + strlen(g->root) + 1);
        in->unsure = l->unsure;
        in->spare = l->spare && !l->unsure;
        strcpy(in->hex, file_info(g, l->node)->hex);
    }
    if (out->n == 0) return fail(g, "the build in %s reads no file of %s", g->main->dir, g->root);
    qsort(out->v, out->n, sizeof *out->v, by_path);

    out->programs = util_xcalloc(noutputs + 1, sizeof *out->programs);
    for (size_t i = 0; i < noutputs; i++) {
        const Node *n = node_of(g->main, outputs[i]);
        BuildInput *x = &out->programs[out->nprograms++];
        x->path = util_xstrdup(strrchr(n->path, '/') + 1);
        if (!code_hash_file(n->path, CODE_HASH_EXACT, x->hex)) return fail(g, "%s cannot be read", n->path);
    }
    qsort(out->programs, out->nprograms, sizeof *out->programs, by_path);
    hash_options(g, ntaken, out->options);
    return true;
}

/* ---- the facts ---- */

/* Writes a file, through a temporary one, only when its text changes. */
static bool write_text(const char *path, const StrBuf *text)
{
    size_t old_n = 0;
    char *old = read_bytes(path, &old_n);
    wchar_t *to, *tmp;
    HANDLE h;
    DWORD put = 0;
    bool ok = old && old_n == text->len && memcmp(old, text->s, old_n) == 0;
    free(old);
    if (ok) return true;
    to = wide(path, CP_UTF8);
    tmp = util_xmalloc((wcslen(to) + 5) * sizeof *tmp);
    wcscpy(tmp, to);
    wcscat(tmp, L".new");
    h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        ok = WriteFile(h, text->s, (DWORD)text->len, &put, NULL) && put == text->len;
        ok = CloseHandle(h) && ok && MoveFileExW(tmp, to, MOVEFILE_REPLACE_EXISTING);
        if (!ok) DeleteFileW(tmp);
    }
    free(tmp);
    free(to);
    return ok;
}

static void forget_facts(BuildGraph *g)
{
    size_t it = 0;
    const char *key;
    SmapVal v;
    while (smap_next(&g->old_runs, &it, &key, &v)) {
        OldRun *r = v.p;
        free(r->id);
        free(r->v);
    }
    clear_map(&g->old_runs);
    smap_free(&g->old_files);
    smap_init(&g->old_files);
    strlist_free(&g->old_contents);
}

/* "key<TAB>id<TAB>numbers", the numbers ascending and each that of an F line before. */
static bool read_old_run(BuildGraph *g, char *line)
{
    char *id = strchr(line, '\t'), *numbers = id ? strchr(id + 1, '\t') : NULL, *p;
    size_t n = 0;
    OldRun *r;
    if (!numbers || smap_get(&g->old_runs, line, NULL)) return false;
    *id++ = '\0';
    *numbers++ = '\0';
    for (p = numbers; *p; p++) n += *p == ' ';
    r = util_xcalloc(1, sizeof *r);
    r->id = util_xstrdup(id);
    r->v = util_xcalloc(n + 1, sizeof *r->v);
    smap_set(&g->old_runs, line, smap_val_p(r));
    for (p = numbers;; p++) {
        char *end;
        unsigned long x = strtoul(p, &end, 10);
        if (end == p || (*end && *end != ' ') || x >= g->old_contents.n || (r->n && x <= r->v[r->n - 1])) return false;
        r->v[r->n++] = (unsigned)x;
        p = end;
        if (!*p) return true;
    }
}

/* "file<TAB>hash", each after the one before. */
static bool read_old_content(BuildGraph *g, const char *line)
{
    const char *tab = strchr(line, '\t'), *last = g->old_contents.n ? g->old_contents.v[g->old_contents.n - 1] : "";
    char *key;
    if (!tab || strlen(tab + 1) != 64 || strcmp(last, line) >= 0) return false;
    key = util_xstrndup(line, (size_t)(tab - line));
    if (!smap_get(&g->old_files, key, NULL)) smap_set(&g->old_files, key, smap_val_i((int64_t)g->old_contents.n));
    free(key);
    strlist_push(&g->old_contents, line);
    return true;
}

/* Reads the facts file of the build; one that is missing or not whole says nothing. */
static void read_facts(BuildGraph *g, const char *dir)
{
    char *path = absolute(dir, RUNS_FILE), hex[65];
    size_t n = 0;
    char *text = read_bytes(path, &n), *end, *p;
    bool ok = text && n > sizeof RUNS_TITLE + 67 && strlen(text) == n && strncmp(text, RUNS_TITLE, sizeof RUNS_TITLE - 1) == 0;
    free(path);
    if (ok) {
        end = text + n - 67; /* "E<TAB>", the hash and the line's end */
        sha256_hex_of(text, (size_t)(end - text), hex);
        ok = end[-1] == '\n' && strncmp(end, "E\t", 2) == 0 && strncmp(end + 2, hex, 64) == 0 && end[66] == '\n';
        *end = '\0';
    }
    for (p = ok ? text + sizeof RUNS_TITLE - 1 : NULL; ok && *p;) {
        char *eol = strchr(p, '\n');
        *eol = '\0';
        ok = (strncmp(p, "F\t", 2) == 0 && read_old_content(g, p + 2)) || (strncmp(p, "R\t", 2) == 0 && read_old_run(g, p + 2));
        p = eol + 1;
    }
    if (!ok) forget_facts(g);
    free(text);
}

static int by_number(const void *a, const void *b)
{
    unsigned x = *(const unsigned *)a, y = *(const unsigned *)b;
    return (x > y) - (x < y);
}

/* The contents that a run is known to have read, as numbers of the lines so far: what was known of it and what was seen
 * now. What it read does not change any more. */
typedef VEC(unsigned) Numbers;

static void number_content(StrMap *contents, const char *line, Numbers *out)
{
    SmapVal v;
    if (!smap_get(contents, line, &v)) {
        v = smap_val_i((int64_t)smap_len(contents));
        smap_set(contents, line, v);
    }
    VEC_PUSH(out, (unsigned)v.i);
}

static Numbers contents_of(const BuildGraph *g, const Run *run, StrMap *contents)
{
    Numbers out = {0};
    for (size_t i = 0; run->id && i < run->facts.n; i++) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s\t%s", run->facts.v[i].key, run->facts.v[i].hex);
        number_content(contents, sb.s, &out);
        sb_free(&sb);
    }
    for (size_t i = 0; run->old && i < run->old->n; i++) number_content(contents, g->old_contents.v[run->old->v[i]], &out);
    return out;
}

bool build_graph_save(const BuildGraph *g)
{
    StrMap contents; /* a line: its number so far, then its place in the order */
    VEC(const Run *) runs = {0};
    Numbers *read;
    const char **lines, *key;
    unsigned *place;
    size_t it = 0, n = 0;
    SmapVal v;
    StrBuf sb;
    char hex[65], *path = absolute(g->main->dir, RUNS_FILE);
    bool ok;
    for (size_t i = 0; i < g->builds.n; i++) {
        const Build *b = g->builds.v[i];
        for (size_t k = 0; k < b->edges.n; k++) VEC_PUSH(&runs, &b->edges.v[k]->run);
        VEC_PUSH(&runs, &b->configure);
    }
    smap_init(&contents);
    read = util_xcalloc(runs.n + 1, sizeof *read);
    for (size_t i = 0; i < runs.n; i++) read[i] = contents_of(g, runs.v[i], &contents);
    lines = util_xcalloc(smap_len(&contents) + 1, sizeof *lines);
    place = util_xcalloc(smap_len(&contents) + 1, sizeof *place);
    while (smap_next(&contents, &it, &key, &v)) lines[n++] = key;
    qsort(lines, n, sizeof *lines, by_text);
    sb_init(&sb);
    sb_puts(&sb, RUNS_TITLE);
    for (size_t i = 0; i < n; i++) {
        smap_get(&contents, lines[i], &v);
        place[v.i] = (unsigned)i;
        sb_printf(&sb, "F\t%s\n", lines[i]);
    }
    for (size_t i = 0; i < runs.n; i++) {
        Numbers *r = &read[i];
        for (size_t k = 0; k < r->n; k++) r->v[k] = place[r->v[k]];
        if (r->n) {
            qsort(r->v, r->n, sizeof *r->v, by_number);
            sb_printf(&sb, "R\t%s\t%s\t%u", runs.v[i]->key, runs.v[i]->id, r->v[0]);
            for (size_t k = 1; k < r->n; k++)
                if (r->v[k] != r->v[k - 1]) sb_printf(&sb, " %u", r->v[k]);
            sb_putc(&sb, '\n');
        }
        VEC_FREE(r);
    }
    sha256_hex_of(sb.s, sb.len, hex);
    sb_printf(&sb, "E\t%s\n", hex);
    ok = write_text(path, &sb);
    sb_free(&sb);
    free(read);
    free(lines);
    free(place);
    VEC_FREE(&runs);
    smap_free(&contents);
    free(path);
    return ok;
}

/* ---- the calls ---- */

static void free_run(Run *run)
{
    free(run->key);
    free(run->id);
    VEC_FREE(&run->facts);
}

static void take_error(BuildGraph *g, char **err)
{
    if (err) *err = g->err ? g->err : util_xstrdup("unknown error");
    else free(g->err);
    g->err = NULL;
}

BuildGraph *build_graph_open(const char *root, const char *build_dir, char **err)
{
    BuildGraph *g = util_xcalloc(1, sizeof *g);
    char *dir = full_folder(build_dir), *key;
    g->root = full_folder(root);
    smap_init(&g->files);
    smap_init(&g->compilers);
    smap_init(&g->listed);
    smap_init(&g->old_files);
    smap_init(&g->old_runs);
    if (!g->root || !dir) {
        fail(g, "%s is no folder", g->root ? build_dir : root);
    } else {
        g->root_key = lower(g->root);
        key = lower(dir);
        /* inside it, so that the files and ninja's log get their times from one file system */
        if (!inside(key, g->root_key) || strcmp(key, g->root_key) == 0)
            fail(g, "the build folder %s is not inside %s", dir, g->root);
        else if ((g->main = open_build(g, dir)) != NULL)
            read_facts(g, dir);
        free(key);
    }
    free(dir);
    if (g->main) return g;
    take_error(g, err);
    build_graph_close(g);
    return NULL;
}

bool build_graph_collect(BuildGraph *g, const char *const *outputs, size_t noutputs, BuildInputs *out, char **err)
{
    memset(out, 0, sizeof *out);
    if (walk(g, outputs, noutputs, out)) return true;
    build_inputs_free(out);
    take_error(g, err);
    return false;
}

void build_graph_close(BuildGraph *g)
{
    if (!g) return;
    for (size_t i = 0; i < g->builds.n; i++) {
        Build *b = g->builds.v[i];
        size_t it = 0;
        const char *key;
        SmapVal v;
        while (smap_next(&b->nodes, &it, &key, &v)) {
            Node *n = v.p;
            free(n->path);
            free(n->key);
        }
        clear_map(&b->nodes);
        smap_free(&b->nodes);
        for (size_t k = 0; k < b->edges.n; k++) {
            Edge *e = b->edges.v[k];
            free_bindings(&e->vars);
            free(e->out);
            free(e->in);
            free(e->options);
            free_run(&e->run);
            for (size_t m = 0; m < e->members.n; m++) VEC_FREE(&e->members.v[m].objects);
            VEC_FREE(&e->members);
            free(e);
        }
        for (size_t k = 0; k < b->scopes.n; k++) {
            clear_map(&b->scopes.v[k]->vars);
            smap_free(&b->scopes.v[k]->vars);
            smap_free(&b->scopes.v[k]->rules);
            free(b->scopes.v[k]);
        }
        for (size_t k = 0; k < b->rules.n; k++) {
            free_bindings(&b->rules.v[k]->vars);
            free(b->rules.v[k]->name);
            free(b->rules.v[k]);
        }
        clear_map(&b->log);
        smap_free(&b->log);
        clear_map(&b->deps);
        smap_free(&b->deps);
        VEC_FREE(&b->edges);
        VEC_FREE(&b->scopes);
        VEC_FREE(&b->rules);
        VEC_FREE(&b->deps_nodes);
        free_run(&b->configure);
        free(b->deps_file);
        free(b->dir);
        free(b->key);
        free(b);
    }
    VEC_FREE(&g->builds);
    VEC_FREE(&g->todo);
    VEC_FREE(&g->taken);
    VEC_FREE(&g->partial);
    clear_map(&g->files);
    smap_free(&g->files);
    clear_map(&g->compilers);
    smap_free(&g->compilers);
    clear_map(&g->listed);
    smap_free(&g->listed);
    forget_facts(g);
    smap_free(&g->old_runs);
    smap_free(&g->old_files);
    free(g->root);
    free(g->root_key);
    free(g->err);
    free(g);
}

bool build_inputs_collect(const char *root, const char *build_dir, const char *output, BuildInputs *out, char **err)
{
    BuildGraph *g = build_graph_open(root, build_dir, err);
    bool ok;
    memset(out, 0, sizeof *out);
    if (!g) return false;
    ok = build_graph_collect(g, &output, 1, out, err);
    if (ok) build_graph_save(g);
    build_graph_close(g);
    return ok;
}

bool build_inputs_write(const char *path, const BuildInputs *in)
{
    StrBuf sb;
    bool ok;
    sb_init(&sb);
    sb_printf(&sb, "%s\nO\t%s\n", FIRST_LINE, in->options);
    if (in->patch_id[0]) sb_printf(&sb, "P\t%s\n", in->patch_id);
    for (size_t i = 0; i < in->nprograms; i++) sb_printf(&sb, "X\t%s\t%s\n", in->programs[i].hex, in->programs[i].path);
    for (size_t i = 0; i < in->n; i++)
        sb_printf(&sb, "%c\t%s\t%s\n", in->v[i].unsure ? 'U' : in->v[i].spare ? 'N' : 'I', in->v[i].hex, in->v[i].path);
    sb_printf(&sb, "E\t%zu\n", in->n);

    ok = write_text(path, &sb);
    sb_free(&sb);
    return ok;
}

/* The field up to the next tab or the end of the line; it moves *p past it. NULL when it is empty. */
static char *take_field(char **p)
{
    char *s = *p;
    size_t n = strcspn(s, "\t");
    *p = s + n;
    if (**p) *(*p)++ = '\0';
    return n ? s : NULL;
}

static bool is_hash(const char *s)
{
    return s && strlen(s) == 64 && strspn(s, "0123456789abcdef") == 64;
}

bool build_inputs_read(const char *path, BuildInputs *out, char **err)
{
    static const char ORDER[] = "OPXIE"; /* U and N stand where I does */
    size_t len = 0, line = 1;
    VEC(BuildInput) files = {0}, programs = {0};
    char *text = read_bytes(path, &len), *p = text;
    const char *why = NULL;
    size_t at = 0;
    bool closed = false;
    memset(out, 0, sizeof *out);
    if (!text)
        why = "it cannot be read";
    else if (strlen(text) != len || strncmp(text, FIRST_LINE "\n", sizeof FIRST_LINE) != 0)
        why = "its first line is not " FIRST_LINE;
    else
        p = text + sizeof FIRST_LINE;
    while (!why && *p) {
        char *eol = strchr(p, '\n'), *kind, *a, *b;
        const char *place;
        line++;
        if (!eol) {
            why = "it is cut off";
            break;
        }
        *eol = '\0';
        kind = take_field(&p);
        a = take_field(&p);
        b = take_field(&p);
        place = kind && strlen(kind) == 1 ? strchr(ORDER, *kind == 'U' || *kind == 'N' ? 'I' : *kind) : NULL;
        if (closed || !a || *p || !place || (size_t)(place - ORDER) < at) {
            why = "it holds a line that does not belong there";
        } else if (*kind == 'O' && !b && !out->options[0] && is_hash(a)) {
            strcpy(out->options, a);
        } else if (*kind == 'P' && !b && !out->patch_id[0] && strlen(a) < sizeof out->patch_id) {
            strcpy(out->patch_id, a);
        } else if (strchr("XIUN", *kind) && b && is_hash(a)) {
            BuildInput in = {0};
            const BuildInput *last = *kind == 'X' ? (programs.n ? &programs.v[programs.n - 1] : NULL)
                                                  : (files.n ? &files.v[files.n - 1] : NULL);
            if (last && strcmp(last->path, b) >= 0) {
                why = "its lines are not in order";
                break;
            }
            in.path = util_xstrdup(b);
            in.unsure = *kind == 'U';
            in.spare = *kind == 'N';
            strcpy(in.hex, a);
            if (*kind == 'X') VEC_PUSH(&programs, in);
            else VEC_PUSH(&files, in);
        } else if (*kind == 'E' && !b) {
            char want[32];
            snprintf(want, sizeof want, "%zu", files.n);
            closed = strcmp(a, want) == 0;
            if (!closed) why = "its last line counts another number of files";
        } else {
            why = "it holds a line that is not whole";
        }
        if (place) at = (size_t)(place - ORDER);
        p = eol + 1;
    }
    if (!why && !closed) why = "it is cut off";
    if (!why && (!out->options[0] || !programs.n || !files.n)) why = "it names no options, program or file";
    free(text);
    out->v = files.v;
    out->n = files.n;
    out->programs = programs.v;
    out->nprograms = programs.n;
    if (!why) return true;
    build_inputs_free(out);
    if (err) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s, line %zu: %s", path, line, why);
        *err = sb_take(&sb);
    }
    return false;
}

void build_inputs_free(BuildInputs *in)
{
    for (size_t i = 0; i < in->n; i++) free(in->v[i].path);
    for (size_t i = 0; i < in->nprograms; i++) free(in->programs[i].path);
    free(in->v);
    free(in->programs);
    memset(in, 0, sizeof *in);
}
