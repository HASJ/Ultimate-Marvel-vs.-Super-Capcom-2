/* netplay_test: what the two netplay tests share, the C port of the helpers of the former tools/test_netplay_e2e.py
 * that the former tools/test_netplay_match.py imported too (free_tcp_port, free_udp_port, http_json, http_bytes,
 * spawn_mvc2dc, run_mvc2dc, without_played_at, make_synthetic_ko_replay) and of test_netplay_match.py's
 * forged_packets, with the small parts of Python both programs need (tempfile.mkdtemp, shutil.rmtree, Path.rglob, time,
 * the str of an exception). The two Python files were deleted after ac79b0e, when the C programs passed a real run.
 *
 * A call that can fail as the Python raises returns false and sets *err to a malloc'ed text that stands for str() of the
 * Python exception. Paths are UTF-8 with Windows separators ("str(path)"); np_posix gives Path.as_posix().
 *
 * The game (mvc2dc.exe) is started with STARTF_USESHOWWINDOW and SW_SHOWMINNOACTIVE (make_startupinfo), its outputs on
 * NUL; nothing here takes the focus. Windows only: WinHTTP for the HTTP calls, Winsock for the ports. */
#ifndef MVC2TOOLS_NETPLAY_TEST_H
#define MVC2TOOLS_NETPLAY_TEST_H

#include <stdbool.h>
#include <stddef.h>

#include "proc.h"
#include "pyjson.h"
#include "util.h"

#define NP_CREATE_NO_WINDOW 0x08000000UL
#define NP_SW_SHOWMINNOACTIVE 7

/* ---- bytes ---- */

typedef struct {
    unsigned char *b;
    size_t n;
} NpBytes;

/* without_played_at(data): the file with the header's played_at_utc (bytes 210-213) zeroed, as the Python slices it
 * (data[:210] + bytes(4) + data[214:]), for any length. */
NpBytes np_without_played_at(const unsigned char *data, size_t len);
/* make_synthetic_ko_replay(patch_id, p1_id, p2_id, p1_name, p2_name): the 216-byte header, the payload and the checksum. */
NpBytes np_synthetic_ko_replay(const char *patch_id, const char *p1_id, const char *p2_id, const char *p1_name,
                               const char *p2_name);
/* forged_packets() of the former test_netplay_match.py, in its order. *count gets the number of packets. */
NpBytes *np_forged_packets(size_t *count);
void np_bytes_free(NpBytes *b);
bool np_bytes_equal(NpBytes a, NpBytes b);

/* --dump DIR: write the byte products of the pure functions into dir, one file each (ko_replay.mvc2r,
 * ko_replay_without_played_at.mvc2r, packet_000.bin ...). The scratch handoff/py/np_dump.py wrote the same from the
 * Python. Returns the exit code. */
int np_dump(const char *dir);

/* ---- ports and HTTP ---- */

int np_free_tcp_port(void);
int np_free_udp_port(void);

/* http_json(method, url, token, body): *status and *out (the loaded JSON; {"raw": text} for an error status whose
 * body is no JSON). body and token may be NULL. False on what urllib raises here (no connection, a time-out, a 2xx
 * body that is no JSON). Time-out 10 s. */
bool np_http_json(const char *method, const char *url, const char *token, const PyJson *body, int *status,
                  PyJson **out, char **err);
/* http_bytes(method, url, body, ctype): *status and the body. False on an error status too (urllib's HTTPError), with
 * *err "HTTP Error <code>: <reason>". Time-out 15 s. */
bool np_http_bytes(const char *method, const char *url, const void *body, size_t body_len, const char *ctype,
                   int *status, NpBytes *out, char **err);

/* ---- the game ---- */

/* A started game: the child and its argument list as Python's repr shows it (for TimeoutExpired's text). */
typedef struct {
    ProcChild p;
    char *repr;
    bool started;
} NpChild;

/* spawn_mvc2dc(mvc2dc, dist_dir, cfg_dir, args, env_extra): makes cfg_dir, removes its mvc2.log, and starts
 * [mvc2dc, "--config", cfg_dir.as_posix(), *args] in dist_dir with this environment plus
 * SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0, SDL_WINDOW_ACTIVATE_WHEN_RAISED=0, MVC2_CONFIG=cfg_dir (the game ignores --config
 * today: A13) and env_extra (nextra "NAME", "value" pairs). */
bool np_spawn_mvc2dc(const char *mvc2dc, const char *dist, const char *cfg, const char *const *args, size_t nargs,
                     const char *const *env_extra, size_t nextra, NpChild *c, char **err);
/* run_mvc2dc(...): spawn, wait up to timeout_s, and return the log text in *log. False on a time-out (the game is
 * killed) or a non-zero exit, with the Python's RuntimeError text. */
bool np_run_mvc2dc(const char *mvc2dc, const char *dist, const char *cfg, const char *const *args, size_t nargs,
                   const char *const *env_extra, size_t nextra, int timeout_s, char **log, char **err);
/* Popen.wait(timeout): false on a time-out, with *err "Command '[...]' timed out after N seconds". */
bool np_child_wait(NpChild *c, int timeout_s, char **err);
/* if c.poll() is None: c.kill(); c.wait() */
void np_child_kill_wait(NpChild *c);
void np_child_free(NpChild *c);

/* ---- files and paths ---- */

char *np_join(const char *a, const char *b); /* a \ b, malloc'ed */
char *np_posix(const char *p);               /* Path.as_posix(), malloc'ed */
char *np_parent(const char *p);              /* str(Path.parent), malloc'ed */
char *np_name(const char *p);                /* Path.name, malloc'ed */
/* Path.read_text(encoding="utf-8", errors="replace"); NULL when the file cannot be read. */
char *np_read_text(const char *path);
/* Path.read_bytes(): false with *err "[Errno 2] No such file or directory: '...'" when it cannot be read. */
bool np_read_bytes(const char *path, NpBytes *out, char **err);
/* Path.rglob("*" + suffix): every file under dir whose name ends with suffix (any case), full paths. */
StrList np_rglob(const char *dir, const char *suffix);
/* tempfile.mkdtemp(prefix=...): a new directory under the temporary directory. Dies when it cannot make one. */
char *np_mkdtemp(const char *prefix);
/* shutil.rmtree(path, ignore_errors=True). */
void np_rmtree(const char *path);
/* The repository: Path(__file__).resolve().parent.parent, found from this program's own path (the first directory
 * above it that holds tools/c/CMakeLists.txt). Dies when there is none. */
char *np_repo_root(void);

/* The id of the patch in a run folder that mvc2_test prepared: it holds one. NULL when there is none. Malloc'ed. */
char *np_game_patch(const char *game);
/* Has a game not been started, or not ended in the time it was given? Then the test gives no verdict: with --game its
 * exit code is 2, not 1. */
bool np_no_verdict(void);

/* ---- Python's text ---- */

void np_repr_str(StrBuf *sb, const char *s);              /* repr(str) */
char *np_repr_list(const char *const *v, size_t n);       /* repr(list of str), malloc'ed */
const char *np_tail(const char *s, size_t n);             /* s[-n:], counted in code points; points into s */
char *np_fmt(const char *fmt, ...) UTIL_PRINTF(1, 2);     /* a malloc'ed formatted string */

/* ---- time ---- */

double np_time(void);      /* seconds, monotonic (time.time() differences) */
void np_sleep(double sec); /* time.sleep */

/* re.search(pattern, text): group g of the first match as a malloc'ed string ("" when g did not take part), or NULL when
 * there is no match. */
char *np_search(const char *pattern, const char *text, int g);

#endif
