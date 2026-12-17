/* rule_rows: see rule_rows.h. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "hit_audit.h"
#include "nml_cancels.h"
#include "rule_rows.h"
#include "src_patch.h"
#include "util.h"

const RuleTable rule_tables[RULE_COUNT] = {
    [RULE_CANCEL_RULES] = {"cancel_rules", "cancel_rules[]", SRC_FILE_COM, RULE_ORDER_FREE},
    [RULE_NML_CANCEL_RULES] = {"nml_cancel_rules", "nml_cancel_rules[]", SRC_FILE_COM, RULE_ORDER_FREE},
    [RULE_RBEAT_CHAIN_LEN] = {"rbeat_chain_len", "rbeat_chain_len[][3]", SRC_FILE_COM, RULE_POSITION},
    [RULE_RBEAT_RULES] = {"rbeat_rules", "rbeat_rules[]", SRC_FILE_COM, RULE_FIRST_MATCH},
    [RULE_CHAIN_OFF_RULES] = {"chain_off_rules", "chain_off_rules[]", SRC_FILE_COM, RULE_ORDER_FREE},
    [RULE_NML_FROM_RULES] = {"nml_from_rules", "nml_from_rules[]", SRC_FILE_COM, RULE_ORDER_FREE},
    [RULE_RBEAT_CMD_NMLS] = {"rbeat_cmd_nmls", "rbeat_cmd_nmls[]", SRC_FILE_COM, RULE_FIRST_MATCH},
    [RULE_BOUNCE_RULES] = {"bounce_rules", "bounce_rules[]", SRC_FILE_BOUNCE, RULE_FIRST_MATCH},
    [RULE_LAUNCH_RULES] = {"launch_rules", "launch_rules[]", SRC_FILE_BOUNCE, RULE_FIRST_MATCH},
    [RULE_HARD_DOWN_RULES] = {"hard_down_rules", "hard_down_rules[]", SRC_FILE_BOUNCE, RULE_FIRST_MATCH},
    [RULE_SOFT_DOWN_RULES] = {"soft_down_rules", "soft_down_rules[]", SRC_FILE_BOUNCE, RULE_ORDER_FREE},
    [RULE_AIR_HIT_RULES] = {"air_hit_rules", "air_hit_rules[]", SRC_FILE_BOUNCE, RULE_FIRST_MATCH},
    [RULE_GROUND_HIT_RULES] = {"ground_hit_rules", "ground_hit_rules[]", SRC_FILE_BOUNCE, RULE_FIRST_MATCH},
    [RULE_CATCH_BOUNCE_RULES] = {"catch_bounce_rules", "catch_bounce_rules[]", SRC_FILE_BOUNCE, RULE_FIRST_MATCH},
    [RULE_PDS_RULES] = {"pds_rules", "pds_rules[]", SRC_FILE_PDS, RULE_ORDER_FREE},
    [RULE_PDS_MOVE_OPTS] = {"pds_move_opts", "pds_move_opts[]", SRC_FILE_PDS, RULE_FIRST_MATCH},
    [RULE_PDS_EXEMPT_INSTALLS] = {"pds_exempt_installs", "pds_exempt_installs[]", SRC_FILE_PDS, RULE_ORDER_FREE},
};

/* ---- reading the rows ---- */

/* A copy of s of the same length with the inside of comments and of string and character literals blanked (newlines kept), so
 * that braces and commas in them are not seen. */
static char *mask_text(const char *s)
{
    size_t n = strlen(s);
    char *m = util_xstrndup(s, n);
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '/' && s[i + 1] == '*') {
            size_t j = i + 2;
            while (j < n && !(s[j] == '*' && s[j + 1] == '/')) j++;
            for (size_t k = i; k < n && k < j + 2; k++)
                if (m[k] != '\n') m[k] = ' ';
            i = j + 1;
        } else if (s[i] == '/' && s[i + 1] == '/') {
            size_t j = i;
            while (j < n && s[j] != '\n') m[j++] = ' ';
            i = j;
        } else if (s[i] == '"' || s[i] == '\'') {
            char q = s[i];
            size_t j = i + 1;
            while (j < n && s[j] != q && s[j] != '\n') {
                if (s[j] == '\\' && j + 1 < n) m[j++] = ' ';
                m[j++] = ' ';
            }
            i = j;
        }
    }
    return m;
}

static bool is_ident(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static const char *skip_blank(const char *p)
{
    while (*p && isspace((unsigned char)*p)) p++;
    return p;
}

/* the table's initializer: the offset of its `{` and of the matching `}` in the masked text; false when it is not there */
static bool find_initializer(const char *m, const char *decl, size_t *open, size_t *close)
{
    size_t dl = strlen(decl);
    for (const char *p = strstr(m, decl); p; p = strstr(p + 1, decl)) {
        if (p > m && is_ident(p[-1])) continue;
        const char *q = skip_blank(p + dl);
        if (*q != '=') continue;
        q = skip_blank(q + 1);
        if (*q != '{') continue;
        int depth = 0;
        const char *e = q;
        for (; *e; e++) {
            if (*e == '{') depth++;
            if (*e == '}' && --depth == 0) break;
        }
        if (!*e) return false;
        *open = (size_t)(q - m);
        *close = (size_t)(e - m);
        return true;
    }
    return false;
}

/* white space collapsed to one space, the ends trimmed */
static char *collapse(const char *s, size_t n)
{
    StrBuf sb;
    sb_init(&sb);
    bool pending = false;
    for (size_t i = 0; i < n; i++) {
        if (isspace((unsigned char)s[i])) {
            pending = sb.s && *sb.s;
            continue;
        }
        if (pending) sb_putc(&sb, ' ');
        pending = false;
        sb_putc(&sb, s[i]);
    }
    return sb_take(&sb);
}

/* the comment right after position at, on the same line ("" if none), edge spaces cut */
static char *trailing_comment(const char *raw, size_t at)
{
    const char *p = raw + at;
    while (*p == ' ' || *p == '\t') p++;
    if (p[0] == '/' && p[1] == '*') {
        const char *e = strstr(p + 2, "*/");
        if (e) return collapse(p + 2, (size_t)(e - p - 2));
    } else if (p[0] == '/' && p[1] == '/') {
        const char *e = strchr(p, '\n');
        return collapse(p + 2, e ? (size_t)(e - p - 2) : strlen(p + 2));
    }
    return util_xstrdup("");
}

bool rule_rows_read(const char *root, RuleTableId id, RuleRows *out)
{
    *out = (RuleRows){0};
    const RuleTable *t = &rule_tables[id];
    char *raw = src_read_spliced(root, src_files[t->head].slash, NULL);
    if (!raw) return false;
    char *m = mask_text(raw);
    size_t open, close;
    if (!find_initializer(m, t->decl, &open, &close)) {
        free(raw);
        free(m);
        return false;
    }
    size_t pos = open + 1;
    while (pos < close) {
        while (pos < close && isspace((unsigned char)m[pos])) pos++;
        if (pos >= close) break;
        size_t start = pos, end;
        if (m[pos] == '{') {
            int depth = 0;
            for (end = pos; end < close; end++) {
                if (m[end] == '{') depth++;
                if (m[end] == '}' && --depth == 0) break;
            }
            end++;
        } else {
            int depth = 0;
            for (end = pos; end < close; end++) {
                if (m[end] == '(' || m[end] == '{') depth++;
                if (m[end] == ')' || m[end] == '}') depth--;
                if (m[end] == ',' && depth == 0) break;
            }
        }
        size_t after = end;
        const char *c = skip_blank(m + end);
        if (*c == ',' && (size_t)(c - m) < close) after = (size_t)(c - m) + 1;
        RuleRow row = {collapse(m + start, end - start), trailing_comment(raw, after)};
        if (*row.text) {
            VEC_PUSH(out, row);
        } else {
            free(row.text);
            free(row.comment);
        }
        pos = after > start ? after : start + 1;
    }
    free(raw);
    free(m);
    return true;
}

void rule_rows_free(RuleRows *rows)
{
    for (size_t i = 0; i < rows->n; i++) {
        free(rows->v[i].text);
        free(rows->v[i].comment);
    }
    VEC_FREE(rows);
}

/* ---- the dump ---- */

static bool write_file(const char *dir, const char *name, const char *text, char **err)
{
    char *path = util_path_join(dir, name);
    bool ok = util_write_bytes(path, text, strlen(text));
    if (!ok) *err = util_xstrdup("cannot write the dump file");
    free(path);
    return ok;
}

static char *rows_text(const char *root, RuleTableId id)
{
    RuleRows rows;
    StrBuf sb;
    sb_init(&sb);
    if (!rule_rows_read(root, id, &rows)) {
        sb_puts(&sb, "# not found\n");
    } else {
        for (size_t i = 0; i < rows.n; i++) sb_printf(&sb, "%s\n", rows.v[i].text);
        rule_rows_free(&rows);
    }
    return sb_take(&sb);
}

static char *reader_cancel(const char *root)
{
    CancelVec v = {0};
    StrBuf sb;
    sb_init(&sb);
    c_data_parse_cancel_rules(root, &v);
    for (size_t i = 0; i < v.n; i++) {
        const CancelRule *r = &v.v[i];
        sb_printf(&sb, "%lld %lld %lld %lld %u\n", (long long)r->pl_type, (long long)r->act_kind, (long long)r->move_id,
                  (long long)r->flags, (unsigned)r->vers);
    }
    c_data_cancel_rules_free(&v);
    return sb_take(&sb);
}

static char *reader_nml_cancel(const char *root)
{
    NmlRuleMap map = {0};
    SrcPatchErr err = {0};
    StrBuf sb;
    sb_init(&sb);
    if (!nml_cancels_read_rules(root, &map, &err)) sb_printf(&sb, "# %s\n", err.msg ? err.msg : "failed");
    for (size_t i = 0; i < map.n; i++)
        for (size_t k = 0; k < map.v[i].rules.n; k++) {
            const NmlRule *r = &map.v[i].rules.v[k];
            sb_printf(&sb, "%lld %lld %lld %lld\n", (long long)map.v[i].pl_type, (long long)r->src, (long long)r->tgt,
                      (long long)r->dirs);
        }
    nml_cancels_rule_map_free(&map);
    src_patch_err_free(&err);
    return sb_take(&sb);
}

static char *reader_chain_len(const char *root)
{
    StrBuf sb;
    sb_init(&sb);
    for (int id = 0; id <= 0x3a; id++) {
        int64_t air[2] = {0, 0};
        int64_t pct = c_data_parse_rbeat_default(root, id, air);
        sb_printf(&sb, "%02x %lld %lld %lld\n", id, (long long)pct, (long long)air[0], (long long)air[1]);
    }
    return sb_take(&sb);
}

static char *reader_rbeat(const char *root)
{
    RbeatVec v = {0};
    StrBuf sb;
    sb_init(&sb);
    c_data_parse_rbeat_rules(root, &v);
    for (size_t i = 0; i < v.n; i++) sb_printf(&sb, "%lld %lld\n", (long long)v.v[i].pl_type, (long long)v.v[i].pct);
    c_data_rbeat_rules_free(&v);
    return sb_take(&sb);
}

static char *reader_chain_off(const char *root)
{
    ChainOffVec v = {0};
    StrBuf sb;
    sb_init(&sb);
    c_data_parse_chain_off_rules(root, &v);
    for (size_t i = 0; i < v.n; i++) sb_printf(&sb, "%lld\n", (long long)v.v[i].pl_type);
    c_data_chain_off_rules_free(&v);
    return sb_take(&sb);
}

static char *reader_nml_from(const char *root)
{
    NmlFromVec v = {0};
    StrBuf sb;
    sb_init(&sb);
    c_data_parse_nml_from_rules(root, &v);
    for (size_t i = 0; i < v.n; i++)
        sb_printf(&sb, "%lld %lld %lld %lld\n", (long long)v.v[i].pl_type, (long long)v.v[i].tgt, (long long)v.v[i].dirs,
                  (long long)v.v[i].src);
    c_data_nml_from_rules_free(&v);
    return sb_take(&sb);
}

static void bounce_air(StrBuf *sb, const char *what, const BounceAir *a)
{
    if (a->on) sb_printf(sb, " %s(%lld %lld %lld %lld)", what, (long long)a->down, (long long)a->launch, (long long)a->vector,
                         (long long)a->power);
}

static char *reader_bounce(const char *root)
{
    BounceVec v = {0};
    StrBuf sb;
    sb_init(&sb);
    c_data_parse_bounce_rules(root, &v);
    for (size_t i = 0; i < v.n; i++) {
        const BounceRule *r = &v.v[i];
        sb_printf(&sb, "%lld %lld %lld %lld %lld %.3f", (long long)r->pl_type, (long long)r->atck_no, (long long)r->need_air,
                  (long long)r->prop, (long long)r->no_fly_screen, r->height);
        bounce_air(&sb, "air0", &r->air[0]);
        bounce_air(&sb, "air1", &r->air[1]);
        bounce_air(&sb, "gnd0", &r->ground[0]);
        bounce_air(&sb, "gnd1", &r->ground[1]);
        sb_putc(&sb, '\n');
    }
    c_data_bounce_rules_free(&v);
    return sb_take(&sb);
}

static char *reader_pds(const char *root)
{
    PdsData d = {0};
    StrBuf sb;
    sb_init(&sb);
    c_data_parse_pds(root, &d);
    for (size_t i = 0; i < d.exempt.n; i++) sb_printf(&sb, "rule %lld %lld\n", (long long)d.exempt.v[i].pl_type, (long long)d.exempt.v[i].atck_no);
    for (size_t i = 0; i < d.opts.n; i++)
        sb_printf(&sb, "opt %lld %lld %lld %lld\n", (long long)d.opts.v[i].pl_type, (long long)d.opts.v[i].atck_no,
                  (long long)d.opts.v[i].group, (long long)d.opts.v[i].free_uses);
    for (size_t i = 0; i < d.installs.n; i++) sb_printf(&sb, "install %lld\n", (long long)d.installs.v[i].id);
    c_data_pds_free(&d);
    return sb_take(&sb);
}

/* the table rows hit_audit finds, by character: the line numbers and the file's own name for the row are left out */
static char *reader_hit_audit(const char *root)
{
    HitAudit *a = hit_audit_new(root);
    StrBuf sb;
    sb_init(&sb);
    for (int id = 0; id <= 0x3a; id++) {
        const HaItems *items = hit_audit_char(a, id);
        for (size_t i = 0; items && i < items->n; i++) {
            const HaItem *it = &items->v[i];
            if (it->kind != HA_TABLE) continue;
            sb_printf(&sb, "%02x %lld %s | %s\n", id, (long long)it->atck_no, it->what, it->text);
        }
    }
    hit_audit_free(a);
    return sb_take(&sb);
}

bool rule_rows_dump(const char *root, const char *dir, char **err)
{
    static const struct {
        const char *name;
        char *(*read)(const char *root);
    } readers[] = {
        {"reader_cancel_rules.txt", reader_cancel},     {"reader_nml_cancel_rules.txt", reader_nml_cancel},
        {"reader_rbeat_chain_len.txt", reader_chain_len}, {"reader_rbeat_rules.txt", reader_rbeat},
        {"reader_chain_off_rules.txt", reader_chain_off}, {"reader_nml_from_rules.txt", reader_nml_from},
        {"reader_bounce.txt", reader_bounce},           {"reader_pds.txt", reader_pds},
        {"reader_hit_audit.txt", reader_hit_audit},
    };
    *err = NULL;
    if (!util_mkdirs(dir)) {
        *err = util_xstrdup("cannot make the dump folder");
        return false;
    }
    for (int i = 0; i < RULE_COUNT; i++) {
        char name[96], *text = rows_text(root, (RuleTableId)i);
        snprintf(name, sizeof name, "%s.txt", rule_tables[i].name);
        bool ok = write_file(dir, name, text, err);
        free(text);
        if (!ok) return false;
    }
    for (size_t i = 0; i < sizeof readers / sizeof *readers; i++) {
        char *text = readers[i].read(root);
        bool ok = write_file(dir, readers[i].name, text, err);
        free(text);
        if (!ok) return false;
    }
    return true;
}
