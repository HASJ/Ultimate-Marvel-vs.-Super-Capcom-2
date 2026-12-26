/*
 * sprite_host.c  sprite.c, with three changes
 *
 * A frame rollback replays without drawing it skips sprite_tex_set's unpacking and texture loads: they only feed the
 * picture, and the next frame drawn makes them again. Its tile list (tile_top, tile_cnt), which the state keeps, is
 * still made.
 *
 * On the PSP, a sprite's tile is a 32 by 32 PAL4 texture reloaded from the cells unpacked for the frame, and its
 * sprite draws, point sampled, only the corner its first bytes hold; the rest is whatever the buffer held after them.
 * The reload is told how many bytes that is, so the rest doesn't make each tile a new texture.
 *
 * Not on the PSP and the 3DS: before a fighter's sprite is drawn, the library is told which cell each of its textures
 * holds, and draws it with the fighter's palette sections (nl_section.h); and as the palette is made, whose lines each
 * place's are. Both are read from the game's memory as it is then, and nothing is written to it. In the same place the
 * pictures of the fighters picked or in a fight are asked for (nl_painting.h), so that they are made before the versus
 * screen or the life bars show one.
 */

#include "player.h"
#include "naomi_state.h"
#include "select.h"
#include "../nl/nl_section.h"
#include "../nl/nl_painting.h"

static int undrawn;     /* in sprite_tex_set on a replayed frame that isn't drawn */

#ifdef __psp__
extern int nlCommonTextureReloadDrawn( int index, const void *texels, int drawn ) ;
#define nlCommonTextureReloadA( tex, dst ) ( undrawn ? 0 : nlCommonTextureReloadDrawn( tex, dst, bytes ) )
#else
#define nlCommonTextureReloadA( tex, dst ) ( undrawn ? 0 : nlCommonTextureReloadA( tex, dst ) )
#endif
#define lz_unpack( src, size, dst ) ( undrawn ? 0 : lz_unpack( src, size, dst ) )
#define nlSpriteChangePalette( tex, col ) ( undrawn ? 0 : nlSpriteChangePalette( tex, col ) )
#define sprite_tex_set sprite_tex_set_all
#ifdef NL_SECTIONS
#define sprite_disp sprite_disp_all
#endif
#include "sprite.c"
#undef sprite_tex_set
#undef sprite_disp

int sprite_tex_set( PLAYER_WORK *w )
{
	int n ;

	undrawn = !board_drawn() ;
	n = sprite_tex_set_all( w ) ;
	undrawn = 0 ;
	return n ;
}

#ifdef NL_SECTIONS
/* whose palette lines each of the six places' are, and that fighter's colours */
static void section_lines( void )
{
	PLAYER_WORK *pl_w ;
	int i, place, taken ;

	taken = 0 ;
	for( i = 0 ; i < 6 ; i ++ ){
		pl_w = &pl_work[i] ;
		place = ( pl_w->col_no - NL_SECTION_LINE ) >> 3 ;
		if( pl_w->col_adrs == 0 || pl_w->col_no & 7 || place < 0 || place >= NL_SECTION_PLACES || taken >> place & 1 ) continue ;
		taken |= 1 << place ;
		nl_section_lines( place, pl_w->load_type, pl_w->pl_color, ( Uint16 * )pl_w->col_adrs + pl_w->pl_color * 128 ) ;
	}
	for( i = 0 ; i < NL_SECTION_PLACES ; i ++ ) if( !( taken >> i & 1 ) ) nl_section_lines( i, -1, 0, 0 ) ;
}

#ifdef NL_PAINTINGS
/* the select, the versus screen and what is between them: the fight has not loaded the palettes */
#define PLAY_SCENE( no ) ( Sys->r_no_0 == 2 && Sys->r_no_1 == 1 && Sys->r_no_2 == ( no ) )
static int before_fight( void )
{
	return PLAY_SCENE( 1 ) || ( PLAY_SCENE( 2 ) && Sys->r_no_3 < 3 ) ;
}

/* a fighter's colour and its eight lines: from the fight's memory, or from the disc before they are there. 0 when
   there are none */
const Uint16 *painting_lines( PLAYER_WORK *w, int *color )
{
	const Uint16 *lines ;

	if( !before_fight() && w->col_adrs ){
		*color = w->pl_color ;
		return ( Uint16 * )w->col_adrs + w->pl_color * 128 ;
	}
	lines = 0 ;
#ifdef TARGET_DC
	*color = w->load_color ;
	if( w->load_type >= 0 && w->load_color >= 0 && w->load_color < 6 && ( lines = nl_painting_colours( w->load_type ) ) ) lines += w->load_color * 128 ;
#endif
	return lines ;
}

/* the pictures of the six fighters in the colours they wear, from the moment each is picked */
static void paintings_want( void )
{
	PLAYER_WORK *pl_w ;
	const Uint16 *lines ;
	int i, color, picks, fight ;

	if( !nl_painting_asks( !before_fight() ) ) return ;
	/* by a side's marks while it picks, and while the computer's next team has no colours yet (sel_main_pl_set) */
	picks = PLAY_SCENE( 1 ) || ( PLAY_SCENE( 2 ) && Sys->r_no_3 == 1 ) ;
	fight = !before_fight() && vs_sys_work.vs_st >= VS_WAIT && vs_sys_work.vs_st <= VS_WIN ;
	for( i = 0 ; i < 6 ; i ++ ){
		pl_w = &pl_work[i] ;
		if( fight ? !pl_w->col_adrs || !pl_w->pic_adrs
		 : picks ? !( sel_w.pick_flag[i & 1] >> i / 2 & 1 ) : !( PLAY_SCENE( 2 ) && Sys->r_no_3 < 4 ) ) continue ;
		if( ( lines = painting_lines( pl_w, &color ) ) ) nl_painting_want( pl_w->load_type, color, lines ) ;
	}
	nl_painting_frame() ;
}
#endif

/* the main program's call at each vertical blank comes here (ld's --wrap, CMakeLists) */
extern void __real_nlLoadCorePaletteData( void ) ;
void __wrap_nlLoadCorePaletteData( void )
{
	section_lines() ;
#ifdef NL_PAINTINGS
	paintings_want() ;
#endif
	__real_nlLoadCorePaletteData() ;
}

/* The library told what a fighter's sprite is drawn from, as sprite_put and sprite_set_put find it: its cells, in
   their order, and their textures */
static void section_sprite( PLAYER_WORK *w, int id )
{
	Uint8 *buff ;
	SPR_TILE *tile ;
	Uint8 *cell, *map ;
	Uint16 *p ;
	int spr, cnt, tex, n, i, cw, ch ;

	spr = w->spr_no & SPR_NO_MASK ;
	p = ( Uint16 * )( w->spr_adrs + ( ( Sint32 * )w->spr_adrs )[spr] ) ;
	cnt = *p ++ ;
	tile = &tile_buff[w->tile_top] ;
	tex = w->tile_top + tile_disp_top ;
	map = ( Uint8 * )( ( Uint16 * )w->spr_set_buff + 0x110 ) ;
	if( w->spr_no & SPR_NO_SET ) map += ( ( Uint16 * )w->spr_set_buff )[w->spr_no & 0x1ff] ;
	for( i = 0 ; i < cnt ; i ++, p += 4 ){
		cell = w->cell_adrs + ( ( Sint32 * )w->cell_adrs )[PART( p )->no] ;
		cw = cell[2] * 8 ;
		ch = cell[3] * 8 ;
		if( w->spr_no & SPR_NO_SET ){
			tex = map[i] + w->work_no * 256 + 0x390 ;
			n = 1 ;
		} else {
			n = tile->cnt + 1 ;
			if( tile + n > &tile_buff[0x180] ) return ;
			if( tile->size * tile->size * n != cw * ch ) return ;
			tile += n ;
		}
		if( !nl_section_draw( id, spr, i, PART( p )->no, 0, cw, ch, tex, n ) ){
			buff = nl_section_room() ;
			lz_unpack( ( Sint8 * )cell + 4, cw * ch >> 1, buff ) ;
			nl_section_draw( id, spr, i, PART( p )->no, buff, cw, ch, tex, n ) ;
		}
		tex += n ;
	}
}

int sprite_disp( PLAYER_WORK *w )
{
	int i, n ;

	for( i = 0 ; i < 6 ; i ++ ) if( w->cell_adrs == pl_work[i].cell_adrs ) break ;
	if( i == 6 || w->spr_no == -1 || w->cell_adrs == 0 || !nl_section_has( pl_work[i].load_type ) ) return sprite_disp_all( w ) ;
	section_lines() ;
	section_sprite( w, pl_work[i].load_type ) ;
	n = sprite_disp_all( w ) ;
	nl_section_done() ;
	return n ;
}
#endif

/* The select scene's six previews can ask for more than the 0x180 tiles a frame has: Doctor Doom's win pose alone takes
   228 and Sentinel's taunt 118. What does not fit goes into a second run as long, the list's other half, whose textures
   are those of the fight's sprite sets: the select has none, and every scene starts with all textures freed. */
#define MORE_TEX	0x390
#define MORE_TOP( top )	( MORE_TEX - 0x180 + ( ( top ) == 400 ? 0x180 : 0 ) )	/* where tile_load_top and tile_disp_top are for it */

/* right after Texture_Init, whose list of textures (sprite_init) this loads again for the second run */
void sprite_more_init( void )
{
	if( sprite_keep_flag ) return ;
	nlSetCommonTextureOffset( MORE_TEX ) ;
	nlSpriteLoadTexture( SYS_TEX_LIST, SYS_TEX ) ;
	nlSetCommonTextureOffset( 0 ) ;
}

/* sprite_tex_set, in the second run where the first has no room; -1 when neither has */
int sprite_more_set( PLAYER_WORK *w )
{
	SPR_TILE *p = tile_p ;
	Sint32 cnt = tile_cnt ;
	Uint32 top = tile_load_top ;
	int n ;

	n = sprite_tex_set( w ) ;
	if( n >= 0 ) return n ;
	tile_cnt = 0x180 + tile_more_cnt ;
	tile_p = &tile_buff[tile_cnt] ;
	tile_load_top = MORE_TOP( top ) ;
	tile_more = 0x180 ;
	n = sprite_tex_set( w ) ;
	if( n >= 0 ) tile_more_cnt = n - 0x180 ;
	tile_cnt = cnt ;
	tile_p = p ;
	tile_load_top = top ;
	tile_more = 0 ;
	return n ;
}

int sprite_more_disp( PLAYER_WORK *w )
{
	Uint32 top = tile_disp_top ;
	int n ;

	if( w->tile_top < 0x180 ) return sprite_disp( w ) ;
	tile_disp_top = MORE_TOP( top ) ;
	tile_more = 0x180 ;
	n = sprite_disp( w ) ;
	tile_disp_top = top ;
	tile_more = 0 ;
	return n ;
}
