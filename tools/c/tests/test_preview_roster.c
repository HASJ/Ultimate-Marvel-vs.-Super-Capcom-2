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
 * then `roster_capture.exe <repo root>`: it walks every character, a run of minutes.
 * The reviewed throws of throw_cases are checked further: what their previews say of the throw, and what must refuse
 * one. */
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

/* The reviewed throws. held: the throw has a held hit. grip: its preview needs the original grip data on the disc. */
typedef struct { int id, button, ticks, spans; const char *input; bool held, grip; } ThrowCase;
static const ThrowCase throw_cases[] = {
    {0x0f, 1, 77, 25, "j.4/6+HP/HK", false, false},
    {0x17, 2, 46, 8, "j.2/4/6+HK", false, false},
    {0x24, 1, 25, 4, "j.4/6+HP/HK", false, false},
    {0x2e, 1, 62, 10, "j.4/6+HP", false, false},
    {0x33, 1, 74, 16, "j.4/6+HP", false, false},
    {0x14, 1, 51, 11, "j.4/6+HP", true, false},
    {0x15, 1, 132, 26, "j.4/6+HP", true, false},
    {0x21, 1, 66, 8, "j.4/6+HP", true, false},
    {0x25, 1, 50, 7, "j.2/4/6+HP", true, false},
    {0x01, 2, 132, 10, "3+HK", true, false},
    {0x06, 2, 46, 6, "1/3+HK", false, false},
    {0x12, 2, 78, 7, "j.4/6+HK", false, false},
    {0x09, 1, 84, 20, "j.4/6+HP", false, false},
    {0x01, 1, 38, 5, "214+LP", false, false},
    {0x1e, 2, 117, 16, "63214+HK", false, false},
    {0x32, 1, 114, 7, "j.4/6+HP", false, false},
    {0x05, 1, 82, 17, "j.4/6+HP", false, false},
    {0x06, 1, 92, 15, "j.4/6+HP", false, false},
    {0x16, 1, 94, 17, "j.4/6+HP", false, false},
    {0x25, 1, 192, 23, "63214+HP", true, false},
    {0x06, 1, 50, 14, "63214+P", false, true},
    {0x11, 1, 95, 18, "j.4/6+HP", false, true},
    {0x37, 1, 65, 16, "j.4/6+HP", false, true},
};
enum { N_THROW_CASES = sizeof throw_cases / sizeof *throw_cases };

/* The case of a move, or -1. */
static int throw_case_of(int cid, const EdMove *m)
{
    if (!m->row || strcmp(m->category, "Throws")) return -1;
    for (int i = 0; i < N_THROW_CASES; i++)
        if (throw_cases[i].id == cid && !strcmp(throw_cases[i].input, m->row->input)) return i;
    return -1;
}

static bool grip_file_exists(const char *root, int cid)
{
    char *disc = frame_data_default_disc_dir(root);
    char *path = frame_data_pl_dat_path(cid, disc);
    bool exists = util_file_exists(path);
    free(path);
    free(disc);
    return exists;
}

static void check_throw_preview(const ThrowCase *c, MovePreviewStatus status, const MovePreview *p, const char *reason)
{
    if (status != MOVE_PREVIEW_MODELED)
        fprintf(stderr, "throw %02x %s: %s\n", c->id, c->input, reason ? reason : "unknown");
    CHECK_INT_EQ(status, MOVE_PREVIEW_MODELED);
    if (status != MOVE_PREVIEW_MODELED) return;
    CHECK_INT_EQ(p->total, c->ticks);
    CHECK_INT_EQ(p->spans.n, c->spans);
    if (c->input[0] == 'j') {
        CHECK_INT_EQ(p->air_throw_button, c->button);
        CHECK(p->fresh_entry);
    }
    CHECK(p->crouch_throw == (!strcmp(c->input, "3+HK") || !strcmp(c->input, "1/3+HK")));
    const MovePreviewSpan *first = &p->spans.v[0], *last = &p->spans.v[p->spans.n - 1];
    CHECK_INT_EQ(first->group, 15);
    if (c->id == 0x05) {
        CHECK_INT_EQ(last->group, 2);
        CHECK_INT_EQ(last->anim, 3);
    }
    if (c->id == 0x11) {
        CHECK_INT_EQ(last->group, 1);
        CHECK_INT_EQ(last->anim, 5);
    }
    if (c->id == 0x37) {
        CHECK_INT_EQ(first->anim, 18);
        CHECK_INT_EQ(last->group, 15);
        CHECK_INT_EQ(last->anim, 19);
    }
}

/* What must refuse a throw, on changed data of the character; the data is as before when it returns. */
static void check_throw_refusals(const char *root, FdPlDatCharData *d, const EdMove *m, const ThrowCase *c)
{
    size_t hits_size = d->hit_data.n * sizeof *d->hit_data.v, boxes_size = d->frame_boxes.n * sizeof *d->frame_boxes.v;
    void *hits = util_xmalloc(hits_size), *boxes = util_xmalloc(boxes_size);
    MovePreview p = {0};
    char *reason = NULL;
    memcpy(hits, d->hit_data.v, hits_size);
    memcpy(boxes, d->frame_boxes.v, boxes_size);
    if (c->held) {
        /* A potentially lethal held hit must not be previewed as a successful ordinary release. */
        for (size_t i = 0; i < d->hit_data.n; i++) d->hit_data.v[i].damage = 144;
        CHECK_INT_EQ(move_preview_build_editor_status(root, root, d, m, &p, &reason), MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK(reason && strstr(reason, "held hit requires additional damage context"));
        CHECK_INT_EQ(p.total, 0);
        free(reason);
        reason = NULL;
        move_preview_free(&p);
    }
    /* A valid input and reviewed catch number alone cannot admit a throw when its actual source reach is removed. */
    for (size_t i = 0; i < d->frame_boxes.n; i++) d->frame_boxes.v[i].atck_box2 = 0;
    CHECK_INT_EQ(move_preview_build_editor_status(root, root, d, m, &p, &reason), MOVE_PREVIEW_INTERPRETER_FAILED);
    CHECK_INT_EQ(p.total, 0);
    free(reason);
    move_preview_free(&p);
    memcpy(d->hit_data.v, hits, hits_size);
    memcpy(d->frame_boxes.v, boxes, boxes_size);
    free(hits);
    free(boxes);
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
    unsigned thrown[N_THROW_CASES] = {0};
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
            int t = throw_case_of(cid, m);
            if (t >= 0) {
                const ThrowCase *c = &throw_cases[t];
                thrown[t]++;
                if (c->grip && !grip_file_exists(root, cid)) {
                    CHECK_INT_EQ(status, MOVE_PREVIEW_INTERPRETER_FAILED);
                    CHECK(reason && strstr(reason, "requires original Ryu grip data"));
                } else {
                    check_throw_preview(c, status, &p, reason);
                    check_throw_refusals(root, &data, m, c);
                }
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
    for (size_t i = 0; i < N_THROW_CASES; i++) {
        if (!test_part_has((size_t)throw_cases[i].id)) continue;
        if (thrown[i] != 1)
            fprintf(stderr, "throw %02x %s: found %u times\n", throw_cases[i].id, throw_cases[i].input, thrown[i]);
        CHECK_INT_EQ(thrown[i], 1);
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
