/* hit_audit (lib/hit_audit.h) on the game's own source: each kind of finding is found by its shape, where the
 * source is known to have one. */
#include <stdlib.h>
#include <string.h>

#include "hit_audit.h"
#include "test.h"
#include "util.h"

void suite_hit_audit(void);

static const HaItem *find(const HaItems *items, HaKind kind, const char *what, const char *in_text)
{
    for (size_t i = 0; i < items->n; i++) {
        const HaItem *it = &items->v[i];
        if (it->kind == kind && !strcmp(it->what, what) && (!in_text || strstr(it->text, in_text) || !strcmp(it->func, in_text)))
            return it;
    }
    return NULL;
}

static bool has_name(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

static bool has_int(const HaInts *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

/* A table whose rows are in a file of their own (`#include "rules/NAME.h"` inside its initializer) is found as if it were
 * written in place, and each of its rows names the row file and its line there */
static void write_at(const char *root, const char *rel, const char *text)
{
    char *path = util_path_join(root, rel), *dir = util_xstrdup(path), *cut = strrchr(dir, '/');
    if (strrchr(dir, '\\') > cut) cut = strrchr(dir, '\\');
    if (cut) {
        *cut = '\0';
        if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    }
    if (!util_write_bytes(path, text, strlen(text))) util_die("cannot write %s", path);
    free(dir);
    free(path);
}

static void test_a_table_with_its_rows_in_an_include(void)
{
    char *root = util_path_join(test_tmp(), "hit_audit_include");
    write_at(root, "src/pl_bounce.c",
             "typedef struct SOFT_DOWN_RULE {\n\tUint8 pl_type;\n\tUint8 atck_no;\n} SOFT_DOWN_RULE;\n"
             "static const SOFT_DOWN_RULE soft_down_rules[] = {\n#include \"rules/soft_down_rules.h\"\n} ;\n");
    write_at(root, "src/rules/soft_down_rules.h",
             "\t/* SOFT_DOWN_RULES_BEGIN */\n\t{ PL_MORRIGAN, 0x30 },\n\t{ PL_MORRIGAN, 0x31 },\n\t/* SOFT_DOWN_RULES_END */\n");
    HitAudit *a = hit_audit_new(root);
    const HaItems *items = hit_audit_char(a, 0x03);
    const HaItem *it = find(items, HA_TABLE, "soft_down_rules", NULL);
    CHECK(it != NULL);
    if (it) {
        CHECK_STR_EQ(it->file, "src/rules/soft_down_rules.h");
        CHECK_INT_EQ(it->line, 2);
    }
    CHECK_INT_EQ(hit_audit_row_effects(a, 0x03, 0x31) & (1u << HA_EFFECT_SOFT_DOWN), 1u << HA_EFFECT_SOFT_DOWN);
    hit_audit_free(a);
    free(root);
}

void suite_hit_audit(void)
{
    HitAudit *a = hit_audit_new(test_root());

    /* dm_tbl: the push-back launches an opponent in the air as reaction 1 does; lying down has a handler of its own */
    CHECK_STR_EQ(hit_audit_handler(a, 0, 0), "dm_zuri");
    CHECK_STR_EQ(hit_audit_handler(a, 2, 0), "dm_buttobi");
    CHECK_INT_EQ(hit_audit_reaction_of(a, hit_audit_handler(a, 2, 0)), 1);
    CHECK_INT_EQ(hit_audit_reaction_of(a, hit_audit_handler(a, 3, 0)), -1);
    CHECK(hit_audit_handler(a, 0, 21) != NULL && hit_audit_handler(a, 0, 22) == NULL);

    /* code: Wolverine's Weapon X takes the opponent's ground recovery in its own routine */
    const HaItems *wolverine = hit_audit_char(a, 0x07);
    const HaItem *it = find(wolverine, HA_CODE, "ukemi_flag", "weapon_x_float_init");
    CHECK(it != NULL);
    if (it) {
        CHECK_STR_EQ(it->file, "src/s_pl07.c");
        CHECK(has_name(&it->family, "weapon_x_float_init"));
        CHECK(strstr(it->text, "em->ukemi_flag = 0") != NULL);
    }
    /* Hayato's chained knock away (row 0x4a) is a rule for the ground and one for the air: no code of his writes it */
    const HaItems *hayato = hit_audit_char(a, 0x12);
    CHECK(find(hayato, HA_CODE, "ukemi_flag", NULL) == NULL);
    it = find(hayato, HA_TABLE, "ground_hit_rules", "down 2");
    CHECK(it != NULL);
    if (it) CHECK_INT_EQ(it->atck_no, 0x4a);

    /* code tied to a hit row by what its family sets: Akuma's hold of the air Messatsu Gou Rasen (row 0x54) */
    const HaItems *akuma = hit_audit_char(a, 0x1e);
    it = find(akuma, HA_CODE, "recover_ng_flag", "pl1e_hold_em");
    CHECK(it != NULL);
    if (it) {
        CHECK(has_int(&it->atcks, 0x54));
        CHECK(hit_audit_item_applies(it, 0x54, NULL));
        CHECK(!hit_audit_item_applies(it, 0x00, NULL));
    }
    /* his light dive's hard knockdown (row 0x15) is the rule's alone: the code that set it again is gone */
    CHECK(find(akuma, HA_CODE, "ukemi_flag", "kuujin_hard_down") == NULL);
    CHECK(find(akuma, HA_CODE, "recover_ng_flag", "kuujin_hard_down") == NULL);

    /* a write to the function's own work is not a finding: no item names a pl_w-> line */
    for (size_t i = 0; i < akuma->n; i++)
        if (akuma->v[i].kind == HA_CODE) CHECK(strncmp(akuma->v[i].text, "pl_w->ukemi_flag", 16) != 0);

    /* tables: any table keyed by character and hit row, a row name read from the character's header */
    const HaItems *morrigan = hit_audit_char(a, 0x03);
    it = find(morrigan, HA_TABLE, "soft_down_rules", "Diagonal Soul Fist");
    CHECK(it != NULL);
    if (it) CHECK_INT_EQ(it->atck_no, 0x4d);
    it = find(morrigan, HA_TABLE, "catch_bounce_rules", "punch throw");
    CHECK(it != NULL);
    if (it) CHECK(strstr(it->text, "prop BOUNCE_PROP_GROUND") != NULL);
    CHECK(find(akuma, HA_TABLE, "hard_down_rules", "fall_spd 12.0f") != NULL);
    CHECK(find(akuma, HA_TABLE, "air_hit_rules", "down 2") != NULL);
    CHECK(hit_audit_table_edited("air_hit_rules") && hit_audit_table_edited("bounce_rules"));
    CHECK(hit_audit_table_edited("ground_hit_rules") && !hit_audit_table_edited("soft_down_rules"));

    /* engine: a line outside the character's files that names one of its hit rows */
    const HaItems *jugg = hit_audit_char(a, 0x29);
    it = find(jugg, HA_ENGINE, "pl29_at_headcrush", NULL);
    CHECK(it != NULL);
    if (it) {
        CHECK_STR_EQ(it->file, "src/pl_dmg.c");
        CHECK_INT_EQ(it->atck_no, 0x33);
    }

    /* attributes: at least one character's code gives an attack one */
    size_t attrs = 0;
    for (int64_t id = 0; id < 0x3b; id++) {
        const HaItems *c = hit_audit_char(a, id);
        for (size_t i = 0; i < c->n; i++)
            if (c->v[i].kind == HA_ATTR && strstr(c->v[i].what, "ATR_")) attrs++;
    }
    CHECK(attrs > 10);
    CHECK(hit_audit_char(a, 0x12) == hayato); /* kept: the first pointer is still the character's */

    /* the readout's text: the soft knockdown rule of Morrigan's 214HP, and nothing for a row with no finding whose
       reaction is the same in every stance */
    char *text = hit_audit_row_text(a, 0x03, 0x4d, 1, NULL);
    CHECK(strstr(text, "Rule table soft_down_rules, src/rules/soft_down_rules.h:") != NULL);
    free(text);
    text = hit_audit_row_text(a, 0x01, 0x7f, 1, NULL);
    CHECK(strstr(text, "Rule table") == NULL && strstr(text, "Move code") == NULL);
    free(text);

    /* the move list's view: every rule table of the source has a known effect (a new table fails here until
       hit_audit.c says what it does), and a row's effects are those of its tables */
    StrList tables = {0};
    hit_audit_tables(a, &tables);
    CHECK(tables.n >= 6);
    for (size_t i = 0; i < tables.n; i++) /* on a failure the table's name is the first text */
        test_check_str(__FILE__, __LINE__, hit_audit_table_effect(tables.v[i]) == HA_EFFECT_UNKNOWN ? tables.v[i] : "",
                       "", "a rule table with no effect listed in hit_audit.c", "none");
    strlist_free(&tables);
    CHECK_INT_EQ(hit_audit_table_effect("some_new_rules"), HA_EFFECT_UNKNOWN);
    CHECK_INT_EQ(hit_audit_row_effects(a, 0x03, 0x4d), 1u << HA_EFFECT_SOFT_DOWN);
    CHECK_INT_EQ(hit_audit_row_effects(a, 0x1e, 0x5b), (1u << HA_EFFECT_HARD_DOWN) | (1u << HA_EFFECT_NONE));
    CHECK_INT_EQ(hit_audit_row_effects(a, 0x00, 0x7f), 0);
    /* Hayato's row of air_hit_rules and of ground_hit_rules: tables the move list's builder reads itself */
    CHECK_INT_EQ(hit_audit_row_effects(a, 0x12, 0x4a), 1u << HA_EFFECT_NONE);

    CHECK(hit_audit_shared(test_root()) == hit_audit_shared(test_root()));

    /* PDS: no move that PDS counts has code of its own that writes what PDS takes from its hit (a failure names it) */
    for (int64_t id = 0; id < 0x3b; id++) {
        if (id >= 0x18 && id <= 0x1a) continue; /* Abyss */
        char *conflicts = hit_audit_pds_conflicts(a, id, -1);
        CHECK_STR_EQ(conflicts, "");
        free(conflicts);
    }
    hit_audit_free(a);
    test_a_table_with_its_rows_in_an_include();
}
