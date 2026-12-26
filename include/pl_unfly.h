/* Unfly (src/pl_unfly.c): the fliers' move, 22+KK, on the ground or in the air: a flight that takes off in half the frames of
   the normal one (214+KK) with unfly on; pressed in a flight it only puts unfly on. While unfly is on their air normals are
   not counted, and it takes hyper gauge until it is put off or the gauge is empty. */
#ifndef PL_UNFLY_H
#define PL_UNFLY_H

#define UNFLY_DRAIN_FRAMES	300	/* the frames one gauge level (144 points) lasts: 5 seconds; not under 144 */
#define UNFLY_ASSIST_COST	36	/* an assist called while it is on costs this many points more: a quarter of a level (partner_ck, src/pl_com.c) */

extern Uint8 pl_unfly_flight( const PLAYER_WORK *pl_w );
extern void pl_unfly_set( PLAYER_WORK *pl_w, int on );
extern int pl_unfly_ck( PLAYER_WORK *pl_w );
extern void pl_unfly_main( PLAYER_WORK *pl_w );
extern void pl_unfly_rise( PLAYER_WORK *pl_w );

#endif
