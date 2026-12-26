/* mvc2_test: the one way to start a test or a measurement of this repository. A result stands for as long as nothing it
 * depended on has changed, in every worktree (docs/superpowers/specs/2026-12-24-one-way-to-test-design.md).
 *
 *   mvc2_test [--root DIR] need [--merge]
 *   mvc2_test [--root DIR] run [--again REASON] [--long REASON] --needed [--merge] | --all | TEST[/PART,...] ...
 *   mvc2_test [--root DIR] show TEST[/PART,...] ...
 *   mvc2_test [--root DIR] accept MEASUREMENT[/PART,...]
 *   mvc2_test [--root DIR] compare TEST[/PART,...] VERSION|KEY VERSION|KEY
 *   mvc2_test [--root DIR] probe [OPTION ...] JOBS | [OPTION ...] -- ARG ...
 *   mvc2_test [--root DIR] new NAME [--reads "INPUT ..."] ["QUESTION"]
 *   mvc2_test [--root DIR] times
 *   mvc2_test [--root DIR] log
 *
 * need lists what does not stand for this tree, why, and how long it usually takes. run answers from the recorded
 * results and runs the rest. show prints a recorded result. accept writes the measured rows as the accepted ones. compare says
 * how two recorded results differ. new starts the file of a new test, after its question. times has the usual time of every test,
 * log every override and every stopped run. A run that is redundant or too long is refused, with the way past it. DIR is the checkout; left out, it is the one around the
 * current folder. The tests are the files of tests/registry (lib/test_registry.h).
 * probe runs the game once with the standard settings, on a job file or with the arguments after "--" (lib/test_probe.h).
 *
 * Exit codes: 0 passed, 1 a test failed, 2 a usage error, 3 refused, 4 could not run (no result); the highest one when
 * several parts differ. Windows only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <shellapi.h>

#include "netplay_test.h"
#include "test_files.h"
#include "test_probe.h"
#include "test_run.h"
#include "util.h"

static const char USAGE[] = "usage: mvc2_test [--root DIR] need [--merge]\n"
                            "       mvc2_test [--root DIR] run [OPTION ...] --needed [--merge] | --all | TEST[/PART,...] ...\n"
                            "         --again \"REASON\"   also what stands; \"flake: ...\" once, \"fixed: ...\" for a flaky part\n"
                            "         --long \"REASON\"    also over the limit; the user reads both reasons (mvc2_test log)\n"
                            "       mvc2_test [--root DIR] show TEST[/PART,...] ...\n"
                            "       mvc2_test [--root DIR] accept MEASUREMENT[/PART,...]\n"
                            "       mvc2_test [--root DIR] compare TEST[/PART,...] VERSION|KEY VERSION|KEY\n"
                            "       mvc2_test [--root DIR] probe [OPTION ...] JOBS | [OPTION ...] -- ARG ...\n"
                            "         --teams A,B/X,Y,Z  player 1's partners and player 2's team, as ids\n"
                            "         --trace            keep a trace of the measured ticks\n"
                            "         --sound            leave the sound emulation on\n"
                            "         --frames N         with --: the game ends after N frames\n"
                            "         --build DIR        the build to run, instead of ports/build-dist\n"
                            "         --long \"REASON\"    no limit of processor time, and through the PC's queue\n"
                            "         --again \"REASON\"   although its answer stands\n"
                            "       mvc2_test [--root DIR] new NAME [--reads \"INPUT ...\"] [\"QUESTION\"]\n"
                            "       mvc2_test [--root DIR] times | log\n";

static const char NO_ROOT[] = "no checkout (VERSION and .git): ";

static int usage(const char *problem, const char *arg)
{
    fprintf(stderr, "mvc2_test: %s%s\n%s", problem, arg, USAGE);
    return TEST_EXIT_USAGE;
}

/* The arguments as UTF-8: main's are in the ANSI code page. */
static StrList arguments(void)
{
    int n = 0;
    LPWSTR *w = CommandLineToArgvW(GetCommandLineW(), &n);
    StrList l = {0};
    if (!w) util_die("mvc2_test: cannot read the command line");
    for (int i = 0; i < n; i++) {
        char *s = test_files_utf8(w[i]);
        VEC_PUSH(&l, s);
    }
    LocalFree(w);
    return l;
}

/* The checkout: dir as a full path, or the first folder from the current one upward with VERSION and .git. NULL when
 * there is none. */
static char *find_root(const char *dir)
{
    wchar_t *w = test_files_wide(dir ? dir : "."), full[32768];
    DWORD n = GetFullPathNameW(w, 32768, full, NULL);
    char *at;
    free(w);
    if (!n || n >= 32768) return NULL;
    at = test_files_utf8(full);
    for (;;) {
        char *version = test_files_join(at, "VERSION"), *git = test_files_join(at, ".git"), *up;
        bool found = test_files_state(version) == TEST_FILES_FILE && test_files_state(git) != TEST_FILES_NONE;
        free(version);
        free(git);
        if (found) {
            char *root = test_files_join("", at);
            size_t len = strlen(root);
            while (len > 3 && root[len - 1] == '/') root[--len] = '\0';
            free(at);
            return root;
        }
        up = np_parent(at);
        if (dir || strcmp(up, at) == 0) {
            free(up);
            free(at);
            return NULL;
        }
        free(at);
        at = up;
    }
}

/* util_die, from any part of the library, exits with 2, which here means a usage error. */
static void on_die(const char *msg)
{
    fflush(stdout);
    fprintf(stderr, "mvc2_test: %s\n", msg);
    exit(TEST_EXIT_NO_RESULT);
}

/* Is that no reason? What is after "flake:" or "fixed:" has to say something too. */
static bool no_reason(const char *s)
{
    char *t = util_py_strip(_strnicmp(s, "flake:", 6) == 0 || _strnicmp(s, "fixed:", 6) == 0 ? s + 6 : s);
    bool none = !*t;
    free(t);
    return none;
}

static const char WANTS_REASON[] = " wants the reason, for the user to read (\"flake: ...\" and \"fixed: ...\" say what)";

/* probe, from the word after it on. */
static int probe(const char *root, const StrList *args, size_t i)
{
    TestProbeOptions o = {.root = root};
    const char **after = util_xcalloc(args->n + 1, sizeof *after);
    StrList own = {0};
    int code;
    for (size_t k = 1; k < args->n; k++) strlist_push(&own, args->v[k]);
    o.own = &own;
    for (; i < args->n; i++) {
        const char *a = args->v[i], **value = NULL;
        if (strcmp(a, "--") == 0) {
            while (++i < args->n) after[o.nargs++] = args->v[i];
            if (!o.nargs) return usage("no arguments for the game after ", a);
        } else if (strcmp(a, "--trace") == 0) o.trace = true;
        else if (strcmp(a, "--sound") == 0) o.sound = true;
        else if (strcmp(a, "--teams") == 0) value = &o.teams;
        else if (strcmp(a, "--frames") == 0) value = &o.frames;
        else if (strcmp(a, "--build") == 0) value = &o.build;
        else if (strcmp(a, "--long") == 0) value = &o.reason;
        else if (strcmp(a, "--again") == 0) value = &o.again;
        else if (a[0] == '-') return usage("unknown option ", a);
        else if (o.jobs) return usage("one job file at a time: ", a);
        else o.jobs = a;
        if (value && (*value || ++i == args->n)) return usage(*value ? "twice: " : "nothing after ", a);
        if (value) *value = args->v[i];
    }
    if ((o.jobs != NULL) + (o.nargs > 0) != 1) return usage("probe wants a job file, or \"--\" and the game's arguments", "");
    if (o.frames && (o.jobs || !*o.frames || strspn(o.frames, "0123456789") != strlen(o.frames) || atoi(o.frames) <= 0))
        return usage("--frames wants a number, and goes with \"--\": ", o.frames);
    if (o.reason && no_reason(o.reason)) return usage("--long", WANTS_REASON);
    if (o.again && no_reason(o.again)) return usage("--again", WANTS_REASON);
    o.args = after;
    code = test_probe_main(&o);
    strlist_free(&own);
    free(after);
    return code;
}

static bool bare(TestCommand c)
{
    return c == TEST_COMMAND_NEED || c == TEST_COMMAND_TIMES || c == TEST_COMMAND_LOG;
}

int main(void)
{
    StrList args = arguments(), own = {0};
    const char *root = NULL, *command, **targets = util_xcalloc(args.n + 1, sizeof *targets);
    TestRunOptions o = {0};
    size_t i = 1;
    char *dir;
    int code;
    util_die_hook = on_die;
    if (i + 1 < args.n && strcmp(args.v[i], "--root") == 0) {
        root = args.v[i + 1];
        i += 2;
    }
    command = i < args.n ? args.v[i++] : "";
    if (strcmp(command, "need") == 0) o.command = TEST_COMMAND_NEED;
    else if (strcmp(command, "run") == 0) o.command = TEST_COMMAND_RUN;
    else if (strcmp(command, "show") == 0) o.command = TEST_COMMAND_SHOW;
    else if (strcmp(command, "accept") == 0) o.command = TEST_COMMAND_ACCEPT;
    else if (strcmp(command, "compare") == 0) o.command = TEST_COMMAND_COMPARE;
    else if (strcmp(command, "times") == 0) o.command = TEST_COMMAND_TIMES;
    else if (strcmp(command, "log") == 0) o.command = TEST_COMMAND_LOG;
    else if (strcmp(command, "new") == 0) o.command = TEST_COMMAND_NEW;
    else if (strcmp(command, "probe") == 0) {
        dir = find_root(root);
        if (!dir) return usage(NO_ROOT, root ? root : "around this folder");
        code = probe(dir, &args, i);
        free(dir);
        free(targets);
        strlist_free(&args);
        return code;
    }
    else if (strcmp(command, "--help") == 0 || strcmp(command, "-h") == 0) return fputs(USAGE, stdout), 0;
    else return usage(*command ? "unknown command " : "which command?", command);
    for (; i < args.n; i++) {
        const char *a = args.v[i], **value = NULL;
        if (strcmp(a, "--again") == 0 && o.command == TEST_COMMAND_RUN) value = &o.again;
        else if (strcmp(a, "--long") == 0 && o.command == TEST_COMMAND_RUN) value = &o.longer;
        else if (strcmp(a, "--reads") == 0 && o.command == TEST_COMMAND_NEW) value = &o.reads;
        else if (strcmp(a, "--merge") == 0 && (o.command == TEST_COMMAND_NEED || o.command == TEST_COMMAND_RUN)) o.merge = true;
        else if (strcmp(a, "--needed") == 0 && o.command == TEST_COMMAND_RUN) o.needed = true;
        else if (strcmp(a, "--all") == 0 && o.command == TEST_COMMAND_RUN) o.all = true;
        else if (a[0] == '-') return usage("unknown option ", a);
        else if (bare(o.command)) return usage("this command takes no test: ", a);
        else targets[o.ntargets++] = a;
        if (value && (*value || ++i == args.n)) return usage(*value ? "twice: " : "nothing after ", a);
        if (value) *value = args.v[i];
    }
    if (o.command == TEST_COMMAND_NEW && (o.ntargets < 1 || o.ntargets > 2)) return usage("new takes a name, and the question in quotes", "");
    if (o.again && no_reason(o.again)) return usage("--again", WANTS_REASON);
    if (o.longer && no_reason(o.longer)) return usage("--long", WANTS_REASON);
    if (o.again && o.needed) return usage("--again goes with the names of tests: --needed runs only what does not stand", "");
    if (!bare(o.command) && o.command != TEST_COMMAND_NEW && (o.ntargets > 0) + o.needed + o.all != 1)
        return usage(o.command != TEST_COMMAND_RUN ? "which test?" : "run which tests? --needed, --all or their names", "");
    if (o.command == TEST_COMMAND_ACCEPT && o.ntargets != 1) return usage("accept takes one measurement", "");
    if (o.command == TEST_COMMAND_COMPARE && o.ntargets != 3) return usage("compare takes a test and two versions or keys", "");
    if (o.command == TEST_COMMAND_RUN && o.merge && !o.needed) return usage("--merge goes with --needed", "");
    dir = find_root(root);
    if (!dir) return usage(NO_ROOT, root ? root : "around this folder");
    o.root = dir;
    o.targets = targets;
    for (i = 1; i < args.n; i++) strlist_push(&own, args.v[i]);
    o.own = &own;
    code = test_run_main(&o);
    free(dir);
    free(targets);
    strlist_free(&own);
    strlist_free(&args);
    return code;
}
