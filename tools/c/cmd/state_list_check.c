/* state_list_check: checks GekkoNet's state list (ports/port/naomi/state_min.c and state_mod.c) against the names of
 * the build (ports/build/gen/dc/state_syms.txt, made by the port build's state-names step).
 *
 *   state_list_check [--root DIR] [--syms FILE] [--max-unlisted BYTES]
 *
 * It prints the 20 largest bss variables that no line names ("unlisted": the small state keeps each of them in every
 * saved state and leaves it out of the peers' checksum, naomi_state.c min_read), and fails (exit 1) when
 *   - a line of state_mod.c names nothing in the build (a renamed or deleted variable), or names a variable
 *     state_min.c already names, or is a second line for the same variable, or is neither `mod skip` nor `mod sum`;
 *   - the unlisted bss passes BYTES (default MAX_UNLISTED): a new static buffer or table in src/ is then in every saved
 *     state and nobody has said whether it is game state (add `mod sum`) or scratch (`mod skip`); or the sum of the
 *     two is the state's size and the room under naomi_state.c's cap shrinks with it.
 * A variable's id is the FNV-1a 32 of "KIND:MODULE:NAME#RANK" (port/tools/state_syms.py), the text of a `mod` line.
 * The port's install step runs it (ports/CMakeLists.txt). It reads the two C files' string literals as text, so they
 * keep one line to a string and a line in each literal. Not a unit test: it checks the build in front of it. */
#include <direct.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mod_version.h"
#include "util.h"

/* the unlisted bss the build has when this was written (bytes), with some room; the select screen's buffer (2.88 MB) is
 * skipped in state_mod.c (F60) */
#define MAX_UNLISTED 300000u

typedef struct {
    uint32_t id, size;
    bool bss, named;
    char *text;
} Sym;

typedef VEC(Sym) SymVec;

static uint32_t fnv(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    return h;
}

static Sym *find(SymVec *v, uint32_t id)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].id == id) return &v->v[i];
    return NULL;
}

/* the lines of a C file's string literal `NAME[] = ...;`: each line is one "..." literal that ends in \n; comments
 * between the lines are skipped and the first line of code after them ends the literal */
static StrList literal_lines(const char *path, const char *name)
{
    StrList out = {0};
    char *text = util_read_text(path), *p;
    bool comment = false;
    if (!text) util_die("state_list_check: cannot read %s", path);
    p = strstr(text, name);
    if (!p || !(p = strchr(p, '='))) util_die("state_list_check: %s has no %s", path, name);
    for (p = strchr(p, '\n'); p && *p;) {
        char *eol = strchr(p + 1, '\n'), *q = p + 1;
        bool opens, closes;
        if (eol) *eol = 0;
        while (*q == ' ' || *q == '\t') q++;
        opens = strstr(q, "/*") != NULL;
        closes = strstr(q, "*/") != NULL;
        if (comment || (opens && *q == '/')) {
            comment = opens && !closes ? true : closes ? false : comment;
        } else if (*q == '"') {
            char *w = q + 1, *start = q + 1;
            for (q++; *q && *q != '"' && !(*q == '\\' && q[1] == 'n'); q++) *w++ = *q;
            *w = 0;
            if (w > start) strlist_push(&out, start);
        } else if (*q != 0) {
            break; /* code: the literal is over */
        }
        if (!eol) break;
        *eol = '\n';
        p = eol;
    }
    free(text);
    return out;
}

static int by_size(const void *a, const void *b)
{
    const Sym *x = *(const Sym *const *)a, *y = *(const Sym *const *)b;
    return x->size < y->size ? 1 : x->size > y->size ? -1 : 0;
}

int main(int argc, char **argv)
{
    const char *root_arg = NULL, *syms_arg = NULL;
    uint32_t most = MAX_UNLISTED;
    char *root, *syms_path, *min_path, *mod_path, *syms_text, *p;
    SymVec syms = {0};
    StrList min, mod;
    int bad = 0;
    uint64_t unlisted = 0;
    Sym **order;
    size_t k, nunlisted = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) root_arg = argv[++i];
        else if (strcmp(argv[i], "--syms") == 0 && i + 1 < argc) syms_arg = argv[++i];
        else if (strcmp(argv[i], "--max-unlisted") == 0 && i + 1 < argc) most = (uint32_t)strtoul(argv[++i], NULL, 10);
        else {
            fputs("usage: state_list_check [--root DIR] [--syms FILE] [--max-unlisted BYTES]\n", stderr);
            return 1;
        }
    }
    if (root_arg) {
        root = util_xstrdup(root_arg);
    } else {
        char *cwd = _getcwd(NULL, 0);
        root = cwd ? mod_version_find_root(cwd) : NULL;
        free(cwd);
        if (!root) util_die("state_list_check: no repository root above the current directory (use --root)");
    }
    syms_path = syms_arg ? util_xstrdup(syms_arg) : util_path_join(root, "ports/build/gen/dc/state_syms.txt");
    min_path = util_path_join(root, "ports/port/naomi/state_min.c");
    mod_path = util_path_join(root, "ports/port/naomi/state_mod.c");

    syms_text = util_read_text(syms_path);
    if (!syms_text) util_die("state_list_check: cannot read %s (build the port first)", syms_path);
    for (p = syms_text; *p;) {
        char *eol = strchr(p, '\n');
        unsigned id, off, size;
        char kind, name[400];
        if (eol) *eol = 0;
        if (sscanf(p, "%x %c %x %x %399s", &id, &kind, &off, &size, name) == 5) {
            Sym s;
            s.id = id, s.size = size, s.bss = kind == 'b', s.named = false;
            s.text = util_xmalloc(strlen(name) + 3);
            sprintf(s.text, "%c:%s", kind, name);
            VEC_PUSH(&syms, s);
        }
        if (!eol) break;
        p = eol + 1;
    }
    free(syms_text);
    if (syms.n == 0) util_die("state_list_check: %s holds no names", syms_path);

    /* what state_min.c names: `sym ID ...`, `nosum sym ID ...`, `skip sym ID` */
    min = literal_lines(min_path, "state_min_text");
    for (size_t i = 0; i < min.n; i++) {
        const char *l = min.v[i];
        unsigned id;
        Sym *s;
        if (strncmp(l, "nosum ", 6) == 0) l += 6;
        if (strncmp(l, "skip ", 5) == 0) l += 5;
        if (strncmp(l, "sym ", 4) == 0 && sscanf(l + 4, "%x", &id) == 1 && (s = find(&syms, id)) != NULL) s->named = true;
    }

    /* the supplement */
    mod = literal_lines(mod_path, "state_mod_text");
    for (size_t i = 0; i < mod.n; i++) {
        const char *l = mod.v[i], *name;
        Sym *s;
        if (strncmp(l, "mod skip ", 9) == 0) name = l + 9;
        else if (strncmp(l, "mod sum ", 8) == 0) name = l + 8;
        else {
            printf("FAIL: state_mod.c line %zu is neither `mod skip` nor `mod sum`: %s\n", i + 1, l);
            bad = 1;
            continue;
        }
        s = find(&syms, fnv(name));
        if (!s) {
            printf("FAIL: state_mod.c names nothing in this build (renamed or deleted?): %s\n", l);
            bad = 1;
        } else if (s->named) {
            printf("FAIL: state_mod.c names a variable that state_min.c or an earlier line already names: %s\n", l);
            bad = 1;
        } else {
            s->named = true;
        }
    }

    /* the bss nobody names */
    order = util_xmalloc(syms.n * sizeof *order);
    for (size_t i = 0; i < syms.n; i++)
        if (syms.v[i].bss && !syms.v[i].named) {
            order[nunlisted++] = &syms.v[i];
            unlisted += syms.v[i].size;
        }
    qsort(order, nunlisted, sizeof *order, by_size);
    printf("unlisted bss: %zu variables, %llu bytes; the largest:\n", nunlisted, (unsigned long long)unlisted);
    for (k = 0; k < nunlisted && k < 20; k++) printf("  %8u  %s\n", order[k]->size, order[k]->text);
    if (unlisted > most) {
        printf("FAIL: the unlisted bss is %llu bytes, more than the %u this check allows: say what the new variable is "
               "in state_mod.c (mod sum if play decides it, mod skip if the game rewrites it in full before it reads it)\n",
               (unsigned long long)unlisted, most);
        bad = 1;
    }
    printf("state_list_check: %s (%zu names in the build, %zu list lines, %zu supplement lines)\n", bad ? "FAIL" : "ok",
           syms.n, min.n, mod.n);
    return bad ? 1 : 0;
}
