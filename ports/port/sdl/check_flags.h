/*
 * check_flags.h  The command-line flags of mvc2dc.exe, one row each: the self-checks, and the other flags the
 *                port reads (so that a flag nobody reads is logged, not skipped)
 *
 * One row: X(id, kind, name, args, test_run, keeps_sound, var, run, what)
 *   id           a C name, for the row's functions
 *   kind         how the flag is seen: CF_FLAG (cli_has_flag: --name, or --name=1|true|yes), CF_OPT (cli_get_opt: a
 *                value, --name=V or --name V) or CF_ANY (either)
 *   name         the flag without its dashes, as a string
 *   args         how many words after the flag are its own and not the game data's folder (start.c's pick_game)
 *   test_run     1: the run is a test run (a hidden window on the soft renderer, no audio or gamepad, no focus);
 *                2: only the exact word --name (raw argv), not --name=V: --synctest, whose frame count is set by that
 *                word alone; 0: not a test run by itself
 *   keeps_sound  1: the sound CPU stays on under MVC2_FRAMES (snd_enabled, ports/port/snd/snd_nl.c)
 *   var          an environment variable that works as the flag, or 0
 *   run          the check's function (checks.c), or 0 when the row is not a check
 *   what         one line for docs/self-checks.md (mvc2dc.exe --check-list=FILE prints it)
 *
 * The rows of the checks come first, in the order checks.c runs them. This header is also included by snd_nl.c (and so
 * by the move editor's sound library): it holds the rows and the functions below and nothing else, and they call
 * nothing but cli_has_flag, cli_get_opt, getenv and host_env_flag. MVC2_GAME_ID does not hash it (ports/port/sdl), though snd_nl.c is
 * hashed: an edit of a row that changes the sound CPU rule changes the game and not the id.
 */

#ifndef CHECK_FLAGS_H
#define CHECK_FLAGS_H

#include <stdlib.h>
#include <string.h>

#include "../env/host_env.h"
#include "naomi_host.h"

#define CF_FLAG 0
#define CF_OPT 1
#define CF_ANY 2

#define CHECK_ROWS(X) \
    X(savestate, CF_FLAG, "savestate-check", 0, 1, 1, "MVC2_SAVESTATE_TEST", savestate_run_self_test, \
      "the save state's round trip: save, run on, load, run again, and the two must agree") \
    X(patch, CF_FLAG, "patch-check", 0, 1, 1, 0, patch_dll_run_self_test, "the patch DLL loader's self-test") \
    X(training, CF_FLAG, "training-check", 0, 1, 1, 0, training_run_check_cli, "training mode's self-test") \
    X(dummy, CF_FLAG, "dummy-check", 0, 1, 1, 0, training_dummy_run_check_cli, "the scripted dummy's self-test") \
    X(measure, CF_OPT, "measure-movelist", 2, 1, 0, 0, run_measure, \
      "the movelist measuring run: `--measure-movelist JOBS OUT`, or `--measure-movelist=JOBS --measure-out=OUT`") \
    X(vs_names, CF_FLAG, "vs-names-check", 0, 1, 0, 0, vs_names_run_check_cli, "the versus names' self-test") \
    X(versus_rec, CF_FLAG, "versus-rec-check", 0, 1, 0, 0, versus_rec_run_check_cli, "the versus recording's self-test") \
    X(netplay_match, CF_FLAG, "netplay-match-check", 0, 1, 0, 0, net_match_check_cli, \
      "the netplay match loop's self-test") \
    X(replay_chapter, CF_FLAG, "replay-chapter-check", 0, 1, 0, 0, replay_run_chapter_check_cli, \
      "the replay chapters' self-test") \
    X(text, CF_FLAG, "text-check", 0, 1, 0, 0, menu_text_run_check_cli, "the menu text's self-test (case, shaping, the text field)") \
    X(display, CF_FLAG, "display-check", 0, 1, 0, 0, training_displays_run_check_cli, \
      "the training displays' self-test (hitboxes, meter, input display, readouts, the replay overlay)") \
    X(movelist, CF_FLAG, "movelist-check", 0, 1, 0, 0, training_movelist_run_check_cli, "the training movelist's self-test") \
    X(replay_store, CF_FLAG, "replay-store-check", 0, 1, 0, 0, replay_store_run_check_cli, \
      "the replay folders' self-test") \
    X(replay_sets, CF_FLAG, "replay-sets-check", 0, 1, 0, 0, replay_run_sets_check_cli, "the replay sets' self-test") \
    X(input, CF_FLAG, "input-check", 0, 1, 0, 0, input_run_check_cli, "the input and controls screen's self-test") \
    X(replay_verify, CF_OPT, "replay-verify", 1, 1, 1, 0, run_replay_verify, \
      "`--replay-verify FILE` plays a replay and checks its hashes") \
    X(takeover, CF_OPT, "takeover-test", 1, 1, 1, 0, run_takeover, \
      "`--takeover-test FILE` takes over a replay's side part of the way and checks it") \
    X(ui_smoke, CF_FLAG, "ui-smoke-test", 0, 1, 0, 0, net_ui_run_smoke_test, "the netplay screens' smoke test") \
    X(headless, CF_FLAG, "headless", 0, 1, 0, "MVC2_HEADLESS", 0, "a test run with no check: the window hidden") \
    X(synctest, CF_ANY, "synctest", 1, 2, 1, "MVC2_SYNCTEST", 0, \
      "a GGPO synctest session of 1500 frames (`--synctest N`, with `MVC2_FRAMES` not set)") \
    X(arcade, CF_FLAG, "arcade", 0, 0, 0, 0, 0, "the arcade version (a build with MVC2_ARCADE)") \
    X(dc, CF_FLAG, "dc", 0, 0, 0, 0, 0, "the Dreamcast version") \
    X(config, CF_OPT, "config", 1, 0, 0, 0, 0, "the folder or file of mvc2.cfg, the log and the saves") \
    X(measure_out, CF_OPT, "measure-out", 1, 0, 0, 0, 0, "the measuring run's output file") \
    X(check_list, CF_OPT, "check-list", 0, 0, 0, 0, 0, "`--check-list=FILE` writes this list and exits") \
    X(env_list, CF_OPT, "env-list", 0, 0, 0, 0, 0, "`--env-list=FILE` writes the table of the MVC2_ variables (ports/ENV.md) and exits") \
    X(register_uri, CF_FLAG, "register-uri", 0, 0, 0, 0, 0, "registers the umvsc2:// link, also in a test run") \
    X(training_flag, CF_FLAG, "training", 0, 0, 0, 0, 0, "boots into training's character select") \
    X(training_char, CF_ANY, "training-char", 1, 0, 0, 0, 0, "`--training-char XX`: training with XX on point") \
    X(patch_opt, CF_OPT, "patch", 1, 0, 0, 0, 0, "the patch DLL to run the game on") \
    X(replay, CF_OPT, "replay", 1, 0, 0, 0, 0, "plays a replay") \
    X(record, CF_OPT, "record", 1, 0, 0, 0, 0, "records a test run's match to a replay") \
    X(seed, CF_OPT, "seed", 1, 0, 0, 0, 0, "the random seed of a recording") \
    X(match_seed, CF_OPT, "match-seed", 1, 0, 0, 0, 0, "the random seed of a netplay match") \
    X(delay, CF_OPT, "delay", 1, 0, 0, 0, 0, "netplay's input delay") \
    X(relay, CF_OPT, "relay", 1, 0, 0, 0, 0, "the relay server's address") \
    X(relay_token, CF_OPT, "relay-token", 1, 0, 0, 0, 0, "the relay's token") \
    X(server, CF_OPT, "server", 1, 0, 0, 0, 0, "the lobby server's address") \
    X(p2p, CF_OPT, "p2p", 3, 0, 0, 0, 0, "a GGPO session: `--p2p PORT PEER SIDE`") \
    X(host_p2p, CF_OPT, "host-p2p", 1, 0, 0, 0, 0, "hosts a serverless GGPO session on a port") \
    X(spectate, CF_OPT, "spectate", 2, 0, 0, 0, 0, "watches a GGPO session") \
    X(join, CF_OPT, "join", 1, 0, 0, 0, 0, "joins a session by its link or its peer") \
    X(host, CF_FLAG, "host", 0, 0, 0, 0, 0, "hosts a GekkoNet session") \
    X(net, CF_OPT, "net", 0, 0, 0, 0, 0, "`--net off` keeps the netplay screens away") \
    X(net_name, CF_OPT, "net-name", 1, 0, 0, 0, 0, "the player's name in a session") \
    X(net_test_desync, CF_OPT, "net-test-desync", 1, 0, 0, 0, 0, "makes a session desync on purpose") \
    X(no_net_record, CF_FLAG, "no-net-record", 0, 0, 0, 0, 0, "records no netplay match") \
    X(force_relay, CF_FLAG, "force-relay", 0, 0, 0, 0, 0, "sends netplay through the relay only") \
    X(net_bot, CF_FLAG, "net-bot", 0, 0, 0, 0, 0, "a scripted player plays whole matches") \
    X(scripted_inputs, CF_FLAG, "scripted-inputs", 0, 0, 0, 0, 0, "a session plays scripted inputs")

/* a row's variable is set; MVC2_HEADLESS the unified way (host_env_flag: 0, off, no and false are off; it was on whenever set) */
static inline int check_var_set(const char* var) {
    if (var != NULL && strcmp(var, "MVC2_HEADLESS") == 0) {
        return host_env_flag(var, 0, HE_R_SET);
    }
    return var != NULL && getenv(var) != NULL;
}

/* does the row's flag or its variable fire */
static inline int check_row_fires(int kind, const char* name, const char* var) {
    if (check_var_set(var)) {
        return 1;
    }
    switch (kind) {
    case CF_FLAG:
        return cli_has_flag(name);
    case CF_OPT:
        return cli_get_opt(name) != NULL;
    default:
        return cli_has_flag(name) || cli_get_opt(name) != NULL;
    }
}

/* a flag the sound CPU must keep on under MVC2_FRAMES: the checks that play the game and compare it (snd_enabled) */
static inline int check_flags_keep_sound(void) {
#define CF_SOUND_ROW(id, kind, name, args, tr, snd, var, run, what) \
    if ((snd) && check_row_fires(kind, name, var)) {                \
        return 1;                                                   \
    }
    CHECK_ROWS(CF_SOUND_ROW)
#undef CF_SOUND_ROW
    return 0;
}

/* a flag that makes the run a test run: through the same readers as the check's own dispatch, except the exact word
   (argv is the command line as main() got it) */
static inline int check_flags_test_run(int argc, char** argv) {
    int i;
#define CF_TEST_ROW(id, kind, name, args, tr, snd, var, run, what)   \
    if ((tr) == 1 && check_row_fires(kind, name, var)) {             \
        return 1;                                                    \
    }                                                                \
    if ((tr) == 2) {                                                 \
        if (check_var_set(var)) {                                    \
            return 1;                                                \
        }                                                            \
        for (i = 1; i < argc; i++) {                                 \
            if (strcmp(argv[i], "--" name) == 0) {                   \
                return 1;                                            \
            }                                                        \
        }                                                            \
    }
    CHECK_ROWS(CF_TEST_ROW)
#undef CF_TEST_ROW
    return 0;
}

/* the words after a --flag that are its own: 0 for a flag with none or written --flag=VALUE; -1 for a flag the table
   does not know. arg is the word as typed, with its dashes */
static inline int check_flag_arity(const char* arg) {
    size_t n;
    if (arg[0] != '-' || arg[1] != '-') {
        return -1;
    }
    arg += 2;
    n = strcspn(arg, "=");
#define CF_ARITY_ROW(id, kind, name, args, tr, snd, var, run, what) \
    if (strlen(name) == n && strncmp(arg, name, n) == 0) {          \
        return arg[n] == '=' ? 0 : (args);                          \
    }
    CHECK_ROWS(CF_ARITY_ROW)
#undef CF_ARITY_ROW
    return -1;
}

#endif
