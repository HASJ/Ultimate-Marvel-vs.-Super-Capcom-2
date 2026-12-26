#include "measure.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "mod_version.h"
#include "proc.h"
#include "sha256.h"
#include "span.h"

const MeasureGroup *measure_find_group(const MeasureGroups *groups, int64_t id)
{
    for (size_t i = 0; i < groups->n; i++) if (groups->v[i].char_id == id) return &groups->v[i];
    return NULL;
}

static MeasureGroup *group_for(MeasureGroups *groups, int64_t id)
{
    for (size_t i = 0; i < groups->n; i++) if (groups->v[i].char_id == id) return &groups->v[i];
    MeasureGroup group = {.char_id = id};
    VEC_PUSH(groups, group);
    return &groups->v[groups->n - 1];
}

void measure_groups_free(MeasureGroups *groups)
{
    for (size_t i = 0; i < groups->n; i++) strlist_free(&groups->v[i].items);
    VEC_FREE(groups);
}

static bool valid_header(const StrList *lines, const char *magic)
{
    char *header = util_py_strip(lines->n ? lines->v[0] : "");
    bool valid = !strcmp(header, magic);
    free(header);
    return valid;
}

static bool put_error(char **error, const char *message)
{
    if (error) *error = util_xstrdup(message);
    return false;
}

bool measure_parse_jobs(const char *text, MeasureGroups *out, char **error)
{
    *out = (MeasureGroups){0};
    if (error) *error = NULL;
    StrList lines = util_py_splitlines(text, false);
    if (!valid_header(&lines, GEN_JOB_MAGIC)) {
        strlist_free(&lines);
        return put_error(error, "first line must be '" GEN_JOB_MAGIC "'");
    }

    MeasureGroup *current = NULL;
    for (size_t i = 1; i < lines.n; i++) {
        const char *line = lines.v[i];
        if (util_startswith(line, "CHAR\t") || !strcmp(line, "CHAR")) {
            StrList fields = util_py_split(line, "\t");
            int64_t id;
            bool valid = fields.n > 1 && util_py_int(fields.v[1], 16, &id);
            strlist_free(&fields);
            if (!valid) {
                measure_groups_free(out);
                strlist_free(&lines);
                return put_error(error, "invalid character id in CHAR line");
            }
            current = group_for(out, id);
            strlist_free(&current->items);
            strlist_push(&current->items, line);
        } else if (current && (util_startswith(line, "JOB\t") || !strcmp(line, "JOB"))) {
            strlist_push(&current->items, line);
        }
    }
    strlist_free(&lines);
    return true;
}

static bool contains_id(const GenCharIds *ids, int64_t id)
{
    for (size_t i = 0; i < ids->n; i++) if (ids->v[i] == id) return true;
    return false;
}

bool measure_read_jobs(const char *folder, const GenCharIds *chars, MeasureGroups *out, char **error)
{
    *out = (MeasureGroups){0};
    if (error) *error = NULL;
    GenCharIds present = gen_outputs_char_files(folder, ".txt");
    const GenCharIds *order = chars ? chars : &present;
    StrBuf manifest;
    sb_init(&manifest);
    sb_puts(&manifest, GEN_JOB_MAGIC "\n");
    bool ok = true;
    for (size_t i = 0; i < order->n; i++) {
        if (!contains_id(&present, order->v[i])) continue;
        char *path = gen_outputs_char_file(folder, order->v[i], ".txt");
        char *text = util_read_text(path);
        if (!text) util_die("cannot read %s", path);
        StrList lines = util_py_splitlines(text, false);
        free(text);
        if (!valid_header(&lines, GEN_JOB_MAGIC)) {
            if (error) {
                StrBuf issue;
                sb_init(&issue);
                for (char *p = path; *p; p++) if (*p == '/') *p = '\\';
                sb_printf(&issue, "%s: first line must be '" GEN_JOB_MAGIC "'", path);
                *error = sb_take(&issue);
            }
            ok = false;
        } else {
            for (size_t j = 1; j < lines.n; j++) sb_printf(&manifest, "%s\n", lines.v[j]);
        }
        strlist_free(&lines);
        free(path);
        if (!ok) break;
    }
    VEC_FREE(&present);
    if (ok) ok = measure_parse_jobs(manifest.s, out, error);
    sb_free(&manifest);
    return ok;
}

char *measure_batch_text(const MeasureGroups *blocks, const GenCharIds *chars)
{
    StrBuf out;
    sb_init(&out);
    sb_puts(&out, GEN_JOB_MAGIC "\n");
    for (size_t i = 0; i < chars->n; i++) {
        const MeasureGroup *block = measure_find_group(blocks, chars->v[i]);
        if (!block) {
            char id[24];
            gen_page_format_id(chars->v[i], id);
            util_die("no jobs for character %s", id);
        }
        for (size_t j = 0; j < block->items.n; j++) sb_printf(&out, "%s\n", block->items.v[j]);
    }
    return sb_take(&out);
}

static bool contains_text(const StrList *list, const char *text)
{
    for (size_t i = 0; i < list->n; i++) if (!strcmp(list->v[i], text)) return true;
    return false;
}

bool measure_parse_moves(const char *spec, MeasureGroups *out, char **error)
{
    *out = (MeasureGroups){0};
    if (error) *error = NULL;
    StrList tokens = util_py_split(spec, ",");
    for (size_t i = 0; i < tokens.n; i++) {
        char *token = util_py_strip(tokens.v[i]);
        if (*token) {
            const char *colon = strchr(token, ':');
            size_t n = strspn(token, "0123456789abcdefABCDEF");
            if ((n != 1 && n != 2) || token + n != colon || !colon[1]) {
                if (error) {
                    char *repr = mod_version_repr(token, strlen(token));
                    StrBuf issue;
                    sb_init(&issue);
                    sb_printf(&issue, "bad move key %s: expected <char>:<move id>, e.g. 14:sp_seiten:HP", repr);
                    *error = sb_take(&issue);
                    free(repr);
                }
                free(token);
                strlist_free(&tokens);
                measure_groups_free(out);
                return false;
            }
            char hex[3] = {token[0], n == 2 ? token[1] : '\0', '\0'};
            int64_t id;
            if (!util_py_int(hex, 16, &id)) util_die("invalid move character id");
            StrList *moves = &group_for(out, id)->items;
            if (!contains_text(moves, colon + 1)) strlist_push(moves, colon + 1);
        }
        free(token);
    }
    strlist_free(&tokens);
    return true;
}

MeasureGroups measure_select_moves(const MeasureGroups *blocks, const MeasureGroups *moves, StrList *unknown)
{
    MeasureGroups picked = {0};
    for (size_t i = 0; i < moves->n; i++) {
        const MeasureGroup *move = &moves->v[i], *jobs = measure_find_group(blocks, move->char_id);
        StrMap ids;
        smap_init(&ids);
        if (jobs) {
            StrList *lines = &group_for(&picked, move->char_id)->items;
            strlist_push(lines, jobs->items.v[0]);
            for (size_t j = 1; j < jobs->items.n; j++) {
                const char *line = jobs->items.v[j], *start = strchr(line, '\t');
                if (!start) continue;
                char *id = util_xstrndup(start + 1, strcspn(start + 1, "\t"));
                smap_set(&ids, id, smap_val_i(1));
                if (contains_text(&move->items, id)) strlist_push(lines, line);
                free(id);
            }
        }
        if (unknown) {
            char hex[24];
            gen_page_format_id(move->char_id, hex);
            for (size_t j = 0; j < move->items.n; j++) {
                if (smap_get(&ids, move->items.v[j], NULL)) continue;
                StrBuf key;
                sb_init(&key);
                sb_printf(&key, "%s:%s", hex, move->items.v[j]);
                strlist_push(unknown, key.s);
                sb_free(&key);
            }
        }
        smap_free(&ids);
    }
    return picked;
}

MeasureBatches measure_make_batches(const GenCharIds *chars, int64_t size)
{
    MeasureBatches batches = {0};
    uint64_t width = size < 1 ? 1 : (uint64_t)size;
    for (size_t i = 0; i < chars->n;) {
        GenCharIds group = {0};
        while (i < chars->n && group.n < width) VEC_PUSH(&group, chars->v[i++]);
        VEC_PUSH(&batches, group);
    }
    return batches;
}

void measure_batches_free(MeasureBatches *batches)
{
    for (size_t i = 0; i < batches->n; i++) VEC_FREE(&batches->v[i]);
    VEC_FREE(batches);
}

void measure_results_set_stamped(MeasureResults *rows, int64_t cid, const char *move, const char *line, const char *stamp)
{
    for (size_t i = 0; i < rows->n; i++) {
        MeasureResult *row = &rows->v[i];
        if (row->char_id != cid || strcmp(row->move_id, move)) continue;
        char *copy = util_xstrdup(line), *stamp_copy = stamp ? util_xstrdup(stamp) : NULL;
        free(row->line);
        free(row->stamp);
        row->line = copy;
        row->stamp = stamp_copy;
        return;
    }
    MeasureResult row = {cid, util_xstrdup(move), util_xstrdup(line), stamp ? util_xstrdup(stamp) : NULL};
    VEC_PUSH(rows, row);
}

void measure_results_set(MeasureResults *rows, int64_t cid, const char *move, const char *line)
{
    measure_results_set_stamped(rows, cid, move, line, NULL);
}

static void update_results(MeasureResults *rows, const MeasureResults *incoming)
{
    for (size_t i = 0; i < incoming->n; i++) {
        const MeasureResult *row = &incoming->v[i];
        measure_results_set_stamped(rows, row->char_id, row->move_id, row->line, row->stamp);
    }
}

void measure_results_free(MeasureResults *results)
{
    for (size_t i = 0; i < results->n; i++) {
        free(results->v[i].move_id);
        free(results->v[i].line);
        free(results->v[i].stamp);
    }
    VEC_FREE(results);
}

MeasureResults measure_parse_results(const char *text)
{
    MeasureResults rows = {0};
    StrList lines = util_py_splitlines(text, false);
    if (valid_header(&lines, GEN_RES_MAGIC)) {
        const char *pending = NULL; /* the STAMP line that stands before the next RES row */
        for (size_t i = 1; i < lines.n; i++) {
            const char *line = lines.v[i];
            if (util_startswith(line, MEASURE_STAMP_TAG "\t")) {
                pending = line;
                continue;
            }
            if (!util_startswith(line, "RES\t")) continue;
            const char *sep = strchr(line + 4, '\t');
            if (!sep) continue;
            char *hex = util_xstrndup(line + 4, (size_t)(sep - line - 4));
            int64_t id;
            if (!util_py_int(hex, 16, &id)) util_die("invalid result character id: %s", hex);
            char *move = util_xstrndup(sep + 1, strcspn(sep + 1, "\t"));
            measure_results_set_stamped(&rows, id, move, line, pending);
            pending = NULL;
            free(move);
            free(hex);
        }
    }
    strlist_free(&lines);
    return rows;
}

static int compare_ids(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static GenCharIds result_ids(const MeasureResults *rows)
{
    GenCharIds ids = {0};
    for (size_t i = 0; i < rows->n; i++) {
        int64_t cid = rows->v[i].char_id;
        if (!contains_id(&ids, cid)) VEC_PUSH(&ids, cid);
    }
    if (ids.n > 1) qsort(ids.v, ids.n, sizeof *ids.v, compare_ids);
    return ids;
}

MeasureResults measure_merge_results(const MeasureResults *old, const MeasureResults *fresh)
{
    MeasureResults merged = {0};
    GenCharIds ids = result_ids(fresh);
    for (size_t i = 0; i < old->n; i++) {
        const MeasureResult *row = &old->v[i];
        if (!contains_id(&ids, row->char_id))
            measure_results_set_stamped(&merged, row->char_id, row->move_id, row->line, row->stamp);
    }
    VEC_FREE(&ids);
    update_results(&merged, fresh);
    return merged;
}

MeasureResults measure_merge_moves(const MeasureResults *old, const MeasureResults *fresh)
{
    MeasureResults merged = {0};
    update_results(&merged, old);
    update_results(&merged, fresh);
    return merged;
}

static void append_character_results(StrBuf *out, const MeasureResults *rows, int64_t id)
{
    for (size_t i = 0; i < rows->n; i++) {
        const MeasureResult *row = &rows->v[i];
        if (row->char_id != id) continue;
        if (row->stamp) sb_printf(out, "%s\n", row->stamp);
        sb_printf(out, "%s\n", row->line);
    }
}

char *measure_render_results(const MeasureResults *rows)
{
    GenCharIds ids = result_ids(rows);
    StrBuf out;
    sb_init(&out);
    sb_puts(&out, GEN_RES_MAGIC "\n");
    for (size_t i = 0; i < ids.n; i++) append_character_results(&out, rows, ids.v[i]);
    VEC_FREE(&ids);
    return sb_take(&out);
}

static MeasureResults parse_result_file(const char *path)
{
    char *text = util_read_text(path);
    if (!text) util_die("cannot read %s", path);
    MeasureResults rows = measure_parse_results(text);
    free(text);
    return rows;
}

char *measure_results_path(const char *folder, int64_t char_id)
{
    return gen_outputs_char_file(folder, char_id, ".txt");
}

MeasureResults measure_read_results(const char *folder)
{
    MeasureResults rows = {0};
    GenCharIds ids = gen_outputs_char_files(folder, ".txt");
    for (size_t i = 0; i < ids.n; i++) {
        char *path = measure_results_path(folder, ids.v[i]);
        MeasureResults items = parse_result_file(path);
        update_results(&rows, &items);
        measure_results_free(&items);
        free(path);
    }
    VEC_FREE(&ids);
    return rows;
}

StrList measure_write_results(const char *folder, const MeasureResults *rows)
{
    StrList written = {0};
    GenCharIds ids = result_ids(rows);
    for (size_t i = 0; i < ids.n; i++) {
        char *path = gen_outputs_char_file(folder, ids.v[i], ".txt");
        StrBuf text;
        sb_init(&text);
        sb_puts(&text, GEN_RES_MAGIC "\n");
        append_character_results(&text, rows, ids.v[i]);
        char *old = NULL;
        if (util_file_exists(path)) {
            old = util_read_text(path);
            if (!old) util_die("cannot read %s", path);
        }
        if (!old || strcmp(old, text.s)) {
            gen_outputs_write_text(path, text.s);
            strlist_push(&written, path);
        }
        free(old);
        sb_free(&text);
        free(path);
    }
    VEC_FREE(&ids);
    return written;
}

StrMap measure_summarize(const StrList *lines)
{
    StrMap counts;
    smap_init(&counts);
    for (size_t i = 0; i < lines->n; i++) {
        const char *field = lines->v[i];
        for (size_t col = 0; field && col < 3; col++) {
            field = strchr(field, '\t');
            if (field) field++;
        }
        char *status = field ? util_xstrndup(field, strcspn(field, "\t")) : util_xstrdup("?");
        SmapVal val = smap_val_i(0);
        smap_get(&counts, status, &val);
        smap_set(&counts, status, smap_val_i(val.i + 1));
        free(status);
    }
    return counts;
}

char *measure_build_id(const char *game_output)
{
    StrList lines = util_py_splitlines(game_output, false);
    char *id = NULL;
    for (size_t i = 0; i < lines.n && !id; i++) {
        const char *line = lines.v[i];
        if (!util_startswith(line, MEASURE_BUILD_TAG "\t")) continue;
        const char *value = line + sizeof MEASURE_BUILD_TAG;
        char *field = util_xstrndup(value, strcspn(value, "\t")), *stripped = util_py_strip(field);
        free(field);
        if (*stripped) id = stripped;
        else free(stripped);
    }
    strlist_free(&lines);
    return id;
}

static char *short_hash_of(const void *data, size_t len)
{
    char hex[65];
    sha256_hex_of(data, len, hex);
    return util_xstrndup(hex, 16);
}

char *measure_data_hash(const char *disc, int64_t char_id)
{
    char name[48], hex[65];
    snprintf(name, sizeof name, "PL%02" PRIX64 "_DAT.BIN", char_id);
    char *path = util_path_join(disc, name);
    bool ok = sha256_file(path, hex, NULL);
    free(path);
    return ok ? util_xstrndup(hex, 16) : NULL;
}

char *measure_job_hash(const char *job_line)
{
    return short_hash_of(job_line, strlen(job_line));
}

char *measure_stamp_line(const char *patch_id, const char *data_hash, const char *job_hash)
{
    StrBuf line;
    sb_init(&line);
    sb_printf(&line, MEASURE_STAMP_TAG "\t%s\t%s\t%s", patch_id, data_hash, job_hash);
    return sb_take(&line);
}

MeasureStale measure_stale_count(const MeasureResults *rows, int64_t char_id, const char *patch_id, const char *data_hash)
{
    MeasureStale count = {0};
    for (size_t i = 0; i < rows->n; i++) {
        const MeasureResult *row = &rows->v[i];
        if (row->char_id != char_id) continue;
        count.rows++;
        if (!row->stamp) {
            count.no_stamp++;
            continue;
        }
        StrList fields = util_py_split(row->stamp, "\t"); /* STAMP, patch id, data hash, job hash */
        const char *stamped_patch = fields.n > 1 ? fields.v[1] : "", *stamped_data = fields.n > 2 ? fields.v[2] : "";
        if (data_hash && strcmp(stamped_data, data_hash)) count.data_changed++;
        else if (patch_id && strcmp(stamped_patch, patch_id)) count.engine_changed++;
        else count.current++;
        strlist_free(&fields);
    }
    return count;
}

StrList measure_game_env(void)
{
    StrList env = proc_env_current();
    proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0");
    proc_env_set(&env, "MVC2_DEV_PATCHES", "1");
    proc_env_set(&env, "MVC2_TEST_RUN", "1"); /* or the game does not start --measure-movelist (port/sdl/checks.c) */
    /* The sound CPU is interpreted on every frame (two thirds of a measuring run's time) and most of that goes to the driver's
       slot-table scans. With this the scans run many turns at once (ports/port/snd/arm7.c, fast_run) and the driver's call
       (push, nop, branch) runs as one step with the same 7 cycles (arm7_run.h), leaving the CPU's registers, flags and cycle
       count as the interpreter would, so the game sees the same sound state, only sooner. */
    proc_env_set(&env, "MVC2_ARMFAST", "1");
    /* And the sound emulation is off (snd_nl.c snd_enabled, the setting the frame-capture runs use too): no sound CPU runs, the
       requests the game makes are dropped and the pack bookkeeping stays. The game never reads what the sound side does: the
       requests' results are ignored, ADXT_IsIbufSafety is always 1 and the music's state only ends its waits early
       (dc_adx.c, src/dc/am_load.c adx_wait), so a pass sees the same game with or without it. As no sound CPU runs,
       MVC2_ARMFAST above matters only for a measure run with the sound back on. */
    proc_env_set(&env, "MVC2_SOUND", "0");
    return env;
}

/* n ids between commas, each as two hex digits and a comma or the end into out (3 * n bytes) */
static bool parse_ids(const char *spec, int count, char *out)
{
    const char *p = spec;
    for (int i = 0; i < count; i++) {
        size_t n = strspn(p, "0123456789abcdefABCDEF");
        if (n < 1 || n > 2 || p[n] != (i + 1 < count ? ',' : '\0')) return false;
        char hex[3] = {p[0], n == 2 ? p[1] : '\0', '\0'};
        int64_t id;
        if (!util_py_int(hex, 16, &id) || id > 0x3a) return false;
        snprintf(out + 3 * i, 3, "%02x", (unsigned)id & 0xffu);
        if (i) out[3 * i - 1] = ',';
        p += n + 1;
    }
    return true;
}

bool measure_parse_team(const char *spec, char out[9])
{
    return parse_ids(spec, 3, out);
}

bool measure_parse_partners(const char *spec, char out[6])
{
    return parse_ids(spec, 2, out);
}

char *measure_batch_note(const char *stderr_data, size_t stderr_len)
{
    char *text = proc_text(stderr_data, stderr_len, NULL);
    char *stripped = util_py_strip(text);
    StrList lines = util_py_splitlines(stripped, false);
    char *note = util_xstrdup(lines.n ? lines.v[lines.n - 1] : "");
    strlist_free(&lines);
    free(stripped);
    free(text);
    return note;
}

/* ProcOptions.should_stop of a batch: the cancel file exists */
static bool cancel_requested(void *ctx)
{
    return util_file_exists(ctx);
}

MeasureBatchResult measure_run_batch(const char *dist, const char *jobs_name, const char *out_name,
                                     int64_t timeout, void *context)
{
    const MeasureGameOptions *game = context;
    if (timeout > 4294967) util_die("measurement timeout is too large");
    unsigned long timeout_ms = timeout <= 0 ? 1 : (unsigned long)timeout * 1000;
    char *cwd = proc_utf8_from_ansi(dist);
    char *exe = util_path_join(cwd, MEASURE_EXE);
    StrBuf jobs, out;
    sb_init(&jobs);
    sb_init(&out);
    sb_printf(&jobs, "--measure-movelist=%s", jobs_name);
    sb_printf(&out, "--measure-out=%s", out_name);
    const char *argv[] = {exe, jobs.s, out.s};
    StrList env = measure_game_env();
    if (game && game->p2) proc_env_set(&env, "MVC2_MEASURE_P2", game->p2);
    if (game && game->p1) proc_env_set(&env, "MVC2_MEASURE_P1_PARTNERS", game->p1);
    ProcOptions options = {
        .env = (const char *const *)env.v, .nenv = env.n, .cwd = cwd,
        .timeout_ms = timeout_ms, .use_show_window = true, .show_window = SW_SHOWMINNOACTIVE,
        .kill_tree_on_close = true,
    };
    if (game && game->cancel_file) {
        options.should_stop = cancel_requested;
        options.stop_ctx = (void *)game->cancel_file;
    }
    ProcResult child;
    char *error = NULL;
    bool started = proc_run(argv, sizeof argv / sizeof *argv, &options, &child, &error, NULL);
    sb_free(&out);
    sb_free(&jobs);
    free(exe);
    free(cwd);
    strlist_free(&env);
    if (!started) return (MeasureBatchResult){-1, error};

    MeasureBatchResult result;
    if (child.stopped) {
        result = (MeasureBatchResult){-1, util_xstrdup("cancelled")};
    } else if (child.timed_out) {
        StrBuf note;
        sb_init(&note);
        sb_printf(&note, "timed out after %" PRId64 "s", timeout);
        result = (MeasureBatchResult){-1, sb_take(&note)};
    } else {
        result = (MeasureBatchResult){child.code, measure_batch_note(child.err, child.err_len)};
    }
    proc_result_free(&child);
    return result;
}

static char *batch_names(const GenCharIds *group)
{
    StrBuf names;
    sb_init(&names);
    for (size_t i = 0; i < group->n; i++) {
        char hex[24];
        gen_page_format_id(group->v[i], hex);
        sb_printf(&names, "%s%s", i ? "," : "", hex);
    }
    return sb_take(&names);
}

static void remove_if_present(const char *path)
{
    if (remove(path) && errno != ENOENT) util_die("cannot remove %s", path);
}

static char *counts_repr(const MeasureResults *rows)
{
    StrList lines = {0};
    for (size_t i = 0; i < rows->n; i++) strlist_push(&lines, rows->v[i].line);
    StrMap counts = measure_summarize(&lines);
    strlist_free(&lines);
    StrBuf repr;
    sb_init(&repr);
    sb_putc(&repr, '{');
    size_t it = 0;
    const char *key;
    SmapVal count;
    while (smap_next(&counts, &it, &key, &count)) {
        char *label = mod_version_repr(key, strlen(key));
        sb_printf(&repr, "%s%s: %" PRId64, repr.len > 1 ? ", " : "", label, count.i);
        free(label);
    }
    sb_putc(&repr, '}');
    smap_free(&counts);
    return sb_take(&repr);
}

/* The jobs a character's block holds: its lines that start one. */
static size_t job_count(const MeasureGroup *block)
{
    size_t n = 0;
    for (size_t i = 0; block && i < block->items.n; i++) n += util_startswith(block->items.v[i], "JOB\t");
    return n;
}

/* Is LINE the job of move MOVE (JOB, the move id, ...)? */
static bool job_is_for(const char *line, const char *move)
{
    if (!util_startswith(line, "JOB\t")) return false;
    size_t n = strlen(move);
    return !strncmp(line + 4, move, n) && (line[4 + n] == '\t' || line[4 + n] == 0);
}

/* The rows a batch measured get a stamp when the game said which patch it ran (its BUILD line, BUILD) and the character's
 * PLxx_DAT.BIN was the same file before the launch (BEFORE, the hash of each character of GROUP) and after the run: a data file
 * that changed during the run vouches for nothing. The job hash is of the job line the row was measured with. */
static void stamp_fresh_rows(MeasureResults *got, const char *build, const MeasureGroups *blocks, const GenCharIds *group,
                             char *const *before, const char *disc)
{
    if (!build) return;
    for (size_t g = 0; g < group->n; g++) {
        char *after = measure_data_hash(disc, group->v[g]);
        bool steady = before[g] && after && !strcmp(before[g], after);
        const MeasureGroup *block = measure_find_group(blocks, group->v[g]);
        for (size_t i = 0; steady && i < got->n; i++) {
            MeasureResult *row = &got->v[i];
            if (row->char_id != group->v[g]) continue;
            char *job = NULL;
            for (size_t j = 1; block && !job && j < block->items.n; j++)
                if (job_is_for(block->items.v[j], row->move_id)) job = measure_job_hash(block->items.v[j]);
            char *stamp = measure_stamp_line(build, after, job ? job : "-");
            free(row->stamp);
            row->stamp = stamp;
            free(job);
        }
        free(after);
    }
}

/* A batch that ended badly (its time limit, a crash) can leave a character with only some of its rows. In a run of
 * whole characters those would replace the character's file and its other rows would be lost, so such a character
 * gives no rows this time, its earlier rows stay, and a problem says so. A character with every row, or with none, is
 * left as it is. */
static void drop_cut_characters(const MeasureGroups *blocks, const GenCharIds *group, MeasureResults *got, StrList *problems)
{
    GenCharIds cut = {0};
    for (size_t i = 0; i < group->n; i++) {
        size_t have = 0, jobs = job_count(measure_find_group(blocks, group->v[i]));
        for (size_t j = 0; j < got->n; j++) have += got->v[j].char_id == group->v[i];
        if (!have || have >= jobs) continue;
        char hex[24];
        gen_page_format_id(group->v[i], hex);
        StrBuf problem;
        sb_init(&problem);
        sb_printf(&problem, "character %s: %zu of %zu rows when the batch ended, its earlier rows are kept", hex, have, jobs);
        strlist_push(problems, problem.s);
        sb_free(&problem);
        VEC_PUSH(&cut, group->v[i]);
    }
    if (cut.n) {
        MeasureResults kept = {0};
        for (size_t j = 0; j < got->n; j++)
            if (!contains_id(&cut, got->v[j].char_id))
                measure_results_set_stamped(&kept, got->v[j].char_id, got->v[j].move_id, got->v[j].line, got->v[j].stamp);
        measure_results_free(got);
        *got = kept;
    }
    VEC_FREE(&cut);
}

static void measure_group(const MeasureGroups *blocks, const GenCharIds *group, const char *dist,
                          size_t batch_index, int64_t timeout, MeasureRunner runner, void *context,
                          bool whole, MeasureRun *run)
{
    char jobs_name[48], out_name[48];
    snprintf(jobs_name, sizeof jobs_name, "measure_jobs_%zu.tmp", batch_index);
    snprintf(out_name, sizeof out_name, "measure_out_%zu.tmp", batch_index);
    char *jobs_path = util_path_join(dist, jobs_name), *out_path = util_path_join(dist, out_name);
    char *names = batch_names(group);
    char *jobs = measure_batch_text(blocks, group);
    char *disc = util_path_join(dist, "disc");
    char **data_before = util_xcalloc(group->n, sizeof *data_before);
    for (size_t i = 0; i < group->n; i++) data_before[i] = measure_data_hash(disc, group->v[i]);
    gen_outputs_write_text(jobs_path, jobs);
    free(jobs);
    remove_if_present(out_path);
    printf("batch %zu: %s ...\n", batch_index, names);
    fflush(stdout);
    span_begin("measure.batch");
    MeasureBatchResult result = runner(dist, jobs_name, out_name, timeout, context);
    span_end();
    char *out = util_file_exists(out_path) ? util_read_text(out_path) : util_xstrdup("");
    remove_if_present(jobs_path);
    remove_if_present(out_path);
    if (!out) util_die("cannot read %s", out_path);
    MeasureResults got = measure_parse_results(out);
    char *build = measure_build_id(out);
    free(out);
    stamp_fresh_rows(&got, build, blocks, group, data_before, disc);
    free(build);
    free(disc);
    for (size_t i = 0; i < group->n; i++) free(data_before[i]);
    free(data_before);
    char *counts = counts_repr(&got);
    printf("batch %zu: rc=%d rows=%zu %s %s\n", batch_index, result.code, got.n, counts, result.note);
    fflush(stdout);
    free(counts);

    StrBuf problem;
    sb_init(&problem);
    if (result.code) {
        sb_printf(&problem, "batch %zu (%s): exit code %d %s", batch_index, names, result.code, result.note);
        char *stripped = util_py_strip(problem.s);
        strlist_push(&run->problems, stripped);
        free(stripped);
    }
    GenCharIds observed = result_ids(&got);
    if (result.code && whole) drop_cut_characters(blocks, group, &got, &run->problems);
    update_results(&run->rows, &got);
    for (size_t i = 0; i < group->n; i++) {
        if (contains_id(&observed, group->v[i])) continue;
        char hex[24];
        gen_page_format_id(group->v[i], hex);
        sb_clear(&problem);
        sb_printf(&problem, "character %s: no results", hex);
        strlist_push(&run->problems, problem.s);
    }
    VEC_FREE(&observed);
    sb_free(&problem);
    measure_results_free(&got);
    free(result.note);
    free(names);
    free(jobs_path);
    free(out_path);
}

MeasureRun measure_run(const GenCharIds *chars, const char *dist, const char *jobs_dir,
                       int64_t batch, int64_t timeout, MeasureRunner runner, void *context,
                       const MeasureGroups *moves, const char *cancel_file)
{
    MeasureGroups blocks;
    char *error = NULL;
    if (!measure_read_jobs(jobs_dir, chars, &blocks, &error)) util_die("%s", error);
    if (moves) {
        MeasureGroups selected = measure_select_moves(&blocks, moves, NULL);
        measure_groups_free(&blocks);
        blocks = selected;
    }
    GenCharIds todo = {0};
    MeasureRun run = {0};
    for (size_t i = 0; i < chars->n; i++) {
        int64_t id = chars->v[i];
        if (measure_find_group(&blocks, id)) {
            VEC_PUSH(&todo, id);
        } else {
            char hex[24];
            gen_page_format_id(id, hex);
            StrBuf problem;
            sb_init(&problem);
            sb_printf(&problem, "no jobs for character %s", hex);
            strlist_push(&run.problems, problem.s);
            sb_free(&problem);
        }
    }
    MeasureBatches batches = measure_make_batches(&todo, batch);
    for (size_t i = 0; i < batches.n && !run.cancelled; i++) {
        if (cancel_file && util_file_exists(cancel_file)) run.cancelled = true;
        else measure_group(&blocks, &batches.v[i], dist, i, timeout, runner, context, moves == NULL, &run);
    }
    if (cancel_file && util_file_exists(cancel_file)) run.cancelled = true;
    measure_batches_free(&batches);
    run.measured = todo;
    measure_groups_free(&blocks);
    return run;
}

void measure_run_free(MeasureRun *run)
{
    VEC_FREE(&run->measured);
    measure_results_free(&run->rows);
    strlist_free(&run->problems);
}

StrList measure_regen_args(bool moves, bool all, const GenCharIds *measured)
{
    StrList args = {0};
    if (all) return args;
    if (!moves) strlist_push(&args, "--changed"); /* --chars: what changed, plus the measured characters */
    StrBuf ids;
    sb_init(&ids);
    for (size_t i = 0; i < measured->n; i++) {
        char id[24];
        gen_page_format_id(measured->v[i], id);
        sb_printf(&ids, "%s%s", i ? "," : "", id);
    }
    strlist_push(&args, "--chars");
    strlist_push(&args, ids.s);
    sb_free(&ids);
    return args;
}
