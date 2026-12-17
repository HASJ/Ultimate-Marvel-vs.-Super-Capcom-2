/* pl_dat_build: see pl_dat_build.h. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "c_data.h"
#include "pl_dat_build.h"
#include "pl_spr_import.h"
#include "util.h"

static void set_err(char *err, size_t err_size, const char *fmt, ...) UTIL_PRINTF(3, 4);
static void set_err(char *err, size_t err_size, const char *fmt, ...)
{
    va_list ap;
    if (!err || !err_size) return;
    va_start(ap, fmt);
    vsnprintf(err, err_size, fmt, ap);
    va_end(ap);
}

static bool is_repo(const char *dir)
{
    char *data = util_path_join(dir, "data");
    char *fighter = util_path_join(dir, "include/fighter.h");
    DWORD attr = GetFileAttributesA(data);
    bool ok = attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) && util_file_exists(fighter);
    free(data);
    free(fighter);
    return ok;
}

char *pl_dat_find_root(const char *start)
{
    char full[MAX_PATH * 2];
    DWORD n = GetFullPathNameA(start && *start ? start : ".", sizeof full, full, NULL);
    if (!n || n >= sizeof full) return NULL;
    for (;;) {
        char *cut = NULL;
        if (is_repo(full)) return util_xstrdup(full);
        for (char *p = full; *p; p++)
            if (*p == '/' || *p == '\\') cut = p;
        if (!cut || cut == full || cut[-1] == ':') return NULL; /* the root of the drive: nothing above */
        *cut = '\0';
    }
}

void pl_dat_build_free(PlDatBuild *b)
{
    free(b->file);
    memset(b, 0, sizeof *b);
}

static size_t padded32(size_t n)
{
    return (n + 31u) & ~(size_t)31u;
}

void pl_dat_compile_parts(const CharSourceData *cd, uint8_t *parts[4], size_t len[4])
{
    parts[0] = c_data_compile_char_bin(cd, &len[0]);
    parts[1] = c_data_compile_frame_box_bin(cd->frame_boxes.v, cd->frame_boxes.n, &len[1]);
    parts[2] = c_data_compile_hit_box_bin(cd->hit_boxes.v, cd->hit_boxes.n, &len[2]);
    parts[3] = c_data_compile_hit_data_bin(cd->hit_data.v, cd->hit_data.n, 128, &len[3]);
}

int64_t pl_dat_patch_compiled(const CharSourceData *cd, const char *bin_path, const char *out_path, char *err, size_t err_size)
{
    uint8_t *parts[4];
    size_t n[4];
    pl_dat_compile_parts(cd, parts, n);
    int64_t written = pl_dat_patch_pl_dat(bin_path, (PlSlice){parts[0], n[0]}, (PlSlice){parts[1], n[1]},
                                          (PlSlice){parts[2], n[2]}, (PlSlice){parts[3], n[3]}, out_path, err, err_size);
    for (int i = 0; i < 4; i++) free(parts[i]);
    return written;
}

static void free_compiled(uint8_t *const compiled[4])
{
    for (int i = 0; i < 4; i++) free(compiled[i]);
}

bool pl_dat_build_char(const char *root, int char_id, const char *dat_path, PlDatBuild *out, char *err, size_t err_size)
{
    PlDatArchive a;
    CharSourceData cd;
    char *lerr = NULL, *recipe_path, name[64];
    uint8_t *compiled[4];
    size_t clen[4];
    PlSlice repl[16], parts[16];
    PlSprParts np = {0}, keep;
    PlSprRecipe rc;
    PlDatBuild b;
    uint8_t *file;
    size_t file_len = 0;
    bool has_recipe;

    memset(out, 0, sizeof *out);
    memset(&b, 0, sizeof b);
    memset(repl, 0, sizeof repl);
    if (!pl_dat_open(&a, dat_path, err, err_size)) return false;
    memset(&cd, 0, sizeof cd);
    if (!c_data_load_character(root, char_id, &cd, &lerr)) {
        set_err(err, err_size, "cannot load character %02x from %s: %s", char_id, root, lerr ? lerr : "load_character failed");
        free(lerr);
        pl_dat_close(&a);
        return false;
    }
    pl_dat_compile_parts(&cd, compiled, clen); /* as the editor's save does (tools/c/editor/app_save.c) */
    c_data_free(&cd);
    for (int i = 0; i < 4; i++) {
        repl[5 + i].ptr = compiled[i];
        repl[5 + i].len = clen[i];
    }

    snprintf(name, sizeof name, "data/sprites/char_%02x.txt", char_id);
    recipe_path = util_path_join(root, name);
    has_recipe = util_file_exists(recipe_path);
    if (has_recipe) {
        bool ok = pl_spr_recipe_load(recipe_path, &rc, err, err_size);
        if (ok) {
            ok = pl_spr_import_build(&a, &rc, NULL, &np, err, err_size);
            pl_spr_recipe_free(&rc);
        }
        if (!ok) {
            free(recipe_path);
            free_compiled(compiled);
            pl_dat_close(&a);
            return false;
        }
        keep = np;
    } else {
        /* parts 0 and 1 stay as they are */
        memset(&keep, 0, sizeof keep);
        keep.part0 = (uint8_t *)a.parts[0].ptr;
        keep.len0 = a.parts[0].len;
        keep.part1 = (uint8_t *)a.parts[1].ptr;
        keep.len1 = a.parts[1].len;
    }
    free(recipe_path);
    file = pl_spr_import_assemble(&a, &keep, repl, &file_len, err, err_size);
    if (!file) {
        pl_spr_parts_free(&np);
        free_compiled(compiled);
        pl_dat_close(&a);
        return false;
    }

    for (int i = 0; i < 16; i++) parts[i] = repl[i].ptr ? repl[i] : a.parts[i];
    parts[0].ptr = keep.part0;
    parts[0].len = keep.len0;
    parts[1].ptr = keep.part1;
    parts[1].len = keep.len1;
    b.char_id = char_id;
    b.has_recipe = has_recipe;
    b.file = file;
    b.file_len = file_len;
    b.old_len = a.raw_len;
    b.differs = file_len != a.raw_len || memcmp(file, a.raw, file_len) != 0;
    for (int i = 0; i < 16; i++) {
        size_t newlen = padded32(parts[i].len), oldlen = a.parts[i].len, common = newlen < oldlen ? newlen : oldlen;
        uint8_t *padded = util_xcalloc(newlen ? newlen : 1, 1);
        if (parts[i].len) memcpy(padded, parts[i].ptr, parts[i].len);
        b.old_part_len[i] = oldlen;
        b.new_part_len[i] = newlen;
        b.first_diff[i] = common;
        for (size_t k = 0; k < common; k++)
            if (padded[k] != a.parts[i].ptr[k]) {
                if (!b.n_diff[i]) b.first_diff[i] = k;
                b.n_diff[i]++;
            }
        b.part_differs[i] = newlen != oldlen || b.n_diff[i] != 0;
        free(padded);
    }
    pl_spr_parts_free(&np);
    free_compiled(compiled);
    pl_dat_close(&a);
    *out = b;
    return true;
}

char *pl_dat_build_describe(const PlDatBuild *b)
{
    StrBuf sb;
    bool any = false;
    sb_init(&sb);
    if (!b->differs) {
        sb_printf(&sb, "PL%02X_DAT.BIN: up to date (%zu bytes)", b->char_id, b->old_len);
        return sb_take(&sb);
    }
    sb_printf(&sb, "PL%02X_DAT.BIN: out of date, %zu -> %zu bytes; parts changed:", b->char_id, b->old_len, b->file_len);
    for (int i = 0; i < 16; i++) {
        if (!b->part_differs[i]) continue;
        any = true;
        sb_printf(&sb, " part %d %zu -> %zu bytes", i, b->old_part_len[i], b->new_part_len[i]);
        if (b->n_diff[i]) sb_printf(&sb, " (%zu bytes differ from offset 0x%zx)", b->n_diff[i], b->first_diff[i]);
        sb_putc(&sb, ';');
    }
    if (!any) sb_puts(&sb, " none (only the layout of the file)");
    return sb_take(&sb);
}

bool pl_dat_build_write(const char *dat_path, const PlDatBuild *b, char *err, size_t err_size)
{
    char *tmp;
    if (!b->differs) return true;
    tmp = util_xmalloc(strlen(dat_path) + 5);
    strcpy(tmp, dat_path);
    strcat(tmp, ".tmp");
    if (!util_write_bytes(tmp, b->file, b->file_len)) {
        set_err(err, err_size, "cannot write %s", tmp);
        free(tmp);
        return false;
    }
    if (!MoveFileExA(tmp, dat_path, MOVEFILE_REPLACE_EXISTING)) {
        set_err(err, err_size, "cannot replace %s with %s (error %lu)", dat_path, tmp, (unsigned long)GetLastError());
        remove(tmp);
        free(tmp);
        return false;
    }
    free(tmp);
    return true;
}
