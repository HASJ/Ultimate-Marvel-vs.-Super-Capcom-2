/* The works: the pool every effect and shot takes its work from, the lists that run them each
   frame, and the draw lists that sort them by priority. */
#include "player.h"
#include "pl_pds.h"

#define WORK_KEEP	10	/* works only Pull_work can take */

#define WORK_W( i )	( ( PLAYER_WORK * )&Global_work[i] )

#ifdef HOST_PORT
extern void host_log( const char *fmt, ... ) ;
extern unsigned host_frame( void ) ;
extern int host_env_on( const char *name ) ;

/* MVC2_WORK_TRACE=1 logs a WORKFAIL line when work_get or Pull_work finds the pool empty (work_rest_cnt 0 or no free work), and
   keeps the failure for the measuring harness (work_fail_take, read by its trace as a WORKFAIL line with the probe's tick). The
   allocator does not know what its caller makes (the caller sets ef_no after the work comes), so the line names the effect of
   m_work (the neighbour the new work was to join: set when the caller chains a second work behind a first) and the caller's
   return address (ra), next to the address of work_get (wg): the caller's function is the symbol at nm( work_get ) + ra - wg in
   the game's module. A caller that tests work_rest_cnt itself and gives up never reaches the allocator, so it is not logged.
   Off, nothing is recorded or printed. */
#define WORK_FAIL_MAX 16
typedef struct WORK_FAIL {
	unsigned frame ;
	int ef ;	/* m_work's ef_no, -1 for none */
	int chain_no ;
	unsigned long ra ;
} WORK_FAIL ;
static WORK_FAIL work_fail_ring[WORK_FAIL_MAX] ;
static unsigned work_fail_wr, work_fail_rd ;

/* the work's list by its name (include/hit_work.h): the kind of work being made, which is all the allocator knows of it when no neighbour is given */
static const char *work_fail_kind( int chain_no )
{
	static const char *const name[] = { "PL", "SHL", "SHL_ST", "PLS", "PLS_ST", "SET", "BACK", "EF", "MARK", "FINISH", "DM", "PIT", "FRONT", "PAUSE" } ;

	return chain_no >= 0 && chain_no < ( int )( sizeof name / sizeof name[0] ) ? name[chain_no] : "?" ;
}

static int work_fail_trace_on( void )
{
	static int on = -1 ;

	if( on < 0 ) on = host_env_on( "MVC2_WORK_TRACE" ) ;
	return on ;
}

static void work_fail_log( PLAYER_WORK *m_work, Uint8 chain_no, void *ra )
{
	WORK_FAIL *f ;

	if( !work_fail_trace_on() ) return ;
	f = &work_fail_ring[work_fail_wr ++ % WORK_FAIL_MAX] ;
	f->frame = host_frame() ;
	f->ef = m_work ? m_work->ef_no : -1 ;
	f->chain_no = chain_no ;
	f->ra = ( unsigned long )ra ;
	if( work_fail_wr - work_fail_rd > WORK_FAIL_MAX ) work_fail_rd = work_fail_wr - WORK_FAIL_MAX ;
	if( f->ef < 0 ) host_log( "WORKFAIL f=%u ef=- chain=%d kind=%s ra=0x%lx wg=0x%lx rest=%d free=%d", f->frame, f->chain_no, work_fail_kind( f->chain_no ), f->ra, ( unsigned long )work_get, work_rest_cnt, Work_free_ctr ) ;
	else host_log( "WORKFAIL f=%u ef=%04x chain=%d kind=%s ra=0x%lx wg=0x%lx rest=%d free=%d", f->frame, f->ef, f->chain_no, work_fail_kind( f->chain_no ), f->ra, ( unsigned long )work_get, work_rest_cnt, Work_free_ctr ) ;
}

/* the failures not yet taken, one line each ("ef=3401 chain=1 ra=0x.. wg=0x.."), into buf; the length (0 for none) */
int work_fail_take( char *buf, int cap )
{
	int n = 0 ;

	if( buf == NULL || cap < 2 ) return 0 ;
	buf[0] = 0 ;
	while( work_fail_rd != work_fail_wr ){
		const WORK_FAIL *f = &work_fail_ring[work_fail_rd % WORK_FAIL_MAX] ;
		char line[112] ;
		int len ;

		if( f->ef < 0 ) len = sprintf( line, "%sef=- chain=%d kind=%s ra=0x%lx wg=0x%lx", n ? "\n" : "", f->chain_no, work_fail_kind( f->chain_no ), f->ra, ( unsigned long )work_get ) ;
		else len = sprintf( line, "%sef=%04x chain=%d kind=%s ra=0x%lx wg=0x%lx", n ? "\n" : "", f->ef, f->chain_no, work_fail_kind( f->chain_no ), f->ra, ( unsigned long )work_get ) ;
		if( n + len >= cap ) break ;
		strcpy( buf + n, line ) ;
		n += len ;
		work_fail_rd ++ ;
	}
	return n ;
}
#endif

static void Work_init( void );
static void Pull_work_top( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no );
static void Pull_work_end( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no );
static void Pull_work_prev( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no );
static void Pull_work_next( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no );

/****************************************************************/
void work_init( void )
{
	Work_init() ;
	memset( &stage_work, 0, sizeof( stage_work ) ) ;
	memset( &scr_work, 0, sizeof( scr_work ) ) ;
	memset( &fog_work, 0, sizeof( fog_work ) ) ;
	memset( &bright_work, 0, sizeof( bright_work ) ) ;
	memset( &flash_work, 0, sizeof( flash_work ) ) ;
	tex_req_flag = 0 ;
	tex_req_no = 0 ;
}

/*==============================================================*/
static void Work_init( void )
{
	int i ;

	Work_free_top = WORK_W( 0 ) ;
	Work_free_end = WORK_W( WORK_MAX - 1 ) ;
	for( i = 0 ; i < WORK_MAX ; i ++ ){
		memset( WORK_W( i ), 0, WORK_SIZE ) ;
		if( i + 1 != WORK_MAX ) WORK_W( i )->work_prev = WORK_W( i + 1 ) ;
	}
	for( i = 0 ; i < LIST_MAX ; i ++ ){
		Work_chain_top[i] = 0 ;
		Work_chain_end[i] = 0 ;
		Work_chain_ctr[i] = 0 ;
	}
	work_rest_cnt = WORK_MAX - WORK_KEEP ;
	Work_free_ctr = WORK_MAX ;
}

/****************************************************************/
void Work_chain_init( Uint8 chain_no )
{
	PLAYER_WORK *work ;

	for( work = Work_chain_top[chain_no] ; work ; work = work->work_next ) Push_work( work ) ;
	Work_chain_top[chain_no] = 0 ;
	Work_chain_end[chain_no] = 0 ;
	Work_chain_ctr[chain_no] = 0 ;
}

/****************************************************************/
void Work_move( Uint8 chain_no )
{
	PLAYER_WORK *work ;
	int pds_ctx ;

	work = Work_chain_top[chain_no] ;
	if( !work ) return ;
	pds_ctx = ( chain_no == CHAIN_SHL || chain_no == CHAIN_SHL_ST || chain_no == CHAIN_PLS || chain_no == CHAIN_PLS_ST ) ;
	do {
		if( pds_ctx ) pl_pds_ctx_work( work ) ;
		work->jmp_addr( work ) ;
		if( pds_ctx ) pl_pds_ctx_clear() ;
		work = work->work_next ;
	} while( work ) ;
}

/****************************************************************/
PLAYER_WORK *work_get( PLAYER_WORK *m_work, Uint8 chain_no, Uint8 flag )
{
	if( work_rest_cnt <= 0 ){
#ifdef HOST_PORT
		work_fail_log( m_work, chain_no, __builtin_return_address( 0 ) ) ;
#endif
		return 0 ;
	}
	else return Pull_work( m_work, chain_no, flag ) ;
}

/****************************************************************/
PLAYER_WORK *Pull_work( PLAYER_WORK *m_work, Uint8 chain_no, Uint8 flag )
{
	static void ( *Pull_work_jmp[] )( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no ) = {
		Pull_work_top, Pull_work_end, Pull_work_next, Pull_work_prev
	} ;
	PLAYER_WORK *work ;

	if( !Work_free_ctr ){
#ifdef HOST_PORT
		work_fail_log( m_work, chain_no, __builtin_return_address( 0 ) ) ;
#endif
		return 0 ;
	}
	work = Work_free_top ;
	Work_free_top = work->work_prev ;
	work_rest_cnt -- ;
	if( !--Work_free_ctr ) Work_free_end = 0 ;
	Work_chain_ctr[chain_no] ++ ;
	memset( work, 0, WORK_SIZE ) ;
	work->chain_no = chain_no ;
	Pull_work_jmp[flag]( m_work, work, chain_no ) ;
	pl_pds_work_alloc( work ) ;
	return work ;
}

/*==============================================================*/
static void Pull_work_top( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no )
{
	if( !Work_chain_top[chain_no] && !Work_chain_end[chain_no] ){
		Work_chain_top[chain_no] = Work_chain_end[chain_no] = work ;
	} else {
		work->work_prev = 0 ;
		work->work_next = Work_chain_top[chain_no] ;
		Work_chain_top[chain_no]->work_prev = work ;
		Work_chain_top[chain_no] = work ;
	}
}

/*==============================================================*/
static void Pull_work_end( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no )
{
	if( !Work_chain_top[chain_no] && !Work_chain_end[chain_no] ){
		Work_chain_top[chain_no] = Work_chain_end[chain_no] = work ;
	} else {
		work->work_next = 0 ;
		work->work_prev = Work_chain_end[chain_no] ;
		Work_chain_end[chain_no]->work_next = work ;
		Work_chain_end[chain_no] = work ;
	}
}

/*==============================================================*/
static void Pull_work_prev( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no )
{
	if( !m_work->work_prev ){
		work->work_prev = 0 ;
		work->work_next = m_work ;
		m_work->work_prev = work ;
		Work_chain_top[chain_no] = work ;
	} else {
		work->work_prev = m_work->work_prev ;
		work->work_next = m_work ;
		m_work->work_prev->work_next = work ;
		m_work->work_prev = work ;
	}
}

/*==============================================================*/
static void Pull_work_next( PLAYER_WORK *m_work, PLAYER_WORK *work, Uint8 chain_no )
{
	if( !m_work->work_next ){
		work->work_next = 0 ;
		work->work_prev = m_work ;
		m_work->work_next = work ;
		Work_chain_end[chain_no] = work ;
	} else {
		work->work_prev = m_work ;
		work->work_next = m_work->work_next ;
		m_work->work_next->work_prev = work ;
		m_work->work_next = work ;
	}
}

/****************************************************************/
void work_list_disp( Uint8 chain_no )
{
	PLAYER_WORK *work ;

	work = Work_chain_top[chain_no] ;
	if( !work ) return ;
	do {
		if( work->disp_flag ){
			sprite_tex_set( work ) ;
			disp_prio_set( work ) ;
		}
		work = work->work_next ;
	} while( work ) ;
}

/****************************************************************/
void Push_work( PLAYER_WORK *work )
{
	PLAYER_WORK *work1 ;

	work->disp_flag = 0 ;
	if( !work->work_prev ){
		work1 = work->work_next ;
		Work_chain_top[work->chain_no] = work1 ;
		if( !work1 ) Work_chain_end[work->chain_no] = 0 ;
		else work1->work_prev = 0 ;
	} else if( !work->work_next ){
		work1 = work->work_prev ;
		Work_chain_end[work->chain_no] = work1 ;
		work1->work_next = 0 ;
	} else {
		work->work_prev->work_next = work->work_next ;
		work->work_next->work_prev = work->work_prev ;
	}
	Work_chain_ctr[work->chain_no] -- ;
	if( ( work1 = Work_free_end ) ) work1->work_prev = work ;
	else Work_free_top = work ;
	work->work_prev = 0 ;
	Work_free_end = work ;
	work_rest_cnt ++ ;
	Work_free_ctr ++ ;
}

/****************************************************************/
/* puts a work in its priority's draw chain_no, sorted by sub_prio (the last statement has no effect) */
void disp_prio_set( PLAYER_WORK *w )
{
	register PLAYER_WORK *ew ;
	register Sint8 prio ;
	register Sint8 i ;
	register Sint8 j ;
	register int k ;

	if( w->chain_no <= 4 ){
		if( w->disp_flag ){
			prio = w->prio ;
			if( disp_prio_cnt[prio] < PRIO_W_MAX ){
				disp_prio_w[prio][disp_prio_cnt[prio] ++] = w ;
				i = disp_prio_cnt[prio] - 2 ;
				if( i >= 0 ){
					j = disp_prio_cnt[prio] - 1 ;
					do {
						ew = disp_prio_w[prio][( k = j ) - 1] ;
						if( ew->sub_prio > w->sub_prio ){
							disp_prio_w[prio][k - 1] = w ;
							disp_prio_w[prio][k] = ew ;
							j -- ;
						} else break ;
					} while( -- i >= 0 ) ;
				}
			}
		}
	}
	if( 0 ) ew->sub_prio ;
}

/****************************************************************/
void disp_prio_clr( void )
{
	int i ;

	for( i = 0 ; i < PRIO_MAX ; i ++ ) disp_prio_cnt[i] = 0 ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "hit_work.c" End of File	*/
