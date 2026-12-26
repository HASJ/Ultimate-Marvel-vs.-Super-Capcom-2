/* proc: one child process, started hidden, with its standard output and standard error captured, for the C port of the
 * tools (subprocess.run(..., capture_output=True, creationflags=CREATE_NO_WINDOW) in the Python).
 *
 * The child is started with CreateProcessW and CREATE_NO_WINDOW, so no window appears and a program, an argument or a
 * directory outside the ANSI code page passes unchanged. Every string here is UTF-8. The command line is built from the
 * arguments as Python's subprocess.list2cmdline builds it (proc_cmdline), and the program is found as CreateProcess finds
 * it from that command line (lpApplicationName NULL), as subprocess does: through this process's PATH, with ".exe"
 * added, and a .bat or .cmd file runs through cmd.exe. Standard input is NUL (subprocess passes the parent's on: the C
 * never lets a child wait on a console). Both output pipes are drained in bounded alternating reads without reader
 * threads; a caller may watch each chunk as it is read (on_output) and stop the child (should_stop). Only the
 * designated standard handles are
 * inherited. With kill_tree_on_close, an atomic Windows job
 * assignment contains all descendants and the timeout covers the entire job, including quiet descendants.
 *
 * Windows only. Not a shell: nothing on the command line is expanded. */
#ifndef MVC2TOOLS_PROC_H
#define MVC2TOOLS_PROC_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

typedef struct {
    const char *const *env; /* NULL: the child gets this process's environment; else nenv entries "NAME=value" */
    size_t nenv;
    unsigned long timeout_ms; /* 0: wait as long as the child runs */
    const char *cwd;          /* NULL: this process's current directory */
    bool use_show_window;
    int show_window; /* the wShowWindow when use_show_window, e.g. 7 (SW_SHOWMINNOACTIVE) */
    bool kill_tree_on_close; /* Windows job assigned at process creation */
    /* NULL, or called on the calling thread with each chunk as it is read from standard output (stream 1) or standard
     * error (stream 2), before the run ends; the result still gets every byte. It runs while the child is alive: it
     * must not die (util_die) or take long. */
    void (*on_output)(void *ctx, int stream, const char *data, size_t len);
    void *output_ctx;
    /* NULL, or asked on the calling thread, between reads, while the child runs: true stops it (its whole job with
     * kill_tree_on_close) as a timeout does, and the result has stopped set. It must not die or take long. */
    bool (*should_stop)(void *ctx);
    void *stop_ctx;
    /* The limits by processor time, 0: none. Either one puts the child in a job as kill_tree_on_close does, and both are
     * about the whole job: every descendant, also those that have ended. They are looked at every 200 ms, so a run may go
     * a little past them. A run that ended by itself before it could be stopped keeps its exit code and output. */
    unsigned long cpu_limit_ms;  /* stopped once the job has used this much */
    /* Stopped once the job has used none for this long. Only time in which this process could look counts, at most 1 s a
     * look, so a PC that slept is no hang; and the count begins again when a look finds a thread of the job, or of a
     * console's conhost.exe beside it, that wants a processor and does not get one. Windows counts processor time in
     * steps of about 16 ms and may miss shorter work. */
    unsigned long idle_limit_ms;
    unsigned long priority_class; /* e.g. BELOW_NORMAL_PRIORITY_CLASS; 0: the one that Windows gives a child */
} ProcOptions;

typedef struct {
    int code;       /* the exit code, or -1 when the child was stopped at the timeout */
    bool timed_out; /* the child ran past timeout_ms and was terminated (subprocess.TimeoutExpired) */
    bool stopped;   /* should_stop said true and the child was terminated (code -1) */
    bool cpu_stopped, idle_stopped; /* terminated at cpu_limit_ms, at idle_limit_ms (code -1) */
    unsigned long long cpu_ms; /* the processor time of the job, without a console's conhost.exe; 0 when there is no job */
    char *out, *err; /* the raw bytes of standard output and standard error, NUL-terminated after the lengths */
    size_t out_len, err_len;
} ProcResult;

/* Run argv[0] with the arguments argv[1..argc-1] and wait for it. opt may be NULL (inherit everything, no timeout).
 * True when the child ran (whatever its exit code, and also after a timeout, with timed_out set and the output read so
 * far). False when startup or capture fails: then *err (when not NULL) is a malloc'ed message and *winerr (when not NULL)
 * GetLastError() of the failed call (2 when the program is not found, as Python's FileNotFoundError [WinError 2]). */
bool proc_run(const char *const *argv, size_t argc, const ProcOptions *opt, ProcResult *res, char **err,
              unsigned long *winerr);
void proc_result_free(ProcResult *r);

/* ---- a child that runs on while this process goes on (subprocess.Popen) ---- */

typedef struct {
    const char *const *env; /* NULL: the child gets this process's environment; else nenv entries "NAME=value" */
    size_t nenv;
    const char *cwd;              /* NULL: this process's current directory */
    unsigned long creation_flags; /* added to CREATE_UNICODE_ENVIRONMENT, e.g. CREATE_NO_WINDOW (0x08000000) */
    int show_window;              /* < 0: no STARTF_USESHOWWINDOW; else the wShowWindow, e.g. 7 (SW_SHOWMINNOACTIVE) */
    bool std_nul;                 /* true: standard input, output and error are NUL (subprocess.DEVNULL); false: none
                                   * are passed, as Popen without stdin, stdout or stderr */
    bool kill_tree_on_close;
} ProcSpawnOptions;

typedef struct {
    void *process; /* the process handle, NULL once closed */
    unsigned long pid;
    bool exited; /* the child has ended and code holds its exit code (Popen.returncode is not None) */
    int code;
    void *job; /* optional owning job handle */
} ProcChild;

#define PROC_INFINITE 0xFFFFFFFFUL

/* Start argv[0] with the arguments argv[1..argc-1], built and found as proc_run does, and return without waiting.
 * False when it could not be started, with *err and *winerr as proc_run gives them. */
bool proc_spawn(const char *const *argv, size_t argc, const ProcSpawnOptions *opt, ProcChild *ch, char **err,
                unsigned long *winerr);
/* Wait up to timeout_ms (PROC_INFINITE: as long as it runs). True when the child and its owning job have exited (code set). */
bool proc_wait(ProcChild *ch, unsigned long timeout_ms);
/* Popen.poll(): true when the child has exited (code set), without waiting. */
bool proc_poll(ProcChild *ch);
/* Popen.kill() and Popen.terminate() on Windows: terminate the owning job or the standalone child. No wait. */
void proc_kill(ProcChild *ch);
/* Close the handles; the exit code stays in ch. Closing an owning job terminates remaining descendants. */
void proc_close(ProcChild *ch);

/* subprocess.list2cmdline(argv): an argument is quoted only when it is empty or holds a space or a tab; backslashes are
 * doubled only before a quote. Malloc'ed. */
char *proc_cmdline(const char *const *argv, size_t argc);

/* Convert a path or argument from the Windows ANSI code page to UTF-8 before passing it to proc_run/proc_spawn. */
char *proc_utf8_from_ansi(const char *s); /* malloc'ed */

/* This process's environment as "NAME=value" entries in its order, UTF-8 (GetEnvironmentStringsW). */
StrList proc_env_current(void);
/* Remove every entry whose name is name, compared without ASCII case as Windows compares names. True when one went. */
bool proc_env_remove(StrList *env, const char *name);
/* Set name to value: the first entry of that name (any case) takes "name=value" in its place, else it is appended. */
void proc_env_set(StrList *env, const char *name, const char *value);
/* The value of the first entry named name (any case), or NULL. Points into env. */
const char *proc_env_get(const StrList *env, const char *name);

/* Python's text mode for a captured stream (text=True, encoding="utf-8", errors="replace"): every ill-formed UTF-8
 * sequence becomes U+FFFD as CPython's decoder replaces it (one per maximal subpart), then "\r\n" and a lone "\r" become
 * "\n". Malloc'ed, NUL-terminated; *out_len (when not NULL) gets the length. */
char *proc_text(const char *data, size_t len, size_t *out_len);

#endif
