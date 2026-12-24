/* The training stage's dome of grid above the stage's top. The dome is as high as the old camera went: past
   EYE_CEILING it goes up with the camera, and its rings of cells roll down the wall as the camera climbs, so that
   the wall still goes by at the speed it has below. A ring that reaches the place of the one under it looks as that
   one did, so the roll starts again there and never ends. The ring that comes out of the pole meanwhile is the
   dome's lowest row of cells, which is far under the screen up there.

   The model stays as it was loaded: what is drawn is a copy, made from the eye alone at each drawing. */
#include "player.h"
#include "scr.h"

extern void *memcpy( void *dst, const void *src, Uint32 n ) ;
extern int obj_uv_begin( int *src, int *obj ) ;
extern int obj_uv_next( void ) ;
extern int obj_uv_pos_get( VEC3 *v ) ;
extern int obj_uv_pos_put( VEC3 *v ) ;
extern int obj_uv_get( Float *x, Float *y ) ;
extern int obj_uv_col_put( Uint32 *col ) ;

#define DOME_WORDS		13606	/* the model's size: from it to the file's next one */
#define DOME_POLE_Z		400.0f	/* the depth of the axis the rings go around */
#define DOME_CELL		127.0f	/* how far the camera climbs for a ring to take the next one's place: the
									   speed at which the still wall goes by, near enough the same all over
									   the screen */

/* the dome's rings from the floor up, as the model has them: the height, how wide (of the ninth's) and the grey */
typedef struct DOME_RING {
	Float	y ;
	Float	r ;
	Float	grey ;
} DOME_RING ;

static const DOME_RING dome_ring[] = {
	{ -182.23f, 1.76537f,   0.0f },
	{    0.55f, 1.72245f,   0.0f },
	{  177.95f, 1.66294f,  13.0f },
	{  348.28f, 1.58742f,  39.0f },
	{  509.90f, 1.49661f,  65.0f },
	{  661.24f, 1.39138f,  92.0f },
	{  800.85f, 1.27276f, 119.0f },
	{  927.38f, 1.14188f, 145.0f },
	{ 1039.62f, 1.00000f, 170.0f },
	{ 1136.49f, 0.84849f, 193.0f },
	{ 1217.05f, 0.68881f, 213.0f },
	{ 1280.53f, 0.52250f, 231.0f },
	{ 1326.31f, 0.35115f, 244.0f },
	{ 1353.95f, 0.17643f, 252.0f },
	{ 1363.20f, 0.00000f, 255.0f },	/* the pole */
} ;
#define DOME_POLE	( ( int )( sizeof( dome_ring ) / sizeof( dome_ring[0] ) ) - 1 )

static int dome_obj[DOME_WORDS] ;

/*==============================================================*/
/*			The ring a vertex is of, -1 for the pole and the	*/
/*			floor												*/
/*==============================================================*/
static int dome_ring_get( Float y )
{
	int i ;

	for( i = 0 ; i < DOME_POLE ; i ++ ){
		if( y > dome_ring[i].y - 0.1f && y < dome_ring[i].y + 0.1f ) return i ;
	}
	return -1 ;
}

/****************************************************************/
/*			The dome with the camera "up" over EYE_CEILING		*/
/****************************************************************/
int *training_dome_get( int *obj, int *next, Float up )
{
	const DOME_RING *a, *b ;
	VEC3 pos ;
	Float roll, r, u, v ;
	Uint32 grey ;
	int i, from ;

	if( next - obj != DOME_WORDS ) return obj ;
	roll = up / DOME_CELL ;
	roll -= ( int )roll ;
	memcpy( dome_obj, obj, sizeof( dome_obj ) ) ;
	/* the group's bounding sphere, a little larger: the port knows by it that the group's vertices moved */
	*( Float * )&dome_obj[6 + 7] += 1.0f + roll ;
	obj_uv_begin( obj, dome_obj ) ;
	while( obj_uv_next() == 0 ){
		obj_uv_pos_get( &pos ) ;
		i = dome_ring_get( pos.y ) ;
		if( i < 0 ) continue ;
		/* v is 1 along a cell's top and 0.28 along its bottom and the cap's rim */
		obj_uv_get( &u, &v ) ;
		from = i ;
		if( i == 0 ) from = DOME_POLE - 1 ;				/* the lowest row's bottom: the top ring */
		else if( i == 1 && v > 0.9f ) from = DOME_POLE ;	/* and its top: the ring out of the pole, */
		else if( i == DOME_POLE - 1 && v < 0.9f ) from = DOME_POLE ;	/* which is the cap's rim */
		a = &dome_ring[from] ;
		b = a - 1 ;
		r = ( a->r + ( b->r - a->r ) * roll ) / dome_ring[i].r ;
		pos.x *= r ;
		pos.y = a->y + ( b->y - a->y ) * roll ;
		pos.z = DOME_POLE_Z + ( pos.z - DOME_POLE_Z ) * r ;
		grey = ( Uint32 )( a->grey + ( b->grey - a->grey ) * roll + 0.5f ) ;
		grey = 0xff000000 | grey << 16 | grey << 8 | grey ;
		obj_uv_pos_put( &pos ) ;
		obj_uv_col_put( &grey ) ;
	}
	return dome_obj ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "training_dome.c" End of File	*/
