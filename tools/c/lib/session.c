#include "session.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "pyfloat.h"
#include "util.h"

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static const char *const themes[] = {"follow", "light", "dark"};

/* INSPECTOR_TABS and OLD_INSPECTOR_TABS */
#define TAB_HIT "Hit, Guard & Stun"
#define TAB_KNOCKBACK "Knockback & Bounce"
#define TAB_GAUGE "Gauge, Cancels & Other"

static const struct {
    const char *old, *tab;
} old_tabs[] = {{"Hit", TAB_HIT},          {"Guard & Stun", TAB_HIT}, {"Knockback", TAB_KNOCKBACK},
                {"Bounce", TAB_KNOCKBACK}, {"Gauge", TAB_GAUGE},      {"Cancels", TAB_GAUGE},
                {"Other", TAB_GAUGE}};

const char *session_inspector_tab_name(const char *name)
{
    for (size_t i = 0; name && i < N_OF(old_tabs); i++) {
        if (!strcmp(old_tabs[i].old, name)) return old_tabs[i].tab;
    }
    return name;
}

char *session_default_path(const char *repo_root)
{
    return util_path_join(repo_root, "tools/move_editor/" SESSION_STATE_NAME);
}

/* ---- the state ---- */

/* The code point at s[*i] of a string of n bytes, and *i moved past it; -1 where the bytes are not valid UTF-8. */
static long next_code_point(const char *s, size_t n, size_t *i)
{
    unsigned char c = (unsigned char)s[*i];
    if (c < 0x80) {
        (*i)++;
        return c;
    }
    if (c < 0xc2 || c > 0xf4) return -1;
    size_t need = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
    if (n - *i <= need) return -1;
    long cp = c & (0x3f >> need);
    for (size_t k = 1; k <= need; k++) {
        unsigned char b = (unsigned char)s[*i + k];
        if ((b & 0xc0) != 0x80) return -1;
        cp = (cp << 6) | (b & 0x3f);
    }
    if ((need == 2 && cp < 0x800) || (need == 3 && cp < 0x10000) || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
        return -1;
    *i += need + 1;
    return cp;
}

/* v, when it is a string of valid UTF-8; else NULL */
static const PyJson *text_value(const PyJson *v)
{
    if (!v || pyjson_type(v) != PYJSON_STRING) return NULL;
    const char *s = pyjson_get_str(v);
    size_t n = pyjson_get_strlen(v);
    for (size_t i = 0; i < n;) {
        if (next_code_point(s, n, &i) < 0) return NULL;
    }
    return v;
}

/* str.isspace() of one code point */
static bool space_code_point(long c)
{
    return (c >= 0x09 && c <= 0x0d) || (c >= 0x1c && c <= 0x20) || c == 0x85 || c == 0xa0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000;
}

/* not s.strip() */
static bool blank(const char *s, size_t n)
{
    for (size_t i = 0; i < n;) {
        if (!space_code_point(next_code_point(s, n, &i))) return false;
    }
    return true;
}

/* the number of bytes of s[:chars] */
static size_t prefix_bytes(const char *s, size_t n, size_t chars)
{
    size_t i = 0;
    while (i < n && chars--) (void)next_code_point(s, n, &i);
    return i;
}

static bool string_is(const PyJson *v, const char *want)
{
    return pyjson_get_strlen(v) == strlen(want) && !memcmp(pyjson_get_str(v), want, strlen(want));
}

/* _int: an integer (not a bool) inside lo..hi */
static bool int_in(const PyJson *v, int64_t lo, int64_t hi, int64_t *out)
{
    if (!v || pyjson_type(v) != PYJSON_INT) return false;
    int64_t i = pyjson_get_int(v);
    if (i < lo || i > hi) return false;
    *out = i;
    return true;
}

static const PyJson *object_value(const PyJson *v)
{
    return v && pyjson_type(v) == PYJSON_OBJECT ? v : NULL;
}

static void clean_window(const PyJson *win, PyJson *out)
{
    int64_t w, h, v;
    if (!int_in(pyjson_obj_get(win, "w"), 200, 20000, &w) || !int_in(pyjson_obj_get(win, "h"), 200, 20000, &h)) return;
    PyJson *keep = pyjson_new_object();
    pyjson_obj_set(keep, "w", pyjson_new_int(w));
    pyjson_obj_set(keep, "h", pyjson_new_int(h));
    static const char *const places[] = {"x", "y"};
    for (size_t i = 0; i < N_OF(places); i++) {
        if (int_in(pyjson_obj_get(win, places[i]), -20000, 20000, &v))
            pyjson_obj_set(keep, places[i], pyjson_new_int(v));
    }
    const PyJson *zoomed = pyjson_obj_get(win, "zoomed");
    if (zoomed && pyjson_type(zoomed) == PYJSON_BOOL && pyjson_get_bool(zoomed))
        pyjson_obj_set(keep, "zoomed", pyjson_new_bool(true));
    pyjson_obj_set(out, "window", keep);
}

/* a folded group's name, cut to 40 characters; it points into the raw state */
typedef struct {
    const char *s;
    size_t n;
} Name;

/* code point order, which for valid UTF-8 is byte order */
static int compare_names(const void *a, const void *b)
{
    const Name *x = a, *y = b;
    size_t m = x->n < y->n ? x->n : y->n;
    int c = memcmp(x->s, y->s, m);
    if (c) return c;
    return x->n < y->n ? -1 : x->n > y->n ? 1 : 0;
}

static void clean_folded(const PyJson *folded, PyJson *out)
{
    VEC(Name) names = {0};
    for (size_t i = 0; i < pyjson_arr_len(folded); i++) {
        const PyJson *v = text_value(pyjson_arr_get(folded, i));
        if (!v || blank(pyjson_get_str(v), pyjson_get_strlen(v))) continue;
        Name name = {pyjson_get_str(v), prefix_bytes(pyjson_get_str(v), pyjson_get_strlen(v), 40)};
        VEC_PUSH(&names, name);
    }
    if (names.n) {
        qsort(names.v, names.n, sizeof *names.v, compare_names);
        PyJson *keep = pyjson_new_array();
        for (size_t i = 0; i < names.n && pyjson_arr_len(keep) < 40; i++) {
            if (i && !compare_names(&names.v[i - 1], &names.v[i])) continue;
            pyjson_arr_append(keep, pyjson_new_string(names.v[i].s, names.v[i].n));
        }
        pyjson_obj_set(out, "folded", keep);
    }
    VEC_FREE(&names);
}

static void clean_sashes(const PyJson *sashes, PyJson *out)
{
    static const char *const parts[] = {"tree", "inspector", "dock"};
    PyJson *keep = pyjson_new_object();
    for (size_t i = 0; i < N_OF(parts); i++) {
        int64_t v;
        if (int_in(pyjson_obj_get(sashes, parts[i]), 0, 20000, &v)) pyjson_obj_set(keep, parts[i], pyjson_new_int(v));
    }
    if (pyjson_obj_len(keep))
        pyjson_obj_set(out, "sashes", keep);
    else
        pyjson_free(keep);
}

PyJson *session_clean_state(const PyJson *raw)
{
    PyJson *out = pyjson_new_object();
    if (!object_value(raw)) return out;
    const PyJson *v = object_value(pyjson_obj_get(raw, "window"));
    if (v) clean_window(v, out);
    v = text_value(pyjson_obj_get(raw, "workspace"));
    if (v) pyjson_obj_set(out, "workspace", pyjson_copy(v));
    v = text_value(pyjson_obj_get(raw, "inspector"));
    if (v) {
        /* a name with a NUL in it is none of the old ones */
        const char *name = pyjson_get_str(v);
        const char *tab = strlen(name) == pyjson_get_strlen(v) ? session_inspector_tab_name(name) : name;
        pyjson_obj_set(out, "inspector", tab == name ? pyjson_copy(v) : pyjson_new_cstr(tab));
    }
    int64_t id;
    if (int_in(pyjson_obj_get(raw, "char"), 0, 0x3A, &id)) pyjson_obj_set(out, "char", pyjson_new_int(id));
    v = text_value(pyjson_obj_get(raw, "theme"));
    for (size_t i = 0; v && i < N_OF(themes); i++) {
        if (string_is(v, themes[i])) pyjson_obj_set(out, "theme", pyjson_copy(v));
    }
    v = text_value(pyjson_obj_get(raw, "tree_search"));
    if (v) {
        size_t n = prefix_bytes(pyjson_get_str(v), pyjson_get_strlen(v), 200);
        pyjson_obj_set(out, "tree_search", pyjson_new_string(pyjson_get_str(v), n));
    }
    v = pyjson_obj_get(raw, "folded");
    if (v && pyjson_type(v) == PYJSON_ARRAY) clean_folded(v, out);
    v = pyjson_obj_get(raw, "group_edit"); /* the move editor's "Edit Selected Frames Together", a boolean */
    if (v && pyjson_type(v) == PYJSON_BOOL) pyjson_obj_set(out, "group_edit", pyjson_copy(v));
    /* Try This Move's "Against": a character id (0 to 0x3A) */
    if (int_in(pyjson_obj_get(raw, "try_against"), 0, 0x3A, &id))
        pyjson_obj_set(out, "try_against", pyjson_new_int(id));
    v = object_value(pyjson_obj_get(raw, "sashes"));
    if (v) clean_sashes(v, out);
    v = pyjson_obj_get(raw, "balance_doc");
    if (v && pyjson_type(v) == PYJSON_BOOL) pyjson_obj_set(out, "balance_doc", pyjson_copy(v));
    return out;
}

/* raw.get("version") == STATE_VERSION, as Python compares them (1.0 and True are equal to 1) */
static bool this_version(const PyJson *raw)
{
    const PyJson *v = pyjson_obj_get(raw, "version");
    if (!v) return false;
    PyJson *want = pyjson_new_int(SESSION_STATE_VERSION);
    bool same = pyjson_equal(v, want);
    pyjson_free(want);
    return same;
}

PyJson *session_load_state(const char *path)
{
    if (!path) return pyjson_new_object();
    size_t len = 0;
    char *text = (char *)util_read_bytes(path, &len);
    /* the line ends stay as they are: to JSON a CR is white space, and a bare one inside a string is refused as an LF
     * is */
    PyJson *raw = text ? pyjson_loads(text, len, NULL) : NULL;
    free(text);
    bool ours = object_value(raw) && this_version(raw);
    PyJson *out = session_clean_state(ours ? raw : NULL);
    pyjson_free(raw);
    return out;
}

bool session_save_state(const char *path, const PyJson *state)
{
    if (!path) return false;
    PyJson *data = session_clean_state(state);
    pyjson_obj_set(data, "version", pyjson_new_int(SESSION_STATE_VERSION));
    char *dumped = pyjson_dumps(data, 2, true, true);
    pyjson_free(data);
    StrBuf text, tmp;
    sb_init(&text);
    sb_init(&tmp);
    sb_printf(&text, "%s\n", dumped);
    sb_printf(&tmp, "%s.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
    bool ok = util_write_text(tmp.s, text.s) && MoveFileExA(tmp.s, path, MOVEFILE_REPLACE_EXISTING);
    if (!ok) (void)DeleteFileA(tmp.s);
    free(dumped);
    sb_free(&text);
    sb_free(&tmp);
    return ok;
}

/* ---- the display ---- */

/* A function of a system DLL, or NULL; the DLL stays loaded. It is loaded by its full path in the system folder, so a
 * DLL of the same name planted beside the program is not taken; unlike LOAD_LIBRARY_SEARCH_SYSTEM32, a full path also
 * works on a Windows 7 without the update KB2533623. */
static FARPROC system_call(const wchar_t *dll, const char *name)
{
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH || n + 1 + wcslen(dll) >= MAX_PATH) return NULL;
    path[n] = L'\\';
    wcscpy(path + n + 1, dll);
    HMODULE module = LoadLibraryW(path);
    return module ? GetProcAddress(module, name) : NULL;
}

static bool windows_awareness(int value, long *hresult)
{
    typedef HRESULT(WINAPI * Fn)(int);
    Fn fn = (Fn)(void (*)(void))system_call(L"shcore.dll", "SetProcessDpiAwareness");
    if (!fn) return false;
    *hresult = (long)fn(value);
    return true;
}

static bool windows_aware(int *result)
{
    typedef BOOL(WINAPI * Fn)(void);
    Fn fn = (Fn)(void (*)(void))system_call(L"user32.dll", "SetProcessDPIAware");
    if (!fn) return false;
    *result = fn();
    return true;
}

const char *session_enable_dpi_awareness(const SessionDpiApi *api)
{
    static const SessionDpiApi windows = {windows_awareness, windows_aware};
    if (!api) api = &windows;
    /* PROCESS_SYSTEM_DPI_AWARE = 1, as IDLE asks: sharp at the main display's scaling. Per-monitor (2) would promise
     * Windows that the app rescales itself on WM_DPICHANGED, which Tk does not, so the window would keep the wrong size
     * on a second monitor with another scaling. S_OK is 0; E_ACCESSDENIED (the manifest or an earlier call already
     * decided) is not an error worth reporting. */
    long hresult = 0;
    if (api->set_process_dpi_awareness && api->set_process_dpi_awareness(1, &hresult) && hresult == 0) return "system";
    int result = 0;
    if (api->set_process_dpi_aware && api->set_process_dpi_aware(&result) && result) return "system";
    return "none";
}

double session_sane_scaling_d(double value)
{
    if (!isfinite(value)) return SESSION_SCALING_DEFAULT;
    if (value < SESSION_SCALING_MIN) return SESSION_SCALING_MIN;
    return value > SESSION_SCALING_MAX ? SESSION_SCALING_MAX : value;
}

double session_sane_scaling(const char *value)
{
    double v = 0;
    if (!value || !pyfloat_from_str(value, &v, NULL)) return SESSION_SCALING_DEFAULT;
    return session_sane_scaling_d(v);
}

double session_dpi_factor(double scaling)
{
    double f = session_sane_scaling_d(scaling) / SESSION_SCALING_DEFAULT;
    return f > 1.0 ? f : 1.0;
}

/* int(win.get(key, fallback)) */
static int64_t window_int(const PyJson *win, const char *key, int64_t fallback)
{
    const PyJson *v = pyjson_obj_get(win, key);
    if (!v) return fallback;
    if (pyjson_type(v) == PYJSON_INT) return pyjson_get_int(v);
    if (pyjson_type(v) == PYJSON_BOOL) return pyjson_get_bool(v);
    if (pyjson_type(v) == PYJSON_FLOAT) {
        double d = pyjson_get_float(v);
        if (!(d > -9.2e18 && d < 9.2e18)) util_die("session_fit_geometry: %s is out of range", key);
        return (int64_t)d;
    }
    util_die("session_fit_geometry: %s is not a number", key);
}

static int64_t smaller(int64_t a, int64_t b)
{
    return a < b ? a : b;
}

static int64_t larger(int64_t a, int64_t b)
{
    return a > b ? a : b;
}

char *session_fit_geometry(const PyJson *win, int screen_w, int screen_h)
{
    if (!object_value(win)) util_die("session_fit_geometry: the window is not an object");
    int64_t w = larger(smaller(SESSION_MIN_W, screen_w), smaller(window_int(win, "w", 1580), screen_w));
    int64_t h = larger(smaller(SESSION_MIN_H, screen_h), smaller(window_int(win, "h", 940), screen_h));
    StrBuf geo;
    sb_init(&geo);
    sb_printf(&geo, "%lldx%lld", (long long)w, (long long)h);
    if (pyjson_obj_get(win, "x") && pyjson_obj_get(win, "y")) {
        /* A second monitor to the left or above has negative coordinates, so only a strip of the window is kept in
         * reach. */
        int64_t x = larger(-w + 200, smaller(window_int(win, "x", 0), (int64_t)screen_w - 200));
        int64_t y = larger(0, smaller(window_int(win, "y", 0), (int64_t)screen_h - 100));
        sb_printf(&geo, "+%lld+%lld", (long long)x, (long long)y);
    }
    return sb_take(&geo);
}
