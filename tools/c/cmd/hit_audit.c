/* hit_audit: lists what decides a hit's outcome outside its hit row (lib/hit_audit.h), from the game's source.
 *
 *   hit_audit [--root DIR]              one line a character: how many findings of each kind, then every hit row
 *                                       that PDS counts while the move's own code writes what PDS takes
 *                                       (hit_audit_pds_conflicts); exit code 1 when there is one
 *   hit_audit [--root DIR] XX [XX ...]  the findings of the characters XX (ids in hex), each with the states and
 *                                       hit rows it is tied to
 *
 * Without --root, the root is the nearest directory, from the current one upward, that holds src/pl_dmg.c. */
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "constants.h"
#include "hit_audit.h"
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

static const char *kind_name(HaKind k)
{
    switch (k) {
    case HA_CODE: return "code";
    case HA_ATTR: return "attribute";
    case HA_TABLE: return "table";
    default: return "engine";
    }
}

static void print_char(HitAudit *a, const char *root, int64_t id)
{
    const ConstChar *c = constants_char_by_id(id);
    const HaItems *items = hit_audit_char(a, id);
    CharSourceData data;
    char *err = NULL;
    bool loaded;
    memset(&data, 0, sizeof data);
    loaded = c_data_load_character(root, id, &data, &err);
    printf("== %02llx %s: %zu findings ==\n", (long long)id, c ? c->name : "?", items->n);
    if (!loaded) printf("   (states not listed: %s)\n", err ? err : "the character's data did not load");
    free(err);
    for (size_t i = 0; i < items->n; i++) {
        const HaItem *it = &items->v[i];
        size_t tied = 0;
        printf("%s  %s:%lld  %s", kind_name(it->kind), it->file, (long long)it->line, it->what);
        if (*it->func) printf("  in %s", it->func);
        if (it->kind == HA_TABLE || it->kind == HA_ENGINE) {
            if (it->atck_no >= 0) printf("  hit row 0x%02llx", (long long)it->atck_no);
            else printf("  hit row unknown");
        }
        printf("\n    %s\n", it->text);
        for (size_t k = 0; k < it->atcks.n; k++) printf("    sets hit row 0x%02llx\n", (long long)it->atcks.v[k]);
        for (size_t k = 0; loaded && k < data.actions.n; k++) {
            const ActionEntry *act = &data.actions.v[k];
            if (it->kind != HA_CODE && it->kind != HA_ATTR) break;
            if (!hit_audit_item_applies(it, -1, &act->routine_hints)) continue;
            if (tied++ < 6) printf("    state %s\n", act->display_label);
        }
        if (tied > 6) printf("    ... and %zu more states\n", tied - 6);
        if ((it->kind == HA_CODE || it->kind == HA_ATTR) && !tied && !it->atcks.n) printf("    tied to no state or hit row\n");
    }
    char *conflicts = hit_audit_pds_conflicts(a, id, -1);
    if (*conflicts) printf("conflict\n    %s\n", conflicts);
    free(conflicts);
}

int main(int argc, char **argv)
{
    const char *root_arg = NULL;
    char *root;
    int first = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--root") && i + 1 < argc) root_arg = argv[++i];
        else if (!first) first = i;
    }
    root = root_arg ? util_xstrdup(root_arg) : find_root();
    if (!root) {
        fprintf(stderr, "hit_audit: no src/pl_dmg.c here or above; give --root DIR\n");
        return 2;
    }
    HitAudit *a = hit_audit_new(root);
    int conflicts = 0;
    if (first) {
        for (int i = first; i < argc; i++) {
            if (!strcmp(argv[i], "--root")) {
                i++;
                continue;
            }
            print_char(a, root, strtoll(argv[i], NULL, 16));
        }
    } else {
        for (int64_t id = 0; id < 0x3b; id++) {
            const ConstChar *c = constants_char_by_id(id);
            if (!c || (id >= 0x18 && id <= 0x1a)) continue; /* Abyss is out of scope */
            const HaItems *items = hit_audit_char(a, id);
            size_t n[4] = {0, 0, 0, 0};
            for (size_t i = 0; i < items->n; i++) n[items->v[i].kind]++;
            printf("%02llx %-22s code %3zu  attribute %3zu  table %3zu  engine %3zu\n", (long long)id, c->name, n[HA_CODE],
                   n[HA_ATTR], n[HA_TABLE], n[HA_ENGINE]);
        }
        for (int64_t id = 0; id < 0x3b; id++) { /* after the counts: what PDS cannot take, if anything */
            char *text = (id >= 0x18 && id <= 0x1a) || !constants_char_by_id(id) ? util_xstrdup("") : hit_audit_pds_conflicts(a, id, -1);
            if (*text) printf("%sconflict  %02llx  %s\n", conflicts++ ? "" : "\n", (long long)id, text);
            free(text);
        }
    }
    hit_audit_free(a);
    free(root);
    return conflicts ? 1 : 0;
}
