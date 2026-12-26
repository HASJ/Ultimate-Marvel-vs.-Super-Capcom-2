#include "gen_build.h"
#include "gen_build_timing.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdarg.h>
#include <string.h>

#include "constants.h"
#include "frame_data_cmd.h"
#include "hit_audit.h"
#include "pyre.h"
#include "rearm.h"
#include "routine_run.h"
#include "span.h"

typedef VEC(GenRow) BuildRows;
typedef VEC(GenState) BuildStates;

typedef struct {
    const GenBuildOptions *options;
    const FdPlDatCharData *data;
    const McDefs *defs;
    const McSrc *src;
    const FdTimers *durations;
    const FdNamedLists *defence;
    McCommandInfoVec commands;
    FdI64Map command_types, command_acts;
    int64_t freeze;
    char *error;
} BuildPage;

static char *format(const char *fmt, ...) UTIL_PRINTF(1, 2);
static char *format(const char *fmt, ...)
{
    StrBuf s = {0};
    sb_init(&s);
    va_list ap;
    va_start(ap, fmt);
    sb_vprintf(&s, fmt, ap);
    va_end(ap);
    return sb_take(&s);
}

static void replace(char **field, const char *s)
{
    char *copy = util_xstrdup(s);
    free(*field);
    *field = copy;
}

static void take(char **field, char *s)
{
    free(*field);
    *field = s;
}

static const PyJson *get(const PyJson *object, const char *key)
{
    return object && pyjson_type(object) == PYJSON_OBJECT ? pyjson_obj_get(object, key) : NULL;
}

static bool truth(const PyJson *v)
{
    if (!v) return false;
    switch (pyjson_type(v)) {
    case PYJSON_NULL: return false;
    case PYJSON_BOOL: return pyjson_get_bool(v);
    case PYJSON_INT: return pyjson_get_int(v) != 0;
    case PYJSON_FLOAT: return pyjson_get_float(v) != 0;
    case PYJSON_STRING: return pyjson_get_strlen(v) != 0;
    case PYJSON_ARRAY: return pyjson_arr_len(v) != 0;
    case PYJSON_OBJECT: return pyjson_obj_len(v) != 0;
    }
    return false;
}

static const PyJson *pick(const PyJson *first, const PyJson *second)
{
    return truth(first) ? first : second;
}

static const char *string(const PyJson *v, const char *otherwise)
{
    return v && pyjson_type(v) == PYJSON_STRING ? pyjson_get_str(v) : otherwise;
}

static const char *str_or(const PyJson *v, const char *otherwise)
{
    const char *s = string(v, "");
    return *s ? s : otherwise;
}

static size_t array_len(const PyJson *v)
{
    return v && pyjson_type(v) == PYJSON_ARRAY ? pyjson_arr_len(v) : 0;
}

static PyJson *copy_or_null(const PyJson *v)
{
    return v ? pyjson_copy(v) : pyjson_new_null();
}

static bool has_text(const StrList *list, const char *text)
{
    for (size_t i = 0; i < list->n; i++) if (!strcmp(list->v[i], text)) return true;
    return false;
}

static StrList list_of(const PyJson *v)
{
    StrList out = {0};
    for (size_t i = 0; i < array_len(v); i++) strlist_push(&out, string(pyjson_arr_get(v, i), ""));
    return out;
}

static StrList list_copy(const StrList *list)
{
    StrList out = {0};
    for (size_t i = 0; i < list->n; i++) strlist_push(&out, list->v[i]);
    return out;
}

static PyJson *json_list(const StrList *xs)
{
    PyJson *out = pyjson_new_array();
    for (size_t i = 0; xs && i < xs->n; i++) pyjson_arr_append(out, pyjson_new_cstr(xs->v[i]));
    return out;
}

static GenOptionalInt number(const PyJson *v)
{
    if (!v || pyjson_type(v) == PYJSON_NULL) return (GenOptionalInt){0};
    if (pyjson_type(v) == PYJSON_INT) return (GenOptionalInt){true, pyjson_get_int(v)};
    if (pyjson_type(v) == PYJSON_STRING && pyjson_get_strlen(v)) {
        int64_t n;
        const char *s = pyjson_get_str(v);
        if (!util_py_int(s, 0, &n)) util_die("invalid override integer %s", s);
        return (GenOptionalInt){true, n};
    }
    return (GenOptionalInt){0};
}

static void json_string(PyJson *o, const char *key, const char *value)
{
    pyjson_obj_set(o, key, value ? pyjson_new_cstr(value) : pyjson_new_null());
}

static void json_flag(PyJson *o, const char *key, bool value)
{
    pyjson_obj_set(o, key, pyjson_new_bool(value));
}

static void json_integer(PyJson *o, const char *key, GenOptionalInt n)
{
    pyjson_obj_set(o, key, n.present ? pyjson_new_int(n.value) : pyjson_new_null());
}

static void save_columns(GenRow *row)
{
    pyjson_free(row->computed);
    row->computed = gen_build_row_values(row);
}

static bool matches(const char *pattern, const char *s)
{
    PyReMatch *m = pyre_search(pyre_cached(pattern, 0), s, 0, PYRE_END);
    if (!m) return false;
    pyre_match_free(m);
    return true;
}

bool gen_build_is_button(const char *command)
{
    return matches("(?:^|\\+)(?:[LMH])?[PK]$|any button$", command);
}

static bool exact_button(const char *version)
{
    return !strcmp(version, "LP") || !strcmp(version, "HP") ||
           !strcmp(version, "LK") || !strcmp(version, "HK");
}

static void strength(char **text, const char *version, bool hyper, bool display)
{
    const char *end_pattern = "(PP|KK|[LMH][PK]|Start)$";
    size_t n = strlen(*text);
    if (!n || !strchr("PK", (*text)[n - 1])) return;
    char button = (*text)[n - 1];
    if (hyper && !matches("(PP|KK|[LMH][PK])$", *text)) {
        take(text, format("%s%c", *text, button));
    } else if (!hyper && !matches(end_pattern, *text)) {
        if (exact_button(version) || (display && strlen(version) == 2)) {
            take(text, format("%.*s%s", (int)n - 1, *text, version));
        } else if (!strcmp(version, "L") || !strcmp(version, "H") || (display && strcmp(version, "*"))) {
            take(text, format("%.*s%s%c", (int)n - 1, *text, version, button));
        } else if (!display && !strcmp(version, "*")) {
            take(text, format("%.*sL%c", (int)n - 1, *text, button));
        }
    }
}

GenBuildInput gen_build_input_for(const char *command, const char *version, bool hyper)
{
    char *cmd = util_py_strip(command);
    GenBuildInput out = {util_replace(cmd, "any button", "any"), util_replace(cmd, "any button", "P")};
    if (!*cmd) {
        free(cmd);
        return out;
    }
    if (util_endswith(cmd, " mash")) {
        StrList words = util_py_split_ws(cmd);
        const char *token = words.v[0];
        char *button = strlen(token) != 1 ? util_xstrdup(token) :
                       exact_button(version) ? util_xstrdup(version) : format("L%s", token);
        StrBuf presses = {0};
        sb_init(&presses);
        for (size_t i = 0; i < 8; i++) sb_printf(&presses, "%s%s", i ? "," : "", button);
        take(&out.display, cmd);
        take(&out.measure, sb_take(&presses));
        free(button);
        strlist_free(&words);
        return out;
    }
    if (util_endswith(cmd, " release")) {
        const char *end = strchr(cmd, ']');
        if (end && end > cmd) take(&out.measure, format("[%.*s]", (int)(end - cmd - 1), cmd + 1));
        take(&out.display, cmd);
        return out;
    }
    if (strchr(cmd, ',')) {
        take(&out.measure, util_replace(out.measure, ", ", ","));
        if (matches("(?:^|[,+])(?:[LMH][PK])$|(?:PP|KK)$", out.measure)) {
            free(cmd);
            return out;
        }
    }
    bool air = util_startswith(cmd, "air ");
    if (air) replace(&out.measure, out.measure + 4);
    if (hyper || !matches("(PP|KK)$", out.measure)) {
        strength(&out.measure, version, hyper, false);
        strength(&out.display, version, hyper, true);
        if (exact_button(version) && !hyper && util_endswith(out.display, "any"))
            take(&out.display, format("%.*s%s", (int)strlen(out.display) - 3, out.display, version));
    }
    if (air) take(&out.measure, format("air %s", out.measure));
    free(cmd);
    return out;
}

char *gen_build_combine_inputs(const char *command, const StrList *alternatives)
{
    if (!alternatives || !alternatives->n) return util_xstrdup(command);
    StrList directions = {0}, buttons = {0};
    char *prefix = NULL;
    char *result = NULL;
    PyRe *pattern = pyre_cached("^(air )?(\\d+)\\+([PK]{1,2})$", 0);
    for (size_t i = 0; i <= alternatives->n; i++) {
        PyReMatch *m = pyre_match(pattern, i ? alternatives->v[i - 1] : command, 0, PYRE_END);
        if (!m) {
            result = util_xstrdup(command);
            break;
        }
        if (!i) prefix = pyre_m_group(m, 1);
        char *dir = pyre_m_group(m, 2), *btn = pyre_m_group(m, 3);
        if (!has_text(&directions, dir)) strlist_push(&directions, dir);
        if (!has_text(&buttons, btn)) strlist_push(&buttons, btn);
        free(dir);
        free(btn);
        pyre_match_free(m);
    }
    if (!result) {
        char *d = strlist_join(&directions, "/"), *b = strlist_join(&buttons, "/");
        result = format("%s%s+%s", prefix ? prefix : "", d, b);
        free(d);
        free(b);
    }
    free(prefix);
    strlist_free(&directions);
    strlist_free(&buttons);
    return result;
}

char *gen_build_setup_for(const char *command, bool air, bool hyper, const char *distance, bool high)
{
    const char *charge = util_startswith(command, "[4]") ? "," TM_TOK_CHARGE_BACK "50" :
                         util_startswith(command, "[2]") ? "," TM_TOK_CHARGE_DOWN "50" : "";
    return format("%s%s%s%s", distance, air ? (high ? "," TM_TOK_AIR "30" : "," TM_TOK_AIR "12") : "",
                  charge, hyper ? "," TM_TOK_GAUGE "3" : "");
}

bool gen_build_presses_in_move(const char *input)
{
    StrList tokens = util_py_split(input ? input : "", ",");
    const char *last = NULL, *before = NULL;
    bool repeated = false;
    for (size_t i = 0; i < tokens.n; i++) {
        char *s = util_py_strip(tokens.v[i]);
        take(&tokens.v[i], s);
        if (!*s) continue;
        if (util_startswith(s, "w:") || matches("^\\[[A-Z][A-Z0-9]*\\]", s)) {
            repeated = true;
            break;
        }
        before = last;
        last = s;
    }
    if (!repeated && before) repeated = !strcmp(last, before);
    strlist_free(&tokens);
    return repeated;
}

static char *normalize_key(const char *key)
{
    char *out = util_replace(key, ".", "");
    for (char *p = out; *p; p++) *p = (char)toupper((unsigned char)*p);
    return out;
}

static void lower(char *s)
{
    for (; *s; s++) *s = (char)tolower((unsigned char)*s);
}

static char *cmd_id(const char *prefix, const char *command)
{
    char *words = pyre_sub(pyre_cached("\\W+", 0), "_", command, 0);
    char *trimmed = util_py_strip_chars(words, "_");
    lower(trimmed);
    char *id = format("%s%s", prefix, trimmed);
    free(trimmed);
    free(words);
    return id;
}

static char *measure_command(const char *command)
{
    return pyre_sub(pyre_cached("(\\d)(?:/\\d)+", 0), "\\1", command, 0);
}

static bool state_ref(const PyJson *v, GenState *out)
{
    char *error = NULL;
    if (!v || !move_catalog_ref(v, &out->group, &out->anim, &error)) {
        free(error);
        return false;
    }
    out->effect = false;
    return true;
}

static PyJson *routines_of(const PyJson *entry)
{
    const PyJson *routines = get(entry, "routines");
    PyJson *out = pyjson_new_object();
    for (size_t i = 0; routines && pyjson_type(routines) == PYJSON_OBJECT && i < pyjson_obj_len(routines); i++) {
        const char *key = pyjson_obj_key(routines, i);
        PyJson *ref = pyjson_new_cstr(key);
        GenState state = {0};
        if (state_ref(ref, &state)) {
            char *normalized = format("%" PRId64 ":%" PRId64, state.group, state.anim);
            pyjson_obj_set(out, normalized, pyjson_copy(pyjson_obj_val(routines, i)));
            free(normalized);
        }
        pyjson_free(ref);
    }
    return out;
}

/* What the game makes of each hit row's reaction where a rule table changes it (frame_data_rule_reaction), from the
 * bounce rules of the options and the tables hit_audit finds in the source: in use while a page's rows are built, so
 * that the on-hit column and the properties are the hit's and not only the row's. */
static const FdReactions *reactions_begin(const GenBuildOptions *options, const FdPlDatCharData *data, FdReactions *mine)
{
    const BounceVec *bounce = options->bounce;
    HitAudit *audit = hit_audit_shared(options->root);
    hit_audit_note_inputs(audit, data->char_id);
    memset(mine, 0, sizeof *mine);
    mine->rows = data->hit_data.v;
    mine->n = data->hit_data.n;
    mine->dm = util_xmalloc(mine->n ? mine->n : 1);
    mine->dm_heavy = util_xmalloc(mine->n ? mine->n : 1);
    if (!options->air && !options->down) {
        mine->dm_air = util_xmalloc(mine->n ? mine->n : 1);
        mine->dm_down = util_xmalloc(mine->n ? mine->n : 1);
    }
    for (size_t i = 0; i < mine->n; i++) {
        unsigned effects = hit_audit_row_effects(audit, data->char_id, (int64_t)i);
        int64_t base_dm = mine->rows[i].damage_type & CONST_DM_NO_MASK;
        if (options->down) {
            const char *handler = hit_audit_handler(audit, 3, base_dm);
            mine->dm[i] = (uint8_t)(!handler ? base_dm : !strcmp(handler, "dm_air") ? 24 : !strcmp(handler, "dm_snap") ? 12 :
                                    !strcmp(handler, "dm_hold") ? 5 : base_dm);
            mine->dm_heavy[i] = mine->dm[i];
            continue;
        }
        if (options->air) {
            const char *handler = hit_audit_handler(audit, 2, base_dm);
            mine->dm[i] = (uint8_t)frame_data_air_reaction(data->char_id, (int64_t)i, base_dm,
                                                           handler ? hit_audit_reaction_of(audit, handler) : -1,
                                                           bounce ? bounce->v : NULL, bounce ? bounce->n : 0,
                                                           (effects >> HA_EFFECT_SOFT_DOWN) & 1,
                                                           (effects >> HA_EFFECT_HARD_DOWN) & 1);
            mine->dm_heavy[i] = mine->dm[i];
            continue;
        }
        /* on a standing opponent: the knockdown of ground_hit_rules is the version's own */
        for (int v = 0; v < 2; v++) {
            int ground_down = c_data_ground_down(bounce ? bounce->v : NULL, bounce ? bounce->n : 0, data->char_id,
                                                 (int64_t)i, v);
            (v ? mine->dm_heavy : mine->dm)[i] = (uint8_t)frame_data_rule_reaction(
                data->char_id, (int64_t)i, base_dm, bounce ? bounce->v : NULL,
                bounce ? bounce->n : 0, (effects >> HA_EFFECT_SOFT_DOWN) & 1, (effects >> HA_EFFECT_HARD_DOWN) & 1,
                ground_down);
        }
        {
            const char *air_handler = hit_audit_handler(audit, 2, base_dm);
            const char *down_handler = hit_audit_handler(audit, 3, base_dm);
            mine->dm_air[i] = (uint8_t)frame_data_air_reaction(
                data->char_id, (int64_t)i, base_dm,
                air_handler ? hit_audit_reaction_of(audit, air_handler) : -1,
                bounce ? bounce->v : NULL, bounce ? bounce->n : 0,
                (effects >> HA_EFFECT_SOFT_DOWN) & 1,
                (effects >> HA_EFFECT_HARD_DOWN) & 1);
            mine->dm_down[i] = (uint8_t)(!down_handler ? base_dm
                                         : !strcmp(down_handler, "dm_air") ? 24
                                         : !strcmp(down_handler, "dm_snap") ? 12
                                         : !strcmp(down_handler, "dm_hold") ? 5
                                         : base_dm);
        }
    }
    return frame_data_reactions_use(mine);
}

static void reactions_end(const FdReactions *before, FdReactions *mine)
{
    frame_data_reactions_use(before);
    free(mine->dm);
    free(mine->dm_heavy);
    free(mine->dm_air);
    free(mine->dm_down);
    memset(mine, 0, sizeof *mine);
}

/* The version of its move the hit rules see for a row (the attacker's atck_level: 0 light, 1 heavy): the level its
   options name, else the one its input's last button gives, as the game sets it from the button pressed
   (src/pl_act.c, src/pl_com.c): LP and LK are light, and so are the chain's MP and MK, which the light buttons give;
   HP and HK are heavy. Absent for an input that names no single button (236+K). */
static GenOptionalInt row_rule_level(const GenRow *row, const GenFillOpts *opts)
{
    GenOptionalInt level = {0};
    if (opts && opts->level.present) return (GenOptionalInt){true, opts->level.value ? 1 : 0};
    for (const char *p = row->input ? row->input : ""; p[0] && p[1]; p++) {
        if ((p[1] != 'P' && p[1] != 'K') || !strchr("LMH", p[0])) continue;
        level = (GenOptionalInt){true, p[0] == 'H'};
    }
    return level;
}

static void fill_row(BuildPage *build, GenRow *row, const GenState *states, size_t n_states,
                     GenOptionalInt atck, bool air, const GenFillOpts *opts)
{
    const BounceVec *bounce = build->options->bounce;
    GenFillOpts with = opts ? *opts : gen_build_fill_opts_default();
    with.rule_level = row_rule_level(row, opts);
    int version_before = frame_data_reactions_version(with.rule_level.present && with.rule_level.value);
    if (!build->error && !gen_build_fill_timing(row, build->data, states, n_states, atck, air,
                                                build->options->ref_damage, bounce ? bounce->v : NULL,
                                                bounce ? bounce->n : 0, &with, &build->error) && !build->error)
        build->error = util_xstrdup("could not compute move timing");
    frame_data_reactions_version(version_before);
}

static void recipe(GenRow *row, const char *kind, bool air, const StrList *extra)
{
    json_string(row->recipe, "kind", kind);
    json_flag(row->recipe, "air", air);
    pyjson_obj_set(row->recipe, "extra", json_list(extra));
}

static void recipe_nml(GenRow *row, const RearmNml *nml)
{
    if (!nml) return;
    PyJson *values = pyjson_new_array();
    pyjson_arr_append(values, pyjson_new_int(nml->group));
    pyjson_arr_append(values, pyjson_new_int(nml->no));
    pyjson_arr_append(values, pyjson_new_int(nml->lever));
    pyjson_obj_set(row->recipe, "nml", values);
}

static void drop_list(StrList *list, const char *text, bool prefix)
{
    size_t kept = 0;
    for (size_t i = 0; i < list->n; i++) {
        char *s = list->v[i];
        if (prefix ? util_startswith(s, text) : strstr(s, text) != NULL) free(s);
        else list->v[kept++] = s;
    }
    list->n = kept;
}

static void mark_code_timed(GenRow *row)
{
    replace(&row->st, "-");
    replace(&row->act, "-");
    replace(&row->rec, "-");
    replace(&row->hit, "-");
    replace(&row->blk, "-");
    free(row->air);
    row->air = NULL;
    free(row->down);
    row->down = NULL;
    drop_list(&row->notes, "recovery continues", false);
    VEC_PUSH(&row->notes, format("%s: timing depends on the code-controlled slide and follow-up; total timing is unknown",
                                 row->name));
    save_columns(row);
}

static const PyJson *extra_for(const PyJson *over, const char *input)
{
    const PyJson *extra = get(over, "normals_extra"), *result = NULL;
    if (!extra || pyjson_type(extra) != PYJSON_OBJECT) return NULL;
    char *want = normalize_key(input);
    for (size_t i = 0; i < pyjson_obj_len(extra); i++) {
        char *name = normalize_key(pyjson_obj_key(extra, i));
        if (!strcmp(name, want)) result = get(pyjson_obj_val(extra, i), "properties");
        free(name);
    }
    free(want);
    return result;
}

static const FdPlainNormal *plain_normal(const FdPlainNormalVec *normals, int64_t group, int64_t level)
{
    for (size_t i = 0; i < normals->n; i++) {
        const FdPlainNormal *normal = &normals->v[i];
        if (normal->fgrp == group && normal->level == level) return normal;
    }
    return NULL;
}

static void build_normals(BuildPage *build, const PyJson *over, const FdPlainNormalVec *plain, BuildRows *rows)
{
    static const char *const prefix[] = {"5", "5", "2", "2", "j.", "j."};
    static const char *const labels[] = {"Stand", "Stand", "Crouch", "Crouch", "Jump", "Jump"};
    for (int64_t group = 7; group <= 12; group++) {
        size_t index = (size_t)(group - 7);
        bool air = group >= 11;
        for (int64_t level = 0; level < 3; level++) {
            char button[] = {"LMH"[level], "PK"[index % 2], '\0'};
            char *input = format("%s%s", prefix[index], button);
            char *key = normalize_key(input);
            lower(key);
            StrList extra = list_of(extra_for(over, input));
            RearmNml nml = {group, level, rearm_lever_of(group, NULL)};
            GenFillOpts opts = gen_build_fill_opts_default();
            opts.extra_props = &extra;
            opts.nml = &nml;

            FdRangeVariant variants[2];
            size_t n_variants = frame_data_range_normal_variants(build->data->char_id, group, level, variants);
            for (size_t v = 0; v < n_variants; v++) {
                const FdRangeVariant *variant = &variants[v];
                char *name = format("%s (%s)", input, variant->name);
                GenRow row = gen_row_new("NORM", name, input);
                free(name);
                take(&row.move_id, format("norm_%s:%s", key, variant->name));
                replace(&row.measure_input, input);
                bool code_timed = group == 10 && !strcmp(variant->name, "far");
                GenState states[] = {{group, variant->anim, false}, {group, level + 6, false}};
                fill_row(build, &row, states, code_timed ? 2 : 1, (GenOptionalInt){true, variant->hit}, air, &opts);
                recipe(&row, "norm", air, &extra);
                json_flag(row.recipe, "code_timed", code_timed);
                recipe_nml(&row, &nml);
                char *setup = gen_build_setup_for("", air, false, TM_TOK_CLOSE, false);
                take(&row.setup, format("%s," TM_TOK_RANGE "%s", setup, variant->name));
                free(setup);
                if (code_timed) mark_code_timed(&row);
                VEC_PUSH(rows, row);
            }
            if (!n_variants) {
                GenState state = {group, level, false};
                GenOptionalInt atck = {true, (group - 7) * 3 + level};
                const FdPlainNormal *normal = plain_normal(plain, group, level);
                if (normal && (normal->group != group || normal->anim != level) &&
                    frame_data_has_anim(build->data, normal->group, normal->anim)) {
                    state.group = normal->group;
                    state.anim = normal->anim;
                    if (normal->has_atck_no) atck.value = normal->atck_no;
                }
                if (frame_data_has_anim(build->data, state.group, state.anim)) {
                    char *name = format("%s %s", labels[index], button);
                    GenRow row = gen_row_new("NORM", name, input);
                    free(name);
                    take(&row.move_id, format("norm_%s", key));
                    replace(&row.measure_input, input);
                    fill_row(build, &row, &state, 1, atck, air, &opts);
                    recipe(&row, "norm", air, &extra);
                    recipe_nml(&row, &nml);
                    take(&row.setup, gen_build_setup_for("", air, false, TM_TOK_CLOSE, false));
                    if (!strcmp(row.src, "-")) {
                        drop_list(&row.props, "Invuln", true);
                        save_columns(&row);
                        replace(&row.setup, TM_TOK_SKIP);
                    }
                    VEC_PUSH(rows, row);
                }
            }
            strlist_free(&extra);
            free(key);
            free(input);
        }
    }
}

static GenRow command_row(const char *name, const char *command)
{
    char *clean_name = gen_render_clean(name);
    GenRow row = gen_row_new("CMD", clean_name, command);
    free(clean_name);
    return row;
}

static void put_command(BuildRows *rows, const GenRow *row, bool replace_existing)
{
    for (size_t i = 0; i < rows->n; i++) {
        GenRow *existing = &rows->v[i];
        if (strcmp(existing->move_id, row->move_id)) continue;
        if (replace_existing) {
            gen_row_free(existing);
            *existing = *row;
        } else {
            GenRow discard = *row;
            gen_row_free(&discard);
        }
        return;
    }
    VEC_PUSH(rows, *row);
}

static void build_command_normals(BuildPage *build, const PyJson *over, const FdCommandNormalVec *auto_rows,
                                  BuildRows *rows)
{
    BuildRows commands = {0};
    const PyJson *names = get(over, "command_names");
    for (size_t i = 0; i < auto_rows->n; i++) {
        const FdCommandNormal *cn = &auto_rows->v[i];
        GenRow row = command_row(str_or(get(names, cn->command), cn->name), cn->command);
        take(&row.move_id, cmd_id("cmd_", cn->command));
        take(&row.measure_input, measure_command(cn->command));
        bool air = !strcmp(cn->stance, "jump");
        RearmNml nml = {.no = cn->kase};
        GenFillOpts opts = gen_build_fill_opts_default();
        if (rearm_command_group(cn->stance, cn->pk, &nml.group)) {
            StrList keys = {0};
            for (size_t k = 0; k < cn->nkeys; k++) strlist_push(&keys, cn->keys[k]);
            nml.lever = rearm_lever_of(nml.group, &keys);
            strlist_free(&keys);
            opts.nml = &nml;
        }
        StrList extra = list_of(extra_for(over, cn->command));
        opts.extra_props = &extra;
        GenState state = {cn->group, cn->anim, false};
        fill_row(build, &row, &state, 1, (GenOptionalInt){cn->has_atck_no, cn->atck_no}, air, &opts);
        recipe(&row, "cmd", air, &extra);
        recipe_nml(&row, opts.nml);
        take(&row.setup, gen_build_setup_for(cn->command, air, false, TM_TOK_CLOSE, !strcmp(cn->condition, "high")));
        if (!strcmp(row.src, "-")) replace(&row.guard, "auto");
        put_command(&commands, &row, false);
        strlist_free(&extra);
    }

    const PyJson *overrides = get(over, "command_normals");
    for (size_t i = 0; i < array_len(overrides); i++) {
        const PyJson *cn = pyjson_arr_get(overrides, i), *measure = get(cn, "measure");
        GenState state = {0};
        if (!state_ref(get(cn, "state"), &state)) continue;
        const char *cmd = string(get(cn, "command"), "");
        char *id = truth(get(cn, "key")) ? util_xstrdup(string(get(cn, "key"), "")) : cmd_id("cmd_", cmd);
        char *clean_cmd = gen_render_clean(cmd);
        GenRow row = command_row(string(get(cn, "name"), id), clean_cmd);
        free(clean_cmd);
        take(&row.move_id, id);
        const char *input = str_or(get(measure, "input"), NULL);
        take(&row.measure_input, input ? util_xstrdup(input) : measure_command(cmd));
        bool air = util_startswith(cmd, "j.");
        StrList extra = list_of(get(cn, "properties"));
        PyJson *routine_overrides = routines_of(cn);
        RearmNml nml = {0};
        GenFillOpts opts = gen_build_fill_opts_default();
        opts.extra_props = &extra;
        opts.routines = routine_overrides;
        opts.busy_timer = get(measure, "busy_timer");
        opts.freeze = truth(get(cn, "freeze")) ? build->freeze : 0;
        opts.presses = gen_build_presses_in_move(row.measure_input);
        opts.nml = rearm_command_nml(cmd, &nml) ? &nml : NULL;
        fill_row(build, &row, &state, 1, number(get(cn, "atck_no")), air, &opts);
        recipe(&row, "cmd", air, &extra);
        pyjson_obj_set(row.recipe, "busy_timer", copy_or_null(opts.busy_timer));
        json_integer(row.recipe, "freeze", (GenOptionalInt){true, opts.freeze});
        json_flag(row.recipe, "presses", opts.presses);
        recipe_nml(&row, opts.nml);
        const char *setup = str_or(get(measure, "setup"), NULL);
        take(&row.setup, setup ? util_xstrdup(setup) : gen_build_setup_for(cmd, air, false,
                         string(get(measure, "distance"), TM_TOK_CLOSE), false));
        if (!strcmp(row.src, "-")) {
            if (truth(get(measure, "distance")) || setup) replace(&row.guard, "auto");
            else replace(&row.setup, TM_TOK_SKIP);
        }
        put_command(&commands, &row, true);
        pyjson_free(routine_overrides);
        strlist_free(&extra);
    }

    for (size_t i = 0; i < commands.n; i++) VEC_PUSH(rows, commands.v[i]);
    VEC_FREE(&commands);
}

static void unique_move_id(GenRow *row, StrMap *seen)
{
    SmapVal count = smap_val_i(0);
    smap_get(seen, row->move_id, &count);
    smap_set(seen, row->move_id, smap_val_i(count.i + 1));
    if (count.i) take(&row->move_id, format("%s#%" PRId64, row->move_id, count.i + 1));
}

static void build_combo_rows(BuildPage *build, const FdTargetComboVec *combos, const char *title, BuildRows *rows)
{
    StrMap seen = {0};
    smap_init(&seen);
    for (size_t i = 0; i < combos->n; i++) {
        const FdTargetCombo *combo = &combos->v[i];
        GenState state = {0};
        GenOptionalInt atck = {0};
        frame_data_target_combo_last(combo, &state.group, &state.anim, &atck.present, &atck.value);
        state.effect = false;
        char *name = format("%s (%zu hits)", title, combo->steps.n + 1);
        GenRow row = gen_row_new("CMD", name, combo->notation);
        free(name);
        take(&row.move_id, cmd_id("combo_", combo->notation));
        char *chain[] = {"Chain"};
        StrList extra = {chain, 1, 1};
        GenFillOpts opts = gen_build_fill_opts_default();
        opts.extra_props = &extra;
        fill_row(build, &row, &state, 1, atck, false, &opts);
        recipe(&row, "combo", false, &extra);
        replace(&row.setup, TM_TOK_SKIP);
        VEC_PUSH(&row.notes, format("%s: the timing is the last hit's (the whole route is not measured)", combo->notation));
        unique_move_id(&row, &seen);
        VEC_PUSH(rows, row);
    }
    smap_free(&seen);
}

static void build_throw_rows(const FdExtraThrowVec *throws, const PyJson *names, BuildRows *rows)
{
    for (size_t i = 0; i < throws->n; i++) {
        const FdExtraThrow *t = &throws->v[i];
        GenRow row = command_row(str_or(get(names, t->command), t->name), t->command);
        take(&row.move_id, cmd_id("throw_", t->command));
        take(&row.measure_input, measure_command(t->command));
        replace(&row.setup, TM_TOK_SKIP);
        strlist_push(&row.props, "Throw");
        save_columns(&row);
        json_string(row.recipe, "kind", "throw");
        VEC_PUSH(rows, row);
    }
}

static GenOptionalInt single_animation_total(const FdPlDatCharData *data, const GenRow *row)
{
    const FdFrames *own = NULL;
    for (size_t i = 0; i < row->states.n; i++) {
        const GenState *state = &row->states.v[i];
        if (state->effect) continue;
        const FdFrames *frames = frame_data_frames(data, state->group, state->anim);
        if (!frames->n) continue;
        if (own) return (GenOptionalInt){0};
        own = frames;
    }
    if (!own) return (GenOptionalInt){0};
    FdTiming timing = {0};
    frame_data_compute_sequence_timing(own->v, own->n, data->frame_boxes.v, data->frame_boxes.n,
                                       FRAME_DATA_HOLD_DUR, false, &timing);
    GenOptionalInt total = {!timing.has_hold && timing.total > 0, timing.total};
    frame_data_timing_free(&timing);
    return total;
}

static bool digits(const char *s)
{
    return *s && s[strspn(s, "0123456789")] == '\0';
}

static void force_non_attack(GenRow *row, const FdPlDatCharData *data, const PyJson *busy_timer, int64_t freeze)
{
    const char *total = digits(row->rec) ? row->rec : str_or(get(row->computed, "rec"), "-");
    char *calculated = NULL;
    GenOptionalInt whole = data ? single_animation_total(data, row) : (GenOptionalInt){0};
    if (!whole.present && data && !row->non_attack) total = "-";
    if (whole.present) {
        CtInitStep *step = gen_build_init_step_of(data, row->states.v, row->states.n, row->routines);
        if (step && step->steps && whole.value > 1) whole.value--;
        code_timing_init_step_free(step);
        int64_t extra = gen_build_busy_timer_extra(data, row->states.v, row->states.n, busy_timer, true);
        calculated = format("%" PRId64, util_add(util_add(whole.value, extra), freeze));
        total = calculated;
    }
    if (row->run_busy.present) {
        free(calculated);
        calculated = format("%" PRId64, row->run_busy.value);
        total = calculated;
    }
    replace(&row->rec, digits(total) ? total : "-");
    free(calculated);
    replace(&row->st, "-");
    replace(&row->act, "-");
    replace(&row->hit, "-");
    replace(&row->blk, "-");
    free(row->air);
    row->air = NULL;
    free(row->down);
    row->down = NULL;
    replace(&row->src, "C");
    row->non_attack = true;
    replace(&row->guard, "none");
    StrList current = util_py_split(row->setup, ","), next = {0};
    for (size_t i = 0; i < current.n; i++) {
        if (strcmp(current.v[i], TM_TOK_NON_ATTACK) && strcmp(current.v[i], TM_TOK_SKIP)) strlist_push(&next, current.v[i]);
    }
    strlist_push(&next, TM_TOK_NON_ATTACK);
    take(&row->setup, strlist_join(&next, ","));
    strlist_free(&next);
    strlist_free(&current);
    save_columns(row);
}

static void build_followups(BuildPage *build, const GenRow *parent, const PyJson *followups, BuildRows *rows)
{
    /* rows can reallocate while the children are appended. */
    char *section = util_xstrdup(parent->sec), *parent_id = util_xstrdup(parent->move_id);
    char *key = util_xstrdup(string(get(parent->recipe, "key"), ""));
    char *version = util_xstrdup(string(get(parent->recipe, "vkey"), ""));
    char *form = parent->form ? util_xstrdup(parent->form) : NULL;
    for (size_t i = 0; i < array_len(followups); i++) {
        const PyJson *follow = pyjson_arr_get(followups, i), *measure = get(follow, "measure");
        const char *id = str_or(get(follow, "id"), NULL);
        char *fallback = id ? NULL : cmd_id("", string(get(follow, "name"), ""));
        if (!id) id = fallback;
        char *name = gen_render_clean(string(get(follow, "name"), id));
        char *cmd = gen_render_clean(string(get(follow, "command"), ""));
        GenRow row = gen_row_new(section, name, cmd);
        free(cmd);
        free(name);
        size_t prefix = strcspn(parent_id, ":");
        take(&row.move_id, format("%.*s>%s", (int)prefix, parent_id, id));
        free(fallback);
        row.child = true;
        row.form = form ? util_xstrdup(form) : NULL;
        const PyJson *listed = get(follow, "states");
        BuildStates states = {0};
        GenState state = {0};
        if (array_len(listed)) {
            for (size_t k = 0; k < array_len(listed); k++) {
                if (state_ref(pyjson_arr_get(listed, k), &state)) VEC_PUSH(&states, state);
            }
        } else if (state_ref(get(follow, "state"), &state)) {
            VEC_PUSH(&states, state);
        }
        bool air = truth(get(follow, "air"));
        bool non_attack = truth(get(follow, "non_attack"));
        StrList extra = list_of(get(follow, "properties"));
        PyJson *routines = routines_of(follow);
        GenFillOpts opts = gen_build_fill_opts_default();
        opts.extra_props = &extra;
        opts.routines = routines;
        opts.busy_timer = get(measure, "busy_timer");
        opts.freeze = truth(get(follow, "freeze")) ? build->freeze : 0;
        opts.presses = gen_build_presses_in_move(string(get(measure, "input"), ""));
        fill_row(build, &row, states.v, states.n, number(get(follow, "atck_no")), air, &opts);
        json_string(row.recipe, "kind", "followup");
        json_flag(row.recipe, "presses", opts.presses);
        pyjson_obj_set(row.recipe, "busy_timer", copy_or_null(opts.busy_timer));
        json_integer(row.recipe, "freeze", (GenOptionalInt){true, opts.freeze});
        json_flag(row.recipe, "air", air);
        pyjson_obj_set(row.recipe, "extra", json_list(&extra));
        json_flag(row.recipe, "non_attack_ov", non_attack);
        json_string(row.recipe, "key", key);
        json_string(row.recipe, "vkey", version);
        json_string(row.recipe, "parent", parent_id);
        row.unused = truth(get(follow, "skip"));
        replace(&row.measure_input, str_or(get(measure, "input"), ""));
        replace(&row.setup, str_or(get(measure, "setup"), TM_TOK_LEFT));
        if (non_attack) force_non_attack(&row, build->data, opts.busy_timer, opts.freeze);
        if (row.unused || (!strcmp(row.src, "-") && !row.non_attack)) {
            replace(&row.setup, TM_TOK_SKIP);
            replace(&row.guard, "none");
            if (strcmp(row.src, "-")) save_columns(&row);
        }
        VEC_PUSH(rows, row);
        pyjson_free(routines);
        strlist_free(&extra);
        VEC_FREE(&states);
    }
    free(form);
    free(version);
    free(key);
    free(parent_id);
    free(section);
}

static GenOptionalInt move_sp_type(const BuildPage *build, const McIntVec *sp_types)
{
    GenOptionalInt result = {0};
    for (size_t i = 0; i < sp_types->n; i++) {
        int64_t type = sp_types->v[i];
        if (!frame_data_map_has(&build->command_types, type)) continue;
        if (result.present && result.value != type) return (GenOptionalInt){0};
        result = (GenOptionalInt){true, type};
    }
    return result;
}

static void read_command_acts(BuildPage *build)
{
    if (!build->src) return;
    build->commands = move_catalog_parse_command_infos(build->src->stripped, build->defs, &build->src->funcs);
    /* the checks that move_catalog_cmd.c's CHECK_CALL_RE_TEXT reads, s_pl2d.c's tame_punch_ck among them */
    PyRe *next_check = pyre_cached("\\b(?:com_)?(nml|tame|seq|rot|renda|hold)(?:_punch)?_ck\\s*\\(\\s*\\w+\\s*,\\s*(com_\\w+)", 0);
    PyRe *act_set = pyre_cached("\\bact_st_set\\s*\\(\\s*\\w+\\s*,\\s*(\\w+)\\s*\\)", 0);
    for (size_t i = 0; i < build->commands.n; i++) {
        const McCommandInfo *c = &build->commands.v[i];
        if (!c->has_sp_type) continue;
        SmapVal func = {0};
        if (!c->func || !smap_get(&build->src->funcs, c->func, &func)) {
            frame_data_map_set(&build->command_types, c->sp_type, 1);
            continue;
        }
        char *name = pyre_escape(c->name);
        char *pattern = format("\\b(?:com_\\w+|tame_punch)_ck\\s*\\(\\s*\\w+\\s*,\\s*%s\\b", name);
        char *text = csrc_func_text(func.p);
        PyReMatch *first = pyre_search(pyre_cached(pattern, 0), text, 0, PYRE_END);
        free(pattern);
        free(name);
        if (!first) {
            frame_data_map_set(&build->command_types, c->sp_type, 1);
            free(text);
            continue;
        }
        const char *tail = text + pyre_m_end(first, 0);
        pyre_match_free(first);
        PyReMatch *next = pyre_search(next_check, tail, 0, PYRE_END);
        size_t end = next ? (size_t)pyre_m_start(next, 0) : PYRE_END;
        pyre_match_free(next);
        /* A command's check puts a type in the fighter's pl_sp_type only through an assignment that follows it in the
         * checking function (src/s_pl06.c:169-182 blast_ck; src/s_pl1c.c:559-580 item_ck assigns after its second
         * check). A check with no assignment after it to the function's end starts no special, whatever the array's
         * third word says: src/s_pl06.c:200-209 catch_com_ck ends in pl_catch_set, and its com_catch (src/s_pl06.c:61)
         * carries 0x000d, a slot of pl_sp_tbl (src/s_pl06.c:1088-1091) that no command assigns. Such a type is no
         * command's, so it does not make a move's sp_type ambiguous (Optic Blast, sp_blast in slots 0, 5, 6, 10, 13). */
        PyReMatch *sets = pyre_search(pyre_cached("\\b(?:delay_sp_type|pl_sp_type)\\s*=", 0), tail, 0, PYRE_END);
        if (sets) {
            frame_data_map_set(&build->command_types, c->sp_type, 1);
            pyre_match_free(sets);
        }
        PyReFindall acts = pyre_findall(act_set, tail, 0, end);
        for (size_t j = 0; j < acts.n; j++) {
            const char *token = acts.v[j];
            SmapVal def = {0};
            if (smap_get(routine_run_engine_defs(), token, &def)) token = def.p;
            int64_t act, before;
            if (!util_py_int(token, 0, &act)) act = -1;
            if (frame_data_map_get(&build->command_acts, c->sp_type, &before) && act != before) act = -1;
            frame_data_map_set(&build->command_acts, c->sp_type, act);
        }
        pyre_findall_free(&acts);
        free(text);
    }
}

static GenOptionalInt move_act_st(const BuildPage *build, const McIntVec *sp_types)
{
    GenOptionalInt result = {0};
    for (size_t i = 0; i < sp_types->n; i++) {
        int64_t act;
        if (!frame_data_map_get(&build->command_acts, sp_types->v[i], &act)) continue;
        if (act == -1 || (result.present && result.value != act)) return (GenOptionalInt){0};
        result = (GenOptionalInt){true, act};
    }
    return result;
}

static const char *level_key(const McMove *move, const char *version)
{
    return !strcmp(version, "*") && move->versions.n ? move->versions.v[0].key : version;
}

static GenOptionalInt move_level(const McMove *move, const char *version)
{
    const char *key = level_key(move, version);
    int64_t n;
    if (move_catalog_keyint_get(&move->version_levels, key, &n)) return (GenOptionalInt){true, n};
    int button = toupper((unsigned char)key[0]);
    return (GenOptionalInt){button == 'L' || button == 'H', button == 'H'};
}

static const FdTimerDuration *duration_for(const BuildPage *build, const McIntVec *types)
{
    for (size_t i = 0; i < types->n; i++) {
        for (size_t j = build->durations->n; j > 0; j--) {
            const FdTimerDuration *d = &build->durations->v[j - 1];
            SmapVal type = {0};
            if (smap_get(&build->defs->values, d->macro, &type) && type.i == types->v[i]) return d;
        }
    }
    return NULL;
}

static const StrList *defence_for(const BuildPage *build, const McIntVec *types)
{
    for (size_t i = 0; i < types->n; i++) {
        for (size_t j = build->defence->n; j > 0; j--) {
            const FdNamedList *d = &build->defence->v[j - 1];
            SmapVal type = {0};
            if (smap_get(&build->defs->values, d->name, &type) && type.i == types->v[i]) return &d->list;
        }
    }
    return NULL;
}

static char *value_text(const PyJson *v)
{
    const char *s = string(v, NULL);
    if (s) return util_xstrdup(s);
    StrBuf out = {0};
    sb_init(&out);
    move_catalog_repr_json(&out, v);
    return sb_take(&out);
}

static char *duration_label(const PyJson *over, const FdTimerDuration *timer)
{
    const PyJson *override = get(over, "duration");
    if (!truth(override)) return timer ? frame_data_timer_label(timer) : util_xstrdup("");
    char *value = value_text(override), *out = format("Dur:%sF", value);
    free(value);
    return out;
}

static void put_duration(GenRow *row, const char *duration)
{
    if (!*duration) return;
    drop_list(&row->props, "Dur:", true);
    strlist_push(&row->props, duration);
}

static void add_defence(StrList *props, const StrList *flags)
{
    for (size_t j = 0; flags && j < flags->n; j++) {
        const char *prop = gen_build_code_defence_prop(flags->v[j], props);
        if (*prop && !has_text(props, prop)) strlist_push(props, prop);
    }
}

static StrList move_timers(const McMove *move)
{
    StrList out = {0};
    for (size_t i = 0; i < move->timers.n; i++) {
        const McTimer *timer = move->timers.v[i];
        StrBuf text = {0};
        sb_init(&text);
        sb_printf(&text, "%s:%" PRId64 " %s {", timer->func, timer->line, timer->field_name);
        for (size_t j = 0; j < timer->values.n; j++) {
            const McKeyInt *entry = &timer->values.v[j];
            if (j) sb_puts(&text, ", ");
            move_catalog_repr_str(&text, entry->key, strlen(entry->key));
            sb_printf(&text, ": %" PRId64, entry->val);
        }
        sb_putc(&text, '}');
        VEC_PUSH(&out, sb_take(&text));
    }
    return out;
}

static BuildStates states_for(const McMove *move, const char *version, int air, PyJson *routines)
{
    McStatePtrs picked = move_catalog_move_states_for(move, version, air, false);
    BuildStates states = {0};
    for (size_t i = 0; i < picked.n; i++) {
        const McState *s = picked.v[i];
        GenState state = {s->group, s->anim, s->effect};
        VEC_PUSH(&states, state);
        if (routines && s->funcs.n) {
            char *ref = format("%" PRId64 ":%" PRId64, s->group, s->anim);
            pyjson_obj_set(routines, ref, json_list(&s->funcs));
            free(ref);
        }
    }
    VEC_FREE(&picked);
    return states;
}

typedef struct {
    GenRow row;
    GenOptionalInt signature_atck;
    bool forced;
} BuiltVersion;

static GenBuildInput move_input(const McMove *move, const char *version, bool hyper)
{
    GenBuildInput result = gen_build_input_for(move->command, version, hyper);
    if (!move->alt_commands.n) return result;
    PyRe *single = pyre_cached("\\+([PK])$", 0);
    char *primary = hyper ? pyre_sub(single, "+\\1\\1", move->command, 0) : util_xstrdup(move->command);
    StrList alternatives = {0};
    for (size_t i = 0; i < move->alt_commands.n; i++) {
        const char *cmd = move->alt_commands.v[i];
        VEC_PUSH(&alternatives, hyper ? pyre_sub(single, "+\\1\\1", cmd, 0) : util_xstrdup(cmd));
    }
    char *combined = gen_build_combine_inputs(primary, &alternatives);
    GenBuildInput display = gen_build_input_for(combined, version, hyper);
    take(&result.display, display.display);
    free(display.measure);
    free(combined);
    strlist_free(&alternatives);
    free(primary);
    return result;
}

static GenOptionalInt move_facing(const PyJson *over)
{
    StrList setup = util_py_split(string(get(over, "setup"), ""), ",");
    bool left = has_text(&setup, TM_TOK_LEFT) || !strcmp(string(get(over, "distance"), ""), TM_TOK_LEFT);
    strlist_free(&setup);
    return (GenOptionalInt){!left, !left};
}

typedef struct {
    const McMove *move;
    const PyJson *over, *measure;
    const char *tag, *entered, *duration;
    const StrList *extra_props, *flags, *timers;
    bool hyper, air;
    int64_t freeze;
    GenOptionalInt sp_type, act_st, routine_2;
} BuildMove;

static BuiltVersion build_version(BuildPage *build, const BuildMove *info, const char *version)
{
    const McMove *m = info->move;
    const PyJson *over = pick(get(info->measure, version), get(info->measure, "*"));
    GenBuildInput inputs = move_input(m, version, info->hyper);
    const char *label = string(get(get(info->over, "version_labels"), version), version);
    char *name = !strcmp(version, "*") ? format("%s%s", info->tag, m->name) :
                                       format("%s%s (%s)", info->tag, m->name, label);
    char *clean_name = gen_render_clean(name);
    GenRow row = gen_row_new(info->hyper ? "HYPER" : "SPEC", clean_name, str_or(get(over, "display"), inputs.display));
    free(name);
    free(clean_name);
    row.form = m->form ? util_xstrdup(m->form) : NULL;

    PyJson *routines = pyjson_new_object();
    BuildStates states = states_for(m, version, info->air, routines);
    GenOptionalInt atck = gen_build_move_hit_row(m, version, build->data, states.v, states.n, info->air);
    GenFillOpts opts = gen_build_fill_opts_default();
    opts.extra_props = info->extra_props;
    opts.routines = routines;
    opts.busy_timer = get(over, "busy_timer");
    opts.freeze = info->freeze;
    opts.loops = get(over, "loops");
    opts.spawn = get(info->over, "spawn");
    opts.level = move_level(m, version);
    if (info->hyper && !move_catalog_keyint_get(&m->version_levels, level_key(m, version), NULL) &&
        matches("\\+(PP|KK)(/|$)", inputs.display)) opts.level = (GenOptionalInt){true, 1};
    opts.facing = move_facing(over);
    opts.sp_type = info->sp_type;
    opts.act_st = info->act_st;
    opts.routine_2 = info->routine_2;
    const char *measure = str_or(get(over, "input"), inputs.measure);
    opts.presses = gen_build_presses_in_move(measure);
    fill_row(build, &row, states.v, states.n, atck, info->air, &opts);
    replace(&row.measure_input, measure);
    take(&row.setup, gen_build_setup_for(m->command, info->air, info->hyper,
                                        string(get(over, "distance"), row.non_attack ? TM_TOK_MID : TM_TOK_CLOSE), false));
    if (row.non_attack) {
        replace(&row.guard, "none");
        take(&row.setup, format("%s," TM_TOK_NON_ATTACK, row.setup));
    }

    bool attack = truth(get(over, "attack"));
    bool non_attack = truth(get(info->over, "non_attack")) || truth(get(over, "non_attack"));
    if (attack && row.non_attack) {
        row.non_attack = false;
        replace(&row.src, "-");
        replace(&row.rec, "-");
        replace(&row.guard, "auto");
        take(&row.setup, gen_build_setup_for(m->command, info->air, info->hyper,
                                            string(get(over, "distance"), TM_TOK_CLOSE), false));
        save_columns(&row);
    }
    row.timers = list_copy(info->timers);
    put_duration(&row, info->duration);
    json_string(row.recipe, "kind", info->hyper ? "hyper" : "spec");
    json_string(row.recipe, "key", m->key);
    json_string(row.recipe, "vkey", version);
    json_flag(row.recipe, "air", info->air);
    pyjson_obj_set(row.recipe, "extra", json_list(info->extra_props));
    json_flag(row.recipe, "attack_ov", attack);
    json_flag(row.recipe, "non_attack_ov", non_attack);
    pyjson_obj_set(row.recipe, "busy_timer", copy_or_null(opts.busy_timer));
    json_integer(row.recipe, "freeze", (GenOptionalInt){true, opts.freeze});
    pyjson_obj_set(row.recipe, "loops", copy_or_null(opts.loops));
    json_integer(row.recipe, "level", opts.level);
    json_flag(row.recipe, "use_run", opts.use_run);
    json_integer(row.recipe, "facing", opts.facing);
    json_integer(row.recipe, "sp_type", opts.sp_type);
    json_flag(row.recipe, "presses", opts.presses);
    json_integer(row.recipe, "act_st", opts.act_st);
    json_integer(row.recipe, "routine_2", opts.routine_2);
    json_string(row.recipe, "dur", info->duration);
    pyjson_obj_set(row.recipe, "defence", json_list(info->flags));
    json_string(row.recipe, "form", m->form);
    add_defence(&row.props, info->flags);
    bool forced = truth(get(over, "setup")) || truth(get(over, "distance")) || attack;
    if (truth(get(over, "setup"))) replace(&row.setup, string(get(over, "setup"), ""));
    if (forced && !strcmp(row.src, "-") && !row.non_attack && !strcmp(row.guard, "none")) replace(&row.guard, "auto");
    if (non_attack) force_non_attack(&row, build->data, opts.busy_timer, opts.freeze);
    if (truth(get(info->over, "skip"))) {
        row.unused = true;
        replace(&row.setup, TM_TOK_SKIP);
        replace(&row.guard, "none");
        forced = false;
    }
    /* form:<id> only for a form the harness enters (training_measure_form_known): the other forms (Zangief's mecha, Juggernaut's
       giant) are entered by the move's own pre: token, and a form:mecha the harness does not read is an unknown token */
    if (*info->entered && strcmp(row.setup, TM_TOK_SKIP) && training_measure_form_known(info->entered, strlen(info->entered))) {
        take(&row.setup, format("%s," TM_TOK_FORM "%s", row.setup, info->entered));
    }
    pyjson_free(routines);
    VEC_FREE(&states);
    free(inputs.display);
    free(inputs.measure);
    return (BuiltVersion){row, atck, forced};
}

static bool same_version(const BuiltVersion *a, const BuiltVersion *b)
{
    const GenRow *x = &a->row, *y = &b->row;
    if (a->signature_atck.present != b->signature_atck.present ||
        (a->signature_atck.present && a->signature_atck.value != b->signature_atck.value) ||
        x->states.n != y->states.n || strcmp(x->st, y->st) || strcmp(x->act, y->act) ||
        strcmp(x->rec, y->rec) || strcmp(x->hit, y->hit) || strcmp(x->blk, y->blk)) return false;
    for (size_t i = 0; i < x->states.n; i++) {
        const GenState *s = &x->states.v[i], *t = &y->states.v[i];
        if (s->group != t->group || s->anim != t->anim || s->effect != t->effect) return false;
    }
    return true;
}

static void add_version(BuildRows *rows, BuiltVersion *version, const McMove *move, const char *key, StrMap *seen)
{
    GenRow *row = &version->row;
    take(&row->move_id, format("%s:%s", move->key, key));
    unique_move_id(row, seen);
    if (!strcmp(row->src, "-") && !version->forced) {
        replace(&row->setup, TM_TOK_SKIP);
        replace(&row->guard, "none");
    }
    VEC_PUSH(rows, *row);
    *row = (GenRow){0};
}

static bool shared_form_name(const McCatalog *cat, const McMove *move)
{
    for (size_t i = 0; i < cat->moves.n; i++) {
        const McMove *other = cat->moves.v[i];
        if (other->form && strcmp(other->form, move->form) && !strcmp(other->name, move->name)) return true;
    }
    return false;
}

/* The move's override `command_versions` (Mega Man's and Roll's Special Weapon Change, char_1c.json and char_1d.json): a
 * list of {"id", "command", "name", "sets", "source"}. The catalog's one move starts from several commands whose `_ck`
 * routines run the same special routine but set a fighter value differently, which a shot the move starts reads (the user's
 * ruling, 2026-12-03: "Split"). Each command gets a row per strength: the move's name, ": " and the command's name, the
 * command's own input, the move id `<key>.<id>:<version>`, and the recipe's `command_sets` (the `sets` object: the
 * tlocal field and the value its `_ck` routine sets for a player), which the preview's run holds (move_preview.c,
 * GenRunOpts.preview_local_name). The command must be the move's command or one of its alternatives. The rows are never
 * collapsed into one. */
static void build_command_versions(BuildPage *build, const BuildMove *info, const PyJson *by_command, BuildRows *rows,
                                   StrMap *seen)
{
    const McMove *m = info->move;
    for (size_t c = 0; c < array_len(by_command); c++) {
        const PyJson *entry = pyjson_arr_get(by_command, c);
        const char *command = string(get(entry, "command"), "");
        const PyJson *sets = get(entry, "sets");
        bool known = !strcmp(command, m->command);
        for (size_t i = 0; i < m->alt_commands.n && !known; i++) known = !strcmp(command, m->alt_commands.v[i]);
        if (!known || !*string(get(entry, "id"), "") || !*string(get(entry, "name"), "") || !sets ||
            pyjson_type(sets) != PYJSON_OBJECT || pyjson_obj_len(sets) != 1 ||
            pyjson_type(pyjson_obj_val(sets, 0)) != PYJSON_INT) {
            if (!build->error)
                build->error = format("the `command_versions` entry %zu of %s needs an `id`, a `name`, a `command` that is the "
                                      "move's command or one of its alternatives, and `sets` of one integer field",
                                      c, m->key);
            return;
        }
        McMove variant = *m, ids = *m;
        BuildMove one = *info;
        variant.command = (char *)command;
        variant.alt_commands = (StrList){0};
        /* A command can have its own move name while sharing the same routine. */
        variant.name = format("%s: %s", string(get(entry, "move_name"), m->name), string(get(entry, "name"), ""));
        ids.key = format("%s.%s", m->key, string(get(entry, "id"), ""));
        one.move = &variant;
        size_t n_versions = m->versions.n ? m->versions.n : 1;
        for (size_t v = 0; v < n_versions; v++) {
            const char *vk = m->versions.n ? m->versions.v[v].key : "*";
            BuiltVersion built = build_version(build, &one, vk);
            pyjson_obj_set(built.row.recipe, "command_sets", pyjson_copy(sets));
            add_version(rows, &built, &ids, vk, seen);
        }
        free(variant.name);
        free(ids.key);
    }
}

static void build_moves(BuildPage *build, const McCatalog *catalog, const PyJson *over, BuildRows *rows)
{
    const PyJson *moves = get(over, "moves");
    StrMap seen = {0};
    smap_init(&seen);
    for (size_t i = 0; i < catalog->moves.n; i++) {
        const McMove *m = catalog->moves.v[i];
        bool hyper = !strcmp(m->kind, "Hyper");
        if ((!hyper && strcmp(m->kind, "Special")) || !*m->command || util_startswith(m->key, "__")) continue;
        const PyJson *mo = get(moves, m->key);
        const char *entered = "";
        char *tag = util_xstrdup("");
        if (m->form && catalog->forms && strcmp(m->form, catalog->forms->default_form)) {
            entered = m->form;
            const McFormInfo *form = move_catalog_forms_get(catalog->forms, entered);
            if (form && shared_form_name(catalog, m)) take(&tag, format("%s ", form->short_name));
        }
        StrList props = list_of(get(mo, "properties")), timers = move_timers(m);
        char *duration = duration_label(mo, duration_for(build, &m->sp_types));
        bool air = util_startswith(m->command, "air ");
        GenOptionalInt r2 = {0};
        r2.present = move_catalog_optmap_get(&m->start_routine_2, air ? "air" : "ground", &r2.value);
        BuildMove info = {
            .move = m, .over = mo, .measure = get(mo, "measure"), .tag = tag, .entered = entered,
            .duration = duration, .extra_props = &props, .flags = defence_for(build, &m->sp_types),
            .timers = &timers, .hyper = hyper, .air = air, .freeze = m->super_freeze ? build->freeze : 0,
            .sp_type = move_sp_type(build, &m->sp_types), .act_st = move_act_st(build, &m->sp_types), .routine_2 = r2,
        };
        if (array_len(get(mo, "command_versions"))) {
            build_command_versions(build, &info, get(mo, "command_versions"), rows, &seen);
            free(duration);
            strlist_free(&timers);
            strlist_free(&props);
            free(tag);
            continue;
        }
        size_t n_versions = m->versions.n ? m->versions.n : 1;
        BuiltVersion *built = util_xcalloc(n_versions, sizeof *built);
        const PyJson *shown = get(mo, "versions_display");
        /* a move whose override asks for its versions by strength (`strength_versions`, see move_catalog_build_catalog) keeps
         * them as rows even when they read the same: the strength changes only the shot it starts */
        bool collapse = m->versions.n && !truth(shown) &&
                        !truth(get(mo, "strength_versions")) &&
                        !(m->versions.n == 1 && !strcmp(m->versions.v[0].key, "*"));
        for (size_t v = 0; v < n_versions; v++) {
            const char *vk = m->versions.n ? m->versions.v[v].key : "*";
            built[v] = build_version(build, &info, vk);
            if ((!hyper && built[v].row.non_attack) || (v && !same_version(&built[0], &built[v]))) collapse = false;
        }
        size_t start = rows->n;
        if (collapse) {
            BuiltVersion first = build_version(build, &info, "*");
            const PyJson *measure = pick(get(info.measure, "*"), get(info.measure, m->versions.v[0].key));
            replace(&first.row.measure_input, str_or(get(measure, "input"), built[0].row.measure_input));
            add_version(rows, &first, m, "*", &seen);
        } else {
            StrList allowed = list_of(shown);
            for (size_t v = 0; v < n_versions; v++) {
                const char *vk = m->versions.n ? m->versions.v[v].key : "*";
                if (truth(shown) && !has_text(&allowed, vk)) continue;
                add_version(rows, &built[v], m, vk, &seen);
            }
            strlist_free(&allowed);
        }
        const PyJson *followups = get(mo, "followups");
        if (array_len(followups) && rows->n > start) build_followups(build, &rows->v[rows->n - 1], followups, rows);
        for (size_t v = 0; v < n_versions; v++) gen_row_free(&built[v].row);
        free(built);
        free(duration);
        strlist_free(&timers);
        strlist_free(&props);
        free(tag);
    }
    smap_free(&seen);
}

static const char *assist_version(const McMove *move, const FdAssistInfo *assist)
{
    if (!move->versions.n) return "*";
    for (size_t i = 0; i < move->versions.n; i++) {
        const char *key = move->versions.v[i].key;
        int64_t level;
        bool has = move_catalog_keyint_get(&move->version_levels, key, &level);
        if (has == assist->has_level && (!has || level == assist->level)) return key;
    }
    int want = assist->has_level && assist->level == 0 ? 'L' : 'H';
    for (size_t i = 0; i < move->versions.n; i++) {
        const char *key = move->versions.v[i].key;
        if (toupper((unsigned char)*key) == want) return key;
    }
    return move->versions.v[0].key;
}

static const HitData *shot_hit_row(BuildPage *build, const char *slot, const PyJson *shot, int64_t *atck)
{
    char *source = util_py_strip(string(get(shot, "source"), ""));
    bool has_source = *source != '\0';
    free(source);
    if (!has_source || !get(shot, "no")) {
        if (!build->error) build->error = format("the `shot_hit` override of assist %s needs a `no` and a `source` (shlXX_YY.c:line)", slot);
        return NULL;
    }
    GenOptionalInt parsed = number(get(shot, "no"));
    const HitData *hit = parsed.present ? frame_data_hit(build->data, parsed.value) : NULL;
    if (!hit || hit->damage <= 0) {
        if (!build->error) build->error = format("the `shot_hit` row %" PRId64 " of assist %s has no damage", parsed.value, slot);
        return NULL;
    }
    *atck = parsed.value;
    return hit;
}

static const char *assist_prop(const char *prop)
{
    if (!strcmp(prop, "Ground Bounce")) return "GB";
    if (!strcmp(prop, "Wall Bounce")) return "WB";
    if (!strcmp(prop, "Ground Bounce vs Air")) return "GB vs Air";
    if (!strcmp(prop, "Wall Bounce vs Air")) return "WB vs Air";
    if (!strcmp(prop, "Air Finisher")) return "AirFin";
    return prop;
}

static int assist_air(const BuildPage *build, const FdAssistInfo *assist, const McMove *m, int64_t type)
{
    if (!build->src) return MC_NONE;
    for (size_t i = 0; i < 3; i++) {
        if (strcmp(assist->slot, frame_data_assist_names[i])) continue;
        McAssistStart start = {0};
        if (!move_catalog_assist_start(build->src, build->defs, (int)build->data->char_id, (int64_t)i, &start)) break;
        McOptMap checks = move_catalog_start_routine_2(build->src, build->defs, &type, 1);
        int air = move_catalog_assist_air(m, &start, &checks);
        move_catalog_optmap_free(&checks);
        return air;
    }
    return MC_NONE;
}

static void assist_hit_props(const BuildPage *build, const HitData *hit, int64_t atck, bool has_level, int64_t level,
                             const FdState *states, size_t n_states, StrList *props)
{
    if (hit->damage > 0) VEC_PUSH(props, format("Dmg:%" PRId64, hit->damage));
    int64_t guard = hit->atck_kind & CONST_A_GUARD_MASK;
    strlist_push(props, guard == CONST_A_HI ? "Overhead" : guard == CONST_A_LO ? "Low" :
                        guard == CONST_A_GUARD_NG ? "Unblockable" : "Mid");
    char tag[24];
    int version_before = frame_data_reactions_version(has_level && level ? 1 : 0);
    const char *reaction = frame_data_reaction_tag(hit, tag);
    frame_data_reactions_version(version_before);
    if (reaction) strlist_push(props, reaction);
    StrList extra = {0};
    const BounceVec *bounce = build->options->bounce;
    frame_data_derive_properties(build->data->char_id, atck, hit, bounce ? bounce->v : NULL,
                                  bounce ? bounce->n : 0, has_level, level, &extra);
    for (size_t i = 0; i < extra.n; i++) {
        const char *p = extra.v[i];
        if (!has_text(props, p) && strcmp(p, "Overhead") && strcmp(p, "Low") && strcmp(p, "Unblockable") &&
            strcmp(p, "Soft KD") && strcmp(p, "Hard KD")) strlist_push(props, assist_prop(p));
    }
    strlist_free(&extra);
    FdTiming timing = {0};
    frame_data_compute_move_timing(build->data, states, n_states, FRAME_DATA_HOLD_DUR, true, NULL, NULL, &timing);
    if (timing.projectile) strlist_push(props, "Projectile");
    frame_data_timing_free(&timing);
}

static void build_assists(BuildPage *build, const McCatalog *catalog, const PyJson *over, GenCharPage *page)
{
    FdAssists assists = {0};
    frame_data_parse_assist_details(build->options->root, build->data->char_id, &assists);
    const PyJson *overrides = get(over, "assists");
    for (size_t i = 0; i < assists.n; i++) {
        const FdAssistInfo *a = &assists.v[i];
        const PyJson *override = get(overrides, a->slot);
        const char *strength_text = frame_data_assist_strength(a);
        bool name_override = truth(get(override, "name"));
        const char *name = str_or(get(override, "name"), a->name);
        char *named = !name_override && *strength_text ? format("%s (%s)", name, strength_text) : util_xstrdup(name);
        char *clean_name = gen_render_clean(named);
        char *kind = gen_render_clean(str_or(get(override, "type"), a->kind));
        char *thc = gen_render_clean(str_or(get(override, "thc"), a->thc));
        GenAssistRow row = gen_assist_new(a->slot, clean_name, kind, thc);
        free(thc);
        free(kind);
        free(clean_name);
        free(named);
        if (a->has_offset) VEC_PUSH(&row.props, format("Pos:%+" PRId64, a->offset));

        SmapVal sp = smap_val_i(0);
        bool has_sp = smap_get(&build->defs->values, a->macro, &sp);
        McIntVec types = {&sp.i, has_sp ? 1 : 0, has_sp ? 1 : 0};
        const McMove *move = move_catalog_catalog_move_for_sp(catalog, has_sp, sp.i);
        if (move) {
            const char *version = assist_version(move, a);
            int air = assist_air(build, a, move, sp.i);
            row.air = (GenOptionalBool){air != MC_NONE, air == 1};
            int64_t atck;
            const HitData *hit = move_catalog_move_primary_hit(move, version, air, &atck) ?
                                 frame_data_hit(build->data, atck) : NULL;
            if (hit && !hit->damage) {
                McHitPtrs hits = move_catalog_move_hits_for(move, version, air, false);
                for (size_t k = 0; k < hits.n; k++) {
                    const HitData *candidate = frame_data_hit(build->data, hits.v[k]->atck_no);
                    if (!candidate || candidate->damage <= 0) continue;
                    atck = hits.v[k]->atck_no;
                    hit = candidate;
                    break;
                }
                VEC_FREE(&hits);
            }
            const PyJson *shot = get(override, "shot_hit");
            if (hit && !hit->damage && truth(shot)) hit = shot_hit_row(build, a->slot, shot, &atck);
            McStatePtrs selected = move_catalog_move_states_for(move, version, air, false);
            VEC(FdState) states = {0};
            for (size_t k = 0; k < selected.n; k++) {
                const McState *s = selected.v[k];
                FdState state = {s->group, s->anim, s->effect};
                VEC_PUSH(&states, state);
            }
            if (hit) assist_hit_props(build, hit, atck, a->has_level, a->level, states.v, states.n, &row.props);
            if (states.n) {
                FdSpanVec spans = {0};
                frame_data_invuln_spans(build->data, states.v, states.n, FRAME_DATA_HOLD_DUR, &spans);
                char *label = frame_data_invuln_label(spans.v, spans.n);
                if (*label) VEC_PUSH(&row.props, label);
                else free(label);
                VEC_FREE(&spans);
            }
            add_defence(&row.props, defence_for(build, &types));
            VEC_FREE(&states);
            VEC_FREE(&selected);
        }
        char *duration = duration_label(override, duration_for(build, &types));
        if (*duration) VEC_PUSH(&row.props, duration);
        else free(duration);
        if (truth(get(override, "notes"))) VEC_PUSH(&row.props, value_text(get(override, "notes")));
        for (size_t k = 0; k < row.props.n; k++) {
            char *clean = gen_render_clean(row.props.v[k]);
            take(&row.props.v[k], util_replace(clean, ",", ";"));
            free(clean);
        }
        VEC_PUSH(&page->assists, row);
    }
    frame_data_assists_free(&assists);
}

bool gen_build_refill(const GenBuildOptions *options, const FdPlDatCharData *data, const GenRow *row,
                      GenRow *out, char **error)
{
    if (error) *error = NULL;
    const PyJson *r = row->recipe;
    const char *kind = string(get(r, "kind"), NULL);
    GenRow next = gen_row_new(row->sec, row->name, row->input);
    replace(&next.move_id, row->move_id);
    replace(&next.measure_input, row->measure_input);
    replace(&next.guard, row->guard);
    replace(&next.setup, row->setup);
    next.child = row->child;
    next.unused = row->unused;
    pyjson_free(next.recipe);
    next.recipe = pyjson_copy(r);

    if (!kind || !strcmp(kind, "throw")) {
        replace(&next.st, row->st);
        replace(&next.act, row->act);
        replace(&next.rec, row->rec);
        replace(&next.hit, row->hit);
        replace(&next.blk, row->blk);
        replace(&next.src, row->src);
        next.props = list_copy(&row->props);
        for (size_t i = 0; i < row->states.n; i++) VEC_PUSH(&next.states, row->states.v[i]);
        next.atck_no = row->atck_no;
        save_columns(&next);
        *out = next;
        return true;
    }

    gen_build_set_src_root(options->root);
    BuildPage build = {.options = options, .data = data};
    GenFillOpts opts = gen_build_fill_opts_default();
    StrList extra = list_of(get(r, "extra"));
    opts.extra_props = &extra;
    opts.routines = row->routines;
    opts.busy_timer = get(r, "busy_timer");
    opts.freeze = number(get(r, "freeze")).value;
    opts.loops = get(r, "loops");
    opts.spawn = row->spawn;
    opts.level = number(get(r, "level"));
    const PyJson *use_run = get(r, "use_run");
    if (use_run) opts.use_run = truth(use_run);
    opts.facing = number(get(r, "facing"));
    opts.sp_type = number(get(r, "sp_type"));
    opts.presses = truth(get(r, "presses"));
    opts.act_st = number(get(r, "act_st"));
    opts.routine_2 = number(get(r, "routine_2"));
    const PyJson *nml = get(r, "nml");
    RearmNml normal = {0};
    if (array_len(nml) == 3) {
        normal = (RearmNml){pyjson_get_int(pyjson_arr_get(nml, 0)), pyjson_get_int(pyjson_arr_get(nml, 1)),
                            pyjson_get_int(pyjson_arr_get(nml, 2))};
        opts.nml = &normal;
    }
    FdReactions reactions;
    const FdReactions *before = reactions_begin(options, data, &reactions);
    fill_row(&build, &next, row->states.v, row->states.n, row->atck_no, truth(get(r, "air")), &opts);
    reactions_end(before, &reactions);
    strlist_free(&extra);
    if (build.error) {
        gen_row_free(&next);
        if (error) *error = build.error;
        else free(build.error);
        return false;
    }

    if (!strcmp(kind, "norm")) {
        if (truth(get(r, "code_timed"))) mark_code_timed(&next);
        if (!strcmp(next.src, "-")) {
            drop_list(&next.props, "Invuln", true);
            save_columns(&next);
        }
    } else if (!strcmp(kind, "spec") || !strcmp(kind, "hyper")) {
        if (truth(get(r, "attack_ov")) && next.non_attack) {
            next.non_attack = false;
            replace(&next.src, "-");
            replace(&next.rec, "-");
            save_columns(&next);
        }
        put_duration(&next, str_or(get(r, "dur"), ""));
        StrList flags = list_of(get(r, "defence"));
        add_defence(&next.props, &flags);
        strlist_free(&flags);
    }
    if (truth(get(r, "non_attack_ov"))) force_non_attack(&next, data, opts.busy_timer, opts.freeze);
    *out = next;
    return true;
}

static size_t row_order(const GenRow *row, const McForms *forms)
{
    static const char *const sections[] = {"NORM", "CMD", "SPEC", "HYPER"};
    size_t section = 0, form = 0;
    while (section < sizeof sections / sizeof *sections && strcmp(row->sec, sections[section])) section++;
    for (size_t i = 0; forms && row->form && i < forms->forms.n; i++) {
        if (!strcmp(forms->forms.v[i].id, row->form)) {
            form = i + 1;
            break;
        }
    }
    return section * (forms ? forms->forms.n + 1 : 1) + form;
}

static void sort_rows(BuildRows *rows, const McForms *forms)
{
    for (size_t i = 1; i < rows->n; i++) {
        GenRow row = rows->v[i];
        size_t j = i, key = row_order(&row, forms);
        while (j && row_order(&rows->v[j - 1], forms) > key) {
            rows->v[j] = rows->v[j - 1];
            j--;
        }
        rows->v[j] = row;
    }
}

static void append_clean(StrList *dst, const PyJson *values)
{
    for (size_t i = 0; i < array_len(values); i++) {
        const PyJson *v = pyjson_arr_get(values, i);
        char *s = value_text(v);
        VEC_PUSH(dst, gen_render_clean(s));
        free(s);
    }
}

const char *gen_build_stance_outcome_for(const char *hit, const StrList *props, bool down)
{
    static const char *const air_names[] = {"HKD", "KD", "Launch", "Snap", "Dizzy", "Freeze"}; /* the harness's names (tm_reaction) */
    static const char *const down_names[] = {"OTG", "Snap"};                                   /* tm_down_outcome */
    const char *const *names = down ? down_names : air_names;
    size_t n_names = down ? sizeof down_names / sizeof *down_names : sizeof air_names / sizeof *air_names;
    if (down && hit && (!strcmp(hit, "DM5") || !strcmp(hit, "DM6"))) return "Hold";
    if (!down && has_text(props, "Hard KD vs Air")) return "HKD";
    if (!down && has_text(props, "Soft KD vs Air")) return "KD";
    if (!hit) return NULL;
    for (size_t k = 0; k < n_names; k++)
        if (!strcmp(hit, names[k])) return names[k];
    return NULL;
}

const char *gen_build_stance_outcome(const GenRow *built, bool down)
{
    return gen_build_stance_outcome_for(built->hit, &built->props, down);
}

/* The page built once more with the reactions of another stance, and each row's on-hit column kept as that outcome. */
static bool stance_outcomes(const GenBuildOptions *options, GenCharPage *page, bool down, char **error)
{
    if (page->stances_built) {
        if (error) *error = NULL;
        return true;
    }
    GenBuildOptions other = *options;
    GenCharPage built;
    other.air = !down;
    other.down = down;
    if (!gen_build_page(&other, page->char_id, NULL, NULL, NULL, &built, error)) return false;
    for (size_t i = 0; i < built.rows.n; i++) {
        const GenRow *from = &built.rows.v[i];
        if (!*from->move_id) continue;
        const char *outcome = gen_build_stance_outcome(from, down);
        for (size_t j = 0; j < page->rows.n; j++) {
 /* the row a measurement of this move goes to: the first with its id */
            GenRow *to = &page->rows.v[j];
            char **slot = down ? &to->down : &to->air;
            if (strcmp(to->move_id, from->move_id)) continue;
            if (!*slot && outcome) *slot = util_xstrdup(outcome);
            break;
        }
    }
    gen_page_free(&built);
    return true;
}

bool gen_build_air_outcomes(const GenBuildOptions *options, GenCharPage *page, char **error)
{
    return stance_outcomes(options, page, false, error);
}

bool gen_build_down_outcomes(const GenBuildOptions *options, GenCharPage *page, char **error)
{
    return stance_outcomes(options, page, true, error);
}


bool gen_build_page(const GenBuildOptions *options, int64_t character, const FdPlDatCharData *data,
                    const McCatalog *catalog, const PyJson *overrides, GenCharPage *out, char **error)
{

    if (error) *error = NULL;
    char *issue = NULL;
    FdPlDatCharData loaded = {0};
    McCatalog *built_catalog = NULL;
    PyJson *loaded_overrides = NULL;
    char *override_dir = NULL;
    bool ok = false;
    gen_build_set_src_root(options->root);
    if (!data) {
        if (frame_data_load_char_binary(options->root, character, options->disc, &loaded, &issue) != FD_OK) goto done;
        data = &loaded;
    }
    override_dir = move_catalog_override_dir(options->root);
    if (!catalog) {
        built_catalog = move_catalog_build_catalog(options->root, (int)character, NULL, true, overrides, override_dir, &issue);
        if (!built_catalog) goto done;
        catalog = built_catalog;
    }
    if (!overrides) {
        loaded_overrides = move_catalog_load_overrides(override_dir, (int)character);
        overrides = loaded_overrides;
    }
    if (!gen_build_validate_busy_timers(overrides, (int)character, &issue)) goto done;
    int64_t freeze;
    if (!gen_build_super_freeze_ticks(options->root, &freeze, &issue)) goto done;
    span_begin("gen.page.setup");
    char hex[24];
    gen_page_format_id(character, hex);
    char *src_name = format("src/s_pl%s.c", hex), *src_path = util_path_join(options->root, src_name);
    McDefs *defs = move_catalog_src_parse_defs(options->root, (int)character);
    FdTimers durations = {0};
    FdNamedLists defence = {0};
    frame_data_extract_timer_durations(options->root, character, &durations);
    frame_data_code_defense(options->root, character, 3, &defence);
    BuildPage build = {
        .options = options, .data = data, .defs = defs, .src = gen_build_load_src(src_path),
        .durations = &durations, .defence = &defence, .freeze = freeze,
    };
    free(src_name);
    free(src_path);
    read_command_acts(&build);
    FdReactions reactions;
    const FdReactions *reactions_before = reactions_begin(options, data, &reactions);
    span_end();

    char *name = gen_page_char_name(character);
    GenCharPage page = gen_page_new(character, name);
    page.full = truth(get(overrides, "full_page"));
    page.stances_built = !options->air && !options->down;
    free(name);
    append_clean(&page.traits, get(overrides, "traits"));
    span_begin("gen.page.assists");
    build_assists(&build, catalog, overrides, &page);
    span_end();
    span_begin("gen.page.normals");
    FdPlainNormalVec plain = frame_data_extract_plain_normals(options->root, character);
    FdCommandNormalVec commands = frame_data_extract_command_normals(options->root, character);
    FdTargetComboVec combos = frame_data_extract_target_combos(options->root, character, &commands);
    FdExtraThrowVec throws = frame_data_extract_extra_throws(options->root, character);
    BuildRows rows = {0};
    build_normals(&build, overrides, &plain, &rows);
    build_command_normals(&build, overrides, &commands, &rows);
    build_combo_rows(&build, &combos, str_or(get(overrides, "combo_name"), "Target Combo"), &rows);
    build_throw_rows(&throws, get(overrides, "throw_names"), &rows);
    span_end();
    span_begin("gen.page.moves");
    build_moves(&build, catalog, overrides, &rows);
    span_end();
    reactions_end(reactions_before, &reactions);

    for (size_t i = 0; i < rows.n; i++) {
        const StrList *notes = &rows.v[i].notes;
        for (size_t j = 0; j < notes->n; j++)
            if (strstr(notes->v[j], "depends on") || strstr(notes->v[j], "recovery continues"))
                strlist_push(&page.notes, notes->v[j]);
    }
    sort_rows(&rows, catalog->forms);
    page.rows.v = rows.v;
    page.rows.n = rows.n;
    page.rows.cap = rows.cap;
    append_clean(&page.notes, get(overrides, "notes"));
    frame_data_extra_throws_free(&throws);
    frame_data_target_combos_free(&combos);
    frame_data_command_normals_free(&commands);
    frame_data_plain_normals_free(&plain);
    frame_data_map_free(&build.command_acts);
    frame_data_map_free(&build.command_types);
    move_catalog_command_infos_free(&build.commands);
    frame_data_named_lists_free(&defence);
    frame_data_timers_free(&durations);
    move_catalog_src_defs_free(defs);
    if (build.error) {
        gen_page_free(&page);
        issue = build.error;
    } else {
        *out = page;
        ok = true;
    }

done:
    if (error) *error = issue;
    else free(issue);
    free(override_dir);
    pyjson_free(loaded_overrides);
    if (built_catalog) move_catalog_catalog_free(built_catalog);
    frame_data_free(&loaded);
    return ok;
}
