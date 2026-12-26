/* bead_push: pushes the beads that changed to their GitHub issues (lib/bead_push.h), in place of
 * `bd github sync --push-only` and the loop over every issue's state after it.
 *
 *   bead_push [--dry-run] [--all] [--store DIR] [--repo OWNER/NAME] [--bd PROGRAM] [--gh PROGRAM]
 *
 * It asks for no token and keeps none: gh signs in by itself. */
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <string.h>

#include "bead_push.h"

static const char USAGE[] =
    "bead_push [--dry-run] [--all] [--store DIR] [--repo OWNER/NAME] [--bd PROGRAM] [--gh PROGRAM]\n"
    "\n"
    "Brings the GitHub issues in step with the beads: title, text, state and labels of the beads that changed, a new issue\n"
    "for a bead that has none.\n"
    "\n"
    "  --dry-run  say what would be pushed and change nothing\n"
    "  --all      compare with every issue on GitHub, not only with those changed there since the last push\n";

int main(int argc, char **argv)
{
    BeadPushOptions o = {0};
    StrBuf out, err;
    int rc;
    o.store = "J:/Users/Dudu/.beads-planning";
    o.repo = "HASJ/Ultimate-Marvel-vs.-Super-Capcom-2";
    o.bd = "bd";
    o.gh = "gh";
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char **value = !strcmp(a, "--store") ? &o.store : !strcmp(a, "--repo") ? &o.repo : !strcmp(a, "--bd") ? &o.bd
                           : !strcmp(a, "--gh") ? &o.gh : NULL;
        if (value && i + 1 < argc) *value = argv[++i];
        else if (!strcmp(a, "--dry-run")) o.dry_run = true;
        else if (!strcmp(a, "--all")) o.all = true;
        else {
            bool help = !strcmp(a, "--help") || !strcmp(a, "-h");
            fputs(USAGE, help ? stdout : stderr);
            return help ? 0 : 2;
        }
    }
    if (!strcmp(o.repo, "HASJ/Ultimate-Marvel-vs.-Super-Capcom-2")) o.former_repo = "HASJ/mvc2-naomi-dc"; /* until 2026-12-15 */
    sb_init(&out);
    sb_init(&err);
    rc = bead_push_run(&o, &out, &err);
    _setmode(_fileno(stdout), _O_BINARY);
    fwrite(out.s, 1, out.len, stdout);
    fflush(stdout);
    fputs(err.s, stderr);
    sb_free(&out);
    sb_free(&err);
    return rc;
}
