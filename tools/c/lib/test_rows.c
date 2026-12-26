/* test_rows: see test_rows.h. */
#include "test_rows.h"

#include <string.h>

#include "test_files.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

static const char *const FIELDS[] = {"tag", "character", "move", "status", "startup", "active", "active hits", "recovery",
                                     "on hit", "on block", "note", "in the air", "lying down"};

bool test_rows_read(const char *path, bool *none, MeasureResults *out, char **err)
{
    TestFilesState state = test_files_state(path);
    char *text = NULL;
    StrList lines = {0};
    bool ok;
    memset(out, 0, sizeof *out);
    if (none) *none = state == TEST_FILES_NONE;
    if (none && *none) return true;
    text = test_files_read_text(path);
    ok = text != NULL;
    if (ok) lines = util_py_splitlines(text, false);
    ok = ok && lines.n && strcmp(lines.v[0], GEN_RES_MAGIC) == 0;
    for (size_t i = 1; ok && i < lines.n; i++) /* the library's reader ends the program on such a line */
        if (util_startswith(lines.v[i], "RES\t"))
            ok = strspn(lines.v[i] + 4, "0123456789abcdefABCDEF") == 2 && lines.v[i][6] == '\t' && lines.v[i][7];
    if (ok) *out = measure_parse_results(text);
    else *err = test_files_format("%s %s", path, text ? "is no file of measured rows" : "cannot be read");
    strlist_free(&lines);
    free(text);
    return ok;
}

/* The move ids of the character's jobs. */
static bool jobs_of(int id, const char *root, StrList *moves, char **err)
{
    char *path = test_files_format("%s/tools/movelist_measure_jobs/char_%02x.txt", root, (unsigned)id), *text = test_files_read_text(path);
    StrList lines = util_py_splitlines(text ? text : "", false);
    int64_t now = -1;
    for (size_t i = 0; i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        if (strcmp(f.v[0], "CHAR") == 0 && (f.n < 2 || !util_py_int(f.v[1], 16, &now))) now = -1;
        if (strcmp(f.v[0], "JOB") == 0 && f.n > 1 && now == id) strlist_push(moves, f.v[1]);
        strlist_free(&f);
    }
    if (!moves->n && err) *err = test_files_format("%s cannot be read, or has no job of the character", path);
    strlist_free(&lines);
    free(text);
    free(path);
    return moves->n > 0;
}

size_t test_rows_jobs(int id, const char *root)
{
    StrList moves = {0};
    size_t n;
    jobs_of(id, root, &moves, NULL);
    n = moves.n;
    strlist_free(&moves);
    return n;
}

static const MeasureResult *find(const MeasureResults *rows, int64_t id, const char *move)
{
    for (size_t i = 0; i < rows->n; i++)
        if (rows->v[i].char_id == id && strcmp(rows->v[i].move_id, move) == 0) return &rows->v[i];
    return NULL;
}

char *test_rows_problem(const MeasureResults *rows, int id, const char *root)
{
    StrList moves = {0};
    char *why = NULL;
    if (!jobs_of(id, root, &moves, &why)) return why;
    for (size_t i = 0; i < rows->n && !why; i++) {
        if (rows->v[i].char_id != id)
            why = test_files_format("it wrote a row of another character (%02x)", (unsigned)rows->v[i].char_id);
        else if (strstr(rows->v[i].line, "\tUNSELECTABLE\t"))
            why = test_files_format("a fighter could not be brought into the match (%s is UNSELECTABLE)", rows->v[i].move_id);
    }
    for (size_t i = 0; i < moves.n && !why; i++)
        if (!find(rows, id, moves.v[i]))
            why = test_files_format("it wrote %zu rows for %zu jobs: none for %s", rows->n, moves.n, moves.v[i]);
    if (!why && rows->n != moves.n) why = test_files_format("it wrote %zu rows for %zu jobs", rows->n, moves.n);
    strlist_free(&moves);
    return why;
}

/* What differs between two rows of one move, or NULL. A field that an older row does not have counts as empty. */
static char *row_diff(const MeasureResult *a, const MeasureResult *b, const char *old)
{
    StrList x = util_py_split(a->line, "\t"), y = util_py_split(b->line, "\t");
    StrBuf sb;
    size_t n = x.n > y.n ? x.n : y.n;
    sb_init(&sb);
    for (size_t i = 0; i < n || i < N(FIELDS); i++) {
        const char *p = i < x.n ? x.v[i] : "", *q = i < y.n ? y.v[i] : "";
        if (strcmp(p, q) == 0) continue;
        sb_printf(&sb, "%s%s \"%s\", %s \"%s\"", sb.len ? "; " : "", i < N(FIELDS) ? FIELDS[i] : "a further field", q, old, p);
    }
    strlist_free(&x);
    strlist_free(&y);
    if (sb.len) return sb_take(&sb);
    sb_free(&sb);
    return NULL;
}

StrList test_rows_diff(const MeasureResults *before, const MeasureResults *now, const char *old)
{
    StrList l = {0};
    for (size_t i = 0; i < now->n; i++) {
        const MeasureResult *b = &now->v[i], *a = find(before, b->char_id, b->move_id);
        char *what = a ? row_diff(a, b, old) : test_files_format("a new row, %s has none", old), *line;
        if (!what) continue;
        line = test_files_format("%s: %s", b->move_id, what);
        strlist_push(&l, line);
        free(line);
        free(what);
    }
    for (size_t i = 0; i < before->n; i++) {
        const MeasureResult *a = &before->v[i];
        char *line;
        if (find(now, a->char_id, a->move_id)) continue;
        line = test_files_format("%s: no row, %s has one", a->move_id, old);
        strlist_push(&l, line);
        free(line);
    }
    return l;
}

char *test_rows_accept(const MeasureResults *before, const MeasureResults *now)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, GEN_RES_MAGIC "\n");
    for (size_t pass = 0; pass < 2; pass++) {
        const MeasureResults *from = pass ? now : before;
        for (size_t i = 0; i < from->n; i++) {
            const MeasureResult *r = &from->v[i], *other = find(pass ? before : now, r->char_id, r->move_id);
            char *diff;
            if (pass ? other != NULL : other == NULL) continue; /* in its old place already; gone */
            if (!pass && (diff = row_diff(r, other, "")) != NULL) {
                free(diff);
                r = other;
            }
            if (r->stamp) sb_printf(&sb, "%s\n", r->stamp);
            sb_printf(&sb, "%s\n", r->line);
        }
    }
    return sb_take(&sb);
}
