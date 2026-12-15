/* Tests of lib/char_props (tools/move_editor/char_props.py): 13 of the 15 cases of
 * tools/move_editor/test_char_props.py, with the Python's literals, and test_copied_tables.py's one case.
 *
 * The cases that read take the real tree (test_root()); every write goes to a copy under
 * <build>/test_tmp/char_props/<case>, made as the Python's temp_repo makes it: the files src_stage.stage_files lists
 * for the character, less the Timer_Gauge_Set and nml_cancels sources (the readers and writers of char_props do not
 * open them; they come with the port of src_stage). Left in Python:
 *  - StageTests.test_20_stage_op_preflight_commit needs src_stage (SrcStage, SrcOp): it is ported with src_stage;
 *  - HopTraceTests.test_30_ryu_neutral_jump_peak_matches_hop_trace needs a headless run of the installed PC port. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git.h"
#include "char_props.h"
#include "constants.h"
#include "pyfloat.h"
#include "pyre.h"
#include "test.h"
#include "util.h"

void suite_char_props(void);

static StrList W;
static SrcPatchErr E;

/* ---- files ---- */

static void rm_tree(const char *dir)
{
    char pat[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            char sub[MAX_PATH * 2];
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) rm_tree(sub);
            else if (!DeleteFileA(sub)) { /* attributes only on a refusal: a linked file shares them with the real tree */
                SetFileAttributesA(sub, fd.dwFileAttributes & ~(DWORD)FILE_ATTRIBUTE_READONLY);
                DeleteFileA(sub);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

static unsigned char *read_all(const char *path, size_t *len)
{
    unsigned char *b = util_read_bytes(path, len);
    if (!b) util_die("cannot read %s", path);
    return b;
}

/* read_text(encoding="latin-1"): the bytes with universal newlines */
static char *read_text(const char *path)
{
    size_t n, j = 0;
    char *b = (char *)read_all(path, &n);
    for (size_t i = 0; i < n; i++) {
        if (b[i] == '\r') {
            b[j++] = '\n';
            if (i + 1 < n && b[i + 1] == '\n') i++;
        } else {
            b[j++] = b[i];
        }
    }
    b[j] = 0;
    return b;
}

static void put_bytes(const char *path, const void *data, size_t len)
{
    if (!util_write_bytes(path, data, len)) util_die("cannot write %s", path);
}

/* temp_repo(char_id): a copy of the files the properties of one character use, under test_tmp()/char_props/name. Each file
 * is a hard link to the real tree's where the system allows it (a copy otherwise): every write of the cases goes through
 * util_write_bytes, which replaces a file with more than one name instead of writing it in place, so the real tree is
 * never written; nothing here sets a time or an attribute on these files. */
static char *temp_repo(int cid, const char *name)
{
    char *base = backup_git_path_join(test_tmp(), "char_props"), *tmp = backup_git_path_join(base, name);
    char own[32], def[32];
    StrList rel = {0}, cpf = char_props_files_for(cid);
    free(base);
    rm_tree(tmp);
    if (!util_mkdirs(tmp)) util_die("cannot create %s", tmp);
    snprintf(own, sizeof own, "src/s_pl%02x.c", cid);
    snprintf(def, sizeof def, "include/pl%02x_def.h", cid);
    strlist_push(&rel, own);
    strlist_push(&rel, "src/chrdef.c");
    strlist_push(&rel, "src/sel_light.c");
    strlist_push(&rel, "src/sel_label.c");
    strlist_push(&rel, def);
    for (size_t i = 0; i < cpf.n; i++) strlist_push(&rel, cpf.v[i]);
    for (size_t i = 0; i < rel.n; i++) {
        char *from = backup_git_path_join(test_root(), rel.v[i]), *to = backup_git_path_join(tmp, rel.v[i]);
        if (util_file_exists(from)) {
            char *dir = util_xstrdup(to), *slash = strrchr(dir, '\\');
            const DWORD not_plain = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM |
                                    FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY;
            DWORD attr = GetFileAttributesA(from);
            if (slash) *slash = 0;
            util_mkdirs(dir);
            if (attr == INVALID_FILE_ATTRIBUTES || (attr & not_plain) || !CreateHardLinkA(to, from, NULL)) {
                size_t n;
                unsigned char *b = read_all(from, &n);
                put_bytes(to, b, n);
                free(b);
            }
            free(dir);
        }
        free(from);
        free(to);
    }
    strlist_free(&rel);
    strlist_free(&cpf);
    return tmp;
}

/* snapshot: the bytes of char_props.files_for(cid) that exist under root */
typedef struct {
    StrList rel;
    VEC(unsigned char *) bytes;
    VEC(size_t) lens;
} Snap;

static Snap snapshot(const char *root, int cid)
{
    Snap s = {0};
    StrList f = char_props_files_for(cid);
    for (size_t i = 0; i < f.n; i++) {
        char *p = backup_git_path_join(root, f.v[i]);
        if (util_file_exists(p)) {
            size_t n;
            unsigned char *b = read_all(p, &n);
            strlist_push(&s.rel, f.v[i]);
            VEC_PUSH(&s.bytes, b);
            VEC_PUSH(&s.lens, n);
        }
        free(p);
    }
    strlist_free(&f);
    return s;
}

static void snap_free(Snap *s)
{
    for (size_t i = 0; i < s->bytes.n; i++) free(s->bytes.v[i]);
    VEC_FREE(&s->bytes);
    VEC_FREE(&s->lens);
    strlist_free(&s->rel);
}

/* the files of a and b whose bytes differ, joined with "," ("" when none) */
static char *snap_diff(const Snap *a, const Snap *b)
{
    StrBuf sb;
    sb_init(&sb);
    if (a->rel.n != b->rel.n) util_die("snapshots of different files");
    for (size_t i = 0; i < a->rel.n; i++)
        if (a->lens.v[i] != b->lens.v[i] || memcmp(a->bytes.v[i], b->bytes.v[i], a->lens.v[i]))
            sb_printf(&sb, "%s%s", sb.len ? "," : "", a->rel.v[i]);
    return sb_take(&sb);
}

/* the files of written (paths under root) whose bytes differ from base's, joined with ","; a file base does not hold is
 * listed too */
static char *snap_diff_written(const Snap *base, const char *root, const StrList *written)
{
    StrBuf sb;
    size_t n = strlen(root);
    sb_init(&sb);
    for (size_t i = 0; i < written->n; i++) {
        const char *p = written->v[i];
        char *rel;
        size_t k = 0;
        bool same = false;
        if (strncmp(p, root, n) || (p[n] != '\\' && p[n] != '/')) {
            sb_printf(&sb, "%s%s", sb.len ? "," : "", p);
            continue;
        }
        rel = util_xstrdup(p + n + 1);
        for (char *c = rel; *c; c++)
            if (*c == '\\') *c = '/';
        while (k < base->rel.n && strcmp(base->rel.v[k], rel)) k++;
        if (k < base->rel.n) {
            size_t len;
            unsigned char *b = read_all(p, &len);
            same = len == base->lens.v[k] && !memcmp(b, base->bytes.v[k], len);
            free(b);
        }
        if (!same) sb_printf(&sb, "%s%s", sb.len ? "," : "", rel);
        free(rel);
    }
    return sb_take(&sb);
}

#define CHECK_SNAP_SAME(a, b)                                                                                          \
    do {                                                                                                               \
        char *d_ = snap_diff((a), (b));                                                                                \
        CHECK_STR_EQ(d_, "");                                                                                          \
        free(d_);                                                                                                      \
    } while (0)

static CharProps read_ok(const char *root, int cid)
{
    CharProps cp;
    SrcPatchErr e = {0};
    if (!char_props_read_character(root, cid, &cp, &e)) util_die("read_character 0x%02x: %s", cid, e.msg);
    return cp;
}

static CharProp *get(const CharProps *cp, const char *id)
{
    CharProp *p = char_props_get(cp, id);
    if (!p) util_die("KeyError: %s", id);
    return p;
}

static int64_t val(const char *root, int cid, const char *id)
{
    CharProps cp = read_ok(root, cid);
    int64_t v = get(&cp, id)->value;
    char_props_free(&cp);
    return v;
}

static double const_val(const char *root, int cid, const char *id)
{
    CharProps cp = read_ok(root, cid);
    CharConstant *c = char_props_constant(&cp, id);
    double v;
    if (!c) util_die("KeyError: %s", id);
    v = c->value;
    char_props_free(&cp);
    return v;
}

/* assertAlmostEqual(a, b, places) */
static bool almost(double a, double b, int places)
{
    return pyfloat_round(a - b, places) == 0;
}

static bool search(const char *pattern, int flags, const char *s)
{
    PyReMatch *m = pyre_search(pyre_cached(pattern, flags), s, 0, PYRE_END);
    bool found = m != NULL;
    pyre_match_free(m);
    return found;
}

static int64_t count_re(const char *pattern, const char *s)
{
    PyReFindall f = pyre_findall(pyre_cached(pattern, 0), s, 0, PYRE_END);
    int64_t n = (int64_t)f.n;
    pyre_findall_free(&f);
    return n;
}

/* "src/pl_sub.c" of "src/pl_sub.c:125" */
static bool site_file_is(const char *site, const char *file)
{
    const char *c = strchr(site, ':');
    return c && (size_t)(c - site) == strlen(file) && !strncmp(site, file, strlen(file));
}

#define OK(call) CHECK((call) && !E.type)
#define REFUSED(call)                                                                                                  \
    do {                                                                                                               \
        bool ok_ = (call);                                                                                             \
        CHECK(!ok_ && E.type && !strcmp(E.type, "SrcPatchError"));                                                     \
        src_patch_err_free(&E);                                                                                        \
    } while (0)

/* ---- ReadTests ---- */

/* the lines of a file of the real tree, read once for the whole pass of test_01_03_04 */
typedef struct {
    StrList paths;
    VEC(StrList) lines;
} LineCache;

static const StrList *cached_lines(LineCache *lc, const char *path)
{
    for (size_t i = 0; i < lc->paths.n; i++)
        if (!strcmp(lc->paths.v[i], path)) return &lc->lines.v[i];
    {
        char *text = read_text(path);
        StrList l = util_py_splitlines(text, false);
        free(text);
        strlist_push(&lc->paths, path);
        VEC_PUSH(&lc->lines, l);
        return &lc->lines.v[lc->lines.n - 1];
    }
}

static void line_cache_free(LineCache *lc)
{
    for (size_t i = 0; i < lc->lines.n; i++) strlist_free(&lc->lines.v[i]);
    VEC_FREE(&lc->lines);
    strlist_free(&lc->paths);
}

/* test_01: every character reads, with the same property ids, each in range and read somewhere */
static void check_01_reads(const CharProps *r, StrList *ids, bool *have)
{
    StrList this_ = {0};
    bool dup = false, peaks = true;
    for (size_t i = 0; i < r->props.n; i++) {
        for (size_t k = 0; k < this_.n; k++)
            if (!strcmp(this_.v[k], r->props.v[i].id)) dup = true;
        strlist_push(&this_, r->props.v[i].id);
    }
    CHECK(!dup);
    if (!*have) {
        for (size_t i = 0; i < this_.n; i++) strlist_push(ids, this_.v[i]);
        *have = true;
    }
    CHECK_INT_EQ(this_.n, ids->n);
    for (size_t i = 0; i < this_.n && i < ids->n; i++) CHECK_STR_EQ(this_.v[i], ids->v[i]);
    for (size_t i = 0; i < r->props.n; i++) {
        CharProp *p = &r->props.v[i];
        CHECK(p->lo <= p->value && p->value <= p->hi);
        CHECK(p->read_at.n > 0);
        CHECK(p->description[0] && p->name[0] && p->unit[0]);
        for (size_t k = 0; k < p->read_at.n; k++) {
            const char *site = p->read_at.v[k], *colon = strrchr(site, ':');
            char *f = util_xstrndup(site, (size_t)(colon - site)), *path = backup_git_path_join(test_root(), f);
            int64_t line = 0;
            CHECK(util_file_exists(path) && util_py_int(colon + 1, 10, &line) && line > 0);
            free(path);
            free(f);
        }
    }
    CHECK_INT_EQ(r->jumps.n, 9);
    for (size_t i = 0; i < r->jumps.n; i++)
        if (!(r->jumps.v[i].peak >= 0)) peaks = false;
    CHECK(peaks);
    strlist_free(&this_);
}

/* test_04: every constant names a line of its file that holds it, every read-only entry a file that exists */
static void check_04_places(const CharProps *r, LineCache *lc)
{
    const char *R = test_root();
    for (size_t i = 0; i < r->constants.n; i++) {
        CharConstant *k = &r->constants.v[i];
        char *path = backup_git_path_join(R, k->file);
        const StrList *lines = cached_lines(lc, path);
        CHECK(k->line <= (int64_t)lines->n);
        if ((!strcmp(k->kind, "dots") || !strcmp(k->kind, "raw") || !strcmp(k->kind, "frames")) && k->line >= 1 &&
            k->line <= (int64_t)lines->n)
            CHECK(strstr(lines->v[k->line - 1], strrchr(k->id, ':') + 1) != NULL);
        CHECK(k->description[0] != 0);
        free(path);
    }
    for (size_t i = 0; i < r->readonly.n; i++) {
        CharReadOnly *k = &r->readonly.v[i];
        char *path = backup_git_path_join(R, k->file);
        CHECK(util_file_exists(path) && k->why[0]);
        free(path);
    }
}

/* test_01_every_character_reads, test_03_air_dash_rows_and_families and test_04_constants_and_read_only_have_places in one
 * pass over the 59 characters: each character is read once, where the three cases read it three times */
static void test_01_03_04_every_character(void)
{
    const char *R = test_root();
    StrList ids = {0};
    bool have = false;
    LineCache lc = {0};
    const char *fams[0x3B];
    CharProps doom, bh, mo, sent;
    StrBuf doom_s, storm_s, bh_s, own_s, want_own;
    sb_init(&doom_s);
    sb_init(&storm_s);
    sb_init(&bh_s);
    sb_init(&own_s);
    sb_init(&want_own);
    for (int c = 0; c < 0x3B; c++) {
        CharProps r = read_ok(R, c);
        check_01_reads(&r, &ids, &have);
        check_04_places(&r, &lc);
        fams[c] = r.air_dash_family;
        char_props_free(&r);
        if (!strcmp(fams[c], "doom")) sb_printf(&doom_s, "%02x,", c);
        if (!strcmp(fams[c], "storm")) sb_printf(&storm_s, "%02x,", c);
        if (!strcmp(fams[c], "blackheart")) sb_printf(&bh_s, "%02x,", c);
        if (!strcmp(fams[c], "own")) sb_printf(&own_s, "%02x,", c);
    }
    line_cache_free(&lc);
    /* test_01 */
    {
        bool w = false, a = false;
        for (size_t i = 0; i < ids.n; i++) {
            if (!strcmp(ids.v[i], "weight")) w = true;
            if (!strcmp(ids.v[i], "airjump_n")) a = true;
        }
        CHECK(w);
        CHECK(a);
    }
    strlist_free(&ids);
    /* test_03 */
    for (int i = 0; i < CHAR_PROPS_N_AIR_DASH_OWN; i++) sb_printf(&want_own, "%02x,", char_props_air_dash_own[i]);
    CHECK_STR_EQ(fams[0x00], "default");
    CHECK_STR_EQ(fams[0x0A], "rogue");
    CHECK_STR_EQ(doom_s.s, "0f,2e,33,");
    CHECK_STR_EQ(storm_s.s, "25,2a,2c,");
    CHECK_STR_EQ(bh_s.s, "35,");
    CHECK_STR_EQ(own_s.s, want_own.s);
    doom = read_ok(R, 0x0F);
    CHECK_INT_EQ(get(&doom, "airdash_0")->value, 1000);
    CHECK_INT_EQ(get(&doom, "airdash_1")->value, 10);
    CHECK_INT_EQ(get(&doom, "airdash_2")->value, 24);
    CHECK(get(&doom, "airdash_0")->used && !get(&doom, "airdash_3")->used);
    bh = read_ok(R, 0x35);
    CHECK_INT_EQ(get(&bh, "airdash_0")->value, 2048);
    CHECK_INT_EQ(get(&bh, "airdash_1")->value, 48);
    CHECK_INT_EQ(get(&bh, "airdash_3")->value, 768);
    CHECK_INT_EQ(get(&bh, "airdash_4")->value, -32);
    CHECK(get(&bh, "airdash_3")->used && !get(&bh, "airdash_2")->used);
    mo = read_ok(R, 0x03);
    {
        bool any = false;
        char id[16];
        for (int k = 0; k < 5; k++) {
            snprintf(id, sizeof id, "airdash_%d", k);
            if (get(&mo, id)->used) any = true;
        }
        CHECK(!any);
    }
    char_props_free(&bh);
    char_props_free(&mo);
    sb_free(&doom_s);
    sb_free(&storm_s);
    sb_free(&bh_s);
    sb_free(&own_s);
    sb_free(&want_own);
    /* test_04 */
    sent = read_ok(R, 0x34);
    {
        size_t n = 0;
        double v = 0;
        for (size_t i = 0; i < sent.constants.n; i++)
            if (!strcmp(sent.constants.v[i].group, "Flight")) {
                n++;
                v = sent.constants.v[i].value;
            }
        CHECK_INT_EQ(n, 1);
        CHECK(v == 8.0);
    }
    CHECK(doom.readonly.n > 0);
    {
        size_t n = 0;
        const char *expr = "";
        for (size_t i = 0; i < doom.readonly.n; i++)
            if (!strcmp(doom.readonly.v[i].group, "Flight")) {
                n++;
                expr = doom.readonly.v[i].expr;
            }
        CHECK_INT_EQ(n, 1);
        CHECK(strstr(expr, "600") != NULL);
    }
    char_props_free(&sent);
    char_props_free(&doom);
}

static void test_02_known_values(void)
{
    const char *R = test_root();
    CharProps ryu = read_ok(R, 0x00);
    double dots = 0;
    CharProps z;
    CHECK_INT_EQ(get(&ryu, "jump_neutral_rise")->value, 2432);
    CHECK_INT_EQ(get(&ryu, "jump_neutral_grav")->value, -108);
    CHECK_INT_EQ(get(&ryu, "jump_neutral_dx")->value, 0);
    CHECK_INT_EQ(get(&ryu, "jump_neutral_ddx")->value, 0);
    CHECK_INT_EQ(get(&ryu, "jump_fwd_dx")->value, -960);
    CHECK_INT_EQ(get(&ryu, "airjump_n")->value, 0);
    CHECK_INT_EQ(val(R, 0x05, "airjump_n"), 1);
    CHECK_INT_EQ(val(R, 0x1B, "airjump_n"), 2);
    CHECK_INT_EQ(get(&ryu, "dash_y")->value, 0x3000);
    CHECK_INT_EQ(val(R, 0x2A, "dash_y"), 0x3800);
    CHECK_INT_EQ(get(&ryu, "weight")->value, 3);
    CHECK_INT_EQ(get(&ryu, "gauge")->value, 32);
    CHECK_INT_EQ(get(&ryu, "airdash_0")->value, 2432);
    CHECK_INT_EQ(get(&ryu, "airdash_1")->value, 48);
    CHECK_INT_EQ(get(&ryu, "airdash_2")->value, 16);
    CHECK_INT_EQ(get(&ryu, "def_rate")->value, 32);
    CHECK_INT_EQ(val(R, 0x01, "def_rate"), 28); /* Zangief */
    CHECK_INT_EQ(val(R, 0x03, "def_rate"), 38); /* Morrigan */
    z = read_ok(R, 0x01);
    CHECK(char_props_prop_dots(get(&z, "def_rate"), &dots) && dots == 0.875);
    char_props_free(&z);
    char_props_free(&ryu);
}

static void test_05_jump_simulation(void)
{
    double peak, p2;
    int64_t frame, air, f2, a2;
    char_props_simulate_jump(2432, -108, false, 0, true, 2000, &peak, &frame, &air);
    CHECK(almost(peak, 239.50, 1));
    CHECK_INT_EQ(frame, 23);
    CHECK_INT_EQ(air, 47);
    /* a super jump falls at its own rate after the top */
    char_props_simulate_jump(4096, -100, true, -80, true, 2000, &p2, &f2, &a2);
    CHECK(p2 > 600);
    CHECK(a2 > 60);
}

/* ---- SuperHopSourceTests ---- */

static void test_07_super_hop_tables_are_read_in_pl_sub_and_the_stop_is_clamped(void)
{
    CharProps p = read_ok(test_root(), 0x13);
    char *path = backup_git_path_join(test_root(), "src/pl_sub.c"), *sub = read_text(path);
    CHECK(get(&p, "hop_min")->read_at.n && site_file_is(get(&p, "hop_min")->read_at.v[0], "src/pl_sub.c"));
    CHECK(get(&p, "hop_stop")->read_at.n && site_file_is(get(&p, "hop_stop")->read_at.v[0], "src/pl_sub.c"));
    CHECK(search("#define\\s+HOP_STOP_MAX\\s+0x3F", 0, sub));
    CHECK_INT_EQ(get(&p, "hop_stop")->lo, 1);
    CHECK_INT_EQ(get(&p, "hop_stop")->hi, 63);
    CHECK(get(&p, "hop_on")->read_at.n && site_file_is(get(&p, "hop_on")->read_at.v[0], "src/pl_sub.c"));
    CHECK_INT_EQ(get(&p, "hop_on")->value, 1);
    CHECK_INT_EQ(get(&p, "hop_on")->lo, 0);
    CHECK_INT_EQ(get(&p, "hop_on")->hi, 1);
    free(sub);
    free(path);
    char_props_free(&p);
}

static char *read_src(const char *rel)
{
    char *path = backup_git_path_join(test_root(), rel), *t = read_text(path);
    free(path);
    return t;
}

static void test_08_super_hop_steering_goes_through_one_gate(void)
{
    static const char *const pids[5] = {"hopctrl_fwd_back", "hoplim_min", "hoplim_max", "hoplim_up_min",
                                        "hoplim_up_max"};
    static const char *const act_names[4] = {"pl_air_jump_ck", "pl_wall_jump_ck", "act_sjump", "act_air_recover"};
    static const char *const main_names[2] = {"act_change_out_recover", "pl_caught"};
    CharProps p = read_ok(test_root(), 0x13);
    char *sub = read_src("src/pl_sub.c"), *act = read_src("src/pl_act.c"), *mainc = read_src("src/pl_main.c");
    char *damage = read_src("src/pl_dmg.c");
    for (int i = 0; i < 5; i++) {
        CharProp *q = get(&p, pids[i]);
        CHECK_STR_EQ(q->group, "Super Hop");
        CHECK(q->read_at.n && site_file_is(q->read_at.v[0], "src/pl_sub.c"));
        CHECK_INT_EQ(q->lo, -32768);
        CHECK_INT_EQ(q->hi, 32767);
    }
    CHECK(search("static int pl_hop_steer_ck\\(\\s*PLAYER_WORK \\*pl_w\\s*\\)\\s*\\{\\s*return pl_w->sjump_flag && "
                 "pl_w->hop_cool_cnt == HOP_COOL_WAIT && pl_w->hop_active",
                 0, sub));
    CHECK_INT_EQ(count_re("pl_hop_steer_ck\\( pl_w \\)", sub), 2); /* pl_jump_move and pl_sjump_ctrl */
    /* hop_active is set once, where the stop arms hop_cool_cnt, and cleared at each new rise */
    CHECK_INT_EQ(count_re("hop_active = 1", sub), 1);
    for (int s = 0; s < 2; s++) {
        const char *source = s == 0 ? act : mainc;
        int n = s == 0 ? 4 : 2;
        for (int i = 0; i < n; i++) {
            const char *name = s == 0 ? act_names[i] : main_names[i];
            char *pat = NULL;
            PyReMatch *m;
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "^\\w[^\\n]*\\b%s\\([^\\n]+\\)\\n\\{(.*?)^\\}", name);
            pat = sb_take(&sb);
            m = pyre_search(pyre_cached(pat, PYRE_M | PYRE_S), source, 0, PYRE_END);
            CHECK(m != NULL);
            if (m) {
                char *body = pyre_m_group(m, 1);
                CHECK(strstr(body, "pl_w->hop_active = 0") != NULL);
                free(body);
            }
            pyre_match_free(m);
            free(pat);
        }
    }
    CHECK(search("dm_w->guard_cnt = 0\\s*;\\s*dm_w->hop_active = 0", 0, damage));
    free(sub);
    free(act);
    free(mainc);
    free(damage);
    char_props_free(&p);
}

/* ---- PatchTests ---- */

static void test_10_table_round_trip(void)
{
    char *tmp = temp_repo(0x00, "t10"), *chrmove = backup_git_path_join(tmp, "src\\chrmove.c");
    Snap before = snapshot(tmp, 0), after, back;
    char *d;
    OK(char_props_set_property(tmp, 0x00, "walk_fwd", CHAR_PROPS_INT(1200), &W, &E));
    CHECK_INT_EQ(W.n, 1);
    if (W.n) CHECK_STR_EQ(W.v[0], chrmove);
    after = snapshot(tmp, 0);
    d = snap_diff(&before, &after);
    CHECK_STR_EQ(d, "src/chrmove.c");
    free(d);
    for (size_t i = 0; i < before.rel.n; i++)
        if (!strcmp(before.rel.v[i], "src/chrmove.c"))
            CHECK_INT_EQ((int64_t)after.lens.v[i] - (int64_t)before.lens.v[i], 0); /* len(b"1200") - len(b"1024") */
    CHECK_INT_EQ(val(tmp, 0x00, "walk_fwd"), 1200);
    /* every other property of every character is unchanged */
    {
        static const int cs[3] = {0x00, 0x01, 0x3A};
        for (int i = 0; i < 3; i++) {
            CharProps old = read_ok(test_root(), cs[i]), nw = read_ok(tmp, cs[i]);
            for (size_t k = 0; k < old.props.n; k++) {
                CharProp *p = &old.props.v[k];
                if (cs[i] == 0x00 && !strcmp(p->id, "walk_fwd")) continue;
                CHECK_INT_EQ(get(&nw, p->id)->value, p->value);
            }
            char_props_free(&old);
            char_props_free(&nw);
        }
    }
    OK(char_props_set_property(tmp, 0x00, "walk_fwd", CHAR_PROPS_INT(1200), &W, &E)); /* already that: no write */
    CHECK_INT_EQ(W.n, 0);
    OK(char_props_set_property(tmp, 0x00, "walk_fwd", CHAR_PROPS_INT(1024), &W, &E));
    back = snapshot(tmp, 0);
    CHECK_SNAP_SAME(&back, &before);
    snap_free(&before);
    snap_free(&after);
    snap_free(&back);
    free(chrmove);
    free(tmp);
}

static void test_11_every_property_patches_and_restores(void)
{
    static const int cs[4] = {0x00, 0x3A, 0x0F, 0x35};
    for (int ci = 0; ci < 4; ci++) {
        int c = cs[ci];
        char name[16], *tmp;
        Snap base;
        CharProps r;
        snprintf(name, sizeof name, "t11_%02x", c);
        tmp = temp_repo(c, name);
        base = snapshot(tmp, c);
        r = read_ok(tmp, c);
        for (size_t i = 0; i < r.props.n; i++) {
            CharProp *p = &r.props.v[i];
            int64_t nv = p->value < p->hi ? (p->hi < p->value + 1 ? p->hi : p->value + 1) : p->value - 1;
            CharProps got;
            StrList changed = {0};
            char *d;
            if (!p->used) continue;
            OK(char_props_set_property(tmp, c, p->id, CHAR_PROPS_INT(nv), &W, &E));
            for (size_t k = 0; k < W.n; k++) strlist_push(&changed, W.v[k]);
            got = read_ok(tmp, c);
            CHECK_INT_EQ(get(&got, p->id)->value, nv);
            {
                bool same = got.props.n == r.props.n;
                for (size_t k = 0; same && k < got.props.n; k++) {
                    if (!strcmp(got.props.v[k].id, p->id)) continue;
                    same = !strcmp(got.props.v[k].id, r.props.v[k].id) && got.props.v[k].value == r.props.v[k].value;
                }
                CHECK(same);
            }
            char_props_free(&got);
            OK(char_props_set_property(tmp, c, p->id, CHAR_PROPS_INT(p->value), &W, &E));
            for (size_t k = 0; k < W.n; k++) strlist_push(&changed, W.v[k]);
            /* only the files the two writes name can differ from the base; the whole set is compared once at the end */
            d = snap_diff_written(&base, tmp, &changed);
            CHECK_STR_EQ(d, "");
            free(d);
            strlist_free(&changed);
        }
        {
            Snap now = snapshot(tmp, c);
            CHECK_SNAP_SAME(&now, &base);
            snap_free(&now);
        }
        char_props_free(&r);
        snap_free(&base);
        free(tmp);
    }
}

static void test_12_refusals_write_nothing(void)
{
    char *tmp = temp_repo(0x00, "t12");
    Snap before = snapshot(tmp, 0), after;
    REFUSED(char_props_set_property(tmp, 0x00, "no_such_property", CHAR_PROPS_INT(1), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x00, "walk_fwd", CHAR_PROPS_INT(40000), &W, &E)); /* does not fit a Sint16 */
    REFUSED(char_props_set_property(tmp, 0x00, "walk_fwd", CHAR_PROPS_FLOAT(1.5), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x00, "weight", CHAR_PROPS_INT(-1), &W, &E)); /* Uint8 */
    REFUSED(char_props_set_property(tmp, 0x00, "airjump_n", CHAR_PROPS_INT(3), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x00, "hop_stop", CHAR_PROPS_INT(0), &W, &E)); /* would divide by zero */
    REFUSED(char_props_set_property(tmp, 0x00, "hop_stop", CHAR_PROPS_INT(64), &W, &E)); /* 0x40 is the hit lock */
    { /* -0.0 is int(-0.0), 0, in the text, as the integer 0 is */
        SrcPatchErr e0 = {0};
        const char *tail = " 0 is outside 1..63 (Uint8)";
        CHECK(!char_props_set_property(tmp, 0x00, "hop_stop", CHAR_PROPS_INT(0), &W, &e0));
        CHECK(!char_props_set_property(tmp, 0x00, "hop_stop", CHAR_PROPS_FLOAT(-0.0), &W, &E));
        CHECK(E.msg && e0.msg && strlen(E.msg) > strlen(tail));
        if (E.msg && e0.msg && strlen(E.msg) > strlen(tail)) {
            CHECK_STR_EQ(E.msg, e0.msg);
            CHECK_STR_EQ(E.msg + strlen(E.msg) - strlen(tail), tail);
        }
        src_patch_err_free(&e0);
        src_patch_err_free(&E);
    }
    REFUSED(char_props_set_property(tmp, 0x00, "hop_min", CHAR_PROPS_INT(-1), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x00, "hop_on", CHAR_PROPS_INT(2), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x00, "hopctrl_fwd_back", CHAR_PROPS_INT(40000), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x00, "hoplim_up_max", CHAR_PROPS_FLOAT(1.5), &W, &E));
    REFUSED(char_props_set_property(tmp, 0x3B, "hoplim_min", CHAR_PROPS_INT(-1), &W, &E)); /* no 60th character */
    REFUSED(char_props_set_property(tmp, 0x00, "airdash_3", CHAR_PROPS_INT(5), &W, &E)); /* the hop does not read it */
    REFUSED(char_props_set_property(tmp, 0x3B, "walk_fwd", CHAR_PROPS_INT(1), &W, &E));
    after = snapshot(tmp, 0);
    CHECK_SNAP_SAME(&after, &before);
    snap_free(&before);
    snap_free(&after);
    free(tmp);
}

static void test_13_hex_and_crlf_are_kept(void)
{
    char *tmp = temp_repo(0x00, "t13"), *path = backup_git_path_join(tmp, "src/chrmove.c"), *text;
    size_t n, len;
    unsigned char *b;
    StrBuf sb;
    OK(char_props_set_property(tmp, 0x00, "dash_y", CHAR_PROPS_INT(0x3400), &W, &E));
    text = read_text(path);
    CHECK(search("air_dash_y_tbl\\[[^\\]]*\\]\\s*=\\s*\\{\\s*0x3400,", 0, text));
    free(text);
    b = read_all(path, &len);
    sb_init(&sb);
    for (size_t i = 0; i < len; i++) {
        if (b[i] == '\r' && i + 1 < len && b[i + 1] == '\n') continue;
        if (b[i] == '\n') sb_putc(&sb, '\r');
        sb_putc(&sb, (char)b[i]);
    }
    free(b);
    put_bytes(path, sb.s, sb.len);
    n = util_count(sb.s, "\r\n");
    sb_free(&sb);
    OK(char_props_set_property(tmp, 0x00, "walk_back", CHAR_PROPS_INT(-700), &W, &E));
    b = read_all(path, &len);
    CHECK_INT_EQ(util_count((char *)b, "\r\n"), n);
    CHECK_INT_EQ(util_count((char *)b, "\n"), n);
    free(b);
    CHECK_INT_EQ(val(tmp, 0x00, "walk_back"), -700);
    free(path);
    free(tmp);
}

static void test_14_constant_round_trip(void)
{
    char *tmp = temp_repo(0x00, "t14"), *path, *text;
    CharProps r = read_ok(tmp, 0x00);
    CharConstant *k = NULL, *acc = NULL;
    unsigned char *before, *now;
    size_t blen, nlen;
    for (size_t i = 0; i < r.constants.n && !k; i++) {
        CharConstant *x = &r.constants.v[i];
        if (!strcmp(x->group, "Dash") && !strcmp(x->unit, "dots/frame") && !strcmp(x->axis, "x") && x->value == 8.0)
            k = x;
    }
    for (size_t i = 0; i < r.constants.n && !acc; i++) {
        CharConstant *x = &r.constants.v[i];
        if (!strcmp(x->kind, "raw") && !strcmp(x->axis, "x")) acc = x;
    }
    if (!k || !acc) util_die("test_14: Ryu has no DOT_X( 8.0f ) dash or raw constant");
    path = backup_git_path_join(tmp, k->file);
    before = read_all(path, &blen);
    OK(char_props_set_constant(tmp, 0x00, k->id, CHAR_PROPS_FLOAT(9.5), &W, &E));
    text = read_text(path);
    {
        StrList lines = util_py_splitlines(text, false);
        CHECK((size_t)k->line <= lines.n && util_count(lines.v[k->line - 1], "DOT_X( 9.5f )") == 2);
        strlist_free(&lines);
    }
    free(text);
    CHECK(const_val(tmp, 0x00, k->id) == 9.5);
    OK(char_props_set_constant(tmp, 0x00, k->id, CHAR_PROPS_INT(8), &W, &E));
    now = read_all(path, &nlen);
    CHECK(nlen == blen && !memcmp(now, before, blen));
    free(now);
    /* a raw float constant (an acceleration written as a number) converts through the dot size */
    OK(char_props_set_constant(tmp, 0x00, acc->id, CHAR_PROPS_FLOAT(acc->value * 2), &W, &E));
    CHECK(almost(const_val(tmp, 0x00, acc->id), acc->value * 2, 5));
    REFUSED(char_props_set_constant(tmp, 0x00, k->id, CHAR_PROPS_INT(-3), &W, &E));
    REFUSED(char_props_set_constant(tmp, 0x00, "nope:src/s_pl00.c:1:spd.x", CHAR_PROPS_INT(3), &W, &E));
    free(before);
    free(path);
    char_props_free(&r);
    free(tmp);
}

static void test_15_own_air_dash_tables_and_flight(void)
{
    static const struct {
        int c;
        const char *expect;
    } cases[3] = {{0x03, "Air dash"}, {0x27, "Air dash"}, {0x34, "Flight"}};
    for (int ci = 0; ci < 3; ci++) {
        int c = cases[ci].c;
        char name[16], *tmp;
        Snap base, now;
        CharProps r;
        CharConstant *k = NULL;
        snprintf(name, sizeof name, "t15_%02x", c);
        tmp = temp_repo(c, name);
        base = snapshot(tmp, c);
        r = read_ok(tmp, c);
        for (size_t i = 0; i < r.constants.n && !k; i++) {
            CharConstant *x = &r.constants.v[i];
            if (!strcmp(x->group, cases[ci].expect) && (!strcmp(x->kind, "table") || !strcmp(x->kind, "flight"))) k = x;
        }
        CHECK(k != NULL);
        if (k) {
            double nv = k->value + 1;
            OK(char_props_set_constant(tmp, c, k->id, CHAR_PROPS_FLOAT(nv), &W, &E));
            CHECK(almost(const_val(tmp, c, k->id), nv, 4));
            OK(char_props_set_constant(tmp, c, k->id, CHAR_PROPS_FLOAT(k->value), &W, &E));
        }
        now = snapshot(tmp, c);
        CHECK_SNAP_SAME(&now, &base);
        snap_free(&now);
        snap_free(&base);
        char_props_free(&r);
        free(tmp);
    }
}

static void test_coil_drain_round_trip(void)
{
    const char *ids[] = {"coil:health_gain","coil:health_loss","coil:meter_gain","coil:meter_loss"};
    const int values[] = {1,2,1,2};
    char *tmp = temp_repo(0x30,"coil_drain");
    Snap base = snapshot(tmp,0x30);
    for (int i=0;i<4;i++) {
        const int max = i < 2 ? 144 : 72;
        CHECK_INT_EQ(char_props_coil_drain_max(ids[i]), max);
        CHECK(const_val(tmp,0x30,ids[i]) == values[i]);
        OK(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_INT(0),&W,&E));
        CHECK(const_val(tmp,0x30,ids[i]) == 0);
        for (int j=0;j<4;j++) if (i!=j) CHECK(const_val(tmp,0x30,ids[j]) == values[j]);
        OK(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_INT(max),&W,&E));
        CHECK(const_val(tmp,0x30,ids[i]) == max);
        OK(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_INT(values[i]),&W,&E));
        REFUSED(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_INT(-1),&W,&E));
        REFUSED(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_INT(max+1),&W,&E));
        REFUSED(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_INT(32767),&W,&E));
        REFUSED(char_props_set_constant(tmp,0x30,ids[i],CHAR_PROPS_FLOAT(1.5),&W,&E));
    }
    CHECK_INT_EQ(char_props_coil_drain_max("coil:unknown"), -1);
    Snap now = snapshot(tmp,0x30);
    CHECK_SNAP_SAME(&now,&base);
    snap_free(&now);
    snap_free(&base);
    free(tmp);
}

/* ---- test_copied_tables.py ---- */

static void check_table(const char *name, const int *want, size_t n)
{
    CharPropsInts v = {0};
    SrcPatchErr e = {0};
    CHECK(char_props_table_values(test_root(), "src/chrdef.c", name, &v, &e));
    CHECK_INT_EQ(v.n, n);
    for (size_t i = 0; i < v.n && i < n; i++) CHECK_INT_EQ(v.v[i], want[i]);
    src_patch_err_free(&e);
    VEC_FREE(&v);
}

static void test_knock_back_tables_match_chrdef(void)
{
    check_table("dm_pow_tbl", constants_dm_pow_tbl, CONSTANTS_N_POW);
    check_table("back_spd_tbl", constants_back_spd_tbl, CONSTANTS_N_POW);
    check_table("weight_tbl", constants_weight_tbl, CONSTANTS_N_CHARACTERS);
    for (int i = 0; i < CONSTANTS_N_BACK_STEP; i++) {
        char name[16];
        snprintf(name, sizeof name, "back_step_%d", i);
        check_table(name, constants_back_step_tbl[i].v, (size_t)constants_back_step_tbl[i].n);
    }
}

void suite_char_props(void)
{
    test_01_03_04_every_character();
    test_02_known_values();
    test_05_jump_simulation();
    test_07_super_hop_tables_are_read_in_pl_sub_and_the_stop_is_clamped();
    test_08_super_hop_steering_goes_through_one_gate();
    test_10_table_round_trip();
    test_11_every_property_patches_and_restores();
    test_12_refusals_write_nothing();
    test_13_hex_and_crlf_are_kept();
    test_14_constant_round_trip();
    test_15_own_air_dash_tables_and_flight();
    test_coil_drain_round_trip();
    test_knock_back_tables_match_chrdef();
    strlist_free(&W);
    src_patch_err_free(&E);
    char_props_clear_cache();
}
