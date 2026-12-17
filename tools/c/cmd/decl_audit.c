/* decl_audit: lists the functions that two files of the game's source declare differently (lib/decl_audit.h).
 *
 *   decl_audit [--root DIR] [--all]
 *
 * The results come first and are the same on every run of one tree: each item that is not on the allow-list (with --all, the
 * allowed ones too, each with its reason), then the counts. The run metadata (the folder
 * read, the files, the time) follows. Exit code 1 when an item is not on the allow-list or an edit row of the tsv files
 * does not find its text. Without --root, the root is the nearest directory, from the current one upward, that holds
 * src/pl_dmg.c. */
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "decl_audit.h"
#include "util.h"

static char *find_root(void)
{
    char *dir = _getcwd(NULL, 0);
    while (dir && *dir) {
        char *probe = util_path_join(dir, "src/pl_dmg.c");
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
    const char *root_arg = NULL;
    bool all = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--root") && i + 1 < argc) {
            root_arg = argv[++i];
        } else if (!strcmp(argv[i], "--all")) {
            all = true;
        } else {
            fprintf(stderr, "usage: decl_audit [--root DIR] [--all]\n");
            return 2;
        }
    }
    char *root = root_arg ? util_xstrdup(root_arg) : find_root();
    if (!root) {
        fprintf(stderr, "decl_audit: no src/pl_dmg.c here or above; give --root DIR\n");
        return 2;
    }
    clock_t t0 = clock();
    DeclAudit *a = decl_audit_run(root);
    long ms = (long)((clock() - t0) * 1000 / CLOCKS_PER_SEC);

    printf("== results ==\n");
    for (size_t i = 0; i < decl_audit_count(a); i++) {
        const DaItem *it = decl_audit_item(a, i);
        if (it->allowed && !all) continue;
        printf("%s  %s\n", it->allowed ? "allowed" : "MISMATCH", it->name);
        printf("    %s:%d  %s\n", it->file_a, it->line_a, it->text_a);
        printf("    %s:%d  %s\n", it->file_b, it->line_b, it->text_b);
        if (it->allowed) printf("    reason: %s\n", it->allowed);
    }
    for (size_t i = 0; i < decl_audit_edit_misses(a); i++) printf("EDIT ROW  %s\n", decl_audit_edit_miss(a, i));
    for (size_t i = 0;; i++) {
        const char *file, *reason;
        const char *name = decl_audit_allow_name(i, &file, &reason);
        if (!name) break;
        if (decl_audit_allow_stale(a, i)) printf("STALE ROW  %s  %s  (no declaration of it differs any more: take the row out)\n", name, file);
    }
    size_t failures = decl_audit_failures(a);
    printf("items %zu, allowed %zu, failures %zu (mismatches %zu, edit rows %zu, stale allow-list rows %zu)\n", decl_audit_count(a),
           decl_audit_count(a) - (failures - decl_audit_edit_misses(a) - decl_audit_stale(a)), failures,
           failures - decl_audit_edit_misses(a) - decl_audit_stale(a), decl_audit_edit_misses(a), decl_audit_stale(a));

    printf("\n== run metadata ==\n");
    printf("root %s\n", root);
    printf("files %zu (modules %zu), declarations %zu\n", decl_audit_files(a), decl_audit_modules(a), decl_audit_decls(a));
    printf("time %ld ms\n", ms);

    decl_audit_free(a);
    free(root);
    return failures ? 1 : 0;
}
