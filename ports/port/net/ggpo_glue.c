/*
 * ggpo_glue.c  Pure C bridge wiring pond3r/ggpo to deterministic Dreamcast savestates,
 *              rollback audio crossfade, smooth clock micro-pacing, and .mvc2r recording.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#endif

#include <time.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include "ggponet.h"
#include "ggpo_glue.h"
#include "net_transport.h"
#include "replay.h"
#include "replay_store.h"
#include "vs_names.h"
#include "utf8.h"
#include "match_rec.h"
#include "match_bot.h"
#include "select_choice.h"
#include "savestate.h"
#include "patch_dll.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "naomi_input.h"
#ifdef MVC2_NETPLAY
#include "net_play.h"
#endif

#define POOL_SLOTS 32
#define HASH_RING  64

extern int rd_discard;
extern void naomi_run_frame(void);
extern void sdl_audio_frame(void);
extern void sdl_audio_step_silent(void);
extern void sdl_audio_notify_rollback(void);
extern void pace_set_rate_scale(double scale);

/* what a peer says at a match's end (the barrier between matches, see barrier_step) */
typedef struct NS_READY {
    uint32_t match_no;
    uint32_t end_frame;         /* the frame count at which the match ended */
    uint64_t hash;              /* the game's hash then */
    uint8_t  kind;              /* MATCH_END_SELECT or MATCH_END_LEFT */
    uint8_t  ack;               /* "I have yours" */
    uint8_t  carry_len;
    uint8_t  carry[MVC2R_CARRY_MAX];
    char     id[16];            /* this player's ID and name */
    char     name[32];
} NS_READY;

#define SEEN_RING 256       /* frames of "a fight has been seen", for the rollbacks' depth */

enum {
    GG_MODE_NONE = 0,
    GG_MODE_SYNCTEST = 1,
    GG_MODE_P2P = 2,
    GG_MODE_SPECTATE = 3
};

static struct {
    int active;
    int synchronized;
    int disconnected;
    int mode;
    int local_side;
    int check_distance;
    int scripted_inputs;
    int target_frames;
    uint32_t match_seed;

    GGPOSession* session;
    GGPOPlayerHandle players[2];

    SAVESTATE* pool[POOL_SLOTS];
    uint8_t slot_used[POOL_SLOTS];
    int slot_frame[POOL_SLOTS];     /* the frame count each saved state was taken at, for the chapters' rewind */

    /* Ring indexed by frame & (HASH_RING - 1) storing 64-bit savestate_hash at multiples of 60 */
    uint32_t h_frame[HASH_RING];
    uint64_t h_val[HASH_RING];
    uint64_t h_game[HASH_RING];     /* savestate_game_hash of the same frame: what a replay records */
    SAVESTATE_HASHES h_detail[HASH_RING];

    /* Peer checksum ring awaiting comparison (in case packet arrives out-of-order/before confirm) */
    uint32_t peer_cs_frame[HASH_RING];
    uint64_t peer_cs_val[HASH_RING];
    uint8_t  peer_cs_valid[HASH_RING];
    uint64_t local_cs_val[HASH_RING];
    uint32_t local_cs_frame[HASH_RING];
    uint8_t  local_cs_valid[HASH_RING];

    int sim_frame;        /* logical GGPO frame during forward + rollback resim */
    int forward_frames;   /* confirmed/local forward steps */
    int confirmed_frames;
    int rollbacks;
    int current_rb_depth;
    int in_rollback_sim;
    int desyncs;
    uint32_t cs_sent;
    uint32_t cs_verified;
    int rec_enabled;

    /* one match per session (ns.tracked): where its end is */
    int track;
    uint8_t seen[SEEN_RING];    /* by frame count: a fight has been seen up to it */
    int fought;
    int cand_frame;             /* the earliest frame count at which the match is over in the current timeline, -1 none */
    int cand_kind;
    uint8_t cand_carry[MVC2R_CARRY_MAX];
    uint32_t cand_carry_len;
    uint64_t cand_hash;
    int barrier;                /* the end is final: the game waits for the other side's READY */
    uint32_t barrier_ms, ready_ms, reply_ms;
    int got_ready;
    NS_READY peer_ready;
    MATCH_BOT bot;

    int pace_ticks_left;
    double pace_delta;
    uint32_t init_start_ms;
    uint32_t last_idle_pace_ms;
} gg;

static int last_exit_code = 0;
static uint32_t gg_now_ms(void);

/* ---- the netplay session's options, names and files ---- */

enum { CTRL_HELLO = 1, CTRL_READY = 2, CTRL_LAYOUT = 3 };

static GGPO_GLUE_OPTS pend_opts;
static int pend_opts_set;

static struct {
    int tracked;                    /* started with options: one session and one replay per match, real names */
    GGPO_GLUE_OPTS o;
    int explicit_path;              /* the replays go to o.record_path (and _m<n>) and are not filed */
    int mode;                       /* GG_MODE_P2P or GG_MODE_SYNCTEST */
    int side;
    uint16_t local_port;
    uint32_t peer_ip_be;
    uint16_t peer_port_be;
    int delay;
    int check_distance;
    char patch[32];
    uint32_t session_seed;
    uint32_t cur_seed;
    int match_no;                   /* matches of the series count from 0 */
    MATCH_KIT kit;                  /* the canonical boot's state, kept for each match's start */
    uint8_t carry[MVC2R_CARRY_MAX]; /* the carried state this match started with */
    uint32_t carry_len;
    int bot;
    int ended;                      /* the series is over (QUIT, a disconnect); the command line's run then ends */
    char peer_id[16], peer_name[32];
    int have_peer;                  /* the other side's HELLO has come */
    /* how each side's cursor moves over the select (select_choice.h), told once, before match 0's first frame */
    int layout, peer_layout;        /* this side's; the other's, -1 until it has come */
    int agreed;                     /* both are in the game's state (agree) */
    int peer_has_layout;            /* the other side has said it has this one's */
    uint32_t agree_ms, layout_ms, layout_reply_ms;
    char sent_id[16], sent_name[32];
    uint32_t hello_ms;
    uint8_t last_ready[NET_CTRL_MAX];   /* what this side said at the last match's end, for a peer that missed it */
    int last_ready_len;
    int peer_has_mine;
    int lingering;                  /* the series is over; the last READY is repeated until the other side's acknowledgement */
    uint32_t linger_ms, linger_sent_ms;
    char linger_why[96];
    char stamp[40];                 /* when the series began: the replay files' names */
    /* totals of the sessions that are closed, for the log */
    int acc_frames, acc_rollbacks, acc_desyncs;
    uint32_t acc_cs_sent, acc_cs_verified;
} ns;

/* a series that ends on its own (QUIT, a disconnect) from the netplay screen leaves the game to come back to it: the
   caller (main_sdl.c) starts the game normally and opens the screen */
static int pending_menu;
static char pending_menu_msg[96];

#define SAVED_MAX 8
static char saved_paths[SAVED_MAX][640];
static int saved_count;

void ggpo_glue_opts_default(GGPO_GLUE_OPTS* o) {
    memset(o, 0, sizeof *o);
    o->record = 1;
    o->rating[0] = o->rating[1] = 1500;
}

void ggpo_glue_set_opts(const GGPO_GLUE_OPTS* o) {
    if (o == NULL) {
        pend_opts_set = 0;
        return;
    }
    pend_opts = *o;
    pend_opts_set = 1;
}

static int my_idx(void) {
    return ns.side == 1 ? 0 : 1;
}

/* this player's ID and name: the signed-in profile's, else what was typed in the name box (the one of the side they
   play, or the other's if only that was used), else none */
static void ident_local(char id[16], char name[32]) {
    int me = my_idx();
    id[0] = 0;
    name[0] = 0;
    if (ns.o.local_id[0]) {
        snprintf(id, 16, "%s", ns.o.local_id);
        utf8_copy(name, 32, ns.o.local_name[0] ? ns.o.local_name : ns.o.local_id);
    } else if (vs_names_kept(me)) {
        vs_names_for_replay(me, id, 16, name, 32);
    } else if (vs_names_kept(1 - me)) {
        vs_names_for_replay(1 - me, id, 16, name, 32);
    }
}

/* the ID and name a side (0 or 1) goes under in the replay: the server's, else the player's own, else Host or Guest */
static void ident_side(int idx, char id[16], char name[32]) {
    id[0] = 0;
    name[0] = 0;
    if (ns.o.id[idx][0]) {      /* the server's ID; the name from it, else from the player's own HELLO */
        snprintf(id, 16, "%s", ns.o.id[idx]);
        if (ns.o.name[idx][0]) {
            utf8_copy(name, 32, ns.o.name[idx]);
        } else if (idx == my_idx() && strcmp(ns.o.local_id, id) == 0 && ns.o.local_name[0]) {
            utf8_copy(name, 32, ns.o.local_name);
        } else if (idx != my_idx() && strcmp(ns.peer_id, id) == 0 && ns.peer_name[0]) {
            utf8_copy(name, 32, ns.peer_name);
        } else {
            utf8_copy(name, 32, id);
        }
    } else if (idx == my_idx()) {
        ident_local(id, name);
    } else if (ns.peer_id[0]) {
        snprintf(id, 16, "%s", ns.peer_id);
        utf8_copy(name, 32, ns.peer_name[0] ? ns.peer_name : ns.peer_id);
    }
    if (id[0] == 0) {
        snprintf(id, 16, "%s", idx == 0 ? "NET-HOST" : "NET-GUEST");
        snprintf(name, 32, "%s", idx == 0 ? "Host" : "Guest");
    }
}

static void send_hello(void) {
    uint8_t b[48];
    char id[16], name[32];
    ident_local(id, name);
    memset(b, 0, sizeof b);
    memcpy(b, id, 16);
    memcpy(b + 16, name, 32);
    net_transport_send_ctrl(CTRL_HELLO, b, sizeof b);
    memcpy(ns.sent_id, id, 16);
    memcpy(ns.sent_name, name, 32);
    ns.hello_ms = gg_now_ms();
}

/* ---- LAYOUT on the wire: this side's layout, then 1 "I have yours" and 2 "and I know that you have mine" ---- */

static void send_layout(void) {
    uint8_t b[2];
    b[0] = (uint8_t)ns.layout;
    b[1] = (uint8_t)((ns.peer_layout >= 0 ? 1 : 0) | (ns.peer_has_layout ? 2 : 0));
    net_transport_send_ctrl(CTRL_LAYOUT, b, sizeof b);
}

/* the first number the other side sends is its for the session */
static void got_layout(const uint8_t* b) {
    if (ns.peer_layout < 0) ns.peer_layout = b[0];
    if (b[1] & 1) ns.peer_has_layout = 1;
    if (!(b[1] & 2) && gg_now_ms() - ns.layout_reply_ms > 40u) {
        send_layout();
        ns.layout_reply_ms = gg_now_ms();
    }
}

/* ---- READY on the wire: the numbers little-endian, then the carry, the ID and the name ---- */

static int ready_pack(const NS_READY* r, uint8_t* out) {
    int n = 20;
    memset(out, 0, 20);
    memcpy(out, &r->match_no, 4);
    memcpy(out + 4, &r->end_frame, 4);
    memcpy(out + 8, &r->hash, 8);
    out[16] = r->kind;
    out[17] = r->ack;
    out[18] = r->carry_len;
    memcpy(out + n, r->carry, r->carry_len);
    n += r->carry_len;
    memcpy(out + n, r->id, 16);
    memcpy(out + n + 16, r->name, 32);
    return n + 48;
}

static int ready_unpack(NS_READY* r, const uint8_t* in, int len) {
    int n = 20;
    memset(r, 0, sizeof *r);
    if (len < 20 + 48) return 0;
    memcpy(&r->match_no, in, 4);
    memcpy(&r->end_frame, in + 4, 4);
    memcpy(&r->hash, in + 8, 8);
    r->kind = in[16];
    r->ack = in[17];
    r->carry_len = in[18];
    if (r->carry_len > MVC2R_CARRY_MAX || len < n + r->carry_len + 48) return 0;
    memcpy(r->carry, in + n, r->carry_len);
    n += r->carry_len;
    memcpy(r->id, in + n, 16);
    r->id[15] = 0;
    memcpy(r->name, in + n + 16, 32);
    r->name[31] = 0;
    return 1;
}

/* this side's READY for the match that has ended */
static void ready_make(NS_READY* r, int ack) {
    memset(r, 0, sizeof *r);
    r->match_no = (uint32_t)ns.match_no;
    r->end_frame = (uint32_t)gg.cand_frame;
    r->hash = gg.cand_hash;
    r->kind = (uint8_t)gg.cand_kind;
    r->ack = (uint8_t)ack;
    r->carry_len = (uint8_t)gg.cand_carry_len;
    memcpy(r->carry, gg.cand_carry, gg.cand_carry_len);
    ident_local(r->id, r->name);
}

static void send_ready(int ack) {
    NS_READY r;
    uint8_t b[NET_CTRL_MAX];
    int n;
    ready_make(&r, ack);
    n = ready_pack(&r, b);
    net_transport_send_ctrl(CTRL_READY, b, n);
    gg.ready_ms = gg_now_ms();
}

/* control messages from the other side: its name, and the end of a match. Ours goes out until its has come, and
   again when it changes */
static void ctrl_pump(void) {
    uint8_t kind, data[NET_CTRL_MAX];
    int len, reply = 0;
    char id[16], name[32];
    if (ns.mode != GG_MODE_P2P) return;
    while (net_transport_poll_ctrl(&kind, data, sizeof data, &len)) {
        if (kind == CTRL_LAYOUT && len >= 2) got_layout(data);
        if (!ns.tracked) continue;
        if (kind == CTRL_HELLO && len >= 48) {
            memcpy(ns.peer_id, data, 16);
            ns.peer_id[15] = 0;
            memcpy(ns.peer_name, data + 16, 32);
            ns.peer_name[31] = 0;
            ns.have_peer = 1;
            reply = 1;      /* the other side may not have ours */
        } else if (kind == CTRL_READY) {
            NS_READY r;
            if (!ready_unpack(&r, data, len)) continue;
            if (r.match_no == (uint32_t)ns.match_no && gg.active) {
                if (!gg.got_ready) {
                    gg.peer_ready = r;
                    gg.got_ready = 1;
                }
                if (r.ack) ns.peer_has_mine = 1;
                /* the other side repeats its READY until it has ours: answer, so a lost one does not stall it */
                if (gg.barrier && gg_now_ms() - gg.reply_ms > 40u) {
                    send_ready(1);
                    gg.reply_ms = gg_now_ms();
                }
            } else if (r.match_no < (uint32_t)ns.match_no && ns.last_ready_len > 0 && gg_now_ms() - gg.reply_ms > 40u) {
                /* the other side is still at a match that this side has left: what was said then */
                net_transport_send_ctrl(CTRL_READY, ns.last_ready, ns.last_ready_len);
                gg.reply_ms = gg_now_ms();
            }
        }
    }
    if ((ns.peer_layout < 0 || !ns.peer_has_layout) && gg_now_ms() - ns.layout_ms > 100u) {
        send_layout();
        ns.layout_ms = gg_now_ms();
    }
    if (!ns.tracked) return;
    ident_local(id, name);
    if ((!ns.have_peer || reply || memcmp(id, ns.sent_id, 16) != 0 || memcmp(name, ns.sent_name, 32) != 0) &&
        gg_now_ms() - ns.hello_ms > 250u) {
        send_hello();
    }
}

static void make_stamp(void) {
    time_t now = time(NULL);
    struct tm* tm = localtime(&now);
    if (tm != NULL) {
        strftime(ns.stamp, sizeof ns.stamp, "%Y-%m-%d_%H%M%S", tm);
    } else {
        snprintf(ns.stamp, sizeof ns.stamp, "%lld", (long long)now);
    }
}

/* where match n of the series is written: the explicit path (n > 0: its stem and _m<n>), or a file in the replays
   folder that is filed in its set's folder when it is saved */
static void match_path(int n, char* out, size_t cap) {
    if (ns.explicit_path) {
        const char* dot = strrchr(ns.o.record_path, '.');
        const char* sep = strrchr(ns.o.record_path, '/');
        const char* sep2 = strrchr(ns.o.record_path, 0x5C);     /* a backslash */
        if (sep2 != NULL && (sep == NULL || sep2 > sep)) sep = sep2;
        if (n == 0) {
            snprintf(out, cap, "%s", ns.o.record_path);
        } else if (dot != NULL && (sep == NULL || dot > sep)) {
            snprintf(out, cap, "%.*s_m%d%s", (int)(dot - ns.o.record_path), ns.o.record_path, n, dot);
        } else {
            snprintf(out, cap, "%s_m%d.mvc2r", ns.o.record_path, n);
        }
    } else {
        char dir[512];
        snprintf(dir, sizeof dir, "%s", replay_store_root());
#ifdef _WIN32
        _mkdir(dir);
#endif
        snprintf(out, cap, "%s/net_%s_p%d_m%d.mvc2r", dir, ns.stamp, ns.side, n);
    }
}

/* begins the recording of match n: its file, its seed and carry, the names as known now (the end sets them again) */
static void begin_match_recording(int n, uint32_t seed, const char* patch) {
    char path[640], id[2][16], name[2][32];
    int s;
    for (s = 0; s < 2; s++) ident_side(s, id[s], name[s]);
    match_path(n, path, sizeof path);
    replay_rec_begin(path, patch, seed, MATCH_CANON_TIME, MVC2R_START_CHAR_SELECT, (uint8_t)ns.o.is_ranked,
                     id[0], id[1], name[0], name[1], ns.o.rating[0], ns.o.rating[1]);
    if (ns.carry_len > 0) replay_rec_set_carry(ns.carry, ns.carry_len);
    gg.rec_enabled = 1;
}

/* the match's recording ends. natural: it ended at gg.cand_frame (both sides agree on it); else it did not end, and
   is kept, marked early, only if a fight was seen. A set of two names and the flags go in, and a file in the replays
   folder is filed in its set's folder */
static void save_match(int natural, int mismatch) {
    char path[640], id[2][16], name[2][32];
    uint8_t flags = 0;
    int s, fought, saved;
    uint32_t frames;
    if (!gg.rec_enabled || !replay_rec_is_active()) return;
    if (!ns.tracked) {      /* the command line's --record: the session's one file, as it always was */
        replay_rec_finish_and_save();
        return;
    }
    for (s = 0; s < 2; s++) ident_side(s, id[s], name[s]);
    if (natural) {
        replay_rec_truncate((uint32_t)gg.cand_frame);
    } else {
        flags |= MVC2R_END_EARLY;
    }
    if (gg.desyncs > 0 || mismatch) flags |= MVC2R_END_DESYNC;
    replay_rec_set_end_flags(flags);
    frames = replay_rec_frames();
    fought = gg.fought || (natural && gg.cand_kind == MATCH_END_SELECT);
    match_path(ns.match_no, path, sizeof path);
    saved = match_rec_save(fought, (const char (*)[16])id, (const char (*)[32])name, !ns.explicit_path, path, sizeof path);
    gg.rec_enabled = 0;
    if (saved) {
        if (saved_count < SAVED_MAX) snprintf(saved_paths[saved_count], sizeof saved_paths[0], "%s", path);
        saved_count++;
        host_log("NETMATCH: match %d saved %s (frames=%u flags=%u)", ns.match_no, path,
                 frames, (unsigned)flags);
    } else {
        host_log("NETMATCH: match %d had no fight; nothing kept", ns.match_no);
    }
}

/* the session ends with its match unfinished (the program closes, the connection is lost). A match whose end was
   already final is complete */
static int end_is_final(void);
static void finish_recording(void) {
    if (!gg.rec_enabled || !replay_rec_is_active()) return;
    save_match(ns.tracked && end_is_final(), 0);
}

static uint32_t gg_now_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (uint32_t)((now.QuadPart * 1000ULL) / (uint64_t)freq.QuadPart);
#else
    return 0;
#endif
}

static int is_pool_ptr(const void* p) {
    int i;
    for (i = 0; i < POOL_SLOTS; i++) {
        if (gg.pool[i] != NULL && (const void*)gg.pool[i] == p) {
            return i;
        }
    }
    return -1;
}

static void record_60f_hash(int frame) {
    uint32_t slot = ((uint32_t)frame / REPLAY_CHECKSUM_INTERVAL) & (HASH_RING - 1u);
    savestate_hash_detail(&gg.h_detail[slot]);
    gg.h_frame[slot] = (uint32_t)frame;
    gg.h_val[slot] = gg.h_detail[slot].total;
    gg.h_game[slot] = savestate_game_hash_of(&gg.h_detail[slot]);
}

static uint64_t lookup_60f_game_hash(int frame) {
    uint32_t slot = ((uint32_t)frame / REPLAY_CHECKSUM_INTERVAL) & (HASH_RING - 1u);
    if (gg.h_frame[slot] != (uint32_t)frame) {
        record_60f_hash(frame);
    }
    return gg.h_game[slot];
}

static uint64_t lookup_60f_hash(int frame) {
    uint32_t slot = ((uint32_t)frame / REPLAY_CHECKSUM_INTERVAL) & (HASH_RING - 1u);
    if (gg.h_frame[slot] != (uint32_t)frame) {
        record_60f_hash(frame);
    }
    return gg.h_val[slot];
}

static void log_desync_hashes(uint32_t frame, uint64_t local_h, uint64_t peer_h) {
    uint32_t slot = (frame / REPLAY_CHECKSUM_INTERVAL) & (HASH_RING - 1u);
    host_log("NETPLAY_DESYNC frame=%u local=%016llX != peer=%016llX",
             frame, (unsigned long long)local_h, (unsigned long long)peer_h);
    if (gg.h_frame[slot] == frame) {
        const SAVESTATE_HASHES* d = &gg.h_detail[slot];
        host_log("NETPLAY_HASH[side=%d f=%u]: ram=%016llX data=%016llX bss=%016llX coro=%016llX board=%016llX nl=%016llX tex=%016llX rd=%016llX dc=%016llX snd=%016llX aica_ram=%016llX (aica=%016llX arm7=%016llX snl=%016llX s3l=%016llX)",
                 gg.local_side, frame, (unsigned long long)d->ram, (unsigned long long)d->data,
                 (unsigned long long)d->bss, (unsigned long long)d->coro, (unsigned long long)d->board,
                 (unsigned long long)d->nl, (unsigned long long)d->tex, (unsigned long long)d->rd,
                 (unsigned long long)d->dc, (unsigned long long)d->snd, (unsigned long long)d->aica_ram,
                 (unsigned long long)d->snd_aica, (unsigned long long)d->snd_arm7,
                 (unsigned long long)d->snd_nl, (unsigned long long)d->snd_s3l);
    }
}

static void check_or_store_local_cs(uint32_t frame, uint64_t h) {
    uint32_t slot = (frame / REPLAY_CHECKSUM_INTERVAL) & (HASH_RING - 1u);
    gg.cs_sent++;
    gg.local_cs_frame[slot] = frame;
    gg.local_cs_val[slot] = h;
    gg.local_cs_valid[slot] = 1;
    if (gg.peer_cs_valid[slot] && gg.peer_cs_frame[slot] == frame) {
        gg.cs_verified++;
        if (gg.peer_cs_val[slot] != h) {
            gg.desyncs++;
            log_desync_hashes(frame, h, gg.peer_cs_val[slot]);
        }
        gg.peer_cs_valid[slot] = 0;
    }
}

static void check_or_store_peer_cs(uint32_t frame, uint64_t h) {
    uint32_t slot = (frame / REPLAY_CHECKSUM_INTERVAL) & (HASH_RING - 1u);
    if (gg.local_cs_valid[slot] && gg.local_cs_frame[slot] == frame) {
        gg.cs_verified++;
        if (gg.local_cs_val[slot] != h) {
            gg.desyncs++;
            log_desync_hashes(frame, gg.local_cs_val[slot], h);
        }
        return;
    }
    gg.peer_cs_frame[slot] = frame;
    gg.peer_cs_val[slot] = h;
    gg.peer_cs_valid[slot] = 1;
}

/* ---- GGPO callbacks ---- */

static bool __cdecl cb_begin_game(const char* game) {
    (void)game;
    return true;
}

/* MVC2_SYNC_DIAG=1: each frame's checksum parts as first saved; a later save of the same frame (a synctest's
   re-simulation) logs the parts that differ */
#define DIAG_RING 64
static struct {
    int frame;
    uint64_t parts[SAVESTATE_PARTS];
} diag[DIAG_RING];
static int diag_logged;

static void sync_diag(const SAVESTATE* s, int frame) {
    static const char* const name[SAVESTATE_PARTS] = {
        "ram", "data", "bss", "aica_ram", "coro", "board", "nl_rng", "nlproj", "nl_am", "nl_work", "nl_sys",
        "nl_sprite", "nl_strip", "nl_xmtr", "nl_obj", "rd", "nl_tex", "dc_gd", "dc_shinobi", "dc_vmu", "dc_adx", "aica",
        "arm7", "snd_nl", "s3l", "data_bytes", "bss_bytes"
    };
    uint64_t parts[SAVESTATE_PARTS];
    int k, slot = frame & (DIAG_RING - 1);
    static int on = -1;
    if (on < 0) on = host_env_str("MVC2_SYNC_DIAG") != NULL;
    if (!on) return;
    savestate_checksum_parts(s, parts);
    if (diag[slot].frame == frame + 1) {
        if (diag_logged < 8 && memcmp(parts, diag[slot].parts, sizeof parts) != 0) {
            char buf[512];
            int n = 0;
            for (k = 0; k < SAVESTATE_PARTS; k++) {
                if (parts[k] != diag[slot].parts[k]) n += snprintf(buf + n, sizeof buf - (size_t)n, " %s", name[k]);
            }
            host_log("sync_diag: frame %d re-simulated differs in:%s", frame, buf);
            diag_logged++;
        }
        return;
    }
    diag[slot].frame = frame + 1;
    memcpy(diag[slot].parts, parts, sizeof parts);
}

static void track_frame(int frame);

static bool __cdecl cb_save_game_state(unsigned char** buffer, int* len, int* checksum, int frame) {
    int i, idx = -1;
    uint64_t fast_h;
    for (i = 0; i < POOL_SLOTS; i++) {
        if (!gg.slot_used[i] && gg.pool[i] != NULL) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        host_log("ggpo_glue: savestate pool exhausted at frame %d!", frame);
        return false;
    }
    if (!savestate_save(gg.pool[idx])) {
        return false;
    }
    gg.slot_used[idx] = 1;
    gg.slot_frame[idx] = frame;
    fast_h = savestate_fast_checksum(gg.pool[idx]);
    sync_diag(gg.pool[idx], frame);
    *buffer = (unsigned char*)gg.pool[idx];
    *len = (int)sizeof(SAVESTATE*);
    *checksum = (int)(fast_h ^ (fast_h >> 32));
    if (frame > 0 && (frame % (int)REPLAY_CHECKSUM_INTERVAL) == 0) {
        record_60f_hash(frame);
    }
    gg.sim_frame = frame;
    if (gg.track) track_frame(frame);
    return true;
}

static bool __cdecl cb_load_game_state(unsigned char* buffer, int len) {
    int idx = is_pool_ptr(buffer);
    (void)len;
    if (idx < 0) {
        return false;
    }
    if (!savestate_load(gg.pool[idx])) {
        return false;
    }
    /* the timeline goes back to that frame: its chapters after it are dropped, and the frames re-simulated from it
       note theirs again (see track_frame) */
    if (gg.track && gg.rec_enabled) replay_rec_rewind((uint32_t)gg.slot_frame[idx]);
    sdl_audio_notify_rollback();
    return true;
}

static bool __cdecl cb_log_game_state(char* filename, unsigned char* buffer, int len) {
    int idx = is_pool_ptr(buffer);
    FILE* f = fopen(filename, "w");
    (void)len;
    if (f) {
        fprintf(f, "frame=%d fast_checksum=%016llX\n",
                gg.sim_frame,
                idx >= 0 ? (unsigned long long)savestate_fast_checksum(gg.pool[idx]) : 0ULL);
        fclose(f);
    }
    return true;
}

static void __cdecl cb_free_buffer(void* buffer) {
    int idx = is_pool_ptr(buffer);
    if (idx >= 0) {
        gg.slot_used[idx] = 0;
    }
}

static bool __cdecl cb_advance_frame(int flags) {
    uint16_t inputs[2] = { 0, 0 };
    int disconnect_flags = 0;
    HOST_INPUT in;
    int saved_discard = rd_discard;
    (void)flags;

    ggpo_synchronize_input(gg.session, inputs, sizeof inputs, &disconnect_flags);
    memset(&in, 0, sizeof in);
    in.player[0] = net_unpack_input(inputs[0]);
    in.player[1] = net_unpack_input(inputs[1]);
    host_set_input(&in);

    rd_discard = 1;
    gg.in_rollback_sim = 1;
    naomi_run_frame();
    sdl_audio_step_silent();
    gg.in_rollback_sim = 0;
    rd_discard = saved_discard;

    gg.current_rb_depth++;
    ggpo_advance_frame(gg.session);
    return true;
}

static bool __cdecl cb_on_event(GGPOEvent* info) {
    switch (info->code) {
    case GGPO_EVENTCODE_CONNECTED_TO_PEER:
        host_log("ggpo: connected to peer (player=%d)", info->u.connected.player);
        break;
    case GGPO_EVENTCODE_SYNCHRONIZING_WITH_PEER:
        host_log("ggpo: synchronizing %d/%d", info->u.synchronizing.count, info->u.synchronizing.total);
        break;
    case GGPO_EVENTCODE_SYNCHRONIZED_WITH_PEER:
        host_log("ggpo: synchronized with peer");
        break;
    case GGPO_EVENTCODE_RUNNING:
        gg.synchronized = 1;
        host_log("ggpo: session RUNNING (mode=%d side=%d)", gg.mode, gg.local_side);
        break;
    case GGPO_EVENTCODE_TIMESYNC:
        if (info->u.timesync.frames_ahead > 0) {
            /* Smoothly adjust frame pacing over 45 frames rather than halting whole frames */
            double d = -0.025 * (double)info->u.timesync.frames_ahead;
            if (d < -0.05) d = -0.05;
            gg.pace_delta = d;
            gg.pace_ticks_left = 45;
        }
        break;
    case GGPO_EVENTCODE_DISCONNECTED_FROM_PEER:
        gg.disconnected = 1;
        host_log("ggpo: disconnected from peer");
        break;
    case GGPO_EVENTCODE_CONNECTION_INTERRUPTED:
        host_log("ggpo: connection interrupted (timeout=%dms)", info->u.connection_interrupted.disconnect_timeout);
        break;
    case GGPO_EVENTCODE_CONNECTION_RESUMED:
        host_log("ggpo: connection resumed");
        break;
    default:
        break;
    }
    return true;
}

static void __cdecl on_confirmed_frame(int frame, const void* inputs, int input_bytes,
                                        int disconnect_flags, void* user_data) {
    const uint16_t* w = (const uint16_t*)inputs;
    uint16_t p1 = (input_bytes >= 2) ? w[0] : 0;
    uint16_t p2 = (input_bytes >= 4) ? w[1] : 0;
    uint32_t next_idx = (uint32_t)frame + 1u;
    (void)disconnect_flags;
    (void)user_data;

    gg.confirmed_frames = (int)next_idx;
    if ((next_idx % REPLAY_CHECKSUM_INTERVAL) == 0u) {
        uint64_t h64 = lookup_60f_hash((int)next_idx);
        if (gg.mode == GG_MODE_P2P) {
            check_or_store_local_cs(next_idx, h64);
            net_transport_send_checksum(next_idx, h64);
        }
        if (gg.rec_enabled) {
            replay_rec_push_frame(p1, p2, lookup_60f_game_hash((int)next_idx));
        }
    } else if (gg.rec_enabled) {
        replay_rec_push_frame(p1, p2, 0ULL);
    }
}

static void drain_peer_checksums(void) {
    uint32_t f = 0;
    uint64_t h = 0;
    while (net_transport_poll_checksum(&f, &h)) {
        check_or_store_peer_cs(f, h);
    }
}

static void alloc_pool(void) {
    int i;
    for (i = 0; i < POOL_SLOTS; i++) {
        gg.pool[i] = savestate_alloc();
        gg.slot_used[i] = 0;
    }
}

static void free_pool(void) {
    int i;
    for (i = 0; i < POOL_SLOTS; i++) {
        savestate_free(gg.pool[i]);
        gg.pool[i] = NULL;
        gg.slot_used[i] = 0;
    }
}

static void fill_callbacks(GGPOSessionCallbacks* cb) {
    memset(cb, 0, sizeof *cb);
    cb->begin_game = cb_begin_game;
    cb->save_game_state = cb_save_game_state;
    cb->load_game_state = cb_load_game_state;
    cb->log_game_state = cb_log_game_state;
    cb->free_buffer = cb_free_buffer;
    cb->advance_frame = cb_advance_frame;
    cb->on_event = cb_on_event;
}

/* ---- one session per match ----
 *
 * A tracked series (netplay from the screens, or with --net-bot/--net-name) records each match in its own file, and a
 * file has to start from something reproducible: the canonical boot, the match's seed and the carried state. So a
 * match is one rollback session. When it ends, both sides stop at the same frame, save the file, reload the kept boot
 * and open the next session over the same connection (see the design in docs/superpowers/specs). */

/* match n's seed: the session's for the first, then one derived from it and n. Both sides compute it */
static uint32_t match_seed_for(uint32_t session_seed, uint32_t n) {
    uint32_t x;
    if (n == 0) return session_seed;
    x = session_seed ^ (n * 0x9E3779B9u);
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x != 0 ? x : 1u;
}

uint32_t ggpo_glue_match_seed(uint32_t session_seed, int n) {
    return match_seed_for(session_seed, (uint32_t)n);
}

static void capture_end(int frame, int kind) {
    gg.cand_frame = frame;
    gg.cand_kind = kind;
    gg.cand_carry_len = replay_carry_get(gg.cand_carry, sizeof gg.cand_carry);
    gg.cand_hash = savestate_game_hash();
}

/* each frame the game saved (the forward ones and a rollback's re-simulations, with the live state being that frame's):
   whether the match is over there. The earliest such frame of the current timeline is the match's end; a rollback
   that changes the timeline re-evaluates it */
static void track_frame(int frame) {
    MVC2_MATCH_INFO mi;
    int seen, kind;
    if (!match_rec_info(&mi)) return;
    /* the chapters are a function of the simulated frame: noted here for the forward frames and the re-simulated ones
       alike, so both peers' files agree whatever their rollbacks were */
    if (gg.rec_enabled) replay_rec_note_info((uint32_t)frame, &mi);
    seen = (frame > 0 && gg.seen[(frame - 1) & (SEEN_RING - 1)]) || mi.in_fight;
    gg.seen[frame & (SEEN_RING - 1)] = (uint8_t)seen;
    if (mi.in_fight) gg.fought = 1;
    kind = match_rec_end_kind(&mi, seen);
    if (kind != MATCH_END_NONE) {
        if (gg.cand_frame < 0 || frame <= gg.cand_frame) capture_end(frame, kind);
    } else if (frame == gg.cand_frame) {
        gg.cand_frame = -1;
    }
}

/* the end is final when the inputs of the frames before it are all confirmed: the state at the end can no longer
   change */
static int end_is_final(void) {
    if (!gg.track || gg.cand_frame < 0) return 0;
    return (ns.mode == GG_MODE_SYNCTEST ? gg.forward_frames : gg.confirmed_frames) >= gg.cand_frame;
}

static void session_totals(void) {
    ns.acc_frames += gg.forward_frames;
    ns.acc_rollbacks += gg.rollbacks;
    ns.acc_desyncs += gg.desyncs;
    ns.acc_cs_sent += gg.cs_sent;
    ns.acc_cs_verified += gg.cs_verified;
    gg.forward_frames = gg.confirmed_frames = gg.rollbacks = gg.desyncs = 0;
    gg.cs_sent = gg.cs_verified = 0;
}

static void session_close(void) {
    session_totals();
    if (gg.session != NULL) {
        ggpo_close_session(gg.session);
        gg.session = NULL;
    }
    free_pool();
    pace_set_rate_scale(1.0);
}

/* the state a match starts from: the kept canonical boot, versus started with the match's seed, the carried state */
static int start_match_state(int n) {
    ns.cur_seed = match_seed_for(ns.session_seed, (uint32_t)n);
    if (!match_rec_start_state(&ns.kit, ns.patch, ns.cur_seed, n > 0 ? ns.carry : NULL, n > 0 ? ns.carry_len : 0u)) {
        return 0;
    }
    if (n == 0) ns.carry_len = 0;       /* agree makes it */
    return 1;
}

/* both sides' layouts are known: they hold for the series, and match 0, which has run no frame and saved no state,
   takes them in a carry, as each later match does from the one before; the recording has it too. 0 when the other
   side's is not one the game has */
static int agree(int p1, int p2) {
    uint8_t c[MVC2R_CARRY_MAX];
    uint32_t len;
    if (!select_choice_sound(p1) || !select_choice_sound(p2)) return 0;
    select_choice_freeze(p1, p2);
    len = replay_carry_get(c, sizeof c);        /* 0: an older patch, whose select has the one grid */
    if (len > 2 && ns.tracked && host_env_str("MVC2_NET_TEST_ROUND30") != NULL) {
        c[2] = 0;       /* a test: 30-second rounds, so that matches are short */
    }
    if (!replay_carry_apply(c, len)) return 0;
    memcpy(ns.carry, c, len);
    ns.carry_len = len;
    if (replay_rec_is_active()) replay_rec_set_carry(ns.carry, ns.carry_len);
    ns.agreed = 1;
    return 1;
}

/* a test: MVC2_NET_TEST_FAIL_OPEN=n makes the session of match n (n >= 1) fail to open, as a failed ggpo_start_session
   does; the run has to log NETPLAY_P2P FAIL, release its transport and exit non-zero */
static int test_fail_open(void) {
    const char* e = host_env_str("MVC2_NET_TEST_FAIL_OPEN");
    return e != NULL && ns.match_no >= 1 && ns.match_no == atoi(e);
}

/* opens the session of the current match: GGPO over the open connection (or the synctest), the recording */
static int session_open(void) {
    GGPOSessionCallbacks cb;
    GGPOPlayer p1, p2;
    int p2p = ns.mode == GG_MODE_P2P;

    memset(&gg, 0, sizeof gg);
    alloc_pool();
    fill_callbacks(&cb);
    gg.mode = ns.mode;
    gg.local_side = ns.side;
    gg.check_distance = ns.check_distance;
    gg.match_seed = ns.cur_seed;
    gg.track = ns.tracked;
    gg.cand_frame = -1;
    if (p2p) {
        gg.scripted_inputs = cli_has_flag("scripted-inputs") && !ns.bot;
    } else {
        gg.scripted_inputs = (host_env_str("MVC2_PRESS") == NULL && !ns.bot) ? 1 : 0;
    }
    match_bot_init(&gg.bot);

    if (ns.tracked) {
        if (ns.o.record) begin_match_recording(ns.match_no, ns.cur_seed, patch_dll_active_id());
    } else if (ns.o.record) {      /* the command line's --record: one file for the session */
        if (p2p) {
            replay_rec_begin(ns.o.record_path, patch_dll_active_id(), ns.cur_seed, MATCH_CANON_TIME,
                             MVC2R_START_CHAR_SELECT, 0, "P-NETP0001", "P-NETP0002", "NetP1", "NetP2", 1500, 1500);
        } else {
            replay_rec_begin(ns.o.record_path, patch_dll_active_id(), ns.cur_seed, MATCH_CANON_TIME,
                             MVC2R_START_CHAR_SELECT, 0, "P-SYNC0001", "P-SYNC0002", "SyncP1", "SyncP2", 1500, 1500);
        }
        replay_rec_set_carry(ns.carry, ns.carry_len);
        gg.rec_enabled = 1;
    }

    memset(&p1, 0, sizeof p1);
    memset(&p2, 0, sizeof p2);
    if (!p2p) {
        ggpo_set_transport_callbacks(NULL);
        if (ggpo_start_synctest(&gg.session, &cb, "umvsc2", 2, (int)sizeof(uint16_t), ns.check_distance) != GGPO_OK) {
            free_pool();
            replay_rec_discard();
            return 0;
        }
        p1.size = sizeof p1; p1.type = GGPO_PLAYERTYPE_LOCAL; p1.player_num = 1;
        p2.size = sizeof p2; p2.type = GGPO_PLAYERTYPE_LOCAL; p2.player_num = 2;
        ggpo_add_player(gg.session, &p1, &gg.players[0]);
        ggpo_add_player(gg.session, &p2, &gg.players[1]);
        gg.active = 1;
        gg.init_start_ms = gg_now_ms();
        ggpo_idle(gg.session, 0);
        return 1;
    } else {
        struct in_addr ina;
        GGPOPlayer* local_pl = &p1;
        GGPOPlayer* remote_pl = &p2;
        int remote_side = ns.side == 1 ? 2 : 1;

        if (test_fail_open() ||
            ggpo_start_session(&gg.session, &cb, "umvsc2", 2, (int)sizeof(uint16_t), ns.local_port) != GGPO_OK) {
            free_pool();
            replay_rec_discard();
            return 0;
        }
        ggpo_set_confirmed_callback(gg.session, on_confirmed_frame, NULL);
        ggpo_set_disconnect_timeout(gg.session, 8000);
        ggpo_set_disconnect_notify_start(gg.session, 2000);

        ina.s_addr = ns.peer_ip_be;
        local_pl->size = sizeof *local_pl;
        local_pl->type = GGPO_PLAYERTYPE_LOCAL;
        local_pl->player_num = ns.side;
        remote_pl->size = sizeof *remote_pl;
        remote_pl->type = GGPO_PLAYERTYPE_REMOTE;
        remote_pl->player_num = remote_side;
        snprintf(remote_pl->u.remote.ip_address, sizeof remote_pl->u.remote.ip_address, "%s", inet_ntoa(ina));
        remote_pl->u.remote.port = ntohs(ns.peer_port_be);
        if (ns.side == 1) {
            ggpo_add_player(gg.session, local_pl, &gg.players[0]);
            ggpo_add_player(gg.session, remote_pl, &gg.players[1]);
            ggpo_set_frame_delay(gg.session, gg.players[0], ns.delay);
        } else {
            ggpo_add_player(gg.session, remote_pl, &gg.players[0]);
            ggpo_add_player(gg.session, local_pl, &gg.players[1]);
            ggpo_set_frame_delay(gg.session, gg.players[1], ns.delay);
        }
        gg.active = 1;
        gg.init_start_ms = gg_now_ms();
        if (ns.tracked) send_hello();
        return 1;
    }
}

/* the series' state from its options: the command line's --record and the screens' options */
static void series_init(int mode, int side, uint32_t seed, const char* patch, const char* record_path) {
    memset(&ns, 0, sizeof ns);
    saved_count = 0;
    if (pend_opts_set) {
        ns.o = pend_opts;
        ns.tracked = 1;
        pend_opts_set = 0;
    }
    if (record_path != NULL && record_path[0] != 0) {
        ns.o.record = 1;
        snprintf(ns.o.record_path, sizeof ns.o.record_path, "%s", record_path);
    }
    ns.explicit_path = ns.o.record_path[0] != 0;
    ns.bot = ns.o.bot;
    ns.mode = mode;
    ns.side = side;
    ns.session_seed = seed;
    select_choice_steer(ns.bot);
    ns.layout = select_choice_own(side == 1 ? 0 : 1);
    select_choice_steer(0);
    ns.peer_layout = -1;
    snprintf(ns.patch, sizeof ns.patch, "%s", patch);
    make_stamp();
    host_log("NETMATCH: series: mode=%d side=%d seed=0x%08X tracked=%d record=%d from_ui=%d bot=%d", mode, side,
             (unsigned)seed, ns.tracked, ns.o.record, ns.o.from_ui, ns.bot);
}

static int start_synctest_common(int check_distance, uint32_t seed, const char* record_path) {
    const char* patch = cli_get_opt("patch");
    ggpo_glue_stop();
    if (check_distance <= 0) check_distance = 1;
    if (check_distance > 8) check_distance = 8;
    series_init(GG_MODE_SYNCTEST, 1, seed, patch && patch[0] ? patch : patch_dll_active_id(), record_path);
    ns.check_distance = check_distance;
    if (ns.tracked) {
        if (!start_match_state(0)) {
            memset(&ns, 0, sizeof ns);
            return 0;
        }
    } else if (!replay_boot_canonical_match(ns.patch, seed, MATCH_CANON_TIME, MVC2R_START_CHAR_SELECT)) {
        memset(&ns, 0, sizeof ns);
        return 0;
    }
    ns.cur_seed = seed;
    select_choice_steer(ns.bot);
    if (!agree(ns.layout, select_choice_own(1)) || !session_open()) {
        select_choice_steer(0);
        select_choice_thaw();
        match_kit_drop(&ns.kit);
        memset(&ns, 0, sizeof ns);
        return 0;
    }
    select_choice_steer(0);
    return 1;
}

int ggpo_glue_start_synctest(int check_distance, const char* record_path, uint32_t seed) {
    return start_synctest_common(check_distance, seed, record_path);
}

int ggpo_glue_start_synctest_series(int check_distance, const GGPO_GLUE_OPTS* o, uint32_t seed) {
    ggpo_glue_set_opts(o);
    return start_synctest_common(check_distance, seed, NULL);
}

int ggpo_glue_start_p2p(int side, uint16_t local_port, const char* peer_addr,
                        const char* relay_addr, uint32_t relay_token, int force_relay,
                        int frame_delay, uint32_t match_seed, const char* patch_id,
                        const char* record_path) {
    NET_TRANSPORT_CFG tcfg;
    GGPOTransportCallbacks tcb;
    uint32_t peer_ip_be = 0;
    uint16_t peer_port_be = 0;
    const char* use_peer = (peer_addr && peer_addr[0]) ? peer_addr : relay_addr;
    const char* use_patch = (patch_id && patch_id[0]) ? patch_id : cli_get_opt("patch");

    ggpo_glue_stop();
    series_init(GG_MODE_P2P, side, match_seed, use_patch && use_patch[0] ? use_patch : patch_dll_active_id(),
                record_path);
    if (side != 1 && side != 2) goto fail;
    if (!net_transport_parse_endpoint(use_peer, &peer_ip_be, &peer_port_be)) {
        host_log("ggpo_glue: invalid peer address %s", use_peer ? use_peer : "(null)");
        goto fail;
    }
    ns.peer_ip_be = peer_ip_be;
    ns.peer_port_be = peer_port_be;
    ns.local_port = local_port;
    ns.delay = frame_delay;
    if (ns.tracked) {
        if (!start_match_state(0)) goto fail;
    } else if (!replay_boot_canonical_match(ns.patch, match_seed, MATCH_CANON_TIME, MVC2R_START_CHAR_SELECT)) {
        goto fail;
    }
    ns.cur_seed = match_seed;

    srand((unsigned)GetCurrentProcessId() ^ (unsigned)side * 7919u ^ match_seed);

    memset(&tcfg, 0, sizeof tcfg);
    tcfg.local_port = local_port;
    tcfg.peer_addr = use_peer;
    tcfg.relay_addr = relay_addr;
    tcfg.relay_token = relay_token ? relay_token : (match_seed ? match_seed : 0x4D564332u);
    tcfg.side = (uint8_t)side;
    tcfg.force_relay = force_relay;
    if (!net_transport_open(&tcfg)) {
        goto fail;
    }
    net_transport_punch();

    memset(&tcb, 0, sizeof tcb);
    tcb.send_to = net_transport_ggpo_send;
    tcb.recv_from = net_transport_ggpo_recv;
    ggpo_set_transport_callbacks(&tcb);

    if (!session_open()) {
        net_transport_close();
        goto fail;
    }
    return 1;
fail:
    match_kit_drop(&ns.kit);
    memset(&ns, 0, sizeof ns);
    return 0;
}

int ggpo_glue_start_spectate(uint16_t local_port, const char* host_addr, uint32_t match_seed,
                             const char* patch_id, const char* record_path) {
    NET_TRANSPORT_CFG tcfg;
    GGPOTransportCallbacks tcb;
    GGPOSessionCallbacks cb;
    uint32_t ip_be = 0;
    uint16_t port_be = 0;
    struct in_addr ina;
    char host_ip[32];
    const char* use_patch = (patch_id && patch_id[0]) ? patch_id : cli_get_opt("patch");

    ggpo_glue_stop();
    if (!net_transport_parse_endpoint(host_addr, &ip_be, &port_be)) return 0;
    if (!replay_boot_canonical_match(use_patch && use_patch[0] ? use_patch : patch_dll_active_id(),
                                     match_seed, 946684800LL, MVC2R_START_CHAR_SELECT)) {
        return 0;
    }

    memset(&tcfg, 0, sizeof tcfg);
    tcfg.local_port = local_port;
    tcfg.peer_addr = host_addr;
    tcfg.side = 1;
    if (!net_transport_open(&tcfg)) return 0;

    memset(&tcb, 0, sizeof tcb);
    tcb.send_to = net_transport_ggpo_send;
    tcb.recv_from = net_transport_ggpo_recv;
    ggpo_set_transport_callbacks(&tcb);

    memset(&gg, 0, sizeof gg);
    alloc_pool();
    fill_callbacks(&cb);
    gg.mode = GG_MODE_SPECTATE;
    gg.match_seed = match_seed;

    ina.s_addr = ip_be;
    snprintf(host_ip, sizeof host_ip, "%s", inet_ntoa(ina));
    if (record_path != NULL && record_path[0] != 0) {
        replay_rec_begin(record_path, patch_dll_active_id(), match_seed, 946684800LL, MVC2R_START_CHAR_SELECT,
                         0, "P-SPEC0001", "P-SPEC0002", "SpecP1", "SpecP2", 1500, 1500);
        gg.rec_enabled = 1;
    }
    if (ggpo_start_spectating(&gg.session, &cb, "umvsc2", 2, (int)sizeof(uint16_t),
                              local_port, host_ip, ntohs(port_be)) != GGPO_OK) {
        free_pool();
        net_transport_close();
        return 0;
    }
    ggpo_set_confirmed_callback(gg.session, on_confirmed_frame, NULL);
    gg.active = 1;
    gg.init_start_ms = gg_now_ms();
    return 1;
}

void ggpo_glue_stop(void) {
    if (gg.active || ns.mode != GG_MODE_NONE) {
        finish_recording();
        if (gg.session != NULL) {
            ggpo_close_session(gg.session);
            gg.session = NULL;
        }
        ggpo_set_transport_callbacks(NULL);
        net_transport_close();
        free_pool();
        pace_set_rate_scale(1.0);
        select_choice_thaw();
    }
    if (ns.kit.ready != NULL) {     /* the canonical clock and unlocks off; the caller starts the game normally */
        match_kit_end_session(&ns.kit, 0);
    }
    memset(&gg, 0, sizeof gg);
    memset(&ns, 0, sizeof ns);
}

int ggpo_glue_is_active(void) {
    return gg.active;
}

int ggpo_glue_is_synchronized(void) {
    return gg.active && gg.synchronized && (gg.mode != GG_MODE_P2P || ns.agreed) && !gg.barrier && !ns.ended;
}

int ggpo_glue_take_menu_return(char* msg, size_t cap) {
    if (!pending_menu) return 0;
    pending_menu = 0;
    if (msg != NULL && cap > 0) snprintf(msg, cap, "%s", pending_menu_msg);
    return 1;
}

int ggpo_glue_series_over(void) {
    return ns.ended;
}

int ggpo_glue_series_saved(int n, char* path, size_t cap) {
    if (n < 0 || n >= saved_count || n >= SAVED_MAX) return 0;
    snprintf(path, cap, "%s", saved_paths[n]);
    return 1;
}

int ggpo_glue_series_saved_count(void) {
    return saved_count;
}

/* ---- the end of a match, between the two sides ---- */

/* the series is over (QUIT, a disconnect). From the netplay screen the game is left to come back to it, with a
   message there; from the command line the run ends (its log line follows) */
static int series_end(const char* why) {
    host_log("NETMATCH: the series ends: %s (%d matches saved)", why, saved_count);
    if (ns.o.from_ui) {
        snprintf(pending_menu_msg, sizeof pending_menu_msg, "%s", why);
        pending_menu = 1;
        ggpo_glue_stop();
        return 1;
    }
    session_close();
    ns.ended = 1;
    return 0;
}

/* the connection is lost or never came. The match so far is kept (marked early; complete if its end was final) */
static int on_disconnect(const char* why) {
    gg.disconnected = 1;
    if (!ns.tracked) return 0;      /* as before: the run ends */
    finish_recording();
    if (ns.o.from_ui) {
        return series_end(why);
    }
    return 0;
}

/* the next match cannot begin: the series ends with the run failed. From the netplay screen that is series_end's way
   (the screen with the reason); from the command line the program ends, and ggpo_glue_finish_and_log still has to run
   (it logs NETPLAY_P2P FAIL, sets the exit code and releases the transport and the kit), so the state it reads is left
   as a lost connection's: active, disconnected, ended */
static int series_fail(const char* why) {
    if (ns.o.from_ui) return series_end(why);
    host_log("NETMATCH: the series fails: %s (%d matches saved)", why, saved_count);
    session_close();
    gg.active = 1;
    gg.mode = ns.mode;
    gg.local_side = ns.side;
    gg.disconnected = 1;
    ns.ended = 1;
    return 0;
}

static int next_match(const uint8_t* carry, uint32_t carry_len) {
    uint8_t keep[MVC2R_CARRY_MAX];
    memcpy(keep, carry, carry_len);     /* carry may be in the session that is about to be cleared */
    session_close();
    ns.match_no++;
    ns.peer_has_mine = 0;
    memcpy(ns.carry, keep, carry_len);
    ns.carry_len = carry_len;
    if (ns.mode == GG_MODE_P2P) net_transport_set_epoch((uint8_t)ns.match_no);
    if (!start_match_state(ns.match_no)) {
        return series_fail("COULD NOT START THE NEXT MATCH");
    }
    if (!session_open()) {
        return series_fail("COULD NOT START THE NEXT MATCH");
    }
    host_log("NETMATCH: match %d starts (seed 0x%08X, carry %u bytes)", ns.match_no, (unsigned)ns.cur_seed,
             (unsigned)ns.carry_len);
    return 1;
}

#define LINGER_MAX_MS 3000u     /* how long the last READY is repeated for its acknowledgement */

/* the series ends and the other side has to be told: the READY is repeated every 100 ms until the other's arrives
   carrying the acknowledgement, 3 s at most. It goes on over the frames (ggpo_glue_step_frame), so the window keeps
   answering its events */
static int linger_step(void) {
    uint32_t now = gg_now_ms();
    net_transport_tick();
    ctrl_pump();
    if (ns.peer_has_mine || gg.disconnected || now - ns.linger_ms >= LINGER_MAX_MS) {
        host_log("NETMATCH: the last READY was %s", ns.peer_has_mine ? "acknowledged" : "not acknowledged in time");
        ns.lingering = 0;
        return series_end(ns.linger_why);
    }
    if (now - ns.linger_sent_ms >= 100u) {
        net_transport_send_ctrl(CTRL_READY, ns.last_ready, ns.last_ready_len);
        ns.linger_sent_ms = now;
    }
#ifdef _WIN32
    Sleep(1);
#endif
    return 1;
}

/* both sides' READY are in hand: they agree (or the match is marked desynced), the file is saved and the next match
   or the end of the series follows */
static int match_done(void) {
    const NS_READY* pr = &gg.peer_ready;
    NS_READY mine;
    int mismatch = 0, left, from_peer = 0;
    uint8_t carry[MVC2R_CARRY_MAX];
    uint32_t carry_len;

    ready_make(&mine, 1);
    left = gg.cand_kind == MATCH_END_LEFT;
    if (ns.mode == GG_MODE_P2P) {
        mismatch = pr->end_frame != mine.end_frame || pr->hash != mine.hash || pr->kind != mine.kind ||
                   pr->carry_len != mine.carry_len || memcmp(pr->carry, mine.carry, mine.carry_len) != 0;
        /* a player who left ends the series for both: whichever side's end it was */
        if (pr->kind == MATCH_END_LEFT) left = 1;
        memcpy(ns.peer_id, pr->id, sizeof ns.peer_id);
        memcpy(ns.peer_name, pr->name, sizeof ns.peer_name);
        ns.have_peer = 1;
        ns.last_ready_len = ready_pack(&mine, ns.last_ready);       /* for a peer that missed ours */
        net_transport_send_ctrl(CTRL_READY, ns.last_ready, ns.last_ready_len);
    }
    if (mismatch) {
        gg.desyncs++;
        host_log("NETPLAY_DESYNC match %d: the two sides' ends differ (frame %u/%u hash %016llX/%016llX kind %u/%u)",
                 ns.match_no, mine.end_frame, pr->end_frame, (unsigned long long)mine.hash,
                 (unsigned long long)pr->hash, mine.kind, pr->kind);
    }
    /* both sides continue from side 1's carry when theirs differ */
    if (mismatch && ns.side == 2) {
        carry_len = pr->carry_len;
        memcpy(carry, pr->carry, carry_len);
        from_peer = 1;
    } else {
        carry_len = mine.carry_len;
        memcpy(carry, mine.carry, carry_len);
    }
    save_match(1, mismatch);
    if (from_peer && !left && ((carry_len == 0 && mine.carry_len > 0) || !replay_carry_check(carry, carry_len))) {
        /* what the other side says the game's state was is not one it can have (an empty one, when this game has a state
           to carry, is one of those): nothing of it is applied */
        host_log("NETPLAY_DESYNC match %d: the other side's carried state is not sound (%u bytes); refused",
                 ns.match_no, (unsigned)carry_len);
        return series_end("THE OTHER PLAYER SENT DATA THE GAME CANNOT HAVE");
    }
    if (left) {
        if (ns.mode == GG_MODE_P2P) {
            ns.lingering = 1;
            ns.linger_ms = ns.linger_sent_ms = gg_now_ms();
            snprintf(ns.linger_why, sizeof ns.linger_why, "%s", "A PLAYER QUIT");
            return 1;       /* the READY is repeated over the next frames until acknowledged */
        }
        return series_end("A PLAYER QUIT");
    }
    return next_match(carry, carry_len);
}

/* the match has ended and its end is final: the game waits (GGPO keeps running, so the inputs still reach the other
   side) until the other side's READY comes, repeating ours */
static int barrier_step(void) {
    uint32_t now = gg_now_ms();
    if (!gg.barrier) {
        gg.barrier = 1;
        gg.barrier_ms = now;
        ns.peer_has_mine = 0;
        host_log("NETMATCH: match %d ends at frame %d (%s); waiting for the other side", ns.match_no, gg.cand_frame,
                 gg.cand_kind == MATCH_END_LEFT ? "the game was left" : "back at the select");
        if (ns.mode == GG_MODE_SYNCTEST) {
            ready_make(&gg.peer_ready, 1);      /* alone, the other side says the same */
            gg.got_ready = 1;
        } else {
            send_ready(gg.got_ready);
        }
    } else if (ns.mode == GG_MODE_P2P && now - gg.ready_ms >= 100u) {
        send_ready(gg.got_ready);
    }
    if (gg.got_ready) {
        return match_done();
    }
    if (now - gg.barrier_ms > 10000u) {
        host_log("NETMATCH: the other side did not answer in 10 s");
        return on_disconnect("THE OTHER PLAYER STOPPED ANSWERING");
    }
#ifdef _WIN32
    Sleep(1);
#endif
    return 1;
}

#define AGREE_MAX_MS 10000u     /* how long the other side's layout may take; a build before it was told sends none */

/* the two games are in step and wait for each other's layout, with no frame run */
static int agree_step(void) {
    uint32_t now = gg_now_ms();
    if (ns.agree_ms == 0) ns.agree_ms = now;
    if (ns.peer_layout >= 0) {
        int me = my_idx();
        if (agree(me == 0 ? ns.layout : ns.peer_layout, me == 0 ? ns.peer_layout : ns.layout)) return 1;
        host_log("ggpo_glue: the other side's select layout is %d, which the game does not have; refused", ns.peer_layout);
        return on_disconnect("THE OTHER PLAYER SENT DATA THE GAME CANNOT HAVE");
    }
    if (now - ns.agree_ms > AGREE_MAX_MS) {
        host_log("ggpo_glue: the other side did not say its select layout in 10 s");
        return on_disconnect("THE OTHER PLAYER RUNS ANOTHER VERSION OF THE GAME");
    }
#ifdef _WIN32
    Sleep(1);
#endif
    return 1;
}

/* a test's scripted players: each match's answers at the prompt (0 REMATCH, 1 CHARACTER SELECT, 2 QUIT, -1 none) */
static const int bot_choice[3][2] = { { 0, 0 }, { 1, 0 }, { 2, -1 } };

/* a test: MVC2_NET_TEST_AHEAD=1 puts this side in the state of a peer that is ahead by the whole prediction window when
   the match ends: once the game has reached the match's end (the candidate frame), its input wait is answered "the
   prediction window is full", as it would be for an input the other side, already at the barrier, never sends. The
   wait has to end at the barrier as soon as the end is final: the check at the top of the step is skipped while
   it holds, so the barrier is reached from that wait alone */
static int test_hold_at_end(void) {
    static int on = -1;
    if (on < 0) on = host_env_str("MVC2_NET_TEST_AHEAD") != NULL ? 1 : 0;
    return on && gg.track && gg.cand_frame >= 0 && !gg.barrier;
}

int ggpo_glue_step_frame(uint32_t local_p1_jvs, uint32_t local_p2_jvs) {
    uint16_t local16[2];
    uint16_t synced[2] = { 0, 0 };
    int disconnect_flags = 0;
    HOST_INPUT in;
    GGPOErrorCode err;
    uint32_t wait_start;

    if (!gg.active || ns.ended) return 0;
    if (ns.lingering) return linger_step();
    if (gg.disconnected) return on_disconnect("CONNECTION LOST");

    /* Decay smooth clock-drift micro-pacing toward 1.0 */
    if (!host_is_headless()) {
        if (gg.pace_ticks_left > 0) {
            pace_set_rate_scale(1.0 + gg.pace_delta);
            gg.pace_ticks_left--;
        } else {
            pace_set_rate_scale(1.0);
        }
    }

    net_transport_tick();
    ggpo_idle(gg.session, 0);
    drain_peer_checksums();
    ctrl_pump();
    if (gg.disconnected) return on_disconnect("CONNECTION LOST");

    if (gg.track && (gg.barrier || (end_is_final() && !test_hold_at_end()))) {
        return barrier_step();
    }

    if (!gg.synchronized) {
        if (gg_now_ms() - gg.init_start_ms > 20000u) {
            host_log("ggpo_glue: synchronization timed out after 20s");
            return on_disconnect("COULD NOT CONNECT TO THE OTHER PLAYER");
        }
#ifdef _WIN32
        Sleep(1);
#endif
        return 1;
    }
    if (gg.mode == GG_MODE_P2P && !ns.agreed) return agree_step();

    {
        /* a test: --net-test-desync N flips a byte of this side's RAM once at the match 1's frame N, so the peers differ */
        static int inject_n = -2;
        if (inject_n == -2) {
            const char* v = cli_get_opt("net-test-desync");
            inject_n = v != NULL ? atoi(v) : -1;
        }
        if (inject_n > 0 && ns.match_no == 1 && gg.forward_frames == inject_n) {
            volatile uint8_t* b = (volatile uint8_t*)(uintptr_t)(MVC2_RAM_BASE + 0x2E0000u);
            *b = (uint8_t)(*b ^ 0x5Au);
            host_log("NETMATCH: test desync injected at match 1 frame %d", inject_n);
            inject_n = -1;
        }
    }

    if (ns.bot) {
        MVC2_MATCH_INFO mi;
        int have = match_rec_info(&mi);
        int m = ns.match_no > 2 ? 2 : ns.match_no;
        match_bot_inputs(&gg.bot, have ? &mi : NULL, bot_choice[m][0], bot_choice[m][1], m == 2,
                         &local16[0], &local16[1]);
    } else if (gg.scripted_inputs) {
        replay_scripted_match_inputs(gg.forward_frames, &local16[0], &local16[1]);
    } else {
        local16[0] = net_pack_input(local_p1_jvs);
        local16[1] = net_pack_input(local_p2_jvs);
    }

    if (gg.mode == GG_MODE_SYNCTEST) {
        ggpo_add_local_input(gg.session, gg.players[0], &local16[0], sizeof local16[0]);
        ggpo_add_local_input(gg.session, gg.players[1], &local16[1], sizeof local16[1]);
    } else if (gg.mode == GG_MODE_P2P) {
        int my = (gg.local_side == 1) ? 0 : 1;
        uint16_t my_in = local16[my];
        wait_start = gg_now_ms();
        for (;;) {
            err = test_hold_at_end() ? GGPO_ERRORCODE_PREDICTION_THRESHOLD
                                     : ggpo_add_local_input(gg.session, gg.players[my], &my_in, sizeof my_in);
            if (err == GGPO_OK) break;
            if (err != GGPO_ERRORCODE_PREDICTION_THRESHOLD) {
                host_log("ggpo_glue: add_local_input failed err=%d", (int)err);
                return on_disconnect("THE NETWORK SESSION FAILED");
            }
            if (gg_now_ms() - wait_start > 15000u || gg.disconnected) {
                host_log("ggpo_glue: prediction barrier timeout");
                return on_disconnect("CONNECTION LOST");
            }
            net_transport_tick();
            ggpo_idle(gg.session, 1);
            drain_peer_checksums();
            ctrl_pump();
            /* this side is ahead of the other by the whole prediction window when the match ends: the other has
               stopped sending (it is at the barrier), so the input this wait is for never comes. The end is final
               once the confirmed frames reach it: go to the barrier from here */
            if (gg.track && (gg.barrier || end_is_final())) {
                if (!gg.barrier) {
                    host_log("NETMATCH: match %d: the end was reached in the prediction wait (%d frames ahead)",
                             ns.match_no, gg.forward_frames - gg.confirmed_frames);
                }
                return barrier_step();
            }
#ifdef _WIN32
            Sleep(1);
#endif
        }
    }

    err = ggpo_synchronize_input(gg.session, synced, sizeof synced, &disconnect_flags);
    if (err == GGPO_ERRORCODE_PREDICTION_THRESHOLD || err == GGPO_ERRORCODE_NOT_SYNCHRONIZED) {
#ifdef _WIN32
        Sleep(1);
#endif
        return 1;
    }
    if (!GGPO_SUCCEEDED(err)) {
        host_log("ggpo_glue: synchronize_input failed err=%d", (int)err);
        return on_disconnect("THE NETWORK SESSION FAILED");
    }

    memset(&in, 0, sizeof in);
    in.player[0] = net_unpack_input(synced[0]);
    in.player[1] = net_unpack_input(synced[1]);
    host_set_input(&in);

    gg.current_rb_depth = 0;
    naomi_run_frame();
    if (!gg.track) {
        replay_rec_note_live((uint32_t)gg.forward_frames + 1u);    /* the match's start and each KO, for its chapters */
    }
    if (!host_is_headless()) {
        sdl_audio_frame();
    } else {
        sdl_audio_step_silent();
    }
    ggpo_advance_frame(gg.session);
    if (gg.current_rb_depth > 0) {
        gg.rollbacks++;
    }
    if (gg.mode == GG_MODE_SYNCTEST && gg.rec_enabled) {
        replay_rec_push_frame(synced[0], synced[1], 0ULL);
    }
    gg.forward_frames++;
    drain_peer_checksums();
    return 1;
}

void ggpo_glue_finish_and_log(void) {
    uint32_t sent = 0, recv = 0, relayed = 0, dropped = 0;
    int frames, rollbacks, desyncs, confirmed;
    uint32_t cs_sent, cs_verified;
    if (!gg.active) return;

    /* Allow final frames & 60f peer checksums to confirm before closing session */
    if (gg.mode == GG_MODE_P2P && !gg.disconnected && !ns.ended && gg.session != NULL) {
        uint32_t start = gg_now_ms();
        while ((gg.confirmed_frames < gg.forward_frames || gg.cs_verified < gg.cs_sent) &&
               (gg_now_ms() - start) < 2500u && !gg.disconnected) {
            net_transport_tick();
            ggpo_idle(gg.session, 2);
            drain_peer_checksums();
            ctrl_pump();
#ifdef _WIN32
            Sleep(2);
#endif
        }
        /* Extra 200ms courtesy tail so peer also receives final ACK/checksum */
        start = gg_now_ms();
        while ((gg_now_ms() - start) < 200u && !gg.disconnected) {
            net_transport_tick();
            ggpo_idle(gg.session, 2);
            drain_peer_checksums();
            ctrl_pump();
#ifdef _WIN32
            Sleep(2);
#endif
        }
    }

    net_transport_stats(&sent, &recv, &relayed, &dropped);
    frames = ns.acc_frames + gg.forward_frames;
    rollbacks = ns.acc_rollbacks + gg.rollbacks;
    desyncs = ns.acc_desyncs + gg.desyncs;
    cs_sent = ns.acc_cs_sent + gg.cs_sent;
    cs_verified = ns.acc_cs_verified + gg.cs_verified;
    confirmed = ns.ended ? frames : ns.acc_frames + gg.confirmed_frames;
    last_exit_code = (desyncs == 0 && !gg.disconnected && frames > 0) ? 0 : 1;
    if (gg.mode == GG_MODE_SYNCTEST) {
        host_log("SYNCTEST PASS frames=%d check_distance=%d rollbacks=%d mismatches=%d",
                 frames, gg.check_distance, rollbacks, desyncs);
    } else if (gg.mode == GG_MODE_P2P) {
        if (last_exit_code == 0 && confirmed >= frames) {
            host_log("NETPLAY_P2P PASS side=%d frames=%d confirmed=%d checks=%u/%u rollbacks=%d relayed=%u dropped=%u desyncs=0 matches=%d",
                     gg.local_side, frames, confirmed, cs_verified, cs_sent, rollbacks, relayed, dropped,
                     ns.tracked ? saved_count : 0);
        } else {
            last_exit_code = 1;
            host_log("NETPLAY_P2P FAIL side=%d frames=%d confirmed=%d checks=%u/%u disconnected=%d desyncs=%d",
                     gg.local_side, frames, confirmed, cs_verified, cs_sent, gg.disconnected, desyncs);
        }
    } else if (gg.mode == GG_MODE_SPECTATE) {
        host_log("NETPLAY_SPECTATE PASS frames=%d desyncs=%d", frames, desyncs);
    }

    finish_recording();
    ggpo_glue_stop();
}

int ggpo_glue_exit_code(void) {
    return last_exit_code;
}

void ggpo_glue_get_status(GGPO_GLUE_STATUS* out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    out->active = gg.active;
    out->synchronized = gg.synchronized;
    out->mode = gg.mode;
    out->local_side = gg.local_side;
    out->rollback_frames = gg.current_rb_depth;
    out->total_rollbacks = gg.rollbacks;
    out->frames_run = gg.forward_frames;
    out->confirmed_frames = gg.confirmed_frames;
    out->desync_count = gg.desyncs;
    out->using_relay = net_transport_using_relay();
    out->disconnected = gg.disconnected;
    if (gg.active && gg.mode == GG_MODE_P2P && gg.synchronized && gg.session != NULL) {
        GGPONetworkStats st;
        int remote_idx = (gg.local_side == 1) ? 1 : 0;
        memset(&st, 0, sizeof st);
        if (ggpo_get_network_stats(gg.session, gg.players[remote_idx], &st) == GGPO_OK) {
            out->ping_ms = st.network.ping;
        }
    }
}

int ggpo_glue_init_from_cli(void) {
    const char* sync_opt = cli_get_opt("synctest");
    const char* sync_env = host_env_str("MVC2_SYNCTEST");
    const char* p2p_side = cli_get_opt_n("p2p", 0);
    const char* p2p_port = cli_get_opt_n("p2p", 1);
    const char* p2p_peer = cli_get_opt_n("p2p", 2);
    const char* spec_port = cli_get_opt_n("spectate", 0);
    const char* spec_host = cli_get_opt_n("spectate", 1);
    const char* rec = cli_get_opt("record");
    const char* seed_opt = cli_get_opt("match-seed");
    uint32_t seed = seed_opt ? (uint32_t)strtoul(seed_opt, NULL, 0) : 0x12345678u;
    if (!seed_opt && cli_get_opt("seed")) {
        seed = (uint32_t)strtoul(cli_get_opt("seed"), NULL, 0);
    }

    if (sync_opt != NULL || sync_env != NULL) {
        int dist = sync_opt ? atoi(sync_opt) : atoi(sync_env);
        if (dist <= 0) dist = 1;
        return ggpo_glue_start_synctest(dist, rec, seed) ? 1 : -1;
    }

    if (p2p_side != NULL && p2p_port != NULL && p2p_peer != NULL) {
        int side = atoi(p2p_side);
        uint16_t lport = (uint16_t)atoi(p2p_port);
        const char* relay = cli_get_opt("relay");
        const char* tok_opt = cli_get_opt("relay-token");
        const char* delay_opt = cli_get_opt("delay");
        uint32_t tok = tok_opt ? (uint32_t)strtoul(tok_opt, NULL, 0) : 0x4D564332u;
        int delay = delay_opt ? atoi(delay_opt) : 1;
        int force_relay = cli_has_flag("force-relay");
        const char* net_name = cli_get_opt("net-name");
        if (net_name != NULL || cli_has_flag("net-bot")) {
            /* the tests' way into a recorded, named session: --net-name is typed into the side's name box, and
               --net-bot plays whole matches */
            GGPO_GLUE_OPTS o;
            ggpo_glue_opts_default(&o);
            o.bot = cli_has_flag("net-bot");
            o.record = rec != NULL;
            if (rec != NULL) snprintf(o.record_path, sizeof o.record_path, "%s", rec);
            if (net_name != NULL) vs_names_set(side == 1 ? 0 : 1, net_name);
            ggpo_glue_set_opts(&o);
        }
        return ggpo_glue_start_p2p(side, lport, p2p_peer, relay, tok, force_relay,
                                   delay, seed, cli_get_opt("patch"), rec) ? 1 : -1;
    }

    if (spec_port != NULL && spec_host != NULL) {
        uint16_t lport = (uint16_t)atoi(spec_port);
        return ggpo_glue_start_spectate(lport, spec_host, seed, cli_get_opt("patch"), rec) ? 1 : -1;
    }

    return 0;
}
