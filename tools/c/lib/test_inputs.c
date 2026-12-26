/* test_inputs: see test_inputs.h. */
#include "test_inputs.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "build_inputs.h"
#include "char_reach.h"
#include "code_hash.h"
#include "game_data.h"
#include "input_log.h"
#include "netplay_test.h"
#include "pl_dat_build.h"
#include "sha256.h"
#include "test_files.h"
#include "test_run.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define SETTLED (2 * 10000000LL) /* a file changed this shortly before it was hashed is hashed again next time */

#define BUILD_GAME TEST_BUILD_GAME
#define BUILD_TOOLS TEST_BUILD_TOOLS

typedef enum { HASH_OK, HASH_NONE, HASH_UNKNOWN } HashState;

typedef struct {
    char hex[65];
    HashState state;
    TestFileStamp stamp;
    int64_t at; /* when it was hashed; 0: never */
    unsigned round;
} Hashed;

typedef struct {
    BuildInputs in;
    bool ok;
    char *err; /* why not */
    unsigned round;
    VEC(size_t) chars;        /* in: the files that are a character's own by their names */
    StrList new_library;      /* the sources of LIBRARIES that it does not have, though it has others of their folder */
    unsigned new_library_round;
} List;

/* The last answer of data_problem for a character, with what it read: it holds while all of that is the same. */
typedef struct {
    bool known;
    char *problem;   /* NULL: none */
    StrList files;   /* "path<TAB>hash" */
    StrList folders; /* "path<TAB>pattern<TAB>hash of the names" */
} DataAnswer;

/* What was found of something in one round; many parts ask for the same. */
typedef struct {
    unsigned round; /* 0: never */
    char *problem;
} Told;
typedef struct {
    unsigned round;
    bool ok;
    StrList files;
} Listing;

/* The folders whose sources all go into a library of the tools. */
static const struct {
    const char *all, *but; /* as in tools/c/CMakeLists.txt */
} LIBRARIES[] = {{"tools/c/lib/*.c", NULL}, {"tools/c/editor/*.c", "tools/c/editor/*main.c"}};

struct TestTree {
    char *root, *memory;
    bool learned; /* something that memory does not have */
    DataAnswer data[CHAR_REACH_CHARS];
    Told data_told[CHAR_REACH_CHARS];
    unsigned round; /* goes up with every refresh */
    bool ran;
    StrMap hashes; /* "E" or "C" and the path: Hashed */
    StrMap lists;  /* the path of a build_inputs file: List */
    GameData data_files; /* the install's list */
    char *data_files_err; /* why it cannot be read */
    unsigned data_files_round;
    StrMap made; /* an installed file that the build made: twice the round it was compared in, and 1 when it is current */
    StrList files; /* what git knows of and what it does not ignore */
    unsigned files_round;
    StrMap folders;        /* 'F' or 'W' and the path of a folder: the Listing of its files, or of all files below it */
    StrList library[N(LIBRARIES)]; /* of files: the sources of each folder of LIBRARIES */
    unsigned library_round;
    StrList new_sources; /* of files: those of the game that the installed build's list does not have */
    unsigned new_sources_round;
    CharReach *reach; /* of the sources whose hash is reach_of */
    char reach_of[65];
    unsigned reach_round;
};

static void forget_answer(DataAnswer *a)
{
    free(a->problem);
    strlist_free(&a->files);
    strlist_free(&a->folders);
    memset(a, 0, sizeof *a);
}

/* ---- the memory ---- */

#define MEMORY_TITLE "MVC2TESTHASHES 1"

/* The second line of the memory file, this very program: another one may read code or data/ in another way, so only the
 * byte for byte hashes are taken from it. */
static char *memory_owner(void)
{
    wchar_t self[4096];
    char *path, hex[65] = "", *out;
    DWORD n = GetModuleFileNameW(NULL, self, 4096);
    if (!n || n >= 4096) return NULL;
    path = test_files_utf8(self);
    out = sha256_file(path, hex, NULL) ? test_files_format("X\t%s", hex) : NULL;
    free(path);
    return out;
}

/* Lines: the title; the program; "H key hash volume index size written changed at" for a file; "D id files folders problem" for an
 * answer ('-' before the problem, '+' for none) and its files (F) and folders (L); "R hash lines" for the reach of the sources
 * with that hash and its text (S); "E lines". A file of another form is as good as none. */
static void read_memory(TestTree *t)
{
    char *text = test_files_read_text(t->memory), *owner = memory_owner();
    StrList lines = {0};
    size_t n = 0;
    bool own;
    if (text && owner) lines = util_py_split(text, "\n");
    if (lines.n > 3 && strcmp(lines.v[0], MEMORY_TITLE) == 0 && util_startswith(lines.v[lines.n - 2], "E\t") &&
        strtoul(lines.v[lines.n - 2] + 2, NULL, 10) == lines.n - 2)
        n = lines.n - 2;
    own = n && strcmp(lines.v[1], owner) == 0;
    for (size_t i = 2; i < n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        if (f.n == 9 && strcmp(f.v[0], "H") == 0 && strlen(f.v[2]) == 64 && (own || f.v[1][0] == 'E')) {
            Hashed *h = util_xcalloc(1, sizeof *h);
            SmapVal old;
            memcpy(h->hex, f.v[2], 65);
            h->state = HASH_OK;
            h->stamp.volume = strtoull(f.v[3], NULL, 16);
            h->stamp.index = strtoull(f.v[4], NULL, 16);
            h->stamp.size = strtoull(f.v[5], NULL, 16);
            h->stamp.written = (int64_t)strtoull(f.v[6], NULL, 16);
            h->stamp.changed = (int64_t)strtoull(f.v[7], NULL, 16);
            h->at = (int64_t)strtoull(f.v[8], NULL, 16);
            if (smap_get(&t->hashes, f.v[1], &old)) free(old.p);
            smap_set(&t->hashes, f.v[1], smap_val_p(h));
        } else if (f.n == 5 && own && strcmp(f.v[0], "D") == 0) {
            unsigned long id = strtoul(f.v[1], NULL, 10), files = strtoul(f.v[2], NULL, 10), folders = strtoul(f.v[3], NULL, 10);
            if (id < CHAR_REACH_CHARS && files < n && folders < n && i + files + folders < n && files) {
                DataAnswer *a = &t->data[id];
                forget_answer(a);
                a->known = true;
                if (f.v[4][0] == '-') a->problem = util_xstrdup(f.v[4] + 1);
                for (size_t k = 0; k < files + folders; k++)
                    strlist_push(k < files ? &a->files : &a->folders, lines.v[++i] + 2);
            }
        } else if (f.n == 3 && own && strcmp(f.v[0], "R") == 0 && strlen(f.v[1]) == 64) {
            unsigned long count = strtoul(f.v[2], NULL, 10);
            if (count < n && i + count < n) {
                StrBuf sb;
                sb_init(&sb);
                while (count--) sb_puts(&sb, lines.v[++i] + 2), sb_putn(&sb, "\n", 1);
                char_reach_free(t->reach);
                t->reach = char_reach_parse(sb.s);
                memcpy(t->reach_of, f.v[1], sizeof t->reach_of);
                sb_free(&sb);
            }
        }
        strlist_free(&f);
    }
    strlist_free(&lines);
    free(text);
    free(owner);
}

static void write_memory(const TestTree *t)
{
    char *owner = memory_owner(), *tmp, *text;
    StrBuf sb;
    size_t it = 0, n = 2;
    const char *key;
    SmapVal v;
    if (!owner) return;
    sb_init(&sb);
    sb_printf(&sb, "%s\n%s\n", MEMORY_TITLE, owner);
    while (smap_next(&t->hashes, &it, &key, &v)) {
        const Hashed *h = v.p;
        if (h->state != HASH_OK || !h->at) continue;
        sb_printf(&sb, "H\t%s\t%s\t%llx\t%llx\t%llx\t%llx\t%llx\t%llx\n", key, h->hex, (unsigned long long)h->stamp.volume,
                  (unsigned long long)h->stamp.index, (unsigned long long)h->stamp.size,
                  (unsigned long long)h->stamp.written, (unsigned long long)h->stamp.changed, (unsigned long long)h->at);
        n++;
    }
    for (int c = 0; c < CHAR_REACH_CHARS; c++) {
        const DataAnswer *a = &t->data[c];
        if (!a->known || (a->problem && strpbrk(a->problem, "\t\r\n"))) continue;
        sb_printf(&sb, "D\t%d\t%zu\t%zu\t%s%s\n", c, a->files.n, a->folders.n, a->problem ? "-" : "+", a->problem ? a->problem : "");
        for (size_t i = 0; i < a->files.n; i++) sb_printf(&sb, "F\t%s\n", a->files.v[i]);
        for (size_t i = 0; i < a->folders.n; i++) sb_printf(&sb, "L\t%s\n", a->folders.v[i]);
        n += 1 + a->files.n + a->folders.n;
    }
    text = t->reach ? char_reach_text(t->reach) : NULL;
    if (text) {
        StrList lines = util_py_split(text, "\n"); /* the last one is empty */
        sb_printf(&sb, "R\t%s\t%zu\n", t->reach_of, lines.n - 1);
        for (size_t i = 0; i + 1 < lines.n; i++) sb_printf(&sb, "S\t%s\n", lines.v[i]);
        n += lines.n;
        strlist_free(&lines);
        free(text);
    }
    sb_printf(&sb, "E\t%zu\n", n);
    tmp = test_files_format("%s.%lx", t->memory, (unsigned long)GetCurrentProcessId());
    if (test_files_write(tmp, sb.s, sb.len)) {
        wchar_t *from = test_files_wide(tmp), *to = test_files_wide(t->memory);
        if (!MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING)) DeleteFileW(from); /* it only helps */
        free(from);
        free(to);
    }
    sb_free(&sb);
    free(tmp);
    free(owner);
}

TestTree *test_tree_open(const char *root, const char *memory)
{
    TestTree *t = util_xcalloc(1, sizeof *t);
    t->root = util_xstrdup(root);
    t->round = 1;
    smap_init(&t->hashes);
    smap_init(&t->lists);
    smap_init(&t->made);
    smap_init(&t->folders);
    if (memory) {
        t->memory = util_xstrdup(memory);
        read_memory(t);
    }
    return t;
}

void test_tree_close(TestTree *t)
{
    size_t it = 0;
    const char *key;
    SmapVal v;
    if (!t) return;
    if (t->memory && t->learned) write_memory(t);
    for (int c = 0; c < CHAR_REACH_CHARS; c++) {
        forget_answer(&t->data[c]);
        free(t->data_told[c].problem);
    }
    free(t->memory);
    while (smap_next(&t->hashes, &it, &key, &v)) free(v.p);
    for (it = 0; smap_next(&t->lists, &it, &key, &v);) {
        List *l = v.p;
        if (l->ok) build_inputs_free(&l->in);
        VEC_FREE(&l->chars);
        strlist_free(&l->new_library);
        free(l->err);
        free(l);
    }
    for (it = 0; smap_next(&t->folders, &it, &key, &v);) {
        strlist_free(&((Listing *)v.p)->files);
        free(v.p);
    }
    smap_free(&t->folders);
    for (size_t i = 0; i < N(LIBRARIES); i++) strlist_free(&t->library[i]);
    strlist_free(&t->new_sources);
    smap_free(&t->hashes);
    smap_free(&t->lists);
    smap_free(&t->made);
    game_data_free(&t->data_files);
    free(t->data_files_err);
    strlist_free(&t->files);
    char_reach_free(t->reach);
    free(t->root);
    free(t);
}

const char *test_tree_root(const TestTree *t)
{
    return t->root;
}

void test_tree_refresh(TestTree *t, bool ran)
{
    t->round++;
    t->ran = ran;
}

/* ---- git ---- */

bool test_inputs_git(const char *root, const char *const *args, size_t n, ProcResult *res, char **err)
{
    static const char *const LEAD_AWAY[] = {"GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR", "GIT_PREFIX",
                                            "GIT_NAMESPACE", "GIT_OBJECT_DIRECTORY", "GIT_CEILING_DIRECTORIES"};
    const char *argv[16] = {"git", "-C", root};
    StrList env = proc_env_current();
    ProcOptions opt = {0};
    char *why = NULL;
    bool ok;
    if (n > N(argv) - 3) util_die("too many arguments for git");
    for (size_t i = 0; i < n; i++) argv[3 + i] = args[i];
    for (size_t i = 0; i < N(LEAD_AWAY); i++) proc_env_remove(&env, LEAD_AWAY[i]);
    proc_env_set(&env, "GIT_OPTIONAL_LOCKS", "0");
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    ok = proc_run(argv, n + 3, &opt, res, &why, NULL);
    if (!ok) {
        *err = test_files_format("git cannot be started: %s", why ? why : "?");
    } else if (res->code != 0) {
        *err = test_files_format("git %s failed in %s: %.300s", args[0], root, res->err);
        proc_result_free(res);
        ok = false;
    }
    free(why);
    strlist_free(&env);
    return ok;
}

/* The files git tracks and the untracked ones it does not ignore, sorted. */
static bool tree_files(TestTree *t, char **err)
{
    static const char *const ARGS[] = {"ls-files", "-z", "--cached", "--others", "--exclude-standard"};
    ProcResult res;
    if (t->files_round == t->round) return true;
    if (!test_inputs_git(t->root, ARGS, N(ARGS), &res, err)) return false;
    strlist_free(&t->files);
    for (const char *p = res.out, *end = res.out + res.out_len; p < end; p += strlen(p) + 1)
        if (*p && p[strlen(p) - 1] != '/') strlist_push(&t->files, p); /* "wt/x/" is another checkout inside this one */
    proc_result_free(&res);
    t->files_round = t->round;
    return true;
}

/* The files of a folder, or all files below it (below), listed once in a round. NULL when it cannot be listed whole. */
static const StrList *files_of(TestTree *t, const char *dir, bool below)
{
    char *key = test_files_format("%c%s", below ? 'W' : 'F', dir);
    SmapVal v;
    Listing *l;
    if (!smap_get(&t->folders, key, &v)) {
        v = smap_val_p(util_xcalloc(1, sizeof *l));
        smap_set(&t->folders, key, v);
    }
    free(key);
    l = v.p;
    if (l->round != t->round) {
        strlist_free(&l->files);
        l->ok = below ? test_files_walk(dir, &l->files) : test_files_list(dir, false, &l->files);
        l->round = t->round;
    }
    return l->ok ? &l->files : NULL;
}

char *test_inputs_beside_main(const char *root, char **err)
{
    static const char *const ARGS[] = {"rev-parse", "--path-format=absolute", "--git-common-dir"};
    ProcResult res;
    char *git, *main_dir, *out = NULL;
    if (!test_inputs_git(root, ARGS, 3, &res, err)) return NULL;
    git = util_xstrndup(res.out, strcspn(res.out, "\r\n"));
    proc_result_free(&res);
    main_dir = np_parent(git);
    if (util_endswith(git, "/.git")) {
        out = np_parent(main_dir);
        if (strcmp(out, main_dir) == 0) {
            free(out);
            out = NULL;
        }
    }
    if (!out) *err = test_files_format("the main checkout of %s cannot be told: set MVC2_TEST_STORE", git);
    free(main_dir);
    free(git);
    return out;
}

/* ---- hashes ---- */

/* The hash of root/path. A file that changes while it is read is read again, and unknown when that goes on. */
static const Hashed *hash_of(TestTree *t, const char *path, CodeHashKind kind)
{
    char few[512], *key = few, *full;
    size_t len = strlen(path);
    SmapVal v;
    Hashed *h;
    if (len + 2 > sizeof few) key = util_xmalloc(len + 2);
    key[0] = kind == CODE_HASH_CODE ? 'C' : 'E';
    memcpy(key + 1, path, len + 1);
    if (!smap_get(&t->hashes, key, &v)) {
        v = smap_val_p(util_xcalloc(1, sizeof *h));
        smap_set(&t->hashes, key, v);
    }
    if (key != few) free(key);
    h = v.p;
    if (h->round == t->round) return h;
    h->round = t->round;
    full = test_files_join(t->root, path);
    for (int tries = 0;; tries++) {
        TestFileStamp before, after;
        int64_t at = test_files_now();
        TestFilesState state = test_files_look(full, &before);
        if (state != TEST_FILES_FILE) {
            h->state = state == TEST_FILES_NONE ? HASH_NONE : HASH_UNKNOWN;
            h->at = 0;
            break;
        }
        if (h->at && h->state == HASH_OK && before.changed && before.changed < h->at - SETTLED &&
            test_files_same(&before, &h->stamp))
            break;
        h->state = code_hash_file(full, kind, h->hex) && test_files_stamp(full, &after) && test_files_same(&before, &after)
                       ? HASH_OK
                       : HASH_UNKNOWN;
        h->stamp = before;
        h->at = at;
        t->learned = true;
        if (h->state == HASH_OK || tries == 2) break;
    }
    free(full);
    return h;
}

bool test_tree_hash(TestTree *t, const char *path, char hex[65], char **err)
{
    const Hashed *h = hash_of(t, path, CODE_HASH_EXACT);
    if (h->state == HASH_OK) memcpy(hex, h->hex, sizeof h->hex);
    else *err = test_files_format("%s %s", path, h->state == HASH_NONE ? "is not there" : "cannot be read");
    return h->state == HASH_OK;
}

/* ---- the inputs of one part ---- */

typedef struct {
    TestTree *t;
    VEC(TestInput) v;
    StrList stale, commands; /* the reasons; the commands that help */
    StrMap told;             /* what stale already names */
    StrList unbuilt_game, unbuilt_tools;
    StrBuf programs;
    char *err;
    bool shared_done;
    bool chars_done[CHAR_REACH_CHARS], data_done[CHAR_REACH_CHARS];
} Taker;

static bool fail(Taker *k, const char *fmt, ...) UTIL_PRINTF(2, 3);
static bool fail(Taker *k, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    if (k->err) return false;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    k->err = sb_take(&sb);
    return false;
}

/* The hash of an input, or the word that stands for one. */
static void put_hex(char out[65], const char *s, size_t n)
{
    if (n > 64) n = 64;
    memcpy(out, s, n);
    out[n] = '\0';
}

static void add(Taker *k, const char *kind, const char *path, const char *hex)
{
    TestInput in;
    size_t n = strlen(kind), m = strlen(path);
    in.name = util_xmalloc(n + m + 2);
    memcpy(in.name, kind, n);
    in.name[n] = ':';
    memcpy(in.name + n + 1, path, m + 1);
    put_hex(in.hex, hex, strlen(hex));
    VEC_PUSH(&k->v, in);
}

static void stale(Taker *k, const char *command, const char *fmt, ...) UTIL_PRINTF(3, 4);
static void stale(Taker *k, const char *command, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    bool known = false;
    if (k->t->ran) return;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    if (!smap_get(&k->told, sb.s, NULL)) {
        smap_set(&k->told, sb.s, smap_val_i(1));
        strlist_push(&k->stale, sb.s);
    }
    sb_free(&sb);
    for (size_t i = 0; i < k->commands.n; i++) known |= strcmp(k->commands.v[i], command) == 0;
    if (!known) strlist_push(&k->commands, command);
}

static List *list_of(TestTree *t, const char *path)
{
    SmapVal v;
    List *l;
    if (!smap_get(&t->lists, path, &v)) {
        v = smap_val_p(util_xcalloc(1, sizeof *l));
        smap_set(&t->lists, path, v);
    }
    l = v.p;
    if (l->round != t->round) {
        char *full = test_files_join(t->root, path);
        if (l->ok) build_inputs_free(&l->in);
        free(l->err);
        l->err = NULL;
        memset(&l->in, 0, sizeof l->in);
        if (test_files_state(full) == TEST_FILES_NONE) {
            l->ok = false;
            l->err = test_files_format("there is no %s, so nothing is known about that build", path);
        } else {
            l->ok = build_inputs_read(full, &l->in, &l->err);
        }
        VEC_FREE(&l->chars);
        for (size_t i = 0; l->ok && i < l->in.n; i++)
            if (char_reach_family(l->in.v[i].path) >= 0) VEC_PUSH(&l->chars, i);
        l->round = t->round;
        free(full);
    }
    return l;
}

/* One source of a build's list: the list's hash is the input, and the tree must have the same. One that the program holds
 * nothing of is no input; but after an edit of it only a build can tell whether that is still so. */
static bool add_source(Taker *k, const char *kind, const BuildInput *in, bool game)
{
    StrList *unbuilt = game ? &k->unbuilt_game : &k->unbuilt_tools;
    const char *command = game ? BUILD_GAME : BUILD_TOOLS;
    const Hashed *h;
    if (!in->spare) add(k, kind, in->path, in->hex);
    if (k->t->ran) return true;
    if (in->unsure) {
        stale(k, command, "%s changed during the build: build again%s", in->path, game ? " and install" : "");
        return true;
    }
    h = hash_of(k->t, in->path, code_hash_kind_of(in->path));
    if (h->state == HASH_UNKNOWN) return fail(k, "%s cannot be read", in->path);
    if (h->state == HASH_OK && strcmp(h->hex, in->hex) == 0) return true;
    for (size_t i = 0; i < unbuilt->n; i++)
        if (strcmp(unbuilt->v[i], in->path) == 0) return true;
    strlist_push(unbuilt, in->path);
    return true;
}

static bool add_program(Taker *k, const BuildInput *program, const char *path, const char *command, const char *reason)
{
    const Hashed *h = hash_of(k->t, path, CODE_HASH_EXACT);
    if (h->state == HASH_UNKNOWN) return fail(k, "%s cannot be read", path);
    sb_printf(&k->programs, "%s\t%s\n", path, h->state == HASH_OK ? h->hex : TEST_ABSENT);
    if (h->state != HASH_OK || strcmp(h->hex, program->hex) != 0) stale(k, command, "%s: %s", path, reason);
    return true;
}

/* ---- installed files ---- */

static _Thread_local jmp_buf died;
static _Thread_local char died_of[512];

static void on_die(const char *msg)
{
    snprintf(died_of, sizeof died_of, "%s", msg);
    longjmp(died, 1);
}

/* Whether everything that an answer was made from is as it was. */
static bool answer_holds(TestTree *t, const DataAnswer *a)
{
    bool ok = a->known;
    for (size_t i = 0; ok && i < a->files.n; i++) {
        const char *tab = strchr(a->files.v[i], '\t');
        char *path = util_xstrndup(a->files.v[i], (size_t)(tab - a->files.v[i]));
        const Hashed *h = hash_of(t, path, CODE_HASH_EXACT);
        ok = h->state != HASH_UNKNOWN && strcmp(h->state == HASH_OK ? h->hex : TEST_ABSENT, tab + 1) == 0;
        free(path);
    }
    for (size_t i = 0; ok && i < a->folders.n; i++) {
        StrList f = util_py_split(a->folders.v[i], "\t");
        char *full = test_files_join(t->root, f.v[0]), *dir = test_files_ansi(full), hex[65] = "";
        if (dir && f.n == 3) input_log_hash_dir(dir, f.v[1], hex);
        ok = f.n == 3 && strcmp(hex, f.v[2]) == 0;
        free(full);
        free(dir);
        strlist_free(&f);
    }
    return ok;
}

/* A path of the log below the repository, or NULL. Malloc'ed. */
static char *below_root(const TestTree *t, const char *noted)
{
    char *path = proc_utf8_from_ansi(noted), *out = NULL;
    size_t n = strlen(t->root);
    if (_strnicmp(path, t->root, n) == 0 && path[n] == '/' && !strchr(path, '\t')) out = util_xstrdup(path + n + 1);
    free(path);
    return out;
}

/* Keeps an answer with the files and folder listings that it came from. A read outside the repository, or a file that
 * changed meanwhile, and it is not kept. */
static void keep_answer(TestTree *t, DataAnswer *a, const InputLog *log, const char *problem)
{
    bool ok = !input_log_tag_count(log) && !input_log_value_count(log);
    forget_answer(a);
    for (size_t i = 0; ok && i < input_log_file_count(log); i++) {
        const char *noted = input_log_file_at(log, i);
        char *path = below_root(t, noted), *line;
        long long size0, size1;
        unsigned long long time0, time1;
        const Hashed *h = path ? hash_of(t, path, CODE_HASH_EXACT) : NULL;
        input_log_file_state(noted, &size1, &time1);
        ok = h && h->state != HASH_UNKNOWN && input_log_file_recorded(log, noted, &size0, &time0) && size0 == size1 && time0 == time1;
        if (ok) {
            line = test_files_format("%s\t%s", path, h->state == HASH_OK ? h->hex : TEST_ABSENT);
            VEC_PUSH(&a->files, line);
        }
        free(path);
    }
    for (size_t i = 0; ok && i < input_log_dir_count(log); i++) {
        const char *dir, *pattern, *hash;
        char *path, *line;
        input_log_dir_at(log, i, &dir, &pattern, &hash);
        path = below_root(t, dir);
        ok = path != NULL;
        if (ok) {
            line = test_files_format("%s\t%s\t%s", path, pattern, hash);
            VEC_PUSH(&a->folders, line);
        }
        free(path);
    }
    a->known = ok && a->files.n;
    if (a->known && problem) a->problem = util_xstrdup(problem);
    if (!a->known) forget_answer(a);
    t->learned = true;
}

/* Is the installed data of a character what data/ makes? Else why not, malloc'ed: "" when it differs. */
static char *find_data_problem(TestTree *t, int id, const char *path)
{
    static _Thread_local void (*hook)(const char *);
    char *full = test_files_join(t->root, path), *dat = test_files_ansi(full), *root = test_files_ansi(t->root);
    char why[1024] = "", *out = NULL;
    static _Thread_local InputLog *log;
    static _Thread_local int depth;
    PlDatBuild b;
    free(full);
    if (answer_holds(t, &t->data[id])) {
        free(dat);
        free(root);
        return t->data[id].problem ? util_xstrdup(t->data[id].problem) : NULL;
    }
    if (!dat || !root) {
        free(dat);
        free(root);
        return util_xstrdup("its folder has a name that the reader of data/ cannot open");
    }
    log = input_log_new();
    depth = input_log_depth();
    input_log_reset_states(); /* this look reads every file anew */
    input_log_push(log);
    hook = util_die_hook;
    util_die_hook = on_die;
    if (setjmp(died)) {
        util_die_hook = hook;
        input_log_pop_to(depth);
        input_log_free(log);
        return util_xstrdup(died_of);
    }
    if (!pl_dat_build_char(root, id, dat, &b, why, sizeof why)) {
        out = util_xstrdup(*why ? why : "data/ cannot be built");
    } else {
        if (b.differs) out = util_xstrdup("");
        pl_dat_build_free(&b);
    }
    util_die_hook = hook;
    input_log_pop_to(depth);
    keep_answer(t, &t->data[id], log, out);
    input_log_free(log);
    free(dat);
    free(root);
    return out;
}

/* The same, looked at once in a round. NULL when there is no problem. */
static const char *data_problem(TestTree *t, int id, const char *path)
{
    Told *told = &t->data_told[id];
    if (told->round != t->round) {
        free(told->problem);
        told->problem = find_data_problem(t, id, path);
        told->round = t->round;
    }
    return told->problem;
}

/* PLXX_DAT.BIN: XX, or -1 */
static int data_of(const char *name)
{
    unsigned id = 0;
    char again[32];
    if (strlen(name) != 12 || sscanf(name + 2, "%2x", &id) != 1 || id >= CHAR_REACH_CHARS) return -1;
    snprintf(again, sizeof again, "PL%02X_DAT.BIN", id);
    return _stricmp(again, name) == 0 ? (int)id : -1;
}

/* The install's list of its data files, read once in a round. NULL when it is damaged. */
static const GameData *data_files_of(TestTree *t)
{
    if (t->data_files_round != t->round) {
        char *dist = test_files_join(t->root, TEST_DIST);
        game_data_free(&t->data_files);
        free(t->data_files_err);
        t->data_files_err = NULL;
        game_data_read(dist, &t->data_files, &t->data_files_err);
        t->data_files_round = t->round;
        free(dist);
    }
    return t->data_files_err ? NULL : &t->data_files;
}

/* A file that the build made is current when it was written after everything it is made from, as for ninja, and the
 * installed one is a copy of it. A source that is not there does not count: a fighter's palette sections are optional. */
static bool compare_made(Taker *k, const GameDataFile *file, const Hashed *installed)
{
    char *full = test_files_join(k->t->root, file->built);
    const Hashed *h = hash_of(k->t, file->built, CODE_HASH_EXACT);
    TestFileStamp own, s;
    bool ok = h->state == HASH_OK && strcmp(h->hex, installed->hex) == 0 && test_files_stamp(full, &own);
    for (size_t i = 0; ok && i < file->sources.n; i++) {
        char *path = test_files_join(k->t->root, file->sources.v[i]);
        if (test_files_state(path) != TEST_FILES_NONE) ok = test_files_stamp(path, &s) && s.written < own.written;
        free(path);
    }
    free(full);
    return ok;
}

/* The answer of a round is kept: many parts can read the same files. */
static bool check_made(Taker *k, const GameDataFile *file, const Hashed *installed)
{
    SmapVal v;
    bool ok;
    if (smap_get(&k->t->made, file->installed, &v) && v.i / 2 == k->t->round) return v.i % 2 != 0;
    ok = compare_made(k, file, installed);
    smap_set(&k->t->made, file->installed, smap_val_i((int64_t)k->t->round * 2 + ok));
    return ok;
}

/* Is an installed data file what the sources make now? Only the files of the list's folders are looked at. */
static bool check_data_file(Taker *k, const char *name, const Hashed *installed)
{
    const GameData *data = data_files_of(k->t);
    const GameDataFile *file;
    const Hashed *from;
    if (!data) {
        stale(k, BUILD_GAME, "%s", k->t->data_files_err);
        return true;
    }
    if (!game_data_covers(data, name)) return true;
    file = game_data_find(data, name);
    if (!data->listed) {
        stale(k, BUILD_GAME, "there is no %s/%s, which says what %s is made from: build and install first", TEST_DIST, GAME_DATA_FILE, name);
    } else if (!file) {
        stale(k, BUILD_GAME, "the build does not install %s any more: build and install, or delete it", name);
    } else if (file->built) {
        if (!check_made(k, file, installed))
            stale(k, BUILD_GAME, "the installed %s is not made from its sources as they are: build and install first", name);
    } else {
        from = hash_of(k->t, file->sources.v[0], CODE_HASH_EXACT);
        if (from->state == HASH_UNKNOWN) return fail(k, "%s cannot be read", file->sources.v[0]);
        if (from->state != HASH_OK || strcmp(from->hex, installed->hex) != 0)
            stale(k, BUILD_GAME, "the installed build does not have your change to %s: install first", file->sources.v[0]);
    }
    return true;
}

/* An installed file, by its path below ports/build-dist. */
static bool add_installed(Taker *k, const char *name)
{
    char *path = test_files_format("%s/%s", TEST_DIST, name);
    const Hashed *h = hash_of(k->t, path, CODE_HASH_EXACT);
    int id = util_startswith(name, "disc/") ? data_of(name + 5) : -1;
    bool ok = h->state != HASH_UNKNOWN || fail(k, "%s cannot be read", path);
    if (ok) add(k, "dist", name, h->state == HASH_OK ? h->hex : TEST_ABSENT);
    if (!ok || h->state != HASH_OK || k->t->ran) {
        /* nothing more to say */
    } else if (id >= 0 && !k->data_done[id]) {
        k->data_done[id] = true;
        if (id < 0x18 || id > 0x1a) { /* the install never builds the data of Abyss */
            const char *why = data_problem(k->t, id, path);
            if (why && !*why)
                stale(k, BUILD_GAME, "the installed %s is not what data/ makes: install first", name + 5);
            else if (why)
                stale(k, BUILD_GAME, "the installed %s cannot be compared with data/ (%s): install first", name + 5, why);
        }
    } else if (id < 0) {
        ok = check_data_file(k, name, h);
    }
    free(path);
    return ok;
}

/* A file beside the main checkout, such as the netplay server's program, which no worktree has. */
static bool add_beside(Taker *k, const char *what)
{
    char *why = NULL, *above = test_inputs_beside_main(k->t->root, &why), *path, hex[65] = TEST_ABSENT;
    TestFilesState state;
    bool ok;
    if (!above) {
        ok = fail(k, "%s", why);
        free(why);
        return ok;
    }
    path = test_files_join(above, what);
    state = test_files_state(path);
    ok = state == TEST_FILES_NONE || (state == TEST_FILES_FILE && sha256_file(path, hex, NULL)) || fail(k, "%s cannot be read", path);
    if (ok) add(k, "beside", what, hex);
    free(path);
    free(above);
    return ok;
}

/* The installed files a pattern fits, or the one it names. */
static bool add_dist(Taker *k, const char *what)
{
    char *dir;
    const StrList *files = NULL;
    TestFilesState state;
    bool ok = true;
    size_t found = 0;
    if (!test_files_is_pattern(what)) return add_installed(k, what);
    dir = test_files_join(k->t->root, TEST_DIST);
    { /* from the last folder that the pattern names whole */
        size_t cut = strcspn(what, "*?");
        char *head;
        while (cut && what[cut - 1] != '/') cut--;
        head = util_xstrndup(what, cut);
        if (cut) {
            char *below;
            head[cut - 1] = '\0';
            below = test_files_join(dir, head);
            free(dir);
            dir = below;
            head[cut - 1] = '/';
        }
        state = test_files_state(dir);
        if (state == TEST_FILES_FOLDER && (files = files_of(k->t, dir, true)) == NULL) ok = fail(k, "%s cannot be listed", dir);
        else if (state == TEST_FILES_UNKNOWN) ok = fail(k, "%s cannot be looked at", dir);
        else if (state == TEST_FILES_FOLDER) {
            for (size_t i = 0; ok && i < files->n; i++) {
                char *name = test_files_format("%s%s", head, files->v[i]);
                if (test_files_match(what, name, true)) {
                    ok = add_installed(k, name);
                    found++;
                }
                free(name);
            }
        }
        free(head);
    }
    if (ok && !found) add(k, "dist", what, TEST_ABSENT);
    free(dir);
    return ok;
}

/* ---- the game ---- */

/* Which characters' files are shared, for the sources as they are now. The reader takes most of a second, so it runs
 * again only when one of them changed. */
static bool take_reach(Taker *k, const BuildInputs *built)
{
    TestTree *t = k->t;
    StrBuf sb;
    char hex[65], *err = NULL;
    const Hashed *h;
    if (t->reach && t->reach_round && (t->ran || t->reach_round == t->round)) return true; /* 0: the memory's, not compared yet */
    sb_init(&sb);
    for (size_t i = 0; i < built->n; i++) {
        h = hash_of(t, built->v[i].path, code_hash_kind_of(built->v[i].path));
        if (h->state == HASH_UNKNOWN) {
            sb_free(&sb);
            return fail(k, "%s cannot be read", built->v[i].path);
        }
        sb_printf(&sb, "%s\t%s\n", built->v[i].path, h->state == HASH_OK ? h->hex : TEST_ABSENT);
    }
    h = hash_of(t, CHAR_REACH_CALLS, CODE_HASH_EXACT);
    sb_printf(&sb, "%s", h->state == HASH_OK ? h->hex : TEST_ABSENT);
    sha256_hex_of(sb.s, sb.len, hex);
    sb_free(&sb);
    if (h->state == HASH_UNKNOWN) return fail(k, "%s cannot be read", CHAR_REACH_CALLS);
    if (!t->reach || strcmp(hex, t->reach_of) != 0) {
        BuildInputs there = *built; /* a source that is gone is not read; add_source tells about it */
        there.v = util_xcalloc(built->n + 1, sizeof *there.v);
        there.n = 0;
        for (size_t i = 0; i < built->n; i++)
            if (hash_of(t, built->v[i].path, code_hash_kind_of(built->v[i].path))->state == HASH_OK)
                there.v[there.n++] = built->v[i];
        char_reach_free(t->reach);
        t->reach = char_reach_new(t->root, &there, &err);
        free(there.v);
        if (!t->reach) {
            fail(k, "which files belong to one character cannot be told: %s", err ? err : "?");
            free(err);
            return false;
        }
        memcpy(t->reach_of, hex, sizeof hex);
        t->learned = true;
    }
    t->reach_round = t->round;
    return true;
}

/* A new source in a folder the build compiles whole: the build does not know it, and it may take another's place. */
static bool check_new_sources(Taker *k, const BuildInputs *built)
{
    TestTree *t = k->t;
    if (t->ran) return true;
    if (!tree_files(t, &k->err)) return false;
    if (t->new_sources_round != t->round) { /* built is the installed build's list, one in a round */
        StrMap known;
        strlist_free(&t->new_sources);
        smap_init(&known);
        for (size_t i = 0; i < built->n; i++) smap_set(&known, built->v[i].path, smap_val_i(1));
        for (size_t i = 0; i < t->files.n; i++) {
            const char *f = t->files.v[i];
            if ((test_files_match("src/*.c", f, false) || test_files_match("src/dc/*.c", f, false) ||
                 test_files_match("include/*.h", f, false)) &&
                !smap_get(&known, f, NULL) && hash_of(t, f, CODE_HASH_CODE)->state != HASH_NONE)
                strlist_push(&t->new_sources, f);
        }
        smap_free(&known);
        t->new_sources_round = t->round;
    }
    for (size_t i = 0; i < t->new_sources.n; i++) strlist_push(&k->unbuilt_game, t->new_sources.v[i]);
    return true;
}

#define GAME_LIST TEST_DIST "/build_inputs.txt"

/* The installed build's list; NULL when it says nothing (k->stale has the reason) or on an error. */
static const BuildInputs *game_build(Taker *k)
{
    const List *l = list_of(k->t, GAME_LIST);
    if (l->ok) return &l->in;
    if (k->t->ran) fail(k, "%s", l->err);
    else stale(k, BUILD_GAME, "%s: build and install first", l->err);
    return NULL;
}

/* What every part that plays the game has: the options, the programs, and a look at new sources. */
static bool add_game_build(Taker *k, const BuildInputs *built)
{
    static const char NOT_THIS[] = "the installed program is not the one this list describes: build and install again";
    if (k->shared_done) return true;
    k->shared_done = true;
    add(k, "game", "the compiler and its options", built->options);
    if (!built->nprograms) return fail(k, "%s/build_inputs.txt names no program", TEST_DIST);
    for (size_t i = 0; i < built->nprograms; i++) {
        const BuildInput *x = &built->programs[i];
        char *path = util_endswith(x->path, ".dll") ? test_files_format("%s/patches/%s/%s", TEST_DIST, built->patch_id, x->path)
                                                    : test_files_format("%s/%s", TEST_DIST, x->path);
        bool ok = add_program(k, x, path, BUILD_GAME, NOT_THIS);
        free(path);
        if (!ok) return false;
    }
    return check_new_sources(k, built) && take_reach(k, built);
}

static bool add_shared(Taker *k, const BuildInputs *built)
{
    char *dir = test_files_join(k->t->root, TEST_DIST), *disc = test_files_join(dir, "disc");
    const StrList *files = NULL;
    bool ok = true;
    for (size_t i = 0; ok && i < built->n; i++)
        if (char_reach_shared(k->t->reach, built->v[i].path)) ok = add_source(k, "game", &built->v[i], true);
    if (ok && (files = files_of(k->t, dir, false)) == NULL) ok = fail(k, "%s cannot be listed", TEST_DIST);
    for (size_t i = 0; ok && i < files->n; i++)
        if (test_files_match("*.dll", files->v[i], true)) ok = add_installed(k, files->v[i]);
    if (ok && test_files_state(disc) == TEST_FILES_NONE) {
        stale(k, BUILD_GAME, "there is no %s/disc: put the game's data there and install", TEST_DIST);
    } else if (ok) {
        ok = (files = files_of(k->t, disc, true)) != NULL || fail(k, "%s/disc cannot be listed", TEST_DIST);
        for (size_t i = 0; ok && i < files->n; i++) {
            char *name = test_files_format("disc/%s", files->v[i]);
            if (data_of(files->v[i]) < 0) ok = add_installed(k, name);
            free(name);
        }
    }
    free(dir);
    free(disc);
    return ok;
}

static bool add_char(Taker *k, const BuildInputs *built, int id)
{
    const List *l = list_of(k->t, GAME_LIST); /* built is its */
    bool uses[CHAR_REACH_CHARS], ok = true;
    char data[32], *path;
    if (k->chars_done[id]) return true;
    k->chars_done[id] = true;
    char_reach_chars(k->t->reach, id, uses);
    uses[id] = true;
    for (size_t i = 0; ok && i < l->chars.n; i++) {
        const BuildInput *in = &built->v[l->chars.v[i]];
        if (uses[char_reach_family(in->path)]) ok = add_source(k, "game", in, true);
    }
    snprintf(data, sizeof data, "disc/PL%02X_DAT.BIN", (unsigned)id);
    path = test_files_format("%s/%s", TEST_DIST, data);
    if (ok && hash_of(k->t, path, CODE_HASH_EXACT)->state == HASH_NONE && !(id >= 0x18 && id <= 0x1a)) /* Abyss: add_installed */
        stale(k, BUILD_GAME, "there is no installed %s: put the game's data into %s/disc and install", data + 5, TEST_DIST);
    free(path);
    return ok && add_installed(k, data);
}

static bool add_game(Taker *k, const TestDef *t, const char *part, const char *what)
{
    const BuildInputs *built = game_build(k);
    if (!built) return !k->err;
    if (!add_game_build(k, built)) return false;
    if (strcmp(what, "shared") == 0) return add_shared(k, built);
    if (strcmp(what, "team") == 0) {
        bool members[CHAR_REACH_CHARS];
        if (!test_registry_team(t, part, members, NULL)) return fail(k, "no team for part %s", part);
        for (int c = 0; c < CHAR_REACH_CHARS; c++)
            if (members[c] && !add_char(k, built, c)) return false;
        return true;
    }
    if (strcmp(what, "all") == 0) {
        for (int c = 0; c < CHAR_REACH_CHARS; c++)
            if (!add_char(k, built, c)) return false;
        return true;
    }
    return add_char(k, built, (int)strtol(what + 5, NULL, 16)); /* char/XX */
}

/* ---- tools and files ---- */

/* The sources of LIBRARIES that the list of a program does not have, though it has others of their folder. */
static void find_new_library_sources(TestTree *t, const BuildInputs *built, StrList *out)
{
    strlist_free(out);
    for (size_t l = 0; l < N(LIBRARIES); l++) {
        StrMap known;
        smap_init(&known);
        for (size_t i = 0; i < built->n; i++)
            if (test_files_match(LIBRARIES[l].all, built->v[i].path, false)) smap_set(&known, built->v[i].path, smap_val_i(1));
        for (size_t i = 0; smap_len(&known) && i < t->library[l].n; i++) {
            const char *f = t->library[l].v[i];
            if (!smap_get(&known, f, NULL) && hash_of(t, f, CODE_HASH_CODE)->state != HASH_NONE) strlist_push(out, f);
        }
        smap_free(&known);
    }
}

/* A new source in a folder whose sources all go into a library: the linker may take it in another's place. It counts for
 * the programs that link that library, whose lists name files of the folder. */
static bool check_new_library_sources(Taker *k, List *list)
{
    const BuildInputs *built = &list->in;
    TestTree *t = k->t;
    if (t->ran) return true;
    if (!tree_files(t, &k->err)) return false;
    if (t->library_round != t->round) {
        for (size_t l = 0; l < N(LIBRARIES); l++) {
            strlist_free(&t->library[l]);
            for (size_t i = 0; i < t->files.n; i++)
                if (test_files_match(LIBRARIES[l].all, t->files.v[i], false) &&
                    !(LIBRARIES[l].but && test_files_match(LIBRARIES[l].but, t->files.v[i], false)))
                    strlist_push(&t->library[l], t->files.v[i]);
        }
        t->library_round = t->round;
    }
    if (list->new_library_round != t->round) {
        find_new_library_sources(t, built, &list->new_library);
        list->new_library_round = t->round;
    }
    for (size_t i = 0; i < list->new_library.n; i++) {
        bool told = false;
        for (size_t j = 0; j < k->unbuilt_tools.n; j++) told |= strcmp(k->unbuilt_tools.v[j], list->new_library.v[i]) == 0;
        if (!told) strlist_push(&k->unbuilt_tools, list->new_library.v[i]);
    }
    return true;
}

static bool add_tool(Taker *k, const char *tool)
{
    char *list = test_files_format("%s/build_inputs/%s.txt", TEST_TOOLS, tool), *exe = test_files_format("%s.exe", tool);
    char *path = test_files_format("%s/%s", TEST_TOOLS, exe), *kind = test_files_format("tool %s", tool);
    List *l = list_of(k->t, list);
    bool ok = true, named = false;
    if (!l->ok) {
        if (k->t->ran) ok = fail(k, "%s", l->err);
        else stale(k, BUILD_TOOLS, "%s: build first", l->err);
    } else {
        add(k, kind, "the compiler and its options", l->in.options);
        for (size_t i = 0; ok && i < l->in.nprograms; i++) {
            if (strcmp(l->in.programs[i].path, exe) != 0) continue;
            named = true;
            ok = add_program(k, &l->in.programs[i], path, BUILD_TOOLS,
                             "the built program is not the one its list describes: build again");
        }
        if (ok && !named) ok = fail(k, "%s does not name %s", list, exe);
        for (size_t i = 0; ok && i < l->in.n; i++) ok = add_source(k, kind, &l->in.v[i], false);
        ok = ok && check_new_library_sources(k, l);
    }
    free(list);
    free(exe);
    free(path);
    free(kind);
    return ok;
}

static bool add_file(Taker *k, const char *path)
{
    const Hashed *h = hash_of(k->t, path, CODE_HASH_EXACT);
    if (h->state == HASH_UNKNOWN) return fail(k, "%s cannot be read", path);
    add(k, "file", path, h->state == HASH_OK ? h->hex : TEST_ABSENT);
    return true;
}

/* The files of the tree that a pattern fits, or the one it names. */
static bool add_files(Taker *k, const char *what)
{
    size_t before = k->v.n;
    if (!test_files_is_pattern(what)) {
        if (hash_of(k->t, what, CODE_HASH_EXACT)->state == HASH_NONE) return fail(k, "it reads file:%s, and there is no such file", what);
        return add_file(k, what);
    }
    if (!tree_files(k->t, &k->err)) return false;
    for (size_t i = 0; i < k->t->files.n; i++)
        if (test_files_match(what, k->t->files.v[i], false) && !add_file(k, k->t->files.v[i])) return false;
    return k->v.n > before || fail(k, "it reads file:%s, and there is no such file", what);
}

bool test_inputs_is_tool(const char *root, const char *word)
{
    static const char *const WAYS[] = {"tools/c/cmd/%s.c", TEST_TOOLS "/%s.exe", TEST_TOOLS "/build_inputs/%s.txt"};
    bool found = false;
    if (strpbrk(word, "/\\:.{")) return false;
    for (size_t i = 0; i < N(WAYS); i++) {
        char *name = util_replace(WAYS[i], "%s", word), *path = test_files_join(root, name);
        found |= test_files_state(path) != TEST_FILES_NONE;
        free(name);
        free(path);
    }
    return found;
}

/* What the run line itself names is read too, whatever the reads lines say: its program, when it is one of tools/c, and
 * the scripts and files of the repository. */
static bool add_run_line(Taker *k, const TestDef *t, const char *part)
{
    static const char *const SCRIPTS[] = {".cmd", ".bat", ".ps1", ".py", ".js", ".mjs", ".sh", ".exe"};
    char *line = test_registry_fill(t->run, "part", part);
    StrList words = test_registry_words(line);
    bool ok = true;
    add(k, "registry", "its run line", "");
    sha256_hex_of(line, strlen(line), k->v.v[k->v.n - 1].hex);
    for (size_t i = 0; ok && i < words.n; i++) {
        char *w = test_files_join("", words.v[i]);
        const char *path = util_startswith(w, "{root}/") ? w + 7 : w;
        bool script = false;
        if (i == 0 && test_inputs_is_tool(k->t->root, w)) {
            ok = add_tool(k, w);
        } else if (util_startswith(path, TEST_TOOLS "/") && util_endswith(path, ".exe") && !strchr(path + sizeof TEST_TOOLS, '/')) {
            char *tool = util_xstrndup(path + sizeof TEST_TOOLS, strlen(path + sizeof TEST_TOOLS) - 4);
            ok = add_tool(k, tool); /* by its sources: two builds of them differ in their bytes */
            free(tool);
        } else if (!strpbrk(path, "{:*?") && path[0] != '/' && path[0] != '-') {
            const Hashed *h;
            for (size_t e = 0; e < N(SCRIPTS); e++) script |= util_endswith(path, SCRIPTS[e]);
            if ((script && (i > 0 || strchr(path, '/'))) || strchr(path, '/')) {
                h = hash_of(k->t, path, CODE_HASH_EXACT);
                if (h->state == HASH_OK) ok = add_file(k, path);
                else if (script) ok = fail(k, "its run line names %s, and there is no such file", path);
            }
        }
        free(w);
    }
    for (size_t i = 0; ok && i < t->runners.n; i++) { /* {runner}: all of them, so that every part has the same inputs */
        if (i && strcmp(t->runners.v[i], t->runners.v[i - 1]) == 0) continue;
        if (test_registry_traced(t, part) && strcmp(t->runners.v[i], test_registry_runner(t, part)) != 0) continue;
        ok = add_tool(k, t->runners.v[i]);
    }
    strlist_free(&words);
    free(line);
    return ok;
}

static void add_text(Taker *k, const char *name, const char *text)
{
    char hex[65];
    sha256_hex_of(text, strlen(text), hex);
    add(k, "registry", name, hex);
}

static void add_registry(Taker *k, const TestDef *t, const char *part)
{
    StrList settings = test_run_settings(t, part);
    const char *passes = test_registry_passes(t, part);
    char *text = strlist_join(&settings, "\n"), judge[32], *team = NULL;
    bool members[CHAR_REACH_CHARS];
    snprintf(judge, sizeof judge, "%d", TEST_JUDGE_VERSION);
    add_text(k, "how a run is judged", judge);
    add_text(k, "its kind", t->kind == TEST_KIND_CHECK ? "check" : "measurement");
    add_text(k, "its needs", t->needs ? t->needs : "");
    add_text(k, "the settings of its runs", text);
    test_registry_team(t, part, members, &team);
    add_text(k, "its team", team ? team : "");
    if (passes) add_text(k, "the log line of a pass", passes);
    free(team);
    free(text);
    strlist_free(&settings);
}

static void tell_unbuilt(Taker *k, const StrList *files, bool game)
{
    StrBuf sb;
    if (!files->n) return;
    sb_init(&sb);
    for (size_t i = 0; i < files->n && i < 3; i++) sb_printf(&sb, "%s%s", i ? ", " : "", files->v[i]);
    if (files->n > 3) sb_printf(&sb, " and %zu more", files->n - 3);
    if (game) stale(k, BUILD_GAME, "the installed build does not have your change to %s: build and install first", sb.s);
    else stale(k, BUILD_TOOLS, "the built tools do not have your change to %s: build first", sb.s);
    sb_free(&sb);
}

static int by_name(const void *a, const void *b)
{
    return strcmp(((const TestInput *)a)->name, ((const TestInput *)b)->name);
}

static void make_key(TestInputs *in)
{
    char *text = test_inputs_text(in->v, in->n);
    sha256_hex_of(text, strlen(text), in->key);
    free(text);
}

bool test_inputs_of(TestTree *tree, const TestDef *t, const char *part, TestInputs *out, char **err)
{
    Taker k = {.t = tree};
    bool ok, traced = test_registry_traced(t, part);
    size_t n = 0;
    memset(out, 0, sizeof *out);
    *err = NULL;
    smap_init(&k.told);
    sb_init(&k.programs);
    add_registry(&k, t, part);
    ok = add_run_line(&k, t, part);
    if (!t->reads.n && !traced) ok = ok && add_files(&k, "**");
    for (size_t i = 0; ok && !traced && i < t->reads.n; i++) {
        char *read = test_registry_fill(t->reads.v[i], "part", part);
        const char *what = strchr(read, ':') + 1;
        if (util_startswith(read, "game:")) ok = add_game(&k, t, part, what);
        else if (util_startswith(read, "tool:")) ok = add_tool(&k, what);
        else if (util_startswith(read, "dist:")) ok = add_dist(&k, what);
        else if (util_startswith(read, "beside:")) ok = add_beside(&k, what);
        else ok = add_files(&k, what);
        free(read);
    }
    if (ok) {
        tell_unbuilt(&k, &k.unbuilt_game, true);
        tell_unbuilt(&k, &k.unbuilt_tools, false);
        qsort(k.v.v, k.v.n, sizeof *k.v.v, by_name);
        for (size_t i = 0; i < k.v.n; i++) { /* two reads can name one file */
            if (n && strcmp(k.v.v[n - 1].name, k.v.v[i].name) == 0) free(k.v.v[i].name);
            else k.v.v[n++] = k.v.v[i];
        }
        out->v = k.v.v;
        out->n = n;
        make_key(out);
        sha256_hex_of(k.programs.s, k.programs.len, out->programs);
        if (k.stale.n) {
            char *reasons = strlist_join(&k.stale, "\n"), *commands = strlist_join(&k.commands, "\n");
            out->stale = test_files_format("%s\n\n%s", reasons, commands);
            free(reasons);
            free(commands);
        }
    } else {
        for (size_t i = 0; i < k.v.n; i++) free(k.v.v[i].name);
        VEC_FREE(&k.v);
        *err = k.err ? k.err : util_xstrdup("its inputs cannot be told");
    }
    strlist_free(&k.stale);
    strlist_free(&k.commands);
    strlist_free(&k.unbuilt_game);
    strlist_free(&k.unbuilt_tools);
    smap_free(&k.told);
    sb_free(&k.programs);
    return ok;
}

/* ---- what a suite read, by its runner's list ---- */

static bool from_list(const char *name)
{
    return util_startswith(name, "read:") || util_startswith(name, "list:");
}

bool test_inputs_declared(const TestInput *v, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (util_startswith(v[i].name, "file:") || util_startswith(v[i].name, "dist:")) return true;
    return false;
}

static void push_input(TestInputs *in, char *name, const char *hex)
{
    in->v = util_xrealloc(in->v, (in->n + 1) * sizeof *in->v);
    in->v[in->n].name = name;
    put_hex(in->v[in->n++].hex, hex, strlen(hex));
}

bool test_inputs_add_list(TestInputs *in, const char *file, char **err)
{
    char *text = test_files_read_text(file);
    TestInput *v = NULL;
    size_t n = 0;
    bool ok = false;
    *err = NULL;
    if (!text) {
        *err = util_xstrdup("the runner wrote no list of what it read");
    } else if (util_startswith(text, "no list: ")) {
        *err = test_files_format("nobody can tell what it read: %.*s", (int)strcspn(text + 9, "\r\n"), text + 9);
    } else if (!util_startswith(text, "reads\n") || !test_inputs_parse(text + 6, &v, &n)) {
        *err = util_xstrdup("the runner's list of what it read cannot be understood");
    } else {
        ok = true;
        for (size_t i = 0; i < n; i++) {
            ok &= from_list(v[i].name);
            push_input(in, v[i].name, v[i].hex);
        }
        if (!ok) *err = util_xstrdup("the runner's list of what it read has something else in it");
        qsort(in->v, in->n, sizeof *in->v, by_name);
        make_key(in);
    }
    free(v);
    free(text);
    return ok;
}

/* The hash of the names in a folder: the text after "list:". It is looked up once in a round. */
static const char *names_now(TestTree *t, const char *what)
{
    char *key = test_files_format("L%s", what), *full, *dir;
    const char *pattern = strrchr(what, '/');
    SmapVal v;
    Hashed *h;
    if (!smap_get(&t->hashes, key, &v)) {
        v = smap_val_p(util_xcalloc(1, sizeof *h)); /* its time stays 0, so that the memory does not keep it */
        smap_set(&t->hashes, key, v);
    }
    free(key);
    h = v.p;
    if (h->round == t->round) return h->hex;
    h->round = t->round;
    key = pattern ? util_xstrndup(what, (size_t)(pattern - what)) : NULL;
    full = key ? test_files_join(t->root, key) : util_xstrdup(t->root);
    dir = test_files_ansi(full);
    h->state = dir ? HASH_OK : HASH_UNKNOWN;
    if (dir) input_log_hash_dir(dir, pattern ? pattern + 1 : what, h->hex);
    else snprintf(h->hex, sizeof h->hex, "?");
    free(key);
    free(full);
    free(dir);
    return h->hex;
}

static const char *read_now(TestTree *t, const char *path)
{
    const Hashed *h = hash_of(t, path, CODE_HASH_EXACT);
    char *full;
    bool folder;
    if (h->state != HASH_UNKNOWN) return h->state == HASH_OK ? h->hex : TEST_ABSENT;
    full = test_files_join(t->root, path);
    folder = test_files_state(full) == TEST_FILES_FOLDER;
    free(full);
    return folder ? "folder" : "?"; /* '?': nothing that a result was made from */
}

void test_inputs_again(TestTree *tree, const TestInputs *known, const TestInput *then, size_t n, TestInputs *out)
{
    memset(out, 0, sizeof *out);
    memcpy(out->programs, known->programs, sizeof out->programs);
    for (size_t i = 0; i < known->n; i++) push_input(out, util_xstrdup(known->v[i].name), known->v[i].hex);
    for (size_t i = 0; i < n; i++) {
        const char *what = then[i].name + 5;
        if (from_list(then[i].name))
            push_input(out, util_xstrdup(then[i].name), then[i].name[0] == 'r' ? read_now(tree, what) : names_now(tree, what));
    }
    qsort(out->v, out->n, sizeof *out->v, by_name);
    make_key(out);
}

bool test_inputs_may_fit(TestTree *tree, const TestInputs *known, const char *text)
{
    size_t k = 0;
    char *name = NULL;
    size_t room = 0;
    bool ok = true;
    for (const char *p = text, *end; ok && *p; p = end + 1) {
        const char *tab = strchr(p, '\t'), *now;
        size_t n, m;
        end = strchr(p, '\n');
        if (!end || !tab || tab > end) break; /* no whole line: the reader of the record tells */
        n = (size_t)(tab - p);
        m = (size_t)(end - tab) - 1;
        if (n + 1 > room) {
            room = n + 256;
            name = util_xrealloc(name, room);
        }
        memcpy(name, p, n);
        name[n] = '\0';
        if (from_list(name)) {
            now = name[0] == 'r' ? read_now(tree, name + 5) : names_now(tree, name + 5);
        } else { /* both are sorted, so what is known comes in its order */
            ok = k < known->n && strcmp(known->v[k].name, name) == 0;
            now = ok ? known->v[k++].hex : "";
        }
        ok = ok && strlen(now) == m && memcmp(now, tab + 1, m) == 0;
    }
    free(name);
    return ok;
}

void test_inputs_free(TestInputs *in)
{
    for (size_t i = 0; i < in->n; i++) free(in->v[i].name);
    free(in->v);
    free(in->stale);
    memset(in, 0, sizeof *in);
}

/* ---- as text ---- */

char *test_inputs_text(const TestInput *v, size_t n)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        sb_puts(&sb, v[i].name);
        sb_putn(&sb, "\t", 1);
        sb_puts(&sb, v[i].hex);
        sb_putn(&sb, "\n", 1);
    }
    return sb_take(&sb);
}

bool test_inputs_parse(const char *text, TestInput **v, size_t *n)
{
    VEC(TestInput) all = {0};
    bool ok = true;
    for (const char *p = text, *end; ok && *p; p = end + 1) {
        const char *tab = strchr(p, '\t');
        TestInput in;
        end = strchr(p, '\n');
        ok = end && tab && tab < end && tab > p && (size_t)(end - tab) - 1 < sizeof in.hex;
        if (!ok) break;
        in.name = util_xstrndup(p, (size_t)(tab - p));
        put_hex(in.hex, tab + 1, (size_t)(end - tab) - 1);
        VEC_PUSH(&all, in);
    }
    if (!ok) {
        for (size_t i = 0; i < all.n; i++) free(all.v[i].name);
        VEC_FREE(&all);
    }
    *v = all.v;
    *n = all.n;
    return ok;
}

char *test_inputs_diff(const TestInput *a, size_t na, const TestInput *b, size_t nb)
{
    char *first = NULL, *out;
    size_t more = 0;
    for (size_t i = 0, j = 0; i < na || j < nb;) {
        int c = i >= na ? 1 : j >= nb ? -1 : strcmp(a[i].name, b[j].name);
        const char *how = NULL, *name;
        if (c == 0 && strcmp(a[i].hex, b[j].hex) != 0)
            how = strcmp(b[j].hex, TEST_ABSENT) == 0 ? "is gone" : strcmp(a[i].hex, TEST_ABSENT) == 0 ? "is there now" : "changed";
        else if (c < 0) how = "is no longer read";
        else if (c > 0) how = "is new";
        if (how && util_startswith(c > 0 ? b[j].name : a[i].name, "list:")) how = c ? how : "has other files";
        name = strchr(c > 0 ? b[j].name : a[i].name, ':') + 1;
        if (c <= 0) i++;
        if (c >= 0) j++;
        if (!how) continue;
        if (!first) first = test_files_format("%s %s", name, how);
        else more++;
    }
    if (!first || !more) return first;
    out = test_files_format("%s, and %zu more", first, more);
    free(first);
    return out;
}
