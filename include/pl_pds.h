/* PDS, the property deterioration system: a flagged move repeated in one combo deals less on every use and, past its
   free uses, loses its properties step by step (src/pl_pds.c). */
#ifndef PL_PDS_H
#define PL_PDS_H

#define PDS_FREE_USES	3	/* uses of a flagged move in a combo that keep every property but the damage */
#define PDS_DMG_PCT		80	/* the percent of the last use's damage each repeat deals */
#define PDS_STEP_ALL	200	/* a pds_step past every step of any move: the move no longer combos */
#define PDS_SLOTS		6	/* flagged moves followed in one combo on one victim (PLAYER_WORK's pds_key and pds_cnt) */

/* pds_strip: what a hit of a flagged move has lost, the strongest property first */
#define PDS_NO_BOUNCE	0x01	/* step 1: its ground or wall bounce; it keeps its knockdown */
#define PDS_NO_HARD		0x02	/* step 2: its hard knockdown is a soft one */
#define PDS_TECH		0x04	/* step 3: the air recovery it refused is allowed */
#define PDS_STUN_MASK	0x30	/* step 4: how many times its hit stun has been cut, 0 to 3 */
#define PDS_STUN_SHIFT	4
#define PDS_END			0x80	/* step 5: it no longer combos */

extern void pl_pds_combo_reset( PLAYER_WORK *dm_w );
extern void pl_pds_move_start( PLAYER_WORK *at_w );
extern void pl_pds_on_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, const HIT_DATA *hd );
extern Float pl_pds_dmg( PLAYER_WORK *dm_w, Float dmg );
extern void pl_pds_react( PLAYER_WORK *dm_w );
extern int pl_pds_zuri_steps( PLAYER_WORK *dm_w );
extern void pl_pds_free_trace( const PLAYER_WORK *dm_w );

#endif
