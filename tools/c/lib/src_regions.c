/* src_regions: see src_regions.h. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "src_regions.h"
#include "util.h"

const SrcFile src_files[SRC_FILE_COUNT] = {
    [SRC_FILE_ACT] = {"src/pl_act.c", "src\\pl_act.c", SRC_FILE_ACT},
    [SRC_FILE_BOUNCE] = {"src/pl_bounce.c", "src\\pl_bounce.c", SRC_FILE_BOUNCE},
    [SRC_FILE_COM] = {"src/pl_com.c", "src\\pl_com.c", SRC_FILE_COM},
    [SRC_FILE_PDS] = {"src/pl_pds.c", "src\\pl_pds.c", SRC_FILE_PDS},
    [SRC_FILE_RULES_CANCEL_RULES] = {"src/rules/cancel_rules.h", "src\\rules\\cancel_rules.h", SRC_FILE_COM},
    [SRC_FILE_RULES_NML_CANCEL_RULES] = {"src/rules/nml_cancel_rules.h", "src\\rules\\nml_cancel_rules.h", SRC_FILE_COM},
    [SRC_FILE_RULES_RBEAT_CHAIN_LEN] = {"src/rules/rbeat_chain_len.h", "src\\rules\\rbeat_chain_len.h", SRC_FILE_COM},
    [SRC_FILE_RULES_RBEAT_RULES] = {"src/rules/rbeat_rules.h", "src\\rules\\rbeat_rules.h", SRC_FILE_COM},
    [SRC_FILE_RULES_CHAIN_OFF_RULES] = {"src/rules/chain_off_rules.h", "src\\rules\\chain_off_rules.h", SRC_FILE_COM},
    [SRC_FILE_RULES_NML_FROM_RULES] = {"src/rules/nml_from_rules.h", "src\\rules\\nml_from_rules.h", SRC_FILE_COM},
    [SRC_FILE_RULES_RBEAT_CMD_NMLS] = {"src/rules/rbeat_cmd_nmls.h", "src\\rules\\rbeat_cmd_nmls.h", SRC_FILE_COM},
    [SRC_FILE_RULES_AIR_HIT_RULES] = {"src/rules/air_hit_rules.h", "src\\rules\\air_hit_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_GROUND_HIT_RULES] = {"src/rules/ground_hit_rules.h", "src\\rules\\ground_hit_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_BOUNCE_RULES] = {"src/rules/bounce_rules.h", "src\\rules\\bounce_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_LAUNCH_RULES] = {"src/rules/launch_rules.h", "src\\rules\\launch_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_HARD_DOWN_RULES] = {"src/rules/hard_down_rules.h", "src\\rules\\hard_down_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_SOFT_DOWN_RULES] = {"src/rules/soft_down_rules.h", "src\\rules\\soft_down_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_CATCH_BOUNCE_RULES] = {"src/rules/catch_bounce_rules.h", "src\\rules\\catch_bounce_rules.h", SRC_FILE_BOUNCE},
    [SRC_FILE_RULES_PDS_RULES] = {"src/rules/pds_rules.h", "src\\rules\\pds_rules.h", SRC_FILE_PDS},
    [SRC_FILE_RULES_PDS_MOVE_OPTS] = {"src/rules/pds_move_opts.h", "src\\rules\\pds_move_opts.h", SRC_FILE_PDS},
    [SRC_FILE_RULES_PDS_EXEMPT_INSTALLS] = {"src/rules/pds_exempt_installs.h", "src\\rules\\pds_exempt_installs.h", SRC_FILE_PDS},
};

/* the regex texts, as string literals, from the marker names */
#define RE3(b, e) "(/\\*\\s*" b "\\s*\\*/)(.*?)(/\\*\\s*" e "\\s*\\*/)"
#define RE1(b, e) "/\\*\\s*" b "\\s*\\*/(.*?)/\\*\\s*" e "\\s*\\*/"
#define MARKED(file, name) {file, name "_BEGIN", name "_END", RE3(name "_BEGIN", name "_END"), RE1(name "_BEGIN", name "_END")}
#define UNMARKED(file) {file, NULL, NULL, NULL, NULL}

const SrcRegion src_regions[SRC_REGION_COUNT] = {
    [SRC_REGION_CANCEL_RULES] = MARKED(SRC_FILE_RULES_CANCEL_RULES, "CANCEL_RULES"),
    [SRC_REGION_NML_CANCEL_RULES] = MARKED(SRC_FILE_RULES_NML_CANCEL_RULES, "NML_CANCEL_RULES"),
    [SRC_REGION_RBEAT_CHAIN_LEN] = MARKED(SRC_FILE_RULES_RBEAT_CHAIN_LEN, "RBEAT_CHAIN_LEN"),
    [SRC_REGION_REVERSE_BEAT] = MARKED(SRC_FILE_RULES_RBEAT_RULES, "REVERSE_BEAT"),
    [SRC_REGION_CHAIN_RULES] = MARKED(SRC_FILE_RULES_CHAIN_OFF_RULES, "CHAIN_RULES"),
    [SRC_REGION_NML_FROM_RULES] = MARKED(SRC_FILE_RULES_NML_FROM_RULES, "NML_FROM_RULES"),
    [SRC_REGION_RBEAT_CMD_NMLS] = MARKED(SRC_FILE_RULES_RBEAT_CMD_NMLS, "RBEAT_CMD_NMLS"),
    [SRC_REGION_BOUNCE_RULES] = MARKED(SRC_FILE_RULES_BOUNCE_RULES, "BOUNCE_RULES"),
    [SRC_REGION_LAUNCH_RULES] = MARKED(SRC_FILE_RULES_LAUNCH_RULES, "LAUNCH_RULES"),
    [SRC_REGION_HARD_DOWN_RULES] = MARKED(SRC_FILE_RULES_HARD_DOWN_RULES, "HARD_DOWN_RULES"),
    [SRC_REGION_SOFT_DOWN_RULES] = MARKED(SRC_FILE_RULES_SOFT_DOWN_RULES, "SOFT_DOWN_RULES"),
    [SRC_REGION_CATCH_BOUNCE_RULES] = MARKED(SRC_FILE_RULES_CATCH_BOUNCE_RULES, "CATCH_BOUNCE_RULES"),
    [SRC_REGION_AIR_HIT_RULES] = MARKED(SRC_FILE_RULES_AIR_HIT_RULES, "AIR_HIT_RULES"),
    [SRC_REGION_GROUND_HIT_RULES] = MARKED(SRC_FILE_RULES_GROUND_HIT_RULES, "GROUND_HIT_RULES"),
    [SRC_REGION_PDS_RULES] = MARKED(SRC_FILE_RULES_PDS_RULES, "PDS_RULES"),
    [SRC_REGION_PDS_OPTS] = MARKED(SRC_FILE_RULES_PDS_MOVE_OPTS, "PDS_OPTS"),
    [SRC_REGION_PDS_INSTALLS] = MARKED(SRC_FILE_RULES_PDS_EXEMPT_INSTALLS, "PDS_INSTALLS"),
    [SRC_REGION_GAUGE_TBL] = UNMARKED(SRC_FILE_ACT),
    [SRC_REGION_GAUGE_ADD] = UNMARKED(SRC_FILE_ACT),
};

const char *src_region_path(SrcRegionId id)
{
    return src_files[src_regions[id].file].slash;
}

char *src_region_text(const char *root, SrcRegionId id)
{
    const SrcRegion *r = &src_regions[id];
    if (!r->begin) return NULL;
    char *path = util_path_join(root, src_region_path(id)), *text = util_read_text(path);
    free(path);
    if (!text) return NULL;
    char begin[96], end[96];
    snprintf(begin, sizeof begin, "/* %s */", r->begin);
    snprintf(end, sizeof end, "/* %s */", r->end);
    char *b = strstr(text, begin), *e = b ? strstr(b, end) : NULL, *out = NULL;
    if (b && e) {
        b += strlen(begin);
        if (*b == '\n') b++;
        while (e > b && e[-1] != '\n') e--; /* the end marker's own line is left out, with its indent */
        out = util_xstrndup(b, e > b ? (size_t)(e - b) : 0);
    }
    free(text);
    return out;
}

/* ---- a file's text with its row files spliced in ---- */

static void map_push(SrcLineMap *map, int file, int line)
{
    if (!map) return;
    SrcLineOrigin o = {file, line};
    VEC_PUSH(map, o);
}

char *src_read_spliced(const char *root, const char *rel, StrList *included, SrcLineMap *map)
{
    char *path = util_path_join(root, rel), *text = util_read_text(path);
    free(path);
    if (!text) return NULL;
    const char *dir_end = strrchr(rel, '/');
    size_t dir_len = dir_end ? (size_t)(dir_end - rel) + 1 : 0;
    StrBuf out;
    sb_init(&out);
    if (map) *map = (SrcLineMap){0};
    const char *p = text;
    int line = 0;
    while (*p) {
        line++;
        const char *eol = strchr(p, '\n'), *next = eol ? eol + 1 : p + strlen(p);
        const char *q = p;
        while (*q == ' ' || *q == '\t') q++;
        char name[160];
        int n = 0;
        if (!strncmp(q, "#include \"rules/", 15) && sscanf(q, "#include \"%159[^\"]\"%n", name, &n) == 1 && n) {
            char *inc_rel = util_xmalloc(dir_len + strlen(name) + 1);
            memcpy(inc_rel, rel, dir_len);
            strcpy(inc_rel + dir_len, name);
            char *inc_path = util_path_join(root, inc_rel), *inc = util_read_text(inc_path);
            free(inc_path);
            if (inc) {
                sb_puts(&out, inc);
                if (*inc && inc[strlen(inc) - 1] != '\n') sb_putc(&out, '\n');
                if (included) strlist_push(included, inc_rel);
                if (map) {
                    int k = 0;
                    for (const char *c = inc; *c; c++)
                        if (*c == '\n') map_push(map, (int)included->n, ++k);
                    if (*inc && inc[strlen(inc) - 1] != '\n') map_push(map, (int)included->n, ++k);
                }
                free(inc);
                free(inc_rel);
                p = next;
                continue;
            }
            free(inc_rel);
        }
        sb_putn(&out, p, (size_t)(next - p));
        if (eol || *p) map_push(map, 0, line);
        p = next;
    }
    free(text);
    return sb_take(&out);
}

/* ---- the other way: a text written as root's file with its row regions moved out ---- */

/* the folder of path (forward or back slashes) is made */
static bool mkparent(const char *path)
{
    char *dir = util_xstrdup(path), *cut = strrchr(dir, '/');
    if (strrchr(dir, '\\') > cut) cut = strrchr(dir, '\\');
    bool ok = true;
    if (cut) {
        *cut = '\0';
        ok = util_mkdirs(dir);
    }
    free(dir);
    return ok;
}

bool src_write_split(const char *root, const char *rel, const char *text)
{
    char *cur = util_xstrdup(text);
    bool ok = true;
    for (int f = 0; f < SRC_FILE_COUNT && ok; f++) {
        if (src_files[f].home == (SrcFileId)f || strcmp(src_files[src_files[f].home].slash, rel)) continue;
        for (int r = 0; r < SRC_REGION_COUNT && ok; r++) {
            if (src_regions[r].file != (SrcFileId)f || !src_regions[r].begin) continue;
            char begin[96], end[96];
            snprintf(begin, sizeof begin, "/* %s */", src_regions[r].begin);
            snprintf(end, sizeof end, "/* %s */", src_regions[r].end);
            char *b = strstr(cur, begin), *e = b ? strstr(b, end) : NULL;
            if (!b || !e) continue;
            while (b > cur && b[-1] != '\n') b--;
            e += strlen(end);
            while (*e && *e != '\n') e++;
            if (*e == '\n') e++;
            char *piece = util_xstrndup(b, (size_t)(e - b)), *row_path = util_path_join(root, src_files[f].slash);
            ok = mkparent(row_path) && util_write_bytes(row_path, piece, strlen(piece));
            free(piece);
            free(row_path);
            StrBuf out;
            sb_init(&out);
            sb_putn(&out, cur, (size_t)(b - cur));
            const char *home = src_files[src_files[f].home].slash; /* the include names the row file below the folder of its home */
            sb_printf(&out, "#include \"%s\"\n", src_files[f].slash + (strrchr(home, '/') - home) + 1);
            sb_puts(&out, e);
            free(cur);
            cur = sb_take(&out);
        }
    }
    char *path = util_path_join(root, rel);
    ok = ok && mkparent(path) && util_write_bytes(path, cur, strlen(cur));
    free(path);
    free(cur);
    return ok;
}
