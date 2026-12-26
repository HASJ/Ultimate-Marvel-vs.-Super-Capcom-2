/*
 * match_bot.h  A scripted player that plays whole matches, and the helpers the match checks share
 * (--versus-rec-check and --netplay-match-check)
 *
 * The bot is state-reactive: it makes the select's picks, attacks from the fight's start, and answers the prompt after
 * the fight with a choice (0 REMATCH, 1 CHARACTER SELECT, 2 QUIT, -1 no answer).
 */

#ifndef MATCH_BOT_H
#define MATCH_BOT_H

#include <stddef.h>
#include <stdint.h>
#include "match_rec.h"
#include "replay.h"

typedef struct MATCH_BOT {
    int f;              /* frames since the match's start */
    int fight_t;        /* frames since the fight began, -1 before */
    int prompt_t;       /* frames since the prompt after it came up, -1 before */
} MATCH_BOT;

void match_bot_init(MATCH_BOT* b);
/* both players' inputs for this frame (mi: the game's state, NULL when it gives none). vary_p2 makes P2's picks
   differ from P1's */
void match_bot_inputs(MATCH_BOT* b, const MVC2_MATCH_INFO* mi, int choice1, int choice2, int vary_p2,
                      uint16_t* p1, uint16_t* p2);

/* the record bytes of a carried state: side 0's wins, losses and draws, then side 1's (after the version and the
   options; see dc_match_get_carry) */
#define CARRY_REC(c, side, k) ((c)[1 + 64 + (side) * 5 + (k)])
#define REMATCH_HANDICAP(w) (1 + 64 + 10 + 4 + (w) * 6 + 5)
#define CARRY_GAMES(c, side) (CARRY_REC(c, side, 0) + CARRY_REC(c, side, 1) + CARRY_REC(c, side, 2))

int  match_check_same_teams(const MVC2R_HEADER* a, const MVC2R_HEADER* b);
int  match_check_load_hdr(const char* path, MVC2R_HEADER* out);
void match_check_dir_of(const char* path, char* out, size_t cap);
/* the file's KO chapters and carry, and whether it re-simulates from a canonical boot with no mismatch. A failure is
   logged with tag ("VERSUS_REC", ...) in front */
int  match_check_resim(const char* tag, const char* path, uint32_t* out_kos, uint8_t* out_carry, uint32_t* out_carry_len);
/* the frame of the first check that failed in the last match_check_resim (0: none did) */
uint32_t match_check_first_mismatch(void);

#endif
