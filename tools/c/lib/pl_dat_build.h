/* pl_dat_build: what a character's PLxx_DAT.BIN should be, built from the sources under data/. Parts 5 to 8 are compiled
 * from data/char_XX.c and its companions exactly as the move editor's save does it (c_data_load_character, then
 * c_data_compile_char_bin, _frame_box_bin, _hit_box_bin and _hit_data_bin with 128 rows); parts 0 and 1 come from the sprite
 * recipe data/sprites/char_XX.txt when that file exists (lib/pl_spr_import.h) and stay as they are when it does not; every other
 * part is the current file's. cmd/char_dat_build.c is the command line. */
#ifndef MVC2TOOLS_PL_DAT_BUILD_H
#define MVC2TOOLS_PL_DAT_BUILD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "c_data.h"
#include "pl_dat.h"

typedef struct {
    int char_id;
    bool has_recipe;
    uint8_t *file; /* what the file should be (malloc'ed) */
    size_t file_len;
    size_t old_len; /* the file on disc */
    bool differs;   /* file is not the bytes on disc */
    /* per part: the part's bytes (padded to 32 as the file holds them) against the file on disc */
    bool part_differs[16];
    size_t old_part_len[16], new_part_len[16];
    size_t first_diff[16]; /* the offset of the first differing byte in the common length */
    size_t n_diff[16];     /* the differing bytes in the common length */
} PlDatBuild;

/* pl_dat_find_root: the repository root (a folder with data/ and include/fighter.h) found from `start` (NULL is the current
 * folder) upward. Malloc'ed; NULL when there is none. */
char *pl_dat_find_root(const char *start);

/* pl_dat_compile_parts: the four parts of a character's data that the editor's Save and Test in Game, the PLxx_DAT.BIN
 * build and the install write (parts 5 to 8: c_data_compile_char_bin, _frame_box_bin, _hit_box_bin and _hit_data_bin with 128
 * rows): malloc'ed, len[i] bytes each. The one place of those four calls. */
void pl_dat_compile_parts(const CharSourceData *cd, uint8_t *parts[4], size_t len[4]);

/* pl_dat_patch_compiled: compiles cd's four parts and replaces parts 5 to 8 of bin_path with them (pl_dat_patch_pl_dat),
 * writing out_path (NULL: bin_path itself). Returns the length written, or -1 with a message in err. */
int64_t pl_dat_patch_compiled(const CharSourceData *cd, const char *bin_path, const char *out_path, char *err, size_t err_size);

/* pl_dat_build_char: builds what dat_path (the PLxx_DAT.BIN of the character) should hold. False with a message in err when
 * a source cannot be read, the recipe is wrong or the file is too big. Free with pl_dat_build_free. */
bool pl_dat_build_char(const char *root, int char_id, const char *dat_path, PlDatBuild *out, char *err, size_t err_size);
void pl_dat_build_free(PlDatBuild *b);

/* pl_dat_build_describe: one line saying "up to date" or what changed (the parts with their old and new sizes). Malloc'ed. */
char *pl_dat_build_describe(const PlDatBuild *b);

/* pl_dat_build_write: writes b->file to dat_path through a temporary file beside it and a rename, so another name for the old
 * file (a hard link) keeps the old bytes. Nothing is written when b->differs is false. */
bool pl_dat_build_write(const char *dat_path, const PlDatBuild *b, char *err, size_t err_size);

#endif
