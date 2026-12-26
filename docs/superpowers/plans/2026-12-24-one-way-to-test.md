# One way to test, measure and review: implementation plan

> **For agentic workers:** Carry out this plan task by task per the `delegation` skill. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One program, `mvc2_test`, starts every test and measurement of this repo, answers from recorded results while nothing they depend on has changed, and refuses redundant or over-long runs unless given a reason.

**Architecture:** A C program in `tools/c` reads one small registry file per test, works out what the test depends on by content, looks the result up in a store shared by all worktrees, and otherwise runs it (through the PC's queue when long). Every build writes down what it was made from, so results belong to what really ran. The refusal in the old programs is switched on last.

**Tech Stack:** C11 (32-bit MinGW gcc, CMake, Ninja), the `mvc2tools` library, Windows job objects.

**Spec:** `docs/superpowers/specs/2026-12-24-one-way-to-test-design.md`. Read both.

## Global Constraints

- Windows; `C:\msys64\mingw32\bin` first on the PATH. `tools/c` builds with zero warnings. New `lib/*.c` and `cmd/*.c` files are globbed by `tools/c/CMakeLists.txt`; a command is one file.
- Every module and command gets a page in `tools/c/docs/lib/` or `tools/c/docs/cmd/` and one row in `tools/c/README.md`, written one sentence a line.
- Every commit runs `mod_version bump`, starts its subject with the version and is followed by `mod_version tag` (`AGENTS.md`). Workers never commit; the supervisor does. No AI co-author lines.
- Tests are end-to-end only. The one new test program is `tools/c/cmd/test_mvc2_test.c`; every report has `## Results` (the same for the same inputs) and `## Run metadata`.
- Builds and long runs go through the PC's queue. Everything runs hidden, without focus, at Below Normal priority.
- Abyss (ids `18`, `19`, `1a`) is out of scope: no part is made for them.
- Defaults from the spec: limit 5 minutes for a test that sets none; `tools-full` 15 minutes; probe 25 seconds; stop at 3 times the expected processor time; hung after 60 s without processor time; queue above 10 seconds; expected time is the middle of the last three runs; traces for the newest 3 records of a part; store at most 5 GB.
- **Unknown means rerun.** Where the program cannot tell, a result does not stand.
- Exit codes of `mvc2_test`: 0 pass, 1 the test failed, 2 usage error, 3 refused, 4 could not run (no result).
- Work in a worktree of its own (`feat/one-way-to-test`), not in the shared main checkout. Builds run behind Ultron's jobs with `HEAVY_PRIO=20` (the user, 2026-12-24).

## Decisions this plan adds to the spec

- **One hashing code.** The port build and the front door must give a file the same hash, so the code lives in `tools/c/lib` and is also compiled into the host tools the port build makes for itself (`tools/c/host/CMakeLists.txt`). No Python copy.
- **Stale character data is found by building it.** `pl_dat_build_char` (`lib/pl_dat_build.c`) builds a character's data in memory and compares it with the installed file, so the installed file's bytes are the input and no list of `data/` files is needed. This also catches a file the move editor has patched.
- **`--versus-rec-check` is never refused.** The trainers in `rl-ai/` start their workers with it.
- **The suites start coarse.** `input_log` misses reads made on other threads, by child programs and behind caches that note nothing. So `tools-fast` is one part (about 5 s in all) and `tools-full` declares whole folders first; Task 10 narrows it suite by suite where the log can be trusted.
- **A program is tied to its list.** `build_inputs.txt` also holds the hash of the finished programs. Without that, an install that could not replace a running game would leave the old game beside the new list.
- **Inputs are taken twice:** when the run is about to start (after the queue slot and the part's lock are held) and after it ended. Any difference means no record.
- **A measurement's record holds rows, not a verdict.** The accepted file is not in the key; pass or fail is worked out at each look by comparing the stored rows with today's accepted file. So `accept` needs no run, and a merge that brings other accepted rows is judged again without one.
- **The standing teams make some characters expensive.** Characters 00, 05 and 27 stand in every measuring run and 06 beside 27. A change to 00, 05 or 27 makes the whole cast due (about two and a half minutes); any other character's own files make one part due.
- **The accepted rows are out of date.** Against `tools/movelist_measured`, today's game differs in 44 rows and has 8 more that are not tracked, in 25 characters. Task 7 lists them; the user decides before they are accepted.

## Review Focus

1. A source file saved while the build runs, or an install that could not replace a running game: the build must be called unusable, not recorded as holding the edit (Task 2).
2. A checkout or store path with a space or an accented letter: everything works the same (Task 4).
3. Two sessions start the same part in the same second: one runs, the other gets its result; if the first is killed, the second runs it (Task 4).
4. A measuring run that exits 0 but wrote fewer rows than it had jobs, or only `UNSELECTABLE` rows: no result is recorded (Task 7).
5. The PC sleeps or is fully loaded during a run: the run is not taken for hung or over-long (Task 5).

## Files

| File | Responsibility |
|---|---|
| `tools/c/lib/code_hash.{c,h}` | The content hash of a file, exact or as code (comments and blanks reduced) |
| `tools/c/lib/build_inputs.{c,h}` | What a Ninja build read; writes and reads `build_inputs.txt` |
| `tools/c/host/build_inputs_main.c` | The host program the port build runs |
| `tools/c/lib/char_reach.{c,h}` | Which files belong to which character, and which are shared |
| `tools/c/lib/test_registry.{c,h}` | Reads `tests/registry/*.txt` |
| `tools/c/lib/test_inputs.{c,h}` | Turns a part's `reads` into named hashes and a key |
| `tools/c/lib/test_store.{c,h}` | Records, locks, times, the override log, cleaning up |
| `tools/c/lib/game_run.{c,h}` | A run folder and one hidden game run with the standard settings |
| `tools/c/lib/test_run.{c,h}` | Decides what is due, refuses, queues, runs, records |
| `tools/c/lib/proc.{c,h}` | Gains processor time, its limits and a priority class |
| `tools/c/cmd/mvc2_test.c` | The command line and its messages |
| `tools/c/cmd/test_mvc2_test.c` | The end-to-end test, on a made-up repository |
| `tests/registry/*.txt`, `tests/character_calls.txt` | The registered tests; the reviewed calls from shared code into character files |
| `docs/TESTING.md` | The one page for people and agents |

---

## Stage 1: results that stand

### Task 1: The hash of a file

**Files:** Create `tools/c/lib/code_hash.c`, `code_hash.h`, `tools/c/cmd/test_mvc2_test.c`; modify `tools/c/host/CMakeLists.txt`.

**Interfaces:**
- Consumes: `sha256_*` (`lib/sha256.h`), `np_mkdtemp`, `np_rmtree`, `np_repo_root`, `np_fmt` (`lib/netplay_test.h`).
- Produces: `typedef enum { CODE_HASH_EXACT, CODE_HASH_CODE } CodeHashKind;`
  `bool code_hash_text(const char *text, size_t len, char hex[65]);`
  `bool code_hash_file(const char *path_utf8, CodeHashKind kind, char hex[65]);`
  `CodeHashKind code_hash_kind_of(const char *path);` (`.c .h .cpp .hpp .inc` are code, everything else exact)

- [x] **Step 1: Write the test program with its first section, `hash`.** Take the shape of `cmd/test_env_list.c` (`--report FILE`, `check()`, the two report sections). Arguments name sections to run; none runs all. The assertions, on files it writes itself:

```c
same("int a; /* x */\n", "int a;   /* y, longer */\n");
same("int a;\r\n", "int a;\n");
same("int a;\n\n\n// end\n", "int a;\n");
differ("int a;\n", "int b;\n");
differ("f(\"%s/*\", d); a();\n/* */", "f(\"%s/*\", d); b();\n/* */");   /* a comment mark inside a string */
differ("c = '\"'; /* x */ a();\n", "c = '\"'; /* x */ b();\n");           /* a quote as a character */
differ("p = \"a  b\";\n", "p = \"a b\";\n");                              /* blanks inside a string count */
differ("a = b+ +c;\n", "a = b++c;\n");                                    /* a blank between tokens stays */
differ("#define A 1\nint b;\n", "#define A 1 int b;\n");                  /* a line end after a # line counts */
```

- [-] **Step 2: Build and run it: `tools/c/build/test_mvc2_test.exe hash`.** Expected: the build fails, `code_hash.h` is missing. (Not run: test and module were written together while builds were on hold.)
- [x] **Step 3: Implement the module.** One pass over the bytes with the states code, string, character, line comment, block comment. A comment becomes one blank; a run of blanks or line ends becomes one blank, but the line ends before and after a preprocessor line stay; a backslash before a line end joins the lines; bytes in strings and characters are kept as they are. Hash the result. A text it cannot be sure of (an unclosed string, a raw string, a name such as `__LINE__` or `assert`; the list is in `code_hash.c`) is hashed byte for byte. An unreadable file returns false.
- [x] **Step 4: Run again.** Expected: `overall: PASS`, exit 0.
- [x] **Step 5: Add `code_hash.c` to the host tools' sources, write the module's page and README row, commit** (`feat: a file's hash can leave out comments and blanks`).

### Task 2: Every build says what it was made from

**Files:** Create `tools/c/lib/build_inputs.c`, `build_inputs.h`, `tools/c/host/build_inputs_main.c`; modify `tools/c/host/CMakeLists.txt`, `tools/c/CMakeLists.txt`, `ports/CMakeLists.txt` (`mvc2_executable`, the host tool targets near `PORT_CODEGEN_TARGETS`, the install section).

**Interfaces:**
- Consumes: Task 1.
- Produces:
```c
typedef struct { char *path; char hex[65]; bool unsure; } BuildInput;     /* path relative to the repository, '/' */
typedef struct { BuildInput *v; size_t n; BuildInput *programs; size_t nprograms; char options[65]; char patch_id[64]; } BuildInputs;
bool build_inputs_collect(const char *root, const char *build_dir, const char *output, BuildInputs *out, char **err);
bool build_inputs_write(const char *path, const BuildInputs *in);         /* only when the text changes */
bool build_inputs_read(const char *path, BuildInputs *out, char **err);
void build_inputs_free(BuildInputs *in);
/* several programs of one build folder: build_graph_open, build_graph_collect, build_graph_close (build_inputs.h) */
```
- `build_inputs.txt`: first line `MVC2BUILDINPUTS 1`, then `O<TAB>hash of compiler and options`, `P<TAB>patch id` (the port only), `X<TAB>hash<TAB>file name` for each finished program (for the port `mvc2dc.exe` and the patch's `dc_game.dll`), and one line `I<TAB>hash<TAB>path` or `U<TAB>hash<TAB>path` per file, sorted by path, closed by `E<TAB>count`.

- [x] **Step 1: Add the section `build` to the test program.** It writes a small Ninja project (two C files, one header, one generated file) in a folder with a blank in its name, builds it with the installed `ninja` and `gcc`, collects, and asserts:
  - all four sources are listed, the header too, and nothing outside the project;
  - the same project built in a second folder gives the same file but for the `X` lines;
  - changing a comment changes no hash; changing the header's code changes the header's line only;
  - a source saved while its own slow compile runs is listed as `U` (a stand-in compiler that waits before it writes);
  - a header edited before a build, with a generator that leaves its unchanged output alone, is **not** `U` after that build;
  - a file cut off before its `E` line is refused by `build_inputs_read`.
- [-] **Step 2: Run `test_mvc2_test.exe build`.** Expected: FAIL to build, `build_inputs.h` is missing. (Not run: test and module were written together.)
- [x] **Step 3: Implement.** Walk back from `output` over the edges of `build.ninja`; add for each object its record in `.ninja_deps` (format version 4), read directly, never with `ninja -t deps`, which may rewrite the file during a build. Add the inputs of the edge that regenerates `build.ninja`. Keep files under the repository; leave out `VERSION`, the generated files that only carry it (`gen/mod_version.c`, `mvc2dc.rc`), and everything under the build folder, whose own inputs the walk reaches. `options` is the hash of the compiler's version line and of the flags, defines and link flags of every edge walked, with the repository and build paths replaced by `<root>` and `<build>`. Mark a file `U` when its last write is later than the time `.ninja_log` holds for an edge that read it (for a compile, when it started). The time of the output file itself is no measure: `fmac.py` and `game_id.py` leave an unchanged output alone, so it stays older than its inputs. The host program adds `lib/sha256.c` and its hash library itself, as `gen_patch_api` does. Leave out `ports/build-deps`, which worktrees borrow from the main checkout: SDL counts as the installed DLL (Task 4).
- [x] **Step 4: Run again.** Expected: PASS.
- [x] **Step 5: Attach it.** In the port: a target `mvc2_build_inputs`, `ALL`, always run, depending on `mvc2dc`, that calls the host program and writes `ports/build/build_inputs.txt`; the install copies it beside `mvc2dc.exe` after the program itself. The host generators' own sources are inputs too. In `tools/c`: the same target after all programs, writing `<build>/build_inputs/<program>.txt` for each, `tools_c_tests`, `move_editor_tests` and `measure_cli_fixture` included. The module names in the `.tsv` files are read at configure time, so add those files to `CMAKE_CONFIGURE_DEPENDS`.
- [x] **Step 6: Prove it on the real build** (queue): build twice; the second writes nothing. Expected in `ports/build/build_inputs.txt`: `src/pl_main.c` (which the build compiles from a rewritten copy), `include/pl_work.h`, `ports/port/data/fmac_dc.tsv`; not `VERSION`; no `U` line. Record how long the step takes; above 3 s, keep hashes by path, size and time in the build folder.
- [x] **Step 7: Docs and commit** (`feat: a build lists what it was made from`).

### Task 3: Which files are a character's

**Files:** Create `tools/c/lib/char_reach.c`, `char_reach.h`, `tests/character_calls.txt`.

**Interfaces:**
- Consumes: `BuildInputs` (Task 2). It has a reader of its own: `csrc_strip_comments` does not know strings, and the build's edit tables (`ports/port/data/board_reads.tsv`) make references too (`2b` uses `2c`).
- Produces:
```c
int char_reach_family(const char *repo_path);     /* the character of a file by its name, or -1 */
typedef struct CharReach CharReach;
CharReach *char_reach_new(const char *root, const BuildInputs *built, char **err);
bool char_reach_shared(const CharReach *r, const char *repo_path);
void char_reach_chars(const CharReach *r, int char_id, bool out[59]);   /* the character and those its files name */
void char_reach_free(CharReach *r);
```

- [x] **Step 1: Add the section `reach`,** on the real sources:

```c
family("src/s_pl05.c", 0x05); family("src/pls1e_00b.c", 0x1e); family("src/shl2d_00.c", 0x2d);
family("include/pl05_def.h", 0x05); family("ports/port/game/shl23_00_host.c", 0x23);
family("src/set08_00.c", -1); family("src/dm08_00.c", -1); family("src/at03_ef0.c", -1); family("src/s_play.c", -1);
shared("src/pl_dmg.c"); shared("src/pls38_02.c"); shared("src/pls28_00.c"); shared("src/shl04_04.c");
shared("src/shl2c_03.c"); shared("src/s_pl27.c"); shared("src/pls03_mirror.c");
not_shared("src/s_pl05.c"); not_shared("src/pls05_01.c");
reaches(0x1d, 0x1c); reaches(0x39, 0x07); reaches(0x3a, 0x10); not_reaches(0x05, 0x00);
```
  And on a made-up tree: a new call from a shared file into `src/pls05_01.c` that is not in `character_calls.txt` makes that file shared.
- [-] **Step 2: Run it.** Expected: FAIL to build. (Not run: test and module were written together.)
- [x] **Step 3: Implement.** Families: `src/s_plXX.c`, `src/plsXX_*`, `src/shlXX_*`, `include/plXX_*`, `include/shlXX_*`, `ports/port/game/shlXX_*`, XX from `00` to `3a`. A character's file is shared when a shared file names one of its functions or variables in a call that `character_calls.txt` does not list, when a shared file includes it (20 headers today), or when a shared character file names it. Names come from the definitions, never from a prefix: `pl04_voice_req` and its like are defined in `src/sound.c`.
- [x] **Step 4: Fill `tests/character_calls.txt`,** one line per call: caller file, caller function, callee, and what guards it. The reviewed ones: `pl_work_init` and `pl_char_init` (`src/pl_sub.c`), `sel_tbl_set` (`src/sel_label.c`, whose names are pasted together by a macro, so its line names them all), `pl_appear_move`, `pl_color_set`, `sp_ok_common_ck`, `fly_start3_init`, `abyss_damage`, `hit_box_ck` for `pl2d_ray_hit`, and `dc_training_set_char_state` (`src/dc/training_api.c`). Its two Morrigan calls are not listed: their test for Morrigan lies in her own file. Each line holds its guard's text; a line whose call or guard is gone is an error.
- [x] **Step 5: Run again.** Expected: PASS, and the report lists every shared character file with the reason.
- [x] **Step 6: Docs and commit** (`feat: the tools know which files belong to one character`).

### Task 4: The registry, the inputs, the store, and `run`, `need`, `show`

**Files:** Create `tools/c/lib/test_registry.{c,h}`, `test_inputs.{c,h}`, `test_store.{c,h}`, `test_run.{c,h}`, `tools/c/cmd/mvc2_test.c`; modify `ports/port/env/host_env.c`, `ports/ENV.md`.

**Interfaces:**
- Consumes: Tasks 1 to 3.
- Produces:
```c
typedef struct { char *name, *asks, *run, *accepted, *needs; StrList reads, parts, teams; int kind, when, jobs; bool alone; long limit_s; } TestDef;
bool test_registry_load(const char *root, TestDef **defs, size_t *n, char **err);

typedef struct { char *name; char hex[65]; } TestInput;
typedef struct { TestInput *v; size_t n; char key[65]; char programs[65]; char *stale; } TestInputs;   /* stale: why the build cannot be used, or NULL */
bool test_inputs_of(const char *root, const TestDef *t, const char *part, TestInputs *out, char **err);

typedef enum { TEST_PASS, TEST_FAIL } TestVerdict;
bool test_store_open(const char *root, TestStore **out, char **err);
bool test_store_find(TestStore *s, const char *test, const char *part, const char *key, TestRecord *out);
bool test_store_last(TestStore *s, const char *test, const char *part, TestRecord *out);
bool test_store_lock(TestStore *s, const char *test, const char *part, const char *key);   /* waits */
bool test_store_put(TestStore *s, const TestRecord *r, const char *files_dir);

int test_run_main(const TestRunOptions *o);     /* need and run share the plan it makes */
```
- As built, `test_inputs_of` takes a tree (`test_tree_open`) instead of a root, so that parts share the hashes; `lib/test_files` holds the path and pattern helpers the modules share. The headers are the reference.
- Registry format: as in the spec, section 2. `#` starts a comment after a blank, `reads` may repeat, `{part}`, `{out}`, `{root}` and `{dist}` (the part's run folder) are replaced, an unknown word on the left is an error that names file and line. `team` is the line for all parts, `team XX` the one for a part that differs. A test with several parts at once that starts the game must use `{dist}`, else the file is refused.

- [x] **Step 1: Add the section `stand`.** A made-up repository (`VERSION`, `git init`, one commit, a blank and an accented letter in its path) with a registry of three tests whose commands are small `cmd` scripts that append a line to a counter file, and a hand-written `build_inputs.txt`. Each case asserts the counter as well as the exit code:

| Case | Expected |
|---|---|
| `run a` twice | runs once; the second says `STANDS`, exit 0 |
| a test that fails, twice | runs once; exit 1 both times |
| change a file only part `x` reads | `need` lists `a/x` with that file's name and nothing else |
| comment edit in a `game:` file | nothing is due |
| the same edit in a `file:` input | due |
| copy the repository (a second worktree) and `run a` | stands |
| a test with no `reads`; touch any tracked file's content | due |
| an untracked source file the build read | an input like any other |
| tree has a change the build lacks | exit 3, the message names the file and the build commands |
| the build file has a `U` line for an input | exit 3, `changed during the build` |
| a `tool:` source edited and not built | exit 3, with the build command |
| the program is not the one of the `X` line | exit 3, `the installed program is not the one this list describes` |
| an installed `PLXX_DAT.BIN` changed by hand | exit 3, says to install |
| an installed file the test reads is missing, then appears | due |
| the script changes one of its own inputs while it runs | exit 4, no record, the input is named |
| the caller has `MVC2_MEASURE_P2` set | the script does not see it |
| no `build_inputs.txt` | exit 3, says so |
| the script writes `{out}/not-run` | exit 4, no record |
| two `run a` at once | runs once, both exit 0 |
| two at once, the first is killed | the second runs it, one record |

- [-] **Step 2: Run it.** Expected: FAIL, no `mvc2_test.exe`. (Not run: test and code were written together; five deliberate breaks each made it fail.)
- [x] **Step 3: Implement registry and inputs.** `game:shared` is every `I` line of the installed `build_inputs.txt` whose file is shared, with `O`, plus by content the installed DLLs and every file of `disc` that is no character's `PLXX_DAT.BIN`. `game:char/XX` is the files of the characters `char_reach_chars` gives and the installed `PLXX_DAT.BIN`. `game:team` is that for everybody in `team`. `tool:X` is the program's own file from `<tools build>/build_inputs/`. `dist:<path or pattern>` is an installed file under `ports/build-dist`, by content, and `absent` when it is missing. `file:` takes a path or a pattern (`**` allowed) over tracked files and untracked files that are not ignored. The key is the SHA-256 of the sorted `name<TAB>hash<LF>` lines, with the test's `run` line, its teams and `needs`, the standard settings of a game run, and `TEST_JUDGE_VERSION`, a number in `test_run.h` that goes up when the code that judges or sets up a run changes. A build is stale for a part when an input's hash differs between the tree and the list, when a program differs from its `X` line, when a `movelists`, `sections` or `paintings` file the part reads differs from its source, or when `pl_dat_build_char` gives other bytes than the installed file. The last check leaves out 18, 19 and 1a, which the install never builds: for them the installed bytes alone count.
- [x] **Step 4: Implement the store.** `MVC2_TEST_STORE`, else `test-store` beside the main checkout (`git rev-parse --path-format=absolute --git-common-dir`, its parent's parent). A record is made in a temporary folder and renamed into `<test>/<part>/<key>/`: `report.md`, `inputs.txt`, the files of `{out}`. The lock is an open file, which Windows releases when the process dies. Convert paths once at the edges: the `util_*` functions take the system code page, `proc` and `sha256_file` take UTF-8.
- [x] **Step 5: Implement `need`, `run`, `show`** with the messages of the spec, section 1. `run` takes the inputs under the lock right before the start and again after the end, and records only when they are equal. Every command starts without the caller's `MVC2_*` variables, with `MVC2_TEST_RUN=1` and what the registry file states. A row for `MVC2_TEST_STORE` goes into `host_env.c` as a `TOOL` row.
- [x] **Step 6: Run again.** Expected: PASS for every case.
- [x] **Step 7: `ports/ENV.md` regenerated with the new game, `test_env_list` passes, docs, commit** (`feat: mvc2_test keeps results and knows when they still stand`).

### Task 5: Processor time

**Files:** Modify `tools/c/lib/proc.c`, `proc.h`.

**Interfaces:**
- Produces: in `ProcOptions`: `unsigned long cpu_limit_ms, idle_limit_ms; unsigned long priority_class;` (0 is as today); in `ProcResult`: `unsigned long long cpu_ms; bool cpu_stopped, idle_stopped;`

- [x] **Step 1: Add the section `cpu`:** a child that spins is stopped by a 500 ms processor limit with `cpu_stopped`; one that sleeps 5 s is stopped by a 1 s idle limit with `idle_stopped`; a parent that sleeps while its own child spins is **not** idle; `cpu_ms` of that pair includes the grandchild; the child runs at Below Normal. The test program starts itself as the child.
- [x] **Step 2: Run it.** Expected: FAIL to build.
- [x] **Step 3: Implement** with the job object's accounting (`QueryInformationJobObject`, `JobObjectBasicAccountingInformation`), asked every 200 ms. Idle time counts only the time this process could look itself, at most 1 s per look, so a PC that slept or was too loaded to run the watcher does not count as a hang. A look that finds no new processor time also reads the thread states: a thread that waits for its share of a loaded PC is not idle. `timeout_ms` still goes by the clock, so it must not judge whether a run is too long.
- [x] **Step 4: Run again; run the existing suite `proc`.** Expected: PASS for both.
- [x] **Step 5: Docs and commit** (`feat: a started program can be limited by processor time`).

### Task 6: One game run, and `probe`

**Files:** Create `tools/c/lib/game_run.{c,h}`; modify `cmd/mvc2_test.c`, `ports/port/env/host_env.c`, `ports/ENV.md`.

**Interfaces:**
- Consumes: Tasks 4 and 5.
- Produces:
```c
typedef struct { const char *dist, *folder; const char *const *args; size_t nargs; const char *const *env; size_t nenv; bool sound, trace; unsigned long cpu_limit_ms, wall_limit_ms; } GameRun;
typedef struct { int code; bool started, stopped; unsigned long long cpu_ms, wall_ms; long frames, restarts; char *patch_id; char *note; } GameRunResult;
bool game_run(const GameRun *g, GameRunResult *out, char **err);
```

- [x] **Step 1: Add the section `game`,** with a stand-in `mvc2dc.exe` (the test program copied under that name) that writes its environment, arguments and working folder. Assert: no `MVC2_*` of the caller arrives (the test sets `MVC2_MEASURE_P2=01,02,03` first); `MVC2_SOUND=0`, `MVC2_ARMFAST=1`, `MVC2_DEV_PATCHES=1`, `SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0` and `MVC2_TEST_RUN=1` do; two runs at once have different folders; the folder's `mvc2.cfg` is the fixed one; a probe over its limit is stopped and says how to go on; the same probe a second time is answered from the store.
- [-] **Step 2: Run it.** Expected: FAIL to build. (Not run: test and code were written together; deliberate breaks made it fail.)
- [x] **Step 3: Implement the run folder** as `cast-fast.ps1` of the known-bugs work does it: copies of `mvc2dc.exe` and its DLLs, junctions for `disc`, `sections`, `paintings` and `movelists` (removing a junction removes the link only), a real `patches` folder with the listed patch copied into it (`--patch-check` writes there), a fixed `mvc2.cfg` (`mode = dc`, log on, everything else default), no memory card file. Start it with `proc_run`, `SW_SHOWMINNOACTIVE`, Below Normal, its processes ended with it. Read `frames after the boots`, `restarts` and the patch id from `mvc2.log`; the patch id must be the one in `build_inputs.txt`, and the copied program and the patch's DLL must have the hashes of its `X` lines, else the run counts as not run.
- [x] **Step 4: `probe <jobs file>` and `probe -- <arguments>`:** 25 s of processor time, at once; `--long "<reason>"` through the queue; `--trace`, `--sound`, `--teams P1a,P1b/P2a,P2b,P2c`. The teams are always set and printed. Rows go to the screen, the rest to the store under `probe/`. A build without `build_inputs.txt` may be probed (`--build DIR`); its result is not kept.
- [x] **Step 5: Run again, then one real probe** (`probe` on a two-job file of Strider). Expected: PASS; rows equal to those of the same jobs in the last whole-cast run.
- [x] **Step 6: Docs and commit** (`feat: mvc2_test runs one-off game probes with the standard settings`).

### Task 7: The first registered tests

**Files:** Create `tests/registry/measure-cast.txt`, `tools-fast.txt`, `tools-full.txt`, `game-checks.txt`, `front-door.txt`; modify `tools/c/lib/measure.{c,h}`, `tools/c/cmd/measure_movelists.c`, `tools/c/lib/test_run.c`, `tools/c/tests/runner.c`, `tools/c/tests/test_measure.c`.

**Interfaces:**
- Consumes: Task 6.
- Produces: `measure_movelists --dist DIR` (the folder that replaces `ports/build-dist`) and `--p1 A,B`; the runner's `--list` (one entry a line: name, parts, `fast` or not); `mvc2_test accept <measurement>[/<part>]`; `mvc2_test compare <test> <version|key> <version|key>`.

- [x] **Step 1: Add the section `measure`** with the stand-in game: rows in another order and with `STAMP` lines are equal; a changed field, a missing and an extra row each fail and are named; fewer rows than jobs, or only `UNSELECTABLE` rows, give exit 4 and no record; `accept` writes the rows and the next `need` is empty; an accepted file changed after a pass gives exit 1 and starts nothing; a character 06 file makes part `27` due; `MVC2_MEASURE_P2` set by the caller reaches no game; `compare` of two recorded keys runs nothing.
- [-] **Step 2: Run it.** Expected: FAIL, unknown option `--dist`. (Not run: test and code were written together.)
- [x] **Step 3: Implement.** Rows are compared by character and move over the 13 fields. Parts run side by side, `jobs` at a time, longest job file first, each in its own run folder. `test_measure.c` pins today's paths: `--dist` left out behaves as today.
- [x] **Step 4: Register.** `measure-cast` as in the spec, but with `run measure_movelists --repo-root {root} --chars {part} --dist {dist} --out-dir {out}`, `team 00: 00 with 05,27 against 00,05,27`, `team 27: 27 with 00,06 against 00,05,27` and `limit 180 s`. `tools-fast`: one part, both runners with `--fast`, reading `file:src/**`, `file:include/**`, `file:data/**`, `file:docs/**`, `file:tools/**`, `file:ports/**`, `dist:disc/**`, `dist:movelists/**` and `tool:` for both runners, `gen_movelists`, `measure_movelists` and `measure_cli_fixture`; `when change`. `tools-full`: the same reads, `when merge`, `limit 900 s`, `alone`; both runners in full, one record a suite from the runner's result lines, and a suite reported as `no result` is not recorded. `game-checks`: one part for each check flag with a function, except `measure`, `versus_rec`, `replay_verify` and `takeover` (no replay file is tracked); a part passes with exit 0 **and** its `PASS` line in `mvc2.log`; it reads `game:shared`, every character and `dist:` `movelists`, `sections` and `paintings`. `front-door`: `test_mvc2_test`, reading `tool:test_mvc2_test` and `tool:mvc2_test`. Checks marked `keeps_sound` keep it.
- [x] **Step 4b: Two repairs the first runs showed.** (a) A file whose change time alone is newer than the build (a hard link does that) was marked `U`; it is not when the build folder knows that the same run of the command read this content (`build_inputs_runs.txt`; the list before is no safe witness). (b) A program's list holds only the library files that were linked into it, by the linker's map, so that an edit elsewhere in `tools/c/lib` does not make the cast due. The files left out stand in the list as `N` lines: they are not in the key, but while one differs from the build the run is refused until a build has shown whether the linker takes it.
- [x] **Step 5: Run each for real** (queue) and record the times. Expected: `tools-fast` and `game-checks` pass; `measure-cast` in under 180 s with the known differences, and rows equal to those of commit `aa94916a`'s run for every character no later commit reaches. A check that fails today is reported, not hidden and not fixed here.
  Run on 2026-12-25 at `v0.6.86.47.13`: `measure-cast` 176 s, all 1,962 rows equal to the last whole cast (`v0.6.86.45.0`), 52 rows in 25 characters not as accepted; `tools-fast` 5 s, pass; `front-door` 75 s, pass; `game-checks` 11 of 14 pass (`movelist-check`, `display-check` and `netplay-match-check` fail; each has a bead). `tools-full` at `v0.6.86.47.16`, in batches: 94 of 101 parts have a result, 11 fail and 7 have none. One known bug (bead `esjh`: `build_catalog` stops on `sp_ray`) makes the page suites, `pages_changed`, `whole_cast#3` and the 7 fail; `code_timing` and `move_catalog2` compare with pinned texts older than the game's code; `editor_data` has a bead; `preview_roster#3` is not looked into.
- [x] **Step 6: Show the user the list of differing rows** with the commit that explains each, where one does. Accept them only after their word.
  Accepted by the user on 2026-12-25: 21 characters (44 rows). `04`, `05`, `28` and `2d` stay unaccepted (8 rows); each has a bead.
- [x] **Step 7: Try the point of it all:** change one line of `src/shl2d_00.c` (Shuma-Gorath), build, install. Expected: `need` lists `measure-cast/2d` and no other character of the cast. Undo it, build, install. Expected: nothing is due, and nothing was run for it. Then the same with `src/s_pl05.c`, who stands in every run: all 56 parts are due.
- [x] **Step 8: Docs and commit** (`feat: the cast's measurement, the suites and the self-checks are registered tests`).

### Task 8: The page

**Files:** Create `docs/TESTING.md`; modify `tools/c/docs/tests.md`, `ports/docs/measuring.md`, `ports/docs/self-checks.md`.

- [x] **Step 1: Write `docs/TESTING.md`,** at most two screens: the five commands of daily work with an example each; the steps for a new test (spec, section 6); what to do when a test is too long (section 7); how a review goes (section 8); what counts as a reason.
- [x] **Step 2: Point the three other pages at it** where they tell the reader to start a runner, a check or a measurement by hand.
- [x] **Step 3: `mvc2_test run tools-fast`.** Expected: PASS (it holds `doc_refs`). Commit (`docs: one page on testing`).

## Stage 2: refusals

### Task 9: Limits, overrides, the queue

**Files:** Modify `tools/c/lib/test_run.c`, `test_store.c`, `cmd/mvc2_test.c`.

**Interfaces:**
- Consumes: Tasks 4 to 7.
- Produces: `--again "<reason>"`, `--long "<reason>"`, `mvc2_test times`, `mvc2_test log`, `mvc2_test new <name>`; `test-store/settings.txt` with `queue = <command>`; `test-store/overrides.txt`, one line each: UTC time, worktree, test and parts, `again`, `long` or `stopped`, the reason, seconds spent, separated by tabs.

- [x] **Step 1: Add the section `refuse`:**

| Case | Expected |
|---|---|
| `--again ""` | exit 2 |
| `--again "x"` on a standing result | runs; one line in the log |
| `--again "flake: x"` twice on the same inputs | the second is refused, exit 3 |
| the repeat gives another result | the part is marked flaky, `need` says so, nothing of that part stands |
| two passes in a row with `--again "fixed: x"` | the mark is gone |
| expected time over the limit | exit 3; the message has the time, the slowest parts and the narrower command |
| the same with `--long "x"` | runs; one line in the log |
| no time known, 3 parts, a limit one part nearly fills | one part runs, then exit 3; its record is kept |
| a run of 4 times its usual processor time | stopped, exit 4, no record, one line in the log |
| `queue` set to a stand-in | called once, with `--all` for a test marked `alone`; not called below 10 s expected, nor when `HEAVY_SLOT` is set |
| `new b` where `a` reads the same files | shows `a` with its question before writing the file |
| store over its size (limit set small for the test) | the oldest traces go first, records stay |

- [-] **Step 2: Run it.** Expected: FAIL, unknown option `--again`. (Not run: test and code were written together; 22 deliberate breaks made it fail.)
- [x] **Step 3: Implement.** The front door queues its own command line and does the work inside the slot. Two calls that wait for the queue hold no part lock while they wait. A refusal for time prints where the time goes: frames, frames per second, the share spent on restarts, the slowest parts.
- [x] **Step 4: Run again.** Expected: PASS. `--again` never lifts the time limit; a call that needs both gives both.
- [x] **Step 5: With the real queue:** `mvc2_test run measure-cast --again "first run through the queue"`. Expected: one job in the queue, `--all`, the exit code comes back, one line in the log.
- [x] **Step 6: Docs and commit** (`feat: mvc2_test refuses reruns and long runs without a reason`).
- [x] **Step 7: The queue session's hourly check reads `overrides.txt`** and tells the user what is new since the last check (outside the repository: `queue-state.md` of that session).

### Task 10: The suites say what they read

**Files:** Modify `tools/c/tests/runner.c`, `runner_shares.{c,h}`, `tools/c/editor/tests/key_event_fixture.c`, `tools/c/lib/test_inputs.c`, `tests/registry/tools-full.txt`.

**Interfaces:**
- Produces: the runner's `--reads DIR`: one process a suite, and a file `DIR/<suite>.txt` with the repository files it read, their hashes taken before the suite and again after; a file that changed in between leaves the suite without a record.

- [x] **Step 1: Add the section `reads`** on the built runner: for the suites `span`, `code_timing` and `fold_group`, a file each suite is known to read is in its list; a suite on the declared list has none and says `declared`.
- [-] **Step 2: Run it.** Expected: FAIL, the runner takes `--reads` for a foreign option.
- [x] **Step 3: Implement** in `run_here`, around the suite's `run()`, and hand the log to the thread `key_event_suite` starts. A value entry of the repo index (`repo_reach`, `repo_hitwork`) adds all of `src/**` and `include/**`. Files under the scratch folder and the compiler's build folders are dropped; those under `ports/build-dist` stay, missing ones too. A suite's inputs are its list and the `tool:` entries of Task 7, which hold its own source and the library.
- [x] **Step 4: Declare in the registry** the suites whose list cannot be trusted, with the coarse reads of Task 7: those that start programs (12 tools suites, 4 editor suites), those on the pages store, those whose content reads go around `util_*`, those that read on worker threads, and `input_log`. The two scout lists of names are in the plan's appendix.
- [x] **Step 5: Check the lists by trying to fool them:** for ten suites picked over both programs, change one listed file so that the suite fails, and one unlisted file of the same folder. Expected: due and failing for the first, standing for the second, and running it anyway passes.
- [x] **Step 5b: Two gaps the first full run showed.** A suite that the runner splits is named by its plain name too (`tools-full/whole_cast` is `whole_cast#1` to `#4`), and a suite's record keeps everything it printed, standard error included.
- [x] **Step 6: Run `tools-full` once** and compare its time with Task 7's. If a process per suite costs more than a quarter extra, keep the shares for the suites on the declared list. Docs, commit (`feat: a change makes only the suites that read it due`).

  Run at `v0.6.86.47.18`: 97 of 101 parts have a result, 10 fail, 4 have none, all as before; its usual time is 16 min against 10 min in Task 7, partly the loaded PC.

## Stage 3: the scripts and standalone programs

### Task 11: Register them

**Files:** Create one registry file each: `sections`, `paintings`, `super-tag`, `dat-flash`, `fight-hud`, `netplay-e2e`, `netplay-match`, `netplay-gekko`, `training-settings`, `env-list`, `state-list`; modify the scripts only to take the run folder and to exit 0 or 1.

- [x] **Step 0: The game's log keeps its first lines** (bead `y3l9`). Two of 56 measuring runs gave no result because the damaged log had lost the patch's line.
- [x] **Step 1: For each, read what it opens** and write its `reads`, its parts (`--only`, scenarios, `--char`) and `needs sound` where the check needs it. `netplay-match` takes about 21 minutes in its recorded run: `when release`, with that limit, and a bead `category::complaints` with the times of its scenarios.
- [x] **Step 2: Run each once** (queue). Expected: the exit code and the report agree. A script that fails today is recorded as failing and gets a bead.
- [x] **Step 3: Break each once** (undo the change it guards, or damage its input). Expected: it fails. One that cannot fail is not registered.
- [x] **Step 4: Left out, with a line in `docs/TESTING.md`:** `graphics_test.ps1`, `hop_trace.ps1`, `ken_dash_trace.ps1`, `hunt` and `fcreplay` give no verdict. They are tools for looking, started as probes or by hand.
- [x] **Step 5: Commit** (`feat: the end-to-end scripts are registered tests`), one commit for the scripts and one for the programs.

  Registered on 2026-12-25; each was seen to fail. Failing on today's code, each with a bead: `sections` (6 of 9 parts), `super-tag/tag`, `netplay-e2e`. `sections` is `when release` with 30 minutes, because the software renderer draws every frame. Five of the six scenarios of `netplay-match` were not run.

## Stage 4: the old ways close

**Starts only when `v0.6.90` is merged and the user has said so.**

### Task 12: The gate and the rules

**Files:** Modify `ports/port/sdl/checks.c`, `ports/port/sdl/main_sdl.c`, `ports/port/env/host_env.c`, `tools/c/tests/runner.c`, `tools/c/CMakeLists.txt` (the four `add_test`), `tools/c/lib/measure.c`, `tools/c/lib/netplay_test.c`; outside git: `AGENTS.md`, `GEMINI.md`, `../CLAUDE.md`, `../.agent/rules/headless-test.md`, `test-binary.md`.

- [x] **Step 1: Add the section `gate`:** without `MVC2_TEST_RUN`, both suite runners and `mvc2dc.exe --training-check` exit 2 and print the command to use and `docs/TESTING.md`; `--versus-rec-check` (also with `--headless`), `MVC2_FRAMES` runs and `--training-char` start as today; `measure_movelists --moves 05:norm_5lp` and the move editor's Measure button work.
- [x] **Step 2: Run it.** Expected: FAIL, the runners start.
- [x] **Step 3: Implement** one function in `checks.c`, called once in `main_sdl.c` after `test_run` is known and before the window opens, over the rows of `CHECK_ROWS` that have a function, except `versus_rec`; and one test at the top of the runner's `main`. `measure_game_env`, `np_spawn_mvc2dc` and the ctest entries set the variable.
- [ ] **Step 4: Run again; then `mvc2_test need --merge` and `run --needed --merge` (with `--long` and its reason if refused).** Expected: PASS.
- [x] **Step 5: Change the rules** (`AGENTS.md` has its section since 2026-12-25, by the user's word; the other files wait) to four lines and a pointer: tests go through `mvc2_test`; ask `need` before running anything; a standing result is not rerun; a review reads the records first. Take out what contradicts them. `AGENTS.md`, `GEMINI.md` and `.agent/rules` say the same.
- [x] **Step 6: Check that a trainer still starts its worker** on a game built from this code: start one worker with the trainer's own arguments, hidden. Commit (`feat: tests are started through mvc2_test only`).

### Task 13: One full run from scratch

- [ ] **Step 1: `mvc2_test run --all --again release --long release`** (queue). Every result that fails while an earlier one stood is a missing input: fix its registry file, name it in the commit.
- [ ] **Step 2: Hand over:** `mvc2_test times`, slowest first, to the user. The slowest tests get a plan of their own (the spec's stage 5), written from these numbers.

## Appendix: suites whose read lists cannot be trusted

As built, the `declared` line of `tests/registry/tools-full.txt` is the list that counts. `hit_audit` and `pl_dat_build` were added; `char_props`, `app_baseline`, `app_drafts`, `char_panel`, `key_actions`, `movelist_table` and `move_tree_view` came off, checked with a hook on the Windows file calls. Below is the list the plan started from.

- Start programs: `backup_git`, `editor_data`, `input_log`, `measure`, `mod_version`, `pages_changed`, `pages_generated`, `pages_movelists3`, `pages_movelists4`, `proc`, `runner_shares`, `src_stage`; editor: `app_dialogs`, `app_save`, `app_test_game`, `app_jobs`.
- On the pages store: `pages_forms`, `pages_movelists`, `pages_routine_run`.
- Read content around `util_*`: `char_props`, `sha256`, `span`; editor: `app_baseline`, `app_drafts`, `char_panel`, `switch`.
- Read on other threads: `fold_group`, `key_actions`, `movelist_table`, `move_tree_view` (until the fixture hands its log on).
