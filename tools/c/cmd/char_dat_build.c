/* char_dat_build: builds a character's PLxx_DAT.BIN from the sources under data/ (the editor's save, without the editor).
 *
 *   char_dat_build --char XX [--char XX ...] [--root DIR] [--disc DIR] [--check]
 *
 * XX is the character id in hex. Several are built in the order given, in one process, and the first that fails stops it:
 * the install of the port checks them all, and a program started for each costs a busy PC more than the check.
 * --root is the repository (default: the one found from the current folder upward);
 * --disc is the folder with the PLxx_DAT.BIN files (default ROOT/ports/build-dist/disc). Parts 5 to 8 are compiled from
 * data/char_XX.c and its companions as the move editor's save compiles them; parts 0 and 1 come from the sprite recipe
 * data/sprites/char_XX.txt when that file exists (sprite_import's work) and stay as they are when it does not; every other
 * part is the file's own. The file is written only when the result differs from it, through a temporary file and a rename.
 * One line for each character says "up to date" or what changed.
 *
 * --check never writes: it exits with status 1 when a file is out of date.
 * An error prints one line to stderr and exits with status 2 (a bad command line) or 3 (a failed build). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pl_dat_build.h"
#include "util.h"

static const char *const USAGE = "usage: char_dat_build --char XX [--char XX ...] [--root DIR] [--disc DIR] [--check]\n";

static _Noreturn void usage_error(const char *msg)
{
    fputs(USAGE, stderr);
    fprintf(stderr, "char_dat_build: error: %s\n", msg);
    exit(2);
}

static _Noreturn void fail(const char *name, const char *msg)
{
    fprintf(stderr, "char_dat_build: error: %s%s%s\n", name ? name : "", name ? ": " : "", msg);
    exit(3);
}

/* Builds one character's file and prints its line; true when the file is, or was, out of date. */
static bool build_char(const char *root, const char *disc, int id, bool check)
{
    char name[32], *dat, *line, err[1024] = "";
    bool differs;
    PlDatBuild b;

    snprintf(name, sizeof name, "PL%02X_DAT.BIN", id);
    dat = util_path_join(disc, name);
    if (!pl_dat_build_char(root, id, dat, &b, err, sizeof err)) fail(name, err);
    line = pl_dat_build_describe(&b);
    differs = b.differs;
    if (differs && !check && !pl_dat_build_write(dat, &b, err, sizeof err)) fail(name, err);
    printf("%s%s\n", line, differs && !check ? " (written)" : "");
    fflush(stdout); /* the lines of the files written before one that fails */
    free(line);
    pl_dat_build_free(&b);
    free(dat);
    return differs;
}

static int char_id(const char *arg)
{
    char *end;
    long id = strtol(arg, &end, 16);
    if (!*arg || *end || id < 0 || id > 0xff) usage_error("--char is a character id in hex (00 to ff)");
    return (int)id;
}

int main(int argc, char **argv)
{
    const char *root_arg = NULL, *disc_arg = NULL;
    int *ids = util_xcalloc((size_t)argc + 1, sizeof *ids), n = 0;
    bool check = false, differs = false;
    char *root, *disc;

    for (int i = 1; i < argc; i++) {
        const char *o = argv[i];
        if (!strcmp(o, "-h") || !strcmp(o, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        }
        if (!strcmp(o, "--check")) {
            check = true;
            continue;
        }
        if (i + 1 >= argc) usage_error("an option needs a value");
        if (!strcmp(o, "--char")) ids[n++] = char_id(argv[++i]);
        else if (!strcmp(o, "--root")) root_arg = argv[++i];
        else if (!strcmp(o, "--disc")) disc_arg = argv[++i];
        else usage_error("unknown option");
    }
    if (n == 0) usage_error("--char is required");

    root = pl_dat_find_root(root_arg);
    if (!root) fail(NULL, root_arg ? "--root is not a repository (data/ and include/fighter.h)" : "no repository (data/ and include/fighter.h) above the current folder");
    disc = disc_arg ? util_xstrdup(disc_arg) : util_path_join(root, "ports/build-dist/disc");
    for (int i = 0; i < n; i++)
        if (build_char(root, disc, ids[i], check)) differs = true;
    free(disc);
    free(root);
    free(ids);
    return check && differs ? 1 : 0;
}
