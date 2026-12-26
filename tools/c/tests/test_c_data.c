/* Tests of c_data. The expected values of the small cases come from running Python 3 on tools/move_editor/c_data.py with the
 * same sample sources (c_data_samples.inc). The cdata dump compares the reader, the compile functions and the savers with the
 * Python for all 59 characters; these tests keep hand-checked cases, the ports of test_editor.py test_01, test_02 and test_04,
 * and the files they write go to <build>/test_tmp/test_c_data/.
 *
 * Ported from tools/move_editor/test_editor.py: test_01_all_59_characters_parse_and_compile, test_02_c_serializer_roundtrip_temp
 * and test_04_pl_dat_patch_and_grow (the part that edits the character data through c_data). */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "c_data.h"
#include "nml_cancels.h"
#include "pl_dat.h"
#include "src_regions.h"
#include "hit_audit.h"
#include "test.h"
#include "util.h"

void suite_c_data(void);

#include "c_data_samples.inc"

/* ---- helpers ---- */

static jmp_buf die_jmp;

static void on_die(const char *msg)
{
    (void)msg;
    longjmp(die_jmp, 1);
}

#define DIES(expr)                                             \
    do {                                                       \
        volatile int died_ = 0;                                \
        util_die_hook = on_die;                                \
        if (setjmp(die_jmp) == 0) {                            \
            (void)(expr);                                      \
        } else {                                               \
            died_ = 1;                                         \
        }                                                      \
        util_die_hook = NULL;                                  \
        test_check(__FILE__, __LINE__, died_, "dies: " #expr); \
    } while (0)

static char *tmp_dir(const char *sub)
{
    char *base = util_path_join(test_tmp(), "test_c_data");
    char *dir = util_path_join(base, sub);
    free(base);
    if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    return dir;
}

/* the text of root/rel with the rows of its tables that are in files of their own spliced in (src_read_spliced), so that a
   scratch file reads as the sample that was written, wherever the rules of lib/src_regions.c keep each table's rows */
static char *spliced(const char *root, const char *rel)
{
    char *text = src_read_spliced(root, rel, NULL, NULL);
    if (!text) {
        char *path = util_path_join(root, rel);
        text = util_read_text(path);
        free(path);
    }
    return text;
}

/* a scratch root without the row files that write_file made (src/rules/<table>.h) */
static void remove_row_files(const char *root)
{
    for (int f = 0; f < SRC_FILE_COUNT; f++) {
        if (src_files[f].home == (SrcFileId)f) continue;
        char *path = util_path_join(root, src_files[f].slash);
        remove(path);
        free(path);
    }
}

static void write_file(const char *root, const char *rel, const char *text)
{
    if (util_startswith(rel, "src/") && util_endswith(rel, ".c") && src_write_split(root, rel, text)) return;
    char *path = util_path_join(root, rel);
    char *dir = util_xstrdup(path);
    char *cut = strrchr(dir, '/');
    if (strrchr(dir, '\\') > cut) cut = strrchr(dir, '\\');
    if (cut) {
        *cut = '\0';
        if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    }
    if (!util_write_bytes(path, text, strlen(text))) util_die("cannot write %s", path);
    free(dir);
    free(path);
}

/* the sample sources written under <tmp>/<sub>; returns the root, malloc'ed */
static char *sample_root(const char *sub)
{
    char *root = tmp_dir(sub);
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) write_file(root, samples[i].path, samples[i].text);
    return root;
}

static CharSourceData load_sample(const char *root, int64_t id)
{
    CharSourceData d;
    char *err = NULL;
    if (!c_data_load_character(root, id, &d, &err)) util_die("load_character: %s", err);
    return d;
}

static CharSequence *seq_of(const CharSourceData *d, const char *name)
{
    SmapVal sv;
    return smap_get(&d->sequences, name, &sv) ? sv.p : NULL;
}

static char *hex_of(const uint8_t *b, size_t n)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) sb_printf(&sb, "%02x", b[i]);
    return sb_take(&sb);
}

#define CHECK_HEX(bytes, n, expect)    \
    do {                               \
        char *h_ = hex_of((bytes), n); \
        CHECK_STR_EQ(h_, expect);      \
        free(h_);                      \
    } while (0)

#define CHECK_FMT(fn, in, expect)  \
    do {                           \
        char *s_ = fn(in);         \
        CHECK_STR_EQ(s_, expect);  \
        free(s_);                  \
    } while (0)

/* ---- eval_c_int, the integer helpers and the text helpers ---- */

static void check_eval(const char *expr, const StrMap *extra, int ok, int64_t want)
{
    int64_t v = -777;
    int got = c_data_eval_c_int_try(expr, extra, &v);
    CHECK_INT_EQ(got, ok);
    if (ok) CHECK_INT_EQ(v, want);
}

static void test_eval_and_ints(void)
{
    StrMap extra;
    CHECK_INT_EQ(C_DATA_N_C_CONSTANTS, 46);
    CHECK_STR_EQ(c_data_c_constants[0].name, "ZU");
    check_eval("", NULL, 1, 0);
    check_eval("   ", NULL, 1, 0);
    check_eval("0x10", NULL, 1, 16);
    check_eval("-5", NULL, 1, -5);
    check_eval("0b101", NULL, 1, 5);
    check_eval("0o17", NULL, 1, 15);
    check_eval("1_000", NULL, 1, 1000);
    check_eval("A_HI | A_SPECIAL", NULL, 1, 18);
    check_eval("K_S|K_BACK_MAX", NULL, 1, 24);
    check_eval(" ZU | 0x40 ", NULL, 1, 64);
    check_eval("NO_VEC | | NO_ZU", NULL, 1, 192);
    check_eval("ATK | ATE | CG_ATCK_NG", NULL, 1, 224);
    check_eval("END_OF_DATA|1", NULL, 1, 129);
    check_eval("0xFFFFFFFF", NULL, 1, 4294967295LL);
    check_eval("-0x20", NULL, 1, -32);
    /* a lone number, read without the general code, and the ones next to it that only the general code decides */
    check_eval("  12", NULL, 1, 12);
    check_eval("\t-3 ", NULL, 1, -3);
    check_eval("0", NULL, 1, 0);
    check_eval("-0", NULL, 1, 0);
    check_eval("000", NULL, 1, 0);
    check_eval("007", NULL, 0, 0);
    check_eval("+7", NULL, 1, 7);
    check_eval("0XfF", NULL, 1, 255);
    check_eval("0x0123456789abcdef", NULL, 1, 0x0123456789ABCDEFLL);
    check_eval("999999999999999999", NULL, 1, 999999999999999999LL);
    check_eval("9223372036854775807", NULL, 1, INT64_MAX);
    check_eval("-", NULL, 0, 0);
    check_eval("--1", NULL, 0, 0);
    check_eval("- 1", NULL, 0, 0);
    check_eval("FOO", NULL, 0, 0);
    check_eval("FOO | 4", NULL, 0, 0);
    check_eval("0x", NULL, 0, 0);
    check_eval("12abc", NULL, 0, 0);
    check_eval("(1)", NULL, 0, 0);
    check_eval("1 + 2", NULL, 0, 0);
    smap_init(&extra);
    smap_set(&extra, "FOO", smap_val_i(7));
    smap_set(&extra, "BAR", smap_val_i(0x10));
    check_eval("FOO", &extra, 1, 7);
    check_eval("FOO | 4", &extra, 1, 7);
    check_eval("BAR|FOO", &extra, 1, 0x17);
    check_eval("BAZ", &extra, 0, 0);
    smap_free(&extra);
    CHECK_INT_EQ(c_data_eval_c_int("A_HI | 1", NULL), 3);
    DIES(c_data_eval_c_int("nothing", NULL));

    {
        static const int64_t in[] = {-300, -257, -129, -128, -1, 0, 127, 128, 255, 256, 65535, 32768, -32769, 0x12345678};
        static const int s8[] = {-44, -1, 127, -128, -1, 0, 127, -128, -1, 0, -1, 0, -1, 120};
        static const int u8[] = {212, 255, 127, 128, 255, 0, 127, 128, 255, 0, 255, 0, 255, 120};
        static const int s16[] = {-300, -257, -129, -128, -1, 0, 127, 128, 255, 256, -1, -32768, 32767, 22136};
        for (size_t i = 0; i < sizeof in / sizeof in[0]; i++) {
            CHECK_INT_EQ(c_data_to_s8(in[i]), s8[i]);
            CHECK_INT_EQ(c_data_to_u8(in[i]), u8[i]);
            CHECK_INT_EQ(c_data_to_s16(in[i]), s16[i]);
        }
    }
}

static void test_text_helpers(void)
{
    char *s = c_data_strip_c_comments("a /* b */ c");
    StrList l;
    CHECK_STR_EQ(s, "a  c");
    free(s);
    s = c_data_strip_c_comments("x /* a\nb */ y\n/* c */");
    CHECK_STR_EQ(s, "x  y\n");
    free(s);
    s = c_data_strip_c_comments("/*/ x */ y */");
    CHECK_STR_EQ(s, " y */");
    free(s);
    s = c_data_strip_c_comments("/* open");
    CHECK_STR_EQ(s, "/* open");
    free(s);
    s = c_data_strip_c_comments("a/**/b");
    CHECK_STR_EQ(s, "ab");
    free(s);

    l = c_data_split_top_level_commas("");
    CHECK_INT_EQ(l.n, 0);
    strlist_free(&l);
    l = c_data_split_top_level_commas("a,,b");
    CHECK_INT_EQ(l.n, 3);
    CHECK_STR_EQ(l.v[1], "");
    strlist_free(&l);
    l = c_data_split_top_level_commas("{1, 2}, {3, (4, 5)}, 6,");
    CHECK_INT_EQ(l.n, 3);
    CHECK_STR_EQ(l.v[0], "{1, 2}");
    CHECK_STR_EQ(l.v[1], "{3, (4, 5)}");
    CHECK_STR_EQ(l.v[2], "6");
    strlist_free(&l);
    l = c_data_split_top_level_commas("f(a, b), c");
    CHECK_INT_EQ(l.n, 2);
    CHECK_STR_EQ(l.v[0], "f(a, b)");
    strlist_free(&l);
    l = c_data_split_top_level_commas("a)), b");
    CHECK_INT_EQ(l.n, 1);
    CHECK_STR_EQ(l.v[0], "a)), b");
    strlist_free(&l);
}

/* ---- the _fmt_* helpers ---- */

static void test_fmt_helpers(void)
{
    static const int64_t dt_in[] = {0, 1, 4, 5, 0x41, 0xC4, 0x21, 0x25, 0xFF};
    static const char *const dt_out[] = {"ZU", "BU_O", "AS", "5", "BU_O | NO_VEC", "AS | NO_VEC | NO_ZU", "BU_O | FLY_SCREEN", "5 | FLY_SCREEN",
                                         "31 | NO_VEC | NO_ZU | FLY_SCREEN"};
    static const int64_t ak_in[] = {0, 2, 4, 8, 6, 0x12, 0x30, 0xC0, 0x1, 0x3A, 0xFF};
    static const char *const ak_out[] = {"A_NOM", "A_HI", "A_LO", "A_GUARD_NG", "0x06", "A_HI | A_SPECIAL", "A_SPECIAL | A_HYPER", "0xc0", "0x01",
                                         "0x0a | A_SPECIAL | A_HYPER", "0x0f | A_SPECIAL | A_HYPER | 0xc0"};
    static const int64_t dk_in[] = {0, 0x10, 0x2A, 0x33, 0x98, 0xB0, 0xC5, 0x08, 0x07, 0x77};
    static const char *const dk_out[] = {"0", "K_S", "K_M | K_BACK_MAX | 2", "K_L | 3", "K_LS | K_BACK_MAX", "K_LL", "0xc0 | 5", "K_BACK_MAX", "7", "0x70 | 7"};
    static const int64_t hf_in[] = {0, 1, 2, 3, 0x82, 0xFE, 0xFF, 0x40};
    static const char *const hf_out[] = {
        "0", "0x01", "NO_CHIP", "NO_CHIP | 0x01", "NO_CHIP | AERIAL_FINISH",
        "NO_CHIP | NO_WEIGHT | NO_SCALE | NO_COMBO | NO_KO | BLACK_COMBO | AERIAL_FINISH",
        "NO_CHIP | NO_WEIGHT | NO_SCALE | NO_COMBO | NO_KO | BLACK_COMBO | AERIAL_FINISH | 0x01", "BLACK_COMBO"};
    static const int64_t ap_in[] = {0, 1, 0x80, 0xC0, 0xE0, 0x83, 0x2A, 0x1F, 0x0A};
    static const char *const ap_out[] = {"0", "1", "ATK", "ATK | ATE", "ATK | ATE | CG_ATCK_NG", "ATK | 3", "CG_ATCK_NG | 0x0a", "0x1f", "0x0a"};
    static const int64_t ef_in[] = {0, 0x80, 0x81, 0x7F, 5, 0xFF};
    static const char *const ef_out[] = {"0", "END_OF_DATA", "END_OF_DATA | 0x01", "0x7f", "0x05", "END_OF_DATA | 0x7f"};
    static const char *const se_out[] = {"0", "CSE", "0x01 | CSE", "0x7f", "0x05", "0x7f | CSE"};
    static const int64_t bh_in[] = {0, 5, 255, 256, -1};
    static const char *const bh_out[] = {"0x00", "0x05", "0xff", "0x00", "0xff"};
    for (size_t i = 0; i < sizeof dt_in / sizeof dt_in[0]; i++) CHECK_FMT(c_data_fmt_damage_type, dt_in[i], dt_out[i]);
    for (size_t i = 0; i < sizeof ak_in / sizeof ak_in[0]; i++) CHECK_FMT(c_data_fmt_atck_kind, ak_in[i], ak_out[i]);
    for (size_t i = 0; i < sizeof dk_in / sizeof dk_in[0]; i++) CHECK_FMT(c_data_fmt_damage_kind, dk_in[i], dk_out[i]);
    for (size_t i = 0; i < sizeof hf_in / sizeof hf_in[0]; i++) CHECK_FMT(c_data_fmt_hit_flag, hf_in[i], hf_out[i]);
    for (size_t i = 0; i < sizeof ap_in / sizeof ap_in[0]; i++) CHECK_FMT(c_data_fmt_atck_phase, ap_in[i], ap_out[i]);
    for (size_t i = 0; i < sizeof ef_in / sizeof ef_in[0]; i++) CHECK_FMT(c_data_fmt_end_flag, ef_in[i], ef_out[i]);
    for (size_t i = 0; i < sizeof ef_in / sizeof ef_in[0]; i++) CHECK_FMT(c_data_fmt_se, ef_in[i], se_out[i]);
    for (size_t i = 0; i < sizeof bh_in / sizeof bh_in[0]; i++) CHECK_FMT(c_data_fmt_cg_byte_hex, bh_in[i], bh_out[i]);

    CHECK_FMT(c_data_fmt_hit_mark, 0, "MARK_N1");
    CHECK_FMT(c_data_fmt_hit_mark, 2, "MARK_N3");
    CHECK_FMT(c_data_fmt_hit_mark, 3, "3");
    CHECK_FMT(c_data_fmt_hit_mark, -1, "-1");
    CHECK_FMT(c_data_fmt_score, 0, "0");
    CHECK_FMT(c_data_fmt_score, 4, "SC100");
    CHECK_FMT(c_data_fmt_score, 8, "SC200");
    CHECK_FMT(c_data_fmt_score, 12, "SC300");
    CHECK_FMT(c_data_fmt_score, 16, "16");
    CHECK_FMT(c_data_fmt_hit_se, 5, "SD_NOR_S");
    CHECK_FMT(c_data_fmt_hit_se, 7, "SD_NOR_L");
    CHECK_FMT(c_data_fmt_hit_se, 8, "8");
    CHECK_FMT(c_data_fmt_hit_se, 9, "SD_KIK_S");
    CHECK_FMT(c_data_fmt_hit_se, 11, "SD_KIK_L");
    CHECK_FMT(c_data_fmt_hit_se, 0, "0");
    CHECK_FMT(c_data_fmt_cpu_ans, 0, "YK_GD030");
    CHECK_FMT(c_data_fmt_cpu_ans, 1, "YK_GD060");
    CHECK_FMT(c_data_fmt_cpu_ans, 2, "2");
}

/* ---- the readers ---- */

static void test_pl_def_h(void)
{
    char *root = sample_root("pl_def");
    IntStrMap atck, sp;
    StrMap defs;
    SmapVal sv;
    c_data_parse_pl_def_h(root, 5, &atck, &sp, &defs);
    CHECK_INT_EQ(atck.n, 21);
    CHECK_STR_EQ(c_data_intstr_get(&atck, 0), "ATCK_STAND_LP");
    CHECK_STR_EQ(c_data_intstr_get(&atck, 17), "ATCK_JUMP_HK");
    CHECK_STR_EQ(c_data_intstr_get(&atck, 18), "pl05_at_a: A hit: first");
    CHECK_STR_EQ(c_data_intstr_get(&atck, 19), "pl05_at_c");
    CHECK_STR_EQ(c_data_intstr_get(&atck, 20), "pl05_at_d: two");
    CHECK(c_data_intstr_get(&atck, 21) == NULL);
    CHECK_INT_EQ(sp.n, 1);
    CHECK_STR_EQ(c_data_intstr_get(&sp, 2), "pl05_sp_b (Special b)");
    CHECK(smap_get(&defs, "pl05_at_a", &sv));
    CHECK_INT_EQ(sv.i, 18);
    CHECK(smap_get(&defs, "pl05_sp_b", &sv));
    CHECK_INT_EQ(sv.i, 2);
    CHECK(smap_get(&defs, "OTHER", &sv));
    CHECK_INT_EQ(sv.i, 5);
    CHECK(smap_get(&defs, "pl05_at_d", &sv));
    CHECK_INT_EQ(sv.i, 20);
    CHECK(smap_get(&defs, "ATCK_STAND_HP", &sv));
    CHECK_INT_EQ(sv.i, 2);
    CHECK_INT_EQ(smap_len(&defs), 18 + 5);
    c_data_intstr_free(&atck);
    c_data_intstr_free(&sp);
    smap_free(&defs);

    /* a character without a header gets the standard names alone */
    c_data_parse_pl_def_h(root, 6, &atck, &sp, &defs);
    CHECK_INT_EQ(atck.n, 18);
    CHECK_INT_EQ(sp.n, 0);
    CHECK_INT_EQ(smap_len(&defs), 18);
    c_data_intstr_free(&atck);
    c_data_intstr_free(&sp);
    smap_free(&defs);
    free(root);
}

static void test_load_sample(void)
{
    char *root = sample_root("load");
    CharSourceData d = load_sample(root, 5);
    CharSequence *st, *pu;
    const CGFrame *f;
    StrList *tbl;
    SmapVal sv;
    CHECK_INT_EQ(d.char_id, 5);
    CHECK_STR_EQ(d.header_comment, " Sample character 05\n   second header line ");
    CHECK_INT_EQ(d.spr_prm.n, 2);
    CHECK_INT_EQ(d.spr_prm.v[0].row[0], 1);
    CHECK_INT_EQ(d.spr_prm.v[0].row[7], 8);
    CHECK_INT_EQ(d.spr_prm.v[1].row[0], 1);
    CHECK_INT_EQ(d.spr_prm.v[1].row[3], 65535);
    CHECK_INT_EQ(d.spr_prm.v[1].row[4], 4464);
    CHECK_INT_EQ(d.char_tbl.n, 8);
    CHECK_STR_EQ(d.char_tbl.v[0], "pl05_grp_a");
    CHECK_STR_EQ(d.char_tbl.v[1], "0");
    CHECK_STR_EQ(d.char_tbl.v[7], "pl05_grp_c");
    CHECK_INT_EQ(smap_len(&d.group_tables), 3);
    CHECK(smap_get(&d.group_tables, "pl05_grp_a", &sv));
    tbl = sv.p;
    CHECK_INT_EQ(tbl->n, 2);
    CHECK_STR_EQ(tbl->v[0], "pl05_stand_00");
    CHECK_STR_EQ(tbl->v[1], "0");
    CHECK(smap_get(&d.group_tables, "pl05_grp_b", &sv));
    tbl = sv.p;
    CHECK_STR_EQ(tbl->v[1], "pl05_punch_00");
    CHECK_INT_EQ(d.decl_order.n, 5);
    CHECK(!d.decl_order.v[0].is_tbl);
    CHECK_STR_EQ(d.decl_order.v[0].name, "pl05_stand_00");
    CHECK(!d.decl_order.v[1].is_tbl);
    CHECK(d.decl_order.v[2].is_tbl);
    CHECK_STR_EQ(d.decl_order.v[4].name, "pl05_grp_c");

    st = seq_of(&d, "pl05_stand_00");
    pu = seq_of(&d, "pl05_punch_00");
    CHECK(st != NULL && pu != NULL);
    if (st && pu) {
        CHECK_STR_EQ(st->comment, ""); /* the Shadow and prm  type lines are not meaningful */
        CHECK_STR_EQ(pu->comment, "Punch (Char_Stand_P 0) and more");
        CHECK_INT_EQ(st->items.n, 5);
        CHECK_INT_EQ(st->items.v[0].kind, SEQ_ITEM_FRAME);
        f = &st->items.v[0].frame;
        CHECK_INT_EQ(f->prm, 0);
        CHECK_INT_EQ(f->ctr, 4);
        CHECK_INT_EQ(f->spr, 10);
        CHECK_INT_EQ(f->prio, 1);
        CHECK_INT_EQ(f->shadow, 2);
        CHECK_INT_EQ(f->atck, 131);
        CHECK_INT_EQ(f->flag1, 1);
        CHECK_INT_EQ(f->se, 129);
        CHECK_INT_EQ(f->zoom, 1);
        CHECK_INT_EQ(f->unk, 2);
        CHECK_INT_EQ(f->flag2, 3);
        CHECK_INT_EQ(f->rival, 12);
        CHECK_INT_EQ(f->box, 7);
        CHECK(!f->is_ef);
        f = &st->items.v[1].frame;
        CHECK(f->is_ef);
        CHECK_INT_EQ(f->prm, 1);
        CHECK_INT_EQ(f->ftype, 2);
        CHECK_INT_EQ(f->ctr, 3);
        CHECK_INT_EQ(f->end, 128);
        CHECK_INT_EQ(f->spr, 99);
        CHECK_INT_EQ(f->atck, 0);
        CHECK_INT_EQ(st->items.v[2].kind, SEQ_ITEM_NEXT);
        CHECK_STR_EQ(st->items.v[2].target, "pl05_stand_00");
        CHECK_INT_EQ(st->items.v[3].kind, SEQ_ITEM_RAW);
        CHECK_INT_EQ(st->items.v[3].value, 305419896);
        CHECK_INT_EQ(st->items.v[4].value, 4294967295LL);
        f = &pu->items.v[0].frame;
        CHECK_INT_EQ(f->prm, 255);
        CHECK_INT_EQ(f->ftype, -128);
        CHECK_INT_EQ(f->flag1, 130);
        CHECK_INT_EQ(f->box, 3);
        f = &pu->items.v[1].frame;
        CHECK_INT_EQ(f->spr, -5);
        CHECK_INT_EQ(f->rival, 10);
        CHECK_INT_EQ(c_data_seq_byte_size(st), 40);
        CHECK_INT_EQ(c_data_seq_byte_size(pu), 44);
        {
            size_t nf;
            CGFrame **fr = c_data_seq_frames(st, &nf);
            CHECK_INT_EQ(nf, 2);
            CHECK(fr[0] == &st->items.v[0].frame);
            free(fr);
        }
    }

    CHECK_INT_EQ(d.frame_boxes.n, 3);
    CHECK_INT_EQ(d.frame_boxes.v[1].atck_box, 1);
    CHECK_INT_EQ(d.frame_boxes.v[1].atck_box2, 32770);
    CHECK_INT_EQ(d.frame_boxes.v[1].body_box3, 40966);
    CHECK_INT_EQ(d.frame_boxes.v[1].catch_box2, 8);
    CHECK_INT_EQ(d.frame_boxes.v[2].atck_box, 9);
    CHECK_INT_EQ(d.frame_boxes.v[2].atck_box2, 10);
    CHECK_INT_EQ(d.frame_boxes.v[2].catch_box2, 0);
    CHECK_INT_EQ(d.hit_boxes.n, 3);
    CHECK_INT_EQ(d.hit_boxes.v[1].x, -40);
    CHECK_INT_EQ(d.hit_boxes.v[1].h, 20);
    CHECK_INT_EQ(d.hit_boxes.v[2].x, 7);
    CHECK_INT_EQ(d.hit_boxes.v[2].w, 8);
    CHECK_INT_EQ(d.hit_boxes.v[2].y, 0);

    CHECK_INT_EQ(d.hit_data.n, 128);
    CHECK_INT_EQ(d.orig_hit_dt_count, 4);
    CHECK_STR_EQ(d.hit_data.v[0].comment, "00");
    CHECK_STR_EQ(d.hit_data.v[1].comment, "01: first");
    CHECK_STR_EQ(d.hit_data.v[2].comment, "02: all zero");
    CHECK_STR_EQ(d.hit_data.v[3].comment, "ATCK_STAND_LK"); /* an empty comment takes the name from plXX_def.h */
    CHECK_STR_EQ(d.hit_data.v[18].comment, "pl05_at_a: A hit: first");
    CHECK_STR_EQ(d.hit_data.v[21].comment, "");
    CHECK_STR_EQ(d.hit_data.v[127].comment, "");
    CHECK(c_data_hit_data_is_empty(&d.hit_data.v[0]));
    CHECK(!c_data_hit_data_is_empty(&d.hit_data.v[1]));
    CHECK(c_data_hit_data_is_empty(&d.hit_data.v[2]));
    CHECK(!c_data_hit_data_is_empty(&d.hit_data.v[3]));
    CHECK_INT_EQ(d.hit_data.v[1].damage, 12);
    CHECK_INT_EQ(d.hit_data.v[1].damage_kind, 17);
    CHECK_INT_EQ(d.hit_data.v[1].vector, -16);
    CHECK_INT_EQ(d.hit_data.v[1].range_box2, 12);
    CHECK_INT_EQ(d.hit_data.v[1].hit_cnt, 18);
    CHECK_INT_EQ(d.hit_data.v[1].unk_1a_0, 19);
    CHECK_INT_EQ(d.hit_data.v[1].unk_1a_1, 20);
    CHECK_INT_EQ(d.hit_data.v[3].damage, 5);

    CHECK_INT_EQ(d.atck_names.n, 21);
    CHECK_INT_EQ(d.sp_names.n, 1);

    CHECK_INT_EQ(d.whiff_gauges.n, 3);
    CHECK_STR_EQ(d.whiff_gauges.v[0].func_name, "pl05_move");
    CHECK_INT_EQ(d.whiff_gauges.v[0].line_no, 9);
    CHECK_INT_EQ(d.whiff_gauges.v[0].amount, 4);
    CHECK(d.whiff_gauges.v[0].has_group);
    CHECK_INT_EQ(d.whiff_gauges.v[0].group, 7);
    CHECK_INT_EQ(d.whiff_gauges.v[0].anim_indices.n, 4);
    CHECK_INT_EQ(d.whiff_gauges.v[0].anim_indices.v[3], 3);
    CHECK_INT_EQ(d.whiff_gauges.v[1].amount, -2);
    CHECK_INT_EQ(d.whiff_gauges.v[1].line_no, 12);
    CHECK_INT_EQ(d.whiff_gauges.v[1].anim_indices.n, 1);
    CHECK_STR_EQ(d.whiff_gauges.v[2].move_hint, "pl05_other");
    CHECK_INT_EQ(d.whiff_gauges.v[2].group, 0);
    CHECK_INT_EQ(d.whiff_gauges.v[2].anim_indices.n, 1);
    CHECK(util_endswith(d.whiff_gauges.v[2].file_path, "src/s_pl05.c"));

    CHECK_INT_EQ(d.projectile_atck_map.n, 7);
    {
        static const int64_t keys[7][2] = {{7, 0}, {7, 1}, {7, 2}, {7, 3}, {23, 7}, {23, 8}, {8, 3}};
        static const size_t lens[7] = {1, 2, 2, 2, 1, 1, 1};
        for (int i = 0; i < 7 && (size_t)i < d.projectile_atck_map.n; i++) {
            CHECK_INT_EQ(d.projectile_atck_map.v[i].a, keys[i][0]);
            CHECK_INT_EQ(d.projectile_atck_map.v[i].b, keys[i][1]);
            CHECK_INT_EQ(d.projectile_atck_map.v[i].list.n, lens[i]);
        }
        CHECK_INT_EQ(d.projectile_atck_map.v[0].list.v[0], 18);
        CHECK_INT_EQ(d.projectile_atck_map.v[1].list.v[1], 3);
        CHECK_INT_EQ(d.projectile_atck_map.v[4].list.v[0], 19);
        CHECK_INT_EQ(d.projectile_atck_map.v[5].list.v[0], 5);
    }

    CHECK_INT_EQ(d.actions.n, 4);
    if (d.actions.n == 4) {
        const ActionEntry *a = &d.actions.v[0];
        CHECK_INT_EQ(a->group, 0);
        CHECK_INT_EQ(a->anim_idx, 0);
        CHECK_STR_EQ(a->seq_name, "pl05_stand_00");
        CHECK_STR_EQ(a->display_label, "[00:00] Char_Stand #0 \xe2\x80\x94 pl05_stand_00  (pl05_other)");
        CHECK_INT_EQ(a->atck_candidates.n, 1);
        CHECK_INT_EQ(a->atck_candidates.v[0], 1);
        CHECK_INT_EQ(a->routine_hints.n, 1);
        CHECK_STR_EQ(a->routine_hints.v[0], "pl05_other");
        CHECK_INT_EQ(a->whiff_entries.n, 1);
        CHECK(a->whiff_entries.v[0] == &d.whiff_gauges.v[2]);
        a = &d.actions.v[1];
        CHECK_INT_EQ(a->group, 2);
        CHECK_STR_EQ(a->display_label, "[02:01] Char_Dash #1 \xe2\x80\x94 pl05_punch_00  (Char_Stand_P 0)");
        CHECK_INT_EQ(a->atck_candidates.n, 0);
        CHECK_INT_EQ(a->whiff_entries.n, 0);
        a = &d.actions.v[2];
        CHECK_STR_EQ(a->display_label, "[07:00] Char_Stand_P #0 \xe2\x80\x94 pl05_stand_00  (Stand LP)");
        CHECK_INT_EQ(a->atck_candidates.n, 3);
        CHECK_INT_EQ(a->atck_candidates.v[0], 0);
        CHECK_INT_EQ(a->atck_candidates.v[1], 18);
        CHECK_INT_EQ(a->atck_candidates.v[2], 1);
        CHECK_STR_EQ(a->routine_hints.v[0], "pl05_move");
        a = &d.actions.v[3];
        CHECK_STR_EQ(a->display_label, "[07:01] Char_Stand_P #1 \xe2\x80\x94 pl05_punch_00  (Stand MP)");
        CHECK_INT_EQ(a->routine_hints.n, 2);
        CHECK_STR_EQ(a->routine_hints.v[1], "Punch (Char_Stand_P 0) and more");
        CHECK_INT_EQ(a->whiff_entries.n, 1);
    }

    {
        StrMap chains;
        SmapVal cv;
        c_data_parse_chain_tables(root, 5, &chains);
        CHECK_INT_EQ(smap_len(&chains), 2);
        CHECK(smap_get(&chains, "lp_tbl", &cv));
        CHECK_INT_EQ(((IntVec *)cv.p)->n, 4);
        CHECK_INT_EQ(((IntVec *)cv.p)->v[3], 4);
        CHECK(smap_get(&chains, "mp_tbl", &cv));
        CHECK_INT_EQ(((IntVec *)cv.p)->v[0], -1);
        CHECK_INT_EQ(((IntVec *)cv.p)->v[1], 16);
        CHECK(!smap_get(&chains, "bad_tbl", &cv));
        CHECK(!smap_get(&chains, "hidden_tbl", &cv));
        c_data_free_chain_tables(&chains);
        c_data_parse_chain_tables(root, 6, &chains); /* no src/s_pl06.c */
        CHECK_INT_EQ(smap_len(&chains), 0);
        c_data_free_chain_tables(&chains);
    }

    c_data_free(&d);
    free(root);
}

static void test_reader_errors(void)
{
    char *root = tmp_dir("errors");
    char *path, *err = NULL;
    CharSourceData d;
    FrameBoxVec fbs = {0};
    HitBoxVec hbs = {0};
    HitDataVec hds = {0};
    write_file(root, "data/char_05.c", "/* no arrays here */\n");
    write_file(root, "data/frame_box05.c", "nothing\n");
    write_file(root, "data/hit_05.c", "nothing\n");
    write_file(root, "data/hit_dt05.c", "nothing\n");
    memset(&d, 0, sizeof d);
    smap_init(&d.group_tables);
    smap_init(&d.sequences);
    path = util_path_join(root, "data/char_05.c");
    CHECK(!c_data_parse_char_c(path, 5, &d, &err));
    CHECK(err != NULL);
    if (err) CHECK(strstr(err, "spr_prm_05") != NULL);
    free(err);
    free(path);
    path = util_path_join(root, "data/frame_box05.c");
    err = NULL;
    CHECK(!c_data_parse_frame_box_c(path, &fbs, &err));
    CHECK(err != NULL);
    free(err);
    free(path);
    path = util_path_join(root, "data/hit_05.c");
    err = NULL;
    CHECK(!c_data_parse_hit_c(path, &hbs, &err));
    free(err);
    free(path);
    path = util_path_join(root, "data/hit_dt05.c");
    err = NULL;
    CHECK(!c_data_parse_hit_dt_c(path, &hds, &err));
    free(err);
    free(path);
    path = util_path_join(root, "data/nothing.c");
    err = NULL;
    CHECK(!c_data_parse_hit_c(path, &hbs, &err));
    CHECK(err != NULL);
    free(err);
    free(path);
    err = NULL;
    CHECK(!c_data_load_character(root, 5, &d, &err));
    CHECK(err != NULL);
    free(err);
    free(root);
}

/* ---- to_bytes and the compile functions ---- */

static void test_to_bytes_and_compile(void)
{
    char *root = sample_root("bytes");
    CharSourceData d = load_sample(root, 5);
    CharSequence *st = seq_of(&d, "pl05_stand_00");
    uint8_t buf[28];
    uint8_t *bin;
    size_t len;
    CHECK(st != NULL);
    if (st) {
        CHECK_INT_EQ(c_data_cgframe_to_bytes(&st->items.v[0].frame, buf), 20);
        CHECK_HEX(buf, 20, "000004000a00000001028301810102030c000700");
        CHECK_INT_EQ(c_data_cgframe_to_bytes(&st->items.v[1].frame, buf), 8);
        CHECK_HEX(buf, 8, "0102038063000000");
        CHECK_INT_EQ(c_data_cgframe_byte_size(&st->items.v[0].frame), 20);
        CHECK_INT_EQ(c_data_cgframe_byte_size(&st->items.v[1].frame), 8);
    }
    c_data_frame_box_to_bytes(&d.frame_boxes.v[1], buf);
    CHECK_HEX(buf, 16, "0100028003000400050006a007000800");
    c_data_hit_box_to_bytes(&d.hit_boxes.v[1], buf);
    CHECK_HEX(buf, 8, "d8ff1900c9ff1400");
    c_data_hit_box_to_bytes(&d.hit_boxes.v[2], buf);
    CHECK_HEX(buf, 8, "0700080000000000");
    CHECK(c_data_hit_box_is_zero(&d.hit_boxes.v[0]));
    CHECK(!c_data_hit_box_is_zero(&d.hit_boxes.v[1]));
    c_data_hit_data_to_bytes(&d.hit_data.v[1], buf);
    CHECK_HEX(buf, 28, "0c01021103040506f00708010405090a0b0c020d0e0f101112001314");
    c_data_hit_data_to_bytes(&d.hit_data.v[3], buf);
    CHECK_HEX(buf, 28, "05000000000000000000000000000000000000000000000000000000");

    bin = c_data_compile_char_bin(&d, &len);
    CHECK_INT_EQ(len, 172);
    CHECK(util_fnv1a64(bin, len) == 0xb2f922461bf24e92ULL);
    free(bin);
    bin = c_data_compile_frame_box_bin(d.frame_boxes.v, d.frame_boxes.n, &len);
    CHECK_INT_EQ(len, 48);
    CHECK(util_fnv1a64(bin, len) == 0x5ae97d57179ed5aeULL);
    free(bin);
    bin = c_data_compile_hit_box_bin(d.hit_boxes.v, d.hit_boxes.n, &len);
    CHECK_INT_EQ(len, 24);
    CHECK(util_fnv1a64(bin, len) == 0x7c35c2b87d526f1eULL);
    free(bin);
    bin = c_data_compile_hit_data_bin(d.hit_data.v, d.hit_data.n, 128, &len);
    CHECK_INT_EQ(len, 3584);
    CHECK(util_fnv1a64(bin, len) == 0xa4d328e209cc3e5bULL);
    free(bin);
    bin = c_data_compile_hit_data_bin(d.hit_data.v, 3, 5, &len);
    CHECK_INT_EQ(len, 140);
    free(bin);
    bin = c_data_compile_hit_data_bin(d.hit_data.v, 3, 2, &len);
    CHECK_INT_EQ(len, 84);
    free(bin);

    /* struct.pack refuses what does not fit: a HitBox field outside int16 stops the program */
    {
        HitBox big = {40000, 0, 0, 0};
        DIES(c_data_hit_box_to_bytes(&big, buf));
    }
    c_data_free(&d);
    free(root);
}

/* ---- count users, allocate and clone ---- */

static void test_editing_helpers(void)
{
    char *root = sample_root("edit");
    CharSourceData d = load_sample(root, 5);
    StrList users = c_data_count_frame_box_users(&d, 0);
    IntVec hb;
    int64_t idx;
    HitBox init = {1, 2, 3, 4};
    CHECK_INT_EQ(users.n, 2);
    CHECK_STR_EQ(users.v[0], "pl05_stand_00");
    CHECK_STR_EQ(users.v[1], "pl05_punch_00");
    strlist_free(&users);
    users = c_data_count_frame_box_users(&d, 1);
    CHECK_INT_EQ(users.n, 0);
    strlist_free(&users);
    users = c_data_count_frame_box_users(&d, 3);
    CHECK_INT_EQ(users.n, 1);
    CHECK_STR_EQ(users.v[0], "pl05_punch_00");
    strlist_free(&users);
    hb = c_data_count_hit_box_users(&d, 0);
    CHECK_INT_EQ(hb.n, 0);
    VEC_FREE(&hb);
    for (int64_t i = 1; i <= 3; i++) {
        hb = c_data_count_hit_box_users(&d, i);
        CHECK_INT_EQ(hb.n, 1);
        if (hb.n == 1) CHECK_INT_EQ(hb.v[0], 1);
        VEC_FREE(&hb);
    }

    /* every slot is used: the box goes past PUSH_BOX, after the four reserved rows */
    idx = c_data_allocate_hit_box(&d, &init);
    CHECK_INT_EQ(idx, 256);
    CHECK_INT_EQ(d.hit_boxes.n, 257);
    CHECK_INT_EQ(d.hit_boxes.v[idx].x, 1);
    CHECK_INT_EQ(d.hit_boxes.v[idx].h, 4);
    CHECK(c_data_hit_box_is_zero(&d.hit_boxes.v[255]));
    CHECK(c_data_hit_box_is_zero(&d.hit_boxes.v[3]));
    CHECK_INT_EQ(c_data_clone_frame_box(&d, 1), 3);
    CHECK_INT_EQ(c_data_clone_frame_box(&d, 99), 4);
    CHECK_INT_EQ(d.frame_boxes.n, 5);
    CHECK_INT_EQ(d.frame_boxes.v[3].atck_box2, 32770);
    CHECK_INT_EQ(d.frame_boxes.v[3].body_box3, 40966);
    CHECK_INT_EQ(d.frame_boxes.v[4].atck_box, 0);
    CHECK_INT_EQ(d.frame_boxes.v[4].catch_box2, 0);
    c_data_free(&d);

    /* free slots: the highest free one below 240 first, then the next */
    d = load_sample(root, 5);
    while (d.hit_boxes.n < 256) {
        HitBox z = {0, 0, 0, 0};
        VEC_PUSH(&d.hit_boxes, z);
    }
    CHECK_INT_EQ(c_data_allocate_hit_box(&d, NULL), 239);
    init.x = 9;
    init.w = 9;
    init.y = 9;
    init.h = 9;
    CHECK_INT_EQ(c_data_allocate_hit_box(&d, &init), 238);
    CHECK_INT_EQ(d.hit_boxes.n, 256);
    CHECK_INT_EQ(d.hit_boxes.v[239].x, -40);
    CHECK_INT_EQ(d.hit_boxes.v[239].w, 25);
    CHECK_INT_EQ(d.hit_boxes.v[239].y, -55);
    CHECK_INT_EQ(d.hit_boxes.v[239].h, 20);
    CHECK_INT_EQ(d.hit_boxes.v[238].x, 9);
    c_data_free(&d);
    free(root);
}

/* ---- the code tables and the savers ---- */

static bool file_equals(const char *path, const char *want)
{
    size_t len;
    const char *src = strstr(path, "/src/");
    if (src && util_endswith(path, ".c")) { /* a game source file: its table rows spliced in */
        char *root = util_xstrndup(path, (size_t)(src - path)), *text = spliced(root, src + 1);
        bool same = text && !strcmp(text, want);
        free(text);
        free(root);
        return same;
    }
    unsigned char *b = util_read_bytes(path, &len);
    bool same = b && len == strlen(want) && memcmp(b, want, len) == 0;
    free(b);
    return same;
}

static void test_code_tables_and_savers(void)
{
    char *root = sample_root("saved");
    char *p;
    IntVec gv = {0};
    BounceVec br = {0};
    CancelVec cr = {0};
    CharSourceData d, d2;
    int64_t line;
    static const int64_t gauge[4] = {3, 7, 9, 9};

    line = c_data_parse_atck_gauge_tbl(root, &gv);
    CHECK_INT_EQ(line, 2);
    CHECK_INT_EQ(gv.n, 4);
    CHECK_INT_EQ(gv.v[0], 2);
    CHECK_INT_EQ(gv.v[3], 8);
    VEC_FREE(&gv);
    {
        char *bare = tmp_dir("nopl_act");
        write_file(bare, "src/pl_act.c", "int nothing;\n");
        line = c_data_parse_atck_gauge_tbl(bare, &gv); /* no table in src/pl_act.c: the default table and -1 */
        CHECK(!c_data_save_atck_gauge_tbl(bare, gauge, 4));
        free(bare);
    }
    CHECK_INT_EQ(line, -1);
    CHECK_INT_EQ(gv.n, 4);
    CHECK_INT_EQ(gv.v[0], 2);
    CHECK_INT_EQ(gv.v[1], 6);
    VEC_FREE(&gv);

    c_data_parse_bounce_rules(root, &br);
    CHECK_INT_EQ(br.n, 4);
    if (br.n == 4) {
        CHECK_INT_EQ(br.v[0].pl_type, 0);
        CHECK_INT_EQ(br.v[0].atck_no, 2);
        CHECK_INT_EQ(br.v[0].need_air, 1);
        CHECK_INT_EQ(br.v[0].prop, 1);
        CHECK_INT_EQ(br.v[0].no_fly_screen, 0);
        CHECK(br.v[0].height == 1.5);
        CHECK_STR_EQ(br.v[0].comment, "Ryu hp");
        CHECK_INT_EQ(br.v[1].pl_type, 3);
        CHECK_INT_EQ(br.v[1].prop, 4);
        CHECK(br.v[1].height == 0.75);
        CHECK_STR_EQ(br.v[1].comment, "");
        CHECK_INT_EQ(br.v[2].pl_type, 39);
        CHECK_INT_EQ(br.v[2].prop, 0);
        CHECK(br.v[2].height == 2.0);
        CHECK_STR_EQ(br.v[2].comment, "none");
        CHECK_INT_EQ(br.v[3].atck_no, 7);
        CHECK(br.v[3].height == 0.0); /* "bad" is not a float */
    }
    c_data_parse_cancel_rules(root, &cr);
    CHECK_INT_EQ(cr.n, 4); /* the 0xFF row and the short row are skipped */
    if (cr.n == 4) {
        CHECK_INT_EQ(cr.v[0].pl_type, 0);
        CHECK_INT_EQ(cr.v[0].act_kind, 0);
        CHECK_INT_EQ(cr.v[0].move_id, 2);
        CHECK_INT_EQ(cr.v[0].flags, 1);
        CHECK_STR_EQ(cr.v[0].comment, "a");
        CHECK_INT_EQ(cr.v[1].pl_type, 39);
        CHECK_INT_EQ(cr.v[1].act_kind, 1);
        CHECK_INT_EQ(cr.v[1].move_id, 5);
        CHECK_INT_EQ(cr.v[1].flags, 6);
        CHECK_INT_EQ(cr.v[0].vers, 0);
        CHECK_INT_EQ(cr.v[1].vers, 0);
        CHECK_INT_EQ(cr.v[2].vers, 0x04);
        CHECK_INT_EQ(cr.v[3].vers, 0x0f);
    }

    CHECK(c_data_save_atck_gauge_tbl(root, gauge, 4));
    p = util_path_join(root, "src/pl_act.c");
    CHECK(file_equals(p, "int y;\nstatic Sint16 atck_gauge_tbl[4] = { 3, 7, 9, 9 };\n")); /* the sample has LF: the save keeps it */
    free(p);

    if (br.n == 4 && cr.n == 4) {
        br.v[0].height = 1.25;
        CHECK(c_data_save_bounce_rules(root, br.v, br.n));
        p = util_path_join(root, "src/pl_bounce.c");
        /* the rule with prop 0 is dropped, an empty comment becomes "<name> atck 0x<id>" */
        CHECK(file_equals(p,
                          "int x;\nstatic const BOUNCE_RULE bounce_rules[] = {\n/* BOUNCE_RULES_BEGIN */\n"
                          "\t{ PL_RYU            , ATCK_STAND_HP , 1, BOUNCE_PROP_GROUND      , 0, 1.25f },\t/* Ryu hp */\n"
                          "\t{ PL_MORRIGAN       , ATCK_STAND_HK , 0, BOUNCE_PROP_WALL_FORCED , 1, 0.75f },\t/* Morrigan atck 0x05 */\n"
                          "\t{ PL_RYU            , ATCK_CROUCH_MP, 1, BOUNCE_PROP_GROUND_FORCED, 0, 0.00f },\t/* Ryu atck 0x07 */\n"
                          "\t/* BOUNCE_RULES_END */\n};\nint y;\n"));
        free(p);
        cr.v[0].flags ^= 1;
        CHECK(c_data_save_cancel_rules(root, cr.v, cr.n));
        p = util_path_join(root, "src/pl_com.c");
        /* the sample has LF line ends, and the save keeps them */
        CHECK(file_equals(p,
                          "int x;\n/* CANCEL_RULES_BEGIN */\n"
                          "\t{ PL_KEN            , 1, 5             , 0x06 },\t/* Ken sp 5 */\n"
                          "\t{ PL_KEN            , 1, 6             , 0x04, 0x04 },\t/* HP */\n"
                          "\t{ PL_KEN            , 1, 7             , 0x02 },\t/* All */\n"
                          "\t/* CANCEL_RULES_END */\nint y;\n"));
        free(p);
    }
    for (size_t i = 0; i < br.n; i++) free(br.v[i].comment);
    VEC_FREE(&br);
    for (size_t i = 0; i < cr.n; i++) free(cr.v[i].comment);
    VEC_FREE(&cr);

    /* a root without the files: nothing is saved */
    {
        char *empty = tmp_dir("nosrc");
        c_data_parse_bounce_rules(empty, &br);
        CHECK_INT_EQ(br.n, 0);
        CHECK(!c_data_save_bounce_rules(empty, br.v, br.n));
        c_data_parse_cancel_rules(empty, &cr);
        CHECK_INT_EQ(cr.n, 0);
        CHECK(!c_data_save_cancel_rules(empty, cr.v, cr.n));
        free(empty);
    }

    /* the four character savers, with the size and hash of what they write (the sample files hold LF, and a Save keeps it) */
    d = load_sample(root, 5);
    {
        static const struct {
            char *(*save)(const char *, const CharSourceData *);
            size_t len;
            uint64_t fnv;
            const char *name;
        } cases[] = {{c_data_save_hit_c, 215, 0x5aff2e396afccdf2ULL, "data/hit_05.c"},
                     {c_data_save_frame_box_c, 409, 0x953772a6202f9c17ULL, "data/frame_box05.c"},
                     {c_data_save_hit_dt_c, 869, 0x3bee3c3e85be2426ULL, "data/hit_dt05.c"},
                     {c_data_save_char_c, 1370, 0xf3c312eefa5fbdb7ULL, "data/char_05.c"}};
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            size_t len = 0;
            unsigned char *b;
            char *path = cases[i].save(root, &d);
            CHECK(util_endswith(path, cases[i].name));
            b = util_read_bytes(path, &len);
            CHECK(b != NULL);
            if (b) {
                CHECK_INT_EQ(len, cases[i].len);
                CHECK(util_fnv1a64(b, len) == cases[i].fnv);
                CHECK(len >= 1 && b[len - 1] == '\n' && memchr(b, '\r', len) == NULL); /* a new file gets LF */
            }
            free(b);
            free(path);
        }
    }
    /* and what they wrote reads back to the same binary */
    d2 = load_sample(root, 5);
    {
        size_t l1, l2;
        uint8_t *a = c_data_compile_char_bin(&d, &l1), *b = c_data_compile_char_bin(&d2, &l2);
        CHECK_INT_EQ(l1, l2);
        if (l1 == l2) CHECK_MEM_EQ(a, b, l1);
        free(a);
        free(b);
        a = c_data_compile_hit_data_bin(d.hit_data.v, d.hit_data.n, 128, &l1);
        b = c_data_compile_hit_data_bin(d2.hit_data.v, d2.hit_data.n, 128, &l2);
        CHECK_INT_EQ(l1, l2);
        if (l1 == l2) CHECK_MEM_EQ(a, b, l1);
        free(a);
        free(b);
    }
    c_data_free(&d2);

    /* save_whiff_gauge_entry rewrites the call on its line */
    CHECK(c_data_save_whiff_gauge_entry(&d.whiff_gauges.v[1], 7));
    CHECK_INT_EQ(d.whiff_gauges.v[1].amount, 7);
    p = util_path_join(root, "src/s_pl05.c");
    CHECK(file_equals(p,
                      "static Sint8 lp_tbl[4] = { 1, 2, 3, 4 };\nstatic Sint8 bad_tbl[4] = { 1, 2 };\n"
                      "/* static Sint8 hidden_tbl[4] = { 9, 9, 9, 9 }; */\nstatic Sint8 mp_tbl[4] = {-1, 0x10, 3, 0};\n\n"
                      "void pl05_move(PLAYER_WORK *pl_w) {\n\tpl_w->atck_no = pl05_at_a;\n\tpl_char_set( pl_w, Char_Stand_P, 0 ) ;\n"
                      "\tpl_gauge_add( pl_w, 4 ) ;\n\tpl_w->atck_no = 3;\n"
                      "\tpl_char_set( pl_w, Char_Stand_P, pl_w->atck_level + 1 ) ;\n\tpl_gauge_add( pl_w, 7 ) ;\n}\n\n"
                      "void pl05_other(PLAYER_WORK *pl_w) {\n\tpl_gauge_add( pl_w, 9 ) ;\n\tpl_char_set( pl_w, Char_Stand, 0 ) ;\n}\n"));
    {
        WhiffGaugeEntry e = d.whiff_gauges.v[1];
        e.line_no = 999; /* out of range */
        CHECK(!c_data_save_whiff_gauge_entry(&e, 3));
        e.line_no = 1; /* no pl_gauge_add call on that line */
        CHECK(!c_data_save_whiff_gauge_entry(&e, 3));
        e.line_no = 0;
        CHECK(!c_data_save_whiff_gauge_entry(&e, 3));
    }
    free(p);
    c_data_free(&d);
    free(root);
}

/* ---- ports of test_editor.py ---- */

static char *disc_file(int cid)
{
    char name[32];
    char *dir = util_path_join(test_root(), "ports/build-dist/disc"), *path;
    snprintf(name, sizeof name, "PL%02X_DAT.BIN", cid);
    path = util_path_join(dir, name);
    free(dir);
    return path;
}

/* test_01_all_59_characters_parse_and_compile */
static void test_all_59_characters_parse_and_compile(void)
{
    /* pl0c, pl18, pl19 and pl1a hold unreferenced Arcade ROM overread bytes at the tail of the C tables */
    for (int cid = 0; cid < 0x3B; cid++) {
        CharSourceData d = load_sample(test_root(), cid);
        char *dat = disc_file(cid);
        PlDatArchive arc;
        char err[256];
        int overread = cid == 0x0C || cid == 0x18 || cid == 0x19 || cid == 0x1A;
        CHECK(d.actions.n > 0);
        CHECK_INT_EQ(d.hit_boxes.n, 256);
        CHECK_INT_EQ(d.spr_prm.n, cid == 0x34 ? 32 : 16);
        if (util_file_exists(dat) && pl_dat_open(&arc, dat, err, sizeof err)) {
            size_t len, plen;
            uint8_t *b, *p;
            b = c_data_compile_char_bin(&d, &len);
            p = pl_dat_pad32(b, len, &plen);
            CHECK_INT_EQ(plen, arc.parts[5].len);
            if (plen == arc.parts[5].len) CHECK_MEM_EQ(p, arc.parts[5].ptr, plen);
            free(b);
            free(p);
            b = c_data_compile_hit_box_bin(d.hit_boxes.v, d.hit_boxes.n, &len);
            p = pl_dat_pad32(b, len, &plen);
            CHECK_INT_EQ(plen, arc.parts[7].len);
            if (plen == arc.parts[7].len) CHECK_MEM_EQ(p, arc.parts[7].ptr, plen);
            free(b);
            free(p);
            if (!overread) {
                b = c_data_compile_frame_box_bin(d.frame_boxes.v, d.frame_boxes.n, &len);
                p = pl_dat_pad32(b, len, &plen);
                CHECK_INT_EQ(plen, arc.parts[6].len);
                if (plen == arc.parts[6].len) CHECK_MEM_EQ(p, arc.parts[6].ptr, plen);
                free(b);
                free(p);
                b = c_data_compile_hit_data_bin(d.hit_data.v, d.hit_data.n, 128, &len);
                p = pl_dat_pad32(b, len, &plen);
                CHECK_INT_EQ(plen, arc.parts[8].len);
                if (plen == arc.parts[8].len) CHECK_MEM_EQ(p, arc.parts[8].ptr, plen);
                free(b);
                free(p);
            }
            pl_dat_close(&arc);
        }
        free(dat);
        c_data_free(&d);
    }
}

/* test_02_c_serializer_roundtrip_temp */
static void test_c_serializer_roundtrip(void)
{
    static const int ids[] = {0x00, 0x03, 0x1E, 0x34, 0x3A};
    char *tmp = tmp_dir("roundtrip");
    char *rel[2] = {NULL, NULL};
    static const char *const copies[2] = {"include/pl00_def.h", "src/s_pl00.c"};
    for (int i = 0; i < 2; i++) {
        char *from = util_path_join(test_root(), copies[i]);
        char *to = util_path_join(tmp, copies[i]);
        char *dir = util_xstrdup(to);
        char *cut = strrchr(dir, '/');
        size_t len;
        unsigned char *b = util_read_bytes(from, &len);
        if (strrchr(dir, '\\') > cut) cut = strrchr(dir, '\\');
        *cut = '\0';
        CHECK(b != NULL);
        CHECK(util_mkdirs(dir));
        CHECK(b && util_write_bytes(to, b, len));
        free(b);
        free(dir);
        free(from);
        free(to);
    }
    free(rel[0]);
    free(rel[1]);
    {
        char *dd = util_path_join(tmp, "data");
        CHECK(util_mkdirs(dd));
        free(dd);
    }
    for (size_t k = 0; k < sizeof ids / sizeof ids[0]; k++) {
        int cid = ids[k];
        CharSourceData orig = load_sample(test_root(), cid), re;
        size_t l1, l2;
        uint8_t *a, *b;
        char *p;
        p = c_data_save_char_c(tmp, &orig);
        free(p);
        p = c_data_save_frame_box_c(tmp, &orig);
        free(p);
        p = c_data_save_hit_c(tmp, &orig);
        free(p);
        p = c_data_save_hit_dt_c(tmp, &orig);
        free(p);
        re = load_sample(tmp, cid);

        a = c_data_compile_char_bin(&orig, &l1);
        b = c_data_compile_char_bin(&re, &l2);
        CHECK_INT_EQ(l1, l2);
        if (l1 == l2) CHECK_MEM_EQ(a, b, l1);
        free(a);
        free(b);
        a = c_data_compile_frame_box_bin(orig.frame_boxes.v, orig.frame_boxes.n, &l1);
        b = c_data_compile_frame_box_bin(re.frame_boxes.v, re.frame_boxes.n, &l2);
        CHECK_INT_EQ(l1, l2);
        if (l1 == l2) CHECK_MEM_EQ(a, b, l1);
        free(a);
        free(b);
        a = c_data_compile_hit_box_bin(orig.hit_boxes.v, orig.hit_boxes.n, &l1);
        b = c_data_compile_hit_box_bin(re.hit_boxes.v, re.hit_boxes.n, &l2);
        CHECK_INT_EQ(l1, l2);
        if (l1 == l2) CHECK_MEM_EQ(a, b, l1);
        free(a);
        free(b);
        a = c_data_compile_hit_data_bin(orig.hit_data.v, orig.hit_data.n, 128, &l1);
        b = c_data_compile_hit_data_bin(re.hit_data.v, re.hit_data.n, 128, &l2);
        CHECK_INT_EQ(l1, l2);
        if (l1 == l2) CHECK_MEM_EQ(a, b, l1);
        free(a);
        free(b);
        c_data_free(&orig);
        c_data_free(&re);
    }
    free(tmp);
}

/* test_04_pl_dat_patch_and_grow: the Python's own version, with the new parts built through c_data. The stand-in in
 * test_pl_dat.c builds them by hand. */
static void test_pl_dat_patch_and_grow(void)
{
    if (!test_disc()) return;
    PlDatArchive before, after;
    char err[256];
    char *src = disc_file(0x00);
    char *dir = tmp_dir("patch");
    char *dst = util_path_join(dir, "PL00_DAT.BIN");
    size_t blen;
    unsigned char *bytes = util_read_bytes(src, &blen);
    CharSourceData d;
    HitBox init = {-50, 40, -60, 25};
    int64_t new_hb, new_fb, n;
    uint8_t *p5, *p6, *p7, *p8;
    size_t l5, l6, l7, l8;
    CHECK(bytes != NULL);
    if (!bytes) {
        free(src);
        free(dir);
        free(dst);
        return;
    }
    CHECK(util_write_bytes(dst, bytes, blen));
    free(bytes);
    CHECK(pl_dat_open(&before, dst, err, sizeof err));

    d = load_sample(test_root(), 0x00);
    new_hb = c_data_allocate_hit_box(&d, &init);
    new_fb = c_data_clone_frame_box(&d, 1);
    d.frame_boxes.v[new_fb].atck_box = new_hb;
    d.hit_data.v[0x02].damage = 25;
    p5 = c_data_compile_char_bin(&d, &l5);
    p6 = c_data_compile_frame_box_bin(d.frame_boxes.v, d.frame_boxes.n, &l6);
    p7 = c_data_compile_hit_box_bin(d.hit_boxes.v, d.hit_boxes.n, &l7);
    p8 = c_data_compile_hit_data_bin(d.hit_data.v, d.hit_data.n, 128, &l8);
    {
        PlSlice s5 = {p5, l5}, s6 = {p6, l6}, s7 = {p7, l7}, s8 = {p8, l8};
        n = pl_dat_patch_pl_dat(dst, s5, s6, s7, s8, NULL, err, sizeof err);
    }
    CHECK(n > 0);
    CHECK(pl_dat_open(&after, dst, err, sizeof err));
    CHECK_INT_EQ(after.offsets[0] % 32, 0);
    {
        static const int same[] = {0, 1, 2, 3, 4, 9, 10, 11, 12, 13, 14, 15};
        for (size_t i = 0; i < sizeof same / sizeof same[0]; i++) {
            int idx = same[i];
            CHECK_INT_EQ(before.parts[idx].len, after.parts[idx].len);
            if (before.parts[idx].len == after.parts[idx].len && before.parts[idx].len) CHECK_MEM_EQ(before.parts[idx].ptr, after.parts[idx].ptr, before.parts[idx].len);
        }
    }
    CHECK_INT_EQ(after.parts[6].len, before.parts[6].len + 32); /* +16 bytes rounded to 32 */
    CHECK_INT_EQ(after.parts[8].ptr[0x02 * 28], 25);
    pl_dat_close(&before);
    pl_dat_close(&after);
    free(p5);
    free(p6);
    free(p7);
    free(p8);
    c_data_free(&d);
    free(src);
    free(dir);
    free(dst);
}

static void test_snapshot_copy_helpers(void)
{
    SeqItem items[3] = {0};
    items[0].kind = SEQ_ITEM_FRAME;
    items[0].frame.ctr = 5;
    items[1].kind = SEQ_ITEM_NEXT;
    items[1].target = util_xstrdup("pl00_next");
    items[2].kind = SEQ_ITEM_RAW;
    items[2].value = 42;
    SeqItemVec sc = c_data_seq_items_copy(items, 3);
    CHECK_INT_EQ(sc.n, 3);
    CHECK_STR_EQ(sc.v[1].target, "pl00_next");
    CHECK(sc.v[1].target != items[1].target);
    free(items[1].target);
    CHECK_STR_EQ(sc.v[1].target, "pl00_next");
    c_data_seq_items_free(&sc);
    CHECK_INT_EQ(sc.n, 0);
    SeqItemVec empty_sc = c_data_seq_items_copy(NULL, 0);
    CHECK_INT_EQ(empty_sc.n, 0);

    FrameBox fbs[2] = {{.atck_box = 3}, {.body_box0 = 9}};
    FrameBoxVec fbc = c_data_frame_boxes_copy(fbs, 2);
    CHECK_INT_EQ(fbc.n, 2);
    CHECK_INT_EQ(fbc.v[0].atck_box, 3);
    fbs[0].atck_box = 99;
    CHECK_INT_EQ(fbc.v[0].atck_box, 3);
    VEC_FREE(&fbc);

    HitBox hbs[2] = {{-10, 20, -30, 40}, {0}};
    HitBoxVec hbc = c_data_hit_boxes_copy(hbs, 2);
    CHECK_INT_EQ(hbc.n, 2);
    CHECK_INT_EQ(hbc.v[0].x, -10);
    hbs[0].x = 55;
    CHECK_INT_EQ(hbc.v[0].x, -10);
    VEC_FREE(&hbc);

    HitData hds[2] = {0};
    hds[0].damage = 14;
    hds[0].comment = util_xstrdup("Slash");
    hds[1].damage = 8;
    HitDataVec hdc = c_data_hit_data_copy(hds, 2);
    CHECK_INT_EQ(hdc.n, 2);
    CHECK_INT_EQ(hdc.v[0].damage, 14);
    CHECK_STR_EQ(hdc.v[0].comment, "Slash");
    CHECK(hdc.v[1].comment == NULL);
    free(hds[0].comment);
    hds[0].damage = 1;
    CHECK_STR_EQ(hdc.v[0].comment, "Slash");
    CHECK_INT_EQ(hdc.v[0].damage, 14);
    c_data_hit_data_free(&hdc);

    BounceRule brs[2] = {{0x05, 0x30, 1, 2, 0, 1.5, util_xstrdup("b1")}, {0x00, 0x10, 0, 1, 1, 0.0, NULL}};
    BounceVec brc = c_data_bounce_rules_copy(brs, 2);
    CHECK_INT_EQ(brc.n, 2);
    CHECK_STR_EQ(brc.v[0].comment, "b1");
    CHECK(brc.v[1].comment == NULL);
    free(brs[0].comment);
    CHECK_STR_EQ(brc.v[0].comment, "b1");
    c_data_bounce_rules_free(&brc);

    CancelRule crs[2] = {{0x05, 1, 4, 0x07, util_xstrdup("c1"), 4}, {0x00, 0, 2, 0x01, NULL, 0}};
    CancelVec crc = c_data_cancel_rules_copy(crs, 2);
    CHECK_INT_EQ(crc.n, 2);
    CHECK_INT_EQ(crc.v[0].vers, 4);
    CHECK_STR_EQ(crc.v[0].comment, "c1");
    free(crs[0].comment);
    CHECK_STR_EQ(crc.v[0].comment, "c1");
    c_data_cancel_rules_free(&crc);

    int64_t ints[4] = {2, 6, 8, 8};
    IntVec ic = c_data_intvec_copy(ints, 4);
    CHECK_INT_EQ(ic.n, 4);
    ints[0] = 99;
    CHECK_INT_EQ(ic.v[0], 2);
    VEC_FREE(&ic);
}

/* the file's bytes, NUL-terminated (no newline translation); in a game source file each line `#include "rules/NAME.h"` is
 * replaced by the bytes of that row file, so that the text is what the compiler sees (the rows of a table are in a file of
 * their own) */
static char *read_all(const char *root, const char *rel)
{
    char *path = util_path_join(root, rel);
    size_t len = 0;
    unsigned char *b = util_read_bytes(path, &len);
    char *s = util_xmalloc(len + 1);
    if (b) memcpy(s, b, len);
    s[b ? len : 0] = 0;
    free(b);
    free(path);
    if (!util_startswith(rel, "src/") || !util_endswith(rel, ".c")) return s;
    StrBuf out;
    sb_init(&out);
    for (const char *p = s; *p;) {
        const char *eol = strchr(p, '\n'), *next = eol ? eol + 1 : p + strlen(p);
        if (!strncmp(p, "#include \"rules/", 16)) {
            const char *q = strchr(p + 10, '"');
            if (q) {
                char *name = util_xstrndup(p + 10, (size_t)(q - p - 10)), *row_path = util_path_join(root, "src");
                char *full = util_path_join(row_path, name);
                size_t n = 0;
                unsigned char *rb = util_read_bytes(full, &n);
                if (rb) {
                    sb_putn(&out, (const char *)rb, n);
                    p = next;
                    free(rb);
                    free(name);
                    free(row_path);
                    free(full);
                    continue;
                }
                free(name);
                free(row_path);
                free(full);
            }
        }
        sb_putn(&out, p, (size_t)(next - p));
        p = next;
    }
    free(s);
    return sb_take(&out);
}

/* chain_off_rules[] (CHAIN_RULES_BEGIN/END) and nml_from_rules[] (NML_FROM_RULES_BEGIN/END) of src/pl_com.c: the rows
 * load (symbols and numbers), a save rewrites only its region with the file's own line ends, the empty sets give the
 * shipped file back byte for byte, and a file without the markers is refused */
/* The explanatory header of hit_XX.c, frame_boxXX.c and hit_dtXX.c is kept by a Save, and a second Save is byte-equal;
   a file without a header gets the fixed one. */
static void test_header_comments_kept(void)
{
    static const char *const rels[3] = {"data/hit_05.c", "data/frame_box05.c", "data/hit_dt05.c"};
    static const char *const heads[3] = {"/* Sample hit boxes */\n#include", "/* Sample frame boxes */\n",
                                         "/* Sample hit data */\n"};
    char *root = sample_root("headers"), *first[3];
    CharSourceData d = load_sample(root, 5), d2;
    CHECK(d.hit_header && !strcmp(d.hit_header, " Sample hit boxes "));
    CHECK(d.frame_box_header && !strcmp(d.frame_box_header, " Sample frame boxes "));
    CHECK(d.hit_dt_header && !strcmp(d.hit_dt_header, " Sample hit data "));
    free(c_data_save_hit_c(root, &d));
    free(c_data_save_frame_box_c(root, &d));
    free(c_data_save_hit_dt_c(root, &d));
    for (int i = 0; i < 3; i++) {
        char *p = util_path_join(root, rels[i]);
        first[i] = util_read_text(p);
        CHECK(first[i] != NULL && util_startswith(first[i], heads[i]));
        CHECK(first[i] != NULL && strstr(first[i], "Edited by Move Property Editor") == NULL);
        free(p);
    }
    d2 = load_sample(root, 5);
    free(c_data_save_hit_c(root, &d2));
    free(c_data_save_frame_box_c(root, &d2));
    free(c_data_save_hit_dt_c(root, &d2));
    for (int i = 0; i < 3; i++) {
        char *p = util_path_join(root, rels[i]);
        char *second = util_read_text(p);
        CHECK(first[i] && second && !strcmp(first[i], second));
        free(second);
        free(first[i]);
        free(p);
    }
    c_data_free(&d2);
    /* no header kept (the loader found none): the fixed one */
    free(d.hit_header);
    d.hit_header = NULL;
    free(c_data_save_hit_c(root, &d));
    {
        char *p = util_path_join(root, rels[0]), *text = util_read_text(p);
        CHECK(text && util_startswith(text, "/* ") && strstr(text, "(character 05): the boxes (HIT_BOX, 8 bytes).\n"
                                                                    "   Edited by Move Property Editor") != NULL);
        free(text);
        free(p);
    }
    c_data_free(&d);
    free(root);
}

/* a hit-rule note is kept whole: 300 characters on the first row of each table come back from parse and save */
static void test_hit_rule_notes_whole(void)
{
    char long_note[301];
    StrBuf src;
    char *root = tmp_dir("hit_rule_notes"), *text;
    BounceVec br = {0}, br2 = {0};
    memset(long_note, 'n', 300);
    long_note[0] = 'A';
    long_note[299] = 'Z';
    long_note[300] = '\0';
    sb_init(&src);
    sb_printf(&src,
              "int x;\nstatic const BOUNCE_RULE bounce_rules[] = {\n/* BOUNCE_RULES_BEGIN */\n/* BOUNCE_RULES_END */\n};\n"
              "/* AIR_HIT_RULES_BEGIN */\n\t{ PL_RYU            , 0x04, 2, 2, 0xff, 0xff },\t/* %s */\n\t/* AIR_HIT_RULES_END */\n"
              "/* GROUND_HIT_RULES_BEGIN */\n\t{ PL_RYU            , 0x04, 2, 1, 0xff, 0xff },\t/* G%s */\n"
              "\t/* GROUND_HIT_RULES_END */\n",
              long_note, long_note);
    write_file(root, "src/pl_bounce.c", src.s);
    c_data_parse_bounce_rules(root, &br);
    CHECK_INT_EQ(br.n, 1);
    if (br.n == 1) {
        CHECK(br.v[0].air_note != NULL && strlen(br.v[0].air_note) == 300);
        CHECK(br.v[0].ground_note != NULL && strlen(br.v[0].ground_note) == 301);
        CHECK(c_data_save_bounce_rules(root, br.v, br.n));
        text = spliced(root, "src/pl_bounce.c"); /* the rows may be in row files */
        CHECK(text != NULL && strstr(text, long_note) != NULL && strstr(text, "G") != NULL);
        c_data_parse_bounce_rules(root, &br2);
        CHECK_INT_EQ(br2.n, 1);
        if (br2.n == 1) {
            CHECK_STR_EQ(br2.v[0].air_note, long_note);
            CHECK(br2.v[0].ground_note && br2.v[0].ground_note[0] == 'G' && strlen(br2.v[0].ground_note) == 301);
        }
        free(text);
    }
    c_data_bounce_rules_free(&br);
    c_data_bounce_rules_free(&br2);
    sb_free(&src);
    free(root);
}

/* The text of a comment with every backslash form that a regex template would take for an escape: \q \n \2 \0, a
   doubled one, and a group reference. Each writer of a marked region saves it as typed, and nothing else of the file
   moves: what comes before the region and after it is byte-equal, and the table reads back with the same text. */
#define TRICKY_COMMENT "a\\q \\n \\2 \\0 \\\\ \\g<1> z"

/* the file's text with its line ends folded, its start and its end checked against what the sample held around the
   region, and the text between them returned (malloc'ed) */
static char *between(const char *root, const char *rel, const char *start, const char *end)
{
    char *text = spliced(root, rel), *mid = NULL;
    size_t ls = strlen(start), le = strlen(end), n = text ? strlen(text) : 0;
    bool whole = text && n >= ls + le && util_startswith(text, start) && util_endswith(text, end);
    CHECK(whole);
    if (whole) mid = util_xstrndup(text + ls, n - ls - le);
    free(text);
    return mid;
}

static void test_comment_backslashes(void)
{
    static const char *const com =
        "int x;\n/* CANCEL_RULES_BEGIN */\n/* CANCEL_RULES_END */\nint y;\n"
        "/* REVERSE_BEAT_BEGIN */\n/* REVERSE_BEAT_END */\nint z;\n";
    static const char *const bounce =
        "int x;\nstatic const BOUNCE_RULE bounce_rules[] = {\n/* BOUNCE_RULES_BEGIN */\n/* BOUNCE_RULES_END */\n};\n"
        "/* AIR_HIT_RULES_BEGIN */\n/* AIR_HIT_RULES_END */\n"
        "/* GROUND_HIT_RULES_BEGIN */\n/* GROUND_HIT_RULES_END */\nint y;\n";
    char *root = tmp_dir("comment_backslashes"), *mid;

    write_file(root, "src/pl_com.c", com);
    {
        CancelRule r = {0x27, 1, 5, 0x06, util_xstrdup(TRICKY_COMMENT), 0};
        CancelVec back = {0};
        CHECK(c_data_save_cancel_rules(root, &r, 1));
        mid = between(root, "src/pl_com.c", "int x;\n/* CANCEL_RULES_BEGIN */\n",
                      "\t/* CANCEL_RULES_END */\nint y;\n/* REVERSE_BEAT_BEGIN */\n/* REVERSE_BEAT_END */\nint z;\n");
        CHECK_STR_EQ(mid, "\t{ PL_KEN            , 1, 5             , 0x06 },\t/* " TRICKY_COMMENT " */\n");
        free(mid);
        c_data_parse_cancel_rules(root, &back);
        CHECK_INT_EQ(back.n, 1);
        if (back.n == 1) CHECK_STR_EQ(back.v[0].comment, TRICKY_COMMENT);
        c_data_cancel_rules_free(&back);
        free(r.comment);
    }
    {
        RbeatRule r = {0x27, 50, util_xstrdup(TRICKY_COMMENT)};
        RbeatVec back = {0};
        CHECK(c_data_save_rbeat_rules(root, &r, 1));
        mid = between(root, "src/pl_com.c",
                      "int x;\n/* CANCEL_RULES_BEGIN */\n\t{ PL_KEN            , 1, 5             , 0x06 },\t/* " TRICKY_COMMENT
                      " */\n\t/* CANCEL_RULES_END */\nint y;\n/* REVERSE_BEAT_BEGIN */\n",
                      "\t/* REVERSE_BEAT_END */\nint z;\n");
        CHECK_STR_EQ(mid, "\t{ PL_KEN            , 50 },\t/* " TRICKY_COMMENT " */\n");
        free(mid);
        c_data_parse_rbeat_rules(root, &back);
        CHECK_INT_EQ(back.n, 1);
        if (back.n == 1) CHECK_STR_EQ(back.v[0].comment, TRICKY_COMMENT);
        c_data_rbeat_rules_free(&back);
        free(r.comment);
    }
    write_file(root, "src/pl_bounce.c", bounce);
    {
        BounceRule r;
        BounceVec back = {0};
        memset(&r, 0, sizeof r);
        r.pl_type = 0x27;
        r.atck_no = 0x30;
        r.need_air = 1;
        r.prop = 1;
        r.comment = util_xstrdup(TRICKY_COMMENT);
        r.air[0] = (BounceAir){1, 2, 0, 0, 0};
        r.air[1] = r.air[0];
        r.air_note = util_xstrdup(TRICKY_COMMENT " air");
        r.ground[0] = (BounceAir){1, 1, 0, 0, 0};
        r.ground[1] = r.ground[0];
        r.ground_note = util_xstrdup(TRICKY_COMMENT " ground");
        CHECK(c_data_save_bounce_rules(root, &r, 1));
        c_data_parse_bounce_rules(root, &back);
        CHECK_INT_EQ(back.n, 1);
        if (back.n == 1) {
            CHECK_STR_EQ(back.v[0].comment, TRICKY_COMMENT);
            CHECK_STR_EQ(back.v[0].air_note, TRICKY_COMMENT " air");
            CHECK_STR_EQ(back.v[0].ground_note, TRICKY_COMMENT " ground");
        }
        mid = between(root, "src/pl_bounce.c", "int x;\nstatic const BOUNCE_RULE bounce_rules[] = {\n/* BOUNCE_RULES_BEGIN */\n\t{ ",
                      "\t/* GROUND_HIT_RULES_END */\nint y;\n");
        if (mid) {
            const char *hit = strstr(mid, "\n/* AIR_HIT_RULES_BEGIN */\n");
            CHECK(hit != NULL);
            /* the declaration, the two regions, and nothing else: each comment once, whole */
            CHECK(strstr(mid, ",\t/* " TRICKY_COMMENT " */\n\t/* BOUNCE_RULES_END */\n};\n") != NULL);
            CHECK(strstr(mid, ",\t/* " TRICKY_COMMENT " air */\n\t/* AIR_HIT_RULES_END */\n") != NULL);
            CHECK(strstr(mid, ",\t/* " TRICKY_COMMENT " ground */\n") != NULL);
        }
        free(mid);
        c_data_bounce_rules_free(&back);
        c_data_bounce_rule_free_text(&r);
    }
    /* the line-end rule: both files were LF and are still LF (no carriage return came in), a CRLF file stays CRLF, and
       a file that is new is LF */
    for (int k = 0; k < 2; k++) {
        char *path = util_path_join(root, k ? "src/pl_bounce.c" : "src/pl_com.c");
        size_t len = 0;
        unsigned char *b = util_read_bytes(path, &len);
        CHECK(b != NULL && memchr(b, '\r', len) == NULL);
        free(b);
        free(path);
    }
    {
        char *crlf = util_path_join(root, "like_crlf.txt"), *fresh = util_path_join(root, "like_fresh.txt");
        size_t len = 0;
        unsigned char *b;
        remove(fresh);
        CHECK(util_write_bytes(crlf, "a\r\nb\r\n", 6));
        CHECK(util_write_text_like(crlf, crlf, "x\ny\n"));
        CHECK(file_equals(crlf, "x\r\ny\r\n"));
        CHECK(util_write_text_like(crlf, fresh, "x\ny\n")); /* the model is another file: its line ends */
        CHECK(file_equals(fresh, "x\r\ny\r\n"));
        remove(fresh);
        CHECK(util_write_text_like(fresh, fresh, "x\ny\n"));
        b = util_read_bytes(fresh, &len);
        CHECK(b != NULL && len == 4 && memchr(b, '\r', len) == NULL);
        free(b);
        free(crlf);
        free(fresh);
    }
    free(root);
}

/* a comment with a comment end, a control character or a byte above 0x7f is refused by every saver, which writes
   nothing: the source stays as it was */
static bool text_is(const char *root, const char *rel, const char *want)
{
    char *text = spliced(root, rel);
    bool same = text && !strcmp(text, want);
    free(text);
    return same;
}

static void test_comment_refused(void)
{
    static const char *const com =
        "int x;\n/* CANCEL_RULES_BEGIN */\n/* CANCEL_RULES_END */\n/* REVERSE_BEAT_BEGIN */\n/* REVERSE_BEAT_END */\n"
        "/* CHAIN_RULES_BEGIN */\n/* CHAIN_RULES_END */\n/* NML_FROM_RULES_BEGIN */\n/* NML_FROM_RULES_END */\n";
    static const char *const bounce =
        "int x;\nstatic const BOUNCE_RULE bounce_rules[] = {\n/* BOUNCE_RULES_BEGIN */\n/* BOUNCE_RULES_END */\n};\n"
        "/* AIR_HIT_RULES_BEGIN */\n/* AIR_HIT_RULES_END */\n"
        "/* GROUND_HIT_RULES_BEGIN */\n/* GROUND_HIT_RULES_END */\n";
    static const char *const pds =
        "/* PDS_RULES_BEGIN */\n/* PDS_RULES_END */\n/* PDS_OPTS_BEGIN */\n/* PDS_OPTS_END */\n"
        "/* PDS_INSTALLS_BEGIN */\n/* PDS_INSTALLS_END */\n";
    static const char *const end_of_comment = "ends */ here", *const control = "two\nlines", *const not_ascii = "caf\xc3\xa9";
    char *root = tmp_dir("comment_refused");

    CHECK(c_data_comment_problem(NULL) == NULL);
    CHECK(c_data_comment_problem("") == NULL);
    CHECK(c_data_comment_problem("a \\ b * / c \\q") == NULL); /* a backslash and a star are fine */
    CHECK(c_data_comment_problem(end_of_comment) != NULL);
    CHECK(c_data_comment_problem(control) != NULL);
    CHECK(c_data_comment_problem("tab\there") != NULL);
    CHECK(c_data_comment_problem(not_ascii) != NULL);

    write_file(root, "src/pl_com.c", com);
    write_file(root, "src/pl_bounce.c", bounce);
    write_file(root, "src/pl_pds.c", pds);
    {
        CancelRule r = {0x27, 1, 5, 0x06, util_xstrdup(end_of_comment), 0};
        DIES(c_data_save_cancel_rules(root, &r, 1));
        free(r.comment);
        CHECK(text_is(root, "src/pl_com.c", com));
    }
    {
        RbeatRule r = {0x27, 50, util_xstrdup(control)};
        DIES(c_data_save_rbeat_rules(root, &r, 1));
        free(r.comment);
        CHECK(text_is(root, "src/pl_com.c", com));
    }
    {
        ChainOffRule r = {0x27, util_xstrdup(not_ascii)};
        DIES(c_data_save_chain_off_rules(root, &r, 1));
        free(r.comment);
        CHECK(text_is(root, "src/pl_com.c", com));
    }
    {
        NmlFromRule r = {0x27, 17, NML_CANCELS_DIR_ANY, 0x12, util_xstrdup(end_of_comment)};
        DIES(c_data_save_nml_from_rules(root, &r, 1));
        free(r.comment);
        CHECK(text_is(root, "src/pl_com.c", com));
    }
    {
        BounceRule r;
        memset(&r, 0, sizeof r);
        r.pl_type = 0x27;
        r.atck_no = 0x30;
        r.prop = 1;
        r.comment = util_xstrdup(not_ascii);
        DIES(c_data_save_bounce_rules(root, &r, 1));
        CHECK(text_is(root, "src/pl_bounce.c", bounce));
        free(r.comment);
        r.comment = util_xstrdup("fine");
        r.air[0] = (BounceAir){1, 2, 0, 0, 0};
        r.air[1] = r.air[0];
        r.air_note = util_xstrdup(end_of_comment); /* a hit rule's note */
        DIES(c_data_save_bounce_rules(root, &r, 1));
        CHECK(text_is(root, "src/pl_bounce.c", bounce));
        c_data_bounce_rule_free_text(&r);
    }
    {
        PdsData p;
        memset(&p, 0, sizeof p);
        PdsExemptRule e = {0x27, 0x12, util_xstrdup(control)};
        VEC_PUSH(&p.exempt, e);
        DIES(c_data_save_pds(root, &p));
        CHECK(text_is(root, "src/pl_pds.c", pds));
        c_data_pds_free(&p);
    }
    {
        NmlRule r = {0x12, 17, NML_CANCELS_DIR_ANY, util_xstrdup(end_of_comment)};
        char *row = NULL;
        SrcPatchErr err;
        CHECK(!nml_cancels_format_rule(0x27, &r, &row, &err));
        CHECK(row == NULL && err.msg && strstr(err.msg, "comment") != NULL);
        src_patch_err_free(&err);
        free(r.comment);
    }
    {
        char *sroot = sample_root("comment_refused_hit_dt");
        CharSourceData d = load_sample(sroot, 5);
        char *path = util_path_join(sroot, "data/hit_dt05.c");
        size_t len = 0;
        unsigned char *before = util_read_bytes(path, &len), *after;
        size_t len2 = 0;
        free(d.hit_data.v[0].comment);
        d.hit_data.v[0].comment = util_xstrdup(end_of_comment);
        DIES(c_data_save_hit_dt_c(sroot, &d));
        after = util_read_bytes(path, &len2);
        CHECK((before == NULL && after == NULL) || (before && after && len == len2 && !memcmp(before, after, len)));
        free(before);
        free(after);
        free(path);
        c_data_free(&d);
        free(sroot);
    }
    free(root);
}

static void test_chain_and_from_rules(void)
{
    static const char *const lf =
        "int a;\n"
        "static const CHAIN_OFF_RULE chain_off_rules[] = {\n"
        "\t/* CHAIN_RULES_BEGIN */\n"
        "\t{ PL_KEN },\t/* Ken: chains off */\n"
        "\t/* CHAIN_RULES_END */\n"
        "\t{ 0xff },\n"
        "} ;\n"
        "static const NML_FROM_RULE nml_from_rules[] = {\n"
        "\t/* NML_FROM_RULES_BEGIN */\n"
        "\t{ PL_RYU, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_N | NML_DIR_B, 0x01 },\t/* Ryu 5HP from 5MP */\n"
        "\t{ 0, 17, NML_DIR_ANY, 0x12 },\n"
        "\t/* NML_FROM_RULES_END */\n"
        "\t{ 0xff, 0, 0, 0 },\n"
        "} ;\n";
    static const char *const empty_lf =
        "int a;\n"
        "static const CHAIN_OFF_RULE chain_off_rules[] = {\n"
        "\t/* CHAIN_RULES_BEGIN */\n"
        "\t/* CHAIN_RULES_END */\n"
        "\t{ 0xff },\n"
        "} ;\n"
        "static const NML_FROM_RULE nml_from_rules[] = {\n"
        "\t/* NML_FROM_RULES_BEGIN */\n"
        "\t/* NML_FROM_RULES_END */\n"
        "\t{ 0xff, 0, 0, 0 },\n"
        "} ;\n";
    char *root = tmp_dir("chain_from");
    ChainOffVec co = {0}, co2;
    NmlFromVec fr = {0}, fr2;
    char *text;

    write_file(root, "src/pl_com.c", lf);
    c_data_parse_chain_off_rules(root, &co);
    CHECK_INT_EQ(co.n, 1);
    if (co.n == 1) {
        CHECK_INT_EQ(co.v[0].pl_type, 0x27);
        CHECK_STR_EQ(co.v[0].comment, "Ken: chains off");
    }
    c_data_parse_nml_from_rules(root, &fr);
    CHECK_INT_EQ(fr.n, 2);
    if (fr.n == 2) {
        CHECK_INT_EQ(fr.v[0].pl_type, 0);
        CHECK_INT_EQ(fr.v[0].tgt, 2);
        CHECK_INT_EQ(fr.v[0].dirs, 0x05);
        CHECK_INT_EQ(fr.v[0].src, 1);
        CHECK_STR_EQ(fr.v[0].comment, "Ryu 5HP from 5MP");
        CHECK_INT_EQ(fr.v[1].tgt, 17);
        CHECK_INT_EQ(fr.v[1].dirs, 0x1f);
        CHECK_INT_EQ(fr.v[1].src, 0x12);
        CHECK_STR_EQ(fr.v[1].comment, "");
    }

    /* copies are deep and equal */
    co2 = c_data_chain_off_rules_copy(co.v, co.n);
    fr2 = c_data_nml_from_rules_copy(fr.v, fr.n);
    CHECK(co2.n == 1 && co2.v[0].comment != co.v[0].comment && !strcmp(co2.v[0].comment, co.v[0].comment));
    CHECK(fr2.n == 2 && fr2.v[0].comment != fr.v[0].comment && fr2.v[1].src == 0x12);
    c_data_chain_off_rules_free(&co2);
    c_data_nml_from_rules_free(&fr2);

    /* a save writes the rows in the shipped form; the other region and the rest stay as they were */
    CHECK(c_data_save_nml_from_rules(root, fr.v, fr.n));
    text = read_all(root, "src/pl_com.c");
    CHECK(strstr(text, "\t{ PL_RYU, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_N | NML_DIR_B, 0x01 },\t/* Ryu 5HP from 5MP */\n") != NULL);
    CHECK(strstr(text, "\t{ PL_RYU, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_ANY, 0x12 },\t/* Ryu: from limit */\n") != NULL);
    CHECK(strstr(text, "\t{ PL_KEN },\t/* Ken: chains off */\n") != NULL);
    CHECK(strchr(text, '\r') == NULL);
    free(text);
    fr2 = (NmlFromVec){0};
    c_data_parse_nml_from_rules(root, &fr2);
    CHECK(fr2.n == 2 && fr2.v[1].tgt == 17 && fr2.v[1].dirs == 0x1f && fr2.v[1].src == 0x12);
    c_data_nml_from_rules_free(&fr2);

    /* the empty sets give back the shipped (empty) file byte for byte */
    CHECK(c_data_save_chain_off_rules(root, NULL, 0));
    CHECK(c_data_save_nml_from_rules(root, NULL, 0));
    text = read_all(root, "src/pl_com.c");
    CHECK_STR_EQ(text, empty_lf);
    free(text);

    /* a CRLF file stays CRLF: a chains-off row for Ryu with the default comment */
    {
        StrBuf crlf;
        sb_init(&crlf);
        for (const char *p = empty_lf; *p; p++) {
            if (*p == '\n') sb_putc(&crlf, '\r');
            sb_putc(&crlf, *p);
        }
        write_file(root, "src/pl_com.c", crlf.s);
        ChainOffRule ryu = {0, NULL};
        CHECK(c_data_save_chain_off_rules(root, &ryu, 1));
        text = read_all(root, "src/pl_com.c");
        CHECK(strstr(text, "\t/* CHAIN_RULES_BEGIN */\r\n\t{ PL_RYU },\t/* Ryu: chains off */\r\n\t/* CHAIN_RULES_END */\r\n") != NULL);
        free(text);
        CHECK(c_data_save_chain_off_rules(root, NULL, 0));
        text = read_all(root, "src/pl_com.c");
        CHECK_STR_EQ(text, crlf.s);
        free(text);
        sb_free(&crlf);
    }

    /* no markers: nothing loads, a save is refused */
    write_file(root, "src/pl_com.c", "int nothing;\n");
    remove_row_files(root); /* the row files the earlier writes made would still have the markers */
    c_data_chain_off_rules_free(&co);
    c_data_nml_from_rules_free(&fr);
    c_data_parse_chain_off_rules(root, &co);
    c_data_parse_nml_from_rules(root, &fr);
    CHECK_INT_EQ(co.n, 0);
    CHECK_INT_EQ(fr.n, 0);
    CHECK(!c_data_save_chain_off_rules(root, NULL, 0));
    CHECK(!c_data_save_nml_from_rules(root, NULL, 0));
    free(root);
}

/* Every use of a FrameBox row, on real data: Juggernaut's jumping HP (data/char_29.c, pl29_jump_p_02) names FrameBox 87
 * on its last eight frames, one after another, and no other frame names it; count_frame_box_users names the sequence
 * once. */
static void test_frame_box_uses_on_real_data(void)
{
    CharSourceData d = load_sample(test_root(), 0x29);
    CDataBoxUses uses = c_data_frame_box_uses(&d, 87);
    CHECK_INT_EQ(uses.n, 8);
    for (size_t i = 0; i < uses.n; i++) {
        CHECK_STR_EQ(uses.v[i].name, "pl29_jump_p_02");
        CHECK_INT_EQ(uses.v[i].frame, i + 3);
        const SeqItem *it = &uses.v[i].seq->items.v[uses.v[i].item];
        CHECK(it->kind == SEQ_ITEM_FRAME && it->frame.box == 87);
    }
    if (uses.n == 8) {
        CHECK_INT_EQ(uses.v[0].seq->items.v[uses.v[0].item].frame.spr, 194);
        CHECK(uses.v[7].seq->items.v[uses.v[7].item].frame.end & 0x80); /* END_OF_DATA: the sequence's last frame */
    }
    StrList users = c_data_count_frame_box_users(&d, 87);
    CHECK_INT_EQ(users.n, 1);
    strlist_free(&users);
    VEC_FREE(&uses);

    /* the uses of a row match count_frame_box_users's sequences, each listed once there */
    uses = c_data_frame_box_uses(&d, 0);
    users = c_data_count_frame_box_users(&d, 0);
    size_t seqs = 0;
    for (size_t i = 0; i < uses.n; i++) seqs += i == 0 || uses.v[i].seq != uses.v[i - 1].seq;
    CHECK_INT_EQ(seqs, users.n);
    CHECK(uses.n >= users.n);
    strlist_free(&users);
    VEC_FREE(&uses);
    c_data_free(&d);
}

static void test_pds_tables(void)
{
    char *root = tmp_dir("pds");
    PdsData data, saved;
    write_file(root, "src/pl_pds.c",
               "typedef struct RULE {\n Uint8 pl_type;\n Uint8 atck_no;\n} RULE;\n"
               "static const RULE pds_rules[] = {\n/* PDS_RULES_BEGIN */\n{ PL_RYU, 0x12 }, /* exempt */\n/* PDS_RULES_END */\n};\n"
               "typedef struct OPT {\n Uint8 pl_type;\n Uint8 atck_no;\n Uint8 group;\n Uint8 free_uses;\n} OPT;\n"
               "static const OPT pds_move_opts[] = {\n/* PDS_OPTS_BEGIN */\n{ PL_RYU, 0x13, 255, 4 }, /* split */\n/* PDS_OPTS_END */\n};\n"
               "/* PDS_INSTALLS_BEGIN */\nPDS_INST_HAYATO_FIELD,\n/* PDS_INSTALLS_END */\n");
    /* A default row and an override both count. The whitelist alone opts out. */
    write_file(root, "src/s_pl00.c",
               "static void example( PLAYER_WORK *pl_w )\n{\n"
               "    pl_w->atck_no = 0x12 ;\n    pl_w->atck_no = 0x13 ;\n"
               "    pl_w->atck_no = 0x14 ;\n    em->recover_timer = 42 ;\n}\n");
    HitAudit *audit = hit_audit_new(root);
    char *warnings = hit_audit_pds_conflicts(audit, 0, -1);
    CHECK(!strstr(warnings, "0x12"));
    CHECK(strstr(warnings, "0x13") && strstr(warnings, "0x14"));
    free(warnings);
    hit_audit_free(audit);
    c_data_parse_pds(root, &data);
    CHECK_INT_EQ(data.exempt.n, 1);
    CHECK_INT_EQ(data.opts.n, 1);
    CHECK_INT_EQ(data.installs.n, 1);
    if (data.exempt.n && data.opts.n && data.installs.n) {
        CHECK_INT_EQ(data.exempt.v[0].atck_no, 0x12);
        CHECK_INT_EQ(data.opts.v[0].group, 255);
        CHECK_INT_EQ(data.opts.v[0].free_uses, 4);
        CHECK_INT_EQ(data.installs.v[0].id, 1);
        data.opts.v[0].free_uses = 0;
        data.installs.v[0].id = 9;
        CHECK(c_data_save_pds(root, &data));
        c_data_parse_pds(root, &saved);
        CHECK(c_data_pds_equal(&data, &saved));
        c_data_pds_free(&saved);
    }
    c_data_pds_free(&data);
    CHECK(c_data_save_pds(root, &(PdsData){0}));
    c_data_parse_pds(root, &saved);
    CHECK(!saved.opts.n && !saved.exempt.n && !saved.installs.n);
    c_data_pds_free(&saved);
    free(root);
}

void suite_c_data(void)
{
    test_pds_tables();
    test_frame_box_uses_on_real_data();
    test_eval_and_ints();
    test_text_helpers();
    test_fmt_helpers();
    test_pl_def_h();
    test_load_sample();
    test_reader_errors();
    test_to_bytes_and_compile();
    test_editing_helpers();
    test_code_tables_and_savers();
    test_header_comments_kept();
    test_hit_rule_notes_whole();
    test_comment_backslashes();
    test_comment_refused();
    test_chain_and_from_rules();
    test_snapshot_copy_helpers();
    test_all_59_characters_parse_and_compile();
    test_c_serializer_roundtrip();
    test_pl_dat_patch_and_grow();
}
