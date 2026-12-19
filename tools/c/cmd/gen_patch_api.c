/* gen_patch_api NM DC_O OUTDIR [--underscore]: ports/port/tools/gen_patch_api.py in C. It reads the undefined symbols
 * of dc.o ("NM -u DC_O"), and writes the MVC2_HOST_API bindings and the dc_game.dll thunks to OUTDIR: patch_api_gen.h,
 * host_api_fill.c, dll_thunks.c and patch_id.txt, byte for byte as the Python writes them (LF line ends), then prints
 * the same line on stdout. The generated comment lines still name gen_patch_api.py: dll_thunks.c is hashed into the
 * patch id, so a changed line would change the id.
 *
 * The patch id hashes what dc_game.dll is linked from: dc.o (the game and the port code built into it, with the
 * headers they were compiled against) and the generated thunks. Neither holds the id, and dc.o has no timestamp, so
 * the same build gives the same id and any change to the DLL's code or data gives a new one.
 *
 * Differences from the Python:
 *  - where the Python fails with a traceback (nm missing or exiting non-zero, dc.o unreadable, OUTDIR not creatable
 *    or a file in it not writable), this prints one line "gen_patch_api: ..." on stderr and exits with 1, the exit
 *    code of the Python's uncaught exception (after nm's own standard error when nm exits non-zero, which the
 *    Python captures and does not show); the usage text and its exit code 1 are the Python's;
 *  - nm's output is decoded as UTF-8 with errors replaced (proc_text), where the Python's text=True uses the locale's
 *    code page and fails on a byte it cannot decode; nm prints ASCII symbol names, so both read the same lines;
 *  - the line split and the word split know the ASCII line breaks and spaces only;
 *  - DC_O goes to nm as given, where the Python passes str(Path(DC_O)), with / turned into \ and doubled
 *    separators collapsed; nm names no file in its output for a single object, so the output is the same;
 *  - on Windows the arguments come from the wide command line as UTF-8; on POSIX the target nm is run directly
 *    with its stdout captured and stderr inherited. Its symbol output is ASCII on the supported inputs. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include "proc.h"
#else
#include <errno.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include "sha256.h"
#include "util.h"
#include "../../../ports/port/include/mvc2_training_api.h" /* MVC2_PATCH_ABI */

static const char *const LIBC[] = {
    "memset", "memcpy", "memmove", "memcmp", "strcpy", "strncpy", "strlen", "strcmp", "strncmp", "strcat",
    "sprintf", "vsprintf", "snprintf", "vsnprintf", "printf", "sqrtf", "sinf", "cosf", "tanf", "fabsf",
    "floorf", "ceilf", "fmodf", "powf", "atan2f", "atanf", "acosf", "asinf", "sqrt", "sin", "cos", "rand",
    "srand", "abs", "atoi", "strchr", "memchr",
};

#ifdef _WIN32
static char **utf8_argv(int *argc)
{
    int n = 0;
    LPWSTR *w = CommandLineToArgvW(GetCommandLineW(), &n);
    char **out;
    if (!w) util_die("gen_patch_api: cannot read the command line");
    out = util_xcalloc((size_t)n + 1, sizeof *out);
    for (int i = 0; i < n; i++) {
        int len = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
        out[i] = util_xmalloc((size_t)(len > 0 ? len : 1));
        out[i][0] = '\0';
        if (len > 0) WideCharToMultiByte(CP_UTF8, 0, w[i], -1, out[i], len, NULL, NULL);
    }
    LocalFree(w);
    *argc = n;
    return out;
}
#endif

static void fail(const char *fmt, const char *a, const char *b)
{
    fputs("gen_patch_api: ", stderr);
    fprintf(stderr, fmt, a, b);
    fputc('\n', stderr);
    exit(1);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static bool is_libc(const char *name)
{
    for (size_t i = 0; i < sizeof LIBC / sizeof LIBC[0]; i++)
        if (!strcmp(name, LIBC[i])) return true;
    return false;
}

/* Run the target's nm on the host. Do not interpret paths as shell commands. */
static char *nm_output(const char *nm, const char *dc_o)
{
#ifdef _WIN32
    const char *argv[3] = {nm, "-u", dc_o};
    ProcResult res;
    char *err = NULL, *text;
    unsigned long winerr = 0;
    if (!proc_run(argv, 3, NULL, &res, &err, &winerr)) fail("cannot run %s: %s", nm, err ? err : "");
    if (res.code != 0) {
        char code[32];
        snprintf(code, sizeof code, "%d", res.code);
        fprintf(stderr, "%.*s", (int)res.err_len, res.err);
        fail("%s -u returned non-zero exit status %s", nm, code);
    }
    text = proc_text(res.out, res.out_len, NULL);
    proc_result_free(&res);
    free(err);
    return text;
#else
    int fds[2], status;
    pid_t pid, waited;
    ssize_t n;
    char buf[8192];
    StrBuf out;
    if (pipe(fds) != 0) fail("cannot run %s: %s", nm, strerror(errno));
    pid = fork();
    if (pid < 0) fail("cannot run %s: %s", nm, strerror(errno));
    if (pid == 0) {
        close(fds[0]);
        if (dup2(fds[1], STDOUT_FILENO) == -1) _exit(126);
        if (fds[1] != STDOUT_FILENO) close(fds[1]);
        execlp(nm, nm, "-u", dc_o, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    sb_init(&out);
    do {
        n = read(fds[0], buf, sizeof buf);
        if (n > 0) sb_putn(&out, buf, (size_t)n);
    } while (n > 0 || (n < 0 && errno == EINTR));
    if (n < 0) fail("cannot read %s: %s", nm, strerror(errno));
    close(fds[0]);
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) fail("cannot wait for %s: %s", nm, strerror(errno));
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        char code[32];
        snprintf(code, sizeof code, "%d", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        fail("%s -u returned non-zero exit status %s", nm, code);
    }
    return sb_take(&out);
#endif
}

/* read_undefined: the sorted set of the names nm lists as undefined, without the leading _ of a 32-bit Windows
 * object (underscore), the dc. ones, the ones that still start with _ and the C library's */
static StrList read_undefined(const char *nm, const char *dc_o, bool underscore)
{
    char *text = nm_output(nm, dc_o);
    StrList lines, syms = {0}, out = {0};
    lines = util_py_splitlines(text, false);
    for (size_t i = 0; i < lines.n; i++) {
        StrList parts = util_py_split_ws(lines.v[i]);
        if (parts.n >= 2 && !strcmp(parts.v[parts.n - 2], "U")) {
            const char *raw = parts.v[parts.n - 1];
            const char *name = underscore && raw[0] == '_' ? raw + 1 : raw;
            if (strncmp(name, "dc.", 3) && name[0] != '_' && !is_libc(name)) strlist_push(&syms, name);
        }
        strlist_free(&parts);
    }
    if (syms.n > 1) qsort(syms.v, syms.n, sizeof syms.v[0], cmp_str);
    for (size_t i = 0; i < syms.n; i++)
        if (!out.n || strcmp(out.v[out.n - 1], syms.v[i])) strlist_push(&out, syms.v[i]);
    strlist_free(&syms);
    strlist_free(&lines);
    free(text);
    return out;
}

/* fnv1a_names: FNV-1a over each name's bytes and a NUL after it */
static uint64_t fnv1a_names(const StrList *names)
{
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < names->n; i++) {
        for (const unsigned char *p = (const unsigned char *)names->v[i]; *p; p++) {
            h ^= *p;
            h *= 1099511628211ULL;
        }
        h *= 1099511628211ULL;
    }
    return h;
}

/* "\n".join(lines) */
static char *join(const StrList *lines)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < lines->n; i++) {
        if (i) sb_putc(&sb, '\n');
        sb_puts(&sb, lines->v[i]);
    }
    return sb_take(&sb);
}

static void add(StrList *l, const char *const *lines, size_t n)
{
    for (size_t i = 0; i < n; i++) strlist_push(l, lines[i]);
}

#define ADD(l, ...)                                                                                                    \
    do {                                                                                                               \
        static const char *const lines_[] = {__VA_ARGS__};                                                             \
        add((l), lines_, sizeof lines_ / sizeof lines_[0]);                                                            \
    } while (0)

static void addp(StrList *l, const char *fmt, ...) UTIL_PRINTF(2, 3);
static void addp(StrList *l, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    VEC_PUSH(l, sb_take(&sb));
}

/* make_thunks: dll_thunks.c, the DLL's exports and a jump per host function (it names the id only as a macro) */
static char *make_thunks(const StrList *syms, const char *prefix)
{
    StrList t = {0};
    char *text;
    ADD(&t, "/* generated by gen_patch_api.py -- do not edit */", "#include <stddef.h>", "#include \"naomi_host.h\"",
        "#include \"patch_api_gen.h\"", "", "extern const HOST_PROGRAM dc_program;",
        "const void* mvc2_api_fn[MVC2_HOST_API_FN_COUNT];", "",
        "static const char* const mvc2_api_names[MVC2_HOST_API_FN_COUNT] = {");
    for (size_t i = 0; i < syms->n; i++) addp(&t, "    \"%s\",", syms->v[i]);
    ADD(&t, "};", "", "__declspec(dllexport) const HOST_PROGRAM* mvc2_patch_bind(const MVC2_HOST_API* api) {",
        "    uint32_t i;", "    if (api == NULL || api->api_version != MVC2_HOST_API_VERSION) {",
        "        return NULL;", "    }",
        "    if (api->fn_count == MVC2_HOST_API_FN_COUNT && api->api_sym_hash == MVC2_HOST_API_SYM_HASH) {",
        "        for (i = 0; i < MVC2_HOST_API_FN_COUNT; i++) {", "            if (api->fn[i] == NULL) return NULL;",
        "            mvc2_api_fn[i] = api->fn[i];", "        }", "        return &dc_program;", "    }",
        "    if (api->resolve == NULL) {", "        return NULL;", "    }",
        "    for (i = 0; i < MVC2_HOST_API_FN_COUNT; i++) {",
        "        const void* p = api->resolve(mvc2_api_names[i]);", "        if (p == NULL) return NULL;",
        "        mvc2_api_fn[i] = p;", "    }", "    return &dc_program;", "}", "",
        "__declspec(dllexport) const char* mvc2_patch_id(void) {", "    return MVC2_DEFAULT_PATCH_ID;", "}", "",
        "__declspec(dllexport) int mvc2_patch_abi(void) {");
    addp(&t, "    return %d;     /* 2: training bridge; 3: get_settings/set_settings; 4: get_snapshot; "
         "5: dummy bypass/info + char_state; 6: turbo bypass; 7: training menu page; 8: fight rules; 9: the training menu's native side; 10: jukebox; 11: saved training settings; 12: a character's data read again; 13: the sizes of the structs an entry fills; 14: the training settings' table; 15: the punish and the phase of each fighter's attack */",
         MVC2_PATCH_ABI);
    ADD(&t, "}", "", "__asm__(\".text\\n\"");
    for (size_t i = 0; i < syms->n; i++) {
        addp(&t, "    \".globl %s%s\\n\"", prefix, syms->v[i]);
        addp(&t, "    \"%s%s:\\n\"", prefix, syms->v[i]);
        addp(&t, "    \"    jmp *(%smvc2_api_fn + %zu)\\n\"", prefix, i * 4);
    }
    ADD(&t, ");", "");
    text = join(&t);
    strlist_free(&t);
    return text;
}

#ifdef _WIN32
int main(void)
#else
int main(int argc, char **argv)
#endif
{
#ifdef _WIN32
    int argc;
    char **argv = utf8_argv(&argc);
#endif
    char *thunks, *text, hex[65], patch_id[64];
    const char *args[3], *nm, *dc_o, *outdir, *prefix;
    size_t nargs = 0, dc_len = 0;
    bool underscore = false;
    unsigned char *dc;
    uint64_t sym_hash;
    StrList syms, h = {0}, f = {0};
    Sha256 sha;
    unsigned char digest[32];
    struct {
        const char *name;
        char *text;
    } files[4];
    for (int i = 1; i < argc; i++) {
        if (!strncmp(argv[i], "--", 2)) {
            if (!strcmp(argv[i], "--underscore")) underscore = true;
        } else if (nargs < 3) {
            args[nargs++] = argv[i];
        } else {
            nargs++;
        }
    }
    if (nargs != 3) {
        fputs("usage: gen_patch_api.py NM DC_O OUTDIR [--underscore]\n", stderr);
        return 1;
    }
    nm = args[0];
    dc_o = args[1];
    outdir = args[2];

    if (!util_mkdirs(outdir)) fail("cannot create %s%s", outdir, "");
    syms = read_undefined(nm, dc_o, underscore);
    sym_hash = fnv1a_names(&syms);
    prefix = underscore ? "_" : "";
    thunks = make_thunks(&syms, prefix);

    /* compute_patch_id */
    dc = util_read_bytes(dc_o, &dc_len);
    if (!dc) fail("cannot read %s%s", dc_o, "");
    sha256_init(&sha);
    sha256_update(&sha, "dc.o", 5);
    sha256_update(&sha, dc, dc_len);
    sha256_update(&sha, "\0dll_thunks.c", 14);
    sha256_update(&sha, thunks, strlen(thunks));
    sha256_final(&sha, digest);
    sha256_hex(digest, hex);
    snprintf(patch_id, sizeof patch_id, "umvsc2-20000529-%.8s", hex);
    free(dc);

    ADD(&h, "/* generated by gen_patch_api.py -- do not edit */", "#ifndef PATCH_API_GEN_H", "#define PATCH_API_GEN_H",
        "#include <stdint.h>", "#define MVC2_HOST_API_VERSION 1u");
    addp(&h, "#define MVC2_HOST_API_FN_COUNT %zuu", syms.n);
    addp(&h, "#define MVC2_HOST_API_SYM_HASH 0x%016llXULL", (unsigned long long)sym_hash);
    addp(&h, "#define MVC2_DEFAULT_PATCH_ID \"%s\"", patch_id);
    ADD(&h, "", "typedef struct MVC2_HOST_API {", "    uint32_t api_version;", "    uint32_t fn_count;",
        "    uint64_t api_sym_hash;", "    const void* (*resolve)(const char* name);",
        "    const void* fn[MVC2_HOST_API_FN_COUNT];", "} MVC2_HOST_API;", "",
        "const MVC2_HOST_API* host_get_patch_api(void);", "#endif", "");

    ADD(&f, "/* generated by gen_patch_api.py -- do not edit */", "#include <stddef.h>", "#include <stdlib.h>",
        "#include <string.h>", "#include \"patch_api_gen.h\"", "");
    for (size_t i = 0; i < syms.n; i++) addp(&f, "extern void %s(void);", syms.v[i]);
    ADD(&f, "", "typedef struct API_ENTRY {", "    const char* name;", "    const void* ptr;", "} API_ENTRY;", "",
        "static const API_ENTRY api_lookup[MVC2_HOST_API_FN_COUNT] = {");
    for (size_t i = 0; i < syms.n; i++) addp(&f, "    { \"%s\", (const void*)%s },", syms.v[i], syms.v[i]);
    ADD(&f, "};", "", "static int api_cmp(const void* key, const void* elem) {",
        "    const char* name = (const char*)key;", "    const API_ENTRY* e = (const API_ENTRY*)elem;",
        "    return strcmp(name, e->name);", "}", "", "static const void* api_resolve(const char* name) {",
        "    const API_ENTRY* e;", "    if (name == NULL) return NULL;",
        "    e = (const API_ENTRY*)bsearch(name, api_lookup, MVC2_HOST_API_FN_COUNT, sizeof api_lookup[0], "
        "api_cmp);",
        "    return e != NULL ? e->ptr : NULL;", "}", "", "static const MVC2_HOST_API g_mvc2_host_api = {",
        "    MVC2_HOST_API_VERSION,", "    MVC2_HOST_API_FN_COUNT,", "    MVC2_HOST_API_SYM_HASH,", "    api_resolve,",
        "    {");
    for (size_t i = 0; i < syms.n; i++) addp(&f, "        (const void*)%s,", syms.v[i]);
    ADD(&f, "    }", "};", "", "const MVC2_HOST_API* host_get_patch_api(void) {", "    return &g_mvc2_host_api;", "}",
        "");

    files[0].name = "patch_api_gen.h";
    files[0].text = join(&h);
    files[1].name = "host_api_fill.c";
    files[1].text = join(&f);
    files[2].name = "dll_thunks.c";
    files[2].text = thunks;
    files[3].name = "patch_id.txt";
    files[3].text = util_xstrdup(patch_id);
    for (int i = 0; i < 4; i++) {
        char *path = util_path_join(outdir, files[i].name);
        text = files[i].text;
        if (!util_write_bytes(path, text, strlen(text))) fail("cannot write %s%s", path, "");
        free(path);
        free(text);
    }
    printf("gen_patch_api: %zu host functions, patch_id=%s\n", syms.n, patch_id);
    strlist_free(&syms);
    strlist_free(&h);
    strlist_free(&f);
#ifdef _WIN32
    for (int i = 0; i < argc; i++) free(argv[i]);
    free(argv);
#endif
    return 0;
}
