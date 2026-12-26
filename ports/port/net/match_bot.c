/*
 * match_bot.c  A scripted player that plays whole matches, and the helpers the match checks share (see match_bot.h)
 */

#include <stdio.h>
#include <string.h>

#include "match_bot.h"
#include "playback.h"
#include "naomi_host.h"
#include "naomi_input.h"

void match_bot_init(MATCH_BOT* b) {
    b->f = 0;
    b->fight_t = -1;
    b->prompt_t = -1;
}

/* P1 walks in and chains light to hard attacks at a P2 that does nothing, so that characters fall */
static uint16_t attack_input(int t) {
    int m = t % 40;
    uint32_t p = 0;
    if (m < 4) p = JVS_B1;
    else if (m >= 8 && m < 12) p = JVS_B4;
    else if (m >= 16 && m < 20) p = JVS_B2;
    else if (m >= 24 && m < 28) p = JVS_B5;
    else p = JVS_RIGHT;
    return net_pack_input(p);
}

/* the prompt after the fight: a moment, then DOWN as many times as the choice and LP (0 rematch, 1 character
   select, 2 quit) */
static uint16_t prompt_input(int t, int choice) {
    if (t < 60) return 0;
    t -= 60;
    if (t / 8 < choice) return t % 8 == 0 ? net_pack_input(JVS_DOWN) : 0;
    t -= choice * 8;
    return t >= 4 && t < 8 ? net_pack_input(JVS_B1) : 0;
}

void match_bot_inputs(MATCH_BOT* b, const MVC2_MATCH_INFO* mi, int choice1, int choice2, int vary_p2,
                      uint16_t* out_p1, uint16_t* out_p2) {
    int f = b->f++;
    uint16_t p1 = 0, p2 = 0;
    if (b->fight_t < 0 && mi != NULL && mi->in_fight) {
        b->fight_t = 0;
    }
    if (b->fight_t >= 0 && b->prompt_t < 0 && mi != NULL && mi->match_over && !mi->in_fight) {
        b->prompt_t = 0;
    }
    if (b->prompt_t >= 0) {
        p1 = choice1 >= 0 ? prompt_input(b->prompt_t, choice1) : 0;
        p2 = choice2 >= 0 ? prompt_input(b->prompt_t + 20, choice2) : 0;     /* a little before P1 */
        b->prompt_t++;
    } else if (b->fight_t >= 0) {
        p1 = attack_input(b->fight_t++);
    } else {
        replay_scripted_match_inputs(f, &p1, &p2);     /* its picks, then the presses that finish the select */
        if (vary_p2) {
            uint32_t v = net_unpack_input(p2);
            if (v & JVS_B1) {
                v = (v & ~(uint32_t)JVS_B1) | JVS_B2;   /* HP for LP: another colour */
            }
            if (f % 12 == 6 || (f < 45 && f % 2 == 0)) {
                v |= JVS_RIGHT;     /* the cursor kept moving: other characters, and the handicap at the stage */
            }
            p2 = net_pack_input(v);
        }
    }
    *out_p1 = p1;
    *out_p2 = p2;
}

int match_check_same_teams(const MVC2R_HEADER* a, const MVC2R_HEADER* b) {
    return memcmp(a->teams, b->teams, sizeof a->teams) == 0 && a->stage_no == b->stage_no;
}

int match_check_load_hdr(const char* path, MVC2R_HEADER* out) {
    MVC2R_FILE file;
    mvc2r_init(&file);
    if (!mvc2r_load(&file, path)) return 0;
    *out = file.hdr;
    mvc2r_free(&file);
    return 1;
}

void match_check_dir_of(const char* path, char* out, size_t cap) {
    char* s;
    snprintf(out, cap, "%s", path);
    s = strrchr(out, '/');
    if (s == NULL || (strrchr(out, 0x5C) != NULL && strrchr(out, 0x5C) > s)) {
        s = strrchr(out, 0x5C);
    }
    if (s != NULL) {
        *s = 0;
    } else {
        out[0] = 0;
    }
}

static uint32_t first_mismatch;

uint32_t match_check_first_mismatch(void) {
    return first_mismatch;
}

int match_check_resim(const char* tag, const char* path, uint32_t* out_kos, uint8_t* out_carry, uint32_t* out_carry_len) {
    MVC2R_FILE file;
    uint32_t i, mismatches;
    first_mismatch = 0;
    mvc2r_init(&file);
    if (!mvc2r_load(&file, path)) {
        host_log("%s FAIL: %s does not load", tag, path);
        return 0;
    }
    *out_kos = 0;
    for (i = 0; i < file.chapter_count; i++) {
        *out_kos += file.chapters[i].kind == MVC2R_CH_KO;
    }
    memcpy(out_carry, file.carry, file.carry_len);
    *out_carry_len = file.carry_len;
    mvc2r_free(&file);
    if (!replay_session_open(path)) {
        host_log("%s FAIL: the recording %s does not open", tag, path);
        return 0;
    }
    while (pb_cur() < pb_frame_count() && pb_step(0, 0)) {
        if (first_mismatch == 0 && pb_mismatches() != 0) {
            first_mismatch = pb_cur();
        }
    }
    mismatches = pb_mismatches();
    replay_session_close();
    if (mismatches != 0) {
        host_log("%s FAIL: %s does not re-simulate (%u mismatches)", tag, path, mismatches);
        return 0;
    }
    return 1;
}
