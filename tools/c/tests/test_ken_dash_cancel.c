/* Ken's dash cancels out of specials and hypers: the prices and the limits of include/pl27_dash.h, which
   src/s_pl27.c applies in the game. */
#include "../../../include/pl27_dash.h"
#include "test.h"

void suite_ken_dash_cancel(void);

/* A special costs a third of a level on hit and a level guarded; a hyper costs a level either way. */
static void test_prices(void)
{
    CHECK_INT_EQ(PL27_GAUGE_LEVEL, 144);
    CHECK_INT_EQ(pl27_dash_cost(0, PL27_DASH_COMBO), 48);
    CHECK_INT_EQ(pl27_dash_cost(0, PL27_DASH_GUARD), 144);
    CHECK_INT_EQ(pl27_dash_cost(1, PL27_DASH_COMBO), 144);
    CHECK_INT_EQ(pl27_dash_cost(1, PL27_DASH_GUARD), 144);
    /* outside a combo and a guard string (a Hadouken cancelled before it touches): the price on hit */
    CHECK_INT_EQ(pl27_dash_cost(0, PL27_DASH_FREE), 48);
    CHECK_INT_EQ(pl27_dash_cost(1, PL27_DASH_FREE), 144);
    /* three specials that hit cost the level one guarded special does */
    CHECK_INT_EQ(3 * pl27_dash_cost(0, PL27_DASH_COMBO), pl27_dash_cost(0, PL27_DASH_GUARD));
}

/* A guarding opponent makes it a guard string even while a combo counts. */
static void test_kind(void)
{
    CHECK_INT_EQ(pl27_dash_kind(0, 0), PL27_DASH_FREE);
    CHECK_INT_EQ(pl27_dash_kind(0, 1), PL27_DASH_COMBO);
    CHECK_INT_EQ(pl27_dash_kind(1, 0), PL27_DASH_GUARD);
    CHECK_INT_EQ(pl27_dash_kind(1, 1), PL27_DASH_GUARD);
}

/* Three dash cancels a combo: the fourth is refused until the count is cleared. */
static void test_combo_limit(void)
{
    unsigned char combo = 0, guard = 0, fr = 0;
    int i;

    for (i = 0; i < 3; i++) {
        CHECK(pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
        pl27_dash_add(PL27_DASH_COMBO, &combo, &guard, &fr);
    }
    CHECK_INT_EQ(combo, 3);
    CHECK_INT_EQ(guard, 0);
    CHECK(!pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
    combo = 0; /* the combo ended */
    CHECK(pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
}

/* The two counts don't spend each other, and a cancel outside both is never refused (it waits in the free count). */
static void test_counts_apart(void)
{
    unsigned char combo = 0, guard = 0, fr = 0;
    int i;

    pl27_dash_add(PL27_DASH_GUARD, &combo, &guard, &fr);
    CHECK(!pl27_dash_ok(PL27_DASH_GUARD, combo, guard));
    CHECK(pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
    for (i = 0; i < 3; i++) pl27_dash_add(PL27_DASH_COMBO, &combo, &guard, &fr);
    CHECK(!pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
    CHECK_INT_EQ(guard, 1);
    guard = 0;
    CHECK(pl27_dash_ok(PL27_DASH_GUARD, combo, guard));
    CHECK(!pl27_dash_ok(PL27_DASH_COMBO, combo, guard));

    for (i = 0; i < 10; i++) {
        CHECK(pl27_dash_ok(PL27_DASH_FREE, combo, guard));
        pl27_dash_add(PL27_DASH_FREE, &combo, &guard, &fr);
    }
    CHECK_INT_EQ(combo, 3);
    CHECK_INT_EQ(guard, 0);
    CHECK_INT_EQ(fr, 10); /* they wait in the free count */
}

/* The dash cancels counted under neither wait in the free count; once a frame pl27_dash_free_ck moves them. */
static void test_free(void)
{
    unsigned char combo, guard, fr;

    /* a guard string under way: into the guard count, and the guard string comes before the combo */
    combo = 0; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(0, 1, 1, &fr, &combo, &guard), PL27_FREE_GUARD);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(guard, 1); CHECK_INT_EQ(combo, 0);
    combo = 0; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(1, 1, 0, &fr, &combo, &guard), PL27_FREE_GUARD);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(guard, 1); CHECK_INT_EQ(combo, 0);
    /* a combo under way: into the combo count, with the shot out or gone */
    combo = 1; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(1, 0, 1, &fr, &combo, &guard), PL27_FREE_COMBO);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(combo, 2); CHECK_INT_EQ(guard, 0);
    combo = 0; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(1, 0, 0, &fr, &combo, &guard), PL27_FREE_COMBO);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(combo, 1);
    /* neither under way: dropped once no shot is out, kept while one is */
    combo = 0; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(0, 0, 0, &fr, &combo, &guard), PL27_FREE_OFF);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(combo, 0); CHECK_INT_EQ(guard, 0);
    combo = 0; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(0, 0, 1, &fr, &combo, &guard), PL27_FREE_NONE);
    CHECK_INT_EQ(fr, 1); CHECK_INT_EQ(combo, 0); CHECK_INT_EQ(guard, 0);
    /* a free count of 2 moves whole */
    combo = 0; guard = 0; fr = 2;
    CHECK_INT_EQ(pl27_dash_free_ck(1, 0, 1, &fr, &combo, &guard), PL27_FREE_COMBO);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(combo, 2);
    combo = 0; guard = 0; fr = 2;
    CHECK_INT_EQ(pl27_dash_free_ck(0, 1, 1, &fr, &combo, &guard), PL27_FREE_GUARD);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(guard, 2);
    /* a count that passes the limit after the move refuses the next cancel of its kind */
    combo = 2; guard = 0; fr = 2;
    CHECK(pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
    CHECK_INT_EQ(pl27_dash_free_ck(1, 0, 1, &fr, &combo, &guard), PL27_FREE_COMBO);
    CHECK_INT_EQ(combo, 4);
    CHECK(!pl27_dash_ok(PL27_DASH_COMBO, combo, guard));
    combo = 0; guard = 0; fr = 1;
    CHECK_INT_EQ(pl27_dash_free_ck(0, 1, 1, &fr, &combo, &guard), PL27_FREE_GUARD);
    CHECK(!pl27_dash_ok(PL27_DASH_GUARD, combo, guard));
    /* nothing waiting: nothing changes, whatever is under way */
    combo = 2; guard = 1; fr = 0;
    CHECK_INT_EQ(pl27_dash_free_ck(1, 1, 1, &fr, &combo, &guard), PL27_FREE_NONE);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(combo, 2); CHECK_INT_EQ(guard, 1);
    CHECK_INT_EQ(pl27_dash_free_ck(0, 0, 0, &fr, &combo, &guard), PL27_FREE_NONE);
    CHECK_INT_EQ(fr, 0); CHECK_INT_EQ(combo, 2); CHECK_INT_EQ(guard, 1);
}

/* At most three Hadoukens in a row dash-cancelled on whiff: only a Hadouken cancelled under neither a combo nor a
   guard string counts and is refused. */
static void test_hadou_row(void)
{
    int row;

    CHECK_INT_EQ(PL27_HADOU_ROW_MAX, 3);
    /* a Hadouken's free cancel: allowed at 0, 1, 2 and refused from 3 */
    for (row = 0; row < 3; row++) CHECK(pl27_hadou_row_ok(1, PL27_DASH_FREE, row));
    for (row = 3; row < 8; row++) CHECK(!pl27_hadou_row_ok(1, PL27_DASH_FREE, row));
    /* a Hadouken's combo or guard cancel follows those limits: allowed at any row */
    for (row = 0; row < 8; row++) {
        CHECK(pl27_hadou_row_ok(1, PL27_DASH_COMBO, row));
        CHECK(pl27_hadou_row_ok(1, PL27_DASH_GUARD, row));
    }
    /* another move's free cancel: allowed at any row */
    for (row = 0; row < 8; row++) CHECK(pl27_hadou_row_ok(0, PL27_DASH_FREE, row));
}

/* At most three Hadoukens chained into each other in a combo or a guard string: two cancels are allowed, the
   third is refused; a cancel under neither is not limited or counted. */
static void test_hadou_chain(void)
{
    unsigned char combo = 0, guard = 0;
    int n;

    CHECK_INT_EQ(PL27_HADOU_CHAIN_MAX, 3);
    /* COMBO and GUARD: allowed at 0 and 1, refused from 2; the other count means nothing */
    for (n = 0; n < 2; n++) {
        CHECK(pl27_hadou_chain_ok(PL27_DASH_COMBO, n, 0));
        CHECK(pl27_hadou_chain_ok(PL27_DASH_COMBO, n, 9));
        CHECK(pl27_hadou_chain_ok(PL27_DASH_GUARD, 0, n));
        CHECK(pl27_hadou_chain_ok(PL27_DASH_GUARD, 9, n));
    }
    for (n = 2; n < 8; n++) {
        CHECK(!pl27_hadou_chain_ok(PL27_DASH_COMBO, n, 0));
        CHECK(!pl27_hadou_chain_ok(PL27_DASH_GUARD, 0, n));
    }
    /* FREE is always allowed */
    for (n = 0; n < 8; n++) CHECK(pl27_hadou_chain_ok(PL27_DASH_FREE, n, n));
    /* add: COMBO and GUARD into their own counters, FREE into neither */
    pl27_hadou_chain_add(PL27_DASH_COMBO, &combo, &guard);
    CHECK_INT_EQ(combo, 1); CHECK_INT_EQ(guard, 0);
    pl27_hadou_chain_add(PL27_DASH_GUARD, &combo, &guard);
    CHECK_INT_EQ(combo, 1); CHECK_INT_EQ(guard, 1);
    pl27_hadou_chain_add(PL27_DASH_FREE, &combo, &guard);
    CHECK_INT_EQ(combo, 1); CHECK_INT_EQ(guard, 1);
    /* three Hadoukens in a combo: two cancels counted, then refused */
    combo = 0; guard = 0;
    CHECK(pl27_hadou_chain_ok(PL27_DASH_COMBO, combo, guard));
    pl27_hadou_chain_add(PL27_DASH_COMBO, &combo, &guard);
    CHECK(pl27_hadou_chain_ok(PL27_DASH_COMBO, combo, guard));
    pl27_hadou_chain_add(PL27_DASH_COMBO, &combo, &guard);
    CHECK(!pl27_hadou_chain_ok(PL27_DASH_COMBO, combo, guard));
    CHECK(pl27_hadou_chain_ok(PL27_DASH_GUARD, combo, guard));
}

/* The rise's first half, in whole gravity steps: the LP launches at 20, the HP at 32. */
static void test_rise_half(void)
{
    int s0 = PL27_JSHOURYUU_STEPS(0);
    int s1 = PL27_JSHOURYUU_STEPS(1);
    int s;

    CHECK_INT_EQ(s0, 20);
    CHECK_INT_EQ(s1, 32);
    CHECK_INT_EQ(pl27_rise_left(20), 210);
    for (s = 20; s >= 14; s--) CHECK(pl27_rise_half_ck(s, s0));
    for (s = 13; s >= 1; s--) CHECK(!pl27_rise_half_ck(s, s0));
    for (s = 32; s >= 23; s--) CHECK(pl27_rise_half_ck(s, s1));
    for (s = 22; s >= 1; s--) CHECK(!pl27_rise_half_ck(s, s1));
}

/* args: touched, air, hp, routine_2, hit_end, steps, steps0 */
static int ok(int touched, int air, int hp, int r2, int hit_end, int steps, int steps0)
{
    return pl27_shouryuu_dash_ok(touched, air, hp, r2, hit_end, steps, steps0);
}

/* 623LP: until he leaves the ground (routine_2 1 is the ground, 2 up, 3 down, 4 landed). */
static void test_shouryuu_lp_ground(void)
{
    CHECK(ok(1, 0, 0, 0, 0, 0, 0));
    CHECK(ok(1, 0, 0, 1, 0, 0, 0));
    CHECK(!ok(1, 0, 0, 2, 0, 0, 0));
    CHECK(!ok(1, 0, 0, 3, 0, 0, 0));
    CHECK(!ok(1, 0, 0, 4, 0, 0, 0));
    /* the air steps mean nothing on the ground */
    CHECK(!ok(1, 0, 0, 2, 0, 20, 20));
    /* a whiff: refused with everything else allowed */
    CHECK(!ok(0, 0, 0, 1, 0, 0, 0));
}

/* j623LP: on the ground of the start, and the first half of the rise. */
static void test_shouryuu_lp_air(void)
{
    int s0 = PL27_JSHOURYUU_STEPS(0);

    CHECK(ok(1, 1, 0, 1, 0, s0, s0));
    CHECK(ok(1, 1, 0, 2, 0, 20, s0));
    CHECK(ok(1, 1, 0, 2, 0, 14, s0));
    CHECK(!ok(1, 1, 0, 2, 0, 13, s0));
    CHECK(!ok(1, 1, 0, 2, 0, 1, s0));
    CHECK(!ok(1, 1, 0, 3, 0, 20, s0));
    CHECK(!ok(1, 1, 0, 4, 0, 20, s0));
    /* a whiff */
    CHECK(!ok(0, 1, 0, 1, 0, s0, s0));
    CHECK(!ok(0, 1, 0, 2, 0, 20, s0));
}

/* 623HP: once the first hit has touched, up to the frame before the second hit (hit_end), wherever he is. */
static void test_shouryuu_hp_ground(void)
{
    CHECK(ok(1, 0, 1, 1, 0, 0, 0));
    CHECK(ok(1, 0, 1, 2, 0, 0, 0));
    CHECK(ok(1, 0, 1, 3, 0, 0, 0));
    CHECK(!ok(1, 0, 1, 1, 1, 0, 0));
    CHECK(!ok(1, 0, 1, 2, 1, 0, 0));
    CHECK(!ok(1, 0, 1, 3, 1, 0, 0));
    /* a first hit that missed leaves no window: the second hit set up closes it, no touch never opens it */
    CHECK(!ok(0, 0, 1, 1, 0, 0, 0));
    CHECK(!ok(0, 0, 1, 2, 0, 0, 0));
    CHECK(!ok(0, 0, 1, 1, 1, 0, 0));
}

/* j623HP: the init (0x50) has no active frame, so its first hit is the first mark (56) and its second the next (57):
   the window runs from the 56's touch to the frame before 57 is set up (hit_end). The LP's half-rise limit does not apply. */
static void test_shouryuu_hp_air(void)
{
    int s1 = PL27_JSHOURYUU_STEPS(1);

    CHECK(ok(1, 1, 1, 2, 0, s1, s1));
    CHECK(ok(1, 1, 1, 2, 0, 22, s1));
    CHECK(ok(1, 1, 1, 2, 0, 3, s1));
    CHECK(ok(1, 1, 1, 3, 0, 0, s1));
    CHECK(!ok(1, 1, 1, 2, 1, s1, s1));
    CHECK(!ok(1, 1, 1, 3, 1, 0, s1));
    CHECK(!ok(0, 1, 1, 2, 0, s1, s1));
    CHECK(!ok(0, 1, 1, 1, 0, s1, s1));
}

void suite_ken_dash_cancel(void)
{
    test_rise_half();
    test_shouryuu_lp_ground();
    test_shouryuu_lp_air();
    test_shouryuu_hp_ground();
    test_shouryuu_hp_air();
    test_prices();
    test_kind();
    test_combo_limit();
    test_counts_apart();
    test_free();
    test_hadou_row();
    test_hadou_chain();
}
