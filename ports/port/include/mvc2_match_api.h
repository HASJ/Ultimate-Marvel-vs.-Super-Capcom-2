/*
 * mvc2_match_api.h  Canonical match control & introspection bridge between Dreamcast game module and host
 */

#ifndef MVC2_MATCH_API_H
#define MVC2_MATCH_API_H

typedef struct MVC2_MATCH_INFO {
    unsigned char ready;
    unsigned char in_select;
    unsigned char in_fight;
    unsigned char match_over;
    signed char winner_side;
    unsigned char stage_no;
    unsigned char vs_st;
    unsigned char routine_0;
    unsigned char routine_1;
    unsigned char p1_char[3];
    unsigned char p1_assist[3];
    unsigned char p1_color[3];
    unsigned char p2_char[3];
    unsigned char p2_assist[3];
    unsigned char p2_color[3];
    /* added for replay chapters: 1 once that team slot's character is KO'd (ko_flag). An older patch does not fill
       them, so the host clears the struct before every call */
    unsigned char p1_ko[3];
    unsigned char p2_ko[3];
    /* added for local versus recordings: the game's mode (HOME_ARCADE 0, HOME_VERSUS 1, HOME_TRAINING 2), and 1 when
       the info comes from a patch that fills this field (older ones leave it 0) */
    unsigned char home_mode;
    unsigned char has_home_mode;
    /* 1 when the patch has get_carry and set_carry below (an older one's table ends before them), and fills r_no_0:
       the game's task (1 the menus, 2 a game: its select and fights) */
    unsigned char has_carry;
    unsigned char r_no_0;
    unsigned char r_no_1;       /* the task's step: in the attract (task 1), 7 is the title that START leaves and 8
                                   the memory card's screen at start-up */
    unsigned char r_no_2;       /* the step's scene: on the card screen 3 offers to make a file, 4 (card full) and 5
                                   (no card) only go on without saving */
} MVC2_MATCH_INFO;

/* pinned like the training structs (the layout rule in mvc2_training_api.h): it grew by appended bytes before the rule
   (has_home_mode, has_carry, r_no_*), which the host copes with by clearing it before each call. A byte added now
   is a change of a layout a newer patch would write into an older exe's struct: it needs a new entry. */
_Static_assert(sizeof(MVC2_MATCH_INFO) == 39, "MVC2_MATCH_INFO never changes (see mvc2_training_api.h)");

/* the state a local versus match carries in from the one before it, which a canonical start would lose: the options
   (round time, speed, the button config), each side's versus record (wins, losses, draws, the wins in a row), and a
   rematch picked at the prompt after the fight (the last select's teams and stage), and how each side's cursor moves over
   the select. The game owns the bytes; the host stores them in the replay and gives them back after the same canonical start */
#define MVC2_CARRY_MAX 128

typedef struct MVC2_MATCH_API {
    int (*is_ready)(void);
    void (*start_versus)(unsigned int seed);
    void (*start_training)(void);
    void (*get_info)(MVC2_MATCH_INFO* out);
    int (*get_carry)(unsigned char* out, int cap);     /* the bytes written, 0 if it cannot */
    /* right after start_versus. The carry is checked whole first (check_carry): 1 when it was applied, 0 when it was
       refused and nothing was written. It may come from the other player or from a replay file */
    int (*set_carry)(const unsigned char* in, int len);
    int (*check_carry)(const unsigned char* in, int len);  /* 1 when every value in it is one the game can have */
} MVC2_MATCH_API;

#endif
