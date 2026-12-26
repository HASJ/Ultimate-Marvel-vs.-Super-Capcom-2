/* test_run_new: "mvc2_test new", which asks for the question of a test before there is a file for it. See test_run.h. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "test_files.h"
#include "test_run_priv.h"

#define say test_run_say
#define COMMAND "write-the-command-here"
#define WAIT_MS 5000 /* for a question on a pipe that nobody may ever write to */

/* ---- the question ---- */

/* The first line of standard input when it is a file or a pipe; NULL when nothing comes. A keyboard is not asked: whoever runs
 * this without one would wait for ever. */
static char *piped_line(void)
{
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD type = in && in != INVALID_HANDLE_VALUE ? GetFileType(in) : FILE_TYPE_UNKNOWN, got;
    ULONGLONG end = GetTickCount64() + WAIT_MS;
    StrBuf sb;
    sb_init(&sb);
    while (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE) {
        DWORD ready = 1;
        char c;
        if (type == FILE_TYPE_PIPE && !PeekNamedPipe(in, NULL, 0, NULL, &ready, NULL)) break; /* its other end is closed */
        if (!ready) {
            if (GetTickCount64() >= end) break;
            Sleep(20);
            continue;
        }
        if (!ReadFile(in, &c, 1, &got, NULL) || !got || c == '\n' || !c || sb.len > 1000) break;
        sb_putn(&sb, &c, 1);
    }
    return sb_take(&sb);
}

/* ---- who reads the same ---- */

static StrList reads_of(const TestDef *t)
{
    StrList l = {0};
    for (size_t i = 0; i < t->reads.n; i++) {
        char *s = test_registry_fill(t->reads.v[i], "part", "*"); /* for any part of it */
        strlist_push(&l, s);
        free(s);
    }
    return l;
}

/* Can one file fit both? Where both are patterns only what stands before the first sign is compared: too many are shown rather
 * than too few. */
static bool same_files(const char *a, const char *b)
{
    size_t n = strcspn(a, "*?"), m = strcspn(b, "*?");
    if (strcmp(a, b) == 0) return true;
    if (a[n] && b[m]) return strncmp(a, b, n < m ? n : m) == 0;
    return a[n] ? test_files_match(a, b, true) : b[m] && test_files_match(b, a, true);
}

static bool same_input(const char *a, const char *b)
{
    size_t n = strcspn(a, ":"), m = strcspn(b, ":");
    if (n != m || strncmp(a, b, n) != 0 || !a[n] || !b[m]) return false;
    a += n + 1, b += m + 1;
    if (n == 4 && strncmp(a - 5, "game", 4) == 0) /* only two characters have nothing in common */
        return strncmp(a, "char/", 5) != 0 || strncmp(b, "char/", 5) != 0 || strchr(a, '*') || strchr(b, '*') || strcmp(a, b) == 0;
    return same_files(a, b);
}

static bool reads_the_same(const StrList *a, const StrList *b)
{
    if (!a->n || !b->n) return true; /* one of them reads everything */
    for (size_t i = 0; i < a->n; i++)
        for (size_t k = 0; k < b->n; k++)
            if (same_input(a->v[i], b->v[k])) return true;
    return false;
}

static void say_others(Run *r, const StrList *reads)
{
    size_t n = 0;
    for (size_t i = 0; i < r->ndefs; i++) {
        const TestDef *t = &r->defs[i];
        StrList own = reads_of(t);
        if (reads_the_same(reads, &own)) {
            if (!n++) say("These tests read %s:", reads->n ? "some of the same" : "some of it too, as a test without --reads reads everything");
            say("  %s: %s", t->name, t->asks);
        }
        strlist_free(&own);
    }
    if (n) say("If one of them answers your question, or nearly, give that one a part or a job instead.");
    else say("No registered test reads any of the same.");
}

/* ---- the file ---- */

static bool good_name(const char *s)
{
    return *s && strlen(s) < 60 && strspn(s, "abcdefghijklmnopqrstuvwxyz0123456789-") == strlen(s) && *s != '-' && strcmp(s, "probe") != 0;
}

/* Makes the file unless there is one. */
static bool make(const char *path, const char *text)
{
    wchar_t *w = test_files_wide(path);
    HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD got = 0;
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text, (DWORD)strlen(text), &got, NULL) && got == strlen(text);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    free(w);
    return ok;
}

static char *text_of(const char *name, const char *question, const StrList *reads)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "name     %s\nasks     %s\nkind     check\n", name, question);
    sb_puts(&sb, "# {part}, {out}, {root} and {dist} are replaced: tools/c/docs/lib/test_registry.md\n");
    sb_puts(&sb, "run      " COMMAND "\n");
    if (!reads->n) sb_puts(&sb, "# No reads line: any change makes it due. Name what it depends on, too much rather than too little.\n");
    for (size_t i = 0; i < reads->n; i++) sb_printf(&sb, "reads    %s\n", reads->v[i]);
    sb_puts(&sb, "when     change\nlimit    5 min\n");
    return sb_take(&sb);
}

int test_run_new(Run *r, const TestRunOptions *o)
{
    const char *name = o->targets[0];
    char *given = o->ntargets > 1 ? util_xstrdup(o->targets[1]) : piped_line(), *question = util_py_strip(given), *err = NULL;
    StrList reads = util_py_split_ws(o->reads ? o->reads : "");
    char *file = test_files_format(TEST_REGISTRY_FOLDER "/%s.txt", name), *path = test_files_join(test_tree_root(r->tree), file), *text;
    TestDef *defs = NULL;
    size_t n = 0;
    int code = TEST_EXIT_USAGE;
    if (!good_name(name)) {
        test_run_complain(code, "a test's name has small letters, digits and '-', and is not \"probe\"");
        goto done;
    }
    if (test_registry_find(r->defs, r->ndefs, name) || test_files_state(path) != TEST_FILES_NONE) {
        text = test_files_format("there is a test %s already: %s", name, file);
        test_run_complain(code, text);
        free(text);
        goto done;
    }
    say_others(r, &reads);
    if (!*question) {
        say("REFUSED %s: no file was written, as a test begins with its question. In one line:", name);
        say("  mvc2_test new %s%s%s%s \"<question>\"", name, o->reads ? " --reads \"" : "", o->reads ? o->reads : "", o->reads ? "\"" : "");
        code = TEST_EXIT_REFUSED;
        goto done;
    }
    if (strpbrk(question, "\r\n\t") || strstr(question, " #") || *question == '#') {
        test_run_complain(code, "the question is one line, without a tab and without \" #\"");
        goto done;
    }
    text = text_of(name, question, &reads);
    if (!make(path, text)) {
        code = TEST_EXIT_NO_RESULT;
        say("COULD NOT WRITE %s (Windows error %lu)", file, (unsigned long)GetLastError());
    } else if (!test_registry_load(test_tree_root(r->tree), &defs, &n, &err)) { /* a file with an error stops every test */
        wchar_t *w = test_files_wide(path);
        DeleteFileW(w);
        free(w);
        test_run_complain(code, err);
    } else {
        test_registry_free(defs, n);
        code = TEST_EXIT_PASS;
        say("Written: %s", file);
        say("Next (docs/TESTING.md): answer the question with a probe on the smallest case, see the check fail once without the change,");
        say("and write its command into the file in place of " COMMAND ".");
    }
    free(text);
done:
    free(err);
    free(given);
    free(question);
    free(file);
    free(path);
    strlist_free(&reads);
    return code;
}
