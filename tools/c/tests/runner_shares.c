/* The pure parts of the parallel test runner: runner_shares divides the suites, runner_parse_child reads a child's output. */
#include "runner_shares.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    double seconds;
    size_t index;
} Item;

static int item_cmp(const void *pa, const void *pb)
{
    const Item *a = pa, *b = pb;
    int c;
    if (a->seconds > b->seconds) return -1;
    if (a->seconds < b->seconds) return 1;
    c = strcmp(a->name, b->name);
    if (c) return c;
    return a->index < b->index ? -1 : a->index > b->index;
}

/* Whole pages suites share the in-process page store. */
static bool is_pages(const char *name)
{
    return strncmp(name, "pages_", 6) == 0 && !strchr(name, '#');
}

void runner_shares(const char *const *names, const double *seconds, size_t n, int jobs, int *share_of)
{
    double *load;
    Item *rest;
    size_t nrest = 0, part2 = n, part4 = n;
    if (n == 0) return;
    if (jobs < 1) jobs = 1;
    load = calloc((size_t)jobs, sizeof *load);
    rest = malloc(n * sizeof *rest);
    if (!load || !rest) {
        fprintf(stderr, "runner_shares: out of memory\n");
        exit(2);
    }
    /* Part 4 can reuse part 2's checked tree in the same child. Balance them as one item
     * with their combined time, keeping each runnable by itself. */
    for (size_t i = 0; i < n; i++) {
        if (!strcmp(names[i], "pages_changed#2")) part2 = i;
        if (!strcmp(names[i], "pages_changed#4")) part4 = i;
    }
    bool pair = part2 < n && part4 < n;
    for (size_t i = 0; i < n; i++) {
        if (pair && i == part4) continue;
        double s = seconds[i] < 0 ? RUNNER_UNKNOWN_SECONDS : seconds[i];
        if (is_pages(names[i])) {
            share_of[i] = 0;
            load[0] += s;
        } else {
            if (pair && i == part2) s += seconds[part4] < 0 ? RUNNER_UNKNOWN_SECONDS : seconds[part4];
            rest[nrest].name = names[i];
            rest[nrest].seconds = s;
            rest[nrest].index = i;
            nrest++;
        }
    }
    qsort(rest, nrest, sizeof *rest, item_cmp);
    for (size_t k = 0; k < nrest; k++) {
        int best = 0;
        for (int j = 1; j < jobs; j++) {
            if (load[j] < load[best]) best = j;
        }
        share_of[rest[k].index] = best;
        load[best] += rest[k].seconds;
    }
    if (pair) share_of[part4] = share_of[part2];
    free(rest);
    free(load);
}

/* One whole line "<name>: N checks, M failures, S s" at p (up to end, which is the newline or the end of the text). */
static bool parse_suite_line(const char *p, const char *end, const char *name, RunnerSuiteResult *r)
{
    size_t nl = strlen(name);
    char line[256];
    int checks, failures, used = 0;
    double sec;
    size_t len = (size_t)(end - p);
    if (len > 0 && p[len - 1] == '\r') len--;
    if (len < nl + 2 || len >= sizeof line) return false;
    if (strncmp(p, name, nl) != 0 || p[nl] != ':' || p[nl + 1] != ' ') return false;
    memcpy(line, p + nl + 2, len - nl - 2);
    line[len - nl - 2] = 0;
    if (sscanf(line, "%d checks, %d failures, %lf s%n", &checks, &failures, &sec, &used) != 3) return false;
    if (line[used] != 0) return false;
    r->checks = checks;
    r->failures = failures;
    r->seconds = sec;
    return true;
}

size_t runner_parse_child(const char *out, const char *const *names, size_t n, RunnerSuiteResult *res, bool *has_totals,
                          size_t *tail_off)
{
    size_t *line_end = calloc(n ? n : 1, sizeof *line_end), *order = calloc(n ? n : 1, sizeof *order);
    size_t nrep = 0, chunk = 0, last_total = (size_t)-1;
    const char *p = out;
    if (!line_end || !order) {
        fprintf(stderr, "runner_parse_child: out of memory\n");
        exit(2);
    }
    for (size_t i = 0; i < n; i++) memset(&res[i], 0, sizeof res[i]);
    if (has_totals) *has_totals = false;
    if (tail_off) *tail_off = 0;
    if (!out) {
        free(line_end);
        free(order);
        return n;
    }
    while (*p) {
        const char *end = strchr(p, '\n');
        const char *next;
        if (!end) end = p + strlen(p);
        next = *end ? end + 1 : end;
        if (strncmp(p, "total: ", 7) == 0) {
            last_total = (size_t)(p - out);
        } else {
            for (size_t i = 0; i < n; i++) {
                RunnerSuiteResult r = res[i];
                if (!parse_suite_line(p, end, names[i], &r)) continue;
                r.reported = true; /* the last line of a suite counts: a test may echo another run's output */
                res[i] = r;
                line_end[i] = (size_t)(next - out);
                break;
            }
        }
        p = next;
    }
    /* the chunks follow the order of the lines */
    for (size_t i = 0; i < n; i++) {
        size_t k;
        if (!res[i].reported) continue;
        k = nrep++;
        while (k > 0 && line_end[order[k - 1]] > line_end[i]) {
            order[k] = order[k - 1];
            k--;
        }
        order[k] = i;
    }
    for (size_t k = 0; k < nrep; k++) {
        RunnerSuiteResult *r = &res[order[k]];
        r->text_off = chunk;
        r->text_len = line_end[order[k]] - chunk;
        chunk = line_end[order[k]];
    }
    /* the totals line counts only after the last suite line */
    if (has_totals) *has_totals = last_total != (size_t)-1 && last_total >= chunk;
    if (tail_off) *tail_off = chunk;
    free(line_end);
    free(order);
    return n - nrep;
}

size_t runner_strip_cr(char *text, size_t len)
{
    size_t o = 0;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '\r' && i + 1 < len && text[i + 1] == '\n') continue;
        text[o++] = text[i];
    }
    return o;
}

RunnerShareProblem runner_share_problem(bool started, bool timed_out, bool has_totals, int exit_code, int reported_failures)
{
    if (!started) return RUNNER_SHARE_OK; /* the start error is named with each suite */
    if (timed_out) return RUNNER_SHARE_TIMED_OUT;
    if (!has_totals) return RUNNER_SHARE_NO_TOTALS;
    if (exit_code != (reported_failures > 0 ? 1 : 0)) return RUNNER_SHARE_BAD_EXIT;
    return RUNNER_SHARE_OK;
}

static bool is_option(const char *a)
{
    return a[0] == '-' && a[1] == '-';
}

bool runner_parse_args(int argc, char **argv, RunnerArgs *a)
{
    memset(a, 0, sizeof *a);
    a->filters = calloc((size_t)argc + 1, sizeof *a->filters);
    a->exact = calloc((size_t)argc + 1, sizeof *a->exact);
    a->declared = calloc((size_t)argc + 1, sizeof *a->declared);
    if (!a->filters || !a->exact || !a->declared) {
        fprintf(stderr, "runner_parse_args: out of memory\n");
        exit(2);
    }
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--jobs") == 0 || strcmp(argv[i], "--timeout") == 0) {
            bool is_jobs = argv[i][2] == 'j';
            char *end;
            long v;
            if (i + 1 >= argc) {
                a->error = argv[i];
                return false;
            }
            v = strtol(argv[i + 1], &end, 10);
            if (*end || end == argv[i + 1] || v < 1 || v > 100000) {
                a->error = argv[i + 1];
                return false;
            }
            if (is_jobs) a->jobs = (int)v;
            else a->timeout_s = (int)v;
            i++;
        } else if (strcmp(argv[i], "--no-times") == 0) {
            a->no_times = true;
        } else if (strcmp(argv[i], "--one-output") == 0) {
            a->one_output = true;
        } else if (strcmp(argv[i], "--reads") == 0 || strcmp(argv[i], "--reads-file") == 0) {
            const char **to = argv[i][7] ? &a->reads_file : &a->reads;
            if (i + 1 >= argc) {
                a->error = argv[i];
                return false;
            }
            *to = argv[++i];
        } else if (strcmp(argv[i], "--declared") == 0) {
            while (i + 1 < argc && !is_option(argv[i + 1])) a->declared[a->ndeclared++] = argv[++i];
        } else if (strcmp(argv[i], "--exact") == 0) {
            a->have_selector = true;
            while (i + 1 < argc && !is_option(argv[i + 1])) a->exact[a->nexact++] = argv[++i];
        } else if (is_option(argv[i])) {
            a->foreign = true; /* an option of a test's own helper process (or a typo): it selects nothing, so a lone one runs no suite, and it stays in argv */
            a->have_selector = true;
        } else {
            a->have_selector = true;
            a->filters[a->nfilters++] = argv[i];
        }
    }
    return true;
}

void runner_args_free(RunnerArgs *a)
{
    free(a->filters);
    free(a->exact);
    free(a->declared);
    memset(a, 0, sizeof *a);
}
