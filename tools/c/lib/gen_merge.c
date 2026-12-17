#include "gen_page.h"

#include <string.h>
#include <windows.h>

enum { ST, ACT, REC, HIT, BLK, NUM_COLUMNS };
static const char *const keys[] = {"st", "act", "rec", "hit", "blk"};
static const char *const labels[] = {"St", "Act", "Rec", "Hit", "Blk"};
static const char *const keep_flags[] = {"keep_st", "keep_act", "keep_rec"};

static void read_measurements(const char *path, GenMeasurements *out)
{
    char *text = util_read_text(path);
    if (!text) util_die("cannot read %s", path);
    StrList lines = util_py_splitlines(text, false);
    free(text);
    char *header = util_py_strip(lines.n ? lines.v[0] : "");
    if (strcmp(header, GEN_RES_MAGIC)) util_die("%s: first line must be '" GEN_RES_MAGIC "'", path);
    free(header);
    for (size_t i = 1; i < lines.n; i++) {
        StrList fields = util_py_split(lines.v[i], "\t");
        if (!strcmp(fields.v[0], "RES")) {
            while (fields.n < TM_RES_FIELDS) strlist_push(&fields, "");
            int64_t id;
            if (!util_py_int(fields.v[TM_RES_CHAR], 16, &id)) util_die("%s:%zu: invalid character id", path, i + 1);
            GenMeasured item = {
                .char_id = id,
                .move_id = fields.v[TM_RES_MOVE], .status = fields.v[TM_RES_STATUS], .st = fields.v[TM_RES_ST],
                .act = fields.v[TM_RES_ACT], .act_hits = fields.v[TM_RES_ACT_HITS], .rec = fields.v[TM_RES_REC],
                .hit = fields.v[TM_RES_HIT], .blk = fields.v[TM_RES_BLK], .note = fields.v[TM_RES_NOTE],
                .air = fields.v[TM_RES_AIR], .down = fields.v[TM_RES_DOWN],
            };
            for (size_t j = TM_RES_MOVE; j < TM_RES_FIELDS; j++) fields.v[j] = NULL;
            VEC_PUSH(out, item);
        }
        strlist_free(&fields);
    }
    strlist_free(&lines);
}

GenMeasurements gen_merge_parse_measured(const char *path)
{
    GenMeasurements out = {0};
    DWORD attrs = GetFileAttributesA(path);
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        read_measurements(path, &out);
    } else {
        GenCharIds ids = gen_outputs_char_files(path, ".txt");
        for (size_t i = 0; i < ids.n; i++) {
            char *file = gen_outputs_char_file(path, ids.v[i], ".txt");
            read_measurements(file, &out);
            free(file);
        }
        VEC_FREE(&ids);
    }
    return out;
}

void gen_merge_measurements_free(GenMeasurements *measurements)
{
    for (size_t i = 0; i < measurements->n; i++) {
        GenMeasured *r = &measurements->v[i];
        free(r->move_id);
        free(r->status);
        free(r->st);
        free(r->act);
        free(r->act_hits);
        free(r->rec);
        free(r->hit);
        free(r->blk);
        free(r->note);
        free(r->air);
        free(r->down);
    }
    VEC_FREE(measurements);
}

static char *norm_num(const char *text)
{
    char *value = util_py_strip(text);
    if (*value) return value;
    free(value);
    return util_xstrdup("-");
}

static const char *column(const PyJson *values, const char *key)
{
    const PyJson *v = pyjson_obj_get(values, key);
    return v ? pyjson_get_str(v) : "-";
}

static bool has(const StrList *list, const char *needle)
{
    for (size_t i = 0; i < list->n; i++) if (!strcmp(list->v[i], needle)) return true;
    return false;
}

static size_t field_bytes(const char *s)
{
    size_t i = 0, count = 0;
    for (; s[i]; i++) {
        if (((unsigned char)s[i] & 0xc0) == 0x80) continue;
        if (count == GEN_MAX_FIELD) break;
        count++;
    }
    return i;
}

static PyJson *measured_values(const GenMeasured *res, const PyJson *computed, const StrList *notes)
{
    char *raw[] = {norm_num(res->st), norm_num(res->act), norm_num(res->rec), norm_num(res->hit), norm_num(res->blk)};
    char *hits = norm_num(res->act_hits);
    if (strcmp(hits, "-") && strcmp(hits, raw[ACT])) {
        StrBuf out;
        sb_init(&out);
        sb_printf(&out, "%s(%s)", raw[ACT], hits);
        free(raw[ACT]);
        raw[ACT] = sb_take(&out);
    }
    free(hits);
    PyJson *values = pyjson_new_object();
    for (size_t i = 0; i < NUM_COLUMNS; i++) {
        const char *value = raw[i];
        if (i < HIT ? has(notes, keep_flags[i]) : !strcmp(value, "-")) value = column(computed, keys[i]);
        if (i == ACT && has(notes, "until_land")) value = "-";
        pyjson_obj_set(values, keys[i], pyjson_new_string(value, field_bytes(value)));
        free(raw[i]);
    }
    return values;
}

PyJson *gen_merge_measured_page_values(const GenMeasured *res, const PyJson *computed)
{
    StrList notes = util_py_split(res->note, ",");
    PyJson *values = measured_values(res, computed, &notes);
    strlist_free(&notes);
    return values;
}

static void replace_owned(char **field, const char *value)
{
    free(*field);
    *field = util_xstrdup(value);
}

static void remove_note(StrList *list, const char *note)
{
    size_t kept = 0;
    for (size_t i = 0; i < list->n; i++) {
        char *item = list->v[i];
        if (!strcmp(item, note)) free(item);
        else list->v[kept++] = item;
    }
    list->n = kept;
}

static bool skip_column(const GenRow *row, const PyJson *computed, const char *key, bool until_land)
{
    return (until_land && !strcmp(key, "act")) || (!strcmp(column(computed, key), "-") && has(&row->adv_dash, key));
}

static void computed_props(GenRow *row, const GenMeasured *res, const PyJson *computed, const PyJson *measured,
                           const StrList *notes)
{
    char *hit = norm_num(res->hit), *blk = norm_num(res->blk);
    StrBuf props;
    sb_init(&props);
    for (size_t i = 0; i < NUM_COLUMNS; i++) {
        bool kept = i < HIT ? has(notes, keep_flags[i]) : !strcmp(i == HIT ? hit : blk, "-");
        const char *shown = column(measured, keys[i]);
        const char *calc = column(computed, keys[i]);
        size_t width = field_bytes(calc);
        if (kept && strcmp(shown, "-") && strlen(shown) == width && !strncmp(shown, calc, width)) {
            sb_puts(&props, props.len ? "/" : "Calc:");
            sb_puts(&props, labels[i]);
        }
    }
    if (props.len) strlist_push(&row->props, props.s);
    sb_free(&props);
    free(hit);
    free(blk);
}

static bool truthy(const PyJson *value)
{
    if (!value) return false;
    switch (pyjson_type(value)) {
    case PYJSON_NULL: return false;
    case PYJSON_BOOL: return pyjson_get_bool(value);
    case PYJSON_INT: return pyjson_get_int(value) != 0;
    case PYJSON_FLOAT: return pyjson_get_float(value) != 0;
    case PYJSON_STRING: return pyjson_get_strlen(value) != 0;
    case PYJSON_ARRAY: return pyjson_arr_len(value) != 0;
    case PYJSON_OBJECT: return pyjson_obj_len(value) != 0;
    }
    return false;
}

static PyJson *delta(const char *a, const char *b)
{
    int64_t before, after;
    if (!util_py_int(a, 10, &before) || !util_py_int(b, 10, &after)) return pyjson_new_null();
    return pyjson_new_int(util_sub(after, before));
}

static PyJson *entry(const GenCharPage *page, const GenRow *row, const PyJson *computed,
                     const PyJson *measured, const GenMeasured *res, bool until_land)
{
    char hex[24];
    gen_page_format_id(page->char_id, hex);
    PyJson *item = pyjson_new_object();
    pyjson_obj_set(item, "char", pyjson_new_cstr(hex));
    pyjson_obj_set(item, "name", pyjson_new_cstr(page->name));
    pyjson_obj_set(item, "move_id", pyjson_new_cstr(row->move_id));
    pyjson_obj_set(item, "move", pyjson_new_cstr(row->name));
    pyjson_obj_set(item, "input", pyjson_new_cstr(row->input));
    pyjson_obj_set(item, "kind", pyjson_new_cstr(row->sec));
    bool air = truthy(pyjson_obj_get(row->recipe, "air")) ||
               util_startswith(row->input, "j.") || util_startswith(row->input, "air ");
    pyjson_obj_set(item, "air", pyjson_new_bool(air));
    pyjson_obj_set(item, "status", pyjson_new_cstr(res->status));
    pyjson_obj_set(item, "computed", pyjson_copy(computed));
    pyjson_obj_set(item, "measured", measured ? pyjson_copy(measured) : pyjson_new_null());
    PyJson *deltas = pyjson_new_object();
    if (measured) {
        for (size_t i = 0; i < pyjson_obj_len(computed); i++) {
            const char *key = pyjson_obj_key(computed, i);
            if (skip_column(row, computed, key, until_land)) continue;
            const char *old = pyjson_get_str(pyjson_obj_val(computed, i));
            const char *new_value = column(measured, key);
            if (strcmp(old, new_value)) pyjson_obj_set(deltas, key, delta(old, new_value));
        }
    }
    pyjson_obj_set(item, "deltas", deltas);
    pyjson_obj_set(item, "note", pyjson_new_cstr(res->note));
    PyJson *timers = pyjson_new_array();
    for (size_t i = 0; i < row->timers.n; i++) pyjson_arr_append(timers, pyjson_new_cstr(row->timers.v[i]));
    pyjson_obj_set(item, "code_timers", timers);
    return item;
}

static void overlay(GenCharPage *page, GenRow *row, const GenMeasured *res, PyJson *mismatches)
{
    char **fields[] = {&row->st, &row->act, &row->rec, &row->hit, &row->blk};
    PyJson *computed = pyjson_copy(row->computed);
    if (!pyjson_obj_len(computed)) {
        for (size_t i = 0; i < NUM_COLUMNS; i++) pyjson_obj_set(computed, keys[i], pyjson_new_cstr(*fields[i]));
    }
    replace_owned(&row->measured_note, res->note);
    if (strcmp(res->status, "OK")) {
        if (!strcmp(row->src, "C")) pyjson_arr_append(mismatches, entry(page, row, computed, NULL, res, false));
        pyjson_free(computed);
        return;
    }

    StrList notes = util_py_split(res->note, ",");
    PyJson *measured = measured_values(res, computed, &notes);
    for (size_t i = 0; i < NUM_COLUMNS; i++) replace_owned(fields[i], column(measured, keys[i]));
    replace_owned(&row->src, "M");
    StrBuf note;
    sb_init(&note);
    if (strcmp(row->rec, "-")) {
        sb_printf(&note, "%s: recovery continues in a later state, so it is not listed", row->name);
        remove_note(&row->notes, note.s);
        remove_note(&page->notes, note.s);
        sb_clear(&note);
    }
    bool until_land = has(&notes, "until_land");
    if (until_land) {
        sb_printf(&note, "%s: stays active until it lands, so the active frames are not listed", row->name);
        if (!has(&page->notes, note.s)) strlist_push(&page->notes, note.s);
    }
    sb_free(&note);

    computed_props(row, res, computed, measured, &notes);
    /* the outcomes against an airborne opponent and against one lying down, where measured and the data gives one:
       shown in the entry, and a difference is a mismatch of its own. A move that did not touch him ("-") says nothing. */
    bool differs = false;
    const char *const stance_keys[] = {"air", "down"};
    const char *const stance_got[] = {res->air, res->down}, *const stance_want[] = {row->air, row->down};
    for (size_t i = 0; i < 2; i++) {
        if (!stance_got[i] || !*stance_got[i] || !strcmp(stance_got[i], "-") || !stance_want[i]) continue;
        differs = differs || strcmp(stance_got[i], stance_want[i]);
        pyjson_obj_set(computed, stance_keys[i], pyjson_new_cstr(stance_want[i]));
        pyjson_obj_set(measured, stance_keys[i], pyjson_new_cstr(stance_got[i]));
    }

    for (size_t i = 0; i < NUM_COLUMNS && !differs; i++) {
        const char *key = keys[i];
        differs = !skip_column(row, computed, key, until_land) && strcmp(*fields[i], column(computed, key));
    }
    if (differs) pyjson_arr_append(mismatches, entry(page, row, computed, measured, res, until_land));

    pyjson_free(measured);
    pyjson_free(computed);
    strlist_free(&notes);
}

PyJson *gen_merge_measured(GenPages *pages, const GenMeasurements *measurements)
{
    PyJson *mismatches = pyjson_new_array();
    for (size_t i = 0; i < measurements->n; i++) {
        const GenMeasured *res = &measurements->v[i];
        GenCharPage *page = NULL;
        for (size_t j = pages->n; j > 0; j--) {
            if (pages->v[j - 1].char_id == res->char_id) {
                page = &pages->v[j - 1];
                break;
            }
        }
        if (!page) continue;
        for (size_t j = 0; j < page->rows.n; j++) {
            GenRow *row = &page->rows.v[j];
            if (strcmp(row->move_id, res->move_id)) continue;
            overlay(page, row, res, mismatches);
            break;
        }
    }
    return mismatches;
}

static const char *mismatch_char(const PyJson *entry)
{
    const PyJson *value = pyjson_obj_get(entry, "char");
    return value ? pyjson_get_str(value) : "";
}

static bool includes_char(const GenCharIds *chars, const char *id)
{
    for (size_t i = 0; i < chars->n; i++) {
        char selected[24];
        gen_page_format_id(chars->v[i], selected);
        if (!strcmp(selected, id)) return true;
    }
    return false;
}


typedef struct {
    const PyJson *entry;
    size_t order;
} MismatchEntry;

typedef VEC(MismatchEntry) MismatchEntries;

static int compare_mismatches(const void *a, const void *b)
{
    const MismatchEntry *x = a, *y = b;
    int diff = strcmp(mismatch_char(x->entry), mismatch_char(y->entry));
    return diff ? diff : (x->order > y->order) - (x->order < y->order);
}

static void append_mismatches(MismatchEntries *out, const PyJson *entries, const GenCharIds *except)
{
    for (size_t i = 0; i < pyjson_arr_len(entries); i++) {
        const PyJson *entry = pyjson_arr_get(entries, i);
        if (except && (pyjson_type(entry) != PYJSON_OBJECT || includes_char(except, mismatch_char(entry))))
            continue;
        MismatchEntry item = {entry, out->n};
        VEC_PUSH(out, item);
    }
}

static void sort_mismatches(MismatchEntries *entries)
{
    if (entries->n > 1) qsort(entries->v, entries->n, sizeof *entries->v, compare_mismatches);
}

PyJson *gen_merge_mismatch_groups(const PyJson *entries)
{
    MismatchEntries sorted = {0};
    append_mismatches(&sorted, entries, NULL);
    sort_mismatches(&sorted);

    PyJson *groups = pyjson_new_object();
    for (size_t i = 0; i < sorted.n; i++) {
        const PyJson *entry = sorted.v[i].entry;
        const char *id = mismatch_char(entry);
        PyJson *group = pyjson_obj_get(groups, id);
        if (!group) {
            group = pyjson_new_array();
            pyjson_obj_set(groups, id, group);
        }
        pyjson_arr_append(group, pyjson_copy(entry));
    }
    VEC_FREE(&sorted);
    return groups;
}

PyJson *gen_merge_mismatches(const PyJson *entries, const PyJson *previous, const GenCharIds *chars)
{
    MismatchEntries sorted = {0};
    append_mismatches(&sorted, previous, chars);
    append_mismatches(&sorted, entries, NULL);
    sort_mismatches(&sorted);

    PyJson *out = pyjson_new_array();
    for (size_t i = 0; i < sorted.n; i++) pyjson_arr_append(out, pyjson_copy(sorted.v[i].entry));
    VEC_FREE(&sorted);
    return out;
}
