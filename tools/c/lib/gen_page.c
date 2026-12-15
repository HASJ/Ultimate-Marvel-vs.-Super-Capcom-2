#include "gen_page.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "constants.h"

#define ROW_STRINGS(X) \
    X(sec) X(name) X(input) X(st) X(act) X(rec) X(hit) X(blk) X(src) \
    X(move_id) X(measure_input) X(guard) X(setup) X(measured_note)
#define ROW_LISTS(X) X(props) X(timers) X(notes) X(adv_dash)
#define ROW_OBJECTS(X) X(computed) X(routines) X(spawn) X(recipe)
#define ROW_FLAGS(X) X(non_attack) X(child) X(unused)
#define ASSIST_STRINGS(X) X(slot) X(name) X(kind) X(thc)

GenRow gen_row_new(const char *sec, const char *name, const char *input)
{
    return (GenRow){
        .sec = util_xstrdup(sec), .name = util_xstrdup(name), .input = util_xstrdup(input),
        .st = util_xstrdup("-"), .act = util_xstrdup("-"), .rec = util_xstrdup("-"),
        .hit = util_xstrdup("-"), .blk = util_xstrdup("-"), .src = util_xstrdup("-"),
        .move_id = util_xstrdup(""), .measure_input = util_xstrdup(""),
        .guard = util_xstrdup("none"), .setup = util_xstrdup("close"),
        .computed = pyjson_new_object(), .measured_note = util_xstrdup(""),
        .routines = pyjson_new_object(), .spawn = pyjson_new_object(), .recipe = pyjson_new_object(),
    };
}

GenAssistRow gen_assist_new(const char *slot, const char *name, const char *kind, const char *thc)
{
    return (GenAssistRow){
        .slot = util_xstrdup(slot), .name = util_xstrdup(name),
        .kind = util_xstrdup(kind), .thc = util_xstrdup(thc),
    };
}

GenCharPage gen_page_new(int64_t char_id, const char *name)
{
    return (GenCharPage){.char_id = char_id, .name = util_xstrdup(name)};
}

void gen_row_free(GenRow *row)
{
#define FREE_STR(member) free(row->member);
#define FREE_LIST(member) strlist_free(&row->member);
#define FREE_OBJ(member) pyjson_free(row->member);
    ROW_STRINGS(FREE_STR)
    ROW_LISTS(FREE_LIST)
    ROW_OBJECTS(FREE_OBJ)
#undef FREE_STR
#undef FREE_LIST
#undef FREE_OBJ
    free(row->form);
    free(row->air);
    free(row->down);

    VEC_FREE(&row->states);

    *row = (GenRow){0};
}

void gen_assist_free(GenAssistRow *assist)
{
#define FREE_STR(member) free(assist->member);
    ASSIST_STRINGS(FREE_STR)
#undef FREE_STR
    strlist_free(&assist->props);
    *assist = (GenAssistRow){0};
}

void gen_page_free(GenCharPage *page)
{
    for (size_t i = 0; i < page->assists.n; i++) gen_assist_free(&page->assists.v[i]);
    for (size_t i = 0; i < page->rows.n; i++) gen_row_free(&page->rows.v[i]);
    VEC_FREE(&page->assists);
    VEC_FREE(&page->rows);
    strlist_free(&page->traits);
    strlist_free(&page->notes);
    free(page->name);
    *page = (GenCharPage){0};
}

void gen_pages_free(GenPages *pages)
{
    for (size_t i = 0; i < pages->n; i++) gen_page_free(&pages->v[i]);
    VEC_FREE(pages);
}

static const PyJson *field(const PyJson *obj, const char *key)
{
    const PyJson *value = pyjson_obj_get(obj, key);
    if (!value) util_die("recorded page is missing %s", key);
    return value;
}

static StrList read_list(const PyJson *arr)
{
    StrList list = {0};
    for (size_t i = 0; i < pyjson_arr_len(arr); i++)
        strlist_push(&list, pyjson_get_str(pyjson_arr_get(arr, i)));
    return list;
}

static GenOptionalInt read_optional_int(const PyJson *v)
{
    if (pyjson_type(v) == PYJSON_NULL) return (GenOptionalInt){0};
    return (GenOptionalInt){true, pyjson_get_int(v)};
}

static GenRow read_row(const PyJson *obj)
{
    GenRow row = {0};
#define READ_STR(member) row.member = util_xstrdup(pyjson_get_str(field(obj, #member)));
#define READ_LIST(member) row.member = read_list(field(obj, #member));
#define READ_OBJ(member) row.member = pyjson_copy(field(obj, #member));
#define READ_BOOL(member) row.member = pyjson_get_bool(field(obj, #member));
    ROW_STRINGS(READ_STR)
    ROW_LISTS(READ_LIST)
    ROW_OBJECTS(READ_OBJ)
    ROW_FLAGS(READ_BOOL)
#undef READ_STR
#undef READ_LIST
#undef READ_OBJ
#undef READ_BOOL
    const PyJson *form = field(obj, "form");
    if (pyjson_type(form) != PYJSON_NULL) row.form = util_xstrdup(pyjson_get_str(form));
    row.atck_no = read_optional_int(field(obj, "atck_no"));
    row.run_busy = read_optional_int(field(obj, "run_busy"));
    {
        const PyJson *air = pyjson_obj_get(obj, "air");
        const PyJson *down = pyjson_obj_get(obj, "down");
        if (air && pyjson_type(air) == PYJSON_STRING) row.air = util_xstrdup(pyjson_get_str(air));
        if (down && pyjson_type(down) == PYJSON_STRING) row.down = util_xstrdup(pyjson_get_str(down));
    }
    const PyJson *states = field(obj, "states");
    for (size_t i = 0; i < pyjson_arr_len(states); i++) {
        const PyJson *state = pyjson_arr_get(states, i);
        GenState item = {
            pyjson_get_int(pyjson_arr_get(state, 0)),
            pyjson_get_int(pyjson_arr_get(state, 1)),
            pyjson_get_bool(pyjson_arr_get(state, 2)),
        };
        VEC_PUSH(&row.states, item);
    }
    return row;
}

static GenAssistRow read_assist(const PyJson *obj)
{
    GenAssistRow assist = {0};
#define READ_STR(member) assist.member = util_xstrdup(pyjson_get_str(field(obj, #member)));
    ASSIST_STRINGS(READ_STR)
#undef READ_STR
    assist.props = read_list(field(obj, "props"));
    const PyJson *air = field(obj, "air");
    if (pyjson_type(air) != PYJSON_NULL) assist.air = (GenOptionalBool){true, pyjson_get_bool(air)};
    return assist;
}

GenCharPage gen_page_read(const char *path)
{
    size_t len;
    unsigned char *text = util_read_bytes(path, &len);
    if (!text) util_die("cannot read %s", path);
    char *error = NULL;
    PyJson *obj = pyjson_loads((const char *)text, len, &error);
    free(text);
    if (!obj) util_die("%s: %s", path, error);
    GenCharPage page = gen_page_new(pyjson_get_int(field(obj, "char_id")), pyjson_get_str(field(obj, "name")));
    page.full = pyjson_get_bool(field(obj, "full"));
    {
        const PyJson *stances_built = pyjson_obj_get(obj, "stances_built");
        if (stances_built && pyjson_type(stances_built) == PYJSON_BOOL) {
            page.stances_built = pyjson_get_bool(stances_built);
        }
    }
    page.traits = read_list(field(obj, "traits"));
    page.notes = read_list(field(obj, "notes"));
    const PyJson *assists = field(obj, "assists"), *rows = field(obj, "rows");
    for (size_t i = 0; i < pyjson_arr_len(assists); i++) {
        GenAssistRow assist = read_assist(pyjson_arr_get(assists, i));
        VEC_PUSH(&page.assists, assist);
    }
    for (size_t i = 0; i < pyjson_arr_len(rows); i++) {
        GenRow row = read_row(pyjson_arr_get(rows, i));
        VEC_PUSH(&page.rows, row);
    }
    pyjson_free(obj);
    return page;
}

static PyJson *write_list(const StrList *list)
{
    PyJson *arr = pyjson_new_array();
    for (size_t i = 0; i < list->n; i++) pyjson_arr_append(arr, pyjson_new_cstr(list->v[i]));
    return arr;
}

static PyJson *write_optional_int(GenOptionalInt v)
{
    return v.present ? pyjson_new_int(v.value) : pyjson_new_null();
}

static PyJson *write_row(const GenRow *row)
{
    PyJson *obj = pyjson_new_object();
#define WRITE_STR(member) pyjson_obj_set(obj, #member, pyjson_new_cstr(row->member));
#define WRITE_LIST(member) pyjson_obj_set(obj, #member, write_list(&row->member));
#define WRITE_OBJ(member) pyjson_obj_set(obj, #member, pyjson_copy(row->member));
#define WRITE_FLAG(member) pyjson_obj_set(obj, #member, pyjson_new_bool(row->member));
    /* the fields in the order of the Python dataclass Row, as dataclasses.asdict writes them */
    WRITE_STR(sec) WRITE_STR(name) WRITE_STR(input) WRITE_STR(st) WRITE_STR(act) WRITE_STR(rec) WRITE_STR(hit)
    WRITE_STR(blk) WRITE_STR(src) WRITE_LIST(props) WRITE_STR(move_id) WRITE_STR(measure_input) WRITE_STR(guard)
    WRITE_STR(setup) WRITE_LIST(timers) WRITE_LIST(notes) WRITE_OBJ(computed) WRITE_STR(measured_note)
    WRITE_FLAG(non_attack) WRITE_FLAG(child)
    PyJson *states = pyjson_new_array();
    for (size_t i = 0; i < row->states.n; i++) {
        const GenState *state = &row->states.v[i];
        PyJson *item = pyjson_new_array();
        pyjson_arr_append(item, pyjson_new_int(state->group));
        pyjson_arr_append(item, pyjson_new_int(state->anim));
        pyjson_arr_append(item, pyjson_new_bool(state->effect));
        pyjson_arr_append(states, item);
    }
    pyjson_obj_set(obj, "states", states);
    pyjson_obj_set(obj, "atck_no", write_optional_int(row->atck_no));
    WRITE_OBJ(routines) WRITE_OBJ(spawn) WRITE_FLAG(unused)
    pyjson_obj_set(obj, "form", row->form ? pyjson_new_cstr(row->form) : pyjson_new_null());
    WRITE_OBJ(recipe) WRITE_LIST(adv_dash)
    pyjson_obj_set(obj, "run_busy", write_optional_int(row->run_busy));
    if (row->air) pyjson_obj_set(obj, "air", pyjson_new_cstr(row->air));
    if (row->down) pyjson_obj_set(obj, "down", pyjson_new_cstr(row->down));
#undef WRITE_FLAG
#undef WRITE_OBJ
#undef WRITE_LIST
#undef WRITE_STR
    return obj;
}

static PyJson *write_assist(const GenAssistRow *assist)
{
    PyJson *obj = pyjson_new_object();
#define WRITE_STR(member) pyjson_obj_set(obj, #member, pyjson_new_cstr(assist->member));
    ASSIST_STRINGS(WRITE_STR)
#undef WRITE_STR
    pyjson_obj_set(obj, "props", write_list(&assist->props));
    pyjson_obj_set(obj, "air", assist->air.present ? pyjson_new_bool(assist->air.value) : pyjson_new_null());
    return obj;
}

void gen_page_write(const GenCharPage *page, const char *path)
{
    PyJson *obj = pyjson_new_object(), *assists = pyjson_new_array(), *rows = pyjson_new_array();
    pyjson_obj_set(obj, "char_id", pyjson_new_int(page->char_id));
    pyjson_obj_set(obj, "name", pyjson_new_cstr(page->name));
    pyjson_obj_set(obj, "full", pyjson_new_bool(page->full));
    if (page->stances_built) pyjson_obj_set(obj, "stances_built", pyjson_new_bool(true));
    for (size_t i = 0; i < page->assists.n; i++) pyjson_arr_append(assists, write_assist(&page->assists.v[i]));
    pyjson_obj_set(obj, "assists", assists);
    pyjson_obj_set(obj, "traits", write_list(&page->traits));
    for (size_t i = 0; i < page->rows.n; i++) pyjson_arr_append(rows, write_row(&page->rows.v[i]));
    pyjson_obj_set(obj, "rows", rows);
    pyjson_obj_set(obj, "notes", write_list(&page->notes));
    char *json = pyjson_dumps(obj, -1, false, true);
    StrBuf out;
    sb_init(&out);
    sb_puts(&out, json);
    sb_putc(&out, '\n');
    gen_outputs_write_text(path, out.s);
    sb_free(&out);
    free(json);
    pyjson_free(obj);
}

char *gen_page_char_name(int64_t char_id)
{
    const ConstChar *ch = constants_char_by_id(char_id);
    if (ch) return util_xstrdup(ch->name);
    char id[24];
    gen_page_format_id(char_id, id);
    for (char *p = id; *p; p++) {
        if (*p >= 'a' && *p <= 'f') *p = (char)(*p - 'a' + 'A');
    }
    StrBuf out;
    sb_init(&out);
    sb_printf(&out, "Char %s", id);
    return sb_take(&out);
}

char *gen_page_slug(const GenCharPage *page)
{
    StrBuf out;
    sb_init(&out);
    bool separator = false;
    for (const unsigned char *p = (const unsigned char *)page->name; *p; p++) {
        int c = *p;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (separator) sb_putc(&out, '_');
            sb_putc(&out, (char)c);
            separator = false;
        } else {
            separator = out.len != 0;
        }
    }
    return sb_take(&out);
}

GenCharIds gen_page_parse_chars(const char *spec)
{
    GenCharIds ids = {0};
    if (!spec || !*spec) {
        for (int64_t id = 0; id < GEN_ALL_CHARS; id++) VEC_PUSH(&ids, id);
        return ids;
    }

    char *copy = util_xstrdup(spec);
    char *token = copy;
    for (;;) {
        char *comma = strchr(token, ',');
        if (comma) *comma = '\0';
        while (util_py_isspace((unsigned char)*token)) token++;
        if (*token)
            {
            int64_t id;
            if (!util_py_int(token, 16, &id)) util_die("invalid hexadecimal character id: %s", token);
            VEC_PUSH(&ids, id);
        }
        if (!comma) break;
        token = comma + 1;
    }
    free(copy);
    return ids;
}

void gen_page_format_id(int64_t id, char buf[24])
{
    uint64_t magnitude = id < 0 ? (uint64_t)(-(id + 1)) + 1 : (uint64_t)id;
    if (id < 0) snprintf(buf, 24, "-%" PRIx64, magnitude);
    else snprintf(buf, 24, "%02" PRIx64, magnitude);
}

size_t gen_page_text_width(const char *s)
{
    size_t width = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if ((*p & 0xc0) != 0x80) width++;
    return width;
}
