/* Hover tooltips for Tk widgets and the apply_tooltips container walk, ported from tools/move_editor/tooltip.py.
 *
 * Where C differs from tooltip.py:
 * - tooltips_apply takes no variables dict; it infers the attribute name directly from any -textvariable / -variable
 *   created by tkc_var ("::mv::<attr>" or "::mv::<attr>.<n>" -> "<attr>").
 * - tooltips_apply walks every child returned by "winfo children" (Python's winfo_children skips non-tkinter internal
 *   windows such as combobox popdowns and menu tearoffs; none has matching text or variables). */
#ifndef MVC2EDITOR_TOOLTIP_H
#define MVC2EDITOR_TOOLTIP_H

#include <stdbool.h>
#include <stddef.h>

#include "tkc.h"

typedef struct Tips Tips;             /* TIP_COLORS and every widget's _mv_tooltip, for one Tkc */
typedef struct ToolTip ToolTip;       /* freed with its widget */
typedef struct PointerTip PointerTip; /* freed with its widget */

typedef struct {
    const char *key;
    const char *value;
} TooltipPair;

Tips *tips_new(Tkc *tk);    /* default colours from tooltip.py:9 */
void tips_free(Tips *tips); /* no Tk call; NULL allowed */
void tips_set_colors(Tips *tips, const char *bg, const char *fg);
/* show_tip_window: returns the path of the new toplevel under master (caller destroys it), malloc'ed. */
char *tips_show_window(Tips *tips, const char *master, const char *text, int x, int y, int wrap_px);

ToolTip *tooltip_new(Tips *tips, const char *widget, const char *text, int delay_ms, int wrap_px);
ToolTip *tooltip_attach(Tips *tips, const char *widget, const char *text); /* 400 ms, 340 px */
ToolTip *tooltip_of(const Tips *tips, const char *widget);               /* last ToolTip made for widget, or NULL */
bool tooltip_has(const Tips *tips, const char *widget);                  /* has a tooltip with non-empty text */
const char *tooltip_text(const ToolTip *t);
void tooltip_set_text(ToolTip *t, const char *text); /* a tip already shown is not redrawn */
void tooltip_set_delay(ToolTip *t, int delay_ms);
const char *tooltip_window(const ToolTip *t); /* NULL while no tip is shown */
void tooltip_hide(ToolTip *t);

PointerTip *pointer_tip_new(Tips *tips, const char *widget, int delay_ms, int wrap_px);
/* key NULL is Python's None. The key and text are copied. */
void pointer_tip_point(PointerTip *p, const char *key, const char *text, int x_root, int y_root);
void pointer_tip_hide(PointerTip *p);
const char *pointer_tip_text(const PointerTip *p);   /* "" when none */
const char *pointer_tip_window(const PointerTip *p); /* NULL while no tip is shown */
void pointer_tip_set_delay(PointerTip *p, int delay_ms);

const char *tooltip_field(const char *key); /* FIELD_TOOLTIPS.get(key) with "Read by:" lines, or NULL */
const char *tooltip_field_key(size_t i); /* the key of FIELD_TOOLTIPS[i] (the one list of keys), NULL from TOOLTIP_N_FIELDS on */
extern const size_t TOOLTIP_N_FIELDS;
bool tooltip_field_unknown(const char *key);
int tooltips_apply(Tips *tips, const char *container); /* returns how many tips were added */

extern const TooltipPair TOOLTIP_TEXT_TIPS[];
extern const size_t TOOLTIP_N_TEXT_TIPS;
extern const TooltipPair TOOLTIP_PREFIX_TIPS[];
extern const size_t TOOLTIP_N_PREFIX_TIPS;
extern const TooltipPair TOOLTIP_VAR_ALIASES[];
extern const size_t TOOLTIP_N_VAR_ALIASES;
extern const char *const TOOLTIP_UNKNOWN_FIELDS[];
extern const size_t TOOLTIP_N_UNKNOWN_FIELDS;

#endif
