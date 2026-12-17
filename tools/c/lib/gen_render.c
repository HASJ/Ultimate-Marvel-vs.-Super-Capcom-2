#include "gen_page.h"

#include <inttypes.h>
#include <string.h>

#include "mod_version.h"

static const char *const sections[] = {"NORM", "CMD", "SPEC", "HYPER"};
static const char *const section_titles[] = {"Normals", "Command Normals", "Specials", "Hypers"};

static const char *or_dash(const char *s)
{
    return *s ? s : "-";
}

char *gen_render_clean(const char *text)
{
    StrBuf out;
    sb_init(&out);
    for (const char *p = text; *p;) {
        size_t run = strspn(p, "\t\r\n");
        if (run) {
            sb_putc(&out, ' ');
            p += run;
        } else {
            sb_putc(&out, *p++);
        }
    }
    char *clean = util_py_strip(out.s);
    sb_free(&out);
    return clean;
}

static char *disp_name(const GenRow *row)
{
    char *name = gen_render_clean(row->name);
    if (!row->child) return name;
    StrBuf out;
    sb_init(&out);
    sb_printf(&out, "  > %s", name);
    free(name);
    return sb_take(&out);
}

char *gen_render_row_props(const GenRow *row, bool abbreviated)
{
    static const char *const aliases[][2] = {
        {"Ground Bounce", "GB"}, {"Wall Bounce", "WB"},
        {"Ground Bounce vs Air", "GB vs Air"}, {"Wall Bounce vs Air", "WB vs Air"},
        {"Air Finisher", "AirFin"}, {"Unblockable", "Unblock"},
    };
    StrBuf out;
    sb_init(&out);
    for (size_t i = 0; i < row->props.n; i++) {
        if (i) sb_putc(&out, ',');
        const char *prop = row->props.v[i];
        if (abbreviated) {
            for (size_t a = 0; a < sizeof aliases / sizeof *aliases; a++) {
                if (!strcmp(prop, aliases[a][0])) {
                    prop = aliases[a][1];
                    break;
                }
            }
        }
        sb_puts(&out, prop);
    }
    char *clean = gen_render_clean(out.s);
    sb_free(&out);
    return clean;
}

char *gen_render_ml(const GenCharPage *page)
{
    StrBuf out;
    sb_init(&out);
    char id[24];
    gen_page_format_id(page->char_id, id);
    char *name = gen_render_clean(page->name);
    sb_printf(&out, GEN_ML_MAGIC "\nCHAR\t%s\t%s\t%s\n", id, name, page->full ? "full" : "auto");
    free(name);
    for (size_t i = 0; i < page->assists.n; i++) {
        const GenAssistRow *assist = &page->assists.v[i];
        char *aname = gen_render_clean(assist->name);
        char *kind = gen_render_clean(assist->kind);
        char *thc = gen_render_clean(assist->thc);
        char *joined = strlist_join(&assist->props, ",");
        char *props = gen_render_clean(joined);
        sb_printf(&out, "ASSIST\t%s\t%s\t%s\t%s\t%s\n", assist->slot, aname, or_dash(kind), or_dash(thc), or_dash(props));
        free(props);
        free(joined);
        free(thc);
        free(kind);
        free(aname);
    }
    for (size_t i = 0; i < page->traits.n; i++) {
        char *trait = gen_render_clean(page->traits.v[i]);
        sb_printf(&out, "TRAIT\t%s\n", trait);
        free(trait);
    }
    for (size_t i = 0; i < page->rows.n; i++) {
        const GenRow *row = &page->rows.v[i];
        const char *values[] = {row->st, row->act, row->rec, row->hit, row->blk};
        for (size_t j = 0; j < sizeof values / sizeof *values; j++) {
            if (gen_page_text_width(values[j]) <= GEN_MAX_FIELD) continue;
            char *value = mod_version_repr(values[j], strlen(values[j]));
            char *move = mod_version_repr(row->name, strlen(row->name));
            util_die("%s: field %s of %s is wider than %d", page->name, value, move, GEN_MAX_FIELD);
        }
        char *rname = disp_name(row);
        char *input = gen_render_clean(row->input);
        char *props = gen_render_row_props(row, true);
        sb_printf(&out, "MOVE\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n",
                  row->sec, rname, or_dash(input), row->st, row->act, row->rec, row->hit, row->blk, row->src, props);
        free(props);
        free(input);
        free(rname);
    }
    for (size_t i = 0; i < page->notes.n; i++) {
        char *note = gen_render_clean(page->notes.v[i]);
        sb_printf(&out, "NOTE\t%s\n", note);
        free(note);
    }
    return sb_take(&out);
}

static void repeat(StrBuf *out, char c, size_t n)
{
    for (size_t i = 0; i < n; i++) sb_putc(out, c);
}

static void table_add(StrList *cells, const char *const *row, size_t cols)
{
    for (size_t i = 0; i < cols; i++) strlist_push(cells, row[i]);
}

static void table_render(StrBuf *out, const StrList *cells, size_t cols)
{
    size_t widths[9] = {0};
    for (size_t i = 0; i < cells->n; i++) {
        size_t width = gen_page_text_width(cells->v[i]), col = i % cols;
        if (width > widths[col]) widths[col] = width;
    }
    for (size_t i = 0; i < cells->n; i += cols) {
        StrBuf line;
        sb_init(&line);
        sb_puts(&line, "  ");
        for (size_t j = 0; j < cols; j++) {
            if (j) sb_puts(&line, " | ");
            sb_puts(&line, cells->v[i + j]);
            repeat(&line, ' ', widths[j] - gen_page_text_width(cells->v[i + j]));
        }
        char *trimmed = util_py_rstrip(line.s);
        sb_printf(out, "%s\n", trimmed);
        free(trimmed);
        sb_free(&line);
        if (!i) {
            sb_puts(out, "  ");
            for (size_t j = 0; j < cols; j++) {
                if (j) sb_puts(out, "-+-");
                repeat(out, '-', widths[j]);
            }
            sb_putc(out, '\n');
        }
    }
}

static void render_assists(StrBuf *out, const GenCharPage *page)
{
    static const char *const header[] = {"Slot", "Assist", "Type", "THC Hyper", "Details"};
    if (!page->assists.n) {
        sb_puts(out, "  (none)\n");
        return;
    }
    StrList cells = {0};
    table_add(&cells, header, 5);
    for (size_t i = 0; i < page->assists.n; i++) {
        const GenAssistRow *assist = &page->assists.v[i];
        char *slot = util_xstrdup(assist->slot);
        for (size_t j = 0; slot[j]; j++) {
            if (slot[j] >= 'A' && slot[j] <= 'Z') slot[j] = (char)(slot[j] - 'A' + 'a');
        }
        if (slot[0] >= 'a' && slot[0] <= 'z') slot[0] = (char)(slot[0] - 'a' + 'A');
        char *props = strlist_join(&assist->props, ", ");
        const char *row[] = {slot, assist->name, or_dash(assist->kind), or_dash(assist->thc), or_dash(props)};
        table_add(&cells, row, 5);
        free(props);
        free(slot);
    }
    table_render(out, &cells, 5);
    strlist_free(&cells);
}

static void render_section(StrBuf *out, const GenCharPage *page, size_t section)
{
    static const char *const header[] = {"Move", "Input", "St", "Act", "Rec", "Hit", "Blk", "Src", "Properties"};
    StrList cells = {0};
    for (size_t i = 0; i < page->rows.n; i++) {
        const GenRow *row = &page->rows.v[i];
        if (strcmp(row->sec, sections[section])) continue;
        if (!cells.n) table_add(&cells, header, 9);
        char *name = disp_name(row);
        char *props = gen_render_row_props(row, false);
        StrBuf src;
        sb_init(&src);
        sb_printf(&src, "[%s]", row->src);
        const char *fields[] = {name, or_dash(row->input), row->st, row->act, row->rec, row->hit, row->blk, src.s, props};
        table_add(&cells, fields, 9);
        sb_free(&src);
        free(props);
        free(name);
    }
    if (cells.n) {
        const char *title = section_titles[section];
        sb_printf(out, "\n%s\n", title);
        repeat(out, '-', strlen(title));
        sb_putc(out, '\n');
        table_render(out, &cells, 9);
    }
    strlist_free(&cells);
}

char *gen_render_txt(const GenCharPage *page)
{
    StrBuf out;
    sb_init(&out);
    char id[24];
    gen_page_format_id(page->char_id, id);
    sb_printf(&out, "%s (0x%s) \xe2\x80\x94 %s Page", page->name, id, page->full ? "Full" : "Automatic");
    size_t title_width = gen_page_text_width(out.s);
    sb_putc(&out, '\n');
    repeat(&out, '=', title_width);
    sb_puts(&out, "\n\nUnique traits\n-------------\n");
    if (!page->traits.n) sb_puts(&out, "  (none listed)\n");
    for (size_t i = 0; i < page->traits.n; i++) sb_printf(&out, "  * %s\n", page->traits.v[i]);
    sb_puts(&out, "\nAssists\n-------\n");
    render_assists(&out, page);
    for (size_t i = 0; i < sizeof sections / sizeof *sections; i++) render_section(&out, page, i);
    sb_puts(&out, "\n[M] = measured in game, [C] = computed from the character data, [-] = no frame data\n");
    if (page->notes.n) {
        sb_puts(&out, "\nNotes\n-----\n");
        for (size_t i = 0; i < page->notes.n; i++) sb_printf(&out, "  * %s\n", page->notes.v[i]);
    }
    return sb_take(&out);
}

char *gen_render_jobs(const GenCharPage *page)
{
    StrBuf out;
    sb_init(&out);
    char id[24];
    gen_page_format_id(page->char_id, id);
    char *name = gen_render_clean(page->name);
    sb_printf(&out, GEN_JOB_MAGIC "\nCHAR\t%s\t%s\n", id, name);
    free(name);
    for (size_t i = 0; i < page->rows.n; i++) {
        const GenRow *row = &page->rows.v[i];
        const char *input = *row->measure_input ? row->measure_input : row->input;
        if (!*input) continue;
        char *move = gen_render_clean(row->move_id);
        char *clean_input = gen_render_clean(input);
        /* every setup a job file holds passes here: the builders, the overrides' own setup text, the editor's field. The harness
           refuses a setup with a token it does not read (a typo would measure another situation), so the job file never holds one */
        char why[160];
        if (!training_measure_setup_check(row->setup, why, sizeof why)) {
            util_die("%s: job %s: %s (setup \"%s\")", page->name, move, why, row->setup);
        }
        sb_printf(&out, "JOB\t%s\t%s\t%s\t%s\t%s\n", move, row->sec, clean_input,
                  !strcmp(row->setup, TM_TOK_SKIP) ? "none" : row->guard, row->setup);
        free(clean_input);
        free(move);
    }
    return sb_take(&out);
}

typedef struct {
    int64_t id;
    char *line;
} IndexRow;

typedef VEC(IndexRow) IndexRows;

static char *index_line(const GenCharPage *page)
{
    char id[24];
    gen_page_format_id(page->char_id, id);
    char *slug = gen_page_slug(page);
    size_t measured = 0, computed = 0;
    for (size_t i = 0; i < page->rows.n; i++) {
        const char *src = page->rows.v[i].src;
        measured += !strcmp(src, "M");
        computed += !strcmp(src, "C");
    }
    StrBuf out;
    sb_init(&out);
    sb_printf(&out, "| %s | [%s](char_%s_%s.txt) | %s | %zu | %zu | %zu |", id,
              page->name, id, slug, page->full ? "full" : "auto", page->rows.n, measured, computed);
    free(slug);
    return sb_take(&out);
}

static IndexRow *index_find(IndexRows *rows, int64_t id)
{
    for (size_t i = 0; i < rows->n; i++) if (rows->v[i].id == id) return &rows->v[i];
    return NULL;
}

static int compare_index(const void *a, const void *b)
{
    int64_t x = ((const IndexRow *)a)->id, y = ((const IndexRow *)b)->id;
    return (x > y) - (x < y);
}

char *gen_render_index(const GenPages *pages, const char *previous)
{
    StrBuf out;
    sb_init(&out);
    sb_puts(&out, "# Character movelists\n\n"
                 "Generated by `tools/c/build/gen_movelists`; do not edit by hand. `[M]` rows are measured in game, `[C]` rows are\n"
                 "computed from `PLXX_DAT.BIN`.\n\n"
                 "| ID | Character | Page | Moves | Measured | Computed |\n"
                 "|----|-----------|------|------:|---------:|---------:|\n");
    IndexRows rows = {0};
    for (size_t i = 0; i < pages->n; i++) {
        const GenCharPage *page = &pages->v[i];
        IndexRow *existing = index_find(&rows, page->char_id);
        IndexRow entry = {page->char_id, index_line(page)};
        if (existing) {
            free(existing->line);
            *existing = entry;
        } else {
            VEC_PUSH(&rows, entry);
        }
    }
    StrList lines = util_py_splitlines(previous ? previous : "", false);
    for (size_t i = 0; i < lines.n; i++) {
        const char *line = lines.v[i];
        if (strlen(line) < 6 || strncmp(line, "| ", 2) ||
            strspn(line + 2, "0123456789abcdef") != 2 || strncmp(line + 4, " |", 2)) continue;
        char hex[] = {line[2], line[3], '\0'};
        int64_t id;
        if (!util_py_int(hex, 16, &id) || index_find(&rows, id)) continue;
        IndexRow entry = {id, util_xstrdup(line)};
        VEC_PUSH(&rows, entry);
    }
    strlist_free(&lines);
    if (rows.n > 1) qsort(rows.v, rows.n, sizeof *rows.v, compare_index);
    for (size_t i = 0; i < rows.n; i++) {
        sb_printf(&out, "%s\n", rows.v[i].line);
        free(rows.v[i].line);
    }
    VEC_FREE(&rows);
    return sb_take(&out);
}

#define MISMATCH_TITLE "# Computed versus measured mismatches"

static void mismatch_heading(StrBuf *out, const char *title, size_t count)
{
    sb_printf(out, "%s\n\n%zu move(s) where the in-game measurement differs from the computed frame data.\n",
              title, count);
}

static const char *entry_string(const PyJson *entry, const char *key)
{
    return pyjson_get_str(pyjson_obj_get(entry, key));
}

static char *render_mismatch_index(const PyJson *groups, size_t count)
{
    StrBuf out;
    sb_init(&out);
    mismatch_heading(&out, MISMATCH_TITLE, count);
    sb_puts(&out, "\n| Character | Moves |\n|-----------|------:|\n");
    for (size_t i = 0; i < pyjson_obj_len(groups); i++) {
        const char *id = pyjson_obj_key(groups, i);
        const PyJson *group = pyjson_obj_val(groups, i);
        const char *name = entry_string(pyjson_arr_get(group, 0), "name");
        sb_printf(&out, "| [%s (%s)](char_%s.md) | %zu |\n", name, id, id, pyjson_arr_len(group));
    }
    return sb_take(&out);
}

char *gen_render_mismatch_index(const PyJson *entries)
{
    PyJson *groups = gen_merge_mismatch_groups(entries);
    char *index = render_mismatch_index(groups, pyjson_arr_len(entries));
    pyjson_free(groups);
    return index;
}

static const char *entry_column(const PyJson *columns, const char *name)
{
    if (!columns || pyjson_type(columns) == PYJSON_NULL) return "-";
    const PyJson *value = pyjson_obj_get(columns, name);
    return value ? pyjson_get_str(value) : "-";
}

char *gen_render_mismatches(const PyJson *entries, const char *title)
{
    static const char *const keys[] = {"st", "act", "rec", "hit", "blk"};
    StrBuf out;
    sb_init(&out);
    mismatch_heading(&out, title ? title : MISMATCH_TITLE, pyjson_arr_len(entries));
    for (size_t i = 0; i < pyjson_arr_len(entries); i++) {
        const PyJson *entry = pyjson_arr_get(entries, i);
        sb_printf(&out, "\n## %s (%s): %s `%s`\n\nInput `%s`, status %s.\n\n",
                  entry_string(entry, "name"), entry_string(entry, "char"), entry_string(entry, "move"),
                  entry_string(entry, "move_id"), entry_string(entry, "input"), entry_string(entry, "status"));
        sb_puts(&out, "| Field | Computed | Measured | Delta |\n|-------|---------:|---------:|------:|\n");
        const PyJson *computed = pyjson_obj_get(entry, "computed");
        const PyJson *measured = pyjson_obj_get(entry, "measured");
        const PyJson *deltas = pyjson_obj_get(entry, "deltas");
        for (size_t j = 0; j < sizeof keys / sizeof *keys; j++) {
            const char *key = keys[j];
            sb_printf(&out, "| %s | %s | %s | ", key, entry_column(computed, key), entry_column(measured, key));
            const PyJson *delta = pyjson_obj_get(deltas, key);
            if (delta && pyjson_type(delta) != PYJSON_NULL) sb_printf(&out, "%+" PRId64, pyjson_get_int(delta));
            sb_puts(&out, " |\n");
        }
        if (computed && pyjson_type(computed) == PYJSON_OBJECT && pyjson_obj_get(computed, "air")) /* the outcome against an airborne opponent, where measured */
            sb_printf(&out, "| vs air | %s | %s |  |\n", entry_column(computed, "air"), entry_column(measured, "air"));
        if (computed && pyjson_type(computed) == PYJSON_OBJECT && pyjson_obj_get(computed, "down")) /* and against one lying down */
            sb_printf(&out, "| vs downed | %s | %s |  |\n", entry_column(computed, "down"), entry_column(measured, "down"));

        const char *note = entry_string(entry, "note");
        if (*note) sb_printf(&out, "\nHarness note: %s\n", note);

        const PyJson *timers = pyjson_obj_get(entry, "code_timers");
        for (size_t j = 0; j < pyjson_arr_len(timers); j++)
            sb_printf(&out, "- code timer: `%s`\n", pyjson_get_str(pyjson_arr_get(timers, j)));
    }
    return sb_take(&out);
}

PyJson *gen_render_mismatch_files(const PyJson *entries)
{
    PyJson *files = pyjson_new_object();
    PyJson *groups = gen_merge_mismatch_groups(entries);
    char *index = render_mismatch_index(groups, pyjson_arr_len(entries));
    pyjson_obj_set(files, "INDEX.md", pyjson_new_cstr(index));
    free(index);

    StrBuf name, text, title;
    sb_init(&name);
    sb_init(&text);
    sb_init(&title);
    for (size_t i = 0; i < pyjson_obj_len(groups); i++) {
        const char *id = pyjson_obj_key(groups, i);
        const PyJson *group = pyjson_obj_val(groups, i);

        char *json = pyjson_dumps(group, 2, false, true);
        sb_printf(&name, "char_%s.json", id);
        sb_printf(&text, "%s\n", json);
        pyjson_obj_set(files, name.s, pyjson_new_cstr(text.s));
        free(json);
        sb_clear(&text);
        sb_clear(&name);

        const char *character = entry_string(pyjson_arr_get(group, 0), "name");
        sb_printf(&title, "%s: %s (%s)", MISMATCH_TITLE, character, id);
        char *markdown = gen_render_mismatches(group, title.s);
        sb_printf(&name, "char_%s.md", id);
        pyjson_obj_set(files, name.s, pyjson_new_cstr(markdown));
        free(markdown);
        sb_clear(&title);
        sb_clear(&name);
    }
    sb_free(&title);
    sb_free(&text);
    sb_free(&name);
    pyjson_free(groups);
    return files;
}
