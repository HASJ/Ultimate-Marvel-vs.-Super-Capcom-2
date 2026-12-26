/* The new select screens: what the game tells the port that draws them (host_select*, ports/port/nl/select_draw.c), and
   each side's way of moving over the roster (sel_look.c). Plain C, for the host includes it too. */
#ifndef SEL_LOOK_H
#define SEL_LOOK_H

/* the screens; a side's layout is one of them too: SELECT_CLASSIC walks the game's own grid */
enum { SELECT_CLASSIC, SELECT_RIBBON, SELECT_GLOBE, SELECT_SPREAD, SELECT_REELS, SELECT_SCREENS };

#define SELECT_CHARS	59	/* the characters' ids, 0 to 0x3a (three of them, 0x18 to 0x1a, are on no screen) */

/* what the scene is doing: the first six are Sys->r_no_3 less one */
enum {
	SELECT_ENTER,		/* the camera and the faces come in: step 0 set-up, 1 the wait (count falls to 0), 2 the way in */
	SELECT_STAGE,		/* the versus: the stage and the handicaps, before the characters. step 1: chosen, count falls from 60 */
	SELECT_PICK,		/* the sides choose */
	SELECT_LEAVE,		/* two sides chose. step 0 set-up, 1 count falls from 20, 2 from 50, 3 the way out, 4 the fade, from 20 */
	SELECT_CPU,			/* one side chose: the computer's team is shown (from step 2 on), then the way out (8) and the fade (9) */
	SELECT_OVER,		/* the scene's last frame */
	SELECT_NEXT			/* the scene between a one-player game's fights (sel_main), whose steps are its own */
};

/* what a side is doing in SELECT_PICK */
enum {
	SELECT_AWAY,		/* has not joined */
	SELECT_COMING,		/* its faces come in */
	SELECT_BROWSE,		/* its cursor is on member `member`'s character */
	SELECT_ASSIST,		/* that character is taken: its colour is set, and its assist is being chosen */
	SELECT_SPEED,		/* its team is whole: it chooses the speed */
	SELECT_READY		/* its team is whole and it waits, or the scene is past the choosing */
};

typedef struct {
	int fighter;		/* the character, 0 to 0x3a: under the cursor, or taken. It means something once shown or picked */
	int colour;			/* 0 to 5, once picked */
	int assist;			/* 0 to 2: the assist plate's cursor, then the choice */
	int picked;			/* the character is taken */
	int done;			/* and the assist too */
	int shown;			/* the member has a sprite to be drawn (host_select_foot is asked for its place) */
	int posing;			/* which plays its taunt and win pose, not the standing one */
	const unsigned short *normal;	/* the eight palette lines (128 colours, ARGB4444) of `colour`, once picked; NULL while its file is not in */
} SELECT_MEMBER;

typedef struct {
	int in;				/* a player's, or the computer's */
	int cpu;			/* the computer's */
	int step;			/* SELECT_AWAY to SELECT_READY */
	int member;			/* the one being chosen, 0 to 2; 2 too once all are */
	int layout;			/* sel_look: how its cursor moves, whatever screen is drawn */
	int handicap;		/* 0 to 4, 2 normal */
	int call;			/* nobody plays it, and the game writes PRESS START BUTTON for it: the line (disp_line), or 0 */
	unsigned open[2];	/* the characters that can be chosen, a bit each: a clear bit is a locked one */
	unsigned free[2];	/* those it can still take: open less its own team's, unless every side may take the same one again */
	SELECT_MEMBER of[3];
} SELECT_SIDE;

/* made anew for each drawn frame; nothing of it is kept in the game */
typedef struct {
	int scene;			/* SELECT_ENTER to SELECT_NEXT */
	int step, substep;	/* the scene's own (Sys->r_no_4 and r_no_5) */
	int count;			/* and its counter (Sys->cnt_0), which falls to 0 where the scene waits */
	int clock;			/* counts every frame of the game, 60 a second */
	int versus;			/* the home's versus */
	int stage;			/* the stage's number */
	int stage_cursor;	/* in the versus: the cursor on the stages, 0 a random one */
	int speed;			/* 0 normal, 1 turbo */
	int timer;			/* the seconds left, or -1 where no time runs */
	SELECT_SIDE side[2];
} SELECT_VIEW;

#ifdef __cplusplus
extern "C" {
#endif

/* The host's. A patch binds them by name: none changes its arguments, nor SELECT_VIEW its fields, once a version with them
   is out; what a later game has to say goes into a call of its own. */

/* the scene opens: the host takes up which screen it draws. Nothing of it is in the game's state */
void host_select_open( void );
/* a side's layout, SELECT_CLASSIC to SELECT_REELS, asked as the scene opens and for the carry of the match that comes
   (dc_match_get_carry, system.c). The same on every machine that plays the match: nothing else in the game's logic asks
   the host */
int host_select_layout( int side );
/* this frame is drawn, and in a new screen */
int host_select_on( void );
/* draw the screen */
void host_select( const SELECT_VIEW *view );
/* after host_select, for each member shown: where its sprite's feet are in the 640 by 480 screen, how many of its pixels
   one of the sprite's takes, and its depth as w (a layer of the host's at 1/w). Asked with pass 0, 1, ... and the sprite
   drawn for each, as the host may want its silhouettes behind it, in the colours the host has then set; 0: no more */
int host_select_foot( int side, int member, int pass, float *x, float *y, float *scale, float *w );
/* 1: what the game draws from here to host_select_hide( 0 ) only leaves the library's state as drawing leaves it */
void host_select_hide( int on );

#ifdef __cplusplus
}
#endif

#endif
