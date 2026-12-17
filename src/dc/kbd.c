/* The keyboard: a real one's keys read as a pad's (kbd_read). The network lobby's text entry, which lived here with the
   kana input and the kana-kanji conversion, was removed after v0.6.84.5.2, the last version tag that holds it. */
#include "player.h"
#include "shinobi.h"

/* the keys read as a pad's: the arrows, Enter and Esc */
static Uint16 kbd_key_tbl[6][2] = {
	{ 0x4f, KEY_RIGHT }, { 0x50, KEY_LEFT }, { 0x51, KEY_DOWN }, { 0x52, KEY_UP }, { 0x28, KEY_LK }, { 0x29, KEY_HK }
} ;

static Uint8 kbd_cnt[6] ;	/* how long each has been held */

void kbd_read( void )
{
	int i, j ;
	Uint16 sw ;

	sw = 0 ;
	if( kbd_data ){
		kbd_old = kbd_now ;
		for( i = 0 ; i < 6 ; i ++ ){
			for( j = 0 ; j < 6 ; j ++ ){
				if( kbd_key_tbl[i][0] == kbd_data->key[j] ){
					sw |= kbd_key_tbl[i][1] ;
					break ;
				}
			}
		}
		kbd_now = sw ;
		kbd_on = kbd_rep = 0 ;
		for( i = 0 ; i < 6 ; i ++ ){
			if( kbd_key_tbl[i][1] & ~kbd_old & kbd_now ){
				kbd_on |= kbd_key_tbl[i][1] ;
			} else if( kbd_key_tbl[i][1] & kbd_now ){
				if( ++kbd_cnt[i] > 30 ){
					if( kbd_cnt[i] > 35 ){
						kbd_cnt[i] = 30 ;
						kbd_rep |= kbd_key_tbl[i][1] ;
					}
				}
			} else {
				kbd_cnt[i] = 0 ;
			}
		}
	}
}
