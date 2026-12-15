#ifndef BUTTON_PAIR_H
#define BUTTON_PAIR_H

/* The pair must just have become complete. Reject either button held
   continuously since before the window, even if the other is fresh. */
static inline int button_pair_pressed( unsigned pair, int gap, unsigned held,
                                      unsigned last, unsigned two, unsigned three, unsigned four )
{
	unsigned stale = last ;
	if( ( held & pair ) != pair || ( last & pair ) == pair ) return 0 ;
	if( gap >= 1 ) stale &= two ;
	if( gap >= 2 ) stale &= three ;
	if( gap >= 3 ) stale &= four ;
	return !( stale & pair ) ;
}

#endif
