/*
 * patch_dll.c  Signed dc_game.dll loader with Ed25519 + SHA-256 verification before LoadLibraryA
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "patch_dll.h"
#include "ed25519_verify.h"
#include "naomi_input.h"
#include "patch_api_gen.h"
#include "rd.h"
#include "savestate.h"
#include "../env/host_env.h"

extern void sdl_audio_step_silent(void);

/* Release/dev signing public key matching ports/port/tools/dev_patch_seed.hex */
static const uint8_t PATCH_RELEASE_PUBKEY[32] = {
    0x63, 0x79, 0x48, 0x04, 0xf8, 0x0c, 0x48, 0xf5,
    0x47, 0x72, 0x1d, 0x09, 0x9d, 0x2c, 0xba, 0x95,
    0x5e, 0x3c, 0x73, 0xfa, 0xa0, 0xeb, 0xdf, 0xeb,
    0x55, 0x85, 0xa6, 0x23, 0x20, 0x39, 0xde, 0xc9,
};

#ifdef _WIN32
static HMODULE active_hmod;
#else
static void* active_hmod;
#endif
static const HOST_PROGRAM* active_prog;
static char active_patch_id[64] = MVC2_DEFAULT_PATCH_ID;
static char active_overlay_dir[1280];
static char active_patch_dir[1200];

static const char* current_overlay(void) {
    return active_overlay_dir[0] != 0 ? active_overlay_dir : NULL;
}

typedef const HOST_PROGRAM* (*mvc2_patch_bind_fn)(const MVC2_HOST_API* api);
typedef int (*mvc2_patch_abi_fn)(void);

static int is_safe_patch_id(const char* id) {
    size_t i, n;
    if (id == NULL || id[0] == 0) return 0;
    n = strlen(id);
    if (n >= 32) return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)id[i];
        if (!(isalnum(c) || c == '-' || c == '_' || c == '.')) return 0;
    }
    if (strstr(id, "..") != NULL) return 0;
    return 1;
}

static int is_safe_rel_path(const char* rel) {
    size_t i;
    if (rel == NULL || rel[0] == 0 || rel[0] == '/' || rel[0] == '\\') return 0;
    if (strchr(rel, ':') != NULL || strchr(rel, '\\') != NULL) return 0;
    if (strstr(rel, "..") != NULL) return 0;
    for (i = 0; rel[i] != 0; i++) {
        if ((unsigned char)rel[i] < 0x20) return 0;
    }
    return 1;
}

static uint8_t* read_entire_file(const char* path, size_t max_bytes, size_t* out_len) {
    FILE* f;
    long sz;
    uint8_t* buf;
    size_t n;
    f = fopen(path, "rb");
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    sz = ftell(f);
    if (sz < 0 || (size_t)sz > max_bytes || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    buf = (uint8_t*)malloc((size_t)sz + 1u);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    n = sz > 0 ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    if (n != (size_t)sz) {
        free(buf);
        return NULL;
    }
    buf[n] = 0;
    if (out_len != NULL) *out_len = n;
    return buf;
}

static const char* skip_ws(const char* p) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

static int json_parse_str(const char** pp, char* out, size_t cap) {
    const char* p = skip_ws(*pp);
    size_t n = 0;
    if (*p != '"') return 0;
    p++;
    while (*p != 0 && *p != '"') {
        char c = *p++;
        if (c == '\\') {
            if (*p == 0) return 0;
            c = *p++;
            if (c == 'n') c = '\n';
            else if (c == 'r') c = '\r';
            else if (c == 't') c = '\t';
        }
        if (n + 1 >= cap) return 0;
        out[n++] = c;
    }
    if (*p != '"') return 0;
    out[n] = 0;
    *pp = p + 1;
    return 1;
}

static int json_find_key_in_range(const char* start, const char* end, const char* key, const char** val_out) {
    size_t klen = strlen(key);
    const char* p = start;
    while (p < end) {
        if (*p == '"') {
            const char* q = p + 1;
            int depth_ok = 1;
            while (q < end && *q != '"') {
                if (*q == '\\' && q + 1 < end) q += 2;
                else q++;
            }
            if (q >= end) break;
            if (depth_ok && (size_t)(q - (p + 1)) == klen && memcmp(p + 1, key, klen) == 0) {
                const char* c = skip_ws(q + 1);
                if (*c == ':') {
                    *val_out = skip_ws(c + 1);
                    return 1;
                }
            }
            p = q + 1;
        } else if (*p == '[' || *p == '{') {
            /* skip nested structure when searching top-level object */
            if (p != start) {
                char open_ch = *p++;
                char close_ch = open_ch == '[' ? ']' : '}';
                int nest = 1;
                while (p < end && nest > 0) {
                    if (*p == '"') {
                        p++;
                        while (p < end && *p != '"') {
                            if (*p == '\\' && p + 1 < end) p += 2;
                            else p++;
                        }
                        if (p < end) p++;
                    } else {
                        if (*p == open_ch) nest++;
                        else if (*p == close_ch) nest--;
                        p++;
                    }
                }
            } else {
                p++;
            }
        } else {
            p++;
        }
    }
    return 0;
}

static int json_get_string(const char* obj, const char* end, const char* key, char* out, size_t cap) {
    const char* v;
    if (!json_find_key_in_range(obj, end, key, &v)) return 0;
    return json_parse_str(&v, out, cap);
}

static int json_get_u64(const char* obj, const char* end, const char* key, uint64_t* out) {
    const char* v;
    char* ep = NULL;
    unsigned long long val;
    if (!json_find_key_in_range(obj, end, key, &v) || !isdigit((unsigned char)*v)) return 0;
    val = strtoull(v, &ep, 10);
    if (ep == v) return 0;
    *out = (uint64_t)val;
    return 1;
}

static int file_size_exact(const char* path, uint64_t* out_sz) {
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA fad;
    ULARGE_INTEGER u;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return 0;
    if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return 0;
    u.LowPart = fad.nFileSizeLow;
    u.HighPart = fad.nFileSizeHigh;
    *out_sz = (uint64_t)u.QuadPart;
    return 1;
#else
    FILE* f = fopen(path, "rb");
    long sz;
    if (f == NULL) return 0;
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fclose(f);
    if (sz < 0) return 0;
    *out_sz = (uint64_t)sz;
    return 1;
#endif
}

static int count_files_recursive(const char* dir, int* count) {
#ifdef _WIN32
    char pattern[1200];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 1;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            char sub[1200];
            snprintf(sub, sizeof sub, "%s/%s", dir, fd.cFileName);
            if (!count_files_recursive(sub, count)) {
                FindClose(h);
                return 0;
            }
        } else {
            (*count)++;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return 1;
#else
    (void)dir;
    *count = 0;
    return 1;
#endif
}

int patch_dll_verify_dir(const char* patch_dir, const char* expected_patch_id, char* err, size_t err_cap) {
    char sig_path[1200], man_path[1200], dll_path[1200], disc_dir[1200];
    uint8_t* sig = NULL;
    uint8_t* man = NULL;
    size_t sig_len = 0, man_len = 0;
    const char* dev_env = host_env_str("MVC2_DEV_PATCHES");
    int dev_mode = dev_env != NULL && strcmp(dev_env, "1") == 0;
    char man_id[64], dll_name[64], dll_sha_expected[128], dll_sha_actual[65];
    uint64_t dll_size_expected = 0, dll_size_actual = 0;
    uint8_t digest[32];
    const char* man_end;
    const char* arr = NULL;
    int manifested_disc_count = 0, actual_disc_count = 0;

    if (err != NULL && err_cap > 0) err[0] = 0;
    if (patch_dir == NULL || !is_safe_patch_id(expected_patch_id)) {
        if (err) snprintf(err, err_cap, "invalid patch id or dir");
        return 0;
    }

    snprintf(sig_path, sizeof sig_path, "%s/manifest.sig", patch_dir);
    snprintf(man_path, sizeof man_path, "%s/manifest.json", patch_dir);
    snprintf(dll_path, sizeof dll_path, "%s/dc_game.dll", patch_dir);
    snprintf(disc_dir, sizeof disc_dir, "%s/disc", patch_dir);

    sig = read_entire_file(sig_path, 128u, &sig_len);
    if (sig == NULL && dev_mode) {
        if (!file_size_exact(dll_path, &dll_size_actual)) {
            if (err) snprintf(err, err_cap, "missing dc_game.dll in dev mode");
            return 0;
        }
        host_log("patch_dll: DEV MODE unsigned load for %s", expected_patch_id);
        return 1;
    }
    if (sig == NULL || sig_len != 64u) {
        free(sig);
        if (err) snprintf(err, err_cap, "missing or invalid manifest.sig");
        return 0;
    }

    man = read_entire_file(man_path, 262144u, &man_len);
    if (man == NULL) {
        free(sig);
        if (err) snprintf(err, err_cap, "missing manifest.json");
        return 0;
    }

    if (!ed25519_verify(sig, man, man_len, PATCH_RELEASE_PUBKEY)) {
        free(sig);
        free(man);
        if (err) snprintf(err, err_cap, "Ed25519 signature verification failed");
        return 0;
    }
    free(sig);

    man_end = (const char*)man + man_len;
    if (!json_get_string((const char*)man, man_end, "patch_id", man_id, sizeof man_id) ||
        strcmp(man_id, expected_patch_id) != 0) {
        free(man);
        if (err) snprintf(err, err_cap, "manifest patch_id mismatch");
        return 0;
    }
    if (!json_get_string((const char*)man, man_end, "dll_name", dll_name, sizeof dll_name) ||
        strcmp(dll_name, "dc_game.dll") != 0 ||
        !json_get_string((const char*)man, man_end, "dll_sha256", dll_sha_expected, sizeof dll_sha_expected) ||
        !json_get_u64((const char*)man, man_end, "dll_size", &dll_size_expected)) {
        free(man);
        if (err) snprintf(err, err_cap, "manifest missing dll fields");
        return 0;
    }
    if (!file_size_exact(dll_path, &dll_size_actual) || dll_size_actual != dll_size_expected) {
        free(man);
        if (err) snprintf(err, err_cap, "dc_game.dll size mismatch");
        return 0;
    }
    if (!sha256_file(dll_path, digest)) {
        free(man);
        if (err) snprintf(err, err_cap, "failed to hash dc_game.dll");
        return 0;
    }
    sha256_hex(digest, dll_sha_actual);
    if (strcmp(dll_sha_actual, dll_sha_expected) != 0) {
        free(man);
        if (err) snprintf(err, err_cap, "dc_game.dll SHA-256 mismatch");
        return 0;
    }

    if (json_find_key_in_range((const char*)man, man_end, "disc_files", &arr) && *arr == '[') {
        const char* p = arr + 1;
        while (p < man_end) {
            const char* obj_start;
            const char* obj_end;
            int depth;
            char rel[260], exp_sha[128], act_sha[65], fpath[1600];
            uint64_t exp_sz = 0, act_sz = 0;

            p = skip_ws(p);
            if (*p == ']') break;
            if (*p == ',') { p++; continue; }
            if (*p != '{') {
                free(man);
                if (err) snprintf(err, err_cap, "malformed disc_files entry");
                return 0;
            }
            obj_start = p;
            depth = 1;
            p++;
            while (p < man_end && depth > 0) {
                if (*p == '"') {
                    p++;
                    while (p < man_end && *p != '"') {
                        if (*p == '\\' && p + 1 < man_end) p += 2;
                        else p++;
                    }
                    if (p < man_end) p++;
                } else {
                    if (*p == '{') depth++;
                    else if (*p == '}') depth--;
                    p++;
                }
            }
            obj_end = p;
            if (!json_get_string(obj_start, obj_end, "name", rel, sizeof rel) ||
                !json_get_string(obj_start, obj_end, "sha256", exp_sha, sizeof exp_sha) ||
                !json_get_u64(obj_start, obj_end, "size", &exp_sz) ||
                !is_safe_rel_path(rel)) {
                free(man);
                if (err) snprintf(err, err_cap, "invalid disc file metadata in manifest");
                return 0;
            }
            snprintf(fpath, sizeof fpath, "%s/%s", disc_dir, rel);
            if (!file_size_exact(fpath, &act_sz) || act_sz != exp_sz || !sha256_file(fpath, digest)) {
                free(man);
                if (err) snprintf(err, err_cap, "disc overlay file missing or size mismatch: %s", rel);
                return 0;
            }
            sha256_hex(digest, act_sha);
            if (strcmp(act_sha, exp_sha) != 0) {
                free(man);
                if (err) snprintf(err, err_cap, "disc overlay file SHA-256 mismatch: %s", rel);
                return 0;
            }
            manifested_disc_count++;
        }
    }

    if (!count_files_recursive(disc_dir, &actual_disc_count) || actual_disc_count != manifested_disc_count) {
        free(man);
        if (err) snprintf(err, err_cap, "unexpected unmanifested file in disc overlay");
        return 0;
    }

    free(man);
    return 1;
}

static int find_patch_dir(const char* patch_id, char* out, size_t cap) {
#ifdef _WIN32
    char rel[128], candidate[1024], dll_check[1200];
    DWORD attr;
    snprintf(rel, sizeof rel, "patches/%s", patch_id);
    snprintf(candidate, sizeof candidate, "%s", host_config_path(rel));
    snprintf(dll_check, sizeof dll_check, "%s/dc_game.dll", candidate);
    attr = GetFileAttributesA(dll_check);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        snprintf(out, cap, "%s", candidate);
        return 1;
    }
    snprintf(candidate, sizeof candidate, "%s", host_exe_path(rel));
    snprintf(dll_check, sizeof dll_check, "%s/dc_game.dll", candidate);
    attr = GetFileAttributesA(dll_check);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        snprintf(out, cap, "%s", candidate);
        return 1;
    }
#else
    (void)patch_id;
    (void)out;
    (void)cap;
#endif
    return 0;
}

void patch_dll_unload(void) {
#ifdef _WIN32
    if (active_prog != NULL) {
        host_forget_program(&active_prog->span);
        active_prog = NULL;
    }
    if (active_hmod != NULL) {
        host_divzero_disallow_module(active_hmod);
        FreeLibrary(active_hmod);
        active_hmod = NULL;
    }
    active_overlay_dir[0] = 0;
    active_patch_dir[0] = 0;
    dc_gd_set_overlay_dir(NULL);
    snprintf(active_patch_id, sizeof active_patch_id, "%s", MVC2_DEFAULT_PATCH_ID);
    savestate_reset_pools();
#endif
}

#ifdef _WIN32
/* The patch ABI table. A patch is loaded with the table of the host that came after it: `abi` is what its
   mvc2_patch_abi() says (0 with no such export), and a patch that predates a member of one of the three tables the
   bridge hands over (the program, the match table, the training table) has the host's copy of that table end before
   it: the member and every one after it NULL, so no call reads a word the patch never wrote. A row is one step:
   `abi_below` is the first ABI that has the member, `cut` its offset. The next ABI step is the row after the last. */
enum { ABI_TRAINING, ABI_MATCH, ABI_PROGRAM, ABI_KINDS };
#define ABI_SIZES 13        /* the first ABI whose training table has `sizes` */

typedef struct {
    int abi_below;      /* a patch of a lower ABI lacks the member */
    int kind;           /* ABI_*: which struct the row cuts */
    size_t cut;         /* offsetof the first member the patch lacks */
} ABI_ROW;

/* the training table's cuts, as the number of entries before it: a new member of the table is a new row, and the
   pointer count below is what the older patches' tables hold */
_Static_assert(offsetof(MVC2_TRAINING_API, get_settings) == 7 * sizeof(void*), "ABI 3: get_settings");
_Static_assert(offsetof(MVC2_TRAINING_API, get_snapshot) == 9 * sizeof(void*), "ABI 4: get_snapshot");
_Static_assert(offsetof(MVC2_TRAINING_API, set_dummy_bypass) == 10 * sizeof(void*), "ABI 5: set_dummy_bypass");
_Static_assert(offsetof(MVC2_TRAINING_API, set_turbo_bypass) == 14 * sizeof(void*), "ABI 6: set_turbo_bypass");
_Static_assert(offsetof(MVC2_TRAINING_API, menu_page) == 15 * sizeof(void*), "ABI 7: menu_page");
_Static_assert(offsetof(MVC2_TRAINING_API, fight_rules) == 17 * sizeof(void*), "ABI 8: fight_rules");
_Static_assert(offsetof(MVC2_TRAINING_API, menu_native) == 18 * sizeof(void*), "ABI 9: menu_native");
_Static_assert(offsetof(MVC2_TRAINING_API, jukebox) == 19 * sizeof(void*), "ABI 10: jukebox");
_Static_assert(offsetof(MVC2_TRAINING_API, set_saved) == 20 * sizeof(void*), "ABI 11: set_saved");
_Static_assert(offsetof(MVC2_TRAINING_API, reload_char) == 21 * sizeof(void*), "ABI 12: reload_char");
_Static_assert(offsetof(MVC2_TRAINING_API, sizes) == 22 * sizeof(void*), "ABI 13: sizes");
_Static_assert(offsetof(MVC2_TRAINING_API, settings_table) == 23 * sizeof(void*), "ABI 14: settings_table");
_Static_assert(offsetof(MVC2_TRAINING_API, get_punish_info) == 24 * sizeof(void*), "ABI 15: get_punish_info");
/* The match table's seventh entry, check_carry (49d884c2), came with no flag: every patch of ABI 7 or above was built
   after it, every one below before it (or, in ABI 6, either side of it: those lose the check). The word past a
   six-entry table is not a function. A patch of ABI 2 has a training table of 4 to 9 entries and the cut of 7 below
   keeps 7: 14 of its 34 stored builds hand over words that are not functions in entries 4 to 6, and only the
   self-checks call those. */
_Static_assert(offsetof(MVC2_MATCH_API, check_carry) == 6 * sizeof(void*), "ABI 7: check_carry");

/* in order of ABI inside each kind: the first row of a kind that is above the patch's ABI is the cut */
static const ABI_ROW abi_rows[] = {
    { 3, ABI_TRAINING, offsetof(MVC2_TRAINING_API, get_settings) },
    { 4, ABI_TRAINING, offsetof(MVC2_TRAINING_API, get_snapshot) },
    { 5, ABI_TRAINING, offsetof(MVC2_TRAINING_API, set_dummy_bypass) },
    { 6, ABI_TRAINING, offsetof(MVC2_TRAINING_API, set_turbo_bypass) },
    { 7, ABI_TRAINING, offsetof(MVC2_TRAINING_API, menu_page) },
    { 8, ABI_TRAINING, offsetof(MVC2_TRAINING_API, fight_rules) },
    { 9, ABI_TRAINING, offsetof(MVC2_TRAINING_API, menu_native) },
    { 10, ABI_TRAINING, offsetof(MVC2_TRAINING_API, jukebox) },
    { 11, ABI_TRAINING, offsetof(MVC2_TRAINING_API, set_saved) },
    { 12, ABI_TRAINING, offsetof(MVC2_TRAINING_API, reload_char) },
    { 13, ABI_TRAINING, offsetof(MVC2_TRAINING_API, sizes) },
    { 14, ABI_TRAINING, offsetof(MVC2_TRAINING_API, settings_table) },
    { 15, ABI_TRAINING, offsetof(MVC2_TRAINING_API, get_punish_info) },
    { 7, ABI_MATCH, offsetof(MVC2_MATCH_API, check_carry) },
    /* the fight's state (9129d6ed): not an exact cut, since a patch of ABI 8 built after it has the member */
    { 9, ABI_PROGRAM, offsetof(HOST_PROGRAM, fight) },
};

/* the host's copy of a patch's program and the tables it points at, made when a row or the size test cuts something
   (a static: patch_dll_unload runs before the next copy, and the board reads the program pointer on every call) */
static struct {
    HOST_PROGRAM prog;
    MVC2_TRAINING_API training;
    MVC2_MATCH_API match;
} abi_copy;

static void abi_own_program(const HOST_PROGRAM** prog) {
    if (*prog != &abi_copy.prog) {
        abi_copy.prog = **prog;
        *prog = &abi_copy.prog;
    }
}

/* a table of the host's size from the first n bytes of the patch's: the rest zero (n is the patch's own size) */
static void abi_own_training(const HOST_PROGRAM** prog, size_t n) {
    abi_own_program(prog);
    if (abi_copy.prog.training != &abi_copy.training) {
        memset(&abi_copy.training, 0, sizeof abi_copy.training);
        memcpy(&abi_copy.training, abi_copy.prog.training, n < sizeof abi_copy.training ? n : sizeof abi_copy.training);
        abi_copy.prog.training = &abi_copy.training;
    }
}

static void abi_own_match(const HOST_PROGRAM** prog, size_t n) {
    abi_own_program(prog);
    if (abi_copy.prog.match != &abi_copy.match) {
        memset(&abi_copy.match, 0, sizeof abi_copy.match);
        memcpy(&abi_copy.match, abi_copy.prog.match, n < sizeof abi_copy.match ? n : sizeof abi_copy.match);
        abi_copy.prog.match = &abi_copy.match;
    }
}

/* The size of the snapshot a patch's get_snapshot fills: the bytes it writes, found by calling it on a buffer filled
   with 0xA5. Called before any game code runs, it clears its struct and returns 0 (the clearing comes first in every
   version: src/dc/training_api.c, dc_training_get_snapshot). 0 when no byte was cleared. */
static int probe_snapshot_size(const MVC2_TRAINING_API* t) {
    static unsigned char buf[8192];
    int i, last = -1;
    memset(buf, 0xA5, sizeof buf);
    t->get_snapshot((MVC2_TRAINING_SNAPSHOT*)(void*)buf);
    for (i = 0; i < (int)sizeof buf; i++) {
        if (buf[i] == 0) last = i;
    }
    return last + 1;
}

/* The host's program for a patch of this ABI: the patch's own when every table of it is the host's, else the copy
   cut by the rows above. A patch that fills a training snapshot or a dummy-info struct of another size than the host
   reads (three changes of the snapshot kept their ABI) shows no displays and has no dummy: its get_snapshot and
   get_dummy_info are NULL in the copy, and every user of them tests that. */
static const HOST_PROGRAM* patch_program_for_abi(const HOST_PROGRAM* prog, int abi, const char* patch_id) {
    int taken[ABI_KINDS] = { 0, 0, 0 };
    size_t i;
    if (abi < 2) {
        /* no bridge before ABI 2: the program has only main, reloc, span and the match table */
        memset(&abi_copy.prog, 0, sizeof abi_copy.prog);
        abi_copy.prog.main = prog->main;
        abi_copy.prog.reloc = prog->reloc;
        abi_copy.prog.span = prog->span;
        abi_copy.prog.match = prog->match;
        prog = &abi_copy.prog;
    }
    for (i = 0; i < sizeof abi_rows / sizeof abi_rows[0]; i++) {
        const ABI_ROW* r = &abi_rows[i];
        if (abi >= r->abi_below || taken[r->kind]) {
            continue;
        }
        taken[r->kind] = 1;
        if (r->kind == ABI_TRAINING && prog->training != NULL) {
            abi_own_training(&prog, r->cut);
        } else if (r->kind == ABI_MATCH && prog->match != NULL) {
            abi_own_match(&prog, r->cut);
        } else if (r->kind == ABI_PROGRAM) {
            abi_own_program(&prog);
            abi_copy.prog.fight = NULL;
        }
    }
    if (abi > MVC2_PATCH_ABI) {
        host_log("patch_dll: %s is patch ABI %d, newer than the exe's %d: the host reads the entries it knows", patch_id,
                 abi, MVC2_PATCH_ABI);
    }
    if (prog->training != NULL && prog->training->get_snapshot != NULL) {
        int snapshot_size, dummy_size = (int)sizeof(MVC2_TR_DUMMY_INFO);
        const char* how = "measured";
        if (abi >= ABI_SIZES && prog->training->sizes != NULL) {
            /* from ABI 13 the patch says it (the contract) */
            snapshot_size = 0;
            dummy_size = 0;
            prog->training->sizes(&snapshot_size, &dummy_size);
            how = "reported";
        } else {
            /* a patch before it is measured: the one rule for the 226 stored builds without the entry */
            snapshot_size = probe_snapshot_size(prog->training);
        }
        if (snapshot_size != (int)sizeof(MVC2_TRAINING_SNAPSHOT) || dummy_size != (int)sizeof(MVC2_TR_DUMMY_INFO)) {
            host_log("patch_dll: %s fills a %d-byte training snapshot and a %d-byte dummy info (%s), the host reads %d "
                     "and %d: no training displays and no dummy", patch_id, snapshot_size, dummy_size, how,
                     (int)sizeof(MVC2_TRAINING_SNAPSHOT), (int)sizeof(MVC2_TR_DUMMY_INFO));
            abi_own_training(&prog, sizeof(MVC2_TRAINING_API));
            abi_copy.training.get_snapshot = NULL;
            abi_copy.training.get_dummy_info = NULL;
        }
    }
    return prog;
}
#endif

int patch_dll_activate(const char* patch_id) {
#ifdef _WIN32
    char patch_dir[1024], dll_path[1200], disc_path[1200], err[256];
    HMODULE hm;
    mvc2_patch_bind_fn bind_fn;
    const HOST_PROGRAM* prog;
    DWORD attr;

    if (!is_safe_patch_id(patch_id)) {
        host_log("patch_dll: rejected unsafe patch_id");
        return 0;
    }
    if (active_hmod != NULL && strcmp(active_patch_id, patch_id) == 0) {
        patch_dll_apply_overlay();
        return 1;
    }
    if (!find_patch_dir(patch_id, patch_dir, sizeof patch_dir)) {
        host_log("patch_dll: patch %s not found locally", patch_id);
        return 0;
    }
    if (!patch_dll_verify_dir(patch_dir, patch_id, err, sizeof err)) {
        host_log("patch_dll: REJECTED %s before LoadLibraryA: %s", patch_id, err);
        return 0;
    }

    if (board_program() != NULL) {
        host_restart();
    }
    patch_dll_unload();

    snprintf(dll_path, sizeof dll_path, "%s/dc_game.dll", patch_dir);
    hm = LoadLibraryA(dll_path);
    if (hm == NULL) {
        host_log("patch_dll: LoadLibraryA(%s) failed (%lu)", dll_path, (unsigned long)GetLastError());
        return 0;
    }
    host_divzero_allow_module(hm);
    bind_fn = (mvc2_patch_bind_fn)(void*)GetProcAddress(hm, "mvc2_patch_bind");
    if (bind_fn == NULL) {
        host_log("patch_dll: mvc2_patch_bind missing in %s", dll_path);
        host_divzero_disallow_module(hm);
        FreeLibrary(hm);
        return 0;
    }
    prog = bind_fn(host_get_patch_api());
    if (prog == NULL) {
        host_log("patch_dll: host API bind rejected by %s", dll_path);
        host_divzero_disallow_module(hm);
        FreeLibrary(hm);
        return 0;
    }
    {
        mvc2_patch_abi_fn abi_fn = (mvc2_patch_abi_fn)(void*)GetProcAddress(hm, "mvc2_patch_abi");
        int abi = abi_fn != NULL ? abi_fn() : 0;
        prog = patch_program_for_abi(prog, abi, patch_id);
    }
    active_hmod = hm;
    active_prog = prog;
    snprintf(active_patch_id, sizeof active_patch_id, "%s", patch_id);
    snprintf(disc_path, sizeof disc_path, "%s/disc", patch_dir);
    attr = GetFileAttributesA(disc_path);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        snprintf(active_overlay_dir, sizeof active_overlay_dir, "%s", disc_path);
    } else {
        active_overlay_dir[0] = 0;
    }
    dc_gd_set_overlay_dir(current_overlay());
    snprintf(active_patch_dir, sizeof active_patch_dir, "%s", patch_dir);
    savestate_reset_pools();
    host_log("patch_dll: activated %s (%s)", active_patch_id, dll_path);
    return 1;
#else
    (void)patch_id;
    return 0;
#endif
}

const char* patch_dll_default_id(void) {
    return MVC2_DEFAULT_PATCH_ID;
}

const char* patch_dll_active_id(void) {
    return active_patch_id;
}

/* the active patch DLL's place in memory, 0 and 0 when the program is the executable's: the words of the game's state
   that point into it are marks alone, as those into the executable are (naomi_state.c) */
void patch_dll_image(uintptr_t* lo, uintptr_t* hi) {
    *lo = *hi = 0;
#ifdef _WIN32
    if (active_hmod != NULL) {
        const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)active_hmod;
        const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)((uintptr_t)active_hmod + (uintptr_t)dos->e_lfanew);
        *lo = (uintptr_t)active_hmod;
        *hi = *lo + nt->OptionalHeader.SizeOfImage;
    }
#endif
}

const char* patch_dll_overlay_dir(void) {
    return active_overlay_dir;
}

const HOST_PROGRAM* patch_dll_program(const HOST_PROGRAM* builtin_dc) {
    return active_prog != NULL ? active_prog : builtin_dc;
}

void patch_dll_apply_overlay(void) {
    dc_gd_set_overlay_dir(current_overlay());
}

#ifdef _WIN32
static void remove_dir_recursive(const char* dir) {
    char pattern[1200];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char sub[1200];
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        snprintf(sub, sizeof sub, "%s/%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            remove_dir_recursive(sub);
        } else {
            DeleteFileA(sub);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    RemoveDirectoryA(dir);
}

static int flip_one_byte_at(const char* path, long offset) {
    FILE* f = fopen(path, "r+b");
    int c;
    if (f == NULL) return 0;
    if (fseek(f, offset, SEEK_SET) != 0 || (c = fgetc(f)) == EOF) {
        fclose(f);
        return 0;
    }
    if (fseek(f, offset, SEEK_SET) != 0 || fputc(c ^ 0x5Au, f) == EOF) {
        fclose(f);
        return 0;
    }
    fclose(f);
    return 1;
}
#endif

int patch_dll_run_self_test(void) {
#ifdef _WIN32
    char def_dir[1024], tmp_dir[1024], src[1200], dst[1200], err[256];
    int f;

    if (!ed25519_self_test()) {
        host_log("PATCH_CHECK FAIL: RFC 8032 Ed25519 self-test failed");
        return 1;
    }
    if (!find_patch_dir(MVC2_DEFAULT_PATCH_ID, def_dir, sizeof def_dir)) {
        host_log("PATCH_CHECK FAIL: default patch %s not found in build-dist/patches", MVC2_DEFAULT_PATCH_ID);
        return 1;
    }
    if (!patch_dll_verify_dir(def_dir, MVC2_DEFAULT_PATCH_ID, err, sizeof err)) {
        host_log("PATCH_CHECK FAIL: default signed manifest rejected: %s", err);
        return 1;
    }

    snprintf(tmp_dir, sizeof tmp_dir, "%s", host_exe_path("patches/_tmp_tamper_test"));
    remove_dir_recursive(tmp_dir);
    CreateDirectoryA(tmp_dir, NULL);

    snprintf(src, sizeof src, "%s/dc_game.dll", def_dir);
    snprintf(dst, sizeof dst, "%s/dc_game.dll", tmp_dir);
    if (!CopyFileA(src, dst, FALSE)) {
        host_log("PATCH_CHECK FAIL: CopyFileA dll failed");
        return 1;
    }
    snprintf(src, sizeof src, "%s/manifest.json", def_dir);
    snprintf(dst, sizeof dst, "%s/manifest.json", tmp_dir);
    if (!CopyFileA(src, dst, FALSE)) {
        host_log("PATCH_CHECK FAIL: CopyFileA manifest.json failed");
        return 1;
    }
    snprintf(src, sizeof src, "%s/manifest.sig", def_dir);
    snprintf(dst, sizeof dst, "%s/manifest.sig", tmp_dir);
    if (!CopyFileA(src, dst, FALSE)) {
        host_log("PATCH_CHECK FAIL: CopyFileA manifest.sig failed");
        return 1;
    }

    if (!patch_dll_verify_dir(tmp_dir, MVC2_DEFAULT_PATCH_ID, err, sizeof err)) {
        host_log("PATCH_CHECK FAIL: copied clean patch dir failed verify: %s", err);
        remove_dir_recursive(tmp_dir);
        return 1;
    }

    /* Tamper 1 byte in dc_game.dll -> must reject before LoadLibraryA */
    snprintf(dst, sizeof dst, "%s/dc_game.dll", tmp_dir);
    if (!flip_one_byte_at(dst, 64) || patch_dll_verify_dir(tmp_dir, MVC2_DEFAULT_PATCH_ID, err, sizeof err)) {
        host_log("PATCH_CHECK FAIL: tampered dc_game.dll was NOT rejected");
        remove_dir_recursive(tmp_dir);
        return 1;
    }
    flip_one_byte_at(dst, 64);

    /* Tamper 1 byte in manifest.json -> must reject Ed25519 */
    snprintf(dst, sizeof dst, "%s/manifest.json", tmp_dir);
    if (!flip_one_byte_at(dst, 4) || patch_dll_verify_dir(tmp_dir, MVC2_DEFAULT_PATCH_ID, err, sizeof err)) {
        host_log("PATCH_CHECK FAIL: tampered manifest.json was NOT rejected");
        remove_dir_recursive(tmp_dir);
        return 1;
    }
    flip_one_byte_at(dst, 4);

    /* Tamper 1 byte in manifest.sig -> must reject Ed25519 */
    snprintf(dst, sizeof dst, "%s/manifest.sig", tmp_dir);
    if (!flip_one_byte_at(dst, 0) || patch_dll_verify_dir(tmp_dir, MVC2_DEFAULT_PATCH_ID, err, sizeof err)) {
        host_log("PATCH_CHECK FAIL: tampered manifest.sig was NOT rejected");
        remove_dir_recursive(tmp_dir);
        return 1;
    }
    remove_dir_recursive(tmp_dir);

    /* Activate signed default dc_game.dll and advance 120 frames */
    if (!patch_dll_activate(MVC2_DEFAULT_PATCH_ID)) {
        host_log("PATCH_CHECK FAIL: patch_dll_activate(%s) failed", MVC2_DEFAULT_PATCH_ID);
        return 1;
    }
    host_restart();
    if (!start_game()) {
        host_log("PATCH_CHECK FAIL: start_game() with dc_game.dll failed");
        return 1;
    }
    rd_discard = 1;
    for (f = 0; f < 120; f++) {
        HOST_INPUT in;
        memset(&in, 0, sizeof in);
        host_set_input(&in);
        naomi_run_frame();
        sdl_audio_step_silent();
    }
    host_log("PATCH_CHECK PASS patch_id=%s ed25519=ok tamper_reject=3/3 frames=120", MVC2_DEFAULT_PATCH_ID);
    return 0;
#else
    return ed25519_self_test() ? 0 : 1;
#endif
}
