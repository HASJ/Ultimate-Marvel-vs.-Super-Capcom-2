/* Tests of lib/override_edit (tools/move_editor/override_edit.py): the five cases of OverrideEditTests of
 * tools/move_editor/test_editor.py, with the Python's literals.
 *
 * The Python builds its moves with editor_data.build_editor_moves (_moves_for), which has no C port the tests can use
 * yet; the OeMove literals here are the fields of those moves as the Python builds them (Ryu's Hadouken (LP), Stand LP,
 * first throw and first assist with an empty override file, Ryu's 6+HP with his file, Strider's Wall Dash with his).
 * The checks that rebuild the moves after a write (again.label, again.setup, again.props, describe(again), the
 * relabelled throw) need that builder and are left. Strider has no target combo, so the Python's combo branch does not
 * run; the case runs it on a made-up combo move instead (the _FakeRow pattern of the flags case). The override files
 * are only read: the writes go to copies in memory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "move_catalog.h"
#include "override_edit.h"
#include "pyjson.h"
#include "test.h"
#include "util.h"

void suite_override_edit(void);

static PyJson *J(const char *text)
{
    char *err = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &err);
    if (!v) util_die("override_edit test: bad literal %s: %s", text, err);
    return v;
}

#define SAME(over, text) same(__FILE__, __LINE__, (over), (text))
static void same(const char *f, int line, const PyJson *over, const char *text)
{
    PyJson *want = J(text);
    char *a = pyjson_dumps(over, -1, true, false), *b = pyjson_dumps(want, -1, true, false);
    if (pyjson_equal(over, want)) test_check(f, line, 1, "over == want");
    else test_check_str(f, line, a, b, "over", text);
    free(a);
    free(b);
    pyjson_free(want);
}

/* set_field with a str value: the ValueError's text (malloc'ed) or NULL, and *changed */
static char *set_s(const OeMove *em, PyJson *over, const char *field, const char *value, bool *changed)
{
    PyJson *v = pyjson_new_cstr(value);
    char *err = NULL;
    bool dummy;
    if (!changed) changed = &dummy;
    override_edit_set_field(em, over, field, v, changed, &err);
    pyjson_free(v);
    return err;
}

static char *set_b(const OeMove *em, PyJson *over, const char *field, bool value)
{
    PyJson *v = pyjson_new_bool(value);
    char *err = NULL;
    bool changed;
    override_edit_set_field(em, over, field, v, &changed, &err);
    pyjson_free(v);
    return err;
}

static int field_index(const char *field)
{
    for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++)
        if (!strcmp(override_edit_fields[i], field)) return i;
    util_die("override_edit test: no field %s", field);
    return -1;
}

/* the enabled fields in FIELDS order, joined by "," */
static char *enabled(const OeMove *em, const PyJson *over)
{
    OeFieldState f[OVERRIDE_EDIT_N_FIELDS];
    StrBuf sb;
    sb_init(&sb);
    override_edit_describe(em, over, f);
    for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++)
        if (f[i].enabled) sb_printf(&sb, "%s%s", sb.len ? "," : "", override_edit_fields[i]);
    override_edit_field_states_free(f);
    return sb_take(&sb);
}

static PyJson *load_over(int cid)
{
    char *dir = move_catalog_override_dir(test_root());
    PyJson *loaded = move_catalog_load_overrides(dir, cid), *copy = pyjson_copy(loaded); /* _mc_load: a deep copy */
    pyjson_free(loaded);
    free(dir);
    return copy;
}

static void test_special_name_properties_and_measure_hints(void)
{
    PyJson *rec = J("{\"kind\": \"spec\"}"), *over = pyjson_new_object();
    OeMove had = {"Hadouken (LP)", "236+LP", "sp_hadou:LP", "sp_hadou", "LP", false, rec};
    OeFieldState f[OVERRIDE_EDIT_N_FIELDS];
    bool ch;
    char *e;
    override_edit_describe(&had, over, f);
    for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++) CHECK(f[i].enabled);
    CHECK_STR_EQ(f[field_index("name")].text, "Hadouken"); /* no "(LP)": the page adds the version */
    override_edit_field_states_free(f);
    CHECK(!set_s(&had, over, "name", "Fireball", &ch) && ch);
    CHECK(!set_s(&had, over, "properties", "Foo, Bar", &ch) && ch);
    CHECK(!set_s(&had, over, "distance", "mid", &ch) && ch);
    CHECK(!set_s(&had, over, "setup", "air:3", &ch) && ch);
    CHECK(!set_s(&had, over, "setup", "air:3", &ch) && !ch); /* same value: nothing changed */
    SAME(over, "{\"moves\": {\"sp_hadou\": {\"name\": \"Fireball\", \"properties\": [\"Foo\", \"Bar\"], "
               "\"measure\": {\"LP\": {\"distance\": \"mid\", \"setup\": \"air:3\"}}}}}");
    e = set_s(&had, over, "distance", "far", NULL);
    CHECK_STR_EQ(e, "distance must be one of close, mid (or empty)");
    free(e);
    /* a setup holds only the tokens the harness reads (training_measure_fmt.h): a typo is refused and the field is not changed */
    e = set_s(&had, over, "setup", "close,airr:12", &ch);
    CHECK_STR_EQ(e, "setup: unknown setup token airr:12");
    CHECK(!ch);
    free(e);
    e = set_s(&had, over, "setup", "air:", &ch);
    CHECK_STR_EQ(e, "setup: setup token air: has no value");
    CHECK(!ch);
    free(e);
    SAME(over, "{\"moves\": {\"sp_hadou\": {\"name\": \"Fireball\", \"properties\": [\"Foo\", \"Bar\"], "
               "\"measure\": {\"LP\": {\"distance\": \"mid\", \"setup\": \"air:3\"}}}}}");
    {
        const char *fields[4] = {"name", "properties", "distance", "setup"}; /* emptied fields leave nothing behind */
        for (int i = 0; i < 4; i++) free(set_s(&had, over, fields[i], "", NULL));
    }
    SAME(over, "{}");
    pyjson_free(over);
    pyjson_free(rec);
}

static void test_flags_write_the_move_and_clear_the_measure_entry(void)
{
    PyJson *over = J("{\"moves\": {\"sp_x\": {\"measure\": {\"*\": {\"non_attack\": true, \"setup\": \"left\"}}}}}");
    PyJson *rec = J("{\"kind\": \"spec\"}"); /* _FakeRow("spec") */
    OeMove em = {"X", "236+P", "sp_x:*", "sp_x", "*", false, rec};
    OeFieldState f[OVERRIDE_EDIT_N_FIELDS];
    const PyJson *skip;
    override_edit_describe(&em, over, f);
    CHECK(f[field_index("non_attack")].flag); /* read from the shared measure entry */
    override_edit_field_states_free(f);
    free(set_b(&em, over, "non_attack", false));
    SAME(over, "{\"moves\": {\"sp_x\": {\"measure\": {\"*\": {\"setup\": \"left\"}}}}}");
    free(set_b(&em, over, "skip", true));
    skip = pyjson_obj_get(pyjson_obj_get(pyjson_obj_get(over, "moves"), "sp_x"), "skip");
    CHECK(skip && pyjson_type(skip) == PYJSON_BOOL && pyjson_get_bool(skip));
    pyjson_free(over);
    pyjson_free(rec);
}

static void test_normals_command_normals_throws_combos_and_assists(void)
{
    PyJson *norm_rec = J("{\"kind\": \"norm\"}"), *thr_rec = J("{\"kind\": \"throw\"}");
    PyJson *combo_rec = J("{\"kind\": \"combo\"}"), *over = pyjson_new_object(), *over5 = pyjson_new_object();
    OeMove norm = {"Stand LP", "5LP", "norm_5lp", "", "", false, norm_rec};
    OeMove thr = {"Air Throw", "j.4/6+HK", "throw_j_4_6_hk", "", "", false, thr_rec};
    OeMove asst = {"Shoryuken (H)", "alpha", "", "sp_shouryu", "HP", true, NULL};
    OeMove combo = {"Combo", "LP > LK", "combo_x", "", "", false, combo_rec}; /* made up: Strider has none */
    char *s, *e;
    s = enabled(&norm, over);
    CHECK_STR_EQ(s, "properties");
    free(s);
    e = set_s(&norm, over, "name", "x", NULL);
    CHECK_STR_EQ(e, "A normal's name is fixed (Stand LP, Crouch HK, ...).");
    free(e);
    free(set_s(&norm, over, "properties", "Sweep", NULL));
    SAME(over, "{\"normals_extra\": {\"5LP\": {\"properties\": [\"Sweep\"]}}}");
    free(set_s(&norm, over, "properties", "", NULL));
    SAME(over, "{}");

    free(set_s(&thr, over, "name", "Grab", NULL));
    SAME(over, "{\"throw_names\": {\"j.4/6+HK\": \"Grab\"}}");

    free(set_s(&asst, over, "name", "Dragon Punch", NULL));
    {
        PyJson *want = J("{\"alpha\": {\"name\": \"Dragon Punch\"}}");
        CHECK(pyjson_equal(pyjson_obj_get(over, "assists"), want));
        pyjson_free(want);
    }
    s = enabled(&asst, over);
    CHECK_STR_EQ(s, "name");
    free(s);

    free(set_s(&combo, over5, "name", "Plasma", NULL));
    SAME(over5, "{\"combo_name\": \"Plasma\"}");
    pyjson_free(over);
    pyjson_free(over5);
    pyjson_free(norm_rec);
    pyjson_free(thr_rec);
    pyjson_free(combo_rec);
}

static void test_command_normal_from_an_override_entry_and_follow_ups(void)
{
    PyJson *cmd_rec = J("{\"kind\": \"cmd\"}"), *fu_rec = J("{\"kind\": \"followup\"}");
    PyJson *over = load_over(0x00), *over5 = load_over(0x05); /* Ryu's file defines command_normals entries */
    OeMove cmd = {"Collarbone Breaker", "6+HP", "cmd_6_hp", "", "", false, cmd_rec};
    OeMove fu = {"Wall Dash", "[Wall] 4,6", "sp_kabe>wall_dash", "sp_kabe", "HP", false, fu_rec}; /* Kabe Hari Tsuki */
    OeFieldState f[OVERRIDE_EDIT_N_FIELDS];
    const PyJson *entry, *fus, *wd = NULL;
    char *s;
    override_edit_describe(&cmd, over, f);
    CHECK(f[field_index("input")].enabled && f[field_index("setup")].enabled && f[field_index("name")].enabled);
    override_edit_field_states_free(f);
    free(set_s(&cmd, over, "name", "Renamed", NULL));
    entry = override_edit_cmd_entry(&cmd, over);
    CHECK(entry != NULL);
    if (entry) CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(entry, "name")), "Renamed");

    s = enabled(&fu, over5); /* the Python compares a set; FIELDS order here */
    CHECK_STR_EQ(s, "name,properties,input,setup,non_attack,skip");
    free(s);
    override_edit_describe(&fu, over5, f);
    CHECK(!f[field_index("distance")].enabled);
    CHECK(f[field_index("non_attack")].flag);
    override_edit_field_states_free(f);
    for (int round = 0; round < 2; round++) {
        free(set_s(&fu, over5, "properties", round ? "" : "Dur:99F", NULL));
        fus = pyjson_obj_get(pyjson_obj_get(pyjson_obj_get(over5, "moves"), "sp_kabe"), "followups");
        wd = NULL;
        for (size_t i = 0; fus && i < pyjson_arr_len(fus) && !wd; i++) {
            const PyJson *id = pyjson_obj_get(pyjson_arr_get(fus, i), "id");
            if (id && pyjson_type(id) == PYJSON_STRING && !strcmp(pyjson_get_str(id), "wall_dash"))
                wd = pyjson_arr_get(fus, i);
        }
        CHECK(wd != NULL);
        if (!wd) continue;
        if (!round) {
            PyJson *want = J("[\"Dur:99F\"]");
            CHECK(pyjson_equal(pyjson_obj_get(wd, "properties"), want));
            pyjson_free(want);
        } else {
            CHECK(pyjson_obj_get(wd, "properties") == NULL);
        }
    }
    pyjson_free(over);
    pyjson_free(over5);
    pyjson_free(cmd_rec);
    pyjson_free(fu_rec);
}

static void test_traits(void)
{
    PyJson *over = pyjson_new_object();
    CHECK(override_edit_set_traits(over, "Fast\n\n  Weak to grabs \n"));
    {
        PyJson *want = J("[\"Fast\", \"Weak to grabs\"]");
        CHECK(pyjson_equal(pyjson_obj_get(over, "traits"), want));
        pyjson_free(want);
    }
    CHECK(!override_edit_set_traits(over, "Fast\nWeak to grabs"));
    CHECK(override_edit_set_traits(over, ""));
    SAME(over, "{}");
    pyjson_free(over);
}

void suite_override_edit(void)
{
    test_special_name_properties_and_measure_hints();
    test_flags_write_the_move_and_clear_the_measure_entry();
    test_normals_command_normals_throws_combos_and_assists();
    test_command_normal_from_an_override_entry_and_follow_ups();
    test_traits();
}
