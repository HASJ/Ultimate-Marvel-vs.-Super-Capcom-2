/* PDS, the property deterioration system: a flagged move repeated in one combo deals less on every use and, past its
   free uses, loses its properties step by step (src/pl_pds.c). */
#ifndef PL_PDS_H
#define PL_PDS_H

#define PDS_FREE_USES	3	/* uses of a flagged move in a combo that keep every property but the damage */
#define PDS_DMG_PCT		80	/* the percent of the last use's damage each repeat deals */
#define PDS_SLOTS		6	/* flagged moves followed in one combo on one victim (PLAYER_WORK's pds_key and pds_cnt) */

extern void pl_pds_combo_reset( PLAYER_WORK *dm_w );
extern void pl_pds_move_start( PLAYER_WORK *at_w );
extern void pl_pds_on_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, const HIT_DATA *hd );
extern Float pl_pds_dmg( PLAYER_WORK *dm_w, Float dmg );

#endif
