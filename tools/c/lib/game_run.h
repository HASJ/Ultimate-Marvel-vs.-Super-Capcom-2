/* game_run: one hidden run of the game in a folder of its own, with the standard settings.
 *
 * The folder holds copies of mvc2dc.exe, its DLLs and the build's patch, a fixed mvc2.cfg, and links (junctions) to the
 * data that the game only reads. Taking the folder away takes the links away, never what they lead to: use
 * game_folder_strip, or np_rmtree, which stops at links; nothing that goes through them. Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_GAME_RUN_H
#define MVC2TOOLS_GAME_RUN_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

#define GAME_RUN_EXE "mvc2dc.exe"
#define GAME_RUN_LOG "mvc2.log"
#define GAME_RUN_TRACE "trace.txt"
#define GAME_RUN_IDLE_MS 60000 /* a run whose processes use no processor time for this long hangs */

/* Makes folder (it may be there already, without any of these names in it) a place to start the build of dist in. With a
 * build_inputs.txt in dist, the copied program and patch must have the hashes it lists, and *patch_id (malloc'ed) is the
 * patch it names; without one *patch_id is NULL. False with *err when it cannot be done or they do not match; then nothing
 * of it is left. */
bool game_folder_make(const char *dist, const char *folder, char **patch_id, char **err);
/* Takes out all that game_folder_make put in but mvc2.cfg, so that what the game wrote is left. False with *err when a
 * file or a link could not be removed. */
bool game_folder_strip(const char *folder, char **err);

/* The standard settings, "NAME=value": MVC2_ARMFAST, MVC2_DEV_PATCHES, SDL_WINDOW_ACTIVATE_WHEN_SHOWN and, without
 * sound, MVC2_SOUND=0. They are pushed to l. */
void game_run_settings(StrList *l, bool sound);
/* This process's environment without its MVC2_* variables, and with set. */
StrList game_run_environment(const StrList *set);

typedef struct {
    const char *dist, *folder;
    const char *const *args; /* after the program; a path is relative to the folder */
    size_t nargs;
    const char *const *env; /* "NAME=value", beside the standard settings */
    size_t nenv;
    bool sound, trace;            /* trace: the measuring ticks go to GAME_RUN_TRACE */
    unsigned long cpu_limit_ms;   /* of processor time, 0: none; what tells a run that takes too long */
    unsigned long wall_limit_ms;  /* by the clock, 0: none; only the last safety net */
} GameRun;

typedef struct {
    int code; /* the exit code; -1 when stopped */
    bool started, stopped;
    unsigned long long cpu_ms, wall_ms;
    long frames, restarts; /* a measuring run's frames after the boots, and those of them that restarts took; -1: not told */
    char *patch_id;        /* the patch the log names; NULL when it names none */
    char *note;            /* stopped: why, "it had ..." */
    char *output;          /* what the game printed, both streams */
    size_t output_len;
} GameRunResult;

/* Makes the folder, runs the game in it (minimized, never in front, Below Normal, its processes ending with it) and strips
 * the folder again. True when a run of that build took place, stopped or not. False with *err when it did not count as
 * run: the folder, the start, or the game loaded another patch than the one that build_inputs.txt names. Free the result
 * in both cases. */
bool game_run(const GameRun *g, GameRunResult *out, char **err);
/* The log in a run's folder, without the NULs that a restart can leave in it; NULL when it cannot be read. Malloc'ed. */
char *game_run_log(const char *folder);
/* Reads out->frames, restarts and patch_id from that log. A message (malloc'ed) when it does not say that the patch want was
 * loaded, or says another; NULL when it agrees, and with want NULL. out->stopped and code are the caller's. */
char *game_run_read_log(const char *folder, const char *want, GameRunResult *out);
void game_run_result_free(GameRunResult *r);

#endif
