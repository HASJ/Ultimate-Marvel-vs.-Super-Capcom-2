/* override_edit: see override_edit.h. Ported from tools/move_editor/override_edit.py function for function, in the
 * Python's order, with the Python name in a comment. */
#include "override_edit.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "move_catalog.h"
#include "pyre.h"
#include "training_measure_fmt.h"

const char *const override_edit_fields[OVERRIDE_EDIT_N_FIELDS] = {"name",     "properties", "input",  "distance",
                                                                  "setup",    "non_attack", "attack", "skip"};
const char *const override_edit_text_fields[5] = {"name", "properties", "input", "distance", "setup"};
const char *const override_edit_flag_fields[3] = {"non_attack", "attack", "skip"};
const char *const override_edit_distances[2] = {TM_TOK_CLOSE, TM_TOK_MID};

/* _CONTAINERS: the top-level containers whose emptied entries are dropped */
static const char *const CONTAINERS[5] = {"assists", "normals_extra", "command_names", "throw_names", "moves"};

/* ---- Python values ---- */

static char *format(const char *fmt, ...) UTIL_PRINTF(1, 2);
static char *format(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    return sb_take(&sb);
}

static bool is_type(const PyJson *v, PyJsonType t)
{
    return v && pyjson_type(v) == t;
}

/* bool(v); NULL is an absent key (None) */
static bool truth(const PyJson *v)
{
    if (!v) return false;
    switch (pyjson_type(v)) {
    case PYJSON_NULL: return false;
    case PYJSON_BOOL: return pyjson_get_bool(v);
    case PYJSON_INT: return pyjson_get_int(v) != 0;
    case PYJSON_FLOAT: return pyjson_get_float(v) != 0.0;
    case PYJSON_STRING: return pyjson_get_strlen(v) > 0;
    case PYJSON_ARRAY: return pyjson_arr_len(v) > 0;
    case PYJSON_OBJECT: return pyjson_obj_len(v) > 0;
    }
    return false;
}

/* str(v), malloc'ed: a str is itself, every other loaded value its repr (str and repr agree on them) */
static char *py_str(const PyJson *v)
{
    StrBuf sb;
    if (is_type(v, PYJSON_STRING)) return util_xstrdup(pyjson_get_str(v));
    sb_init(&sb);
    if (v) move_catalog_repr_json(&sb, v);
    else sb_puts(&sb, "None");
    return sb_take(&sb);
}

static bool in_list(const char *s, const char *const *list, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(s, list[i])) return true;
    return false;
}

static bool is_flag_field(const char *field)
{
    return in_list(field, override_edit_flag_fields, 3);
}

static void ascii_case(char *s, bool upper)
{
    for (; *s; s++) {
        if (upper && *s >= 'a' && *s <= 'z') *s = (char)(*s - 32);
        if (!upper && *s >= 'A' && *s <= 'Z') *s = (char)(*s + 32);
    }
}

/* gm._normalize_key */
static char *normalize_key(const char *key)
{
    char *out = util_replace(key, ".", "");
    ascii_case(out, true);
    return out;
}

/* gm._cmd_id: prefix + re.sub(r"\W+", "_", command).strip("_").lower() */
static char *cmd_id(const char *prefix, const char *command)
{
    char *words = pyre_sub(pyre_cached("\\W+", 0), "_", command, 0), *trimmed = util_py_strip_chars(words, "_");
    char *id;
    ascii_case(trimmed, false);
    id = format("%s%s", prefix, trimmed);
    free(trimmed);
    free(words);
    return id;
}

/* ---- where a field lives ---- */

/* The throwaway dicts of a call (_sub without create), freed when it returns. */
typedef VEC(PyJson *) Throwaway;

static void throwaway_free(Throwaway *tw)
{
    for (size_t i = 0; i < tw->n; i++) pyjson_free(tw->v[i]);
    VEC_FREE(tw);
}

/* _kind */
char *override_edit_kind(const OeMove *em)
{
    const PyJson *kind;
    if (em->assist) return util_xstrdup("assist");
    if (!em->recipe) return util_xstrdup("");
    if (!is_type(em->recipe, PYJSON_OBJECT)) util_die("override_edit: the row's recipe is not a dict");
    kind = pyjson_obj_get(em->recipe, "kind");
    return truth(kind) ? py_str(kind) : util_xstrdup("");
}

static bool kind_is(const OeMove *em, const char *a, const char *b)
{
    char *k = override_edit_kind(em);
    bool yes = !strcmp(k, a) || (b && !strcmp(k, b));
    free(k);
    return yes;
}

static void need_object(const PyJson *v, const char *what)
{
    if (!is_type(v, PYJSON_OBJECT))
        util_die("override_edit: %s is not a dict (the Python raises AttributeError)", what);
}

/* _sub: d[key] as a dict; a missing one is created in d when create, else a throwaway empty dict */
static PyJson *sub(PyJson *d, const char *key, bool create, Throwaway *tw)
{
    PyJson *cur, *fresh;
    need_object(d, "a parent of the field");
    cur = pyjson_obj_get(d, key);
    if (is_type(cur, PYJSON_OBJECT)) return cur;
    if (create) {
        pyjson_obj_set(d, key, pyjson_new_object());
        return pyjson_obj_get(d, key);
    }
    fresh = pyjson_new_object();
    VEC_PUSH(tw, fresh);
    return fresh;
}

/* _find_key: the first key of d equal to wanted after _normalize_key; malloc'ed, NULL for None */
static char *find_key(const PyJson *d, const char *wanted)
{
    char *n = normalize_key(wanted), *found = NULL;
    for (size_t i = 0; i < pyjson_obj_len(d) && !found; i++) {
        char *k = normalize_key(pyjson_obj_key(d, i));
        if (!strcmp(k, n)) found = util_xstrdup(pyjson_obj_key(d, i));
        free(k);
    }
    free(n);
    return found;
}

/* _cmd_entry */
PyJson *override_edit_cmd_entry(const OeMove *em, const PyJson *over)
{
    const PyJson *list;
    need_object(over, "the override data");
    list = pyjson_obj_get(over, "command_normals");
    if (!truth(list)) return NULL;
    if (!is_type(list, PYJSON_ARRAY)) util_die("override_edit: command_normals is not a list of dicts");
    for (size_t i = 0; i < pyjson_arr_len(list); i++) {
        PyJson *cn = pyjson_arr_get(list, i);
        const PyJson *key;
        char *id;
        bool same;
        need_object(cn, "a command_normals entry");
        key = pyjson_obj_get(cn, "key");
        if (truth(key)) {
            if (!is_type(key, PYJSON_STRING)) continue; /* a key that is no str never equals the move id */
            id = util_xstrdup(pyjson_get_str(key));
        } else {
            const PyJson *c = pyjson_obj_get(cn, "command");
            if (c && !is_type(c, PYJSON_STRING)) util_die("override_edit: a command_normals command is not a str");
            id = cmd_id("cmd_", c ? pyjson_get_str(c) : "");
        }
        same = !strcmp(id, em->move_id);
        free(id);
        if (same) return cn;
    }
    return NULL;
}

/* _followup_entry */
static PyJson *followup_entry(const OeMove *em, const PyJson *over)
{
    const char *gt = strchr(em->move_id, '>'), *fid = gt ? gt + 1 : "";
    const PyJson *moves = pyjson_obj_get(over, "moves"), *parent = NULL, *fus;
    if (truth(moves)) {
        need_object(moves, "moves");
        parent = pyjson_obj_get(moves, em->catalog_key);
    }
    if (!truth(parent)) return NULL;
    need_object(parent, "a moves entry");
    fus = pyjson_obj_get(parent, "followups");
    if (!truth(fus)) return NULL;
    if (!is_type(fus, PYJSON_ARRAY)) util_die("override_edit: followups is not a list of dicts");
    for (size_t i = 0; i < pyjson_arr_len(fus); i++) {
        PyJson *fu = pyjson_arr_get(fus, i);
        const PyJson *id;
        char *s;
        bool same;
        need_object(fu, "a followups entry");
        id = pyjson_obj_get(fu, "id");
        if (truth(id)) {
            s = py_str(id);
        } else {
            const PyJson *name = pyjson_obj_get(fu, "name");
            char *n = name ? py_str(name) : util_xstrdup("");
            s = cmd_id("", n);
            free(n);
        }
        same = !strcmp(s, fid);
        free(s);
        if (same) return fu;
    }
    return NULL;
}

/* _measure_slot: the measure entry of a version of a special: its own, else the shared "*", else a new one */
static PyJson *measure_slot(PyJson *mo, const char *vkey, bool create, Throwaway *tw)
{
    PyJson *meas = sub(mo, "measure", create, tw);
    const char *keys[2] = {vkey, "*"};
    for (size_t i = 0; i < 2; i++) {
        PyJson *v = pyjson_obj_get(meas, keys[i]);
        if (is_type(v, PYJSON_OBJECT)) return v;
    }
    return sub(meas, *vkey ? vkey : "*", create, tw);
}

/* the special's measure entry as describe and set_field read it without creating anything */
static PyJson *move_measure(PyJson *over, const OeMove *em, Throwaway *tw)
{
    return measure_slot(sub(sub(over, "moves", false, tw), em->catalog_key, false, tw), em->vkey, false, tw);
}

typedef struct {
    PyJson *cont; /* NULL: this kind of move has no place for the field */
    char *key;
    char *note;
} Slot;

static void slot_free(Slot *s)
{
    free(s->key);
    free(s->note);
}

static Slot at(PyJson *cont, const char *key, char *note)
{
    Slot s = {cont, util_xstrdup(key), note};
    return s;
}

static Slot off(const char *why)
{
    Slot s = {NULL, NULL, util_xstrdup(why)};
    return s;
}

static Slot normals_extra(PyJson *over, const OeMove *em, bool create, Throwaway *tw)
{
    PyJson *ne = sub(over, "normals_extra", create, tw);
    char *found = find_key(ne, em->input), *key = found && *found ? found : util_xstrdup(em->input);
    Slot s = at(sub(ne, key, create, tw), "properties", format("normals_extra.%s.properties", key));
    if (key != found) free(found);
    free(key);
    return s;
}

/* _locate */
static Slot locate(const OeMove *em, PyJson *over, const char *field, bool create, Throwaway *tw)
{
    char *kind = override_edit_kind(em);
    Slot s;
    need_object(over, "the override data");
    if (!strcmp(kind, "assist")) {
        if (!strcmp(field, "name"))
            s = at(sub(sub(over, "assists", create, tw), em->input, create, tw), "name",
                   format("assists.%s.name", em->input));
        else s = off("An assist is edited through its slot (Assists & Timers) and its name here.");
    } else if (!strcmp(kind, "norm")) {
        if (!strcmp(field, "properties")) s = normals_extra(over, em, create, tw);
        else if (!strcmp(field, "name")) s = off("A normal's name is fixed (Stand LP, Crouch HK, ...).");
        else s = off("A normal is measured with its own input; there is nothing to set.");
    } else if (!strcmp(kind, "cmd")) {
        PyJson *entry = override_edit_cmd_entry(em, over);
        if (entry) {
            if (!strcmp(field, "name") || !strcmp(field, "properties"))
                s = at(entry, field, format("command_normals[%s].%s", em->move_id, field));
            else if (!strcmp(field, "input") || !strcmp(field, "distance") || !strcmp(field, "setup"))
                s = at(sub(entry, "measure", create, tw), field,
                       format("command_normals[%s].measure.%s", em->move_id, field));
            else s = off("A command normal has no such flag.");
        } else if (!strcmp(field, "name")) {
            s = at(sub(over, "command_names", create, tw), em->input, format("command_names.%s", em->input));
        } else if (!strcmp(field, "properties")) {
            s = normals_extra(over, em, create, tw);
        } else {
            s = off("The measure recipe of a command normal the source found is built from its command.");
        }
    } else if (!strcmp(kind, "combo")) {
        if (!strcmp(field, "name"))
            s = at(over, "combo_name", util_xstrdup("combo_name (the title shared by every target-combo row)"));
        else s = off("A target combo's timing is its last hit's, and the route is not measured.");
    } else if (!strcmp(kind, "throw")) {
        if (!strcmp(field, "name"))
            s = at(sub(over, "throw_names", create, tw), em->input, format("throw_names.%s", em->input));
        else s = off("A throw has no frame data and is not measured.");
    } else if (!strcmp(kind, "spec") || !strcmp(kind, "hyper")) {
        PyJson *mo = sub(sub(over, "moves", create, tw), em->catalog_key, create, tw);
        if (!strcmp(field, "name") || !strcmp(field, "properties") || !strcmp(field, "skip") ||
            !strcmp(field, "non_attack"))
            s = at(mo, field, format("moves.%s.%s", em->catalog_key, field));
        else if (!strcmp(field, "input") || !strcmp(field, "distance") || !strcmp(field, "setup") ||
                 !strcmp(field, "attack"))
            s = at(measure_slot(mo, em->vkey, create, tw), field,
                   format("moves.%s.measure.%s.%s", em->catalog_key, *em->vkey ? em->vkey : "*", field));
        else s = off("");
    } else if (!strcmp(kind, "followup")) {
        PyJson *entry = followup_entry(em, over);
        const char *gt = strchr(em->move_id, '>');
        if (!entry) {
            s = off("This follow-up is not in the override file.");
        } else {
            if (!gt) util_die("override_edit: the follow-up %s has no '>' (the Python raises IndexError)", em->move_id);
            if (!strcmp(field, "name") || !strcmp(field, "properties") || !strcmp(field, "skip") ||
                !strcmp(field, "non_attack"))
                s = at(entry, field, format("followups[%s].%s", gt + 1, field));
            else if (!strcmp(field, "input") || !strcmp(field, "setup"))
                s = at(sub(entry, "measure", create, tw), field, format("followups[%s].measure.%s", gt + 1, field));
            else s = off("A follow-up is measured from its stance: only the input and the setup are set.");
        }
    } else {
        s = off("This entry has no movelist row.");
    }
    free(kind);
    return s;
}

/* ---- reading and writing ---- */

/* parse_properties */
StrList override_edit_parse_properties(const char *text)
{
    StrList parts = util_py_split(text, ","), out = {0};
    for (size_t i = 0; i < parts.n; i++) {
        char *p = util_py_strip(parts.v[i]);
        if (*p) VEC_PUSH(&out, p);
        else free(p);
    }
    strlist_free(&parts);
    return out;
}

/* _auto_name: the row's name without the version suffix a special gets for each strength */
static char *auto_name(const OeMove *em)
{
    if (kind_is(em, "spec", "hyper") && *em->vkey && strcmp(em->vkey, "*")) {
        char *suffix = format(" (%s)", em->vkey);
        size_t ll = strlen(em->label), sl = strlen(suffix);
        bool ends = ll >= sl && !strcmp(em->label + ll - sl, suffix);
        free(suffix);
        if (ends) return format("%.*s", (int)(ll - sl), em->label);
    }
    return util_xstrdup(em->label);
}

/* describe */
void override_edit_describe(const OeMove *em, const PyJson *over_in, OeFieldState out[OVERRIDE_EDIT_N_FIELDS])
{
    PyJson *over = (PyJson *)over_in; /* nothing is created: every _sub here is create=False */
    for (size_t i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++) {
        const char *field = override_edit_fields[i];
        Throwaway tw = {0};
        Slot s = locate(em, over, field, false, &tw);
        OeFieldState *f = &out[i];
        memset(f, 0, sizeof *f);
        f->is_flag = is_flag_field(field);
        f->note = s.note;
        s.note = NULL;
        if (s.cont) {
            const PyJson *raw = pyjson_obj_get(s.cont, s.key);
            f->enabled = true;
            if (f->is_flag) {
                f->flag = truth(raw);
                if (!strcmp(field, "non_attack") && !f->flag && kind_is(em, "spec", "hyper"))
                    f->flag = truth(pyjson_obj_get(move_measure(over, em, &tw), "non_attack"));
            } else if (!strcmp(field, "properties")) {
                StrBuf sb;
                sb_init(&sb);
                for (size_t k = 0; is_type(raw, PYJSON_ARRAY) && k < pyjson_arr_len(raw); k++) {
                    char *p = py_str(pyjson_arr_get(raw, k));
                    sb_printf(&sb, "%s%s", k ? ", " : "", p);
                    free(p);
                }
                f->text = sb_take(&sb);
            } else if (raw && !is_type(raw, PYJSON_NULL) && !(is_type(raw, PYJSON_STRING) && !pyjson_get_strlen(raw))) {
                f->text = py_str(raw);
            } else {
                f->text = !strcmp(field, "name") ? auto_name(em) : util_xstrdup("");
            }
        } else if (!f->is_flag) {
            f->text = util_xstrdup("");
        }
        slot_free(&s);
        throwaway_free(&tw);
    }
}

void override_edit_field_states_free(OeFieldState states[OVERRIDE_EDIT_N_FIELDS])
{
    for (size_t i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++) {
        free(states[i].text);
        free(states[i].note);
        states[i].text = states[i].note = NULL;
    }
}

/* _prune: drops the empty dicts a removal left behind (recursively), not the lists or the values of other keys */
static void prune(PyJson *d)
{
    StrList keys = {0};
    for (size_t i = 0; i < pyjson_obj_len(d); i++) strlist_push(&keys, pyjson_obj_key(d, i));
    for (size_t i = 0; i < keys.n; i++) {
        PyJson *v = pyjson_obj_get(d, keys.v[i]);
        if (!is_type(v, PYJSON_OBJECT)) continue;
        prune(v);
        if (!pyjson_obj_len(v)) pyjson_obj_del(d, keys.v[i]);
    }
    strlist_free(&keys);
}

static PyJson *string_list(const StrList *items)
{
    PyJson *arr = pyjson_new_array();
    for (size_t i = 0; i < items->n; i++) pyjson_arr_append(arr, pyjson_new_cstr(items->v[i]));
    return arr;
}

/* set_field */
bool override_edit_set_field(const OeMove *em, PyJson *over, const char *field, const PyJson *value, bool *changed,
                             char **err)
{
    Throwaway tw = {0};
    Slot s;
    char *before, *after;
    bool ok = true;
    *changed = false;
    *err = NULL;
    if (!in_list(field, override_edit_fields, OVERRIDE_EDIT_N_FIELDS)) {
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, "unknown field ");
        move_catalog_repr_str(&sb, field, strlen(field));
        *err = sb_take(&sb);
        return false;
    }
    before = move_catalog_dump_overrides(over);
    s = locate(em, over, field, true, &tw);
    if (!s.cont) {
        *err = *s.note ? util_xstrdup(s.note) : format("%s: %s cannot be edited", em->label, field);
        ok = false;
    } else if (is_flag_field(field)) {
        if (truth(value)) {
            pyjson_obj_set(s.cont, s.key, pyjson_new_bool(true));
        } else {
            pyjson_obj_del(s.cont, s.key);
            /* a per-version or shared measure entry can also force "no hitbox": a cleared box clears it too */
            if (!strcmp(field, "non_attack") && kind_is(em, "spec", "hyper"))
                pyjson_obj_del(move_measure(over, em, &tw), "non_attack");
        }
    } else if (!strcmp(field, "properties")) {
        StrList props = {0};
        if (is_type(value, PYJSON_STRING)) {
            props = override_edit_parse_properties(pyjson_get_str(value));
        } else if (is_type(value, PYJSON_ARRAY)) {
            for (size_t i = 0; i < pyjson_arr_len(value); i++) VEC_PUSH(&props, py_str(pyjson_arr_get(value, i)));
        } else if (is_type(value, PYJSON_OBJECT)) {
            for (size_t i = 0; i < pyjson_obj_len(value); i++) strlist_push(&props, pyjson_obj_key(value, i));
        } else {
            util_die("override_edit: the properties value is not iterable (the Python raises TypeError)");
        }
        if (props.n) pyjson_obj_set(s.cont, s.key, string_list(&props));
        else pyjson_obj_del(s.cont, s.key);
        strlist_free(&props);
    } else {
        char *raw = py_str(value), *text = util_py_strip(raw);
        free(raw);
        if (!strcmp(field, "distance") && *text && !in_list(text, override_edit_distances, 2)) {
            *err = util_xstrdup("distance must be one of close, mid (or empty)");
            ok = false;
        } else if (!strcmp(field, "setup") && *text) {
            /* the harness refuses a setup with a token it does not read (training_measure_fmt.h), so the field takes none */
            char why[160];
            if (training_measure_setup_check(text, why, sizeof why)) {
                pyjson_obj_set(s.cont, s.key, pyjson_new_cstr(text));
            } else {
                *err = format("setup: %s", why);
                ok = false;
            }
        } else if (*text) {
            pyjson_obj_set(s.cont, s.key, pyjson_new_cstr(text));
        } else {
            pyjson_obj_del(s.cont, s.key);
        }
        free(text);
    }
    if (ok) {
        for (size_t i = 0; i < 5; i++) {
            PyJson *c = pyjson_obj_get(over, CONTAINERS[i]);
            if (!is_type(c, PYJSON_OBJECT)) continue;
            prune(c);
            if (!pyjson_obj_len(c)) pyjson_obj_del(over, CONTAINERS[i]);
        }
        after = move_catalog_dump_overrides(over);
        *changed = strcmp(after, before) != 0;
        free(after);
    }
    free(before);
    slot_free(&s);
    throwaway_free(&tw);
    return ok;
}

/* ---- character traits ---- */

/* get_traits */
StrList override_edit_get_traits(const PyJson *over)
{
    const PyJson *t;
    StrList out = {0};
    need_object(over, "the override data");
    t = pyjson_obj_get(over, "traits");
    if (!truth(t)) return out;
    if (is_type(t, PYJSON_ARRAY)) {
        for (size_t i = 0; i < pyjson_arr_len(t); i++) VEC_PUSH(&out, py_str(pyjson_arr_get(t, i)));
    } else if (is_type(t, PYJSON_OBJECT)) {
        for (size_t i = 0; i < pyjson_obj_len(t); i++) strlist_push(&out, pyjson_obj_key(t, i));
    } else if (is_type(t, PYJSON_STRING)) {
        const char *p = pyjson_get_str(t); /* a str iterates its characters */
        while (*p) {
            size_t n = 1;
            while (((unsigned char)p[n] & 0xC0) == 0x80) n++;
            VEC_PUSH(&out, format("%.*s", (int)n, p));
            p += n;
        }
    } else {
        util_die("override_edit: traits is not iterable (the Python raises TypeError)");
    }
    return out;
}

/* set_traits */
bool override_edit_set_traits(PyJson *over, const char *text)
{
    StrList lines = util_py_splitlines(text, false), traits = {0}, cur;
    bool same;
    for (size_t i = 0; i < lines.n; i++) {
        char *s = util_py_strip(lines.v[i]);
        if (*s) VEC_PUSH(&traits, s);
        else free(s);
    }
    strlist_free(&lines);
    cur = override_edit_get_traits(over);
    same = cur.n == traits.n;
    for (size_t i = 0; same && i < cur.n; i++) same = !strcmp(cur.v[i], traits.v[i]);
    strlist_free(&cur);
    if (same && (pyjson_obj_get(over, "traits") != NULL) == (traits.n > 0)) {
        strlist_free(&traits);
        return false;
    }
    if (traits.n) pyjson_obj_set(over, "traits", string_list(&traits));
    else pyjson_obj_del(over, "traits");
    strlist_free(&traits);
    return true;
}

/* traits_text */
char *override_edit_traits_text(const PyJson *over)
{
    StrList t = override_edit_get_traits(over);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < t.n; i++) sb_printf(&sb, "%s%s", i ? "\n" : "", t.v[i]);
    strlist_free(&t);
    return sb_take(&sb);
}
