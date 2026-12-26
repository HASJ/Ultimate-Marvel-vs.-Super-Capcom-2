/* The bars under the combo count, drawn by ef12_disp: the hit stun bar, the TECH bar and the PBGC bar (a procedural
   quad, a bitmap font for the "TECH OK" and "PBGC OK" words, and ef12_bar_draw that ef12.c calls). */
#include "player.h"
#include "pl_pds.h"
#include "nl.h"
#include "ef12_bar.h"

/* Procedural 1x1x0 unit quad in NAOMI object format (mode -3 vertex colour, alpha blend) for the hitstun bar */
static Uint32 ef12_bar_obj[64] ;

static Uint32 ef12_bits( Float f )
{
	union { Float f ; Uint32 u ; } v ;

	v.f = f ;
	return v.u ;
}

static void ef12_bar_vtx( Uint32 **pp, Float x, Float y )
{
	Uint32 *p = *pp ;

	*p ++ = ef12_bits( x ) | 1u ;
	*p ++ = ef12_bits( y ) ;
	*p ++ = 0 ;
	*p ++ = 0 ;
	*p ++ = 0xFFFFFFFFu ;
	*p ++ = 0 ;
	*p ++ = 0 ;
	*p ++ = 0 ;
	*pp = p ;
}

static int *ef12_bar_obj_get( void )
{
	Uint32 *p, *len, *prim ;
	int i ;

	if( ef12_bar_obj[0] ) return ( int * )ef12_bar_obj ;
	p = ef12_bar_obj ;
	*p ++ = 1 ;
	*p ++ = 2 ;	/* no lighting */
	*p ++ = ef12_bits( 0.5f ) ;
	*p ++ = ef12_bits( 0.5f ) ;
	*p ++ = 0 ;
	*p ++ = ef12_bits( 1.0f ) ;
	*p ++ = 0x82000002u ;	/* translucent list, Gouraud, no texture */
	*p ++ = 0xE4000000u ;	/* always pass depth, no depth write */
	*p ++ = 0x949000C0u ;	/* SRC_ALPHA / INV_SRC_ALPHA, no fog */
	*p ++ = 0 ;
	*p ++ = ef12_bar_obj[2] ;
	*p ++ = ef12_bar_obj[3] ;
	*p ++ = ef12_bar_obj[4] ;
	*p ++ = ef12_bar_obj[5] ;
	*p ++ = 0xFFFFFFFFu ;	/* no texture */
	*p ++ = 0xFFFFFFFDu ;	/* -3: per-vertex colour */
	*p ++ = ef12_bits( 1.0f ) ;
	for( i = 0 ; i < 4 ; i ++ ) *p ++ = ef12_bits( 1.0f ) ;
	for( i = 0 ; i < 4 ; i ++ ) *p ++ = 0 ;
	len = p ++ ;
	prim = p ;
	*p ++ = 0x40 ;
	*p ++ = 4 ;
	ef12_bar_vtx( &p, 0.0f, 0.0f ) ;
	ef12_bar_vtx( &p, 0.0f, 1.0f ) ;
	ef12_bar_vtx( &p, 1.0f, 0.0f ) ;
	ef12_bar_vtx( &p, 1.0f, 1.0f ) ;
	*len = ( Uint32 )( p - prim ) * 4 ;
	*p ++ = 0 ;
	return ( int * )ef12_bar_obj ;
}

static void ef12_bar_quad( Float x, Float y, Float z, Float w, Float h, Float r, Float g, Float b, Float a )
{
	VEC3 sc ;

	if( w <= 0.0f || h <= 0.0f ) return ;
	sc.x = w ;
	sc.y = h ;
	sc.z = 1.0f ;
	nlUnitMatrix() ;
	nlTranslate( x, y, z ) ;
	nlScaleV( &sc ) ;
	nlSetScaleFactor( w > h ? w : h ) ;
	nlObjPutSetFadeColor( r, g, b ) ;
	nlObjPutTrnsl( ef12_bar_obj_get(), a ) ;
}

/* The bar's letters, 5 rows each: a row's bits, the leftmost column the highest of w bits. One column between letters */
typedef struct { char ch ; Uint8 w, rows[5] ; } EF12_GLYPH ;

static const EF12_GLYPH ef12_glyphs[] = {
	{ 'B', 4, { 0x0E, 0x09, 0x0E, 0x09, 0x0E } },
	{ 'C', 4, { 0x07, 0x08, 0x08, 0x08, 0x07 } },
	{ 'D', 4, { 0x0E, 0x09, 0x09, 0x09, 0x0E } },
	{ 'E', 4, { 0x0F, 0x08, 0x0E, 0x08, 0x0F } },
	{ 'G', 4, { 0x07, 0x08, 0x0B, 0x09, 0x07 } },
	{ 'H', 4, { 0x09, 0x09, 0x0F, 0x09, 0x09 } },
	{ 'K', 4, { 0x09, 0x0A, 0x0C, 0x0A, 0x09 } },
	{ 'O', 4, { 0x06, 0x09, 0x09, 0x09, 0x06 } },
	{ 'P', 4, { 0x0E, 0x09, 0x0E, 0x08, 0x08 } },
	{ 'T', 5, { 0x1F, 0x04, 0x04, 0x04, 0x04 } },
	{ 'F', 4, { 0x0F, 0x08, 0x0E, 0x08, 0x08 } },
	{ 'L', 4, { 0x08, 0x08, 0x08, 0x08, 0x0F } },
	{ 'N', 4, { 0x09, 0x0D, 0x0B, 0x09, 0x09 } },
	{ 'U', 4, { 0x09, 0x09, 0x09, 0x09, 0x06 } },
	{ 'Y', 5, { 0x11, 0x0A, 0x04, 0x04, 0x04 } },
	{ '-', 3, { 0x00, 0x00, 0x07, 0x00, 0x00 } },
	{ ' ', 1, { 0x00, 0x00, 0x00, 0x00, 0x00 } },
} ;

static const EF12_GLYPH *ef12_glyph( char c )
{
	unsigned i ;

	for( i = 0 ; i < sizeof( ef12_glyphs ) / sizeof( ef12_glyphs[0] ) ; i ++ ){
		if( ef12_glyphs[i].ch == c ) return &ef12_glyphs[i] ;
	}
	return 0 ;
}

/* A word centred in the bar, over its shadow: TECH OK, D-TECH OK, PBGC OK */
static void ef12_bar_text( Float x0, Float y0, Float z, Float bw, Float bh, const char *s )
{
	Float cw = 0.16f, ch = 0.14f ;
	Float tx, ty ;
	const EF12_GLYPH *g ;
	const char *p ;
	int total_cols = 0 ;
	int pass ;

	for( p = s ; *p ; p ++ ){
		if( ( g = ef12_glyph( *p ) ) ) total_cols += g->w + 1 ;
	}
	if( total_cols ) total_cols -- ;
	tx = x0 + ( bw - ( Float )total_cols * cw ) * 0.5f ;
	ty = y0 + ( bh - 5.0f * ch ) * 0.5f ;

	for( pass = 0 ; pass < 2 ; pass ++ ){
		Float ox = ( pass == 0 ) ? 0.08f : 0.0f ;
		Float oy = ( pass == 0 ) ? -0.08f : 0.0f ;
		Float cr = ( pass == 0 ) ? 0.04f : 1.0f ;
		Float cg = ( pass == 0 ) ? 0.04f : 1.0f ;
		Float cb = ( pass == 0 ) ? 0.06f : 1.0f ;
		Float ca = ( pass == 0 ) ? 0.68f : 0.92f ;
		int col = 0 ;

		for( p = s ; *p ; p ++ ){
			int w, r ;
			if( !( g = ef12_glyph( *p ) ) ) continue ;
			w = g->w ;
			for( r = 0 ; r < 5 ; r ++ ){
				Uint8 bits = g->rows[r] ;
				int c = 0 ;
				while( c < w ){
					if( bits & ( 1u << ( w - 1 - c ) ) ){
						int run = 1 ;
						while( c + run < w && ( bits & ( 1u << ( w - 1 - ( c + run ) ) ) ) ) run ++ ;
						ef12_bar_quad( tx + ( Float )( col + c ) * cw + ox, ty + ( Float )( 4 - r ) * ch + oy,
						               z, ( Float )run * cw, ch, cr, cg, cb, ca ) ;
						c += run ;
					} else {
						c ++ ;
					}
				}
			}
			col += w + 1 ;
		}
	}
}

/* pbgc: pl_pbgc_bar_get's answer for the victim when the PDS bar is not shown: 1 a push that will end in a PBGC, 2 the
   PBGC window, which shows PBGC OK */
void ef12_bar_draw( const PLAYER_WORK *ew, const PLAYER_WORK *victim, const PDS_BAR_INFO *bar, int has_hit_chr, int pbgc )
{
	Float bx, by, bz, x0, y0, bw, bh, t, fw ;
	Float br, bg, bb, fr, fg, fb ;

	bx = ( has_hit_chr && ew->type == 2 ) ? ew->pos.x : ( ew->pl_no == 0 ? -40.0f : 16.0f ) ;
	by = ( has_hit_chr && ew->type == 2 ) ? ew->pos.y : 5.0f ;
	bz = ew->pos.z ;
	x0 = bx + 2.0f ;
	y0 = by - 3.4f ;
	bw = 8.5f ;
	bh = 0.90f ;
	t = 0.125f ;
	fw = bw * bar->fill ;

	if( pbgc == 2 ){
		Float pulse = ( Sys->game_timer0 & 8 ) ? 1.0f : 0.0f ;
		br = 0.85f ; bg = 0.65f ; bb = 1.0f ;
		fr = 0.62f + 0.25f * pulse ; fg = 0.30f ; fb = 1.0f ;
	} else if( pbgc ){
		br = 0.70f ; bg = 0.55f ; bb = 0.90f ;
		fr = 0.55f ; fg = 0.28f ; fb = 0.85f ;
	} else if( bar->dir_ready ){
		Float pulse = ( Sys->game_timer0 & 8 ) ? 1.0f : 0.0f ;
		br = 1.0f ; bg = 0.85f ; bb = 0.25f ;
		fr = 1.0f ; fg = 0.78f + 0.18f * pulse ; fb = 0.12f ;
	} else if( bar->ready ){
		br = 0.55f ; bg = 1.0f ; bb = 0.65f ;
		fr = 0.20f ; fg = 0.95f ; fb = 0.35f ;
	} else if( bar->air_tech ){
		br = 0.65f ; bg = 0.75f ; bb = 0.85f ;
		fr = 0.20f ; fg = 0.80f ; fb = 1.00f ;
	} else if( victim->pl_stance == STANCE_AIR ){
		br = 0.78f ; bg = 0.22f ; bb = 0.22f ;
		fr = 0.75f ; fg = 0.16f ; fb = 0.16f ;
	} else {
		br = 0.55f ; bg = 0.55f ; bb = 0.60f ;
		fr = 0.95f ; fg = 0.65f ; fb = 0.18f ;
	}

	/* Non-overlapping border strips, translucent split interior, then TECH OK when ready or PBGC OK in the window */
	ef12_bar_quad( x0 - t, y0 + bh, bz, bw + t * 2.0f, t, br, bg, bb, 0.55f ) ;
	ef12_bar_quad( x0 - t, y0 - t, bz, bw + t * 2.0f, t, br, bg, bb, 0.55f ) ;
	ef12_bar_quad( x0 - t, y0, bz, t, bh, br, bg, bb, 0.55f ) ;
	ef12_bar_quad( x0 + bw, y0, bz, t, bh, br, bg, bb, 0.55f ) ;
	if( fw > 0.0f ){
		ef12_bar_quad( x0, y0, bz, fw, bh, fr, fg, fb, 0.45f ) ;
	}
	if( bw - fw > 0.0f ){
		ef12_bar_quad( x0 + fw, y0, bz, bw - fw, bh, 0.06f, 0.06f, 0.10f, 0.28f ) ;
	}
	if( pbgc == 2 ){
		ef12_bar_text( x0, y0, bz, bw, bh, "PBGC OK" ) ;
	} else if( bar->ready ){
		ef12_bar_text( x0, y0, bz, bw, bh, bar->dir_ready ? "D-TECH OK" : "TECH OK" ) ;
	}
	nlObjPutSetFadeColor( 1.0f, 1.0f, 1.0f ) ;
}

/* A state's badge above a side's hyper meter: a word in a small box, on the screen's outer side. pl_unfly.c's UNFLY */
void ef12_badge_draw( int side, const char *word )
{
	Float w = 6.4f, h = 1.3f, t = 0.125f, y0 = -21.8f, z = -40.0f ;
	Float x0 = side ? 31.0f : -37.4f ;

	ef12_bar_quad( x0 - t, y0 + h, z, w + t * 2.0f, t, 0.45f, 0.80f, 1.0f, 0.85f ) ;
	ef12_bar_quad( x0 - t, y0 - t, z, w + t * 2.0f, t, 0.45f, 0.80f, 1.0f, 0.85f ) ;
	ef12_bar_quad( x0 - t, y0, z, t, h, 0.45f, 0.80f, 1.0f, 0.85f ) ;
	ef12_bar_quad( x0 + w, y0, z, t, h, 0.45f, 0.80f, 1.0f, 0.85f ) ;
	ef12_bar_quad( x0, y0, z, w, h, 0.05f, 0.16f, 0.36f, 0.75f ) ;
	ef12_bar_text( x0, y0, z, w, h, word ) ;
	nlObjPutSetFadeColor( 1.0f, 1.0f, 1.0f ) ;
}
