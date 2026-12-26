/* The dummy and the contacts (stage 2 of the projectiles view, docs/superpowers/specs/2026-12-03-move-projectiles-view-
 * design.md): a standing Ryu at distance D in front of the attacker's start x, against which the shots' attack boxes are
 * tested on every pass of the run, the move's and the tail's. Real data only.
 *
 * Guile's Sonic Boom (character 0x21, a fireball that vanishes on its hit) connects later the further the dummy stands, its
 * track is the dummy-less one up to the contact and ends freed a few ticks after it; at a distance it never reaches, nothing
 * is found and every track equals the dummy-less preview's. Ryu's Shinkuu Hadouken (a beam of several works that hit every
 * seven ticks) is hit again and again and its tracks end as they do without the dummy. A move without shots (Ryu's Stand LP)
 * and the fighter's spans, total and countdowns of a move with shots are the dummy-less preview's. */
#include "move_preview.h"
#include "routine_run_effects.h"
#include "editor_data.h"
#include "calc_core.h"
#include "test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void suite_shot_contacts(void);

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
    FdPlDatCharData data;
} ScRows;

static bool rows_open(ScRows *g, int id)
{
    char *err = NULL;
    memset(g, 0, sizeof *g);
    calc_root_set(test_root());
    bool loaded = c_data_load_character(test_root(), id, &g->cd, &err);
    CHECK(loaded);
    free(err);
    err = NULL;
    if (!loaded) return false;
    char *od = move_catalog_override_dir(test_root());
    g->cat = move_catalog_build_catalog(test_root(), id, NULL, true, NULL, od, &err);
    free(od);
    CHECK(g->cat != NULL);
    free(err);
    err = NULL;
    if (!g->cat) { c_data_free(&g->cd); return false; }
    bool built = editor_data_build_editor_moves(test_root(), id, &g->cd, g->cat, NULL, NULL, &g->moves, &err);
    CHECK(built);
    free(err);
    frame_data_from_char_data(id, &g->cd, &g->data);
    return built;
}

static void rows_close(ScRows *g)
{
    frame_data_free(&g->data);
    editor_data_moves_free(&g->moves);
    if (g->cat) move_catalog_catalog_free(g->cat);
    c_data_free(&g->cd);
}

static const EdMove *rows_find(const ScRows *g, const char *category, const char *label_prefix)
{
    for (size_t i = 0; i < g->moves.n; i++)
        if (!strcmp(g->moves.v[i].category, category) && !strncmp(g->moves.v[i].label, label_prefix, strlen(label_prefix)))
            return &g->moves.v[i];
    return NULL;
}

/* d < 0: the ordinary build, no dummy asked for. */
static MovePreviewStatus build(const ScRows *g, const EdMove *m, float d, MovePreview *p)
{
    char *reason = NULL;
    MovePreviewStatus st = d < 0.0f ? move_preview_build_editor_status(test_root(), test_root(), &g->data, m, p, &reason)
                                    : move_preview_build_editor_status_dummy(test_root(), test_root(), &g->data, m, d, p, &reason);
    if (reason && st != MOVE_PREVIEW_MODELED) fprintf(stderr, "shot_contacts: %s: %s\n", m->label, reason);
    free(reason);
    return st;
}

static bool tick_eq(const MovePreviewShotTick *a, const MovePreviewShotTick *b)
{
    return a->tick == b->tick && a->row == b->row && a->box_no == b->box_no && a->x_known == b->x_known &&
           a->y_known == b->y_known && (!a->x_known || a->x == b->x) && (!a->y_known || a->y == b->y) && a->dir == b->dir &&
           a->scale_x_known == b->scale_x_known && a->scale_y_known == b->scale_y_known &&
           (!a->scale_x_known || a->scale_x == b->scale_x) && (!a->scale_y_known || a->scale_y == b->scale_y);
}

/* The ticks of two tracks up to preview tick limit are equal (limit < 0: all of them and the way the track ends). */
static bool shot_eq(const MovePreviewShot *a, const MovePreviewShot *b, int32_t limit)
{
    if (a->stem != b->stem || a->set_func != b->set_func || a->first_tick != b->first_tick) return false;
    size_t k = 0;
    for (; k < a->ticks.n && k < b->ticks.n; k++) {
        if (limit >= 0 && a->ticks.v[k].tick > limit) return true;
        if (!tick_eq(&a->ticks.v[k], &b->ticks.v[k])) return false;
    }
    if (limit >= 0) return true;
    return a->ticks.n == b->ticks.n && a->last_tick == b->last_tick && a->end == b->end && a->why == b->why;
}

static bool spans_eq(const MovePreview *a, const MovePreview *b)
{
    if (a->total != b->total || a->spans.n != b->spans.n || a->countdowns.n != b->countdowns.n ||
        a->separate_flash != b->separate_flash || a->forward != b->forward || a->neutral_jump != b->neutral_jump)
        return false;
    for (size_t i = 0; i < a->spans.n; i++) {
        const MovePreviewSpan *x = &a->spans.v[i], *y = &b->spans.v[i];
        if (x->group != y->group || x->anim != y->anim || x->row != y->row || x->first_tick != y->first_tick ||
            x->duration != y->duration)
            return false;
    }
    for (size_t i = 0; i < a->countdowns.n; i++) {
        const MovePreviewCountdown *x = &a->countdowns.v[i], *y = &b->countdowns.v[i];
        if (x->field != y->field || x->value != y->value || x->first_tick != y->first_tick || x->last_tick != y->last_tick ||
            x->set_line != y->set_line || x->end_line != y->end_line)
            return false;
    }
    return true;
}

/* The shot tick record of a track at a preview tick, or NULL. */
static const MovePreviewShotTick *shot_at(const MovePreviewShot *s, int32_t tick)
{
    for (size_t k = 0; k < s->ticks.n; k++)
        if (s->ticks.v[k].tick == tick) return &s->ticks.v[k];
    return NULL;
}

/* What every contact of every preview must satisfy: in tick order and inside the timeline, a track of the preview, a
 * tick on which the shot's position is known (a tick with an unknown position gives no test), a real box slot and number. */
static void check_contacts_wellformed(const MovePreview *p)
{
    CHECK(p->dummy.requested && p->dummy.from_run && p->dummy.placed && p->dummy.tested);
    CHECK(p->dummy.why == NULL);
    CHECK(p->dummy.y == 0.0f);
    CHECK_INT_EQ(p->dummy.box_no, 1); /* Ryu's standing frame box: every row of his loop 0:0 uses it */
    for (size_t i = 0; i < p->contacts.n; i++) {
        const MovePreviewContact *c = &p->contacts.v[i];
        CHECK(i == 0 || c->tick >= p->contacts.v[i - 1].tick);
        CHECK(c->tick >= 0 && c->tick < p->total + p->tail);
        CHECK(c->shot >= 0 && (size_t)c->shot < p->shots.n);
        CHECK(c->attack_slot == 1 || c->attack_slot == 2);
        CHECK(c->attack_box > 0);
        CHECK(c->body_slot >= 1 && c->body_slot <= 4);
        CHECK(c->body_box > 0);
        if (c->shot < 0 || (size_t)c->shot >= p->shots.n) continue;
        const MovePreviewShotTick *t = shot_at(&p->shots.v[c->shot], c->tick);
        CHECK(t != NULL);
        if (t) {
            CHECK(t->x_known && t->y_known);
            /* the boxes met, so the shot is within a few hundred units of the dummy */
            if (t->x_known) CHECK(fabsf(t->x - p->dummy.x) < 300.0f);
        }
    }
}

/* Guile's Sonic Boom at three distances, far away, and without the dummy. */
static void test_fireball(const ScRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Sonic Boom");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview off = {0};
    CHECK_INT_EQ(build(g, m, -1.0f, &off), MOVE_PREVIEW_MODELED);
    CHECK(!off.dummy.requested && off.contacts.n == 0);
    CHECK(off.shots.n >= 2);

    float dist[3] = {150.0f, move_preview_dummy_default_distance(), 600.0f};
    int32_t first[3] = {-1, -1, -1};
    for (int k = 0; k < 3; k++) {
        MovePreview p = {0};
        CHECK_INT_EQ(build(g, m, dist[k], &p), MOVE_PREVIEW_MODELED);
        check_contacts_wellformed(&p);
        CHECK(fabsf(p.dummy.distance - dist[k]) < 0.001f);
        CHECK_INT_EQ(p.shots.n, off.shots.n);
        /* the fighter is the ordinary run's: spans, total and countdowns of the dummy-less preview */
        CHECK(spans_eq(&p, &off));
        CHECK_INT_EQ(p.contacts.n, 1); /* a fireball that vanishes on its hit is hit once */
        if (p.contacts.n != 1 || p.shots.n != off.shots.n) { move_preview_free(&p); continue; }
        const MovePreviewContact *c = &p.contacts.v[0];
        first[k] = c->tick;
        const MovePreviewShot *s = &p.shots.v[c->shot], *so = &off.shots.v[c->shot];
        CHECK(s->stem && !strcmp(s->stem, "shl21_00"));
        /* the dummy-less track up to the contact; no other track changes */
        CHECK(shot_eq(s, so, c->tick));
        for (size_t i = 0; i < p.shots.n; i++)
            if ((int)i != c->shot) CHECK(shot_eq(&p.shots.v[i], &off.shots.v[i], -1));
        /* it vanishes on its hit: the track ends freed (not lost) a few ticks after the contact, well before the
         * dummy-less track's end (it flew on, off the screen) */
        CHECK_INT_EQ(s->end, RR_SHOT_FREED);
        CHECK(s->why == NULL);
        CHECK(s->last_tick > c->tick && s->last_tick <= c->tick + 30);
        CHECK(s->last_tick < so->last_tick);
        /* the contact is where the fireball arrives: it was farther from the dummy the tick before */
        const MovePreviewShotTick *at = shot_at(s, c->tick), *before = shot_at(s, c->tick - 1);
        CHECK(at != NULL && before != NULL);
        if (at && before && at->x_known && before->x_known)
            CHECK(fabsf(at->x - p.dummy.x) < fabsf(before->x - p.dummy.x));
        /* the default distance puts the dummy at player 2's round-start slot (src/pl_data_tbl.c:150-152), facing back */
        if (k == 1) {
            CHECK(fabsf(p.dummy.x - 128.0f * 1.6666666f) < 0.01f);
            CHECK_INT_EQ(p.dummy.dir, 0);
        }
        /* it stands D in front of where the fighter started */
        CHECK(p.fighter_pos.n >= 1 && p.fighter_pos.v[0].x_known);
        if (p.fighter_pos.n && p.fighter_pos.v[0].x_known) CHECK(fabsf(p.dummy.x - p.fighter_pos.v[0].x - dist[k]) < 0.01f);
        move_preview_free(&p);
    }
    /* a fireball connects later the further the dummy stands */
    CHECK(first[0] >= 0 && first[1] > first[0] && first[2] > first[1]);

    /* at a distance it never reaches: nothing is found and the whole preview is the dummy-less one */
    MovePreview far = {0};
    CHECK_INT_EQ(build(g, m, 3000.0f, &far), MOVE_PREVIEW_MODELED);
    CHECK(far.dummy.requested && far.dummy.from_run && far.dummy.placed && far.dummy.tested);
    CHECK_INT_EQ(far.contacts.n, 0);
    CHECK(spans_eq(&far, &off));
    CHECK_INT_EQ(far.tail, off.tail);
    CHECK_INT_EQ(far.shots.n, off.shots.n);
    for (size_t i = 0; i < far.shots.n && i < off.shots.n; i++) CHECK(shot_eq(&far.shots.v[i], &off.shots.v[i], -1));
    CHECK_INT_EQ(far.shots_anchor, off.shots_anchor);
    move_preview_free(&far);
    move_preview_free(&off);
}

/* Ryu's Shinkuu Hadouken: a beam of works that hit every seven ticks; it goes on through its hits. */
static void test_beam(const ScRows *g)
{
    const EdMove *m = rows_find(g, "Hypers", "Shinkuu Hadouken");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview off = {0}, p = {0}, near = {0};
    CHECK_INT_EQ(build(g, m, -1.0f, &off), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(build(g, m, move_preview_dummy_default_distance(), &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(build(g, m, 150.0f, &near), MOVE_PREVIEW_MODELED);
    check_contacts_wellformed(&p);
    check_contacts_wellformed(&near);
    CHECK(spans_eq(&p, &off));
    CHECK(spans_eq(&near, &off));
    CHECK(p.contacts.n >= 3);
    CHECK(near.contacts.n >= 3);
    CHECK_INT_EQ(p.shots.n, off.shots.n);
    CHECK_INT_EQ(near.shots.n, off.shots.n);
    if (p.contacts.n < 3 || near.contacts.n < 3 || p.shots.n != off.shots.n || near.shots.n != off.shots.n) goto done;
    /* a beam work met again and again: one shot with three contacts at one rhythm */
    bool multi = false;
    for (size_t i = 0; i < p.contacts.n && !multi; i++) {
        int32_t same[3], n = 0;
        for (size_t j = i; j < p.contacts.n && n < 3; j++)
            if (p.contacts.v[j].shot == p.contacts.v[i].shot) same[n++] = p.contacts.v[j].tick;
        if (n == 3 && same[1] - same[0] > 1 && same[2] - same[1] == same[1] - same[0]) multi = true;
    }
    CHECK(multi);
    /* the hits are the beam's (shl00_01), not a helper effect's; every track ends as it ends without the dummy, and
     * none is lost for the hit */
    for (size_t i = 0; i < p.contacts.n; i++) CHECK(!strcmp(p.shots.v[p.contacts.v[i].shot].stem, "shl00_01"));
    for (size_t i = 0; i < p.shots.n; i++) {
        CHECK(p.shots.v[i].end == off.shots.v[i].end);
        CHECK(p.shots.v[i].last_tick == off.shots.v[i].last_tick);
        CHECK(near.shots.v[i].end == off.shots.v[i].end);
        CHECK(near.shots.v[i].last_tick == off.shots.v[i].last_tick);
        CHECK(p.shots.v[i].end != RR_SHOT_LOST);
    }
    /* the beam reaches a near dummy sooner */
    int32_t first_p = p.contacts.v[0].tick, first_n = near.contacts.v[0].tick;
    for (size_t i = 0; i < p.contacts.n; i++) if (p.contacts.v[i].tick < first_p) first_p = p.contacts.v[i].tick;
    for (size_t i = 0; i < near.contacts.n; i++) if (near.contacts.v[i].tick < first_n) first_n = near.contacts.v[i].tick;
    CHECK(first_n < first_p);
done:
    move_preview_free(&off);
    move_preview_free(&p);
    move_preview_free(&near);
}

/* A move without shots: the preview with a dummy asked for is the one without, and has no contact. */
static void test_no_shots(const ScRows *g)
{
    const EdMove *m = rows_find(g, "Normals", "Stand LP");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview off = {0}, on = {0};
    CHECK_INT_EQ(build(g, m, -1.0f, &off), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(build(g, m, move_preview_dummy_default_distance(), &on), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(off.shots.n, 0);
    CHECK_INT_EQ(on.shots.n, 0);
    CHECK(spans_eq(&on, &off));
    CHECK_INT_EQ(on.tail, 0);
    CHECK_INT_EQ(on.contacts.n, 0);
    CHECK(on.dummy.requested && !on.dummy.from_run && !on.dummy.placed);
    CHECK(on.dummy.why != NULL);
    /* the request does not outlive its call */
    CHECK(!off.dummy.requested && off.dummy.why == NULL && off.contacts.n == 0);
    MovePreview again = {0};
    CHECK_INT_EQ(build(g, m, -1.0f, &again), MOVE_PREVIEW_MODELED);
    CHECK(!again.dummy.requested);
    CHECK(spans_eq(&again, &off));
    move_preview_free(&off);
    move_preview_free(&on);
    move_preview_free(&again);
}

void suite_shot_contacts(void)
{
    ScRows g;
    CHECK(fabsf(move_preview_dummy_default_distance() - 426.66666f) < 0.001f);
    if (rows_open(&g, 0x21)) {
        test_fireball(&g);
        rows_close(&g);
    }
    if (rows_open(&g, 0x00)) {
        test_beam(&g);
        test_no_shots(&g);
        rows_close(&g);
    }
}
