/* Stand-in for the two processes that measure_movelists launches in the CLI test. As the game it checks the environment
 * and the job paths, writes one row and names the MVC2_MEASURE_P2 it was given (or "unset") on its last line of stderr.
 * With MEASURE_FIXTURE_CANCEL set, the game first creates that file (the user's Cancel) and then waits half a minute
 * without writing a row, so only a stop by measure_movelists ends it early. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static int check_env(const char *name, const char *value)
{
    const char *actual = getenv(name);
    if (actual && !strcmp(actual, value)) return 1;
    fprintf(stderr, "incorrect %s in the measurement process\n", name);
    return 0;
}

int main(int argc, char **argv)
{
    static const char jobs[] = "--measure-movelist=", out[] = "--measure-out=";
    if (argc == 3 && !strncmp(argv[1], jobs, sizeof jobs - 1) && !strncmp(argv[2], out, sizeof out - 1)) {
        if (!check_env("SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0") || !check_env("MVC2_DEV_PATCHES", "1") ||
            !check_env("MVC2_ARMFAST", "1") || !check_env("MVC2_SOUND", "0")) return 10;
        FILE *input = fopen(argv[1] + sizeof jobs - 1, "r");
        if (!input) return 11;
        char first[32];
        int readable = fgets(first, sizeof first, input) && !strcmp(first, "MVC2MJOB 1\n");
        fclose(input);
        if (!readable) return 12;
        const char *cancel = getenv("MEASURE_FIXTURE_CANCEL");
        if (cancel) {
            FILE *flag = fopen(cancel, "w");
            if (!flag) return 15;
            fclose(flag);
            Sleep(30000);
            return 16;
        }
        FILE *output = fopen(argv[2] + sizeof out - 1, "w");
        if (!output) return 13;
        fputs("MVC2MRES 1\nRES\t00\tnorm_5lp\tOK\t3\t2\t2\t7\t+4\t+3\t\n", output);
        if (fclose(output)) return 14;
        /* the last line of stderr: measure_movelists prints it as the batch note */
        const char *p2 = getenv("MVC2_MEASURE_P2");
        fprintf(stderr, "fixture verified game environment and job paths; MVC2_MEASURE_P2 %s\n", p2 ? p2 : "unset");
        return 0;
    }
    if (argc >= 5 && !strcmp(argv[1], "--repo-root") && !strcmp(argv[3], "--out-root") &&
        !strcmp(argv[2], argv[4])) {
        /* Read from the provided root so a mangled path fails, even if both spellings agree. */
        char path[4096];
        int len = snprintf(path, sizeof path, "%s/tools/movelist_measured/char_00.txt", argv[4]);
        if (len < 0 || (size_t)len >= sizeof path) return 20;
        FILE *measured = fopen(path, "r");
        if (!measured) return 21;
        fclose(measured);
        fputs("fixture verified regeneration:", stdout);
        for (int i = 5; i < argc; i++) printf(" %s", argv[i]);
        putchar('\n');
        return 0;
    }
    return 30;
}
