/* Morrigan's Mirror Image (hyper combo, 22PP on the ground): an install that puts her double, Lilith,
   on the far side of the opponent's point character (off the screen or beyond the stage's wall when she stands far from him), where it repeats what she does, mirrored
   (src/pls03_mirror.c). */
#ifndef PL03_MIRROR_H
#define PL03_MIRROR_H

#include "pl03_def.h"

/* pl_sp_type: her table's spare entry 0x0c */
/* pl03_sp_mirror (12), Mirror Image's start, is in pl03_def.h with the other pl_sp_type values, where the generators read the names */

/* the install's cost and drain: it takes one gauge level to start, then one level (144 points)
   every 600 frames, a point at a time, until the gauge is empty */
#define	PL03_MIRROR_DRAIN_FRAMES	600
#define	PL03_MIRROR_LEVEL_POINTS	144

/* while it is on, each Soul Fist (ground, air, diagonal, horizontal aerial; not the Soul Drains)
   costs this many gauge points (15% of a level) and can't be thrown without them */
#define	PL03_MIRROR_SHOT_POINTS		22

/* the install's state lives in her tlocal at this offset, past PL03_LOCAL_W, so that it does not
   move when her own work grows; pl03_tlocal_init keeps it through a tag-in */
#define	PL03_MIRROR_OFS			0x60

typedef struct PL03_MIRROR_W {
	PLAYER_WORK	*copy_w;	/* 00: the double (pls03_mirror's work), 0 while there is none */
	Uint8	on;				/* 04: the install is on */
	Uint8	end_why;		/* 05: how it last ended (PL03_MIRROR_END_...); 0 while on */
	Uint8	col_on;			/* 06: her start pose has her intro's colours on */
	Uint8	push_no;		/* 07: pl_push: the work number + 1 of the opponent whose place was noted below at the last push check, 0 for none */
	Sint32	drain_acc;		/* 08: the drain's remainder: 144 a frame, a point taken for each 600 */
	COM_WORK	com_w;		/* 0c: the 22PP command (her com_w0 to com_w12 are all taken) */
	Float	push_x[2];		/* 14: her x and his x at the last push check, while the double follows */
} PL03_MIRROR_W;

/* end_why */
#define	PL03_MIRROR_END_GAUGE	1	/* the gauge ran out */
#define	PL03_MIRROR_END_HAND	2	/* 22PP again */
#define	PL03_MIRROR_END_HYPER	3	/* she started another hyper combo */
#define	PL03_MIRROR_END_ROUND	4	/* the round ended */
#define	PL03_MIRROR_END_KO		5	/* she was knocked out */

#define	PL03_MIRROR( pl )	( ( PL03_MIRROR_W * )( ( Uint8 * )( pl )->tlocal + PL03_MIRROR_OFS ) )

/* her own work must end before the install's state, and the state must fit in tlocal */
typedef char pl03_mirror_fits[( sizeof( PL03_LOCAL_W ) <= PL03_MIRROR_OFS
	&& PL03_MIRROR_OFS + sizeof( PL03_MIRROR_W ) <= sizeof( ( ( PLAYER_WORK * )0 )->tlocal ) ) ? 1 : -1] ;

extern void pl03_mirror_main( PLAYER_WORK *pl_w );	/* her slot 0 (pl03_main) runs it each frame first */
extern int pl03_mirror_ck( PLAYER_WORK *pl_w );	/* her command check (pl03_com_ck): 22PP */
extern void pl03_sp_mirror_move( PLAYER_WORK *pl_w );	/* the hyper's start, pl_sp_tbl entry 0x0c */
extern void pl03_mirror_tlocal_keep( PLAYER_WORK *pl_w, PL03_MIRROR_W *save, int restore );
extern int pl03_mirror_shot_pay( PLAYER_WORK *pl_w );	/* her Soul Fist commands: 0 when she can't pay for one */
/* training's character state MVC2_CS_MORRIGAN_MIRROR (src/dc/training_api.c): -1 when she is not Morrigan */
extern int pl03_mirror_train_set( PLAYER_WORK *pl_w, int on );
extern int pl03_mirror_train_get( PLAYER_WORK *pl_w );
/* the push between the point characters (pl_push, src/pl_sub.c): while the double follows her, her body does not shove him */
extern PLAYER_WORK *pl03_mirror_push_hold( PLAYER_WORK *a, PLAYER_WORK *b, Float *keep );
extern void pl03_mirror_push_end( void );	/* once a frame, after the pushes */
/* the hit log of MVC2_MIRROR_TRACE (pls03_mirror.c), called by pl_damage (src/pl_dmg.c) */
extern void pl03_mirror_hit_log( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, int how, int vit_old );

#endif
