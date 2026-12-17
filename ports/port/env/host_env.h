/*
 * host_env.h  The MVC2_* environment variables of the port: one table of the names, and the readers that go through it
 *
 * The table (host_env.c) lists every name the port, the game and the tools read from the environment: its kind, the
 * truth rule it has today, what it does, and who reads it. A name of the environment that starts with MVC2_ and is not in
 * the table is logged once at start-up (host_env_report_unknown), so a misspelt switch is no longer ignored in silence.
 * `mvc2dc.exe --env-list=FILE` writes the table as the page ports/ENV.md.
 *
 * This folder is outside MVC2_GAME_ID's globs on purpose: a row edit changes no play, so it must not change the id that
 * netplay peers compare. A file inside the globs (snd, naomi, nl, dc, sys) includes this header by its relative path,
 * ../env/host_env.h, and only declarations are here. The move editor's sound library (tools/c/sound/port_host.c)
 * answers host_env_str and host_env_int itself.
 */
#ifndef HOST_ENV_H
#define HOST_ENV_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* a row's kind: what the value is */
enum {
    HE_BOOL,   /* a switch: its rule says which values turn it on */
    HE_NUM,    /* a number (atoi) */
    HE_STR,    /* a word or a text */
    HE_LIST,   /* a list: commas, or the form its row says */
    HE_PATH    /* the name of a file or a folder */
};

/* a row's truth rule: how the code that reads the name decides, today (each reader keeps its own; see the page) */
enum {
    HE_R_VALUE,   /* the value itself is the setting; unset is the default */
    HE_R_SET,     /* on when set at all, so =0 turns it on */
    HE_R_NOT0,    /* on when set and not "0" (host_env_on) */
    HE_R_NUM,     /* on when atoi(value) is not 0; unset is off */
    HE_R_NUMON,   /* off only when atoi(value) is 0; unset is on */
    HE_R_ONE,     /* on only for the exact word 1 */
    HE_R_WORDS,   /* off for 0, off, no or false (MVC2_LOG) */
    HE_R_FLAG     /* a switch the unified way: off for 0, off, no, false or empty, on for any other value (host_env_flag) */
};

/* who reads the name */
enum {
    HE_HOST,   /* the port's own code (ports/port) */
    HE_GAME,   /* the game's code (src/), through host_env_on */
    HE_TOOL    /* a program of tools/c, or a script of ports/tools */
};

#define HE_NOCACHE 1   /* read every time: a test changes it inside one process (_putenv) */
#define HE_PLAYS 2     /* changes play: the hello of a netplay session carries a hash of these (net_play.c) */
#define HE_TESTS 4     /* set by the tests or the scripts of this repository */

typedef struct {
    const char* name;
    unsigned char kind, rule, owner, flags;
    const char* what;   /* one line */
} HOST_ENV_ROW;

extern const HOST_ENV_ROW host_env_rows[];
extern const unsigned host_env_nrows;

/* the row of a name, or NULL */
const HOST_ENV_ROW* host_env_row(const char* name);

/* the value of a name, as getenv gives it (NULL when unset), read once and kept (a row with HE_NOCACHE is read each time);
   a name the table lacks is answered from the environment all the same, with one log line for the name */
const char* host_env_str(const char* name);

/* atoi of the value, or def when the name is unset */
int host_env_int(const char* name, int def);

/* a switch's value as a word: off for a number that is 0, and for 0, off, no or false in any case (and empty); on for any other
   value. The rule of the names that were unified (host_env_flag) */
static inline int host_env_word_on(const char* v) {
    static const char* const off[] = { "off", "no", "false" };
    char* end;
    long n;
    size_t i;
    if (v == NULL || v[0] == 0) {
        return 0;
    }
    n = strtol(v, &end, 10);
    if (end != v && *end == 0) {
        return n != 0;
    }
    for (i = 0; i < sizeof off / sizeof off[0]; i++) {
        const char* a = v;
        const char* b = off[i];
        while (*a != 0 && *b != 0 && (*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) == *b) {
            a++, b++;
        }
        if (*a == 0 && *b == 0) {
            return 0;
        }
    }
    return 1;
}

/* a switch read the unified way: def when it is unset, else host_env_word_on. was is the rule it had before (HE_R_SET: on when
   set at all; HE_R_NUM: on when the number is not 0): where the two differ for the value set, the log says so once, so a script
   written for the old spelling is noticed */
int host_env_flag(const char* name, int def, int was);

/* whether the run is scripted: MVC2_FRAMES is set (set at all, so =0 counts). The player's files are left alone: mvc2.cfg's
   unlocks, the memory card, the clock, message boxes. Not the test-run predicate host_test_run (naomi_host.h), which
   decides the window and which a measuring run or MVC2_HEADLESS also makes true without MVC2_FRAMES */
int host_scripted_run(void);

/* log, once each, the MVC2_* variables of the environment that the table lacks; returns how many */
int host_env_report_unknown(void);

/* write the table as Markdown to path (ports/ENV.md); 0 when written */
int host_env_write_list(const char* path);

/* a hash of the values of the rows with HE_PLAYS, as the game reads them (host_env_on): two machines with equal hashes
   play the same game */
uint64_t host_env_plays_hash(void);

#endif
