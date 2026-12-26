/* Roster-wide replay regression. preview_roster_baseline.inc holds the frozen
 * successful traces: the original 1248 signatures (including 17 Abyss
 * entries) and every playable-roster trace captured since, appended as its
 * row was accepted (1959 entries when the move inventory closed).
 * New successful traces are allowed; old ones must
 * retain the same ordered spans, durations, animation rows and sprite fields.
 * A trace hashes a frame's fields as the data files hold them, so a file that writes a byte another way (B2 wrote the
 * frame type 0x80 as -128 in 51 characters' data) changes the hash and its rows are captured again; the check is that
 * the capture with the type masked to 8 bits is the same on the old and the new files.
 * Each row also holds the move's label, its total ticks and its span count. They are not compared (the hash is); they
 * are what a failure prints to say what moved ("total 41 -> 43, spans 5 -> 6").
 * Capture mode is a standalone audit executable, never used by the tests. It prints the rows of the baseline in this
 * form, for every move the predictor models, and has no CMake target. From the repository root, with
 * C:\msys64\mingw32\bin first on the PATH and tools/c/build built:
 *   gcc -std=c11 -O2 -mfpmath=sse -msse2 -D__USE_MINGW_ANSI_STDIO=1 -DPREVIEW_ROSTER_CAPTURE -DPCRE2_STATIC
 *       -DPCRE2_CODE_UNIT_WIDTH=8 -DMVC2_REPO_ROOT=\"<repo root>\" -DMVC2_TEST_TMP=\"<scratch folder>\" -Itools/c/lib
 *       -Itools/c/tests -Iports/port/training tools/c/tests/test_preview_roster.c tools/c/build/libmvc2tools.a
 *       C:/msys64/mingw32/lib/libpcre2-8.a C:/msys64/mingw32/lib/libz.a -lbcrypt -lgdiplus -lwinhttp -lws2_32
 *       -o <scratch folder>/roster_capture.exe
 * then `roster_capture.exe <repo root>`: it walks every character, a run of minutes. */
#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "test.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t hash_byte(uint64_t h, unsigned char v)
{
    return (h ^ v) * UINT64_C(1099511628211);
}

static uint64_t hash_num(uint64_t h, uint64_t v)
{
    for (int i = 0; i < 8; i++, v >>= 8) h = hash_byte(h, (unsigned char)v);
    return h;
}

static uint64_t hash_text(uint64_t h, const char *s)
{
    if (s) while (*s) h = hash_byte(h, (unsigned char)*s++);
    return hash_byte(h, 0);
}

static uint64_t move_key(const EdMove *m)
{
    uint64_t h = UINT64_C(14695981039346656037);
    h = hash_text(h, m->move_id);
    h = hash_text(h, m->category);
    h = hash_text(h, m->label);
    h = hash_text(h, m->input);
    return hash_text(h, m->form);
}

static uint64_t trace_key(const MovePreview *p)
{
    uint64_t h = UINT64_C(14695981039346656037);
    h = hash_num(h, p->total);
    h = hash_num(h, p->separate_flash);
    h = hash_num(h, p->forward);
    for (size_t i = 0; i < p->spans.n; i++) {
        const MovePreviewSpan *s = &p->spans.v[i];
        const CGFrame *f = &s->frame;
        const int64_t fields[] = {s->group, s->anim, s->row, s->first_tick, s->duration,
            f->prm, f->ftype, f->ctr, f->end, f->spr, f->prio, f->shadow, f->atck,
            f->flag1, f->se, f->zoom, f->unk, f->flag2, f->rival, f->box, f->is_ef};
        for (size_t j = 0; j < sizeof fields / sizeof *fields; j++) h = hash_num(h, (uint64_t)fields[j]);
    }
    return h;
}

#ifdef PREVIEW_ROSTER_CAPTURE
/* A string as a C literal: a quote, a backslash and any byte outside 0x20..0x7e escaped (octal, three digits) */
static void put_c_string(const char *s)
{
    putchar('"');
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c < 0x20 || c > 0x7e) printf("\\%03o", c);
        else putchar(c);
    }
    putchar('"');
}
#else
typedef struct { int cid; uint64_t key, trace; const char *label; int total, spans; } Baseline;
static const Baseline baseline[] = {
#include "preview_roster_baseline.inc"
};

static bool valid_spans(const MovePreview *p, const FdPlDatCharData *data)
{
    int64_t tick = 0;
    if (!p->spans.n || p->total <= 0) return false;
    for (size_t i = 0; i < p->spans.n; i++) {
        const MovePreviewSpan *s = &p->spans.v[i];
        if (s->first_tick != tick || s->duration <= 0 || s->row < 0 ||
            (size_t)s->row >= data->rows.n || move_preview_at(p, tick) != s ||
            move_preview_at(p, tick + s->duration - 1) != s) return false;
        if (i && s->row == p->spans.v[i-1].row && s->group == p->spans.v[i-1].group &&
            s->anim == p->spans.v[i-1].anim) return false;
        tick += s->duration;
    }
    return tick == p->total && !move_preview_at(p, tick);
}

/* What a baseline row that no longer holds says, on stderr: the character, the move's label and id, and what moved. */
static void report_changed(int cid, const EdMove *m, const Baseline *b, MovePreviewStatus status, const MovePreview *p,
                           const char *reason, bool duplicate)
{
    if (duplicate)
        fprintf(stderr, "preview baseline changed: %02x %s (%s): the row is found twice\n", cid, m->label, m->move_id);
    else if (status != MOVE_PREVIEW_MODELED)
        fprintf(stderr, "preview baseline changed: %02x %s (%s): no longer modeled (total %d, spans %d before): %s\n", cid,
                m->label, m->move_id, b->total, b->spans, reason ? reason : "no reason");
    else if (p->total != b->total || (int)p->spans.n != b->spans)
        fprintf(stderr, "preview baseline changed: %02x %s (%s): total %d -> %d, spans %d -> %d\n", cid, m->label,
                m->move_id, b->total, (int)p->total, b->spans, (int)p->spans.n);
    else
        fprintf(stderr, "preview baseline changed: %02x %s (%s): total %d and spans %d as before, a frame field or a "
                "span's row differs\n", cid, m->label, m->move_id, b->total, b->spans);
}
#endif

static int roster(const char *root)
{
    int errors = 0;
    calc_root_set(root);
    gen_build_set_src_root(root);
#ifndef PREVIEW_ROSTER_CAPTURE
    bool seen[sizeof baseline / sizeof *baseline] = {0};
    unsigned counts[EDITOR_DATA_N_CATEGORIES][4] = {{0}};
#endif
    for (int cid = 0; cid < GEN_ALL_CHARS; cid++) {
#ifndef PREVIEW_ROSTER_CAPTURE
        if (!test_part_has((size_t)cid)) continue;
#endif
        CharSourceData cd = {0};
        char *err = NULL;
        McCatalog *cat = NULL;
        EdMoves moves = {0};
        FdPlDatCharData data = {0};
        if (!c_data_load_character(root, cid, &cd, &err)) goto bad;
        char *od = move_catalog_override_dir(root);
        cat = move_catalog_build_catalog(root, cid, NULL, true, NULL, od, &err);
        free(od);
        if (!cat || !editor_data_build_editor_moves(root, cid, &cd, cat, NULL, NULL, &moves, &err)) goto bad;
        frame_data_from_char_data(cid, &cd, &data);
        for (size_t i = 0; i < moves.n; i++) {
            const EdMove *m = &moves.v[i];
            MovePreview p = {0};
            char *reason = NULL;
#ifdef PREVIEW_ROSTER_CAPTURE
            if (move_preview_build_editor_status(root, root, &data, m, &p, &reason) == MOVE_PREVIEW_MODELED) {
                printf("    {0x%02x, UINT64_C(0x%016" PRIx64 "), UINT64_C(0x%016" PRIx64 "), ",
                       cid, move_key(m), trace_key(&p));
                put_c_string(m->label);
                printf(", %d, %d},\n", (int)p.total, (int)p.spans.n);
            }
#else
            MovePreviewStatus status = move_preview_build_editor_status(root, root, &data, m, &p, &reason);
            int cat_id = editor_data_category_index(m->category);
            CHECK(cat_id >= 0 && cat_id < EDITOR_DATA_N_CATEGORIES);
            if (cat_id >= 0 && cat_id < EDITOR_DATA_N_CATEGORIES) counts[cat_id][status]++;
            if (status == MOVE_PREVIEW_MODELED) CHECK(valid_spans(&p, &data) && !reason);
            else CHECK(!p.total && !p.spans.n && reason);
            uint64_t key = move_key(m);
            for (size_t k = 0; k < sizeof baseline / sizeof *baseline; k++) {
                if (baseline[k].cid != cid || baseline[k].key != key) continue;
                bool equal = status == MOVE_PREVIEW_MODELED && trace_key(&p) == baseline[k].trace;
                if (!equal || seen[k]) report_changed(cid, m, &baseline[k], status, &p, reason, seen[k]);
                CHECK(equal && !seen[k]);
                seen[k] = true;
            }
#endif
            free(reason);
            move_preview_free(&p);
        }
        goto done;
bad:
        fprintf(stderr, "preview roster %02x: %s\n", cid, err ? err : "cannot load character");
        errors++;
done:
        free(err);
        frame_data_free(&data);
        editor_data_moves_free(&moves);
        if (cat) move_catalog_catalog_free(cat);
        c_data_free(&cd);
    }
#ifndef PREVIEW_ROSTER_CAPTURE
    for (size_t i = 0; i < sizeof baseline / sizeof *baseline; i++) {
        if (!test_part_has((size_t)baseline[i].cid)) continue; /* the characters of this part */
        if (!seen[i])
            fprintf(stderr, "preview baseline row never seen: %02x %s (it was total %d, spans %d)\n", baseline[i].cid,
                    baseline[i].label, baseline[i].total, baseline[i].spans);
        CHECK(seen[i]);
    }
    for (int i = 0; i < EDITOR_DATA_N_CATEGORIES; i++)
        printf("    preview %s: %u modeled, %u missing, %u context, %u interpreter failures\n",
               editor_data_categories[i], counts[i][MOVE_PREVIEW_MODELED], counts[i][MOVE_PREVIEW_MISSING_RECIPE],
               counts[i][MOVE_PREVIEW_CONTEXT_REQUIRED], counts[i][MOVE_PREVIEW_INTERPRETER_FAILED]);
#endif
    return errors;
}

#ifdef PREVIEW_ROSTER_CAPTURE
int main(int argc, char **argv)
{
    return argc == 2 ? roster(argv[1]) != 0 : 2;
}
#else
/* in three parts (test.h): character ids by their remainder over 3 */
TEST_SUITE_PARTS(3)

void suite_preview_roster(void);
void suite_preview_roster(void)
{
    if (!test_disc()) return;
    CHECK_INT_EQ(roster(test_root()), 0);
}
#endif
