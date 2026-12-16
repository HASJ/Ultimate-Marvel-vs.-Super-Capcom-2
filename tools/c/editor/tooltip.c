/* Lightweight hover tooltips and container walk, ported from tools/move_editor/tooltip.py. */
#include "tooltip.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Tips {
    Tkc *tk;
    char *bg;
    char *fg;
    StrMap by_widget; /* widget path -> latest ToolTip * */
    VEC(ToolTip *) all_tips;
    VEC(PointerTip *) all_ptips;
};

struct ToolTip {
    Tips *tips;
    char *widget;
    char *text;
    int delay_ms;
    int wrap_px;
    TkcTimer *timer;
    char *win;
};

struct PointerTip {
    Tips *tips;
    char *widget;
    int delay_ms;
    int wrap_px;
    char *key;
    char *text;
    int x;
    int y;
    TkcTimer *timer;
    char *win;
};

Tips *tips_new(Tkc *tk)
{
    Tips *tips = util_xcalloc(1, sizeof *tips);
    tips->tk = tk;
    tips->bg = util_xstrdup("#ffffe6");
    tips->fg = util_xstrdup("#1a1a1a");
    smap_init(&tips->by_widget);
    return tips;
}

void tips_free(Tips *tips)
{
    if (!tips) return;
    for (size_t i = 0; i < tips->all_tips.n; i++) tips->all_tips.v[i]->tips = NULL;
    for (size_t i = 0; i < tips->all_ptips.n; i++) tips->all_ptips.v[i]->tips = NULL;
    VEC_FREE(&tips->all_tips);
    VEC_FREE(&tips->all_ptips);
    smap_free(&tips->by_widget);
    free(tips->bg);
    free(tips->fg);
    free(tips);
}

void tips_set_colors(Tips *tips, const char *bg, const char *fg)
{
    free(tips->bg);
    free(tips->fg);
    tips->bg = util_xstrdup(bg);
    tips->fg = util_xstrdup(fg);
}

char *tips_show_window(Tips *tips, const char *master, const char *text, int x, int y, int wrap_px)
{
    Tkc *tk = tips->tk;
    const char *win = tkc_path(tk, master, "tip");
    TKC(tk, "toplevel", win);
    TKC(tk, "wm", "overrideredirect", win, "1");
    char geom[64];
    snprintf(geom, sizeof geom, "+%d+%d", x, y);
    TKC(tk, "wm", "geometry", win, geom);
    TKC_TRY(tk, "wm", "attributes", win, "-topmost", "1");
    char wrap[32];
    snprintf(wrap, sizeof wrap, "%d", wrap_px);
    const char *lbl = TKW(tk, "label", win, "lbl", "-text", text, "-justify", "left", "-wraplength", wrap,
                          "-background", tips->bg, "-foreground", tips->fg, "-relief", "solid", "-borderwidth", "1",
                          "-padx", "6", "-pady", "4", "-font", "{Segoe UI} 9");
    TKC(tk, "pack", lbl);
    return util_xstrdup(win);
}

/* ---- ToolTip ---- */

static void tip_show(void *ctx)
{
    ToolTip *t = ctx;
    if (!t->tips || t->win || !t->text[0]) return;
    Tkc *tk = t->tips->tk;
    int64_t rx = 0, ry = 0, h = 0;
    if (!TKC_TRY(tk, "winfo", "rootx", t->widget) || !tkc_result_int(tk, &rx)) return;
    if (!TKC_TRY(tk, "winfo", "rooty", t->widget) || !tkc_result_int(tk, &ry)) return;
    if (!TKC_TRY(tk, "winfo", "height", t->widget) || !tkc_result_int(tk, &h)) return;
    t->win = tips_show_window(t->tips, t->widget, t->text, (int)rx + 14, (int)(ry + h) + 4, t->wrap_px);
}

static bool tip_on_enter(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    ToolTip *t = ctx;
    if (!t->tips) return false;
    tkc_after_cancel(t->tips->tk, &t->timer);
    if (t->text[0]) tkc_after(t->tips->tk, &t->timer, t->delay_ms, tip_show, t);
    return false;
}

static bool tip_on_hide(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    tooltip_hide(ctx);
    return false;
}

static void tip_on_destroy(void *ctx)
{
    ToolTip *t = ctx;
    if (t->tips) {
        tkc_after_cancel(t->tips->tk, &t->timer);
        if (t->win) tkc_destroy(t->tips->tk, t->win);
        SmapVal v;
        if (smap_get(&t->tips->by_widget, t->widget, &v) && v.p == t) smap_del(&t->tips->by_widget, t->widget);
        for (size_t i = 0; i < t->tips->all_tips.n; i++) {
            if (t->tips->all_tips.v[i] == t) {
                t->tips->all_tips.v[i] = t->tips->all_tips.v[--t->tips->all_tips.n];
                break;
            }
        }
    }
    free(t->win);
    free(t->widget);
    free(t->text);
    free(t);
}

ToolTip *tooltip_new(Tips *tips, const char *widget, const char *text, int delay_ms, int wrap_px)
{
    ToolTip *t = util_xcalloc(1, sizeof *t);
    t->tips = tips;
    t->widget = util_xstrdup(widget);
    t->text = util_xstrdup(text ? text : "");
    t->delay_ms = delay_ms;
    t->wrap_px = wrap_px;
    smap_set(&tips->by_widget, widget, smap_val_p(t));
    VEC_PUSH(&tips->all_tips, t);
    tkc_bind(tips->tk, widget, "<Enter>", true, tip_on_enter, t);
    tkc_bind(tips->tk, widget, "<Leave>", true, tip_on_hide, t);
    tkc_bind(tips->tk, widget, "<ButtonPress>", true, tip_on_hide, t);
    tkc_on_destroy(tips->tk, widget, tip_on_destroy, t);
    return t;
}

ToolTip *tooltip_attach(Tips *tips, const char *widget, const char *text)
{
    return tooltip_new(tips, widget, text, 400, 340);
}

ToolTip *tooltip_of(const Tips *tips, const char *widget)
{
    SmapVal v;
    if (!tips || !widget || !smap_get(&tips->by_widget, widget, &v)) return NULL;
    return v.p;
}

bool tooltip_has(const Tips *tips, const char *widget)
{
    ToolTip *t = tooltip_of(tips, widget);
    return t && t->text[0] != '\0';
}

const char *tooltip_text(const ToolTip *t)
{
    return t->text;
}

void tooltip_set_text(ToolTip *t, const char *text)
{
    free(t->text);
    t->text = util_xstrdup(text ? text : "");
}

void tooltip_set_delay(ToolTip *t, int delay_ms)
{
    t->delay_ms = delay_ms;
}

const char *tooltip_window(const ToolTip *t)
{
    return t->win;
}

void tooltip_hide(ToolTip *t)
{
    if (t->tips) tkc_after_cancel(t->tips->tk, &t->timer);
    if (t->win) {
        if (t->tips) tkc_destroy(t->tips->tk, t->win);
        free(t->win);
        t->win = NULL;
    }
}

/* ---- PointerTip ---- */

static void ptip_show(void *ctx)
{
    PointerTip *p = ctx;
    if (!p->tips || p->win || !p->text[0]) return;
    p->win = tips_show_window(p->tips, p->widget, p->text, p->x, p->y, p->wrap_px);
}

static void ptip_on_destroy(void *ctx)
{
    PointerTip *p = ctx;
    if (p->tips) {
        tkc_after_cancel(p->tips->tk, &p->timer);
        if (p->win) tkc_destroy(p->tips->tk, p->win);
        for (size_t i = 0; i < p->tips->all_ptips.n; i++) {
            if (p->tips->all_ptips.v[i] == p) {
                p->tips->all_ptips.v[i] = p->tips->all_ptips.v[--p->tips->all_ptips.n];
                break;
            }
        }
    }
    free(p->win);
    free(p->widget);
    free(p->key);
    free(p->text);
    free(p);
}

PointerTip *pointer_tip_new(Tips *tips, const char *widget, int delay_ms, int wrap_px)
{
    PointerTip *p = util_xcalloc(1, sizeof *p);
    p->tips = tips;
    p->widget = util_xstrdup(widget);
    p->delay_ms = delay_ms;
    p->wrap_px = wrap_px;
    p->text = util_xstrdup("");
    VEC_PUSH(&tips->all_ptips, p);
    tkc_on_destroy(tips->tk, widget, ptip_on_destroy, p);
    return p;
}

void pointer_tip_point(PointerTip *p, const char *key, const char *text, int x_root, int y_root)
{
    if (!text || !text[0]) {
        pointer_tip_hide(p);
        return;
    }
    bool same_key = (!key && !p->key) || (key && p->key && !strcmp(key, p->key));
    if (same_key && !strcmp(text, p->text)) return;
    pointer_tip_hide(p);
    if (!p->tips) return;
    ToolTip *wide = tooltip_of(p->tips, p->widget);
    if (wide) tooltip_hide(wide);
    p->key = key ? util_xstrdup(key) : NULL;
    free(p->text);
    p->text = util_xstrdup(text);
    p->x = x_root + 14;
    p->y = y_root + 18;
    tkc_after(p->tips->tk, &p->timer, p->delay_ms, ptip_show, p);
}

void pointer_tip_hide(PointerTip *p)
{
    if (p->tips) tkc_after_cancel(p->tips->tk, &p->timer);
    if (p->win) {
        if (p->tips) tkc_destroy(p->tips->tk, p->win);
        free(p->win);
        p->win = NULL;
    }
    free(p->key);
    p->key = NULL;
    free(p->text);
    p->text = util_xstrdup("");
}

const char *pointer_tip_text(const PointerTip *p)
{
    return p->text;
}

const char *pointer_tip_window(const PointerTip *p)
{
    return p->win;
}

void pointer_tip_set_delay(PointerTip *p, int delay_ms)
{
    p->delay_ms = delay_ms;
}

/* ---- apply_tooltips ---- */

static bool is_label_or_btn_class(const char *cls)
{
    return !strcmp(cls, "TLabel") || !strcmp(cls, "Label") || !strcmp(cls, "TButton") ||
           !strcmp(cls, "Button") || !strcmp(cls, "TCheckbutton") || !strcmp(cls, "Checkbutton");
}

static bool is_label_class(const char *cls)
{
    return !strcmp(cls, "TLabel") || !strcmp(cls, "Label");
}

static bool is_input_class(const char *cls)
{
    return !strcmp(cls, "TEntry") || !strcmp(cls, "TSpinbox") || !strcmp(cls, "TCombobox") ||
           !strcmp(cls, "TCheckbutton") || !strcmp(cls, "TScale") || !strcmp(cls, "Entry") ||
           !strcmp(cls, "Spinbox") || !strcmp(cls, "Checkbutton") || !strcmp(cls, "Scale");
}

static char *widget_cget(Tkc *tk, const char *w, const char *opt)
{
    if (!TKC_TRY(tk, w, "cget", opt)) return util_xstrdup("");
    return util_xstrdup(tkc_result(tk));
}

static char *widget_var(Tkc *tk, const char *w)
{
    const char *opts[] = {"-textvariable", "-variable"};
    for (size_t i = 0; i < 2; i++) {
        if (TKC_TRY(tk, w, "cget", opts[i])) {
            const char *v = tkc_result(tk);
            if (v && v[0]) return util_xstrdup(v);
        }
    }
    return util_xstrdup("");
}

static const char *lookup_alias(const char *name)
{
    for (size_t i = 0; i < TOOLTIP_N_VAR_ALIASES; i++) {
        if (!strcmp(TOOLTIP_VAR_ALIASES[i].key, name)) return TOOLTIP_VAR_ALIASES[i].value;
    }
    return name;
}

static const char *tip_for_var(const char *var)
{
    if (!util_startswith(var, "::mv::")) return "";
    const char *s = var + 6;
    size_t len = strlen(s);
    const char *dot = strrchr(s, '.');
    if (dot && dot[1] != '\0') {
        bool all_digits = true;
        for (const char *p = dot + 1; *p; p++) {
            if (!isdigit((unsigned char)*p)) {
                all_digits = false;
                break;
            }
        }
        if (all_digits) len = (size_t)(dot - s);
    }
    char *attr = util_xstrndup(s, len);
    const char *name = util_startswith(attr, "var_") ? attr + 4 : attr;
    const char *key = lookup_alias(name);
    const char *res = "";
    /* key may point into attr, which is freed here: answer with the table's own copy of the key */
    if (tooltip_field(key)) {
        for (size_t i = 0; i < TOOLTIP_N_FIELDS; i++) {
            if (!strcmp(tooltip_field_key(i), key)) {
                res = tooltip_field_key(i);
                break;
            }
        }
    }
    free(attr);
    return res;
}

static const char *tip_for_text(const char *text)
{
    for (size_t i = 0; i < TOOLTIP_N_TEXT_TIPS; i++) {
        if (!strcmp(TOOLTIP_TEXT_TIPS[i].key, text)) return TOOLTIP_TEXT_TIPS[i].value;
    }
    for (size_t i = 0; i < TOOLTIP_N_PREFIX_TIPS; i++) {
        if (util_startswith(text, TOOLTIP_PREFIX_TIPS[i].key)) return TOOLTIP_PREFIX_TIPS[i].value;
    }
    return "";
}

static bool attach_key(Tips *tips, const char *w, const char *key)
{
    const char *text = tooltip_field(key);
    if (!text || !text[0] || tooltip_has(tips, w)) return false;
    tooltip_attach(tips, w, text);
    return true;
}

static void walk_apply(Tips *tips, const char *parent, int *added)
{
    Tkc *tk = tips->tk;
    TKC(tk, "winfo", "children", parent);
    StrList children = tkc_result_list(tk);
    char *last_key = util_xstrdup("");
    int n_inputs = 0;

    for (size_t i = 0; i < children.n; i++) {
        const char *w = children.v[i];
        TKC(tk, "winfo", "class", w);
        char *cls = util_xstrdup(tkc_result(tk));

        TKC(tk, "winfo", "children", w);
        StrList grand = tkc_result_list(tk);
        bool has_children = grand.n > 0;
        strlist_free(&grand);
        if (has_children) walk_apply(tips, w, added);

        char *var = widget_var(tk, w);
        const char *key = tip_for_var(var);
        char *two_buf = NULL;
        if (!key[0] && is_label_or_btn_class(cls)) {
            char *txt = widget_cget(tk, w, "-text");
            key = tip_for_text(txt);
            free(txt);
        }
        if (!key[0] && is_input_class(cls) && last_key[0]) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s_2", last_key);
            two_buf = sb_take(&sb);
            key = (n_inputs && tooltip_field(two_buf)) ? two_buf : last_key;
        }
        if (key[0] && attach_key(tips, w, key)) (*added)++;

        if (is_label_class(cls)) {
            char *txt = widget_cget(tk, w, "-text");
            const char *k = tip_for_text(txt);
            if (k[0]) {
                free(last_key);
                last_key = util_xstrdup(k);
                n_inputs = 0;
            }
            free(txt);
        } else if (is_input_class(cls)) {
            n_inputs++;
        }

        free(two_buf);
        free(var);
        free(cls);
    }
    free(last_key);
    strlist_free(&children);
}

int tooltips_apply(Tips *tips, const char *container)
{
    int added = 0;
    walk_apply(tips, container, &added);
    return added;
}
