/*
 * savestate.h  Deterministic page-COW savestate snapshots and hashing for GGPO rollback & replays
 */

#ifndef SAVESTATE_H
#define SAVESTATE_H

#include <stddef.h>
#include <stdint.h>

typedef struct SAVESTATE SAVESTATE;

typedef struct SAVESTATE_HASHES {
    uint64_t total;
    uint64_t ram;
    uint64_t data;
    uint64_t bss;
    uint64_t coro;
    uint64_t board;
    uint64_t nl;
    uint64_t tex;
    uint64_t rd;
    uint64_t dc;
    uint64_t snd;
    uint64_t snd_aica;
    uint64_t snd_arm7;
    uint64_t snd_nl;
    uint64_t snd_s3l;
    uint64_t aica_ram;
} SAVESTATE_HASHES;

SAVESTATE* savestate_alloc(void);
void savestate_free(SAVESTATE* s);
int savestate_save(SAVESTATE* s);
int savestate_load(const SAVESTATE* s);
uint64_t savestate_hash(void);
/* The game's own state only: the emulated RAM and the game program's .data and .bss (the port's library handles in
   them skipped). Recordings check this: it is the same in a drawn live run and a headless re-simulation, and on any
   build of the exe. The renderer, sound and the game coroutine's stack (which holds the port's frames) are not in
   it; netplay's peer checks keep the full savestate_hash. */
uint64_t savestate_game_hash(void);
uint64_t savestate_game_hash_of(const SAVESTATE_HASHES* d);
uint64_t savestate_fast_checksum(const SAVESTATE* s);
/* the checksum's parts, in order: ram, data, bss, aica ram, coro, board, nl rng, nlproj, nl_am, nl_work, nl_sys,
   nl_sprite, nl_strip, nl_xmtr, nl_obj, rd, nl_tex, dc_gd, dc_shinobi, dc_vmu, dc_adx, aica, arm7, snd_nl, s3l, the
   data and bss sizes */
#define SAVESTATE_PARTS 27
void savestate_checksum_parts(const SAVESTATE* s, uint64_t vec[SAVESTATE_PARTS]);
void savestate_hash_detail(SAVESTATE_HASHES* out);
/* a diagnostic: logs the parts and the words two snapshots differ in (STATE_DIFF lines), at most most words */
void savestate_diff_log(const SAVESTATE* a, const SAVESTATE* b, const char* tag, int most);
void savestate_reset_pools(void);
size_t savestate_pool_bytes(void);

int savestate_run_self_test(void);

#endif
