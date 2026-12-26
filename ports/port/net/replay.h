/*
 * replay.h  .mvc2r v1 binary replay recording, 120f keyframe scrubbing, and Replay Takeover
 */

#ifndef REPLAY_H
#define REPLAY_H

#include <stddef.h>
#include <stdint.h>
#include "mvc2_match_api.h"

#define MVC2R_START_CHAR_SELECT 0u
#define MVC2R_START_FIGHT       1u
#define REPLAY_CHECKSUM_INTERVAL 60u
#define REPLAY_KEYFRAME_INTERVAL 20u

typedef struct MVC2R_TEAM_SLOT {
    uint8_t char_id;
    uint8_t assist_type;
    uint8_t color;
    uint8_t reserved;
} MVC2R_TEAM_SLOT;

typedef struct MVC2R_HEADER {
    char magic[6];
    char patch_id[32];
    uint32_t match_seed;
    int64_t timestamp_utc;
    uint32_t duration_frames;
    int8_t winner_side;
    uint8_t is_ranked;
    uint8_t start_mode;
    uint8_t stage_no;
    char p1_id[16];
    char p2_id[16];
    char p1_name[32];
    char p2_name[32];
    uint16_t p1_rating;
    uint16_t p2_rating;
    MVC2R_TEAM_SLOT teams[2][3];
    uint8_t rules[16];
    uint32_t checksum_interval;
    uint32_t checksum_count;
    uint32_t payload_bytes;
    uint32_t played_at_utc;     /* the wall clock when recording began (bytes 210-213); 0 in older files */
} MVC2R_HEADER;

/* how a match ended when it was not cleanly (rules[0] of the header; the other rules bytes are 0): early, with no
   winner (a disconnect, a quit mid-fight, the program closing) or desynced (the peers' checks differed) */
#define MVC2R_RULES_END_FLAGS 0
#define MVC2R_END_EARLY       1u
#define MVC2R_END_DESYNC      2u

/* chapters, written after the checksums as an optional tagged section that older readers skip */
#define MVC2R_CH_MATCH 1u       /* a fight began */
#define MVC2R_CH_KO    2u       /* a character was KO'd: side, slot, char_id */

typedef struct MVC2R_CHAPTER {
    uint32_t frame;             /* the position after this many frames */
    uint8_t kind;
    uint8_t side;
    uint8_t slot;
    uint8_t char_id;
} MVC2R_CHAPTER;

#define MVC2R_CARRY_MAX 128u     /* MVC2_CARRY_MAX */

typedef struct MVC2R_FILE {
    MVC2R_HEADER hdr;
    uint8_t carry[MVC2R_CARRY_MAX];     /* the game's carried state, given back after the canonical start ("MVC2RCS1") */
    uint32_t carry_len;                 /* 0: none (training, and netplay's first match before v4) */
    uint32_t* frames;       /* packed (p1_u16 | ((uint32_t)p2_u16 << 16)) per frame */
    uint32_t frame_cap;
    uint64_t* checksums;    /* savestate_game_hash() every checksum_interval frames */
    uint32_t checksum_cap;
    MVC2R_CHAPTER* chapters;
    uint32_t chapter_count, chapter_cap;
} MVC2R_FILE;

typedef struct REPLAY_STATUS {
    int active;
    uint32_t cur_frame;
    uint32_t duration_frames;
    uint32_t start_frame;   /* the first match's fight: what is shown starts here, the select before it is not */
    int paused;
    int takeover_slot;      /* -1 = none, 0 = P1, 1 = P2 */
    int32_t bookmark_frame; /* -1 = none */
    int32_t takeover_mark_frame;
    uint32_t checksum_mismatches;
    double last_seek_ms;
    char patch_id[32];
    char p1_name[32];
    char p2_name[32];
} REPLAY_STATUS;

void mvc2r_init(MVC2R_FILE* r);
void mvc2r_free(MVC2R_FILE* r);
int  mvc2r_push_frame(MVC2R_FILE* r, uint16_t p1, uint16_t p2, const uint64_t* opt_checksum);
int  mvc2r_encode_payload(const uint32_t* frames, uint32_t count, uint8_t** out_buf, uint32_t* out_len);
int  mvc2r_decode_payload(const uint8_t* buf, uint32_t len, uint32_t expected_frames, uint32_t** out_frames);
int  mvc2r_save(const MVC2R_FILE* r, const char* path);
int  mvc2r_load(MVC2R_FILE* r, const char* path);
/* the header, the carry and the chapters only: the inputs and checksums are skipped (frames and checksums NULL) */
int  mvc2r_load_info(MVC2R_FILE* r, const char* path);
int  mvc2r_compare_inputs(const MVC2R_FILE* a, const MVC2R_FILE* b);
/* the frame the first match's fight begins (its chapter), or 0 for a file without one: the select and loading before
   it are a lead-in that playback runs but does not show */
uint32_t mvc2r_fight_start(const MVC2R_FILE* r);

/* Active recording helper */
int  replay_rec_begin(const char* out_path, const char* patch_id, uint32_t match_seed, int64_t timestamp_utc,
                      uint8_t start_mode, uint8_t is_ranked, const char* p1_id, const char* p2_id,
                      const char* p1_name, const char* p2_name, uint16_t p1_rating, uint16_t p2_rating);
int  replay_rec_is_active(void);
void replay_rec_push_frame(uint16_t p1, uint16_t p2, uint64_t state_hash);
void replay_rec_poll_match_info(void);
/* the live game after `frame` frames: marks the fight's start and each KO. Under rollback the live state can be a
   prediction, so a KO that a rollback undoes is taken back, and one that moves is moved. */
void replay_rec_note_live(uint32_t frame);
/* netplay, per simulated frame (forward or re-simulated; info is the game's state after it), and a rollback to a frame:
   see replay.c */
void replay_rec_note_info(uint32_t frame, const MVC2_MATCH_INFO* info);
void replay_rec_rewind(uint32_t frame);

int  replay_rec_finish_and_save(void);
void replay_rec_discard(void);          /* stops recording and keeps nothing */
uint32_t replay_rec_frames(void);       /* the frames recorded so far */
/* cuts the recording to its first `frames` frames and the checks of those (netplay: the match ended at that frame, the
   confirmed inputs went a few frames past it) */
void replay_rec_truncate(uint32_t frames);
/* the end flags for the file (MVC2R_END_*); EARLY also means no winner */
void replay_rec_set_end_flags(uint8_t flags);
void replay_rec_set_players(const char* p1_id, const char* p2_id, const char* p1_name, const char* p2_name);

/* Playback, Scrubbing & Replay Takeover session */
int  replay_session_open(const char* path);
void replay_session_close(void);
int  replay_session_is_active(void);
int  replay_session_seek(uint32_t target_frame, double* out_ms);       /* any frame (tests) */
int  replay_session_seek_shown(uint32_t target_frame);                  /* the player's: stops at the fight */
int  replay_session_step_frame(uint16_t live_p1, uint16_t live_p2);
void replay_session_toggle_pause(void);
void replay_session_step_once(void);
void replay_session_set_bookmark(int32_t frame);
int  replay_session_enter_takeover(int slot);
int  replay_session_reset_takeover(void);
void replay_session_exit_takeover(void);
void replay_session_get_status(REPLAY_STATUS* out);

/* Sets: consecutive matches of the same two players with less than REPLAY_SET_GAP_SECONDS between one's end and
   the next one's start. A replay is one match; a set is only this grouping. */
#define REPLAY_SET_GAP_SECONDS (30u * 60u)

typedef struct REPLAY_SET_ITEM {
    uint32_t played_at_utc;     /* 0: unknown, never grouped */
    uint32_t duration_frames;
    const char* p1_id;
    const char* p2_id;
} REPLAY_SET_ITEM;

/* b goes on a's set: the same two players (in either side), both dated, and b began no earlier than a and less than
   REPLAY_SET_GAP_SECONDS after a ended. The one rule for the replay list and for the set folders (replay_store.c) */
int  replay_set_continues(const REPLAY_SET_ITEM* a, const REPLAY_SET_ITEM* b);
/* items must be sorted by played_at_utc; out_set[i] gets 1, 2, ... for the set of item i, or 0 for an undated one */
void replay_group_sets(const REPLAY_SET_ITEM* items, int count, int* out_set);
int  replay_run_sets_check_cli(void);
int  replay_run_chapter_check_cli(void);

/* CLI / automated verification runners (return process exit code 0 on success) */
int  replay_boot_canonical_match(const char* patch_id, uint32_t seed, int64_t timestamp_utc, uint8_t start_mode);
/* the same boot in two halves: up to the game being ready (a snapshot taken here starts later matches without a
   boot), then the match's start from that state */
int  replay_boot_canonical_ready(const char* patch_id, int64_t timestamp_utc);
int  replay_canonical_start(uint32_t seed, uint8_t start_mode);
/* a normal start (memory card, clock, unlocks) run unseen to the mode menu, after a recorded local session */
int  replay_boot_normal_menu(void);
/* the carried state (mvc2_match_api.h): from the running game, and into it right after the canonical start */
uint32_t replay_carry_get(uint8_t* out, uint32_t cap);
int replay_carry_apply(const uint8_t* in, uint32_t len);       /* 0: refused whole, nothing written (see replay_carry_check) */
int replay_carry_check(const uint8_t* in, uint32_t len);       /* 1 when the game can have every value in it (or there is nothing to apply) */
void replay_rec_set_carry(const uint8_t* in, uint32_t len);     /* the recording's, kept in its file */
void replay_scripted_match_inputs(int frame, uint16_t* out_p1, uint16_t* out_p2);
int  replay_run_record_cli(const char* out_path, int frames, uint32_t seed);
int  replay_run_verify_cli(const char* path);
int  replay_run_takeover_test_cli(const char* path);

#endif
