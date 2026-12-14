/* theme: tools/move_editor/theme.py (see theme.h). The two palettes, _configure_ttk and _configure_option_db are the
 * Python's, call for call and in its order: a Python tuple or list is one tkc_list word, a ttk "map" value the list
 * of its state and value pairs. */
#include "theme.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <windows.h>
#include <dwmapi.h>

#include "util.h"

/* MODES */
static const char *const theme_modes[] = {"follow", "light", "dark"};

/* LIGHT and DARK: one value per role and theme, in the Python's order (ROLES = tuple(LIGHT)). Roles used in more than
 * one place say where in the comment. */
#define THEME_TABLE(X) \
    X("bg", "#f0f0f0", "#202124") /* window and panel background */ \
    X("fg", "#1a1a1a", "#e8eaed") /* text */ \
    X("field_bg", "#ffffff", "#2b2d31") /* entries, spinboxes, comboboxes, lists, the trait text */ \
    X("field_fg", "#1a1a1a", "#e8eaed") \
    X("button_bg", "#e1e1e1", "#3a3d42") \
    X("border", "#a0a0a0", "#5a5d63") \
    X("select", "#0a64c8", "#2d6cdf") /* selected row / text background */ \
    X("select_fg", "#ffffff", "#ffffff") \
    X("muted", "#555555", "#9aa0a6") /* hints and secondary readouts */ \
    X("info", "#0a58ca", "#7cb7ff") /* computed readouts */ \
    X("info_dark", "#104e8b", "#8ab4f8") /* the move timing and cancel status lines */ \
    X("accent", "#a020c0", "#d58cf0") /* the throw / proximity note */ \
    X("warn", "#b02a37", "#f28b82") \
    X("focus", "#0b5fff", "#8ab4f8") /* the outline of the focused control */ \
    X("bad_bg", "#ffd0d0", "#6b1f1f") /* a field whose value cannot be used */ \
    X("bad_fg", "#600000", "#ffdada") \
    X("tip_bg", "#ffffe6", "#3c3f45") \
    X("tip_fg", "#1a1a1a", "#f1f3f4") \
    X("diff_bg", "#ffb3b3", "#ffb3b3") /* a column where [C] differs from [M] */ \
    X("diff_fg", "#111111", "#111111") \
    X("canvas_bg", "#f3f4f8", "#181a20") \
    X("grid", "#dde0e8", "#22252e") \
    X("ground", "#8892a6", "#4c566a") \
    X("axis", "#a3abbd", "#3b4252") \
    X("origin_fill", "#2e3440", "#eceff4") \
    X("origin_line", "#f3f4f8", "#181a20") \
    X("handle_fill", "#ffffff", "#ffffff") \
    X("range_box", "#6b7280", "#aaaaaa") \
    X("traj", "#d6336c", "#ff6b6b") \
    X("traj_arc", "#e8590c", "#ffa8a8") \
    X("traj_air", "#1c7ed6", "#4dabf7") \
    X("tl_bg", "#d9dce3", "#22252c") \
    X("tl_edge", "#8a8f9a", "#444444") \
    X("tl_text", "#ffffff", "#ffffff") \
    X("tl_cur", "#111111", "#ffffff") \
    X("tl_hit", "#d9383a", "#d9383a") \
    X("tl_ate", "#2f9e44", "#2f9e44") \
    X("tl_ng", "#e67700", "#e67700") \
    X("tl_atk", "#8f4a4b", "#8f4a4b") \
    X("tl_idle", "#495057", "#495057") \
    X("tl_invuln", "#00e5ff", "#00e5ff") \
    X("tl_spawn", "#ffd60a", "#ffd60a") \
    X("tl_throw", "#e040fb", "#e040fb") \
    X("tl_marker_edge", "#111111", "#111111")

#define THEME_ROLE(role, light, dark) role,
#define THEME_LIGHT(role, light, dark) light,
#define THEME_DARK(role, light, dark) dark,
const char *const THEME_ROLES[] = {THEME_TABLE(THEME_ROLE)};
const size_t THEME_N_ROLES = sizeof THEME_ROLES / sizeof *THEME_ROLES;
static const char *const theme_light_values[] = {THEME_TABLE(THEME_LIGHT)};
static const char *const theme_dark_values[] = {THEME_TABLE(THEME_DARK)};

static size_t role_index(const char *role)
{
    for (size_t i = 0; role && i < THEME_N_ROLES; i++)
        if (!strcmp(THEME_ROLES[i], role)) return i;
    util_die("theme: KeyError: '%s'", role ? role : "(null)");
}

const char *theme_light(const char *role)
{
    return theme_light_values[role_index(role)];
}

const char *theme_dark(const char *role)
{
    return theme_dark_values[role_index(role)];
}

/* ---- Windows ---- */

/* int(value) == 0 for the text of a string value: digits with an optional sign and spaces around */
static bool text_is_zero(const wchar_t *s, bool *is_int)
{
    while (iswspace(*s)) s++;
    if (*s == L'+' || *s == L'-') s++;
    const wchar_t *digits = s;
    bool zero = true;
    while (*s >= L'0' && *s <= L'9') {
        if (*s != L'0') zero = false;
        s++;
    }
    bool any = s > digits;
    while (iswspace(*s)) s++;
    *is_int = any && !*s;
    return *is_int && zero;
}

bool theme_windows_uses_dark(void)
{
    static const wchar_t path[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    static const wchar_t name[] = L"AppsUseLightTheme";
    DWORD type = 0, size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_ANY | RRF_NOEXPAND, &type, NULL, &size) != ERROR_SUCCESS)
        return false;
    if (type == REG_DWORD || type == REG_QWORD) {
        uint64_t v = 0;
        DWORD got = sizeof v;
        DWORD flags = type == REG_DWORD ? RRF_RT_REG_DWORD : RRF_RT_REG_QWORD;
        if (RegGetValueW(HKEY_CURRENT_USER, path, name, flags, NULL, &v, &got) != ERROR_SUCCESS) return false;
        return v == 0;
    }
    if (type == REG_SZ || type == REG_EXPAND_SZ) {
        DWORD got = size + sizeof(wchar_t);
        wchar_t *text = util_xcalloc(got / sizeof(wchar_t) + 1, sizeof(wchar_t));
        DWORD flags = RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND;
        LSTATUS st = RegGetValueW(HKEY_CURRENT_USER, path, name, flags, NULL, text, &got);
        bool is_int = false, zero = st == ERROR_SUCCESS && text_is_zero(text, &is_int);
        free(text);
        return zero;
    }
    return false;
}

bool (*theme_dwm_call)(uintptr_t hwnd, bool dark) = NULL;

static bool dwm_immersive_dark(uintptr_t hwnd, bool dark)
{
    BOOL value = dark ? TRUE : FALSE;
    HRESULT res = DwmSetWindowAttribute((HWND)hwnd, 20, &value, sizeof value);
    return res == S_OK;
}

/* the attribute on the frame of a toplevel ("wm frame") */
static bool set_frame_dark(Tkc *tk, const char *window, bool dark)
{
    if (!TKC_TRY(tk, "wm", "frame", window)) return false;
    const char *frame = tkc_result(tk);
    char *end = NULL;
    unsigned long long hwnd = strtoull(frame, &end, 16); /* int(root.wm_frame(), 16): "0x..." */
    if (!*frame || !end || *end) return false;
    return (theme_dwm_call ? theme_dwm_call : dwm_immersive_dark)((uintptr_t)hwnd, dark);
}

bool theme_set_dark_title_bar(Tkc *tk, bool dark)
{
    return TKC_TRY(tk, "update", "idletasks") && set_frame_dark(tk, ".", dark);
}

/* ---- the theme ---- */

typedef struct {
    ThemeListenFn fn;
    void *ctx;
} Listener;

struct Theme {
    Tkc *tk;
    const char *mode;              /* one of theme_modes */
    bool dark;
    const char *const *c;          /* theme_light_values or theme_dark_values */
    bool title_bar_ok;
    bool (*uses_dark)(void);
    unsigned long applies;         /* theme_apply calls so far: a nested one makes the outer one stop */
    VEC(Listener) listeners;
    StrList words;                 /* the list words of one _configure_ttk */
};

static const char *known_mode(const char *mode)
{
    for (size_t i = 0; mode && i < sizeof theme_modes / sizeof *theme_modes; i++)
        if (!strcmp(theme_modes[i], mode)) return theme_modes[i];
    return NULL;
}

Theme *theme_new(Tkc *tk, const char *mode, bool (*uses_dark)(void))
{
    Theme *th = util_xcalloc(1, sizeof *th);
    th->tk = tk;
    th->mode = known_mode(mode) ? known_mode(mode) : theme_modes[0];
    th->dark = false;
    th->c = theme_light_values;
    th->title_bar_ok = false;
    th->uses_dark = uses_dark ? uses_dark : theme_windows_uses_dark;
    theme_apply(th);
    return th;
}

void theme_free(Theme *th)
{
    if (!th) return;
    VEC_FREE(&th->listeners);
    strlist_free(&th->words);
    free(th);
}

const char *theme_mode(const Theme *th)
{
    return th->mode;
}

bool theme_is_dark(const Theme *th)
{
    return th->dark;
}

bool theme_title_bar_ok(const Theme *th)
{
    return th->title_bar_ok;
}

const char *theme_c(const Theme *th, const char *role)
{
    return th->c[role_index(role)];
}

bool theme_wants_dark(const Theme *th)
{
    return !strcmp(th->mode, "follow") ? th->uses_dark() : !strcmp(th->mode, "dark");
}

void theme_listen(Theme *th, ThemeListenFn fn, void *ctx)
{
    Listener l = {fn, ctx};
    VEC_PUSH(&th->listeners, l);
}

void theme_set_mode(Theme *th, const char *mode)
{
    const char *m = known_mode(mode);
    if (!m) return;
    th->mode = m;
    theme_apply(th);
}

bool theme_refresh(Theme *th)
{
    if (strcmp(th->mode, "follow") || th->uses_dark() == th->dark) return false;
    theme_apply(th);
    return true;
}

/* ---- _configure_ttk ---- */

/* "ttk::style <verb> <style> <word> ...", the words ending with NULL; a Tcl error dies. */
static void style_call(Theme *th, const char *verb, const char *style, ...)
{
    const char *argv[64];
    size_t n = 0;
    argv[n++] = "ttk::style";
    argv[n++] = verb;
    argv[n++] = style;
    va_list ap;
    va_start(ap, style);
    for (const char *w = va_arg(ap, const char *); w; w = va_arg(ap, const char *)) {
        if (n == sizeof argv / sizeof *argv) util_die("theme: too many words for ttk::style %s %s", verb, style);
        argv[n++] = w;
    }
    va_end(ap);
    if (!tkc_try_v(th->tk, argv, n)) util_die("tk: %s", tkc_error(th->tk));
}

/* One list word of the items (ending with NULL), kept until the end of _configure_ttk. */
static const char *list_word(Theme *th, ...)
{
    const char *items[16] = {0};
    size_t n = 0;
    va_list ap;
    va_start(ap, th);
    for (const char *w = va_arg(ap, const char *); w; w = va_arg(ap, const char *)) {
        if (n == sizeof items / sizeof *items) util_die("theme: too many items for one list");
        items[n++] = w;
    }
    va_end(ap);
    char *word = tkc_list(items, n);
    strlist_push(&th->words, word);
    free(word);
    return th->words.v[th->words.n - 1];
}

#define CONFIGURE(style, ...) style_call(th, "configure", (style), __VA_ARGS__, (const char *)NULL)
#define MAP(style, ...) style_call(th, "map", (style), __VA_ARGS__, (const char *)NULL)
#define L(...) list_word(th, __VA_ARGS__, (const char *)NULL)
#define C(role) theme_c(th, (role))

static void configure_ttk(Theme *th)
{
    Tkc *tk = th->tk;
    TKC(tk, "ttk::style", "theme", "names");
    StrList names = tkc_result_list(tk);
    bool clam = false;
    for (size_t i = 0; i < names.n; i++) clam |= !strcmp(names.v[i], "clam");
    strlist_free(&names);
    if (clam) TKC(tk, "ttk::setTheme", "clam"); /* Style.theme_use */
    TKC(tk, ".", "configure", "-background", C("bg"));
    CONFIGURE(".", "-background", C("bg"), "-foreground", C("fg"), "-fieldbackground", C("field_bg"),
              "-bordercolor", C("border"), "-lightcolor", C("bg"), "-darkcolor", C("border"),
              "-troughcolor", C("field_bg"), "-selectbackground", C("select"), "-selectforeground", C("select_fg"),
              "-insertcolor", C("field_fg"), "-focuscolor", C("focus"));
    MAP(".", "-foreground", L("disabled", C("muted")), "-background", L("disabled", C("bg")));
    CONFIGURE("TButton", "-background", C("button_bg"), "-foreground", C("fg"), "-bordercolor", C("border"),
              "-lightcolor", C("button_bg"), "-darkcolor", C("button_bg"), "-padding", L("6", "2"));
    MAP("TButton", "-background", L("pressed", C("select"), "active", C("border"), "disabled", C("bg")),
        "-foreground", L("pressed", C("select_fg"), "disabled", C("muted")),
        "-bordercolor", L("focus", C("focus")), "-lightcolor", L("focus", C("focus")),
        "-darkcolor", L("focus", C("focus")));
    static const char *const fields[] = {"TEntry", "TSpinbox", "TCombobox"};
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        const char *name = fields[i];
        CONFIGURE(name, "-fieldbackground", C("field_bg"), "-foreground", C("field_fg"), "-background", C("button_bg"),
                  "-bordercolor", C("border"), "-lightcolor", C("field_bg"), "-darkcolor", C("field_bg"),
                  "-arrowcolor", C("fg"), "-insertcolor", C("field_fg"), "-selectbackground", C("select"),
                  "-selectforeground", C("select_fg"));
        MAP(name, "-fieldbackground", L("invalid", C("bad_bg"), "readonly", C("field_bg"), "disabled", C("bg")),
            "-foreground", L("invalid", C("bad_fg"), "disabled", C("muted")),
            "-selectbackground", L("readonly", C("select")), "-selectforeground", L("readonly", C("select_fg")),
            "-bordercolor", L("invalid", C("warn"), "focus", C("focus")),
            "-lightcolor", L("focus", C("focus")), "-darkcolor", L("focus", C("focus")));
    }
    CONFIGURE("TCheckbutton", "-background", C("bg"), "-foreground", C("fg"), "-indicatorbackground", C("field_bg"),
              "-indicatorforeground", C("fg"), "-upperbordercolor", C("border"), "-lowerbordercolor", C("border"));
    MAP("TCheckbutton", "-background", L("active", C("bg")), "-indicatorbackground", L("selected", C("select")),
        "-foreground", L("disabled", C("muted")));
    CONFIGURE("TLabelframe", "-background", C("bg"), "-bordercolor", C("border"), "-lightcolor", C("border"),
              "-darkcolor", C("border"));
    CONFIGURE("TLabelframe.Label", "-background", C("bg"), "-foreground", C("fg"));
    CONFIGURE("TNotebook", "-background", C("bg"), "-bordercolor", C("border"), "-lightcolor", C("bg"),
              "-darkcolor", C("bg"), "-tabmargins", L("2", "4", "2", "0"));
    CONFIGURE("TNotebook.Tab", "-background", C("button_bg"), "-foreground", C("fg"), "-bordercolor", C("border"),
              "-lightcolor", C("button_bg"), "-darkcolor", C("button_bg"), "-padding", L("10", "3"));
    MAP("TNotebook.Tab", "-background", L("selected", C("bg"), "active", C("border")),
        "-foreground", L("selected", C("fg")), "-lightcolor", L("selected", C("bg")));
    CONFIGURE("Treeview", "-background", C("field_bg"), "-fieldbackground", C("field_bg"), "-foreground", C("field_fg"),
              "-bordercolor", C("border"), "-lightcolor", C("field_bg"), "-darkcolor", C("field_bg"),
              "-rowheight", "20");
    MAP("Treeview", "-background", L("selected", C("select")), "-foreground", L("selected", C("select_fg")),
        "-bordercolor", L("focus", C("focus")), "-lightcolor", L("focus", C("focus")),
        "-darkcolor", L("focus", C("focus")));
    CONFIGURE("Treeview.Heading", "-background", C("button_bg"), "-foreground", C("fg"), "-bordercolor", C("border"));
    CONFIGURE("TScrollbar", "-background", C("button_bg"), "-troughcolor", C("bg"), "-bordercolor", C("border"),
              "-arrowcolor", C("fg"), "-lightcolor", C("button_bg"), "-darkcolor", C("button_bg"));
    CONFIGURE("TScale", "-background", C("bg"), "-troughcolor", C("field_bg"), "-bordercolor", C("border"),
              "-lightcolor", C("button_bg"), "-darkcolor", C("button_bg"));
    CONFIGURE("TPanedwindow", "-background", C("bg"));
    CONFIGURE("Sash", "-background", C("border"), "-bordercolor", C("border"), "-lightcolor", C("border"),
              "-darkcolor", C("border"), "-sashthickness", "5", "-handlesize", "0");
    CONFIGURE("TSeparator", "-background", C("border"));
    CONFIGURE("Status.TLabel", "-background", C("button_bg"), "-foreground", C("fg"), "-padding", L("6", "2"));
    /* Label roles: a hint (muted), a computed readout (info), the move timing line (info_dark), a note (accent) */
    static const char *const labels[][2] = {
        {"Muted.TLabel", "muted"}, {"Info.TLabel", "info"}, {"InfoDark.TLabel", "info_dark"},
        {"Accent.TLabel", "accent"}, {"Warn.TLabel", "warn"}, {"Plain.TLabel", "fg"},
    };
    for (size_t i = 0; i < sizeof labels / sizeof *labels; i++) CONFIGURE(labels[i][0], "-foreground", C(labels[i][1]));
    strlist_free(&th->words);
}

/* _configure_option_db: plain Tk widgets made after this call, and the combobox drop-down list (a Tk listbox), pick
 * these up. */
static void configure_option_db(Theme *th)
{
    static const char *const lines[][2] = {
        {"*TCombobox*Listbox.background", "field_bg"}, {"*TCombobox*Listbox.foreground", "field_fg"},
        {"*TCombobox*Listbox.selectBackground", "select"}, {"*TCombobox*Listbox.selectForeground", "select_fg"},
        {"*Text.background", "field_bg"}, {"*Text.foreground", "field_fg"}, {"*Text.insertBackground", "field_fg"},
        {"*Text.selectBackground", "select"}, {"*Text.selectForeground", "select_fg"},
        {"*Listbox.background", "field_bg"}, {"*Listbox.foreground", "field_fg"},
        {"*Menu.background", "bg"}, {"*Menu.foreground", "fg"},
        {"*Menu.activeBackground", "select"}, {"*Menu.activeForeground", "select_fg"},
    };
    for (size_t i = 0; i < sizeof lines / sizeof *lines; i++)
        TKC(th->tk, "option", "add", lines[i][0], C(lines[i][1]), "80");
}

/* every toplevel under "." that has a title bar: not a tooltip, which overrides the window manager */
static void other_title_bars(const Theme *th)
{
    Tkc *tk = th->tk;
    TKC(tk, "winfo", "children", ".");
    StrList children = tkc_result_list(tk);
    for (size_t i = 0; i < children.n; i++) {
        const char *w = children.v[i];
        if (!TKC_TRY(tk, "winfo", "class", w) || strcmp(tkc_result(tk), "Toplevel") != 0) continue;
        if (!TKC_TRY(tk, "wm", "overrideredirect", w) || strcmp(tkc_result(tk), "0") != 0) continue;
        (void)set_frame_dark(tk, w, th->dark);
    }
    strlist_free(&children);
}

void theme_apply(Theme *th)
{
    unsigned long me = ++th->applies;
    th->dark = theme_wants_dark(th);
    th->c = th->dark ? theme_dark_values : theme_light_values;
    configure_ttk(th);
    configure_option_db(th);
    bool title_bar_ok = theme_set_dark_title_bar(th->tk, th->dark);
    /* "update idletasks" may have run a handler that changed the mode: that apply is the newer one, and this one
     * would set the title bar back and run the listeners again with nothing new */
    if (th->applies != me) return;
    th->title_bar_ok = title_bar_ok;
    other_title_bars(th);
    /* for fn in list(self._listeners): a copy, so a listener added or a nested apply does not move this loop */
    size_t n = th->listeners.n;
    Listener *copy = util_xcalloc(n ? n : 1, sizeof *copy);
    if (n) memcpy(copy, th->listeners.v, n * sizeof *copy);
    for (size_t i = 0; i < n; i++) copy[i].fn(copy[i].ctx, th);
    free(copy);
}

bool theme_window_title_bar(const Theme *th, const char *window)
{
    /* Tk gives a new toplevel its frame when it maps it, at idle; th->dark is read after: a handler may change it */
    return TKC_TRY(th->tk, "update", "idletasks") && set_frame_dark(th->tk, window, th->dark);
}

/* ---- helpers for the plain Tk widgets ---- */

void theme_recolor(Theme *th, const char *widget)
{
    Tkc *tk = th->tk;
    if (!TKC_TRY(tk, "winfo", "class", widget)) return;
    char *cls = util_xstrdup(tkc_result(tk));
    bool ok = true;
    if (!strcmp(cls, "Text")) {
        ok = TKC_TRY(tk, widget, "configure", "-background", C("field_bg"), "-foreground", C("field_fg"),
                     "-insertbackground", C("field_fg"), "-selectbackground", C("select"),
                     "-selectforeground", C("select_fg"));
    } else if (!strcmp(cls, "Menu")) {
        ok = TKC_TRY(tk, widget, "configure", "-background", C("bg"), "-foreground", C("fg"),
                     "-activebackground", C("select"), "-activeforeground", C("select_fg"));
    }
    free(cls);
    if (!ok) return;
    TKC(tk, "winfo", "children", widget);
    StrList children = tkc_result_list(tk);
    for (size_t i = 0; i < children.n; i++) theme_recolor(th, children.v[i]);
    strlist_free(&children);
}
