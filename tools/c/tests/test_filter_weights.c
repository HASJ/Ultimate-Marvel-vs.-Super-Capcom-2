/* Tests of filter_weights.c. The expected values are in filter_weights_cases.inc, which handoff/py/fw_cases.py writes from the
 * real ports/port/tools/gen_filter_weights.py (deleted after bd9d7e3):
 *   - fmt_f on floats that take each branch (".0" added or not, exponent, inf, nan, -0.0) and int_bits_to_float on ints that
 *     give zeros, normals, subnormals, infinities and NaNs;
 *   - parse_artcnn and parse_nnedi3 on small shaders made by a generator that this file repeats: the packed tables, the
 *     layers, cells of the packing, the header text, and the verify lines, with weights changed so the double_x error is not
 *     zero;
 *   - error paths on mutated copies of those shaders, each with the Python's exception text;
 *   - read_text's newline translation.
 * No test reads handoff/ or ports/build-deps/. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "filter_weights.h"
#include "test.h"
#include "util.h"

void suite_filter_weights(void);

#include "filter_weights_cases.inc"

static uint64_t dbl_bits(double x)
{
    uint64_t u;
    memcpy(&u, &x, sizeof u);
    return u;
}

static double bits_dbl(uint64_t u)
{
    double x;
    memcpy(&x, &u, sizeof x);
    return x;
}

/* ---- the generators of fw_cases.py ---- */

static void gen_num(StrBuf *sb, int li, int og, int ig, int k, int idx)
{
    int v = ((li * 7 + og * 5 + ig * 3 + k * 11 + idx * 13) % 199) - 99;
    int form = (li + og + ig + k + idx) % 4;
    if (form == 0) sb_printf(sb, "%de-2", v);
    else if (form == 1) sb_printf(sb, "%d.5", v);
    else if (form == 2) sb_printf(sb, v >= 0 ? ".%d" : "-.%d", v >= 0 ? v : -v);
    else sb_printf(sb, "%d.", v);
}

static void gen_vals(StrBuf *sb, int li, int og, int ig, int k, int n)
{
    for (int c = 0; c < n; c++) {
        if (c) sb_puts(sb, ", ");
        gen_num(sb, li, og, ig, k, c);
    }
}

static char *gen_artcnn(void)
{
    static const char *const names[7] = {"Conv2D", "Conv2D-1-ReLU", "Conv2D-2-ReLU", "Conv2D-3-ReLU", "Conv2D-4-ReLU", "Conv2D-5",
                                         "Conv2D-6"};
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "// generated ArtCNN\n\n");
    for (int li = 0; li < 7; li++) {
        int nog = li == 6 ? 1 : 4;
        sb_printf(&sb, "//!DESC ArtCNN C4F16 (%s)\n", names[li]);
        for (int og = 0; og < nog; og++) {
            sb_printf(&sb, "    V4 result%d = V4(", og);
            gen_vals(&sb, li, og, 9, 0, 4);
            sb_puts(&sb, ");\n");
        }
        for (int og = 0; og < nog; og++) {
            if (li == 0) {
                for (int ky = 0; ky < 3; ky++)
                    for (int kx = 0; kx < 3; kx++) {
                        sb_printf(&sb, "    result%d += V4(", og);
                        gen_vals(&sb, li, og, 0, ky * 3 + kx, 4);
                        sb_printf(&sb, ") * inp_0_%d_%d;\n", kx, ky);
                    }
            } else {
                for (int ig = 0; ig < 4; ig++)
                    for (int ky = 0; ky < 3; ky++)
                        for (int kx = 0; kx < 3; kx++) {
                            sb_printf(&sb, "    result%d += M4(", og);
                            gen_vals(&sb, li, og, ig, ky * 3 + kx, 16);
                            sb_printf(&sb, ") * inp_%d_%d_%d;\n", ig, kx, ky);
                        }
            }
        }
        if (1 <= li && li <= 4) sb_puts(&sb, "    imageStore(out_image, base, max(result0, V4(0.0)));\n");
    }
    sb_puts(&sb, "//!DESC ArtCNN C4F16 (Depth-To-Space)\n");
    return sb_take(&sb);
}

static int64_t gen_bits(int n, int part, int i, int c)
{
    int64_t m = (n * 131 + part * 71 + i * 17 + c * 7) % 997;
    int64_t b = 953267991 + m * 5654;
    if ((n + part + i + c) % 3 == 0) b -= 2147483648LL;
    return b;
}

static char *gen_nnedi3(int64_t bump)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "// generated NNEDI3\n\n");
    for (int pass = 0; pass < 2; pass++) {
        int64_t add = pass == 1 ? bump : 0;
        sb_printf(&sb, "//!DESC NNEDI3 (%s, nns32, win8x4)\n", pass == 0 ? "double_y" : "double_x");
        for (int i = 0; i < 8; i++)
            for (int j = 0; j < 4; j++) {
                int dx = pass == 0 ? i - 3 : j - 1, dy = pass == 0 ? j - 1 : i - 3;
                sb_printf(&sb, "samples[%d][%d] = HOOKED_texOff(vec2(%d.0, %d.0)).x;\n", i, j, dx, dy);
            }
        for (int n = 0; n < 32; n++) {
            sb_puts(&sb, "sum1=");
            for (int i = 0; i < 8; i++)
                sb_printf(&sb, "%sW(%d,%lld,%lld,%lld,%lld)", i ? "+" : "", i, (long long)(gen_bits(n, 0, i, 0) + add),
                          (long long)gen_bits(n, 0, i, 1), (long long)gen_bits(n, 0, i, 2), (long long)gen_bits(n, 0, i, 3));
            sb_puts(&sb, ";sum2=");
            for (int i = 0; i < 8; i++)
                sb_printf(&sb, "%sW(%d,%lld,%lld,%lld,%lld)", i ? "+" : "", i, (long long)gen_bits(n, 1, i, 0),
                          (long long)gen_bits(n, 1, i, 1), (long long)gen_bits(n, 1, i, 2), (long long)gen_bits(n, 1, i, 3));
            sb_printf(&sb, ";WS(%lld,%lld);\n", (long long)gen_bits(n, 2, 0, 0), (long long)gen_bits(n, 2, 1, 0));
        }
        sb_puts(&sb, "\n");
    }
    sb_puts(&sb, "//!DESC NNEDI3 (combine_y, nns32, win8x4)\n");
    return sb_take(&sb);
}

/* Run a verify function's printing into a scratch file and return what it printed. */
static char *read_back(FILE *f, const char *path)
{
    size_t len;
    unsigned char *b;
    fclose(f);
    b = util_read_bytes(path, &len);
    return b ? (char *)b : util_xstrdup("");
}

static void test_fmt_and_bits(void)
{
    for (size_t i = 0; i < sizeof fw_fmt_cases / sizeof fw_fmt_cases[0]; i++) {
        char *s = filter_weights_fmt_f(bits_dbl(fw_fmt_cases[i].bits));
        CHECK_STR_EQ(s, fw_fmt_cases[i].text);
        free(s);
    }
    for (size_t i = 0; i < sizeof fw_int_cases / sizeof fw_int_cases[0]; i++)
        CHECK(dbl_bits(filter_weights_int_bits_to_float(fw_int_cases[i].i)) == fw_int_cases[i].bits);
}

static void test_read_text(void)
{
    char *path = util_path_join(test_tmp(), "fw_read.txt");
    char *err = NULL, *text;
    CHECK(util_write_bytes(path, FW_READ_RAW, sizeof FW_READ_RAW - 1));
    text = filter_weights_read_text(path, &err);
    CHECK(text && !strcmp(text, FW_READ_TEXT));
    free(text);
    CHECK(util_write_bytes(path, "a\xff", 2));
    CHECK(filter_weights_read_text(path, &err) == NULL);
    CHECK(err && !strncmp(err, "UnicodeDecodeError", 18));
    free(err);
    free(path);
}

static void test_artcnn(FilterWeightsArtcnn *a, const char *art_text)
{
    char *err = NULL;
    const FilterWeightsArtLayer *L1;
    CHECK(filter_weights_parse_artcnn_text(art_text, "<path>", a, &err));
    CHECK(util_fnv1a64(a->tex, sizeof a->tex) == FW_ART_TEX_HASH);
    for (int li = 0; li < 7; li++) {
        CHECK_INT_EQ(a->layers[li].nbias, fw_art_layers[li].nbias);
        CHECK_INT_EQ(a->layers[li].nw, fw_art_layers[li].nw);
        CHECK_INT_EQ(a->layers[li].relu, fw_art_layers[li].relu);
    }
    /* layer 1, og 2, ig 3, kx 1, ky 2: the weights */
    L1 = &a->layers[1];
    for (int v = 0; v < 16; v++) CHECK(dbl_bits(L1->w[2][3][1][2][v]) == fw_art_m4_2_3_1_2[v]);
    free(err);
}

static void test_verify(const FilterWeightsArtcnn *a)
{
    char *path = util_path_join(test_tmp(), "fw_verify.txt");
    char *err = NULL, *got;
    FILE *f = fopen(path, "wb");
    bool ok = filter_weights_verify_artcnn(a, f, NULL, &err);
    got = read_back(f, path);
    CHECK(ok == (FW_ART_VERIFY_ERR[0] == '\0'));
    CHECK_STR_EQ(got, FW_ART_VERIFY_OUT);
    free(got);

    for (size_t i = 0; i < sizeof fw_nn_verify / sizeof fw_nn_verify[0]; i++) {
        FilterWeightsNnedi3 *n = util_xmalloc(sizeof *n);
        char *text = gen_nnedi3(fw_nn_verify[i].bump);
        err = NULL;
        CHECK(filter_weights_parse_nnedi3_text(text, n, &err));
        f = fopen(path, "wb");
        ok = filter_weights_verify_nnedi3(n, f, NULL, NULL, &err);
        got = read_back(f, path);
        CHECK_STR_EQ(got, fw_nn_verify[i].out);
        CHECK(ok == (fw_nn_verify[i].err[0] == '\0'));
        if (!ok) CHECK_STR_EQ(err, fw_nn_verify[i].err);
        free(got);
        free(text);
        free(n);
    }

    /* math.exp's OverflowError inside eval_nnedi3 */
    {
        FilterWeightsNnedi3 *n = util_xmalloc(sizeof *n);
        char *base = gen_nnedi3(0);
        char *text;
        CHECK_INT_EQ(util_count(base, FW_OVF_OLD), 1);
        text = util_replace(base, FW_OVF_OLD, FW_OVF_NEW);
        err = NULL;
        CHECK(filter_weights_parse_nnedi3_text(text, n, &err));
        f = fopen(path, "wb");
        ok = filter_weights_verify_nnedi3(n, f, NULL, NULL, &err);
        got = read_back(f, path);
        CHECK(!ok);
        CHECK_STR_EQ(got, FW_OVF_OUT);
        if (!ok) CHECK_STR_EQ(err, FW_OVF_ERR);
        free(err);
        free(got);
        free(text);
        free(base);
        free(n);
    }
    free(path);
}

/* The Python's first line, which FW_HEADER_LEN and FW_HEADER_HASH were taken with, and the program's own: the header is the
 * Python's with only that line changed. Returns the text with the Python's line back in place, or NULL when s does not start
 * with the program's line. */
#define FW_LINE1_PY "/* Auto-generated by ports/port/tools/gen_filter_weights.py -- DO NOT EDIT */\n"
#define FW_LINE1_C "/* Auto-generated by tools/c/build/gen_filter_weights -- DO NOT EDIT */\n"
static char *as_python_header(const char *s, size_t len)
{
    size_t c = strlen(FW_LINE1_C), p = strlen(FW_LINE1_PY);
    char *out;
    if (len < c || memcmp(s, FW_LINE1_C, c) != 0) return NULL;
    out = util_xmalloc(len - c + p + 1);
    memcpy(out, FW_LINE1_PY, p);
    memcpy(out + p, s + c, len - c);
    out[len - c + p] = '\0';
    return out;
}

static void test_nnedi3_and_header(const FilterWeightsArtcnn *a)
{
    FilterWeightsNnedi3 *n = util_xmalloc(sizeof *n);
    char *text = gen_nnedi3(0);
    char *err = NULL, *hdr, *py, *path;
    size_t len;
    unsigned char *bytes;
    CHECK(filter_weights_parse_nnedi3_text(text, n, &err));
    CHECK(util_fnv1a64(n->tex, sizeof n->tex) == FW_NN0_TEX_HASH);
    for (int c = 0; c < 4; c++) {
        CHECK(dbl_bits(n->ny[0].b[c]) == fw_nn0_b0[c]);
    }
    CHECK(n->off_x[7][3][0] == fw_nn0_offx_7_3[0] && n->off_x[7][3][1] == fw_nn0_offx_7_3[1]);

    hdr = filter_weights_header_text(a, n);
    py = as_python_header(hdr, strlen(hdr));
    CHECK(py != NULL);
    CHECK_INT_EQ(py ? strlen(py) : 0, FW_HEADER_LEN);
    CHECK(py && util_fnv1a64(py, strlen(py)) == FW_HEADER_HASH);
    free(py);
    free(hdr);
    path = util_path_join(test_tmp(), "fw_header.h");
    CHECK(filter_weights_write_header(a, n, path, NULL, &err));
    bytes = util_read_bytes(path, &len);
    py = bytes ? as_python_header((const char *)bytes, len) : NULL;
    CHECK(py && strlen(py) == FW_HEADER_LEN && util_fnv1a64(py, strlen(py)) == FW_HEADER_HASH);
    free(py);
    free(bytes);
    free(path);
    free(text);
    free(n);
}

static void test_mutations(const char *art_text)
{
    char *nn_text = gen_nnedi3(0);
    FilterWeightsArtcnn *a = util_xmalloc(sizeof *a);
    FilterWeightsNnedi3 *n = util_xmalloc(sizeof *n);
    for (size_t i = 0; i < sizeof fw_muts / sizeof fw_muts[0]; i++) {
        const char *base = fw_muts[i].nn ? nn_text : art_text;
        char *text, *err = NULL;
        bool ok;
        CHECK_INT_EQ(util_count(base, fw_muts[i].old_s), 1);
        text = util_replace(base, fw_muts[i].old_s, fw_muts[i].new_s);
        ok = fw_muts[i].nn ? filter_weights_parse_nnedi3_text(text, n, &err) : filter_weights_parse_artcnn_text(text, "<path>", a, &err);
        if (fw_muts[i].err[0]) {
            CHECK(!ok);
            if (!ok) CHECK_STR_EQ(err, fw_muts[i].err);
        } else {
            CHECK(ok);
            if (ok) CHECK(util_fnv1a64(fw_muts[i].nn ? (const void *)n->tex : (const void *)a->tex,
                                       fw_muts[i].nn ? sizeof n->tex : sizeof a->tex) == fw_muts[i].tex_hash);
        }
        free(err);
        free(text);
    }
    free(a);
    free(n);
    free(nn_text);
}

void suite_filter_weights(void)
{
    FilterWeightsArtcnn *a = util_xmalloc(sizeof *a);
    char *art_text = gen_artcnn();
    test_fmt_and_bits();
    test_read_text();
    test_artcnn(a, art_text);
    test_verify(a);
    test_nnedi3_and_header(a);
    test_mutations(art_text);
    free(art_text);
    free(a);
}
