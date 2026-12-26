/* The bars under the combo count (ef12_bar.c). Include after pl_pds.h, for PDS_BAR_INFO. */
#ifndef EF12_BAR_H
#define EF12_BAR_H

extern void ef12_bar_draw( const PLAYER_WORK *ew, const PLAYER_WORK *victim, const PDS_BAR_INFO *bar, int has_hit_chr, int pbgc );
extern void ef12_badge_draw( int side, const char *word );

#endif
