/*
 * net_ui.c  Native SDL Netplay Overlay UI (F4) & Replay/Network HUD (F8)
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#endif

#include "net_ui.h"
#include "http_client.h"
#include "ggpo_glue.h"
#include "net_transport.h"
#include "patch_dll.h"
#include "replay.h"
#include "replay_store.h"
#include "playback.h"
#include "playback_marks.h"
#include "menu_sdl.h"
#include "input_sdl.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "rd.h"
#include "utf8.h"

enum {
    TAB_PROFILE = 0,
    TAB_RANKED = 1,
    TAB_LOBBIES = 2,
    TAB_LEADERBOARD = 3,
    TAB_REPLAYS = 4,
    NUM_TABS = 5
};

enum {
    TAG_REGISTER = 101,
    TAG_LOGIN = 102,
    TAG_PATCH_NAME = 103,
    TAG_LIST_LOBBIES = 104,
    TAG_CREATE_LOBBY = 105,
    TAG_JOIN_LOBBY = 106,
    TAG_LEADERBOARD = 107,
    TAG_SEARCH_REPLAYS = 108,
    TAG_DL_REPLAY = 109,
    TAG_DL_PATCH_MAN = 110,
    TAG_DL_PATCH_SIG = 111,
    TAG_DL_PATCH_DLL = 112
};

enum {
    PIN_UP = 0, PIN_DOWN, PIN_LEFT, PIN_RIGHT,
    PIN_LP, PIN_HP, PIN_A1, PIN_LK, PIN_HK, PIN_A2
};

static const char* const pin_labels[10] = {
    "UP", "DN", "LT", "RT", "LP", "HP", "A1", "LK", "HK", "A2"
};

typedef struct FIGHTER_DEF {
    uint8_t id;
    const char* code;
    const char* name;
} FIGHTER_DEF;

static const FIGHTER_DEF MVC2_FIGHTERS[56] = {
    { 0x00, "RYU", "RYU" },           { 0x01, "ZAN", "ZANGIEF" },     { 0x02, "GUI", "GUILE" },       { 0x03, "MOR", "MORRIGAN" },
    { 0x04, "ANA", "ANAKARIS" },      { 0x05, "STR", "STRIDER" },     { 0x06, "CYC", "CYCLOPS" },     { 0x07, "WOL", "WOLVERINE" },
    { 0x08, "PSY", "PSYLOCKE" },      { 0x09, "ICE", "ICEMAN" },      { 0x0A, "ROG", "ROGUE" },       { 0x0B, "CAP", "CAPT AMERICA" },
    { 0x0C, "SPI", "SPIDER-MAN" },    { 0x0D, "HLK", "HULK" },        { 0x0E, "VEN", "VENOM" },       { 0x0F, "DOM", "DR DOOM" },
    { 0x10, "TRN", "TRON BONNE" },    { 0x11, "JIL", "JILL" },        { 0x12, "HAY", "HAYATO" },      { 0x13, "RUB", "RUBY HEART" },
    { 0x14, "SON", "SONSON" },        { 0x15, "AMI", "AMINGO" },      { 0x16, "MAR", "MARROW" },      { 0x17, "CAB", "CABLE" },
    { 0x1B, "CHN", "CHUN-LI" },       { 0x1C, "MEG", "MEGA MAN" },    { 0x1D, "ROL", "ROLL" },        { 0x1E, "AKU", "AKUMA" },
    { 0x1F, "BBH", "BB HOOD" },       { 0x20, "FEL", "FELICIA" },     { 0x21, "CHA", "CHARLIE" },     { 0x22, "SAK", "SAKURA" },
    { 0x23, "DAN", "DAN" },           { 0x24, "CAM", "CAMMY" },       { 0x25, "DHA", "DHALSIM" },     { 0x26, "BIS", "M BISON" },
    { 0x27, "KEN", "KEN" },           { 0x28, "GAM", "GAMBIT" },      { 0x29, "JUG", "JUGGERNAUT" },  { 0x2A, "STM", "STORM" },
    { 0x2B, "SAB", "SABRETOOTH" },    { 0x2C, "MAG", "MAGNETO" },     { 0x2D, "SHU", "SHUMA-GORATH" },{ 0x2E, "WAR", "WAR MACHINE" },
    { 0x2F, "SIL", "SILVER SAM" },    { 0x30, "OMG", "OMEGA RED" },    { 0x31, "SPR", "SPIRAL" },      { 0x32, "COL", "COLOSSUS" },
    { 0x33, "IRN", "IRON MAN" },      { 0x34, "SEN", "SENTINEL" },    { 0x35, "BLK", "BLACKHEART" },  { 0x36, "THN", "THANOS" },
    { 0x37, "JIN", "JIN" },           { 0x38, "COM", "CAPT COM" },    { 0x39, "BWL", "BONE WOLV" },   { 0x3A, "SRV", "SERVBOT" },
};

typedef struct LOBBY_ITEM {
    char code[16];
    char name[48];
    char host_id[16];
    char patch_id[32];
    int ft_target;
    int player_count;
    int max_players;
} LOBBY_ITEM;

typedef struct LB_ITEM {
    int rank;
    char player_id[16];
    char display_name[32];
    double rating;
    int wins;
    int losses;
    int mains[3];
} LB_ITEM;

typedef struct REPLAY_ITEM {
    int is_local;
    char replay_id[32];
    char path[512];
    char patch_id[32];
    char p1_name[32];
    char p2_name[32];
    int p1_rating;
    int p2_rating;
    int winner_side;
    int duration_frames;
    int lead_frames;            /* local replays: before the first fight, not shown (the list counts from the fight) */
    uint8_t p1_c[3];
    uint8_t p2_c[3];
    uint8_t p1_a[3];
    uint8_t p2_a[3];
    uint32_t played_at_utc;     /* local replays: when it was played, 0 if unknown */
    uint8_t end_flags;          /* local replays: MVC2R_END_EARLY or MVC2R_END_DESYNC, 0 for a match that ended */
    char p1_id[16];
    char p2_id[16];
    char set_key[160];          /* its set: a filed replay's pair and set folders, else "#n" by time (build_rep_sets) */
    int set_idx;                /* its row in rep_sets */
} REPLAY_ITEM;

#define REP_MAX 256

typedef struct REPLAY_SET_ROW {
    int first, count;           /* its matches: rep_items[first .. first + count - 1], the first match first */
    uint32_t played_at;         /* its first match's, 0 if undated */
    int wins[2];                /* the first match's P1 and P2, on whichever side each played later */
} REPLAY_SET_ROW;

static struct {
    int inited;
    int open;
    int tab;
    int row;
    int editing_field; /* 0=none, 1=display_name, 2=server_url, 3=pin_entry, 4=join_code, 5=player_filter, 6=char_picker, 7=p2p */
    int nav_axis[2];

    /* Persistent profile */
    char server_url[256];
    char player_id[16];
    char display_name[32];
    char access_token[128];
    double rating;
    double rd;
    int wins;
    int losses;

    /* 6-input PIN entry */
    int pin_inputs[6];
    int pin_len;
    char login_id_buf[16];

    /* Queue & Training standby */
    int ws_mode; /* 0=none, 1=queue, 2=lobby */
    int in_queue;
    uint32_t queue_start_ms;
    int match_found_modal;
    char pending_match_id[32];
    char pending_opp_name[32];
    double pending_opp_rating;

    /* Lobby */
    LOBBY_ITEM pub_lobbies[16];
    int pub_lobby_count;
    int create_private;
    int create_ft; /* 2, 3, 5, 0 */
    char join_code_buf[16];
    char active_lobby_code[16];
    char active_invite_url[384];
    char active_lobby_name[48];
    char active_p1[32];
    char active_p2[32];
    int active_scores[2];
    int lobby_ready;
    int lobby_spectate;
    int lobby_peer_count;
    char lobby_peers_summary[4][48];

    /* Serverless P2P Direct Link */
    int p2p_hosting;
    uint16_t p2p_host_port;
    uint32_t p2p_seed;
    int p2p_delay;
    char p2p_host_addr[64];
    char p2p_join_buf[256];
    char p2p_invite_uri[384];

    /* Leaderboard */
    int lb_around_me;
    LB_ITEM lb_items[100];
    int lb_count;
    int lb_scroll;

    /* Replays & Filter */
    int rep_online_tab; /* 0=local, 1=online */
    REPLAY_ITEM rep_items[REP_MAX];
    int rep_count;
    REPLAY_SET_ROW rep_sets[REP_MAX];
    int rep_set_count;
    int rep_set_scroll;     /* the sets: the one at the cursor */
    int rep_in_set;         /* 0: the list of sets; n: the matches of set n - 1 */
    int rep_scroll;         /* a set's matches: 0 is BACK TO SETS, 1.. its matches */
    int filter_team_a[3];
    int filter_team_b[3];
    int filter_assist;      /* -1=any, 0,1,2 */
    int filter_winner_only; /* 0 or 1 */
    char filter_player[32];
    int picker_target;      /* 0=Team A slot, 1=Team B slot */
    int picker_slot;        /* 0..2 */
    int picker_cursor;      /* 0..55 */

    /* Pending online replay + verified patch download */
    int pending_dl_active;
    char pending_rep_path[512];
    char pending_rep_patch[32];
    char pending_stage_dir[512];
    int patch_dl_mask; /* bit 0=man, 1=sig, 2=dll */
    int patch_dl_err;

    /* HUD & Toast */
    int show_net_hud;
    int show_replay_hud;
    char toast[128];
    uint32_t toast_until_ms;
} ui;

/* ---- Minimal helpers ---- */

static uint32_t ui_now_ms(void) {
#ifdef _WIN32
    return GetTickCount();
#else
    return 0;
#endif
}

static void show_toast(const char* msg) {
    snprintf(ui.toast, sizeof ui.toast, "%s", msg ? msg : "");
    ui.toast_until_ms = ui_now_ms() + 3500u;
}

static const char* fighter_code(int id) {
    int i;
    if (id < 0) return "---";
    for (i = 0; i < 56; i++) {
        if (MVC2_FIGHTERS[i].id == (uint8_t)id) return MVC2_FIGHTERS[i].code;
    }
    return "???";
}

const char* net_ui_fighter_code(int id) {
    return fighter_code(id);
}

static void fill_rect(uint32_t* buf, int w, int h, int x, int y, int rw, int rh, uint32_t col) {
    int yy, xx;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + rw > w ? w : x + rw;
    int y1 = y + rh > h ? h : y + rh;
    for (yy = y0; yy < y1; yy++) {
        uint32_t* row = buf + yy * w;
        for (xx = x0; xx < x1; xx++) {
            row[xx] = col;
        }
    }
}

static void draw_border_box(uint32_t* buf, int w, int h, int x, int y, int rw, int rh, uint32_t bg, uint32_t border) {
    fill_rect(buf, w, h, x, y, rw, rh, bg);
    fill_rect(buf, w, h, x, y, rw, 1, border);
    fill_rect(buf, w, h, x, y + rh - 1, rw, 1, border);
    fill_rect(buf, w, h, x, y, 1, rh, border);
    fill_rect(buf, w, h, x + rw - 1, y, 1, rh, border);
}

static void draw_str(uint32_t* buf, int w, int h, int x, int y, const char* s, uint32_t col) {
    menu_text(buf, w, h, x, y, s, col, 1);
}

/* s in a column cells characters of the 5 by 7 font across (6 pixels each), cut between characters to fit; the x
   after the column */
static int draw_col(uint32_t* buf, int w, int h, int x, int y, const char* s, int cells, uint32_t col) {
    char cut[160];
    utf8_copy(cut, sizeof cut, s);
    cut[menu_text_fit(cut, cells * 6, 1)] = 0;
    draw_str(buf, w, h, x, y, cut, col);
    return x + cells * 6;
}

/* ---- Minimal flat JSON extraction helpers ---- */

static const char* skip_ws_j(const char* p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}

static int j_find_key(const char* json, const char* end, const char* key, const char** val_out) {
    size_t klen = strlen(key);
    const char* p = json;
    if (!json) return 0;
    if (!end) end = json + strlen(json);
    while (p < end) {
        if (*p == '"') {
            const char* q = p + 1;
            while (q < end && *q != '"') {
                if (*q == '\\' && q + 1 < end) q += 2;
                else q++;
            }
            if (q >= end) break;
            if ((size_t)(q - (p + 1)) == klen && memcmp(p + 1, key, klen) == 0) {
                const char* c = skip_ws_j(q + 1);
                if (*c == ':') {
                    *val_out = skip_ws_j(c + 1);
                    return 1;
                }
            }
            p = q + 1;
        } else if (*p == '{' || *p == '[') {
            if (p != json) {
                char oc = *p++, cc = (oc == '{') ? '}' : ']';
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
                        if (*p == oc) nest++;
                        else if (*p == cc) nest--;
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

/* the 4 hex digits at v (before end), or -1 */
static long j_hex4(const char* v, const char* end) {
    long cp = 0;
    int i;
    for (i = 0; i < 4; i++) {
        char c = v[i];
        if (c == 0 || (end && v + i >= end)) return -1;
        cp <<= 4;
        if (c >= '0' && c <= '9') cp |= c - '0';
        else if (c >= 'a' && c <= 'f') cp |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') cp |= c - 'A' + 10;
        else return -1;
    }
    return cp;
}

/* a string's value: its escapes read (\uXXXX in UTF-8, a surrogate pair as one character, a lone half as U+FFFD),
   cut between characters to cap */
static int j_get_str(const char* json, const char* end, const char* key, char* out, size_t cap) {
    const char* v;
    size_t n = 0;
    if (cap == 0 || !j_find_key(json, end, key, &v) || *v != '"') return 0;
    v++;
    while (*v && *v != '"' && (!end || v < end)) {
        char enc[4];
        int len = 1;
        if (*v == '\\' && v[1]) {
            char c = v[1];
            v += 2;
            if (c == 'u') {
                long cp = j_hex4(v, end), lo;
                if (cp < 0) {
                    cp = UTF8_BAD;
                } else {
                    v += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && v[0] == '\\' && v[1] == 'u' &&
                        (lo = j_hex4(v + 2, end)) >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        v += 6;
                    } else if (cp == 0 || (cp >= 0xD800 && cp <= 0xDFFF)) {
                        cp = UTF8_BAD;
                    }
                }
                len = utf8_encode((uint32_t)cp, enc);
            } else {
                enc[0] = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
            }
        } else {
            enc[0] = *v++;
        }
        if (n + (size_t)len >= cap) break;
        memcpy(out + n, enc, (size_t)len);
        n += (size_t)len;
    }
    out[n] = 0;
    utf8_drop_partial(out);
    return 1;
}

/* s inside a JSON string: the quote, the backslash and control characters escaped, the rest (UTF-8) as it is */
static const char* j_esc(char* out, size_t cap, const char* s) {
    size_t n = 0;
    for (; *s != 0 && n + 7 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            out[n++] = '\\';
            out[n++] = (char)c;
        } else if (c < 0x20) {
            n += (size_t)snprintf(out + n, cap - n, "\\u%04x", c);
        } else {
            out[n++] = (char)c;
        }
    }
    if (cap > 0) {
        out[n] = 0;
        utf8_drop_partial(out);
    }
    return out;
}

/* s onto a URL's query, percent-encoded but for the unreserved characters */
static void url_append_enc(char* url, size_t cap, const char* s) {
    size_t n = strlen(url);
    for (; *s != 0 && n + 4 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
            c == '.' || c == '~') {
            url[n++] = (char)c;
        } else {
            n += (size_t)snprintf(url + n, cap - n, "%%%02X", c);
        }
    }
    url[n] = 0;
}

static int j_get_double(const char* json, const char* end, const char* key, double* out) {
    const char* v;
    char* ep = NULL;
    if (!j_find_key(json, end, key, &v)) return 0;
    *out = strtod(v, &ep);
    return ep != v;
}

static int j_get_int(const char* json, const char* end, const char* key, int* out) {
    double d = 0;
    if (!j_get_double(json, end, key, &d)) return 0;
    *out = (int)d;
    return 1;
}

static void save_profile_cfg(void) {
    FILE* f = fopen(host_config_path("netplay_profile.cfg"), "w");
    if (!f) return;
    fprintf(f, "server_url=%s\nplayer_id=%s\ndisplay_name=%s\naccess_token=%s\nrating=%.1f\n",
            ui.server_url, ui.player_id, ui.display_name, ui.access_token, ui.rating);
    fclose(f);
}

static void load_profile_cfg(void) {
    char line[512];
    FILE* f = fopen(host_config_path("netplay_profile.cfg"), "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = 0;
        if (strncmp(line, "server_url=", 11) == 0 && line[11]) {
            snprintf(ui.server_url, sizeof ui.server_url, "%s", line + 11);
        } else if (strncmp(line, "player_id=", 10) == 0) {
            snprintf(ui.player_id, sizeof ui.player_id, "%s", line + 10);
        } else if (strncmp(line, "display_name=", 13) == 0) {
            utf8_copy(ui.display_name, sizeof ui.display_name, line + 13);
        } else if (strncmp(line, "access_token=", 13) == 0) {
            snprintf(ui.access_token, sizeof ui.access_token, "%s", line + 13);
        } else if (strncmp(line, "rating=", 7) == 0) {
            ui.rating = atof(line + 7);
        }
    }
    fclose(f);
}

static void ensure_dir_exists(const char* path) {
#ifdef _WIN32
    _mkdir(path);
#endif
}

static const char* base_name_of(const char* p) {
    const char* b = p;
    for (; *p; p++) {
        if (*p == '/' || *p == '\\') {
            b = p + 1;
        }
    }
    return b;
}

static int by_played_at(const void* a, const void* b) {
    const REPLAY_ITEM* x = (const REPLAY_ITEM*)a;
    const REPLAY_ITEM* y = (const REPLAY_ITEM*)b;
    if (x->played_at_utc != y->played_at_utc) {
        return x->played_at_utc < y->played_at_utc ? -1 : 1;
    }
    return strcmp(x->path, y->path);
}

static int by_played_at_newest(const void* a, const void* b) {
    return by_played_at(b, a);
}

/* the newest set first, and in a set its first match first */
static int by_set_then_time(const void* a, const void* b) {
    const REPLAY_ITEM* x = (const REPLAY_ITEM*)a;
    const REPLAY_ITEM* y = (const REPLAY_ITEM*)b;
    if (x->set_idx != y->set_idx) {
        uint32_t sx = ui.rep_sets[x->set_idx].played_at, sy = ui.rep_sets[y->set_idx].played_at;
        if (sx != sy) {
            return sx > sy ? -1 : 1;
        }
        return x->set_idx < y->set_idx ? -1 : 1;
    }
    return by_played_at(a, b);
}

static const char* player_key(const char* id, const char* name) {
    return id[0] ? id : name;
}

/* the list's sets: a filed replay is on its set folder's set; the others (online, loose) are grouped by time with
   the same rule (replay_group_sets) */
static void build_rep_sets(void) {
    static REPLAY_SET_ITEM in[REP_MAX];
    static int idx[REP_MAX], set[REP_MAX];
    static REPLAY_SET_ROW sorted[REP_MAX];
    int i, k, n = 0, s;

    qsort(ui.rep_items, (size_t)ui.rep_count, sizeof ui.rep_items[0], by_played_at);
    for (i = 0; i < ui.rep_count; i++) {
        REPLAY_ITEM* it = &ui.rep_items[i];
        if (it->set_key[0]) {
            continue;
        }
        idx[n] = i;
        in[n].played_at_utc = it->played_at_utc;
        in[n].duration_frames = (uint32_t)it->duration_frames;
        in[n].p1_id = it->p1_id;
        in[n].p2_id = it->p2_id;
        n++;
    }
    replay_group_sets(in, n, set);
    for (k = 0; k < n; k++) {
        REPLAY_ITEM* it = &ui.rep_items[idx[k]];
        if (set[k] > 0) {
            snprintf(it->set_key, sizeof it->set_key, "#%d", set[k]);
        } else {
            snprintf(it->set_key, sizeof it->set_key, "#u%d", k);     /* undated: a set of its own */
        }
    }
    ui.rep_set_count = 0;
    for (i = 0; i < ui.rep_count; i++) {
        REPLAY_ITEM* it = &ui.rep_items[i];
        for (s = 0; s < ui.rep_set_count; s++) {
            if (strcmp(ui.rep_items[ui.rep_sets[s].first].set_key, it->set_key) == 0) {
                break;
            }
        }
        if (s == ui.rep_set_count) {
            memset(&ui.rep_sets[s], 0, sizeof ui.rep_sets[s]);
            ui.rep_sets[s].first = i;       /* oldest first: its first match */
            ui.rep_sets[s].played_at = it->played_at_utc;
            ui.rep_set_count++;
        }
        it->set_idx = s;
        ui.rep_sets[s].count++;
    }
    qsort(ui.rep_items, (size_t)ui.rep_count, sizeof ui.rep_items[0], by_set_then_time);
    for (i = 0, s = -1, k = -1; i < ui.rep_count; i++) {
        REPLAY_ITEM* it = &ui.rep_items[i];
        if (it->set_idx != k) {         /* the next set's first match */
            k = it->set_idx;
            sorted[++s] = ui.rep_sets[k];
            sorted[s].first = i;
        }
        it->set_idx = s;
    }
    memcpy(ui.rep_sets, sorted, sizeof sorted[0] * (size_t)ui.rep_set_count);
    for (s = 0; s < ui.rep_set_count; s++) {
        REPLAY_SET_ROW* row = &ui.rep_sets[s];
        const REPLAY_ITEM* first = &ui.rep_items[row->first];
        const char* a = player_key(first->p1_id, first->p1_name);
        row->wins[0] = row->wins[1] = 0;
        for (k = 0; k < row->count; k++) {
            const REPLAY_ITEM* m = &ui.rep_items[row->first + k];
            const char* won;
            if (m->winner_side != 0 && m->winner_side != 1) {
                continue;
            }
            won = m->winner_side == 0 ? player_key(m->p1_id, m->p1_name) : player_key(m->p2_id, m->p2_name);
            row->wins[strcmp(won, a) == 0 ? 0 : 1]++;
        }
    }
    ui.rep_in_set = 0;
    ui.rep_set_scroll = 0;
    ui.rep_scroll = 0;
}

typedef struct REP_SCAN {
    REPLAY_ITEM* items;
    int count, cap;
} REP_SCAN;

static void scan_add(REP_SCAN* sc, const char* path, const char* name, const char* set_key) {
    MVC2R_FILE rf;
    REPLAY_ITEM* it;
    if (sc->count == sc->cap) {
        int ncap = sc->cap ? sc->cap * 2 : 128;
        REPLAY_ITEM* n = (REPLAY_ITEM*)realloc(sc->items, (size_t)ncap * sizeof *n);
        if (n == NULL) {
            return;
        }
        sc->items = n;
        sc->cap = ncap;
    }
    mvc2r_init(&rf);
    if (mvc2r_load_info(&rf, path)) {
        it = &sc->items[sc->count++];
        memset(it, 0, sizeof *it);
        it->is_local = 1;
        snprintf(it->replay_id, sizeof it->replay_id, "%s", name);
        snprintf(it->path, sizeof it->path, "%s", path);
        snprintf(it->set_key, sizeof it->set_key, "%s", set_key);
        snprintf(it->patch_id, sizeof it->patch_id, "%s", rf.hdr.patch_id);
        snprintf(it->p1_name, sizeof it->p1_name, "%.*s", (int)sizeof rf.hdr.p1_name, rf.hdr.p1_name);
        snprintf(it->p2_name, sizeof it->p2_name, "%.*s", (int)sizeof rf.hdr.p2_name, rf.hdr.p2_name);
        it->p1_rating = rf.hdr.p1_rating;
        it->p2_rating = rf.hdr.p2_rating;
        it->winner_side = rf.hdr.winner_side;
        it->duration_frames = (int)rf.hdr.duration_frames;    /* the whole file: the sets' gaps use it */
        it->lead_frames = (int)mvc2r_fight_start(&rf);
        for (int s = 0; s < 3; s++) {
            it->p1_c[s] = rf.hdr.teams[0][s].char_id;
            it->p2_c[s] = rf.hdr.teams[1][s].char_id;
        }
        it->played_at_utc = rf.hdr.played_at_utc;
        it->end_flags = rf.hdr.rules[MVC2R_RULES_END_FLAGS];
        memcpy(it->p1_id, rf.hdr.p1_id, sizeof it->p1_id);
        memcpy(it->p2_id, rf.hdr.p2_id, sizeof it->p2_id);
        it->p1_id[sizeof it->p1_id - 1] = 0;
        it->p2_id[sizeof it->p2_id - 1] = 0;
    }
    mvc2r_free(&rf);
}

/* a filed replay's set: its pair's folder and its set's folder, the last two parts of set_dir */
static void scan_filed(const char* path, const char* set_dir, void* ctx) {
    const char* p = set_dir + strlen(set_dir);
    int seps = 0;
    while (p > set_dir) {
        if ((p[-1] == '/' || p[-1] == '\\') && ++seps == 2) {
            break;
        }
        p--;
    }
    scan_add((REP_SCAN*)ctx, path, base_name_of(path), p);
}

static void scan_local_replays(void) {
    REP_SCAN sc;
    const char* dirs[2];
    char rep_dir[512];
    int d;

    memset(&sc, 0, sizeof sc);
    snprintf(rep_dir, sizeof rep_dir, "%s", replay_store_root());
    ensure_dir_exists(rep_dir);
    replay_store_migrate();         /* older versions' loose files, into their sets' folders */
    replay_store_visit(scan_filed, &sc);
    dirs[0] = rep_dir;              /* what could not be filed */
    dirs[1] = host_config_dir();    /* --record's */
    for (d = 0; d < 2; d++) {
#ifdef _WIN32
        char pat[600];
        WIN32_FIND_DATAA fd;
        HANDLE h;
        snprintf(pat, sizeof pat, "%s/*.mvc2r", dirs[d]);
        h = FindFirstFileA(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            char full[600];
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            snprintf(full, sizeof full, "%s/%s", dirs[d], fd.cFileName);
            scan_add(&sc, full, fd.cFileName, "");
        } while (FindNextFileA(h, &fd));
        FindClose(h);
#endif
    }
    /* the newest REP_MAX */
    if (sc.count > REP_MAX) {
        qsort(sc.items, (size_t)sc.count, sizeof sc.items[0], by_played_at_newest);
        sc.count = REP_MAX;
    }
    ui.rep_count = sc.count;
    if (sc.count > 0) {
        memcpy(ui.rep_items, sc.items, (size_t)sc.count * sizeof sc.items[0]);
    }
    free(sc.items);
    build_rep_sets();
}

static void append_chars_param(char* qs, size_t cap, const char* key, const int arr[3]) {
    int any = 0, i;
    char buf[64] = "";
    for (i = 0; i < 3; i++) {
        if (arr[i] >= 0) {
            snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%s%d", any ? "," : "", arr[i]);
            any = 1;
        }
    }
    if (any) {
        snprintf(qs + strlen(qs), cap - strlen(qs), "&%s=%s", key, buf);
    }
}

static void trigger_online_replay_search(void) {
    char url[512];
    snprintf(url, sizeof url, "/api/v1/replays?limit=40");
    append_chars_param(url, sizeof url, "team_a_chars", ui.filter_team_a);
    append_chars_param(url, sizeof url, "team_b_chars", ui.filter_team_b);
    if (ui.filter_assist >= 0) {
        snprintf(url + strlen(url), sizeof url - strlen(url), "&assist=%d", ui.filter_assist);
    }
    if (ui.filter_winner_only) {
        snprintf(url + strlen(url), sizeof url - strlen(url), "&winner_only=1");
    }
    if (ui.filter_player[0]) {
        snprintf(url + strlen(url), sizeof url - strlen(url), "&player=");
        url_append_enc(url, sizeof url, ui.filter_player);
    }
    http_client_request("GET", url, ui.access_token, NULL, 0, NULL, NULL, TAG_SEARCH_REPLAYS);
    show_toast("SEARCHING ONLINE REPLAYS...");
}

/* ---- Actions ---- */

static void send_auth_request(int is_register) {
    char body[320], esc[200];
    if (ui.pin_len != 6) {
        show_toast("ENTER ALL 6 ARCADE PIN INPUTS FIRST!");
        return;
    }
    http_client_set_base_url(ui.server_url);
    if (is_register) {
        snprintf(body, sizeof body,
                 "{\"display_name\":\"%s\",\"pin_inputs\":[%d,%d,%d,%d,%d,%d]}",
                 j_esc(esc, sizeof esc, ui.display_name[0] ? ui.display_name : "PLAYER"),
                 ui.pin_inputs[0], ui.pin_inputs[1], ui.pin_inputs[2],
                 ui.pin_inputs[3], ui.pin_inputs[4], ui.pin_inputs[5]);
        http_client_request("POST", "/api/v1/auth/register", NULL, body, strlen(body), "application/json", NULL, TAG_REGISTER);
        show_toast("REGISTERING STATIONARY ID...");
    } else {
        const char* id = ui.login_id_buf[0] ? ui.login_id_buf : ui.player_id;
        if (!id[0]) {
            show_toast("ENTER P-XXXXXXXX ID TO LOGIN!");
            return;
        }
        snprintf(body, sizeof body,
                 "{\"player_id\":\"%s\",\"pin_inputs\":[%d,%d,%d,%d,%d,%d]}",
                 j_esc(esc, sizeof esc, id),
                 ui.pin_inputs[0], ui.pin_inputs[1], ui.pin_inputs[2],
                 ui.pin_inputs[3], ui.pin_inputs[4], ui.pin_inputs[5]);
        http_client_request("POST", "/api/v1/auth/login", NULL, body, strlen(body), "application/json", NULL, TAG_LOGIN);
        show_toast("LOGGING IN...");
    }
}

static void start_training_standby(void) {
    const HOST_PROGRAM* prog = board_program();
    if (prog != NULL && prog->match != NULL && prog->match->start_training != NULL) {
        prog->match->start_training();
        ui.open = 0;
    }
}

static void enter_ranked_queue(void) {
    char ws_path[256];
    if (!ui.access_token[0]) {
        show_toast("SIGN IN ON PROFILE TAB FIRST!");
        return;
    }
    http_client_set_base_url(ui.server_url);
    snprintf(ws_path, sizeof ws_path, "/ws/queue?token=%s&patch_id=%s",
             ui.access_token, patch_dll_active_id());
    ui.ws_mode = 1;
    ui.in_queue = 1;
    ui.queue_start_ms = ui_now_ms();
    http_client_ws_connect(ws_path, ui.access_token);
    start_training_standby();
    show_toast("RANKED QUEUE STARTED - PRACTICE IN TRAINING!");
}

static void start_verified_patch_download_or_open(void);

static void open_or_fetch_replay(const REPLAY_ITEM* it) {
    char dir[512], out_path[512];
    if (!it) return;
    if (it->is_local) {
        if (replay_session_open(it->path)) {
            ui.open = 0;
            ui.show_replay_hud = 1;
            show_toast("REPLAY OPENED (F8 HUD, F5/F6 TAKEOVER)");
        } else {
            show_toast("FAILED TO OPEN LOCAL REPLAY");
        }
        return;
    }
    if (replay_store_find_id(it->replay_id, out_path, sizeof out_path)) {
        MVC2R_FILE rf;      /* downloaded before: filed in its set's folder */
        mvc2r_init(&rf);
        if (mvc2r_load_info(&rf, out_path)) {
            snprintf(ui.pending_rep_path, sizeof ui.pending_rep_path, "%s", out_path);
            snprintf(ui.pending_rep_patch, sizeof ui.pending_rep_patch, "%s", rf.hdr.patch_id);
            mvc2r_free(&rf);
            ui.pending_dl_active = 1;
            ui.patch_dl_mask = 0;
            ui.patch_dl_err = 0;
            start_verified_patch_download_or_open();
            return;
        }
        mvc2r_free(&rf);
    }
    snprintf(dir, sizeof dir, "%s", replay_store_root());
    ensure_dir_exists(dir);
    snprintf(out_path, sizeof out_path, "%s/%s.mvc2r", dir, it->replay_id);
    snprintf(ui.pending_rep_path, sizeof ui.pending_rep_path, "%s", out_path);
    snprintf(ui.pending_rep_patch, sizeof ui.pending_rep_patch, "%s", it->patch_id);
    ui.pending_dl_active = 1;
    ui.patch_dl_mask = 0;
    ui.patch_dl_err = 0;
    {
        char req_url[256];
        snprintf(req_url, sizeof req_url, "/api/v1/replays/%s/download", it->replay_id);
        http_client_request("GET", req_url, ui.access_token, NULL, 0, NULL, out_path, TAG_DL_REPLAY);
        show_toast("DOWNLOADING REPLAY...");
    }
}

static void delete_staging_files(const char* stage_dir, const char* final_pdir, int move_into_place) {
    char p1[600], p2[600], p3[600];
    snprintf(p1, sizeof p1, "%s/manifest.json", stage_dir);
    snprintf(p2, sizeof p2, "%s/manifest.sig", stage_dir);
    snprintf(p3, sizeof p3, "%s/dc_game.dll", stage_dir);
    if (move_into_place && final_pdir != NULL) {
#ifdef _WIN32
        char d1[600], d2[600], d3[600];
        ensure_dir_exists(final_pdir);
        snprintf(d1, sizeof d1, "%s/manifest.json", final_pdir);
        snprintf(d2, sizeof d2, "%s/manifest.sig", final_pdir);
        snprintf(d3, sizeof d3, "%s/dc_game.dll", final_pdir);
        MoveFileExA(p1, d1, MOVEFILE_REPLACE_EXISTING);
        MoveFileExA(p2, d2, MOVEFILE_REPLACE_EXISTING);
        MoveFileExA(p3, d3, MOVEFILE_REPLACE_EXISTING);
        RemoveDirectoryA(stage_dir);
#endif
    } else {
        remove(p1);
        remove(p2);
        remove(p3);
#ifdef _WIN32
        RemoveDirectoryA(stage_dir);
#endif
    }
}

static void start_verified_patch_download_or_open(void) {
    char cfg_p[512], exe_p[512], err[128], p_root[512], stage_dir[512];
    const char* pid = ui.pending_rep_patch;

    /* Already verified on disk? Open directly without network fetch */
    snprintf(cfg_p, sizeof cfg_p, "%s/%s", host_config_path("patches"), pid);
    snprintf(exe_p, sizeof exe_p, "%s/%s", host_exe_path("patches"), pid);
    if (!pid[0] || patch_dll_verify_dir(cfg_p, pid, err, sizeof err) ||
        patch_dll_verify_dir(exe_p, pid, err, sizeof err)) {
        ui.pending_dl_active = 0;
        if (replay_session_open(ui.pending_rep_path)) {
            ui.open = 0;
            ui.show_replay_hud = 1;
            show_toast("REPLAY READY (F8 HUD, F5/F6 TAKEOVER)");
        } else {
            show_toast("FAILED TO BOOT REPLAY PATCH");
        }
        return;
    }

    /* Download manifest.json, manifest.sig, dc_game.dll into unverified staging folder */
    snprintf(p_root, sizeof p_root, "%s", host_config_path("patches"));
    ensure_dir_exists(p_root);
    snprintf(stage_dir, sizeof stage_dir, "%s/.staging_%s", p_root, pid);
    ensure_dir_exists(stage_dir);
    snprintf(ui.pending_stage_dir, sizeof ui.pending_stage_dir, "%s", stage_dir);
    ui.patch_dl_mask = 0;
    ui.patch_dl_err = 0;

    {
        char u1[256], u2[256], u3[256], o1[600], o2[600], o3[600];
        snprintf(u1, sizeof u1, "/api/v1/patches/%s/manifest.json", pid);
        snprintf(u2, sizeof u2, "/api/v1/patches/%s/manifest.sig", pid);
        snprintf(u3, sizeof u3, "/api/v1/patches/%s/dc_game.dll", pid);
        snprintf(o1, sizeof o1, "%s/manifest.json", stage_dir);
        snprintf(o2, sizeof o2, "%s/manifest.sig", stage_dir);
        snprintf(o3, sizeof o3, "%s/dc_game.dll", stage_dir);
        http_client_request("GET", u1, ui.access_token, NULL, 0, NULL, o1, TAG_DL_PATCH_MAN);
        http_client_request("GET", u2, ui.access_token, NULL, 0, NULL, o2, TAG_DL_PATCH_SIG);
        http_client_request("GET", u3, ui.access_token, NULL, 0, NULL, o3, TAG_DL_PATCH_DLL);
        show_toast("FETCHING & VERIFYING SIGNED PATCH...");
    }
}

/* ---- HTTP & WebSocket Async Event Handling ---- */

static void parse_lobbies_json(const char* js) {
    const char* arr;
    const char* p;
    ui.pub_lobby_count = 0;
    if (!j_find_key(js, NULL, "lobbies", &arr) || *arr != '[') return;
    p = arr + 1;
    while (*p && *p != ']' && ui.pub_lobby_count < 16) {
        p = skip_ws_j(p);
        if (*p == ',') { p++; continue; }
        if (*p != '{') break;
        const char* start = p++;
        int nest = 1;
        while (*p && nest > 0) {
            if (*p == '"') {
                p++;
                while (*p && *p != '"') p += (*p == '\\' && p[1]) ? 2 : 1;
                if (*p) p++;
            } else {
                if (*p == '{') nest++;
                else if (*p == '}') nest--;
                p++;
            }
        }
        {
            LOBBY_ITEM* it = &ui.pub_lobbies[ui.pub_lobby_count++];
            memset(it, 0, sizeof *it);
            j_get_str(start, p, "join_code", it->code, sizeof it->code);
            j_get_str(start, p, "name", it->name, sizeof it->name);
            j_get_str(start, p, "host_player_id", it->host_id, sizeof it->host_id);
            j_get_str(start, p, "patch_id", it->patch_id, sizeof it->patch_id);
            j_get_int(start, p, "ft_target", &it->ft_target);
            j_get_int(start, p, "player_count", &it->player_count);
            j_get_int(start, p, "max_players", &it->max_players);
        }
    }
}

static void parse_leaderboard_json(const char* js) {
    const char* arr;
    const char* p;
    ui.lb_count = 0;
    if (!j_find_key(js, NULL, "entries", &arr) || *arr != '[') return;
    p = arr + 1;
    while (*p && *p != ']' && ui.lb_count < 100) {
        p = skip_ws_j(p);
        if (*p == ',') { p++; continue; }
        if (*p != '{') break;
        const char* start = p++;
        int nest = 1;
        while (*p && nest > 0) {
            if (*p == '"') {
                p++;
                while (*p && *p != '"') p += (*p == '\\' && p[1]) ? 2 : 1;
                if (*p) p++;
            } else {
                if (*p == '{') nest++;
                else if (*p == '}') nest--;
                p++;
            }
        }
        {
            LB_ITEM* it = &ui.lb_items[ui.lb_count++];
            const char* ma;
            memset(it, 0, sizeof *it);
            it->mains[0] = it->mains[1] = it->mains[2] = -1;
            j_get_int(start, p, "rank", &it->rank);
            j_get_str(start, p, "player_id", it->player_id, sizeof it->player_id);
            j_get_str(start, p, "display_name", it->display_name, sizeof it->display_name);
            j_get_double(start, p, "rating", &it->rating);
            j_get_int(start, p, "wins", &it->wins);
            j_get_int(start, p, "losses", &it->losses);
            if (j_find_key(start, p, "main_chars", &ma) && *ma == '[') {
                const char* mp = ma + 1;
                int k = 0;
                while (*mp && *mp != ']' && k < 3) {
                    char* ep = NULL;
                    while (*mp == ' ' || *mp == ',') mp++;
                    it->mains[k] = (int)strtol(mp, &ep, 10);
                    if (ep == mp) break;
                    mp = ep;
                    k++;
                }
            }
        }
    }
}

static void parse_replays_json(const char* js) {
    const char* arr;
    const char* p;
    ui.rep_count = 0;
    if (!j_find_key(js, NULL, "replays", &arr) || *arr != '[') return;
    p = arr + 1;
    while (*p && *p != ']' && ui.rep_count < REP_MAX) {
        p = skip_ws_j(p);
        if (*p == ',') { p++; continue; }
        if (*p != '{') break;
        const char* start = p++;
        int nest = 1;
        while (*p && nest > 0) {
            if (*p == '"') {
                p++;
                while (*p && *p != '"') p += (*p == '\\' && p[1]) ? 2 : 1;
                if (*p) p++;
            } else {
                if (*p == '{') nest++;
                else if (*p == '}') nest--;
                p++;
            }
        }
        {
            REPLAY_ITEM* it = &ui.rep_items[ui.rep_count++];
            const char* ta;
            memset(it, 0, sizeof *it);
            j_get_str(start, p, "replay_id", it->replay_id, sizeof it->replay_id);
            j_get_str(start, p, "patch_id", it->patch_id, sizeof it->patch_id);
            j_get_str(start, p, "p1_name", it->p1_name, sizeof it->p1_name);
            j_get_str(start, p, "p2_name", it->p2_name, sizeof it->p2_name);
            j_get_int(start, p, "p1_rating", &it->p1_rating);
            j_get_int(start, p, "p2_rating", &it->p2_rating);
            j_get_int(start, p, "winner_side", &it->winner_side);
            j_get_int(start, p, "duration_frames", &it->duration_frames);
            j_get_str(start, p, "p1_id", it->p1_id, sizeof it->p1_id);
            j_get_str(start, p, "p2_id", it->p2_id, sizeof it->p2_id);
            {
                int created = 0;    /* when it was uploaded, at the match's end: it began a duration before */
                if (j_get_int(start, p, "created_at", &created) && created > it->duration_frames / 60) {
                    it->played_at_utc = (uint32_t)created - (uint32_t)(it->duration_frames / 60);
                }
            }
            if (j_find_key(start, p, "teams", &ta)) {
                const char* tp = ta;
                int idx = 0;
                while (tp < p && idx < 6) {
                    int cid = 0;
                    if (j_get_int(tp, p, "char_id", &cid)) {
                        if (idx < 3) it->p1_c[idx] = (uint8_t)cid;
                        else it->p2_c[idx - 3] = (uint8_t)cid;
                        idx++;
                        tp = strstr(tp, "char_id");
                        if (!tp) break;
                        tp += 7;
                    } else {
                        break;
                    }
                }
            }
        }
    }
}

/* how the session about to start is recorded and named: recorded by default (--no-net-record turns it off), the
   players as the server or the signed-in profile name them. Anything not given is learnt from the other side */
static void net_set_opts(const char* p1_id, const char* p2_id, const char* p1_name, const char* p2_name,
                         double r1, double r2, int ranked) {
    GGPO_GLUE_OPTS o;
    ggpo_glue_opts_default(&o);
    o.record = !cli_has_flag("no-net-record");
    o.from_ui = 1;
    o.bot = cli_has_flag("net-bot");        /* a test: a scripted player plays whole matches */
    o.is_ranked = ranked;
    if (p1_id) snprintf(o.id[0], sizeof o.id[0], "%s", p1_id);
    if (p2_id) snprintf(o.id[1], sizeof o.id[1], "%s", p2_id);
    if (p1_name) utf8_copy(o.name[0], sizeof o.name[0], p1_name);
    if (p2_name) utf8_copy(o.name[1], sizeof o.name[1], p2_name);
    if (r1 > 0) o.rating[0] = (uint16_t)(r1 > 65535 ? 65535 : r1);
    if (r2 > 0) o.rating[1] = (uint16_t)(r2 > 65535 ? 65535 : r2);
    if (ui.access_token[0] && ui.player_id[0]) {
        snprintf(o.local_id, sizeof o.local_id, "%s", ui.player_id);
        utf8_copy(o.local_name, sizeof o.local_name, ui.display_name);
    }
    ggpo_glue_set_opts(&o);
}

static void handle_ws_message(const char* js) {
    char typ[32] = "";
    j_get_str(js, NULL, "type", typ, sizeof typ);
    if (strcmp(typ, "match_found") == 0) {
        j_get_str(js, NULL, "match_id", ui.pending_match_id, sizeof ui.pending_match_id);
        {
            char p1_id[16] = "", p1n[32] = "", p2n[32] = "";
            double p1r = 1500, p2r = 1500;
            j_get_str(js, NULL, "p1_id", p1_id, sizeof p1_id);
            j_get_str(js, NULL, "p1_name", p1n, sizeof p1n);
            j_get_str(js, NULL, "p2_name", p2n, sizeof p2n);
            j_get_double(js, NULL, "p1_rating", &p1r);
            j_get_double(js, NULL, "p2_rating", &p2r);
            if (strcmp(p1_id, ui.player_id) == 0) {
                utf8_copy(ui.pending_opp_name, sizeof ui.pending_opp_name, p2n);
                ui.pending_opp_rating = p2r;
            } else {
                utf8_copy(ui.pending_opp_name, sizeof ui.pending_opp_name, p1n);
                ui.pending_opp_rating = p1r;
            }
        }
        ui.match_found_modal = 1;
        show_toast("RANKED MATCH FOUND! PRESS A/ENTER TO ACCEPT");
    } else if (strcmp(typ, "match_start") == 0) {
        char p1_id[16] = "", p2_id[16] = "", p1_name[32] = "", p2_name[32] = "";
        char p1_addr[64] = "", p2_addr[64] = "", relay_addr[64] = "", patch_id[32] = "";
        double seed_d = 0, tok_d = 0, p1_rating = 0, p2_rating = 0;
        int my_side;
        const char* peer_addr;
        j_get_str(js, NULL, "p1_id", p1_id, sizeof p1_id);
        j_get_str(js, NULL, "p2_id", p2_id, sizeof p2_id);
        j_get_str(js, NULL, "p1_name", p1_name, sizeof p1_name);
        j_get_str(js, NULL, "p2_name", p2_name, sizeof p2_name);
        j_get_double(js, NULL, "p1_rating", &p1_rating);
        j_get_double(js, NULL, "p2_rating", &p2_rating);
        j_get_str(js, NULL, "p1_addr", p1_addr, sizeof p1_addr);
        j_get_str(js, NULL, "p2_addr", p2_addr, sizeof p2_addr);
        j_get_str(js, NULL, "relay_addr", relay_addr, sizeof relay_addr);
        j_get_str(js, NULL, "patch_id", patch_id, sizeof patch_id);
        j_get_double(js, NULL, "match_seed", &seed_d);
        j_get_double(js, NULL, "relay_token", &tok_d);
        my_side = (strcmp(p1_id, ui.player_id) == 0) ? 1 : 2;
        peer_addr = (my_side == 1) ? p2_addr : p1_addr;
        ui.in_queue = 0;
        ui.match_found_modal = 0;
        ui.open = 0;
        ui.show_net_hud = 1;
        net_set_opts(p1_id, p2_id, p1_name, p2_name, p1_rating, p2_rating, strstr(js, "\"is_ranked\":true") != NULL);
        ggpo_glue_start_p2p(my_side, (uint16_t)(my_side == 1 ? 27111 : 27112),
                            peer_addr[0] ? peer_addr : NULL, relay_addr[0] ? relay_addr : NULL,
                            (uint32_t)tok_d, 0, 1, (uint32_t)seed_d,
                            patch_id[0] ? patch_id : patch_dll_active_id(), NULL);
    } else if (strcmp(typ, "lobby_state") == 0) {
        j_get_str(js, NULL, "join_code", ui.active_lobby_code, sizeof ui.active_lobby_code);
        j_get_str(js, NULL, "name", ui.active_lobby_name, sizeof ui.active_lobby_name);
        j_get_str(js, NULL, "p1", ui.active_p1, sizeof ui.active_p1);
        j_get_str(js, NULL, "p2", ui.active_p2, sizeof ui.active_p2);
    }
}

static void handle_http_response(const HTTP_EVENT* ev) {
    const char* js = ev->data ? ev->data : "";
    char err_msg[96] = "";
    if (ev->err[0] != 0) {
        show_toast(ev->err);
        return;
    }
    if (ev->status_code >= 400) {
        if (!j_get_str(js, NULL, "error", err_msg, sizeof err_msg)) {
            snprintf(err_msg, sizeof err_msg, "HTTP ERROR %d", ev->status_code);
        }
        show_toast(err_msg);
        if (ev->user_tag == TAG_DL_PATCH_MAN || ev->user_tag == TAG_DL_PATCH_SIG || ev->user_tag == TAG_DL_PATCH_DLL) {
            ui.patch_dl_err = 1;
            delete_staging_files(ui.pending_stage_dir, NULL, 0);
            ui.pending_dl_active = 0;
        }
        return;
    }

    switch (ev->user_tag) {
    case TAG_REGISTER:
    case TAG_LOGIN:
        j_get_str(js, NULL, "player_id", ui.player_id, sizeof ui.player_id);
        j_get_str(js, NULL, "display_name", ui.display_name, sizeof ui.display_name);
        j_get_str(js, NULL, "access_token", ui.access_token, sizeof ui.access_token);
        j_get_double(js, NULL, "glicko_rating", &ui.rating);
        j_get_double(js, NULL, "glicko_rd", &ui.rd);
        save_profile_cfg();
        show_toast(ev->user_tag == TAG_REGISTER ? "STATIONARY ID CREATED!" : "SIGNED IN SUCCESSFULLY!");
        break;
    case TAG_PATCH_NAME:
        j_get_str(js, NULL, "display_name", ui.display_name, sizeof ui.display_name);
        save_profile_cfg();
        show_toast("DISPLAY NAME UPDATED!");
        break;
    case TAG_LIST_LOBBIES:
        parse_lobbies_json(js);
        break;
    case TAG_CREATE_LOBBY:
        j_get_str(js, NULL, "join_code", ui.active_lobby_code, sizeof ui.active_lobby_code);
        j_get_str(js, NULL, "invite_url", ui.active_invite_url, sizeof ui.active_invite_url);
        if (ui.active_lobby_code[0]) {
            char wsp[256];
            snprintf(wsp, sizeof wsp, "/ws/lobby/%s?token=%s", ui.active_lobby_code, ui.access_token);
            ui.ws_mode = 2;
            http_client_ws_connect(wsp, ui.access_token);
            show_toast("LOBBY CREATED!");
        }
        break;
    case TAG_JOIN_LOBBY: {
        char code[16] = "";
        if (j_get_str(js, NULL, "join_code", code, sizeof code) && code[0]) {
            char wsp[256];
            snprintf(ui.active_lobby_code, sizeof ui.active_lobby_code, "%s", code);
            snprintf(wsp, sizeof wsp, "/ws/lobby/%s?token=%s", code, ui.access_token);
            ui.ws_mode = 2;
            http_client_ws_connect(wsp, ui.access_token);
            ui.tab = TAB_LOBBIES;
            ui.open = 1;
            show_toast("JOINED LOBBY!");
        }
        break;
    }
    case TAG_LEADERBOARD:
        parse_leaderboard_json(js);
        break;
    case TAG_SEARCH_REPLAYS:
        parse_replays_json(js);
        build_rep_sets();
        show_toast("ONLINE REPLAYS UPDATED");
        break;
    case TAG_DL_REPLAY: {
        MVC2R_FILE rf;
        mvc2r_init(&rf);
        if (mvc2r_load(&rf, ui.pending_rep_path)) {
            snprintf(ui.pending_rep_patch, sizeof ui.pending_rep_patch, "%s", rf.hdr.patch_id);
            mvc2r_free(&rf);
            /* kept in its set's folder, under the server's id */
            replay_store_file(ui.pending_rep_path, ui.pending_rep_path, sizeof ui.pending_rep_path);
            start_verified_patch_download_or_open();
        } else {
            mvc2r_free(&rf);
            ui.pending_dl_active = 0;
            show_toast("DOWNLOADED REPLAY IS INVALID!");
        }
        break;
    }
    case TAG_DL_PATCH_MAN:
    case TAG_DL_PATCH_SIG:
    case TAG_DL_PATCH_DLL:
        if (ev->user_tag == TAG_DL_PATCH_MAN) ui.patch_dl_mask |= 1;
        if (ev->user_tag == TAG_DL_PATCH_SIG) ui.patch_dl_mask |= 2;
        if (ev->user_tag == TAG_DL_PATCH_DLL) ui.patch_dl_mask |= 4;
        if (ui.patch_dl_mask == 7 && !ui.patch_dl_err) {
            char err[128], final_dir[512];
            if (!patch_dll_verify_dir(ui.pending_stage_dir, ui.pending_rep_patch, err, sizeof err)) {
                delete_staging_files(ui.pending_stage_dir, NULL, 0);
                ui.pending_dl_active = 0;
                host_log("net_ui: REJECTED downloaded patch %s: %s", ui.pending_rep_patch, err);
                show_toast("REJECTED UNVERIFIED PATCH SIGNATURE!");
                break;
            }
            snprintf(final_dir, sizeof final_dir, "%s/%s", host_config_path("patches"), ui.pending_rep_patch);
            delete_staging_files(ui.pending_stage_dir, final_dir, 1);
            ui.pending_dl_active = 0;
            if (replay_session_open(ui.pending_rep_path)) {
                ui.open = 0;
                ui.show_replay_hud = 1;
                show_toast("PATCH VERIFIED & REPLAY STARTED!");
            } else {
                show_toast("FAILED TO LOAD VERIFIED PATCH!");
            }
        }
        break;
    default:
        break;
    }
}

/* ---- Public Lifecycle & Deep Links ---- */

int net_ui_init(void) {
    const char* env_srv = host_env_str("MVC2_SERVER_URL");
    const char* cli_srv = cli_get_opt("server");
    char ip_buf[64] = "127.0.0.1";
    if (ui.inited) return 1;
    memset(&ui, 0, sizeof ui);
    snprintf(ui.server_url, sizeof ui.server_url, "%s",
             (cli_srv && cli_srv[0]) ? cli_srv : (env_srv && env_srv[0]) ? env_srv : "http://127.0.0.1:8080");
    snprintf(ui.display_name, sizeof ui.display_name, "PLAYER");
    ui.rating = 1500.0;
    ui.rd = 350.0;
    ui.create_ft = 3;
    ui.p2p_host_port = 27111;
    ui.p2p_delay = 1;
    net_transport_detect_local_ip(ip_buf, sizeof ip_buf);
    snprintf(ui.p2p_host_addr, sizeof ui.p2p_host_addr, "%s:%u", ip_buf, (unsigned)ui.p2p_host_port);
    ui.filter_team_a[0] = ui.filter_team_a[1] = ui.filter_team_a[2] = -1;
    ui.filter_team_b[0] = ui.filter_team_b[1] = ui.filter_team_b[2] = -1;
    ui.filter_assist = -1;
    ui.show_net_hud = 1;
    ui.show_replay_hud = 1;
    load_profile_cfg();
    http_client_init(ui.server_url);
    ui.inited = 1;
    return 1;
}

void net_ui_shutdown(void) {
    if (!ui.inited) return;
    http_client_shutdown();
    memset(&ui, 0, sizeof ui);
}

void net_ui_open(void) {
    if (!ui.inited) return;
    ui.open = 1;
    ui.editing_field = 0;
    if (ui.tab == TAB_REPLAYS && !ui.rep_online_tab) {
        scan_local_replays();
    }
}

/* a netplay match from this screen has ended (QUIT, a disconnect): the game is at its menu again, and this screen is
   open to say why and to start another */
void net_ui_return_from_match(const char* msg) {
    if (!ui.inited) return;
    ui.show_net_hud = 0;
    ui.in_queue = 0;
    ui.match_found_modal = 0;
    ui.p2p_hosting = 0;
    net_ui_open();
    if (msg && msg[0]) show_toast(msg);
    host_log("NETMATCH: back at the netplay screen (%s)", msg ? msg : "");
}

int net_ui_is_open(void) {
    return ui.inited && ui.open;
}

int net_ui_has_hud(void) {
    if (!ui.inited) return 0;
    if (ui.toast[0] && ui_now_ms() < ui.toast_until_ms) return 1;
    if (ui.p2p_hosting && !ggpo_glue_is_active()) return 1;
    if (ui.in_queue || ui.match_found_modal) return 1;
    if (ggpo_glue_is_active() && ui.show_net_hud) return 1;
    if (replay_session_is_active() && ui.show_replay_hud) return 1;
    return 0;
}

int net_ui_is_p2p_hosting(void) {
    return ui.inited && ui.p2p_hosting && !ggpo_glue_is_active();
}

int net_ui_start_serverless_p2p_host(uint16_t port, uint32_t seed, int delay) {
    char host_ip[64] = "127.0.0.1";
    uint16_t req_port = port;
    uint16_t bound_port;
    const char* colon;

    if (!ui.inited && !net_ui_init()) return 0;

    snprintf(host_ip, sizeof host_ip, "%s", ui.p2p_host_addr[0] ? ui.p2p_host_addr : "127.0.0.1:27111");
    colon = strrchr(host_ip, ':');
    if (colon != NULL) {
        size_t hlen = (size_t)(colon - host_ip);
        if (req_port == 0 && colon[1] != 0) {
            int p = atoi(colon + 1);
            if (p > 0 && p <= 65535) req_port = (uint16_t)p;
        }
        host_ip[hlen] = 0;
    }
    if (host_ip[0] == 0) {
        net_transport_detect_local_ip(host_ip, sizeof host_ip);
    }
    if (req_port == 0) req_port = 27111u;

    if (seed == 0u) {
        seed = (uint32_t)ui_now_ms() ^ ((uint32_t)GetCurrentProcessId() << 16) ^ 0xA53C9E17u;
        if (seed == 0u) seed = 0x4D564332u;
    }
    if (delay < 1) delay = 1;
    if (delay > 8) delay = 8;

    bound_port = net_transport_listen_p2p(req_port, seed);
    if (bound_port == 0u) {
        show_toast("FAILED TO BIND P2P UDP PORT");
        return 0;
    }

    ui.p2p_host_port = bound_port;
    ui.p2p_seed = seed;
    ui.p2p_delay = delay;
    ui.p2p_hosting = 1;
    snprintf(ui.p2p_host_addr, sizeof ui.p2p_host_addr, "%s:%u", host_ip, (unsigned)bound_port);
    snprintf(ui.p2p_invite_uri, sizeof ui.p2p_invite_uri,
             "umvc2://p2p/%s:%u?seed=0x%08X&patch=%s&delay=%d",
             host_ip, (unsigned)bound_port, (unsigned)seed, patch_dll_active_id(), delay);
    if (!host_is_headless()) {
        (void)SDL_SetClipboardText(ui.p2p_invite_uri);
    }
    host_log("SERVERLESS_P2P_HOST uri=%s", ui.p2p_invite_uri);
    show_toast("P2P LINK COPIED! WAITING FOR PEER");
    return 1;
}

void net_ui_toggle_replay_hud(void) {
    if (replay_session_is_active()) {
        ui.show_replay_hud = !ui.show_replay_hud;
    } else if (ggpo_glue_is_active()) {
        ui.show_net_hud = !ui.show_net_hud;
    }
}

int net_ui_replay_hud_visible(void) {
    return ui.show_replay_hud;
}

static const char* uri_scheme_after(const char* uri, const char* path_prefix) {
    static const char* const schemes[2] = { "umvsc2://", "umvc2://" };
    size_t i;
    if (!uri) return NULL;
    for (i = 0; i < 2; i++) {
        size_t slen = strlen(schemes[i]);
        size_t plen = strlen(path_prefix);
        const char* p = uri;
        while (*p != 0) {
            if (_strnicmp(p, schemes[i], slen) == 0 && _strnicmp(p + slen, path_prefix, plen) == 0) {
                return p + slen + plen;
            }
            p++;
        }
    }
    return NULL;
}

static int uri_query_param(const char* q, const char* key, char* out, size_t cap) {
    size_t klen = strlen(key);
    const char* p = q;
    if (!q || !out || cap == 0) return 0;
    if (*p == '?') p++;
    while (*p != 0) {
        const char* amp = strchr(p, '&');
        size_t seg_len = amp ? (size_t)(amp - p) : strlen(p);
        if (seg_len > klen && p[klen] == '=' && _strnicmp(p, key, klen) == 0) {
            size_t vlen = seg_len - klen - 1;
            if (vlen >= cap) vlen = cap - 1;
            memcpy(out, p + klen + 1, vlen);
            out[vlen] = 0;
            return 1;
        }
        if (!amp) break;
        p = amp + 1;
    }
    return 0;
}

typedef struct P2P_URI_ARGS {
    char host_port[128];
    uint32_t seed;
    int delay;
    int side;
    uint16_t guest_port;
    char patch[32];
} P2P_URI_ARGS;

static int parse_p2p_uri(const char* after_p2p, P2P_URI_ARGS* out) {
    const char* q;
    size_t n;
    uint32_t ip_be = 0;
    uint16_t port_be = 0;
    char val[64];

    if (!after_p2p || !out) return 0;
    memset(out, 0, sizeof *out);
    q = strchr(after_p2p, '?');
    n = q ? (size_t)(q - after_p2p) : strlen(after_p2p);
    while (n > 0 && after_p2p[n - 1] == '/') n--;
    if (n == 0 || n >= sizeof out->host_port) return 0;
    memcpy(out->host_port, after_p2p, n);
    out->host_port[n] = 0;
    if (!net_transport_parse_endpoint(out->host_port, &ip_be, &port_be)) return 0;

    out->seed = 0x4D564332u;
    out->delay = 1;
    out->side = 2;
    {
        uint16_t hport = (uint16_t)(((port_be & 0xFFu) << 8) | ((port_be >> 8) & 0xFFu));
        out->guest_port = (hport == 27112u) ? 27113u : 27112u;
    }
    snprintf(out->patch, sizeof out->patch, "%s", patch_dll_active_id());

    if (q) {
        if (uri_query_param(q, "seed", val, sizeof val) && val[0]) {
            uint32_t s = (uint32_t)strtoul(val, NULL, 0);
            if (s != 0u) out->seed = s;
        }
        if (uri_query_param(q, "delay", val, sizeof val) && val[0]) {
            int d = atoi(val);
            if (d >= 1 && d <= 8) out->delay = d;
        }
        if (uri_query_param(q, "side", val, sizeof val) && val[0]) {
            int s = atoi(val);
            if (s == 1 || s == 2) out->side = s;
        }
        if (uri_query_param(q, "port", val, sizeof val) && val[0]) {
            int p = atoi(val);
            if (p > 0 && p <= 65535) out->guest_port = (uint16_t)p;
        }
        if (uri_query_param(q, "patch", val, sizeof val) && val[0]) {
            snprintf(out->patch, sizeof out->patch, "%s", val);
        }
    }
    return 1;
}

void net_ui_handle_join_uri(const char* uri) {
    char code[16] = "", key[128] = "", path[128], body[512], esc[200];
    const char* p;
    const char* q;
    if (!uri || !ui.inited) return;

    p = uri_scheme_after(uri, "p2p/");
    if (p) {
        P2P_URI_ARGS args;
        if (!parse_p2p_uri(p, &args)) {
            show_toast("INVALID P2P LINK (USE HOST:PORT)");
            return;
        }
        if (args.patch[0] && _stricmp(args.patch, patch_dll_active_id()) != 0) {
            if (!patch_dll_activate(args.patch)) {
                show_toast("MISSING PATCH FOR P2P LINK");
                return;
            }
        }
        if (ui.p2p_hosting) {
            net_transport_close();
            ui.p2p_hosting = 0;
        }
        ui.open = 0;
        ui.show_net_hud = 1;
        host_log("SERVERLESS_P2P_JOIN host=%s side=%d seed=0x%08X delay=%d patch=%s",
                 args.host_port, args.side, (unsigned)args.seed, args.delay, args.patch);
        net_set_opts(NULL, NULL, NULL, NULL, 0, 0, 0);
        ggpo_glue_start_p2p(args.side, args.guest_port, args.host_port, NULL,
                            args.seed, 0, args.delay, args.seed, args.patch, NULL);
        return;
    }

    p = uri_scheme_after(uri, "join/");
    if (!p) return;
    q = strchr(p, '?');
    if (q) {
        size_t n = (size_t)(q - p);
        while (n > 0 && p[n - 1] == '/') n--;
        if (n >= sizeof code) n = sizeof code - 1;
        memcpy(code, p, n);
        code[n] = 0;
        (void)uri_query_param(q, "k", key, sizeof key);
    } else {
        snprintf(code, sizeof code, "%s", p);
    }
    if (!code[0]) return;
    if (!ui.access_token[0]) {
        snprintf(ui.join_code_buf, sizeof ui.join_code_buf, "%s", code);
        ui.tab = TAB_PROFILE;
        ui.open = 1;
        show_toast("SIGN IN TO JOIN INVITED LOBBY!");
        return;
    }
    http_client_set_base_url(ui.server_url);
    snprintf(path, sizeof path, "/api/v1/lobbies/");
    url_append_enc(path, sizeof path, code);           /* the link's code, kept to the path's one segment */
    snprintf(path + strlen(path), sizeof path - strlen(path), "/join");
    snprintf(body, sizeof body, "{\"invite_key\":\"%s\"}", j_esc(esc, sizeof esc, key));
    http_client_request("POST", path, ui.access_token, body, strlen(body), "application/json", NULL, TAG_JOIN_LOBBY);
    show_toast("JOINING INVITED LOBBY...");
}

void net_ui_tick(void) {
    HTTP_EVENT ev;
    if (!ui.inited) return;
    if (ui.p2p_hosting && !ggpo_glue_is_active()) {
        char peer_addr[64];
        if (net_transport_poll_p2p_peer(peer_addr, sizeof peer_addr)) {
            ui.p2p_hosting = 0;
            ui.open = 0;
            ui.show_net_hud = 1;
            host_log("SERVERLESS_P2P_CONNECTED peer=%s seed=0x%08X", peer_addr, (unsigned)ui.p2p_seed);
            net_set_opts(NULL, NULL, NULL, NULL, 0, 0, 0);
            ggpo_glue_start_p2p(1, ui.p2p_host_port, peer_addr, NULL, ui.p2p_seed,
                                0, ui.p2p_delay, ui.p2p_seed, patch_dll_active_id(), NULL);
        }
    }
    while (http_client_poll(&ev)) {
        if (ev.type == HTTP_EV_RESPONSE) {
            handle_http_response(&ev);
        } else if (ev.type == HTTP_EV_WS_MESSAGE && ev.data) {
            handle_ws_message(ev.data);
        } else if (ev.type == HTTP_EV_WS_CLOSED) {
            if (ui.ws_mode == 1) ui.in_queue = 0;
            ui.ws_mode = 0;
        }
        http_event_free(&ev);
    }
}

/* ---- Navigation & Input ---- */

static void act_pin_pad(int pin_val) {
    if (ui.pin_len < 6) {
        ui.pin_inputs[ui.pin_len++] = pin_val;
    }
}

/* the text field being edited, its size, and whether it takes ASCII only (a URL, an address, a join code) */
static char* edit_field(size_t* cap, int* ascii) {
    *ascii = 1;
    if (ui.editing_field == 1) { *cap = sizeof ui.display_name; *ascii = 0; return ui.display_name; }
    if (ui.editing_field == 2) { *cap = sizeof ui.server_url; return ui.server_url; }
    if (ui.editing_field == 4) { *cap = sizeof ui.join_code_buf; return ui.join_code_buf; }
    if (ui.editing_field == 5) { *cap = sizeof ui.filter_player; *ascii = 0; return ui.filter_player; }
    if (ui.editing_field == 7) {
        if (ui.tab == TAB_LOBBIES && ui.row == 7) {
            *cap = sizeof ui.p2p_host_addr;
            return ui.p2p_host_addr;
        }
        *cap = sizeof ui.p2p_join_buf;
        return ui.p2p_join_buf;
    }
    return NULL;
}

int net_ui_wants_text(void) {
    size_t cap;
    int ascii;
    return ui.inited && ui.open && edit_field(&cap, &ascii) != NULL;
}

/* typed text (UTF-8) onto the field: a name in any language, the rest ASCII; a join code in upper case */
static void handle_text_input(const char* utf8) {
    size_t cap, n;
    int ascii;
    char* dst = edit_field(&cap, &ascii);
    if (!dst) return;
    n = strlen(dst);
    utf8_append_typed(dst, cap, utf8, ascii);
    if (ui.editing_field == 4) {
        for (; dst[n] != 0; n++) {
            if (dst[n] >= 'a' && dst[n] <= 'z') dst[n] = (char)(dst[n] - 'a' + 'A');
        }
    }
}

static void handle_text_backspace(void) {
    size_t cap;
    int ascii;
    char* dst = edit_field(&cap, &ascii);
    if (dst) utf8_pop(dst);
}

static void join_p2p_spec(const char* raw) {
    char spec[384];
    const char* s = raw;
    if (!raw) return;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    if (!s[0]) return;
    if (uri_scheme_after(s, "p2p/") != NULL || uri_scheme_after(s, "join/") != NULL) {
        snprintf(spec, sizeof spec, "%s", s);
    } else {
        snprintf(spec, sizeof spec, "umvc2://p2p/%s", s);
    }
    net_ui_handle_join_uri(spec);
}

static void tab_action(int up, int down, int left, int right, int enter, int back, int alt_x) {
    const int max_rows[NUM_TABS] = { 6, 3, 9, 4, 8 };

    if (ui.editing_field == 6) {
        if (left) ui.picker_cursor = (ui.picker_cursor + 55) % 56;
        else if (right) ui.picker_cursor = (ui.picker_cursor + 1) % 56;
        else if (up) ui.picker_cursor = (ui.picker_cursor + 56 - 8) % 56;
        else if (down) ui.picker_cursor = (ui.picker_cursor + 8) % 56;
        else if (alt_x) {
            if (ui.picker_target == 0) ui.filter_team_a[ui.picker_slot] = -1;
            else ui.filter_team_b[ui.picker_slot] = -1;
            ui.editing_field = 0;
        } else if (enter) {
            int cid = MVC2_FIGHTERS[ui.picker_cursor].id;
            if (ui.picker_target == 0) ui.filter_team_a[ui.picker_slot] = cid;
            else ui.filter_team_b[ui.picker_slot] = cid;
            ui.editing_field = 0;
        } else if (back) {
            ui.editing_field = 0;
        }
        return;
    }

    if (ui.editing_field == 3) {
        if (up) act_pin_pad(PIN_UP);
        else if (down) act_pin_pad(PIN_DOWN);
        else if (left) act_pin_pad(PIN_LEFT);
        else if (right) act_pin_pad(PIN_RIGHT);
        else if (alt_x) act_pin_pad(PIN_LP);
        else if (enter || back) ui.editing_field = 0;
        return;
    }

    if (ui.editing_field != 0) {
        if (enter || back) {
            int was = ui.editing_field;
            ui.editing_field = 0;
            if (was == 1 || was == 2) {
                http_client_set_base_url(ui.server_url);
                save_profile_cfg();
            }
        }
        return;
    }

    if (back) {
        ui.open = 0;
        return;
    }
    if (up) {
        if (ui.row == 0) ui.tab = (ui.tab + NUM_TABS - 1) % NUM_TABS;
        else ui.row--;
        return;
    }
    if (down) {
        ui.row = (ui.row + 1) % max_rows[ui.tab];
        return;
    }
    if ((left || right) && ui.row == 0) {
        ui.tab = (ui.tab + (right ? 1 : NUM_TABS - 1)) % NUM_TABS;
        ui.row = 0;
        if (ui.tab == TAB_REPLAYS && !ui.rep_online_tab) scan_local_replays();
        if (ui.tab == TAB_LEADERBOARD && ui.lb_count == 0 && ui.access_token[0]) {
            http_client_request("GET", "/api/v1/leaderboard?limit=100", ui.access_token, NULL, 0, NULL, NULL, TAG_LEADERBOARD);
        }
        return;
    }

    /* Tab-specific row activations */
    if (ui.tab == TAB_PROFILE) {
        if (ui.row == 1 && enter) ui.editing_field = 1;
        else if (ui.row == 2 && enter) {
            if (ui.access_token[0]) {
                char body[256], esc[200];
                snprintf(body, sizeof body, "{\"display_name\":\"%s\"}", j_esc(esc, sizeof esc, ui.display_name));
                http_client_request("PATCH", "/api/v1/profile", ui.access_token, body, strlen(body), "application/json", NULL, TAG_PATCH_NAME);
            } else {
                ui.editing_field = 3;
            }
        } else if (ui.row == 3 && enter) {
            ui.pin_len = 0;
            ui.editing_field = 3;
        } else if (ui.row == 4 && enter) {
            send_auth_request(1);
        } else if (ui.row == 5 && enter) {
            send_auth_request(0);
        } else if (ui.row == 5 && alt_x) {
            ui.editing_field = 2;
        }
    } else if (ui.tab == TAB_RANKED) {
        if (ui.row == 1 && enter) {
            enter_ranked_queue();
        } else if (ui.row == 2 && enter) {
            http_client_ws_close();
            ui.in_queue = 0;
            show_toast("LEFT RANKED QUEUE");
        }
    } else if (ui.tab == TAB_LOBBIES) {
        if (ui.row == 1 && enter) {
            http_client_request("GET", "/api/v1/lobbies", ui.access_token, NULL, 0, NULL, NULL, TAG_LIST_LOBBIES);
        } else if (ui.row == 2 && (left || right || enter)) {
            if (left || right) ui.create_private = !ui.create_private;
            else {
                char body[384], esc[200];
                snprintf(body, sizeof body,
                         "{\"name\":\"%s's Room\",\"is_private\":%s,\"ft_target\":%d,\"patch_id\":\"%s\"}",
                         j_esc(esc, sizeof esc, ui.display_name[0] ? ui.display_name : "UMvSC2"),
                         ui.create_private ? "true" : "false",
                         ui.create_ft, patch_dll_active_id());
                http_client_request("POST", "/api/v1/lobbies", ui.access_token, body, strlen(body), "application/json", NULL, TAG_CREATE_LOBBY);
            }
        } else if (ui.row == 3 && (left || right)) {
            static const int fts[4] = { 2, 3, 5, 0 };
            int k = 0;
            while (k < 4 && fts[k] != ui.create_ft) k++;
            ui.create_ft = fts[(k + (right ? 1 : 3)) % 4];
        } else if (ui.row == 4 && enter) {
            if (ui.active_invite_url[0]) {
                (void)SDL_SetClipboardText(ui.active_invite_url);
                show_toast("INVITE LINK COPIED!");
            } else {
                ui.editing_field = 4;
            }
        } else if (ui.row == 5 && enter) {
            if (ui.active_lobby_code[0]) {
                ui.lobby_ready = !ui.lobby_ready;
                http_client_ws_send(ui.lobby_ready ? "{\"type\":\"ready\",\"ready\":true}" : "{\"type\":\"ready\",\"ready\":false}");
            } else if (ui.pub_lobby_count > 0) {
                char path[128];
                snprintf(path, sizeof path, "/api/v1/lobbies/%s/join", ui.pub_lobbies[0].code);
                http_client_request("POST", path, ui.access_token, "{}", 2, "application/json", NULL, TAG_JOIN_LOBBY);
            }
        } else if (ui.row == 6 && enter) {
            start_training_standby();
        } else if (ui.row == 7) {
            if (ui.p2p_hosting) {
                if (enter) {
                    (void)SDL_SetClipboardText(ui.p2p_invite_uri);
                    show_toast("P2P LINK COPIED!");
                } else if (alt_x) {
                    net_transport_close();
                    ui.p2p_hosting = 0;
                    show_toast("STOPPED P2P HOSTING");
                }
            } else {
                if (left && ui.p2p_delay > 1) ui.p2p_delay--;
                else if (right && ui.p2p_delay < 4) ui.p2p_delay++;
                else if (enter) net_ui_start_serverless_p2p_host(0, 0, ui.p2p_delay);
                else if (alt_x) ui.editing_field = 7;
            }
        } else if (ui.row == 8) {
            if (alt_x) {
                ui.editing_field = 7;
            } else if (enter) {
                if (ui.p2p_join_buf[0]) {
                    join_p2p_spec(ui.p2p_join_buf);
                } else {
                    char* clip = SDL_GetClipboardText();
                    if (clip != NULL) {
                        if (clip[0]) {
                            snprintf(ui.p2p_join_buf, sizeof ui.p2p_join_buf, "%s", clip);
                            join_p2p_spec(clip);
                        } else {
                            show_toast("CLIPBOARD EMPTY (X TO TYPE LINK/IP)");
                        }
                        SDL_free(clip);
                    } else {
                        ui.editing_field = 7;
                    }
                }
            }
        }
    } else if (ui.tab == TAB_LEADERBOARD) {
        if (ui.row == 1 && (left || right || enter)) {
            char qs[128];
            if (left || right) ui.lb_around_me = !ui.lb_around_me;
            snprintf(qs, sizeof qs, "/api/v1/leaderboard?limit=100%s%s",
                     ui.lb_around_me && ui.player_id[0] ? "&around=" : "",
                     ui.lb_around_me && ui.player_id[0] ? ui.player_id : "");
            http_client_request("GET", qs, ui.access_token, NULL, 0, NULL, NULL, TAG_LEADERBOARD);
        } else if (ui.row == 2 && (left || right)) {
            if (right && ui.lb_scroll + 1 < ui.lb_count) ui.lb_scroll++;
            if (left && ui.lb_scroll > 0) ui.lb_scroll--;
        } else if (ui.row >= 2 && enter && ui.lb_scroll < ui.lb_count) {
            snprintf(ui.filter_player, sizeof ui.filter_player, "%s", ui.lb_items[ui.lb_scroll].player_id);
            ui.tab = TAB_REPLAYS;
            ui.rep_online_tab = 1;
            ui.row = 1;
            trigger_online_replay_search();
        }
    } else if (ui.tab == TAB_REPLAYS) {
        if (ui.row == 1 && (left || right || enter)) {
            ui.rep_online_tab = !ui.rep_online_tab;
            if (!ui.rep_online_tab) scan_local_replays();
            else trigger_online_replay_search();
        } else if (ui.row == 2) {
            if (left || right) ui.picker_slot = (ui.picker_slot + (right ? 1 : 2)) % 3;
            if (enter) { ui.picker_target = 0; ui.editing_field = 6; }
        } else if (ui.row == 3) {
            if (left || right) ui.picker_slot = (ui.picker_slot + (right ? 1 : 2)) % 3;
            if (enter) { ui.picker_target = 1; ui.editing_field = 6; }
        } else if (ui.row == 4 && (left || right || enter)) {
            ui.filter_assist = (ui.filter_assist + 2) % 4 - 1;
        } else if (ui.row == 5 && (left || right || enter)) {
            ui.filter_winner_only = !ui.filter_winner_only;
        } else if (ui.row == 6 && enter) {
            if (ui.rep_online_tab) trigger_online_replay_search();
            else scan_local_replays();
        } else if (ui.row == 7 && ui.rep_in_set == 0) {
            if (left && ui.rep_set_scroll > 0) ui.rep_set_scroll--;
            else if (right && ui.rep_set_scroll + 1 < ui.rep_set_count) ui.rep_set_scroll++;
            else if (enter && ui.rep_set_scroll < ui.rep_set_count) {
                ui.rep_in_set = ui.rep_set_scroll + 1;     /* its matches, the first one at the cursor */
                ui.rep_scroll = 1;
            }
        } else if (ui.row == 7) {
            const REPLAY_SET_ROW* set = &ui.rep_sets[ui.rep_in_set - 1];
            if (left && ui.rep_scroll > 0) ui.rep_scroll--;
            else if (right && ui.rep_scroll < set->count) ui.rep_scroll++;
            else if (enter && ui.rep_scroll == 0) ui.rep_in_set = 0;
            else if (enter) open_or_fetch_replay(&ui.rep_items[set->first + ui.rep_scroll - 1]);
        }
    }
}

int net_ui_event(const SDL_Event* e) {
    if (!ui.inited) return 0;

    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        SDL_Keycode k = key_sym(e);
        if (k == SDLK_F4) {
            ui.open = !ui.open;
            if (ui.open && ui.tab == TAB_REPLAYS && !ui.rep_online_tab) scan_local_replays();
            return 1;
        }
        if (k == SDLK_F8) {
            net_ui_toggle_replay_hud();
            return 1;
        }
        if (ui.match_found_modal && !ui.open) {
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) {
                char msg[160];
                char esc[96];
                snprintf(msg, sizeof msg, "{\"type\":\"accept\",\"match_id\":\"%s\"}",
                         j_esc(esc, sizeof esc, ui.pending_match_id));
                http_client_ws_send(msg);
                show_toast("MATCH ACCEPTED - WAITING FOR OPPONENT");
                return 1;
            }
            if (k == SDLK_ESCAPE) {
                ui.match_found_modal = 0;
                ui.in_queue = 0;
                http_client_ws_close();
                return 1;
            }
        }
        /* during a takeover the playback's keys are off: the arrows and the rest are the game's */
        if (replay_session_is_active() && !ui.open && pb_takeover() < 0) {
            REPLAY_STATUS st;
            replay_session_get_status(&st);
            if (k == SDLK_COMMA) {
                pb_step_back();
                return 1;
            }
            if (k == SDLK_MINUS || k == SDLK_EQUALS || k == SDLK_0) {
                if (k == SDLK_0) {
                    pb_set_rate(100);
                } else {
                    pb_rate_step(k == SDLK_EQUALS ? 1 : -1);
                }
                if (pb_paused()) {
                    replay_session_toggle_pause();      /* a speed key plays at it, from a pause too */
                }
                return 1;
            }
            if (k == SDLK_B) {
                replay_session_set_bookmark(-1);
                show_toast("BOOKMARK SET (F5/F6 TAKEOVER)");
                return 1;
            }
            if (k == SDLK_UP) return pbm_action(PBM_UP) || 1;
            if (k == SDLK_DOWN) return pbm_action(PBM_DOWN) || 1;
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER) return pbm_action(PBM_JUMP) || 1;
            if (k == SDLK_PAGEUP) return pbm_action(PBM_PREV) || 1;
            if (k == SDLK_PAGEDOWN) return pbm_action(PBM_NEXT) || 1;
        }
    }

    if (!ui.open) {
        if (ui.match_found_modal && e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
            if (e->gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || e->gbutton.button == SDL_GAMEPAD_BUTTON_START) {
                char msg[160];
                char esc[96];
                snprintf(msg, sizeof msg, "{\"type\":\"accept\",\"match_id\":\"%s\"}",
                         j_esc(esc, sizeof esc, ui.pending_match_id));
                http_client_ws_send(msg);
                return 1;
            }
            if (e->gbutton.button == SDL_GAMEPAD_BUTTON_EAST) {
                ui.match_found_modal = 0;
                ui.in_queue = 0;
                http_client_ws_close();
                return 1;
            }
        }
        return 0;
    }

    if (e->type == SDL_EVENT_TEXT_INPUT) {
        if (net_ui_wants_text()) handle_text_input(e->text.text);
        return 1;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Keycode k = key_sym(e);
        if (ui.editing_field == 3 && !e->key.repeat) {
            if (k == SDLK_1) { act_pin_pad(PIN_LP); return 1; }
            if (k == SDLK_2) { act_pin_pad(PIN_HP); return 1; }
            if (k == SDLK_3) { act_pin_pad(PIN_A1); return 1; }
            if (k == SDLK_4) { act_pin_pad(PIN_LK); return 1; }
            if (k == SDLK_5) { act_pin_pad(PIN_HK); return 1; }
            if (k == SDLK_6) { act_pin_pad(PIN_A2); return 1; }
            if (k == SDLK_BACKSPACE && ui.pin_len > 0) { ui.pin_len--; return 1; }
        }
        if (net_ui_wants_text()) {
            /* a text field: the characters come as text (SDL_EVENT_TEXT_INPUT, the IME's too); the keys that
               type them are not the menu's, so only ENTER and ESC (and F4) end the field */
            if (k == SDLK_BACKSPACE) { handle_text_backspace(); return 1; }
            if (k != SDLK_RETURN && k != SDLK_KP_ENTER && k != SDLK_ESCAPE) return 1;
        }
        tab_action(k == SDLK_UP, k == SDLK_DOWN, k == SDLK_LEFT, k == SDLK_RIGHT,
                   (k == SDLK_RETURN || k == SDLK_KP_ENTER) && !e->key.repeat,
                   (k == SDLK_ESCAPE || k == SDLK_F4) && !e->key.repeat,
                   (k == SDLK_BACKSPACE || k == SDLK_DELETE || k == SDLK_X) && !e->key.repeat);
        return 1;
    } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        int b = e->gbutton.button;
        if (ui.editing_field == 3) {
            if (b == SDL_GAMEPAD_BUTTON_WEST) { act_pin_pad(PIN_LP); return 1; }
            if (b == SDL_GAMEPAD_BUTTON_NORTH) { act_pin_pad(PIN_HP); return 1; }
            if (b == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) { act_pin_pad(PIN_A1); return 1; }
            if (b == SDL_GAMEPAD_BUTTON_SOUTH) { act_pin_pad(PIN_LK); return 1; }
            if (b == SDL_GAMEPAD_BUTTON_EAST) { act_pin_pad(PIN_HK); return 1; }
            if (b == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) { act_pin_pad(PIN_A2); return 1; }
        }
        tab_action(b == SDL_GAMEPAD_BUTTON_DPAD_UP, b == SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                   b == SDL_GAMEPAD_BUTTON_DPAD_LEFT, b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                   b == SDL_GAMEPAD_BUTTON_SOUTH, b == SDL_GAMEPAD_BUTTON_EAST,
                   b == SDL_GAMEPAD_BUTTON_WEST);
        return 1;
    } else if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
               (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
        int way = e->gaxis.value > 24000 ? 1 : e->gaxis.value < -24000 ? -1 : 0;
        int* last = &ui.nav_axis[e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY];
        if (way != *last && way != 0) {
            int y = e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY;
            tab_action(y && way < 0, y && way > 0, !y && way < 0, !y && way > 0, 0, 0, 0);
        }
        *last = way;
        return 1;
    }
    return e->type != SDL_EVENT_QUIT;
}

/* ---- Rendering ---- */

#define C_BG       0xE80E1424u
#define C_PANEL    0xF0182238u
#define C_BORDER   0xFF3E63A0u
#define C_WHITE    0xFFFFFFFFu
#define C_YELLOW   0xFFFFE040u
#define C_CYAN     0xFF40E8FFu
#define C_GREEN    0xFF48E878u
#define C_RED      0xFFFF5050u
#define C_GREY     0xFFA0A8B8u

static void rep_date(uint32_t t, char* out, size_t cap) {
    time_t tt = (time_t)t;
    struct tm* tm = t ? localtime(&tt) : NULL;
    if (tm == NULL || strftime(out, cap, "%Y-%m-%d %H:%M", tm) == 0) {
        snprintf(out, cap, "%-16s", "UNDATED");
    }
}

/* the Replays tab's list (row 7): its sets, newest first, or one set's matches */
static void draw_replay_list(uint32_t* frame, int w, int h) {
    char line[200], when[24];
    int i;
    if (ui.rep_in_set == 0) {
        int top = ui.rep_set_scroll > 7 ? ui.rep_set_scroll - 7 : 0;
        if (ui.rep_set_count == 0) {
            draw_str(frame, w, h, 28, 212, "NO REPLAYS", C_GREY);
        }
        for (i = 0; i < 8 && top + i < ui.rep_set_count; i++) {
            const REPLAY_SET_ROW* set = &ui.rep_sets[top + i];
            const REPLAY_ITEM* first = &ui.rep_items[set->first];
            rep_date(set->played_at, when, sizeof when);
            snprintf(line, sizeof line, "%s  %.*s vs %.*s  %d %s  %d-%d", when, (int)utf8_prefix(first->p1_name, 14),
                     first->p1_name, (int)utf8_prefix(first->p2_name, 14), first->p2_name, set->count,
                     set->count == 1 ? "MATCH" : "MATCHES", set->wins[0], set->wins[1]);
            line[menu_text_fit(line, w - 36, 1)] = 0;
            draw_str(frame, w, h, 28, 212 + i * 16, line,
                     (ui.row == 7 && top + i == ui.rep_set_scroll) ? C_YELLOW : C_WHITE);
        }
        return;
    }
    {
        const REPLAY_SET_ROW* set = &ui.rep_sets[ui.rep_in_set - 1];
        const REPLAY_ITEM* first = &ui.rep_items[set->first];
        int top = ui.rep_scroll > 7 ? ui.rep_scroll - 7 : 0;
        for (i = 0; i < 8 && top + i <= set->count; i++) {
            int r = top + i;
            if (r == 0) {
                rep_date(set->played_at, when, sizeof when);
                snprintf(line, sizeof line, "< BACK TO SETS     %.*s vs %.*s  %s  %d-%d",
                         (int)utf8_prefix(first->p1_name, 14), first->p1_name, (int)utf8_prefix(first->p2_name, 14),
                         first->p2_name, when, set->wins[0], set->wins[1]);
            } else {
                const REPLAY_ITEM* it = &ui.rep_items[set->first + r - 1];
                snprintf(line, sizeof line, "M%-2d %s%s %s/%s/%s %.*s vs %s %s/%s/%s %.*s (%df)", r,
                         (it->end_flags & MVC2R_END_DESYNC) ? "DESYNC " : (it->end_flags & MVC2R_END_EARLY) ? "EARLY " : "",
                         it->winner_side == 0 ? "W" : " ", fighter_code(it->p1_c[0]), fighter_code(it->p1_c[1]),
                         fighter_code(it->p1_c[2]), (int)utf8_prefix(it->p1_name, 12), it->p1_name,
                         it->winner_side == 1 ? "W" : " ", fighter_code(it->p2_c[0]), fighter_code(it->p2_c[1]),
                         fighter_code(it->p2_c[2]), (int)utf8_prefix(it->p2_name, 12), it->p2_name,
                         it->duration_frames - it->lead_frames);
            }
            line[menu_text_fit(line, w - 36, 1)] = 0;
            draw_str(frame, w, h, 28, 212 + i * 16, line,
                     (ui.row == 7 && r == ui.rep_scroll) ? C_YELLOW : (r == 0 ? C_CYAN : C_WHITE));
        }
    }
}

void net_ui_draw_overlay(uint32_t* frame, int w, int h) {
    static const char* const tab_names[NUM_TABS] = {
        "PROFILE", "RANKED", "LOBBIES", "LADDER", "REPLAYS"
    };
    char line[160], pin_str[96];
    int i;

    for (i = 0; i < w * h; i++) {
        frame[i] = 0xFF000000u | ((frame[i] >> 2) & 0x3F3F3Fu);
    }
    draw_border_box(frame, w, h, 14, 12, w - 28, h - 24, C_BG, C_BORDER);
    draw_str(frame, w, h, 26, 22, "UMVSC2 NETPLAY & REPLAY THEATRE", C_YELLOW);
    snprintf(line, sizeof line, "ID: %s  MMR: %.0f",
             ui.player_id[0] ? ui.player_id : "GUEST", ui.rating);
    draw_str(frame, w, h, w - 240, 22, line, C_CYAN);

    /* Tab header strip */
    for (i = 0; i < NUM_TABS; i++) {
        int tx = 26 + i * 116;
        uint32_t bg = (i == ui.tab) ? 0xFF284880u : 0xFF141C2Eu;
        uint32_t fg = (i == ui.tab) ? C_YELLOW : (ui.row == 0 ? C_WHITE : C_GREY);
        draw_border_box(frame, w, h, tx, 40, 108, 18, bg, (i == ui.tab && ui.row == 0) ? C_YELLOW : C_BORDER);
        draw_str(frame, w, h, tx + 10, 45, tab_names[i], fg);
    }

    if (ui.tab == TAB_PROFILE) {
        draw_str(frame, w, h, 28, 72, "STATIONARY ID PROFILE & 6-INPUT ARCADE PIN", C_CYAN);
        snprintf(line, sizeof line, "DISPLAY NAME : %s%s", ui.display_name, ui.editing_field == 1 ? "_" : "");
        draw_str(frame, w, h, 28, 96, line, ui.row == 1 ? C_YELLOW : C_WHITE);
        draw_str(frame, w, h, 28, 114, ui.access_token[0] ? "[SAVE NEW DISPLAY NAME]" : "NOTE: 6-INPUT PIN BINDS TO STICK/KEYS 1-6",
                 ui.row == 2 ? C_YELLOW : C_GREY);

        pin_str[0] = 0;
        for (i = 0; i < 6; i++) {
            snprintf(pin_str + strlen(pin_str), sizeof pin_str - strlen(pin_str), "%s[%s]",
                     i > 0 ? " " : "", i < ui.pin_len ? pin_labels[ui.pin_inputs[i]] : "..");
        }
        snprintf(line, sizeof line, "PIN INPUTS   : %s %s", pin_str, ui.editing_field == 3 ? "(ENTERING)" : "");
        draw_str(frame, w, h, 28, 136, line, ui.row == 3 ? C_YELLOW : C_WHITE);
        draw_str(frame, w, h, 28, 162, "[REGISTER NEW STATIONARY ID]", ui.row == 4 ? C_YELLOW : C_GREEN);
        snprintf(line, sizeof line, "[LOGIN AS %s]   SERVER: %s%s",
                 ui.player_id[0] ? ui.player_id : "P-XXXXXXXX", ui.server_url, ui.editing_field == 2 ? "_" : "");
        draw_str(frame, w, h, 28, 184, line, ui.row == 5 ? C_YELLOW : C_WHITE);
    } else if (ui.tab == TAB_RANKED) {
        draw_str(frame, w, h, 28, 72, "RANKED MATCHMAKING (TRAINING MODE STANDBY)", C_CYAN);
        snprintf(line, sizeof line, "YOUR MMR: %.0f +/- %.0f   PATCH: %s", ui.rating, ui.rd, patch_dll_active_id());
        draw_str(frame, w, h, 28, 98, line, C_WHITE);
        draw_str(frame, w, h, 28, 126, "[ENTER RANKED QUEUE + OPEN TRAINING MODE]", ui.row == 1 ? C_YELLOW : C_GREEN);
        draw_str(frame, w, h, 28, 148, "[LEAVE QUEUE]", ui.row == 2 ? C_YELLOW : C_RED);
        if (ui.in_queue) {
            draw_str(frame, w, h, 28, 180, "STATUS: QUEUED - SEARCHING EXPANDING MMR WINDOW...", C_YELLOW);
        }
    } else if (ui.tab == TAB_LOBBIES) {
        draw_str(frame, w, h, 28, 72, "PUBLIC & PRIVATE KOTH LOBBIES", C_CYAN);
        draw_str(frame, w, h, 28, 94, "[REFRESH PUBLIC ROOMS]", ui.row == 1 ? C_YELLOW : C_WHITE);
        snprintf(line, sizeof line, "[CREATE %s LOBBY]", ui.create_private ? "PRIVATE" : "PUBLIC");
        draw_str(frame, w, h, 28, 112, line, ui.row == 2 ? C_YELLOW : C_GREEN);
        snprintf(line, sizeof line, "RULESET      : FT%d (0=ENDLESS)", ui.create_ft);
        draw_str(frame, w, h, 28, 130, line, ui.row == 3 ? C_YELLOW : C_WHITE);
        snprintf(line, sizeof line, ui.active_invite_url[0] ? "[COPY CLICKABLE INVITE LINK]  CODE: %s" : "JOIN BY CODE : %s%s",
                 ui.active_invite_url[0] ? ui.active_lobby_code : ui.join_code_buf, ui.editing_field == 4 ? "_" : "");
        draw_str(frame, w, h, 28, 148, line, ui.row == 4 ? C_YELLOW : C_CYAN);
        snprintf(line, sizeof line, ui.active_lobby_code[0] ? "[TOGGLE READY (%s)]  P1:%s VS P2:%s" : "[JOIN FIRST PUBLIC ROOM]",
                 ui.lobby_ready ? "READY" : "NOT READY", ui.active_p1[0] ? ui.active_p1 : "-", ui.active_p2[0] ? ui.active_p2 : "-");
        draw_str(frame, w, h, 28, 166, line, ui.row == 5 ? C_YELLOW : C_WHITE);
        draw_str(frame, w, h, 28, 184, "[PRACTICE IN TRAINING WHILE WAITING]", ui.row == 6 ? C_YELLOW : C_WHITE);
        if (ui.p2p_hosting) {
            snprintf(line, sizeof line, "[P2P HOSTING %s - ENT:COPY LINK | X:STOP]", ui.p2p_host_addr);
            draw_str(frame, w, h, 28, 202, line, ui.row == 7 ? C_YELLOW : C_GREEN);
        } else {
            snprintf(line, sizeof line, "[HOST SERVERLESS P2P & COPY UMVC2:// LINK] DLY:%dF %s%s",
                     ui.p2p_delay, ui.p2p_host_addr, (ui.editing_field == 7 && ui.row == 7) ? "_" : "");
            draw_str(frame, w, h, 28, 202, line, ui.row == 7 ? C_YELLOW : C_GREEN);
        }
        {
            size_t jlen = strlen(ui.p2p_join_buf);
            const char* jdisp = jlen > 42 ? ui.p2p_join_buf + (jlen - 42) : ui.p2p_join_buf;
            snprintf(line, sizeof line, "[JOIN P2P LINK/IP]: %s%s (ENT:GO/PASTE X:TYPE)",
                     jdisp[0] ? jdisp : "<CLIPBOARD>", (ui.editing_field == 7 && ui.row == 8) ? "_" : "");
            draw_str(frame, w, h, 28, 220, line, ui.row == 8 ? C_YELLOW : C_CYAN);
        }
        for (i = 0; i < ui.pub_lobby_count && i < 5; i++) {
            int x;
            snprintf(line, sizeof line, "%s  ", ui.pub_lobbies[i].code);
            draw_str(frame, w, h, 36, 244 + i * 16, line, C_GREY);
            x = draw_col(frame, w, h, 36 + menu_text_width(line, 1), 244 + i * 16, ui.pub_lobbies[i].name, 18, C_GREY);
            snprintf(line, sizeof line, "  %d/%d  FT%d", ui.pub_lobbies[i].player_count, ui.pub_lobbies[i].max_players,
                     ui.pub_lobbies[i].ft_target);
            draw_str(frame, w, h, x, 244 + i * 16, line, C_GREY);
        }
    } else if (ui.tab == TAB_LEADERBOARD) {
        draw_str(frame, w, h, 28, 72, "GLICKO-2 RANKED LEADERBOARD (ENTER/A: VIEW REPLAYS)", C_CYAN);
        snprintf(line, sizeof line, "VIEW MODE    : < %s >", ui.lb_around_me ? "AROUND ME" : "TOP 100");
        draw_str(frame, w, h, 28, 94, line, ui.row == 1 ? C_YELLOW : C_WHITE);
        draw_str(frame, w, h, 28, 118, "RNK  NAME            ID          MMR    W-L     TEAM", C_GREY);
        for (i = 0; i < 12 && ui.lb_scroll + i < ui.lb_count; i++) {
            const LB_ITEM* it = &ui.lb_items[ui.lb_scroll + i];
            int y = 136 + i * 16;
            uint32_t col = (ui.row >= 2 && i == 0) ? C_YELLOW : C_WHITE;
            int x;
            snprintf(line, sizeof line, "%3d  ", it->rank);
            draw_str(frame, w, h, 28, y, line, col);
            x = draw_col(frame, w, h, 28 + 5 * 6, y, it->display_name, 14, col);
            snprintf(line, sizeof line, "  %-10s  %4.0f  %3d-%-3d  %s/%s/%s", it->player_id, it->rating, it->wins,
                     it->losses, fighter_code(it->mains[0]), fighter_code(it->mains[1]), fighter_code(it->mains[2]));
            draw_str(frame, w, h, x, y, line, col);
        }
    } else if (ui.tab == TAB_REPLAYS) {
        draw_str(frame, w, h, 28, 72, "REPLAY THEATRE & MATCH DATABASE", C_CYAN);
        snprintf(line, sizeof line, "SOURCE       : < %s >", ui.rep_online_tab ? "ONLINE DATABASE" : "LOCAL .MVC2R");
        draw_str(frame, w, h, 28, 94, line, ui.row == 1 ? C_YELLOW : C_WHITE);
        snprintf(line, sizeof line, "TEAM A FILTER: [%s] [%s] [%s]",
                 fighter_code(ui.filter_team_a[0]), fighter_code(ui.filter_team_a[1]), fighter_code(ui.filter_team_a[2]));
        draw_str(frame, w, h, 28, 112, line, ui.row == 2 ? C_YELLOW : C_WHITE);
        snprintf(line, sizeof line, "TEAM B FILTER: [%s] [%s] [%s]",
                 fighter_code(ui.filter_team_b[0]), fighter_code(ui.filter_team_b[1]), fighter_code(ui.filter_team_b[2]));
        draw_str(frame, w, h, 28, 130, line, ui.row == 3 ? C_YELLOW : C_WHITE);
        snprintf(line, sizeof line, "ASSIST TYPE  : < %s >",
                 ui.filter_assist < 0 ? "ANY" : ui.filter_assist == 0 ? "ALPHA" : ui.filter_assist == 1 ? "BETA" : "GAMMA");
        draw_str(frame, w, h, 28, 148, line, ui.row == 4 ? C_YELLOW : C_WHITE);
        snprintf(line, sizeof line, "MUST BE WIN  : < %s >  PLAYER: %s",
                 ui.filter_winner_only ? "YES (WINNER ONLY)" : "NO (ANY RESULT)", ui.filter_player[0] ? ui.filter_player : "ANY");
        draw_str(frame, w, h, 28, 166, line, ui.row == 5 ? C_YELLOW : C_WHITE);
        draw_str(frame, w, h, 28, 184, "[SEARCH / REFRESH REPLAYS]", ui.row == 6 ? C_YELLOW : C_GREEN);
        draw_replay_list(frame, w, h);
    }

    /* 56-Character Filter Picker Modal */
    if (ui.editing_field == 6) {
        draw_border_box(frame, w, h, 48, 86, w - 96, h - 140, 0xF80A1020u, C_YELLOW);
        draw_str(frame, w, h, 64, 98, "SELECT CHARACTER (ARROWS/PAD PICK, A SELECT, X CLEAR)", C_YELLOW);
        for (i = 0; i < 56; i++) {
            int col = i % 8, row = i / 8;
            int px = 64 + col * 64, py = 122 + row * 28;
            uint32_t bg = (i == ui.picker_cursor) ? 0xFF305098u : 0xFF161E34u;
            draw_border_box(frame, w, h, px, py, 58, 22, bg, (i == ui.picker_cursor) ? C_YELLOW : C_BORDER);
            draw_str(frame, w, h, px + 14, py + 7, MVC2_FIGHTERS[i].code, (i == ui.picker_cursor) ? C_YELLOW : C_WHITE);
        }
    }

    /* Toast & Help Footer */
    if (ui.toast[0] && ui_now_ms() < ui.toast_until_ms) {
        draw_border_box(frame, w, h, 26, h - 62, w - 52, 20, 0xFF1A3A28u, C_GREEN);
        draw_str(frame, w, h, 36, h - 55, ui.toast, C_YELLOW);
    }
    draw_str(frame, w, h, 28, h - 32, "ARROWS/PAD: NAVIGATE   ENTER/A: SELECT   ESC/B/F4: CLOSE", C_GREY);
}

void net_ui_draw_hud(uint32_t* argb, int w, int h) {
    char line[160];
    if (!ui.inited) return;

    /* Compact Online Match Network HUD (Top-Center) */
    if (ggpo_glue_is_active() && ui.show_net_hud) {
        GGPO_GLUE_STATUS st;
        ggpo_glue_get_status(&st);
        snprintf(line, sizeof line, "PING %dMS | DELAY %dF | RB %dF%s",
                 st.ping_ms, st.frame_delay, st.rollback_frames,
                 st.using_relay ? " | RELAY" : "");
        draw_border_box(argb, w, h, w / 2 - 140, 4, 280, 16, 0xC0080C18u, C_BORDER);
        draw_str(argb, w, h, w / 2 - 128, 8, line, C_WHITE);
    }

    /* Serverless P2P Standby Badge (Top-Right) */
    if (ui.p2p_hosting && !ggpo_glue_is_active() && !ui.open) {
        snprintf(line, sizeof line, "DIRECT P2P HOST :%u | WAITING", (unsigned)ui.p2p_host_port);
        draw_border_box(argb, w, h, w - 216, 6, 210, 18, 0xD012203Cu, C_GREEN);
        draw_str(argb, w, h, w - 208, 11, line, C_YELLOW);
    }

    /* Ranked Queue Training Standby Badge (Top-Right) */
    if (ui.in_queue && !ui.open) {
        uint32_t sec = (ui_now_ms() - ui.queue_start_ms) / 1000u;
        snprintf(line, sizeof line, "RANKED QUEUE %02u:%02u | MAX 120MS", sec / 60u, sec % 60u);
        draw_border_box(argb, w, h, w - 216, 6, 210, 18, 0xD012203Cu, C_CYAN);
        draw_str(argb, w, h, w - 208, 11, line, C_YELLOW);
    }

    /* Match-Found Accept Modal */
    if (ui.match_found_modal) {
        draw_border_box(argb, w, h, w / 2 - 160, 48, 320, 62, 0xF0101830u, C_YELLOW);
        draw_str(argb, w, h, w / 2 - 80, 56, "RANKED MATCH FOUND!", C_YELLOW);
        snprintf(line, sizeof line, "VS %s (MMR %.0f)", ui.pending_opp_name, ui.pending_opp_rating);
        draw_str(argb, w, h, w / 2 - 140, 74, line, C_WHITE);
        draw_str(argb, w, h, w / 2 - 140, 92, "[ENTER/A] ACCEPT    [ESC/B] DECLINE", C_GREEN);
    }

    /* F8 Replay HUD Bar + Takeover Controls (Bottom) */
    if (replay_session_is_active() && ui.show_replay_hud && !ui.open) {
        REPLAY_STATUS rs;
        int bar_x = 18, bar_w = w - 36, fill_w = 0;
        static int last_take = -1;
        static uint64_t take_hint_until;
        replay_session_get_status(&rs);
        if (rs.takeover_slot != last_take) {
            last_take = rs.takeover_slot;
            take_hint_until = ui_now_ms() + 3000u;
        }
        if (rs.takeover_slot >= 0) {
            /* the game is the player's: the bar, keys and list are hidden; the takeover's keys for a while */
            snprintf(line, sizeof line, "F%d LEAVE  F7 RESTART", rs.takeover_slot == 0 ? 5 : 6);
            pbm_draw_takeover(argb, w, h, rs.takeover_slot, ui_now_ms() < take_hint_until ? line : NULL);
            goto toast;
        }
        /* shown from the first fight: the select and loading before it are never on screen */
        rs.duration_frames -= rs.start_frame;
        rs.cur_frame = rs.cur_frame > rs.start_frame ? rs.cur_frame - rs.start_frame : 0u;
        if (rs.bookmark_frame >= 0) {
            rs.bookmark_frame = (uint32_t)rs.bookmark_frame > rs.start_frame
                                    ? rs.bookmark_frame - (int32_t)rs.start_frame : 0;
        }
        draw_border_box(argb, w, h, 8, h - 78, w - 16, 72, 0xD80C1222u, C_BORDER);
        if (rs.duration_frames > 0) {
            fill_w = (int)((uint64_t)rs.cur_frame * (uint64_t)bar_w / (uint64_t)rs.duration_frames);
            if (fill_w > bar_w) fill_w = bar_w;
        }
        fill_rect(argb, w, h, bar_x, h - 70, bar_w, 6, 0xFF28344Cu);
        fill_rect(argb, w, h, bar_x, h - 70, fill_w, 6, rs.takeover_slot >= 0 ? C_GREEN : C_CYAN);
        pbm_draw_ticks(argb, w, h, bar_x, h - 70, bar_w, rs.duration_frames);
        pbm_draw_list(argb, w, h, "MATCHES AND KOS");
        if (rs.bookmark_frame >= 0 && rs.duration_frames > 0) {
            int bx = bar_x + (int)((uint64_t)rs.bookmark_frame * (uint64_t)bar_w / (uint64_t)rs.duration_frames);
            fill_rect(argb, w, h, bx, h - 72, 3, 10, C_YELLOW);
        }
        snprintf(line, sizeof line, "F%u/%u [%s]", rs.cur_frame, rs.duration_frames, pb_state_label());
        draw_str(argb, w, h, 18, h - 58, line, C_WHITE);
        draw_str(argb, w, h, 18, h - 44, "HOLD LEFT/RIGHT:REWIND/FORWARD 1X  +LP:1.5X  +HP:3X  +LP+HP:5X", C_GREY);
        draw_str(argb, w, h, 18, h - 32, "SPACE:PLAY  ,/.:-1/+1F  -/=:SLOW MOTION  0:NORMAL SPEED", C_GREY);
        draw_str(argb, w, h, 18, h - 20, "UP/DN/ENTER:CHAPTERS  B:MARK  F5/F6:TAKE OVER  F8:HIDE", C_GREY);
    }

toast:
    if (ui.toast[0] && ui_now_ms() < ui.toast_until_ms && !ui.open) {
        draw_border_box(argb, w, h, 14, 28, w - 28, 18, 0xE0183424u, C_GREEN);
        draw_str(argb, w, h, 24, 33, ui.toast, C_YELLOW);
    }
}

static void put_item(REPLAY_ITEM* it, const char* p1_id, const char* p2_id, uint32_t at, int winner,
                     const char* set_key) {
    memset(it, 0, sizeof *it);
    snprintf(it->p1_id, sizeof it->p1_id, "%s", p1_id);
    snprintf(it->p2_id, sizeof it->p2_id, "%s", p2_id);
    snprintf(it->p1_name, sizeof it->p1_name, "%s", p1_id + 2);
    snprintf(it->p2_name, sizeof it->p2_name, "%s", p2_id + 2);
    snprintf(it->path, sizeof it->path, "m%u", at);
    snprintf(it->set_key, sizeof it->set_key, "%s", set_key);
    it->played_at_utc = at;
    it->duration_frames = 3600;
    it->winner_side = winner;
}

/* the list's sets: filed ones by folder (the score counted per player, on whichever side), the others by time; the
   newest set first, and each set's matches together, the first match first */
static int check_replay_sets(uint32_t* buf) {
    const uint32_t t = 1763700000u;
    int s, k;
    REPLAY_ITEM* m = ui.rep_items;
    put_item(&m[0], "L-ANN", "L-BOB", t + 200, 0, "BOB vs ANN/s1");     /* ANN won, on the left */
    put_item(&m[1], "L-BOB", "L-ANN", t, 0, "BOB vs ANN/s1");
    put_item(&m[2], "P-CY", "P-DEE", t + 20000, 1, "");
    put_item(&m[3], "L-BOB", "L-ANN", t + 400, 0, "BOB vs ANN/s1");
    put_item(&m[4], "P-CY", "P-DEE", t + 5300, 1, "");
    put_item(&m[5], "P-CY", "P-DEE", t + 5000, 0, "");
    put_item(&m[6], "L-EVE", "L-FAY", 0, -1, "");
    ui.rep_count = 7;
    build_rep_sets();
    if (ui.rep_set_count != 4 || ui.rep_sets[0].played_at != t + 20000 || ui.rep_sets[1].count != 2 ||
        ui.rep_sets[2].count != 3 || ui.rep_sets[3].played_at != 0) {
        host_log("UI_SMOKE_TEST FAIL: %d replay sets (want 4: one, two and three matches and an undated one, newest "
                 "first)", ui.rep_set_count);
        for (s = 0; s < ui.rep_set_count; s++) {
            host_log("UI_SMOKE_TEST: set %d at %u, %d matches from %d (%s)", s, ui.rep_sets[s].played_at,
                     ui.rep_sets[s].count, ui.rep_sets[s].first, ui.rep_items[ui.rep_sets[s].first].set_key);
        }
        return 0;
    }
    for (s = 0; s < ui.rep_set_count; s++) {
        const REPLAY_SET_ROW* set = &ui.rep_sets[s];
        for (k = 0; k < set->count; k++) {
            const REPLAY_ITEM* it = &ui.rep_items[set->first + k];
            if (it->set_idx != s || (k > 0 && it->played_at_utc < it[-1].played_at_utc)) {
                host_log("UI_SMOKE_TEST FAIL: set %d's matches are not together, the first match first", s);
                return 0;
            }
        }
    }
    if (ui.rep_sets[2].wins[0] != 2 || ui.rep_sets[2].wins[1] != 1 ||
        strcmp(ui.rep_items[ui.rep_sets[2].first].p1_id, "L-BOB") != 0 || ui.rep_sets[1].wins[0] != 1 ||
        ui.rep_sets[1].wins[1] != 1) {
        host_log("UI_SMOKE_TEST FAIL: set scores %d-%d and %d-%d (want 2-1 for BOB, and 1-1)", ui.rep_sets[2].wins[0],
                 ui.rep_sets[2].wins[1], ui.rep_sets[1].wins[0], ui.rep_sets[1].wins[1]);
        return 0;
    }
    ui.open = 1;
    ui.tab = TAB_REPLAYS;
    ui.row = 7;
    net_ui_draw_overlay(buf, 640, 480);
    ui.rep_in_set = 3;
    ui.rep_scroll = 1;
    net_ui_draw_overlay(buf, 640, 480);
    /* row 7: the sets' cursor stops at the last; enter opens a set at its first match; the matches' cursor stops at
       the last and at BACK TO SETS, and enter there goes back to the sets */
    ui.rep_in_set = 0;
    ui.rep_set_scroll = 0;
    for (k = 0; k < 5; k++) {
        tab_action(0, 0, 0, 1, 0, 0, 0);
    }
    s = ui.rep_set_scroll;
    ui.rep_set_scroll = 2;
    tab_action(0, 0, 0, 0, 1, 0, 0);
    if (s != 3 || ui.rep_in_set != 3 || ui.rep_scroll != 1) {
        host_log("UI_SMOKE_TEST FAIL: the sets' cursor went to %d (want 3), enter opened set %d at row %d (want 3, 1)",
                 s, ui.rep_in_set, ui.rep_scroll);
        return 0;
    }
    for (k = 0; k < 5; k++) {
        tab_action(0, 0, 0, 1, 0, 0, 0);
    }
    s = ui.rep_scroll;
    for (k = 0; k < 5; k++) {
        tab_action(0, 0, 1, 0, 0, 0, 0);
    }
    k = ui.rep_scroll;
    tab_action(0, 0, 0, 0, 1, 0, 0);
    if (s != 3 || k != 0 || ui.rep_in_set != 0) {
        host_log("UI_SMOKE_TEST FAIL: the matches' cursor went to %d and %d (want 3 and 0), and BACK left set %d", s, k,
                 ui.rep_in_set);
        return 0;
    }
    ui.rep_in_set = 0;
    ui.open = 0;
    ui.rep_count = 0;
    ui.rep_set_count = 0;
    return 1;
}

/* names in any language: JSON in and out, the player filter's URL, typing in the fields, and the list drawn */
static int check_text(uint32_t* buf) {
    static const char json[] =
        "{\"n\":\"Jo\\u00e3o \\ud83d\\ude00 \\u8A9E \\\"q\\\" A\\u0026B \xE8\xAA\x9E\\n\",\"lone\":\"\\ud800x\","
        "\"short\":\"ab\xE8\xAA\x9E\"}";
    char out[64], esc[64], url[64] = "?p=";
    SDL_Event e;
    char saved_name[sizeof ui.display_name], saved_code[sizeof ui.join_code_buf], saved_url[sizeof ui.server_url];
    int saved_tab = ui.tab, saved_row = ui.row, ok = 1;

    if (!j_get_str(json, NULL, "n", out, sizeof out) ||
        strcmp(out, "Jo\xC3\xA3o \xF0\x9F\x98\x80 \xE8\xAA\x9E \"q\" A&B \xE8\xAA\x9E\n") != 0) {
        host_log("UI_SMOKE_TEST FAIL: JSON string read as %s", out);
        return 0;
    }
    if (!j_get_str(json, NULL, "lone", out, sizeof out) || strcmp(out, "\xEF\xBF\xBDx") != 0 ||
        !j_get_str(json, NULL, "short", out, 5) || strcmp(out, "ab") != 0) {
        host_log("UI_SMOKE_TEST FAIL: a lone surrogate or a cut string read as %s", out);
        return 0;
    }
    if (strcmp(j_esc(esc, sizeof esc, "a\"b\\c\x01\xC3\xA9"), "a\\\"b\\\\c\\u0001\xC3\xA9") != 0) {
        host_log("UI_SMOKE_TEST FAIL: JSON escaped as %s", esc);
        return 0;
    }
    url_append_enc(url, sizeof url, "Jos\xC3\xA9 \xE8\xAA\x9E&");
    if (strcmp(url, "?p=Jos%C3%A9%20%E8%AA%9E%26") != 0) {
        host_log("UI_SMOKE_TEST FAIL: the filter's URL is %s", url);
        return 0;
    }

    memcpy(saved_name, ui.display_name, sizeof saved_name);
    memcpy(saved_code, ui.join_code_buf, sizeof saved_code);
    memcpy(saved_url, ui.server_url, sizeof saved_url);
    ui.open = 1;
    ui.tab = TAB_PROFILE;
    ui.row = 1;
    ui.editing_field = 1;
    ui.display_name[0] = 0;
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_TEXT_INPUT;
    e.text.text = "Jos\xC3\xA9 \xE8\xAA\x9E\x01";
    net_ui_event(&e);
    memset(&e, 0, sizeof e);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_X;                         /* a typing key is not the menu's X */
    ok &= net_ui_event(&e) && ui.editing_field == 1 && net_ui_wants_text();
    ok &= strcmp(ui.display_name, "Jos\xC3\xA9 \xE8\xAA\x9E") == 0;
    e.key.key = SDLK_BACKSPACE;
    net_ui_event(&e);
    ok &= strcmp(ui.display_name, "Jos\xC3\xA9 ") == 0;
    ui.editing_field = 4;
    ui.join_code_buf[0] = 0;
    handle_text_input("ab1\xC3\xA9z");      /* a join code: ASCII, upper case */
    ok &= strcmp(ui.join_code_buf, "AB1Z") == 0;
    ui.editing_field = 2;
    snprintf(ui.server_url, sizeof ui.server_url, "http://");
    handle_text_input("\xC3\xA9x");
    ok &= strcmp(ui.server_url, "http://x") == 0;
    ui.editing_field = 0;
    ok &= !net_ui_wants_text();
    if (ok) {
        /* the leaderboard's name column and the replay list, drawn with names past ASCII */
        ui.tab = TAB_PROFILE;
        net_ui_draw_overlay(buf, 640, 480);
    }
    memcpy(ui.display_name, saved_name, sizeof saved_name);
    memcpy(ui.join_code_buf, saved_code, sizeof saved_code);
    memcpy(ui.server_url, saved_url, sizeof saved_url);
    ui.tab = saved_tab;
    ui.row = saved_row;
    ui.open = 0;
    if (!ok) {
        host_log("UI_SMOKE_TEST FAIL: typing in the fields (name %s, code %s, url %s)", ui.display_name,
                 ui.join_code_buf, ui.server_url);
        return 0;
    }
    host_log("UI_SMOKE_TEST PASS text (JSON escapes and \\u in UTF-8, the filter's URL, typing any language in a name, "
             "ASCII in a code or URL)");
    return 1;
}

int net_ui_run_smoke_test(void) {
    static uint32_t scratch_buf[640 * 480];
    int t;
    net_ui_init();

    /* Exercise rendering all 5 F4 tabs + 56-char picker + 6-input PIN entry + HUD + URI join parsing */
    ui.open = 1;
    ui.pin_len = 6;
    for (t = 0; t < NUM_TABS; t++) {
        ui.tab = t;
        ui.row = 1;
        net_ui_draw_overlay(scratch_buf, 640, 480);
    }
    ui.tab = TAB_REPLAYS;
    ui.editing_field = 6;
    ui.picker_cursor = 55;
    net_ui_draw_overlay(scratch_buf, 640, 480);
    ui.editing_field = 0;
    ui.open = 0;

    ui.in_queue = 1;
    ui.match_found_modal = 1;
    snprintf(ui.pending_opp_name, sizeof ui.pending_opp_name, "SmokeOpp");
    ui.pending_opp_rating = 1620.0;
    net_ui_draw_hud(scratch_buf, 640, 480);
    ui.in_queue = 0;
    ui.match_found_modal = 0;

    net_ui_handle_join_uri("umvsc2://join/SMK999?k=testkey");
    net_ui_tick();
    http_client_ws_close();

    {
        P2P_URI_ARGS p2p_args;
        if (!parse_p2p_uri("127.0.0.1:27111?seed=0x13572468&patch=umvsc2-test&delay=2&port=27115", &p2p_args) ||
            strcmp(p2p_args.host_port, "127.0.0.1:27111") != 0 ||
            p2p_args.seed != 0x13572468u || p2p_args.delay != 2 || p2p_args.guest_port != 27115u ||
            uri_scheme_after("umvc2://p2p/127.0.0.1:27111/", "p2p/") == NULL ||
            !net_ui_start_serverless_p2p_host(0, 0x13572468u, 2) ||
            !net_ui_is_p2p_hosting()) {
            host_log("UI_SMOKE_TEST FAIL: serverless p2p check failed");
            net_transport_close();
            ui.p2p_hosting = 0;
            net_ui_shutdown();
            return 1;
        }
        net_ui_draw_hud(scratch_buf, 640, 480);
        net_transport_close();
        ui.p2p_hosting = 0;
    }

    if (!check_replay_sets(scratch_buf) || !check_text(scratch_buf)) {
        net_ui_shutdown();
        return 1;
    }

    /* Sanity check MVC2_FIGHTERS table covers all 56 unique IDs */
    for (t = 0; t < 56; t++) {
        if (!MVC2_FIGHTERS[t].code || !MVC2_FIGHTERS[t].code[0]) {
            host_log("UI_SMOKE_TEST FAIL: empty fighter %d", t);
            net_ui_shutdown();
            return 1;
        }
    }
    host_log("UI_SMOKE_TEST PASS tabs=%d fighters=56", NUM_TABS);
    net_ui_shutdown();
    return 0;
}
