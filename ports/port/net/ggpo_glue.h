/*
 * ggpo_glue.h  Pure C bridge between pond3r/ggpo, COW savestates, audio crossfade & .mvc2r recording
 */

#ifndef GGPO_GLUE_H
#define GGPO_GLUE_H

#include <stddef.h>
#include <stdint.h>

typedef struct GGPO_GLUE_STATUS {
    int      active;
    int      synchronized;
    int      mode;             /* 0=none, 1=synctest, 2=p2p, 3=spectate */
    int      local_side;       /* 1 or 2 */
    int      ping_ms;
    int      frame_delay;
    int      rollback_frames;
    int      total_rollbacks;
    int      frames_run;
    int      confirmed_frames;
    int      desync_count;
    int      using_relay;
    int      disconnected;
} GGPO_GLUE_STATUS;

/* How a netplay session is recorded and named. Set with ggpo_glue_set_opts before the start; the start takes it and
   clears it. With none set (the command line's --p2p), a session records only with --record, as it always did. */
typedef struct GGPO_GLUE_OPTS {
    int      record;            /* a replay is kept */
    char     record_path[600];  /* "" files it in the replays folder; else this file (not filed) */
    int      from_ui;           /* started from the netplay screen: a disconnect or QUIT returns there */
    int      is_ranked;
    char     local_id[16];      /* the signed-in player's ID and name, "" when not signed in */
    char     local_name[32];
    char     id[2][16];         /* the server's IDs, names and ratings by side, "" when it gave none */
    char     name[2][32];
    uint16_t rating[2];
    int      bot;               /* a test: a scripted player plays whole matches (--net-bot) */
} GGPO_GLUE_OPTS;

void ggpo_glue_opts_default(GGPO_GLUE_OPTS* o);     /* recording on, nothing else set */
void ggpo_glue_set_opts(const GGPO_GLUE_OPTS* o);

int  ggpo_glue_init_from_cli(void);
int  ggpo_glue_start_synctest(int check_distance, const char* record_path, uint32_t seed);
/* a test: matches played by the bot in one process (a synctest session per match), recorded as a netplay series is */
int  ggpo_glue_start_synctest_series(int check_distance, const GGPO_GLUE_OPTS* o, uint32_t seed);
int  ggpo_glue_start_p2p(int side, uint16_t local_port, const char* peer_addr,
                         const char* relay_addr, uint32_t relay_token, int force_relay,
                         int frame_delay, uint32_t match_seed, const char* patch_id,
                         const char* record_path);
int  ggpo_glue_start_spectate(uint16_t local_port, const char* host_addr, uint32_t match_seed,
                              const char* patch_id, const char* record_path);
void ggpo_glue_stop(void);

/* the series of matches: the seed of match n, the replays saved so far (paths), whether the series ended on its own,
   and, for a series from the netplay screen that ended (QUIT, a disconnect), the message to show there once */
uint32_t ggpo_glue_match_seed(uint32_t session_seed, int n);
int  ggpo_glue_series_saved_count(void);
int  ggpo_glue_series_saved(int n, char* path, size_t cap);
int  ggpo_glue_series_over(void);
int  ggpo_glue_take_menu_return(char* msg, size_t cap);

int  net_match_check_cli(void);       /* --netplay-match-check (net_match_check.c) */

int  ggpo_glue_is_active(void);
int  ggpo_glue_is_synchronized(void);
int  ggpo_glue_step_frame(uint32_t local_p1_jvs, uint32_t local_p2_jvs);
void ggpo_glue_finish_and_log(void);
int  ggpo_glue_exit_code(void);
void ggpo_glue_get_status(GGPO_GLUE_STATUS* out);

#endif
