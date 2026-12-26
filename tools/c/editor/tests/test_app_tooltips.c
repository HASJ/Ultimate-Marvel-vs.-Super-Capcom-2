/* Suite app_tooltips: the named fields of the Move workspace have a tooltip on their label and on their input. Ports
 * TooltipCoverageTests.test_the_named_fields_are_covered_on_label_and_input (tools/move_editor/test_tooltips.py).
 * The other cases of that class are in test_key_actions.c, test_app_assists.c and test_tooltip.c.
 *
 * Ryu (00) is loaded read only on a withdrawn root. Each label and each variable gets its own check: a label needs one
 * widget with that text and a tooltip; a variable needs at least one entry, spinbox or combobox bound to it. The
 * inputs' own tooltips are checked by test_every_widget_has_a_tooltip (test_key_actions.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "test.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_app_tooltips(void);

/* every widget under path, path included (the Python's walk) */
static void walk(Tkc *tk, const char *path, StrList *out)
{
    strlist_push(out, path);
    if (!TKC_TRY(tk, "winfo", "children", path)) return;
    StrList ch = tkc_result_list(tk);
    for (size_t i = 0; i < ch.n; i++) walk(tk, ch.v[i], out);
    strlist_free(&ch);
}

/* TooltipCoverageTests.test_the_named_fields_are_covered_on_label_and_input (tools/move_editor/test_tooltips.py) */
static void test_the_named_fields_are_covered_on_label_and_input(void)
{
    static const char *const LABELS[] = {"HitBox ID:", "Body3 Type:", "FrameBox:", "se:", "flag1:", "zoom:", "prio:",
                                         "shadow:", "prm:", "type:", "flag2:", "rival:", "ATK", "ATE", "NG", "Half-W:",
                                         "Half-H:", "Slot:", "Lift:", "Turned lift"};
    App *app = app_test_shared_get(0x00); /* the editor's own load of Ryu: no second one */
    if (app) {
        Tkc *tk = app->tk;
        TKC(tk, "update", "idletasks");
        StrList all = {0};
        walk(tk, ".", &all);
        char expr[200];
        for (size_t l = 0; l < sizeof LABELS / sizeof LABELS[0]; l++) {
            bool covered = false;
            for (size_t i = 0; i < all.n && !covered; i++)
                covered = TKC_TRY(tk, all.v[i], "cget", "-text") && !strcmp(tkc_result(tk), LABELS[l]) &&
                          tooltip_has(app->tips, all.v[i]);
            snprintf(expr, sizeof expr, "label \"%s\" has a tooltip", LABELS[l]);
            test_check(__FILE__, __LINE__, covered, expr);
        }
        const struct {
            const char *name, *var;
        } VARS[] = {{"var_hb_id", app->var_hb_id},
                    {"var_hb_body3_type", app->var_hb_body3_type},
                    {"var_fr_box", app->var_fr_box},
                    {"var_fr_se", app->var_fr_se},
                    {"var_fr_flag1", app->var_fr_flag1},
                    {"var_fr_zoom", app->var_fr_zoom},
                    {"var_fr_prio", app->var_fr_prio},
                    {"var_fr_shadow", app->var_fr_shadow},
                    {"var_fr_prm", app->var_fr_prm},
                    {"var_fr_type", app->var_fr_type},
                    {"var_fr_flag2", app->var_fr_flag2},
                    {"var_fr_rival", app->var_fr_rival},
                    {"var_hb_w", app->var_hb_w},
                    {"var_hb_h", app->var_hb_h},
                    {"var_hb_slot_disp", app->var_hb_slot_disp},
                    {"var_hb_lift", app->var_hb_lift}};
        for (size_t v = 0; v < sizeof VARS / sizeof VARS[0]; v++) {
            size_t inputs = 0;
            for (size_t i = 0; i < all.n; i++) {
                if (!TKC_TRY(tk, "winfo", "class", all.v[i])) continue;
                const char *cls = tkc_result(tk);
                if (strcmp(cls, "TEntry") && strcmp(cls, "TSpinbox") && strcmp(cls, "TCombobox")) continue;
                if (!TKC_TRY(tk, all.v[i], "cget", "-textvariable") || strcmp(tkc_result(tk), VARS[v].var)) continue;
                inputs++;
            }
            snprintf(expr, sizeof expr, "%s: an input is bound to it", VARS[v].name);
            test_check(__FILE__, __LINE__, inputs > 0, expr);
        }
        strlist_free(&all);
    }
    app_test_shared_end();
}

void suite_app_tooltips(void)
{
    test_the_named_fields_are_covered_on_label_and_input();
    app_test_shared_close();
}
