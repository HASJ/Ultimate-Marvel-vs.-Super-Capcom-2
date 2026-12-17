/* rule_rows_dump: writes what the tools read of the mod's 17 rule tables into a folder, or lists their same-key findings
 * (lib/rule_rows.h).
 *
 *   rule_rows_dump --out DIR [--root DIR]     one text file per table (NAME.txt) and per reader (reader_NAME.txt) in DIR
 *   rule_rows_dump --dups [--root DIR]        the rows that share a key in a table where the first row wins, and the rows of
 *                                             rbeat_chain_len out of pl_type order; exit code 1 when there is any
 *
 * The result comes first and is the same on every run of one tree; the run metadata (the folder read, the time) follows.
 * Without --root, the root is the nearest directory, from the current one upward, that holds src/pl_com.c. */
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rule_rows.h"
#include "util.h"

static char *find_root(void)
{
    char *dir = _getcwd(NULL, 0);
    while (dir && *dir) {
        char *probe = util_path_join(dir, "src/pl_com.c");
        bool ok = util_file_exists(probe);
        free(probe);
        if (ok) return dir;
        char *slash = strrchr(dir, '\\');
        if (!slash) slash = strrchr(dir, '/');
        if (!slash) break;
        *slash = '\0';
    }
    free(dir);
    return NULL;
}

int main(int argc, char **argv)
{
    const char *root_arg = NULL, *out = NULL;
    bool dups = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--root") && i + 1 < argc) {
            root_arg = argv[++i];
        } else if (!strcmp(argv[i], "--out") && i + 1 < argc) {
            out = argv[++i];
        } else if (!strcmp(argv[i], "--dups")) {
            dups = true;
        } else {
            fprintf(stderr, "usage: rule_rows_dump --out DIR [--root DIR] | --dups [--root DIR]\n");
            return 2;
        }
    }
    if (!out == !dups) {
        fprintf(stderr, "usage: rule_rows_dump --out DIR [--root DIR] | --dups [--root DIR]\n");
        return 2;
    }
    char *root = root_arg ? util_xstrdup(root_arg) : find_root();
    if (!root) {
        fprintf(stderr, "rule_rows_dump: no src/pl_com.c here or above; give --root DIR\n");
        return 2;
    }
    int code = 0;
    printf("== results ==\n");
    if (dups) {
        StrList found = {0};
        size_t n = rule_rows_dups(root, &found);
        for (size_t i = 0; i < found.n; i++) printf("%s\n", found.v[i]);
        printf("%zu finding(s)\n", n);
        strlist_free(&found);
        code = n ? 1 : 0;
    } else {
        char *err = NULL;
        if (rule_rows_dump(root, out, &err)) {
            printf("dump written: %d tables, 9 readers\n", (int)RULE_COUNT);
        } else {
            printf("dump failed: %s\n", err ? err : "?");
            code = 1;
        }
        free(err);
    }
    printf("== run metadata ==\nroot: %s\ntime: %lld\n", root, (long long)time(NULL));
    free(root);
    return code;
}
