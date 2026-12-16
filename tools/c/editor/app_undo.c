/* app_undo: _EditorSnapshot, undo and redo, Discard Action (tools/move_editor/app.py:306-330, 2105-2282).
 *
 * Every vector and owned string in EditorSnapshot is an independent deep copy (c_data_*_copy, src_stage_ops_copy,
 * pyjson_copy, plus copies of edited_whiffs' file_path strings) and freed exactly once by app_snapshot_free (on
 * eviction past 60 steps, redo clear, pop after restore, character switch, or app_vars_free).
 *
 * app_saved_hit_data reads the saved baseline's hit data (the Tables workspace marks the attack rows that differ from
 * it), and app_saved_data the whole of it, read-only (the Changes list of app_changes.c). app_baseline_drift lists the
 * baseline's files that changed on disk (app_baseline_digest gives one file's hash as the baseline holds it: the
 * "base" of a draft, app_drafts.c), and app_baseline_accept makes the disk's content of such files the baseline's
 * and reads again what the editor shows from them (app_baseline.c decides which are accepted). An undo or redo that
 * changes the staged sources settles the disk first: a changed file that neither the pending edits nor the state the
 * step brings back would write is accepted, any other refuses the step and the status names the file. A new baseline, a dirty
 * recompute and an undo step invalidate the Changes list (app_changes_invalidate). A new baseline, a restored snapshot and Discard Action fill the attack rows table again
 * (app_refresh_attack_table).
 *
 * Where it differs from app.py, and why:
 * - EditorSnapshot is opaque outside this file; its sequences map stores heap-allocated SeqItemVecs deep-copied with
 *   c_data_seq_items_copy, and edited_whiffs copies its file_path strings while keeping non-owning pointers into
 *   char_data->whiff_gauges (cleared on character switch, as in Python);
 * - box_slot is canonicalised to the static APP_BOX_SLOT_ORDER string pointers so freeing a popped snapshot after
 *   app_restore_snapshot never leaves app->selected_box_slot dangling;
 * - if src_stage_reset fails during app_restore_snapshot, the C calls util_die (caught by tkc's error handler inside
 *   Tk callbacks), matching Python raising from SrcStage.reset;
 * - app_push_undo and app_undo clear app->box_burst when freeing a snapshot it points to, preventing a stale pointer
 *   comparison if malloc later reuses that address;
 * - app_discard_selected_action walks atck_candidates then current_atck_no in insertion order instead of CPython's set
 *   table order when re-appending baseline bounce rules; this only shows when an action's ids include two attacks that
 *   both have saved bounce rules, and because the game matches rules by pl_type and atck_no only the row order of
 *   src/pl_bounce.c after the next save differs;
 * - navigation, Stage 4 and Stage 5 refresh calls go through app.h prototypes;
 * - app_push_undo also asks for a status bar refresh at idle, so the first edit shows as unsaved at once (the user's
 *   ruling of 2026-11-28; in the Python the edit sets its dirty flag after the push's refresh, the bar lags a step).
 * - every step has a name of what the user did ("move atk box", "hit row damage"; app_push_undo takes it, the canvas drag
 *   sets it with app_snapshot_set_name, and app_undo_*_name build it from the slot, the changed field or the source op):
 *   the Undo and Redo menu entries read "Undo: <name>" and "Redo: <name>" (plain "Undo" / "Redo" with nothing to take,
 *   or for a step with no name), the toolbar buttons' tooltips name it first, and the status after an undo or a redo
 *   reads "Undid: <name>" or "Redid: <name>" (the Python says "Undid last change." and "Redid change.", which a step
 *   with no name keeps). An undone step keeps its name on the redo stack, and a redone one on the undo stack.
 * - an undo or redo with no step to take says "Nothing to undo." / "Nothing to redo." in the status line (the keys and
 *   the second-key menu entry still run; the Python returns silently). */
#include "app.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "constants.h"
#include "sha256.h"
#include "src_patch.h"
#include "util.h"

enum { APP_UNDO_LIMIT = 60 };

typedef struct {
    char *path;
    unsigned char *bytes;
    size_t len;
} SourceImageFile;
typedef struct {
    size_t refs;
    VEC(SourceImageFile) files;
} SourceImage;
typedef struct {
    char *path;
    char digest[65]; /* "-" means verified absence */
} DiskFile;
typedef struct {
    char *root;
    VEC(DiskFile) files;
} DiskImage;

struct EditorSnapshot {
    StrMap sequences; /* seq_name -> SeqItemVec * (owned) */
    FrameBoxVec frame_boxes;
    HitBoxVec hit_boxes;
    HitDataVec hit_data;
    BounceVec bounce_rules;
    CancelVec cancel_rules;
    RbeatVec rbeat_rules;
    ChainOffVec chain_off_rules;
    NmlFromVec from_rules;
    PdsData pds_data;
    IntVec atck_gauge_tbl;
    AppEditedWhiffs edited_whiffs;
    bool dirty_data;
    bool dirty_src_c;
    bool bounce_dirty;
    bool cancel_dirty;
    bool rbeat_dirty;
    bool chain_dirty;
    bool from_dirty;
    bool normal_whiff_dirty;
    bool has_action_ref;
    int64_t action_group;
    int64_t action_anim;
    int64_t frame_idx;
    int64_t atck_no;
    bool no_active_hit_data;
    const char *box_slot; /* APP_BOX_SLOT_ORDER string (static), or NULL */
    SrcStageOpVec src_ops;
    SourceImage *source;
    DiskImage disk; /* populated only for the saved baseline, never history */
    uint64_t source_generation;
    int char_id;
    IntVec effective_whiffs;
    PyJson *overrides; /* owned; NULL when app->overrides was NULL */
    char *name;        /* the step's name ("move atk box"), owned; NULL: none (the baseline, a drag not yet pushed) */
};

static const char *canonical_box_slot(const char *slot)
{
    if (!slot) return NULL;
    for (size_t i = 0; i < 8; i++)
        if (!strcmp(slot, APP_BOX_SLOT_ORDER[i])) return APP_BOX_SLOT_ORDER[i];
    return slot;
}

static AppEditedWhiffs edited_whiffs_copy(const AppEditedWhiffs *src)
{
    AppEditedWhiffs out = {0};
    if (!src->n) return out;
    out.v = util_xmalloc(src->n * sizeof *out.v);
    out.n = out.cap = src->n;
    for (size_t i = 0; i < src->n; i++) {
        out.v[i] = src->v[i];
        out.v[i].file_path = src->v[i].file_path ? util_xstrdup(src->v[i].file_path) : NULL;
    }
    return out;
}

static void edited_whiffs_free(AppEditedWhiffs *v)
{
    for (size_t i = 0; i < v->n; i++) free(v->v[i].file_path);
    VEC_FREE(v);
}

static void forget_burst_snap(App *app, const EditorSnapshot *snap)
{
    if (app->box_burst.active && app->box_burst.snap == snap) {
        app->box_burst.active = false;
        app->box_burst.snap = NULL;
    }
}

static void clear_snapshots(App *app, AppSnapshots *s)
{
    for (size_t i = 0; i < s->n; i++) {
        forget_burst_snap(app, s->v[i]);
        app_snapshot_free(s->v[i]);
    }
    s->n = 0;
}

static void intvec_add_unique(IntVec *v, int64_t val)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == val) return;
    VEC_PUSH(v, val);
}

static bool same_text(const char *a, const char *b)
{
    return a == b || (a && b && !strcmp(a, b));
}

static bool same_bytes(const void *a, size_t na, const void *b, size_t nb)
{
    return na == nb && (!na || !memcmp(a, b, na));
}

static void source_image_free(SourceImage *image)
{
    if (!image || --image->refs) return;
    for (size_t i = 0; i < image->files.n; i++) {
        free(image->files.v[i].path);
        free(image->files.v[i].bytes);
    }
    VEC_FREE(&image->files);
    free(image);
}

/* Inspect every relative ancestor as well as the file. A directory, reparse
 * point, inaccessible object, or failed read is not an absent source file. */
static bool source_file_state(const char *root, const char *rel, bool *exists)
{
    DWORD root_attr = GetFileAttributesA(root);
    if (root_attr == INVALID_FILE_ATTRIBUTES || !(root_attr & FILE_ATTRIBUTE_DIRECTORY)) return false;
    char *p = util_path_join(root, rel);
    size_t start = strlen(p) - strlen(rel);
    bool ok = true;
    *exists = false;
    for (char *q = p + start; ; q++) {
        if (*q && *q != '/' && *q != '\\') continue;
        char c = *q;
        *q = 0;
        DWORD a = GetFileAttributesA(p), e = GetLastError();
        *q = c;
        if (a == INVALID_FILE_ATTRIBUTES) {
            ok = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
            break;
        }
        if ((a & FILE_ATTRIBUTE_REPARSE_POINT) ||
            (!!(a & FILE_ATTRIBUTE_DIRECTORY) != !!c)) {
            ok = false;
            break;
        }
        if (!c) { *exists = true; break; }
    }
    free(p);
    return ok;
}

static SourceImage *source_image_read(const SrcStage *stage)
{
    if (!stage) return NULL;
    SourceImage *image = util_xcalloc(1, sizeof *image);
    image->refs = 1;
    StrList paths = src_stage_files_at(stage->repo_root, stage->char_id); /* the shot files too */
    for (size_t i = 0; i < paths.n; i++) {
        SourceImageFile f = {0};
        f.path = util_xstrdup(paths.v[i]);
        char *path = util_path_join(stage->mirror, f.path);
        bool exists;
        bool ok = source_file_state(stage->mirror, f.path, &exists);
        if (ok && exists) {
            f.bytes = util_read_bytes(path, &f.len);
            ok = f.bytes && !memchr(f.bytes, 0, f.len);
        }
        if (!ok) {
            free(path);
            free(f.path);
            free(f.bytes);
            source_image_free(image);
            strlist_free(&paths);
            return NULL;
        }
        free(path);
        VEC_PUSH(&image->files, f);
    }
    strlist_free(&paths);
    return image;
}

static void disk_image_free(DiskImage *disk)
{
    for (size_t i = 0; i < disk->files.n; i++) free(disk->files.v[i].path);
    VEC_FREE(&disk->files);
    free(disk->root);
    disk->root = NULL;
}

static bool disk_digest(const char *root, const char *rel, char digest[65])
{
    bool exists;
    if (!source_file_state(root, rel, &exists)) return false;
    if (!exists) { strcpy(digest, "-"); return true; }
    char *p = util_path_join(root, rel);
    bool ok = sha256_file(p, digest, NULL);
    free(p);
    return ok;
}

static bool disk_add(DiskImage *disk, const char *rel)
{
    for (size_t i = 0; i < disk->files.n; i++)
        if (!_stricmp(disk->files.v[i].path, rel)) return true;
    DiskFile f = {0};
    if (!disk_digest(disk->root, rel, f.digest)) return false;
    f.path = util_xstrdup(rel);
    VEC_PUSH(&disk->files, f);
    return true;
}

static const DiskFile *disk_file(const DiskImage *disk, const char *rel)
{
    for (size_t i = 0; i < disk->files.n; i++)
        if (!_stricmp(disk->files.v[i].path, rel)) return &disk->files.v[i];
    return NULL;
}

/* The source mirror's bytes are the editable state, not a comprehensive
 * baseline for the on-disk destinations of Save. Hash those separately. */
static bool disk_image_capture(App *app, EditorSnapshot *snap)
{
    if (!app->src_stage || !snap->source) return false;
    DiskImage *disk = &snap->disk;
    disk->root = util_xstrdup(app->src_stage->repo_root);
    for (size_t i = 0; i < snap->source->files.n; i++) {
        const SourceImageFile *f = &snap->source->files.v[i];
        if (!disk_add(disk, f->path)) return false;
        /* At a saved baseline, the stage has no operations. If its copy
         * silently omitted a file or is stale, refuse rather than bless it. */
        if (!snap->src_ops.n) {
            char want[65] = "-";
            if (f->bytes) sha256_hex_of(f->bytes, f->len, want);
            const DiskFile *saved = disk_file(disk, f->path);
            if (!saved || strcmp(want, saved->digest)) return false;
        }
    }
    const char *const formats[] = {"data/char_%02x.c", "data/frame_box%02x.c",
        "data/hit_%02x.c", "data/hit_dt%02x.c", "tools/move_editor/move_overrides/char_%02x.json",
        "ports/build-dist/disc/PL%02X_DAT.BIN"};
    char rel[128];
    for (size_t i = 0; i < sizeof formats / sizeof *formats; i++) {
        snprintf(rel, sizeof rel, formats[i], (unsigned)app->char_id);
        if (!disk_add(disk, rel)) return false;
    }
    return disk_add(disk, "src/pl_act.c") && disk_add(disk, "src/pl_bounce.c") &&
           disk_add(disk, "src/pl_com.c") && disk_add(disk, "src/pl_pds.c");
}

static bool same_source_file(const SourceImageFile *a, const SourceImageFile *b)
{
    return a && b && (!!a->bytes == !!b->bytes) && same_bytes(a->bytes, a->len, b->bytes, b->len);
}

static const SourceImageFile *image_file(const SourceImage *image, const char *path)
{
    for (size_t i = 0; image && i < image->files.n; i++)
        if (!strcmp(image->files.v[i].path, path)) return &image->files.v[i];
    return NULL;
}

/* External edits to staged-source files invalidate an exact-byte history.
 * Refuse Save before publication rather than baking such edits into a baseline
 * that an older undo snapshot could then overwrite. */
bool app_source_baseline_matches(App *app)
{
    const EditorSnapshot *base = app->saved_baseline;
    if (!app->src_stage) return !app->char_data;
    if (!base || !base->source || !base->disk.root || base->char_id != app->char_id ||
        _stricmp(base->disk.root, app->src_stage->repo_root)) return false;
    /* Never accept a newly introduced writer destination without a baseline. */
    for (size_t i = 0; i < app->src_stage->touched.n; i++)
        if (!disk_file(&base->disk, app->src_stage->touched.v[i])) return false;
    for (size_t i = 0; i < base->disk.files.n; i++) {
        const DiskFile *f = &base->disk.files.v[i];
        char digest[65];
        if (!disk_digest(base->disk.root, f->path, digest) || strcmp(digest, f->digest)) return false;
    }
    return true;
}

/* The baseline's files whose disk content differs from it now, repo-relative ("src/pl_com.c"), in the baseline's order.
 * False (out empty) when the baseline cannot be compared: none, another character or root, a file the staged edits
 * write that it does not hold, or a file that cannot be read. */
bool app_baseline_drift(App *app, StrList *out)
{
    *out = (StrList){0};
    const EditorSnapshot *base = app->saved_baseline;
    if (!app->src_stage || !base || !base->source || !base->disk.root || base->char_id != app->char_id ||
        _stricmp(base->disk.root, app->src_stage->repo_root)) return false;
    for (size_t i = 0; i < app->src_stage->touched.n; i++)
        if (!disk_file(&base->disk, app->src_stage->touched.v[i])) return false;
    for (size_t i = 0; i < base->disk.files.n; i++) {
        const DiskFile *f = &base->disk.files.v[i];
        char digest[65];
        if (!disk_digest(base->disk.root, f->path, digest)) {
            strlist_free(out);
            return false;
        }
        if (strcmp(digest, f->digest)) strlist_push(out, f->path);
    }
    return true;
}

const char *app_baseline_root(const App *app)
{
    return app && app->saved_baseline ? app->saved_baseline->disk.root : NULL;
}

bool app_baseline_digest(const App *app, const char *rel, char out[65])
{
    const DiskFile *f = app && app->saved_baseline ? disk_file(&app->saved_baseline->disk, rel) : NULL;
    if (!f) return false;
    memcpy(out, f->digest, 65);
    return true;
}

/* ---- accepting an outside change (app_baseline_accept) ---- */

static bool bounce_equal(const BounceVec *a, const BounceVec *b);
static bool cancel_equal(const CancelVec *a, const CancelVec *b);
static bool rbeat_equal(const RbeatVec *a, const RbeatVec *b);
static bool chain_off_equal(const ChainOffVec *a, const ChainOffVec *b);
static bool from_equal(const NmlFromVec *a, const NmlFromVec *b);

static bool intvec_equal(const IntVec *a, const IntVec *b)
{
    return same_bytes(a->v, a->n * sizeof(int64_t), b->v, b->n * sizeof(int64_t));
}

static void intvec_free(IntVec *v)
{
    VEC_FREE(v);
}

static void parse_gauge(const char *root, IntVec *out)
{
    (void)c_data_parse_atck_gauge_tbl(root, out);
}

/* the undo and redo steps (an array the caller frees) */
/* the state an undo or redo has taken and will push once its restore succeeded (app_undo, app_redo): a step too */
static EditorSnapshot *in_flight;

/* the undo and redo steps, and the one in flight (an array the caller frees) */
static EditorSnapshot **history(App *app, size_t *n)
{
    *n = app->undo_stack.n + app->redo_stack.n + (in_flight ? 1 : 0);
    EditorSnapshot **h = util_xcalloc(*n ? *n : 1, sizeof *h);
    for (size_t i = 0; i < app->undo_stack.n; i++) h[i] = app->undo_stack.v[i];
    for (size_t i = 0; i < app->redo_stack.n; i++) h[app->undo_stack.n + i] = app->redo_stack.v[i];
    if (in_flight) h[*n - 1] = in_flight;
    return h;
}

/* One table read again from root: the baseline takes the disk's rows; the editor and every step whose rows are the
 * baseline's (no edit of the table in them) take them too; a step with its own rows keeps them. */
#define ACCEPT_TABLE(T, field, parse, copy, freefn, eq)                                                                \
    do {                                                                                                               \
        T nv_ = {0};                                                                                                   \
        parse(root, &nv_);                                                                                             \
        for (size_t i_ = 0; i_ < nh; i_++)                                                                             \
            if (eq(&h[i_]->field, &base->field)) {                                                                     \
                T c_ = copy(nv_.v, nv_.n);                                                                             \
                freefn(&h[i_]->field);                                                                                 \
                h[i_]->field = c_;                                                                                     \
            }                                                                                                          \
        if (eq(&app->field, &base->field)) {                                                                           \
            T c_ = copy(nv_.v, nv_.n);                                                                                 \
            freefn(&app->field);                                                                                       \
            app->field = c_;                                                                                           \
        }                                                                                                              \
        freefn(&base->field);                                                                                          \
        base->field = nv_;                                                                                             \
    } while (0)

static bool json_same(const PyJson *a, const PyJson *b)
{
    return a == b || (a && b && pyjson_equal(a, b));
}

static bool rel_is(const char *rel, const char *want)
{
    for (;; rel++, want++) {
        char x = *rel == '\\' ? '/' : *rel, y = *want;
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return false;
        if (!x) return true;
    }
}

/* The disk's content of each file of rels (repo-relative, from app_baseline_drift) becomes the saved baseline's, and what
 * the editor shows from it is read again: the bounce rules (src/pl_bounce.c), the cancel, reverse beat, chains and From
 * rules (src/pl_com.c), the normals' on-whiff table (src/pl_act.c), the chain tables (src/s_plXX.c), the movelist
 * overrides, and for a file of the source stage its mirror (made again from the disk with the staged edits replayed) and
 * the Character and Assists panels. The caller makes sure no pending edit writes these files. An undo or redo step
 * whose data of the file are the baseline's takes the new data; a step with its own keeps them. False with *err
 * (malloc'ed) when the stage cannot be made again; nothing is changed then. */
bool app_baseline_accept(App *app, const StrList *rels, char **err)
{
    *err = NULL;
    EditorSnapshot *base = app->saved_baseline;
    if (!rels->n) return true;
    if (!base || !base->disk.root || !app->src_stage) {
        *err = util_xstrdup("no saved baseline");
        return false;
    }
    const char *root = base->disk.root;
    char own_src[32], ov_rel[64];
    snprintf(own_src, sizeof own_src, "src/s_pl%02x.c", (unsigned)app->char_id);
    snprintf(ov_rel, sizeof ov_rel, "tools/move_editor/move_overrides/char_%02x.json", (unsigned)app->char_id);
    bool stage = false, bounce = false, com = false, pds = false, act = false, chains = false, ov = false;
    for (size_t i = 0; i < rels->n; i++) {
        const char *r = rels->v[i];
        if (image_file(base->source, r)) stage = true;
        bounce |= rel_is(r, "src/pl_bounce.c");
        com |= rel_is(r, "src/pl_com.c");
        pds |= rel_is(r, "src/pl_pds.c");
        act |= rel_is(r, "src/pl_act.c");
        chains |= rel_is(r, own_src);
        ov |= rel_is(r, ov_rel);
    }
    /* the new source bytes first: a file that cannot be read changes nothing */
    SourceImageFile *fresh = util_xcalloc(rels->n, sizeof *fresh);
    bool ok = true;
    for (size_t i = 0; ok && i < rels->n; i++) {
        if (!image_file(base->source, rels->v[i])) continue;
        bool exists;
        fresh[i].path = util_xstrdup(rels->v[i]);
        ok = source_file_state(root, rels->v[i], &exists);
        if (ok && exists) {
            char *p = util_path_join(root, rels->v[i]);
            fresh[i].bytes = util_read_bytes(p, &fresh[i].len);
            free(p);
            ok = fresh[i].bytes && !memchr(fresh[i].bytes, 0, fresh[i].len);
        }
    }
    if (ok && stage) {
        size_t n = app->src_stage->ops.n;
        SrcOp *ops = n ? util_xmalloc(n * sizeof *ops) : NULL;
        for (size_t i = 0; i < n; i++) ops[i] = app->src_stage->ops.v[i].op;
        SrcPatchErr e = {0};
        ok = src_stage_reset(app->src_stage, ops, n, &e);
        free(ops);
        if (!ok) *err = util_xstrdup(e.msg ? e.msg : "the source stage could not be made again");
        src_patch_err_free(&e);
    } else if (!ok) {
        *err = util_xstrdup("a changed source file cannot be read");
    }
    if (!ok) {
        for (size_t i = 0; i < rels->n; i++) {
            free(fresh[i].path);
            free(fresh[i].bytes);
        }
        free(fresh);
        return false;
    }
    size_t nh;
    EditorSnapshot **h = history(app, &nh);
    /* the source images: every image whose copy of the file is the baseline's takes the disk's */
    for (size_t i = 0; i < rels->n; i++) {
        SourceImageFile *bf = base->source ? (SourceImageFile *)image_file(base->source, rels->v[i]) : NULL;
        if (!bf) continue;
        for (size_t k = 0; k < nh; k++) { /* an image shared by several steps is changed at its first visit */
            SourceImageFile *f = h[k]->source ? (SourceImageFile *)image_file(h[k]->source, rels->v[i]) : NULL;
            if (!f || f == bf || !same_source_file(f, bf)) continue;
            free(f->bytes);
            f->bytes = fresh[i].bytes ? util_xmalloc(fresh[i].len ? fresh[i].len : 1) : NULL;
            if (f->bytes && fresh[i].len) memcpy(f->bytes, fresh[i].bytes, fresh[i].len);
            f->len = fresh[i].len;
        }
        free(bf->bytes);
        bf->bytes = fresh[i].bytes;
        bf->len = fresh[i].len;
        fresh[i].bytes = NULL;
    }
    for (size_t i = 0; i < rels->n; i++) {
        free(fresh[i].path);
        free(fresh[i].bytes);
    }
    free(fresh);
    if (bounce)
        ACCEPT_TABLE(BounceVec, bounce_rules, c_data_parse_bounce_rules, c_data_bounce_rules_copy,
                     c_data_bounce_rules_free, bounce_equal);
    if (com) {
        ACCEPT_TABLE(CancelVec, cancel_rules, c_data_parse_cancel_rules, c_data_cancel_rules_copy,
                     c_data_cancel_rules_free, cancel_equal);
        ACCEPT_TABLE(RbeatVec, rbeat_rules, c_data_parse_rbeat_rules, c_data_rbeat_rules_copy, c_data_rbeat_rules_free,
                     rbeat_equal);
        ACCEPT_TABLE(ChainOffVec, chain_off_rules, c_data_parse_chain_off_rules, c_data_chain_off_rules_copy,
                     c_data_chain_off_rules_free, chain_off_equal);
        ACCEPT_TABLE(NmlFromVec, from_rules, c_data_parse_nml_from_rules, c_data_nml_from_rules_copy,
                     c_data_nml_from_rules_free, from_equal);
        app->rbeat_default = c_data_parse_rbeat_default(root, app->char_id, app->rbeat_default_air);
    }
    if (pds) {
        PdsData pds_nv = {0};
        c_data_parse_pds(root, &pds_nv);
        for (size_t i = 0; i < nh; i++)
            if (c_data_pds_equal(&h[i]->pds_data, &base->pds_data)) {
                PdsData pds_c = c_data_pds_copy(&pds_nv);
                c_data_pds_free(&h[i]->pds_data);
                h[i]->pds_data = pds_c;
            }
        if (c_data_pds_equal(&app->pds_data, &base->pds_data)) {
            PdsData pds_c = c_data_pds_copy(&pds_nv);
            c_data_pds_free(&app->pds_data);
            app->pds_data = pds_c;
        }
        c_data_pds_free(&base->pds_data);
        base->pds_data = pds_nv;
    }
    if (act) ACCEPT_TABLE(IntVec, atck_gauge_tbl, parse_gauge, c_data_intvec_copy, intvec_free, intvec_equal);
    if (chains) {
        c_data_free_chain_tables(&app->chain_tables);
        c_data_parse_chain_tables(root, app->char_id, &app->chain_tables);
    }
    if (ov) {
        char *dir = move_catalog_override_dir(root);
        PyJson *next = move_catalog_load_overrides(dir, app->char_id);
        free(dir);
        PyJson *old = base->overrides;
        for (size_t i = 0; i < nh; i++)
            if (json_same(h[i]->overrides, old)) {
                pyjson_free(h[i]->overrides);
                h[i]->overrides = next ? pyjson_copy(next) : NULL;
            }
        if (json_same(app->overrides, app->overrides_saved)) {
            pyjson_free(app->overrides);
            app->overrides = next ? pyjson_copy(next) : NULL;
        }
        pyjson_free(app->overrides_saved);
        app->overrides_saved = next ? pyjson_copy(next) : NULL;
        base->overrides = next;
        pyjson_free(old);
    }
    free(h);
    for (size_t i = 0; i < rels->n; i++) {
        DiskFile *f = (DiskFile *)disk_file(&base->disk, rels->v[i]);
        if (f && !disk_digest(root, f->path, f->digest)) strcpy(f->digest, "?"); /* unreadable: the next check refuses */
    }
    app_recompute_dirty(app);
    if (stage) app_refresh_src_panels(app, false);
    if (ov) app_apply_overrides_to_page(app);
    app_sync_hit_data_to_ui(app);
    app_refresh_attack_table(app);
    app_refresh_statusbar(app);
    return true;
}

static SourceImage *source_image_for(App *app, const EditorSnapshot *snap, bool fresh)
{
    if (!app->src_stage) return NULL;
    const EditorSnapshot *candidates[] = {
        app->saved_baseline,
        app->undo_stack.n ? app->undo_stack.v[app->undo_stack.n - 1] : NULL,
        app->redo_stack.n ? app->redo_stack.v[app->redo_stack.n - 1] : NULL
    };
    for (size_t i = 0; !fresh && i < sizeof candidates / sizeof candidates[0]; i++) {
        const EditorSnapshot *c = candidates[i];
        if (c && c->source && c->char_id == snap->char_id && c->source_generation == snap->source_generation &&
            src_stage_ops_equal(c->src_ops.v, c->src_ops.n, snap->src_ops.v, snap->src_ops.n)) {
            c->source->refs++;
            return c->source;
        }
    }
    return source_image_read(app->src_stage);
}

static EditorSnapshot *capture_snapshot(App *app, bool fresh)
{
    if (!app || !app->char_data) return NULL;
    const CharSourceData *cd = app->char_data;
    EditorSnapshot *snap = util_xcalloc(1, sizeof *snap);
    smap_init(&snap->sequences);

    size_t it = 0;
    const char *key;
    SmapVal sv;
    while (smap_next(&cd->sequences, &it, &key, &sv)) {
        const CharSequence *seq = sv.p;
        SeqItemVec *items = util_xmalloc(sizeof *items);
        *items = c_data_seq_items_copy(seq->items.v, seq->items.n);
        smap_set(&snap->sequences, key, smap_val_p(items));
    }

    snap->frame_boxes = c_data_frame_boxes_copy(cd->frame_boxes.v, cd->frame_boxes.n);
    snap->hit_boxes = c_data_hit_boxes_copy(cd->hit_boxes.v, cd->hit_boxes.n);
    snap->hit_data = c_data_hit_data_copy(cd->hit_data.v, cd->hit_data.n);
    snap->bounce_rules = c_data_bounce_rules_copy(app->bounce_rules.v, app->bounce_rules.n);
    snap->cancel_rules = c_data_cancel_rules_copy(app->cancel_rules.v, app->cancel_rules.n);
    snap->rbeat_rules = c_data_rbeat_rules_copy(app->rbeat_rules.v, app->rbeat_rules.n);
    snap->chain_off_rules = c_data_chain_off_rules_copy(app->chain_off_rules.v, app->chain_off_rules.n);
    snap->from_rules = c_data_nml_from_rules_copy(app->from_rules.v, app->from_rules.n);
    snap->pds_data = c_data_pds_copy(&app->pds_data);
    snap->atck_gauge_tbl = c_data_intvec_copy(app->atck_gauge_tbl.v, app->atck_gauge_tbl.n);
    snap->edited_whiffs = edited_whiffs_copy(&app->edited_whiffs);
    for (size_t i = 0; i < cd->whiff_gauges.n; i++) {
        const WhiffGaugeEntry *w = &cd->whiff_gauges.v[i];
        int64_t amount = w->amount;
        for (size_t j = 0; j < app->edited_whiffs.n; j++)
            if (app->edited_whiffs.v[j].entry == w) amount = app->edited_whiffs.v[j].amount;
        VEC_PUSH(&snap->effective_whiffs, amount);
    }

    snap->dirty_data = app->dirty_data;
    snap->dirty_src_c = app->dirty_src_c;
    snap->bounce_dirty = app->bounce_dirty;
    snap->cancel_dirty = app->cancel_dirty;
    snap->rbeat_dirty = app->rbeat_dirty;
    snap->chain_dirty = app->chain_dirty;
    snap->from_dirty = app->from_dirty;
    snap->normal_whiff_dirty = app->normal_whiff_dirty;

    if (app->current_action) {
        snap->has_action_ref = true;
        snap->action_group = app->current_action->group;
        snap->action_anim = app->current_action->anim_idx;
    }
    snap->frame_idx = app->current_frame_idx;
    snap->atck_no = app->current_atck_no;
    snap->no_active_hit_data = app->no_active_hit_data;
    snap->box_slot = canonical_box_slot(app->selected_box_slot);
    if (app->src_stage) snap->src_ops = src_stage_ops_copy(app->src_stage->ops.v, app->src_stage->ops.n);
    snap->source_generation = app->source_generation;
    snap->char_id = app->char_id;
    snap->source = source_image_for(app, snap, fresh);
    if (app->src_stage && !snap->source) {
        app_snapshot_free(snap);
        util_die("Cannot capture source undo image");
    }
    snap->overrides = app->overrides ? pyjson_copy(app->overrides) : NULL;
    return snap;
}

EditorSnapshot *app_capture_snapshot(App *app)
{
    return capture_snapshot(app, false);
}

void app_capture_baseline(App *app)
{
    EditorSnapshot *next = capture_snapshot(app, true);
    if (next && !disk_image_capture(app, next)) {
        app_snapshot_free(next);
        util_die("Cannot capture saved disk baseline; reload before saving");
    }
    app_snapshot_free(app->saved_baseline);
    app->saved_baseline = next;
    app_changes_invalidate(app);
    app_refresh_attack_table(app); /* a load, a reload or a Save: the rows and their marks against the new baseline */
}

/* The saved baseline as the Changes list reads it (app_changes.c): pointers into the baseline, valid until the next
 * baseline (a load, a reload, a Save). False before a load. The baseline itself stays private to this file. */
bool app_saved_data(const App *app, AppSavedData *out)
{
    const EditorSnapshot *b = app ? app->saved_baseline : NULL;
    if (!b || !out) return false;
    out->sequences = &b->sequences;
    out->frame_boxes = &b->frame_boxes;
    out->hit_boxes = &b->hit_boxes;
    out->hit_data = &b->hit_data;
    out->bounce_rules = &b->bounce_rules;
    out->cancel_rules = &b->cancel_rules;
    out->rbeat_rules = &b->rbeat_rules;
    out->chain_off_rules = &b->chain_off_rules;
    out->from_rules = &b->from_rules;
    out->pds_data = &b->pds_data;
    out->atck_gauge_tbl = &b->atck_gauge_tbl;
    out->whiffs = &b->effective_whiffs;
    out->overrides = b->overrides;
    return true;
}

/* The hit data of the saved baseline (what the files hold), or NULL before a load. */
const HitDataVec *app_saved_hit_data(const App *app)
{
    return app->saved_baseline ? &app->saved_baseline->hit_data : NULL;
}

void app_snapshot_free(EditorSnapshot *snap)
{
    if (!snap) return;
    free(snap->name);
    size_t it = 0;
    const char *key;
    SmapVal sv;
    while (smap_next(&snap->sequences, &it, &key, &sv)) {
        c_data_seq_items_free(sv.p);
        free(sv.p);
    }
    smap_free(&snap->sequences);
    VEC_FREE(&snap->frame_boxes);
    VEC_FREE(&snap->hit_boxes);
    c_data_hit_data_free(&snap->hit_data);
    c_data_bounce_rules_free(&snap->bounce_rules);
    c_data_cancel_rules_free(&snap->cancel_rules);
    c_data_rbeat_rules_free(&snap->rbeat_rules);
    c_data_chain_off_rules_free(&snap->chain_off_rules);
    c_data_nml_from_rules_free(&snap->from_rules);
    c_data_pds_free(&snap->pds_data);
    VEC_FREE(&snap->atck_gauge_tbl);
    edited_whiffs_free(&snap->edited_whiffs);
    src_stage_ops_free(&snap->src_ops);
    source_image_free(snap->source);
    disk_image_free(&snap->disk);
    VEC_FREE(&snap->effective_whiffs);
    pyjson_free(snap->overrides);
    free(snap);
}

static const char *restore_verb = "Undo"; /* "Redo" while app_redo restores */

/* The files a Save of the state snap holds would write, beyond the data files every Save writes (absolute, under the
 * baseline's root): each shared source whose table in snap differs from the baseline's, the overrides file, each
 * source file whose bytes in snap's source image differ from the baseline's, and each special's whiff file snap has
 * an edit of. */
static StrList snapshot_writes(const App *app, const EditorSnapshot *snap)
{
    StrList out = {0};
    const EditorSnapshot *base = app->saved_baseline;
    if (!base || !base->disk.root) return out;
    const char *root = base->disk.root;
    StrList rels = {0};
    if (!bounce_equal(&snap->bounce_rules, &base->bounce_rules)) strlist_push(&rels, "src/pl_bounce.c");
    if (!cancel_equal(&snap->cancel_rules, &base->cancel_rules) || !rbeat_equal(&snap->rbeat_rules, &base->rbeat_rules) ||
        !chain_off_equal(&snap->chain_off_rules, &base->chain_off_rules) || !from_equal(&snap->from_rules, &base->from_rules))
        strlist_push(&rels, "src/pl_com.c");
    if (!c_data_pds_equal(&snap->pds_data, &base->pds_data)) strlist_push(&rels, "src/pl_pds.c");
    if (!intvec_equal(&snap->atck_gauge_tbl, &base->atck_gauge_tbl)) strlist_push(&rels, "src/pl_act.c");
    if (!json_same(snap->overrides, base->overrides)) {
        char ov[64];
        snprintf(ov, sizeof ov, "tools/move_editor/move_overrides/char_%02x.json", (unsigned)app->char_id);
        strlist_push(&rels, ov);
    }
    for (size_t i = 0; base->source && snap->source && i < base->source->files.n; i++) {
        const SourceImageFile *a = &base->source->files.v[i];
        if (!same_source_file(a, image_file(snap->source, a->path))) strlist_push(&rels, a->path);
    }
    for (size_t i = 0; i < rels.n; i++) {
        char *p = util_path_join(root, rels.v[i]);
        strlist_push(&out, p);
        free(p);
    }
    strlist_free(&rels);
    for (size_t i = 0; i < snap->edited_whiffs.n; i++)
        if (snap->edited_whiffs.v[i].file_path) strlist_push(&out, snap->edited_whiffs.v[i].file_path);
    const CharSourceData *cd = app->char_data;
    for (size_t i = 0; cd && i < cd->whiff_gauges.n && i < snap->effective_whiffs.n && i < base->effective_whiffs.n; i++)
        if (snap->effective_whiffs.v[i] != base->effective_whiffs.v[i] && cd->whiff_gauges.v[i].file_path)
            strlist_push(&out, cd->whiff_gauges.v[i].file_path);
    return out;
}

/* An undo or redo that changes the staged sources compares the disk with the saved baseline first (app_baseline.c):
 * outside changes to files that neither the pending edits nor the state the step brings back would write are accepted,
 * an outside change to a file one of them writes refuses the step and names the file. */
static bool restore_settles(App *app, const EditorSnapshot *snap)
{
    StrList also = snapshot_writes(app, snap), conflicts;
    AppSettle settled = app_baseline_settle(app, &also, &conflicts);
    strlist_free(&also);
    if (settled == APP_SETTLE_CONFLICT) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s refused: ", restore_verb);
        for (size_t i = 0; i < conflicts.n; i++) sb_printf(&sb, "%s%s", i ? ", " : "", conflicts.v[i]);
        sb_printf(&sb, " changed outside the editor, and this step or your unsaved edits write %s.",
                  conflicts.n == 1 ? "it" : "them");
        app_set_status(app, sb.s);
        sb_free(&sb);
        strlist_free(&conflicts);
        return false;
    }
    strlist_free(&conflicts);
    if (settled == APP_SETTLE_BROKEN || !app_source_baseline_matches(app)) {
        char msg[96];
        snprintf(msg, sizeof msg, "%s refused: the saved disk baseline changed outside the editor.", restore_verb);
        app_set_status(app, msg);
        return false;
    }
    return true;
}

/* Restore the staged source state first. Failure must not consume undo history
 * or apply any part of the character snapshot. */
static bool restore_stage(App *app, const EditorSnapshot *snap)
{
    if (!app->src_stage) return true;
    bool rebase = snap->source_generation != app->source_generation;
    if (!rebase && src_stage_ops_equal(app->src_stage->ops.v, app->src_stage->ops.n,
                                       snap->src_ops.v, snap->src_ops.n)) return true;
    if (!restore_settles(app, snap)) return false;
    SrcOp *ops = NULL;
    size_t n = 0;
    StrList owned = {0};
    if (rebase) {
        const SourceImage *base = app->saved_baseline ? app->saved_baseline->source : NULL;
        if (!base || !snap->source) {
            app_set_status(app, "Undo refused: the source baseline changed outside the editor.");
            return false;
        }
        ops = util_xcalloc(base->files.n, sizeof *ops);
        for (size_t i = 0; i < base->files.n; i++) {
            const SourceImageFile *a = &base->files.v[i], *b = image_file(snap->source, a->path);
            if (same_source_file(a, b)) continue;
            if (!b || !a->bytes || !b->bytes) {
                strlist_free(&owned);
                free(ops);
                app_set_status(app, "Undo refused: a source file's presence changed.");
                return false;
            }
            char hash[65];
            sha256_hex_of(a->bytes, a->len, hash);
            StrBuf image;
            sb_init(&image);
            sb_puts(&image, hash);
            sb_putc(&image, '\n');
            sb_putn(&image, (const char *)b->bytes, b->len);
            strlist_push(&owned, image.s);
            sb_free(&image);
            ops[n] = SRC_OP("restore-file", a->path);
            ops[n++].macro = owned.v[owned.n - 1];
        }
    } else {
        n = snap->src_ops.n;
        ops = n ? util_xmalloc(n * sizeof *ops) : NULL;
        for (size_t i = 0; i < n; i++) ops[i] = snap->src_ops.v[i].op;
    }
    SrcPatchErr err = {0};
    bool ok = src_stage_reset(app->src_stage, ops, n, &err);
    free(ops);
    strlist_free(&owned);
    if (!ok) app_set_status(app, err.msg ? err.msg : "Could not restore staged sources.");
    src_patch_err_free(&err);
    return ok;
}

static bool sequence_equal(const SeqItemVec *a, const SeqItemVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const SeqItem *x = &a->v[i], *y = &b->v[i];
        if (x->kind != y->kind) return false;
        if (x->kind == SEQ_ITEM_FRAME &&
            (memcmp(&x->frame, &y->frame, offsetof(CGFrame, is_ef)) || x->frame.is_ef != y->frame.is_ef)) return false;
        if (x->kind == SEQ_ITEM_NEXT && !same_text(x->target, y->target)) return false;
        if (x->kind == SEQ_ITEM_RAW && x->value != y->value) return false;
    }
    return true;
}

static bool data_equal(const CharSourceData *cd, const EditorSnapshot *base)
{
    if (smap_len(&cd->sequences) != smap_len(&base->sequences)) return false;
    size_t it = 0;
    const char *key;
    SmapVal v, b;
    while (smap_next(&cd->sequences, &it, &key, &v)) {
        const CharSequence *seq = v.p;
        if (!smap_get(&base->sequences, key, &b) || !sequence_equal(&seq->items, b.p)) return false;
    }
    if (!same_bytes(cd->frame_boxes.v, cd->frame_boxes.n * sizeof(FrameBox),
                    base->frame_boxes.v, base->frame_boxes.n * sizeof(FrameBox)) ||
        !same_bytes(cd->hit_boxes.v, cd->hit_boxes.n * sizeof(HitBox),
                    base->hit_boxes.v, base->hit_boxes.n * sizeof(HitBox)) ||
        cd->hit_data.n != base->hit_data.n) return false;
    for (size_t i = 0; i < cd->hit_data.n; i++)
        if (memcmp(cd->hit_data.v[i].v, base->hit_data.v[i].v, sizeof cd->hit_data.v[i].v) ||
            !same_text(cd->hit_data.v[i].comment, base->hit_data.v[i].comment)) return false;
    return true;
}

static bool bounce_equal(const BounceVec *a, const BounceVec *b)
{
    if (a->n != b->n) return false;
    /* Compare per-key rule order, ignoring reorderings between independent keys. */
    for (size_t i = 0; i < a->n; i++) {
        const BounceRule *x = &a->v[i];
        size_t ordinal = 0, j = 0;
        for (size_t k = 0; k < i; k++)
            if (a->v[k].pl_type == x->pl_type && a->v[k].atck_no == x->atck_no) ordinal++;
        for (; j < b->n; j++)
            if (b->v[j].pl_type == x->pl_type && b->v[j].atck_no == x->atck_no && !ordinal--) break;
        if (j == b->n) return false;
        const BounceRule *y = &b->v[j];
        if (x->need_air != y->need_air || x->prop != y->prop || x->no_fly_screen != y->no_fly_screen ||
            x->height != y->height || !same_text(x->comment, y->comment)) return false;
        for (int s = 0; s < 4; s++) { /* air_hit_rules' two versions, then ground_hit_rules' */
            const BounceAir *p = s < 2 ? &x->air[s] : &x->ground[s - 2], *q = s < 2 ? &y->air[s] : &y->ground[s - 2];
            if (!p->on != !q->on) return false;
            if (!p->on) continue;
            if (p->down != q->down || !p->launch != !q->launch) return false;
            if (p->launch && (p->vector != q->vector || p->power != q->power)) return false;
        }
    }
    return true;
}

static bool cancel_equal(const CancelVec *a, const CancelVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const CancelRule *x = &a->v[i], *y = &b->v[i];
        if (x->pl_type != y->pl_type || x->act_kind != y->act_kind || x->move_id != y->move_id ||
            x->flags != y->flags || x->vers != y->vers || !same_text(x->comment, y->comment)) return false;
    }
    return true;
}

static bool rbeat_equal(const RbeatVec *a, const RbeatVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const RbeatRule *x = &a->v[i], *y = &b->v[i];
        if (x->pl_type != y->pl_type || x->pct != y->pct || !same_text(x->comment, y->comment)) return false;
    }
    return true;
}

static bool chain_off_equal(const ChainOffVec *a, const ChainOffVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (a->v[i].pl_type != b->v[i].pl_type || !same_text(a->v[i].comment, b->v[i].comment)) return false;
    return true;
}

static bool from_equal(const NmlFromVec *a, const NmlFromVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const NmlFromRule *x = &a->v[i], *y = &b->v[i];
        if (x->pl_type != y->pl_type || x->tgt != y->tgt || x->dirs != y->dirs || x->src != y->src ||
            !same_text(x->comment, y->comment)) return false;
    }
    return true;
}

void app_recompute_dirty(App *app)
{
    const EditorSnapshot *base = app->saved_baseline;
    app_changes_invalidate(app);
    if (!base || !app->char_data) return;
    app->dirty_data = !data_equal(app->char_data, base);
    app->bounce_dirty = !bounce_equal(&app->bounce_rules, &base->bounce_rules);
    app->cancel_dirty = !cancel_equal(&app->cancel_rules, &base->cancel_rules);
    app->rbeat_dirty = !rbeat_equal(&app->rbeat_rules, &base->rbeat_rules);
    app->chain_dirty = !chain_off_equal(&app->chain_off_rules, &base->chain_off_rules);
    app->from_dirty = !from_equal(&app->from_rules, &base->from_rules);
    app->pds_dirty = !c_data_pds_equal(&app->pds_data, &base->pds_data);
    app->normal_whiff_dirty = !same_bytes(app->atck_gauge_tbl.v, app->atck_gauge_tbl.n * sizeof(int64_t),
                                         base->atck_gauge_tbl.v, base->atck_gauge_tbl.n * sizeof(int64_t));
    for (size_t i = 0; i < app->edited_whiffs.n; ) {
        AppEditedWhiff *w = &app->edited_whiffs.v[i];
        if (w->entry && w->amount == w->entry->amount) {
            free(w->file_path);
            memmove(w, w + 1, (--app->edited_whiffs.n - i) * sizeof *w);
        } else i++;
    }
    app->dirty_src_c = app->bounce_dirty || app->cancel_dirty || app->rbeat_dirty || app->chain_dirty || app->from_dirty ||
                       app->pds_dirty || app->normal_whiff_dirty ||
                       app->edited_whiffs.n || (app->src_stage && app->src_stage->ops.n);
}

static void undo_set_entry(App *app, const EdMove *em, const McMove *mv, const char *vkey)
{
    char *k = util_xstrdup(vkey);
    free(app->current_version_key);
    app->current_version_key = k;
    app->current_editor_move = em;
    app->current_move = mv;
}

bool app_restore_snapshot(App *app, const EditorSnapshot *snap)
{
    if (!app || !app->char_data || !snap || snap->char_id != app->char_id) return false;
    bool refresh_src = app->src_stage &&
        (snap->source_generation != app->source_generation ||
         !src_stage_ops_equal(app->src_stage->ops.v, app->src_stage->ops.n,
                              snap->src_ops.v, snap->src_ops.n));
    if (!restore_stage(app, snap)) return false;
    CharSourceData *cd = app->char_data;
    app_stop_play(app);

    size_t it = 0;
    const char *key;
    SmapVal sv;
    while (smap_next(&snap->sequences, &it, &key, &sv)) {
        SmapVal dst_v;
        if (smap_get(&cd->sequences, key, &dst_v)) {
            CharSequence *seq = dst_v.p;
            const SeqItemVec *src_items = sv.p;
            SeqItemVec copy = c_data_seq_items_copy(src_items->v, src_items->n);
            c_data_seq_items_free(&seq->items);
            seq->items = copy;
        }
    }

    FrameBoxVec fb_copy = c_data_frame_boxes_copy(snap->frame_boxes.v, snap->frame_boxes.n);
    VEC_FREE(&cd->frame_boxes);
    cd->frame_boxes = fb_copy;

    HitBoxVec hb_copy = c_data_hit_boxes_copy(snap->hit_boxes.v, snap->hit_boxes.n);
    VEC_FREE(&cd->hit_boxes);
    cd->hit_boxes = hb_copy;

    HitDataVec hd_copy = c_data_hit_data_copy(snap->hit_data.v, snap->hit_data.n);
    c_data_hit_data_free(&cd->hit_data);
    cd->hit_data = hd_copy;

    BounceVec br_copy = c_data_bounce_rules_copy(snap->bounce_rules.v, snap->bounce_rules.n);
    c_data_bounce_rules_free(&app->bounce_rules);
    app->bounce_rules = br_copy;

    CancelVec cr_copy = c_data_cancel_rules_copy(snap->cancel_rules.v, snap->cancel_rules.n);
    c_data_cancel_rules_free(&app->cancel_rules);
    app->cancel_rules = cr_copy;

    RbeatVec rb_copy = c_data_rbeat_rules_copy(snap->rbeat_rules.v, snap->rbeat_rules.n);
    c_data_rbeat_rules_free(&app->rbeat_rules);
    app->rbeat_rules = rb_copy;

    ChainOffVec co_copy = c_data_chain_off_rules_copy(snap->chain_off_rules.v, snap->chain_off_rules.n);
    c_data_chain_off_rules_free(&app->chain_off_rules);
    app->chain_off_rules = co_copy;

    NmlFromVec fr_copy = c_data_nml_from_rules_copy(snap->from_rules.v, snap->from_rules.n);
    c_data_nml_from_rules_free(&app->from_rules);
    app->from_rules = fr_copy;

    PdsData pds_copy = c_data_pds_copy(&snap->pds_data);
    c_data_pds_free(&app->pds_data);
    app->pds_data = pds_copy;

    IntVec tbl_copy = c_data_intvec_copy(snap->atck_gauge_tbl.v, snap->atck_gauge_tbl.n);
    VEC_FREE(&app->atck_gauge_tbl);
    app->atck_gauge_tbl = tbl_copy;

    AppEditedWhiffs ew_copy = {0};
    if (snap->source_generation == app->source_generation) {
        ew_copy = edited_whiffs_copy(&snap->edited_whiffs);
    } else {
        for (size_t i = 0; i < cd->whiff_gauges.n && i < snap->effective_whiffs.n; i++) {
            WhiffGaugeEntry *w = &cd->whiff_gauges.v[i];
            if (snap->effective_whiffs.v[i] != w->amount) {
                AppEditedWhiff edit = {util_xstrdup(w->file_path), w->line_no, w, snap->effective_whiffs.v[i]};
                VEC_PUSH(&ew_copy, edit);
            }
        }
    }
    edited_whiffs_free(&app->edited_whiffs);
    app->edited_whiffs = ew_copy;

    app_recompute_dirty(app);
    app->selected_box_slot = canonical_box_slot(snap->box_slot);

    if (refresh_src) app_refresh_src_panels(app, false);

    if (snap->overrides && (!app->overrides || !pyjson_equal(snap->overrides, app->overrides))) {
        PyJson *ov_copy = pyjson_copy(snap->overrides);
        pyjson_free(app->overrides);
        app->overrides = ov_copy;
        app_apply_overrides_to_page(app);
    }

    if (snap->has_action_ref) {
        /* the jump may map the state to another entry (shared states): the move being edited keeps the strip it had */
        const EdMove *keep_em = app->current_editor_move;
        const McMove *keep_mv = app->current_move;
        char *keep_vk = util_xstrdup(app->current_version_key ? app->current_version_key : "*");
        app_jump_to_state(app, snap->action_group, snap->action_anim, false);
        if (keep_em != app->current_editor_move || keep_mv != app->current_move) {
            const EdMove *jump_em = app->current_editor_move;
            const McMove *jump_mv = app->current_move;
            char *jump_vk = util_xstrdup(app->current_version_key ? app->current_version_key : "*");
            undo_set_entry(app, keep_em, keep_mv, keep_vk);
            app_rebuild_strip(app);
            if (!app->strip_states.n) { /* the state is not part of that entry: the jump's choice stands */
                undo_set_entry(app, jump_em, jump_mv, jump_vk);
                app_rebuild_strip(app);
            } else {
                app_refresh_move_dropdown(app);
                app_refresh_version_dropdown(app);
            }
            free(jump_vk);
        }
        free(keep_vk);
        /* the jump shows frame 0 first, which may move selected_box_slot: put it back before syncing the real frame */
        app->selected_box_slot = canonical_box_slot(snap->box_slot);
    }

    size_t n_frames = 0;
    CGFrame **frs = app_current_frames(app, &n_frames);
    free(frs);
    if (n_frames) {
        int64_t last = (int64_t)n_frames - 1;
        app->current_frame_idx = snap->frame_idx < last ? snap->frame_idx : last;
    } else {
        app->current_frame_idx = snap->frame_idx;
    }
    app->current_tick_in_frame = 0;
    app->no_active_hit_data = snap->no_active_hit_data;
    app->current_atck_no = snap->atck_no;

    app_refresh_atck_dropdown(app);
    app_sync_frame_to_ui(app);
    app_sync_hit_data_to_ui(app);
    app_refresh_timeline(app);
    app_refresh_move_timeline(app);
    app_redraw_canvas(app);
    app_update_undo_buttons(app);
    app_refresh_attack_table(app);
    return true;
}

void app_push_undo(App *app, const char *name)
{
    if (!app) return;
    app_schedule_live_readout(app);
    EditorSnapshot *snap = app_capture_snapshot(app);
    if (!snap) return;
    app_snapshot_set_name(snap, name);
    VEC_PUSH(&app->undo_stack, snap);
    while (app->undo_stack.n > APP_UNDO_LIMIT) {
        EditorSnapshot *oldest = app->undo_stack.v[0];
        forget_burst_snap(app, oldest);
        app_snapshot_free(oldest);
        memmove(app->undo_stack.v, app->undo_stack.v + 1, (app->undo_stack.n - 1) * sizeof *app->undo_stack.v);
        app->undo_stack.n--;
    }
    clear_snapshots(app, &app->redo_stack);
    app_changes_invalidate(app);
    app_update_undo_buttons(app);
    app_refresh_statusbar_at_idle(app);
}

void app_snapshot_set_name(EditorSnapshot *snap, const char *name)
{
    if (!snap) return;
    free(snap->name);
    snap->name = name && *name ? util_xstrdup(name) : NULL;
}

const char *app_snapshot_name(const EditorSnapshot *snap)
{
    return snap && snap->name ? snap->name : "";
}

/* the short name of a box slot: "atk box", "atk box 2", "body box 0" ... "catch box 2", "push box" */
static void slot_name(char *out, size_t n, const char *slot)
{
    static const char *const names[][2] = {
        {"atck_box", "atk box"},       {"atck_box2", "atk box 2"},   {"body_box0", "body box 0"},
        {"body_box1", "body box 1"},   {"body_box2", "body box 2"},  {"body_box3", "body box 3"},
        {"catch_box", "catch box"},    {"catch_box2", "catch box 2"}, {"push_box", "push box"},
    };
    for (size_t i = 0; slot && i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(slot, names[i][0])) continue;
        snprintf(out, n, "%s", names[i][1]);
        return;
    }
    snprintf(out, n, "%s", slot && *slot ? slot : "box");
}

static char step_name[96]; /* the names below: valid until the next call (the Tk thread only) */

const char *app_undo_box_name(const char *verb, const char *slot)
{
    char s[32];
    slot_name(s, sizeof s, slot);
    snprintf(step_name, sizeof step_name, "%s%s%s", verb ? verb : "", verb && *verb ? " " : "", s);
    return step_name;
}

const char *app_undo_frame_name(const CGFrame *before, const CGFrame *after)
{
    static const struct {
        size_t off;
        const char *label;
    } fields[] = {
        {offsetof(CGFrame, ctr), "frame duration"},   {offsetof(CGFrame, spr), "frame sprite"},
        {offsetof(CGFrame, box), "frame box"},        {offsetof(CGFrame, atck), "frame attack flags"},
        {offsetof(CGFrame, flag1), "frame flag1"},    {offsetof(CGFrame, se), "frame sound"},
        {offsetof(CGFrame, zoom), "frame zoom"},      {offsetof(CGFrame, prio), "frame priority"},
        {offsetof(CGFrame, shadow), "frame shadow"},  {offsetof(CGFrame, prm), "frame sprite params"},
        {offsetof(CGFrame, ftype), "frame type"},     {offsetof(CGFrame, flag2), "frame flag2"},
        {offsetof(CGFrame, rival), "frame rival"},
    };
    for (size_t i = 0; before && after && i < sizeof fields / sizeof fields[0]; i++) {
        int64_t a, b;
        memcpy(&a, (const char *)before + fields[i].off, sizeof a);
        memcpy(&b, (const char *)after + fields[i].off, sizeof b);
        if (a != b) return fields[i].label;
    }
    return "frame fields";
}

const char *app_undo_hit_data_name(const HitData *before, const HitData *after)
{
    static const char *const labels[C_DATA_HIT_DATA_FIELDS] = {
        "damage", "damage type", "attack kind", "damage kind", "stun", "hit stop", "sandbag time", "sleep time",
        "vector", "power", "range", "hit mark", "score", "hit sound", "shc", "juggle", "range box 1", "range box 2",
        "hit flags", "unk 13", "guard time", "unk 15", "catch ng time", "abyss juggle", "hit count", "cpu answer",
        "unk 1a0", "unk 1a1",
    };
    const char *label = "fields";
    for (size_t i = 0; before && after && i < C_DATA_HIT_DATA_FIELDS; i++) {
        if (before->v[i] == after->v[i]) continue;
        label = labels[i];
        break;
    }
    if (!strcmp(label, "fields") && before && after &&
        strcmp(before->comment ? before->comment : "", after->comment ? after->comment : ""))
        label = "comment";
    snprintf(step_name, sizeof step_name, "hit row %s", label);
    return step_name;
}

const char *app_undo_op_name(const SrcOp *op)
{
    static const char *const kinds[][2] = {
        {"assist", "assist move"}, {"unison", "unison hyper"}, {"counter", "counter move"},
        {"offset", "assist offset"}, {"type", "assist type"}, {"timer", "assist timer"}, {"nml", "chain rules"},
    };
    const char *kind = op && op->kind ? op->kind : "";
    char *stem, *func;
    int axis;
    int64_t ordinal;
    if (!strcmp(kind, "shot") && src_stage_shot_key_parse(op->key, &stem, &func, &axis, &ordinal)) {
        /* "set Hadouken (LP) speed x to 7" */
        snprintf(step_name, sizeof step_name, "set %s speed %c to %g", op->macro ? op->macro : stem, axis ? 'y' : 'x',
                 op->value.is_float ? op->value.f : (double)op->value.i);
        free(stem);
        free(func);
        return step_name;
    }
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++)
        if (!strcmp(kind, kinds[i][0])) return kinds[i][1];
    snprintf(step_name, sizeof step_name, "%s%s%s", !strcmp(kind, "prop") ? "character" : kind,
             op && op->key ? " " : "", op && op->key ? op->key : "");
    return step_name;
}

/* "Undo: move atk box" (prefix "Undo"), or the prefix alone when name is "" */
static char *step_label(const char *prefix, const char *name)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s%s%s", prefix, *name ? ": " : "", name);
    return sb_take(&sb);
}

static void label_entry(App *app, const char *entry, const char *text)
{
    const char *menu;
    int index;
    if (!app_menu_entry(app, entry, &menu, &index)) return;
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    TKC(app->tk, menu, "entryconfigure", idx, "-label", text);
}

/* the toolbar button's tooltip: "Undo: move atk box." (prefix "Undo") and a blank line before the tip's own text,
 * which keeps its key hint; the prefix of the step before is taken off first */
static void label_tip(App *app, const char *button, const char *prefix, const char *text, const char *name)
{
    ToolTip *t = button && app->tips ? tooltip_of(app->tips, button) : NULL;
    if (!t) return;
    const char *cur = tooltip_text(t);
    char head[16];
    snprintf(head, sizeof head, "%s: ", prefix);
    const char *base = cur;
    if (util_startswith(cur, head)) {
        const char *p = strstr(cur, ".\n\n");
        base = p ? p + 3 : "";
    }
    StrBuf sb;
    sb_init(&sb);
    if (*name) sb_printf(&sb, "%s.\n\n%s", text, base);
    else sb_printf(&sb, "%s", base);
    tooltip_set_text(t, sb.s);
    sb_free(&sb);
}

void app_update_undo_buttons(App *app)
{
    if (!app) return;
    bool has_undo = app->undo_stack.n > 0;
    bool has_redo = app->redo_stack.n > 0;
    if (app->btn_undo) TKC(app->tk, app->btn_undo, "configure", "-state", has_undo ? "normal" : "disabled");
    if (app->btn_redo) TKC(app->tk, app->btn_redo, "configure", "-state", has_redo ? "normal" : "disabled");
    const char *undo_name = has_undo ? app_snapshot_name(app->undo_stack.v[app->undo_stack.n - 1]) : "";
    const char *redo_name = has_redo ? app_snapshot_name(app->redo_stack.v[app->redo_stack.n - 1]) : "";
    char *undo_label = step_label("Undo", undo_name), *redo_label = step_label("Redo", redo_name);
    label_entry(app, "undo", undo_label);
    label_entry(app, "redo", redo_label);
    label_tip(app, app->btn_undo, "Undo", undo_label, undo_name);
    label_tip(app, app->btn_redo, "Redo", redo_label, redo_name);
    free(undo_label);
    free(redo_label);
    app_menu_state(app, "undo", has_undo);
    app_menu_state(app, "redo", has_redo);
    app_refresh_statusbar(app);
}

/* "Undid: move atk box" (did "Undid"), or the old text of a step with no name */
static void did_status(App *app, const char *did, const char *name, const char *unnamed)
{
    if (!*name) {
        app_set_status(app, unnamed);
        return;
    }
    char *text = step_label(did, name);
    app_set_status(app, text);
    free(text);
}

void app_undo(App *app)
{
    if (!app || !app->char_data) return;
    if (!app->undo_stack.n) {
        app_set_status(app, "Nothing to undo.");
        return;
    }
    EditorSnapshot *cur = app_capture_snapshot(app);
    EditorSnapshot *snap = app->undo_stack.v[app->undo_stack.n - 1];
    char *name = util_xstrdup(app_snapshot_name(snap));
    in_flight = cur; /* an outside change accepted during the restore reaches it too */
    bool restored = app_restore_snapshot(app, snap);
    in_flight = NULL;
    if (!restored) {
        app_snapshot_free(cur);
        free(name);
        return;
    }
    app->undo_stack.n--;
    app_snapshot_set_name(cur, name); /* redo redoes the same step */
    if (cur) VEC_PUSH(&app->redo_stack, cur);
    forget_burst_snap(app, snap);
    app_snapshot_free(snap);
    app_update_undo_buttons(app);
    did_status(app, "Undid", name, "Undid last change.");
    free(name);
}

void app_redo(App *app)
{
    if (!app || !app->char_data) return;
    if (!app->redo_stack.n) {
        app_set_status(app, "Nothing to redo.");
        return;
    }
    EditorSnapshot *cur = app_capture_snapshot(app);
    EditorSnapshot *snap = app->redo_stack.v[app->redo_stack.n - 1];
    char *name = util_xstrdup(app_snapshot_name(snap));
    restore_verb = "Redo";
    in_flight = cur;
    bool restored = app_restore_snapshot(app, snap);
    restore_verb = "Undo";
    in_flight = NULL;
    if (!restored) {
        app_snapshot_free(cur);
        free(name);
        return;
    }
    app->redo_stack.n--;
    app_snapshot_set_name(cur, name); /* undo undoes the same step again */
    if (cur) VEC_PUSH(&app->undo_stack, cur);
    app_snapshot_free(snap);
    app_update_undo_buttons(app);
    did_status(app, "Redid", name, "Redid change.");
    free(name);
}

void app_discard_selected_action(App *app)
{
    if (!app || !app->char_data || !app->current_action || !app->saved_baseline) return;
    CharSourceData *cd = app->char_data;
    const ActionEntry *act = app->current_action;
    const EditorSnapshot *base = app->saved_baseline;
    app_push_undo(app, "discard action");

    /* Revert sequence frames */
    CharSequence *cur_seq = NULL;
    SmapVal cur_v;
    if (act->seq_name && smap_get(&cd->sequences, act->seq_name, &cur_v)) {
        cur_seq = cur_v.p;
        SmapVal base_v;
        if (smap_get(&base->sequences, act->seq_name, &base_v)) {
            const SeqItemVec *base_items = base_v.p;
            SeqItemVec copy = c_data_seq_items_copy(base_items->v, base_items->n);
            c_data_seq_items_free(&cur_seq->items);
            cur_seq->items = copy;
        }
    }

    /* Revert FrameBoxes & HitBoxes referenced by the restored (and current) sequence */
    IntVec fb_indices = {0};
    if (cur_seq) {
        for (size_t i = 0; i < cur_seq->items.n; i++) {
            if (cur_seq->items.v[i].kind == SEQ_ITEM_FRAME)
                intvec_add_unique(&fb_indices, cur_seq->items.v[i].frame.box);
        }
    }
    IntVec hb_indices = {0};
    for (size_t i = 0; i < fb_indices.n; i++) {
        int64_t fb_idx = fb_indices.v[i];
        if (fb_idx >= 0 && (size_t)fb_idx < base->frame_boxes.n && (size_t)fb_idx < cd->frame_boxes.n) {
            cd->frame_boxes.v[fb_idx] = base->frame_boxes.v[fb_idx];
            const FrameBox *fb = &cd->frame_boxes.v[fb_idx];
            int64_t slots[8] = {fb->atck_box,  fb->atck_box2, fb->body_box0, fb->body_box1,
                                fb->body_box2, fb->body_box3, fb->catch_box, 0};
            size_t n_slots = 7;
            if (fb->catch_box2 > 0 && fb->catch_box2 < 0x8000) slots[n_slots++] = fb->catch_box2;
            for (size_t j = 0; j < n_slots; j++) {
                int64_t hi = slots[j] & CONST_BOX_MASK;
                if (hi > 0) intvec_add_unique(&hb_indices, hi);
            }
        }
    }
    for (size_t i = 0; i < hb_indices.n; i++) {
        int64_t hb_idx = hb_indices.v[i];
        if (hb_idx >= 0 && (size_t)hb_idx < base->hit_boxes.n && (size_t)hb_idx < cd->hit_boxes.n)
            cd->hit_boxes.v[hb_idx] = base->hit_boxes.v[hb_idx];
    }
    VEC_FREE(&fb_indices);
    VEC_FREE(&hb_indices);

    /* Revert linked HitData and bounce rules */
    IntVec atck_ids = {0};
    for (size_t i = 0; i < act->atck_candidates.n; i++) intvec_add_unique(&atck_ids, act->atck_candidates.v[i]);
    if (!app->no_active_hit_data && app->current_atck_no >= 0 && (size_t)app->current_atck_no < cd->hit_data.n)
        intvec_add_unique(&atck_ids, app->current_atck_no);
    for (size_t i = 0; i < atck_ids.n; i++) {
        int64_t aid = atck_ids.v[i];
        if (aid >= 0 && (size_t)aid < base->hit_data.n && (size_t)aid < cd->hit_data.n) {
            HitData *dst = &cd->hit_data.v[aid];
            const HitData *src = &base->hit_data.v[aid];
            char *cmt = src->comment ? util_xstrdup(src->comment) : NULL;
            free(dst->comment);
            *dst = *src;
            dst->comment = cmt;
        }
        size_t w = 0;
        for (size_t j = 0; j < app->bounce_rules.n; j++) {
            BounceRule *r = &app->bounce_rules.v[j];
            if (r->pl_type == app->char_id && r->atck_no == aid) c_data_bounce_rule_free_text(r);
            else app->bounce_rules.v[w++] = *r;
        }
        app->bounce_rules.n = w;
        for (size_t j = 0; j < base->bounce_rules.n; j++) {
            const BounceRule *br = &base->bounce_rules.v[j];
            if (br->pl_type == app->char_id && br->atck_no == aid) {
                BounceRule copy = *br;
                copy.comment = br->comment ? util_xstrdup(br->comment) : NULL;
                copy.air_note = br->air_note ? util_xstrdup(br->air_note) : NULL;
                copy.ground_note = br->ground_note ? util_xstrdup(br->ground_note) : NULL;
                VEC_PUSH(&app->bounce_rules, copy);
            }
        }
    }
    VEC_FREE(&atck_ids);

    /* Revert whiff edits tied to this action */
    for (size_t i = 0; i < act->whiff_entries.n; i++) {
        const WhiffGaugeEntry *we = act->whiff_entries.v[i];
        if (!we || !we->file_path) continue;
        size_t w = 0;
        for (size_t j = 0; j < app->edited_whiffs.n; j++) {
            AppEditedWhiff *ew = &app->edited_whiffs.v[j];
            if (ew->file_path && !strcmp(ew->file_path, we->file_path) && ew->line_no == we->line_no)
                free(ew->file_path);
            else app->edited_whiffs.v[w++] = *ew;
        }
        app->edited_whiffs.n = w;
    }

    app->current_frame_idx = app_action_first_frame(app); /* the state that was reverted, not the strip's start */
    app->current_tick_in_frame = 0;
    app_recompute_dirty(app);
    app_refresh_atck_dropdown(app);
    app_sync_frame_to_ui(app);
    app_sync_hit_data_to_ui(app);
    app_refresh_timeline(app);
    app_refresh_move_timeline(app);
    app_redraw_canvas(app);
    app_refresh_attack_table(app);

    StrBuf msg;
    sb_init(&msg);
    sb_printf(&msg, "Discarded unsaved changes for [%02lld:%02lld] %s (Ctrl+Z to undo).", (long long)act->group,
              (long long)act->anim_idx, act->seq_name ? act->seq_name : "");
    app_set_status(app, msg.s);
    sb_free(&msg);
}

void app_undo_free(App *app)
{
    (void)app; /* the stacks and the baseline are app_vars_free's */
}
