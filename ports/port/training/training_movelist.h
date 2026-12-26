/*
 * training_movelist.h  Part 5 in-training movelist overlay: the paged frame-data table of the P1 point character,
 * read on demand from movelists/char_XX.ml (written by tools/c/build/gen_movelists)
 */

#ifndef MVC2_TRAINING_MOVELIST_H
#define MVC2_TRAINING_MOVELIST_H

#include <stdint.h>

#define ML_CHARS      59      /* character ids 0x00..0x3a */
#define ML_MAX_MOVES  128
#define ML_MAX_ASSISTS 4
#define ML_MAX_TRAITS 24
#define ML_MAX_NOTES  32

typedef enum ML_TAB {
    ML_TAB_ALL = 0,
    ML_TAB_NORMALS,
    ML_TAB_SPECIALS,
    ML_TAB_HYPERS,
    ML_TAB_INFO,
    ML_TAB_COUNT
} ML_TAB;

void training_movelist_init(void);

/* the shown character aside: assist 0 to 2 of any, its move's name and its kind; 0 when there is no movelist */
int  training_movelist_assist(int id, int no, const char** name, const char** kind);
int  training_movelist_is_open(void);
void training_movelist_set_open(int on);        /* only turns on in a live training fight; never in netplay or replays */
void training_movelist_toggle(void);

void training_movelist_tick(void);              /* closes itself outside the fight and follows the P1 point character */
void training_movelist_forget(int id);         /* the character's page is read again: its file has changed */
void training_movelist_session_start(void);     /* a training session began: reopens the overlay if the player left it open */
int  training_movelist_has_hud(void);
int  training_movelist_key(int scancode, int ctrl_held, int repeat);   /* non-zero: the key was taken */
int  training_movelist_action(const char* name);                      /* MVC2_TRAINING_KEYS: movelist mlnext mlprev mltab mlclose */
void training_movelist_draw_hud(uint32_t* argb, int w, int h);

/* the state, for the self-test */
int  training_movelist_tab(void);
int  training_movelist_scroll(void);
int  training_movelist_char(void);
int  training_movelist_row_count(void);
int  training_movelist_view_rows(void);

int  training_movelist_run_check_cli(void);     /* --movelist-check */

#endif
