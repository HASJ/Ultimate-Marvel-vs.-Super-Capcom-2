/* The counter tag, the active tag and the super tag: the requests the fighters make, the tag freeze and the
   partner coming in, the assist extras and lockouts, and the three team changes that start them
   (change_active_tag, change_super_tag, change_counter_tag). The team change loop that calls them is
   team_change_ck in pl_team.c; what they share with it is declared in pl_tag.h. */
#include "player.h"
#include "pl_hop.h"
#include "pl_tag.h"
#include "pl_char.h"
#include "pl_color.h"
#include "pl_mod.h"
#include "pl05_def.h"
#include "pl08_def.h"
#include "pl22_def.h"
#include "pl25_def.h"
#include "pl26_def.h"
#include "pl27_def.h"
#include "pl31_def.h"
extern void pl_tlocal_init( PLAYER_WORK *pl_w ) ;

#ifdef HOST_PORT

/* MVC2_GRAV_TRACE=1: a counter-tag asked for, and one that starts (or is refused) */
void counter_tag_trace( const char *what, const PLAYER_WORK *pl_w )
{
	if( host_env_on( "MVC2_GRAV_TRACE" ) ) host_log( "CTAG f=%u %s p%u wn=%u r1=%u ct=%u act=%u team=%u", host_frame(), what, pl_w->pl_no, pl_w->work_no,
		pl_w->routine_1, pl_w->catch_type, pl_w->act_st, pl_w->team_no ) ;
}
#endif

Uint8 double_assist_pending[2] ;	/* bit (1 << team_no) set when both assists were called together */
Sint8 assist_extra_req[2][3] = { { -1, -1, -1 }, { -1, -1, -1 } } ;
Sint8 assist_saved_personal[6] = { -1, -1, -1, -1, -1, -1 } ;
static struct {
	Uint8 slot ;	/* partner team_no (1 or 2) requested for active tag */
	Uint8 point ;	/* work_no of the fighter who requested it */
	Uint8 flash ;	/* the request waits for the point's hyper combo: 1 for the end of its flash, 2 for the flash to come */
	Uint8 super ;	/* the request is a super tag (the partner is off the screen), not an active tag */
	Uint8 gold ;	/* the super tag is a Gold Tag */
} active_tag_req[2] ;
static struct {
	Uint8 point ;	/* work_no of the assist that took point, plus 1 (0 when no return is available) */
	Uint8 partner ;	/* work_no of the previous point that can take control back */
} active_tag_return[2] ;
static Uint8 hyper_flash_wait[6] ;	/* per work_no: a hyper combo or a snapback has begun and its flash may still come within this many frames of play; 0 once it came, or in no such move */
static Uint8 gold_tag_left[6] ;	/* per work_no: frames left in which an assist press makes a Gold Tag; set with a hyper combo's flash, counted from the first frame after it; GOLD_TAG_KEPT: such a press came in a tag freeze */
static Uint8 gold_tag_lost[6] ;	/* per work_no: an assist button was pressed in this hyper combo before its flash was over, so it gives no Gold Tag */
enum { ACTIVE_TAG_NONE, ACTIVE_TAG_OUT, ACTIVE_TAG_DELAYED_OUT } ;
Uint8 active_tag_out_pending[6] ;	/* one of the above states, by work_no */
Uint8 was_actively_tagged_out[6] ;	/* set on work_no until combo and lockout/on-screen end */
Uint8 active_tag_no_retag[6] ;	/* set on work_no when prohibited from being actively tagged in */
Uint8 active_tag_combo_assist_used[6] ;	/* set on work_no once the 1 extra combo assist call is used */
Uint8 counter_tag_req[2] ;	/* partner team_no (1 or 2) requested for counter-tag this frame */
Uint8 counter_tag_pos_req[2] ;	/* 0 ground, 1 incoming height, 2 superjump height */
static Uint8 counter_tag_used[6] ;	/* set on work_no once that member has counter-tagged in this match */
Uint8 counter_tag_out_pending[6] ;	/* set on outgoing point work_no until it leaves */
static Uint8 counter_tag_in_pos[6] ;	/* entry height kind for act_change_counter_tag */
static Uint8 counter_tag_from_left[6] ;	/* the edge it enters from: 1 left, 0 right (chosen at the activation) */
static Sint16 counter_tag_left[6] ;	/* per work_no: frames of play until the partner has full control; 0 when it has it or is not entering */
static Uint8 super_tag_old[6] ;	/* per work_no of a fighter coming in by a super tag until it has control: work_no of the point it replaced, plus 1; else 0 */
static Uint8 counter_tag_freeze ;	/* frames of the whole-game freeze left after a counter-tag or a super tag */
static Uint8 counter_tag_freeze_len ;	/* the frames the running freeze started with */
static Uint8 counter_tag_freeze_invert ;	/* set while the running freeze inverts the screen's colours (a counter tag's; not a super tag's) */
static Uint8 counter_tag_frozen_now ;	/* set on the frames the freeze holds the game (and the camera) */
Sint16 counter_tag_wait[2] ;	/* per side: frames until it may counter-tag again, counted on the frames the game runs */

static Uint16 counter_tag_keys_held[2] ;	/* per side: its point's buttons as of the last frame the freeze read them */
static Uint16 counter_tag_keys_kept[2] ;	/* per side: buttons pressed during the freeze, given to its point on the first frame after */

#define COUNTER_TAG_WAIT	180	/* frames of play after the partner has control before that side can counter-tag again */
#define COUNTER_TAG_START_X	80.0f	/* dots beyond the screen edge the partner waits at while away (off screen) */
#define COUNTER_TAG_EDGE_X	30.0f	/* dots beyond the screen edge the partner starts walking in from */
#define COUNTER_TAG_SPARK_COL	1.0f, 0.1f, 0.1f	/* the counter-tag spark's colour: red (r, g, b times the spark's brightness) */
#define ACTIVE_TAG_SPARK_COL	0.1f, 0.3f, 1.0f	/* the active tag's spark: blue */
#define ACTIVE_TAG_COST	72	/* half a bar of gauge */
#define SUPER_TAG_COST	144	/* a whole bar of gauge */
#define GOLD_TAG_COST	72	/* a Gold Tag's: half a super tag's */
#define GOLD_TAG_SPARK_COL	1.0f, 0.38f, 0.0f	/* its spark: gold (some of the star's rays are green themselves: more green here would show them) */
#define GOLD_TAG_FRAMES	3	/* the displayed frames after the hyper combo's flash in which the press makes one */
#define GOLD_TAG_KEPT	255	/* gold_tag_left while a Gold Tag's press waits for the end of a tag freeze (the other side's) */
#define SUPER_TAG_EDGE_X	0.0f	/* dots beyond the screen edge the super tag's partner starts running from (0: at the edge) */
#define SUPER_TAG_RUN_SPEED	2.0f	/* the super tag's partner runs at this many times its walking speed */
#define ACTIVE_TAG_LINGER	120	/* frames after reaching neutral */
#define HYPER_FLASH_WAIT	90	/* frames of play a tag waits for a move's flash: the latest one measured (Servbot's King Kobun) comes 56 frames into its move */

void pl_counter_tag_reset_all( void )
{
	counter_tag_freeze = 0 ;
	counter_tag_freeze_len = 0 ;
	counter_tag_freeze_invert = 0 ;
	counter_tag_frozen_now = 0 ;
	memset( super_tag_old, 0, sizeof( super_tag_old ) ) ;
	counter_tag_wait[0] = counter_tag_wait[1] = 0 ;
	counter_tag_keys_held[0] = counter_tag_keys_held[1] = 0 ;
	counter_tag_keys_kept[0] = counter_tag_keys_kept[1] = 0 ;
	memset( counter_tag_req, 0, sizeof( counter_tag_req ) ) ;
	memset( counter_tag_pos_req, 0, sizeof( counter_tag_pos_req ) ) ;
	memset( counter_tag_used, 0, sizeof( counter_tag_used ) ) ;
	memset( counter_tag_out_pending, 0, sizeof( counter_tag_out_pending ) ) ;
	memset( counter_tag_in_pos, 0, sizeof( counter_tag_in_pos ) ) ;
	memset( counter_tag_from_left, 0, sizeof( counter_tag_from_left ) ) ;
	memset( counter_tag_left, 0, sizeof( counter_tag_left ) ) ;
}

/*==============================================================*/
/*			The tag statics of the teams, cleared every frame	*/
/*			team_change_ck runs before the fight (and by		*/
/*			pl_mod_round_reset)									*/
/*==============================================================*/
void pl_tag_pre_fight_clear( void )
{
	int i ;

	double_assist_pending[0] = double_assist_pending[1] = 0 ;
	memset( active_tag_req, 0, sizeof( active_tag_req ) ) ;
	memset( active_tag_return, 0, sizeof( active_tag_return ) ) ;
	memset( hyper_flash_wait, 0, sizeof( hyper_flash_wait ) ) ;
	memset( gold_tag_left, 0, sizeof( gold_tag_left ) ) ;
	memset( gold_tag_lost, 0, sizeof( gold_tag_lost ) ) ;
	counter_tag_req[0] = counter_tag_req[1] = 0 ;
	counter_tag_pos_req[0] = counter_tag_pos_req[1] = 0 ;
	counter_tag_freeze = 0 ;
	counter_tag_freeze_len = 0 ;
	counter_tag_freeze_invert = 0 ;
	counter_tag_frozen_now = 0 ;
	counter_tag_wait[0] = counter_tag_wait[1] = 0 ;
	counter_tag_keys_held[0] = counter_tag_keys_held[1] = 0 ;
	counter_tag_keys_kept[0] = counter_tag_keys_kept[1] = 0 ;
	for( i = 0 ; i < 6 ; i ++ ){
		super_tag_old[i] = 0 ;
		active_tag_out_pending[i] = 0 ;
		was_actively_tagged_out[i] = 0 ;
		active_tag_no_retag[i] = 0 ;
		active_tag_combo_assist_used[i] = 0 ;
		counter_tag_out_pending[i] = 0 ;
		counter_tag_in_pos[i] = 0 ;
		counter_tag_left[i] = 0 ;
	}
}

int pl_counter_tag_ok_ck( PLAYER_WORK *nw )
{
	if( counter_tag_out_pending[nw->work_no] ) return 0 ;
#if defined(HOST_PORT) && defined(TARGET_DC)
	if( Sys->home_mode == HOME_TRAINING && !training_work.limit_counter_tags ) return 1 ;
#endif
	return !counter_tag_used[nw->work_no] ;
}

Sint16 pl_counter_tag_cost( void )
{
	return !vs_sys_work.round_cnt && vs_sys_work.fight_frame < 600 ? 144 : 360 ;
}

int pl_counter_tag_pending_ck( Uint8 pl_no )
{
	return pl_no < 2 && counter_tag_req[pl_no] != 0 ;
}

void pl_counter_tag_req_set( Uint8 pl_no, Uint8 team_idx, Uint8 pos_kind )
{
	if( pl_no < 2 && ( team_idx == 1 || team_idx == 2 ) && pos_kind <= 2 ){
		counter_tag_req[pl_no] = team_idx ;
		counter_tag_pos_req[pl_no] = pos_kind ;
	}
}

Uint8 pl_counter_tag_in_pos_get( const PLAYER_WORK *pl_w )
{
	return counter_tag_in_pos[pl_w->work_no] ;
}

/* Where the partner stands, from the camera as it is now: well off screen behind the point while it is away
   (appear 0), just beyond the visible edge on the frame it starts walking in (appear 1), where a super tag's
   partner starts running (appear 2). */
Float pl_counter_tag_x_get( const PLAYER_WORK *pl_w, int appear )
{
	Float out = appear == 2 ? SUPER_TAG_EDGE_X : appear ? COUNTER_TAG_EDGE_X : COUNTER_TAG_START_X ;

	if( counter_tag_from_left[pl_w->work_no] ) return scr_work.scr_left - DOT_X( out ) ;
	return scr_work.scr_right + DOT_X( out ) ;
}

/* The game and the camera stand still exactly on the frames of a tag freeze (a counter tag's or a super tag's). */
int pl_tag_freeze_ck( void )
{
	return vs_sys_work.vs_st == VS_FIGHT && counter_tag_frozen_now ;
}

/* The colours are inverted exactly on the frames of a counter-tag freeze; a super tag's freeze keeps them. */
int pl_counter_tag_invert_ck( void )
{
	return pl_tag_freeze_ck() && counter_tag_freeze_invert ;
}

/* Starts (or lengthens) the tag freeze; the colours invert when any freeze running does. */
static void tag_freeze_set( Uint8 frames, Uint8 invert )
{
	if( frames > counter_tag_freeze ){
		counter_tag_freeze = frames ;
		counter_tag_freeze_len = frames ;
	}
	if( invert ) counter_tag_freeze_invert = 1 ;
}

/*==============================================================*/
/*			The incoming fighter's portrait: the picture the	*/
/*			game shows beside a hyper combo's flash (the		*/
/*			first picture of the fighter's picture file, the	*/
/*			PLxx_FAC file read with each fighter and kept in	*/
/*			its data buffer), on its player's side of the		*/
/*			screen for the frames of a tag freeze, fading out	*/
/*			at the end. A work of list 11 (CHAIN_PIT), which	*/
/*			runs and draws during the freeze					*/
/*==============================================================*/
extern void pl_pic_send( PLAYER_WORK *pl_w ) ;

#define TAG_PORTRAIT_OBJ	108		/* the picture's object in obj_dm00: a square drawn with the texture pl_pic_send fills */
#define TAG_PORTRAIT_X		48.0f	/* HUD units from the screen's middle: 256 dots at this depth, the picture's straight edge 20 dots from the side of the screen */
#define TAG_PORTRAIT_Y		5.0f	/* HUD units above the screen's middle */
#define TAG_PORTRAIT_Z		-60.0f	/* the depth: in front of the fighters; 60 units to the screen's side edge and 45 to its top */
#define TAG_PORTRAIT_SCALE	0.11f	/* times the object's size (150 by 304 units, as the hyper combo's picture is drawn at 1.0): a third of the screen's height */
#define TAG_PORTRAIT_FADE	3	/* frames it fades out over, at the end */

static void tag_portrait_main( PLAYER_WORK *ew )
{
	if( vs_sys_work.vs_st != VS_FIGHT || ew->timer0 <= 0 ){
		ew->disp_flag = 0 ;
		Push_work( ew ) ;
		return ;
	}
	/* made on the activation frame, after the players moved: the freeze, and the picture, start on the next frame */
	if( !ew->sub_type ){
		ew->sub_type = 1 ;
		return ;
	}
	ew->disp_flag = 1 ;
	ew->fade.trnsl = ew->timer0 > TAG_PORTRAIT_FADE ? 1.0f : ( Float )ew->timer0 / ( TAG_PORTRAIT_FADE + 1 ) ;
	ew->timer0 -- ;
}

void pl_tag_portrait_show( PLAYER_WORK *nw, int frames )
{
	PLAYER_WORK *ew ;

	if( !obj_dm00 || frames <= 0 || nw->work_no >= 6 || !nw->pic_adrs || ABYSS_CK( nw ) ) return ;
#ifdef HOST_PORT
	if( host_env_on( "MVC2_GRAV_TRACE" ) ) host_log( "TAGPORTRAIT f=%u wn=%u ch=%u frames=%d", host_frame(), nw->work_no, ( unsigned )nw->load_type, frames ) ;
#endif
	if( ( ew = work_get( 0, CHAIN_PIT, LIST_END ) ) ){
		pl_pic_send( nw ) ;	/* the fighter's own picture into the texture the object shows: a write of the texture only */
		ew->disp_flag = 0 ;
		ew->jmp_addr = tag_portrait_main ;
		ew->ef_w = nw ;		/* whose picture it is, as pl_pic_set gives it: the port draws the fighter's painting from it */
		ew->obj = obj_dm00->obj[TAG_PORTRAIT_OBJ] ;
		ew->pos.x = nw->pl_no ? TAG_PORTRAIT_X : -TAG_PORTRAIT_X ;
		ew->pos.y = TAG_PORTRAIT_Y ;
		ew->pos.z = TAG_PORTRAIT_Z ;
		ew->scale.x = ew->scale.y = ew->scale.z = TAG_PORTRAIT_SCALE ;
		ew->obj_flag = OBJ_POS | OBJ_ROT_Y | OBJ_SCALE | OBJ_TRNSL | OBJ_FADE | OBJ_BRIGHT | OBJ_FIT ;
		ew->rot[1] = nw->pl_no ? 0x8000 : 0 ;	/* the picture's slanted edge points to the middle of the screen */
		ew->fade.trnsl = 1.0f ;
		ew->fade.r = ew->fade.g = ew->fade.b = 1.0f ;
		ew->timer0 = frames ;
	}
}

/* Nonzero while the side cannot counter-tag (the freeze, the frames away and walking in, and the 180 after the partner has control). */
int pl_counter_tag_wait_ck( Uint8 pl_no )
{
	return pl_no < 2 && counter_tag_wait[pl_no] > 0 ;
}

/* Frames of play until the counter-tag partner has full control (COUNTER_TAG_TOTAL frames after the activation); 0 once it has it. */
Sint16 pl_counter_tag_left_get( const PLAYER_WORK *pl_w )
{
	return counter_tag_left[pl_w->work_no] ;
}

/* The partner cannot be hit or thrown until COUNTER_TAG_INVULN frames after the activation. Kept here and read where
   pl_main sets dm_flag (0 = cannot be hit), not in catch_ng_timer: many acts rewrite that timer, so it would not survive
   the partner blocking or jumping out of the walk-in. */
int pl_counter_tag_invuln_ck( const PLAYER_WORK *pl_w )
{
	return !super_tag_old[pl_w->work_no] && counter_tag_left[pl_w->work_no] > COUNTER_TAG_TOTAL - COUNTER_TAG_INVULN ;
}

/* Run in the partner's frame before its move, from the activation until it has full control, whatever it is doing
   (walking in, blocking, jumping): counts the frames, and until the control keeps attacks, specials and hypers, throws
   and partner calls or tags locked with the game's own timers (re-set every frame, so a button kept from the freeze or
   pressed during the walk-in comes out no sooner than frame COUNTER_TAG_TOTAL). It ends, and takes its locks away,
   when the partner is hit or thrown (it is then in a damage state, not walking in) or leaves the point's place. */
void pl_counter_tag_partner_frame( PLAYER_WORK *pl_w )
{
	Sint16 *left = &counter_tag_left[pl_w->work_no] ;
	int done ;

	if( *left <= 0 ) return ;
	done = vs_sys_work.vs_st != VS_FIGHT || !pl_w->be_flag || pl_w->team_no || pl_w->routine_1 != PL_NORM ;
	if( !done ) done = -- *left <= 0 ;
	if( done ){
#ifdef HOST_PORT
		if( host_env_on( "MVC2_GRAV_TRACE" ) ) host_log( "TAGCTRL f=%u wn=%u super=%u left=%d r1=%u act=%u", host_frame(), pl_w->work_no, super_tag_old[pl_w->work_no],
			*left, pl_w->routine_1, pl_w->act_st ) ;
#endif
		*left = 0 ;
		super_tag_old[pl_w->work_no] = 0 ;
		/* what is left of the locks (1 or 2) is this function's; the game's own timers are longer */
		if( pl_w->atck_ng_timer <= 2 ) pl_w->atck_ng_timer = 0 ;
		if( pl_w->sp_ng_timer <= 2 ) pl_w->sp_ng_timer = 0 ;
		if( pl_w->team_ng_timer <= 2 ) pl_w->team_ng_timer = 0 ;
		return ;
	}
	pl_w->atck_ng_timer = 2 ;
	pl_w->sp_ng_timer = 2 ;
	pl_w->team_ng_timer = 2 ;
	/* not pushed while it cannot be hit; the screen edge holds it only once it is inside the screen */
	if( pl_counter_tag_invuln_ck( pl_w ) ) pl_w->push_ng_timer = 2 ;
	if( pl_w->pos.x < scr_work.scr_left || pl_w->pos.x > scr_work.scr_right ) pl_w->wall_ng_timer = 2 ;
}

/* True while the side's new point is still without control after a counter-tag (away, then walking in). */
static int counter_tag_entering_ck( const PLAYER_WORK *w )
{
	return w->be_flag && w->routine_1 == PL_NORM && w->act_st == N_CHANGE && w->change_type == 12 ;
}

/* The camera's stand-in for the side's point while its partner is away off screen, so the camera
   does not chase the partner: the point that was tagged out (it keeps the hit's place, or the super tag's
   hyper combo), else the opponent's point. NULL when the side's point is not entering. */
PLAYER_WORK *pl_counter_tag_cam_w( Uint8 side )
{
	PLAYER_WORK *w = vs_sys_work.team_w[side][0] ;
	int i ;

	if( vs_sys_work.vs_st != VS_FIGHT || !w || !counter_tag_entering_ck( w ) ) return NULL ;
	for( i = 1 ; i < 3 ; i ++ ){
		PLAYER_WORK *o = vs_sys_work.team_w[side][i] ;
		if( o->be_flag && ( counter_tag_out_pending[o->work_no] || super_tag_old[w->work_no] == o->work_no + 1 ) ) return o ;
	}
	return vs_sys_work.team_w[side ^ 1][0] ;
}

/* The buttons the players press while the game is frozen: a press the game would never see (the stick and
   buttons are read only on a frame the player moves) is kept for the first frame after. A button held
   through the freeze is not kept twice: only a button newly down since the last frame read counts. The
   stick is not kept. */
static void counter_tag_keys_read( int first )
{
	int side ;

	for( side = 0 ; side < 2 ; side ++ ){
		PLAYER_WORK *w = vs_sys_work.team_w[side][0] ;
		Uint16 cur ;

		if( !w->be_flag || w->team_no || w->routine_0 != PL_FIGHT ) continue ;
		if( first ) counter_tag_keys_held[side] = w->pl_new_lvbt & KEY_BUTTON ;	/* what the game last read */
		cur = w->pad_sw.now & KEY_BUTTON ;
		counter_tag_keys_kept[side] |= cur & ~counter_tag_keys_held[side] ;
		counter_tag_keys_held[side] = cur ;
	}
}

/* The buttons kept for the player during the freeze, given once (the first frame its stick and buttons are
   read after). */
Uint16 pl_counter_tag_keys_take( const PLAYER_WORK *pl_w )
{
	Uint16 keys ;

	if( pl_w->team_no || pl_w->pl_no >= 2 ) return 0 ;
	keys = counter_tag_keys_kept[pl_w->pl_no] ;
	counter_tag_keys_kept[pl_w->pl_no] = 0 ;
	return keys ;
}

/* Run first in every game frame, once vs_sys_work.game_stop holds the hyper combos' stop: stops the whole
   game while the tag freeze (a counter tag's or a super tag's) lasts, otherwise counts the sides' waits down. */
void pl_counter_tag_frame( void )
{
	counter_tag_frozen_now = 0 ;
	if( vs_sys_work.vs_st != VS_FIGHT ){
		counter_tag_freeze = 0 ;
		counter_tag_freeze_invert = 0 ;
		counter_tag_keys_kept[0] = counter_tag_keys_kept[1] = 0 ;
		return ;
	}
	if( vs_sys_work.game_stop ) return ;	/* a hyper combo's stop: neither the freeze nor the wait goes on */
	if( counter_tag_freeze ){
		counter_tag_keys_read( counter_tag_freeze == counter_tag_freeze_len ) ;
		counter_tag_freeze -- ;
		counter_tag_frozen_now = 1 ;
		vs_sys_work.game_stop |= 3 ;
#ifdef HOST_PORT
		if( host_env_on( "MVC2_GRAV_TRACE" ) ) host_log( "TAGFREEZE f=%u left=%u invert=%u", host_frame(), counter_tag_freeze, counter_tag_freeze_invert ) ;
#endif
		return ;
	}
	counter_tag_freeze_invert = 0 ;
	if( counter_tag_wait[0] > 0 ) counter_tag_wait[0] -- ;
	if( counter_tag_wait[1] > 0 ) counter_tag_wait[1] -- ;
}

void pl_assist_extra_set( Uint8 pl_no, Uint8 team_idx, Sint8 assist_type )
{
	if( pl_no < 2 && team_idx < 3 ) assist_extra_req[pl_no][team_idx] = assist_type ;
}

int pl_in_combo_ck( Uint8 pl_no )
{
	Uint8 opp = pl_no ^ 1 ;

	if( vs_sys_work.combo_total[pl_no] > 0 ) return 1 ;
	if( vs_sys_work.team_w[pl_no][0]->combo_cnt > 0 ) return 1 ;
	if( vs_sys_work.team_w[opp][0]->combo_reset_flag
	 || vs_sys_work.team_w[opp][1]->combo_reset_flag
	 || vs_sys_work.team_w[opp][2]->combo_reset_flag ) return 1 ;
	return 0 ;
}

/* Whether the combo of a fighter in the middle of a move goes on. An active tag or a super tag hands the count to the
   new point and clears the old one's (combo_cnt), so a fighter tagged out goes by the side's. */
int pl_combo_on_ck( const PLAYER_WORK *pl_w )
{
	if( active_tag_out_pending[pl_w->work_no] ) return vs_sys_work.combo_total[pl_w->pl_no] != 0 ;
	return pl_w->combo_cnt != 0 ;
}

int pl_active_tag_out_frames( const PLAYER_WORK *pl_w )
{
	return active_tag_out_pending[pl_w->work_no] * ACTIVE_TAG_LINGER ;
}

static int active_tag_point_ok( const PLAYER_WORK *pl_w )
{
	if( pl_w->cpu_flag || vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
#ifdef TARGET_DC
	if( Sys->partner_ng ) return 0 ;
#endif
	if( pl_w->team_ng_timer || pl_w->target_w->fly_screen_flag ) return 0 ;
	if( pl_w->vital_new <= 0 || pl_w->routine_1 != PL_NORM
	 || pl_w->act_st == N_DOWN || pl_w->act_st == N_DIZZY || pl_w->act_st == N_CHANGE ) return 0 ;
	if( ( pl_w->act_st == N_GUARD && ( pl_w->guard_timer || pl_w->routine_2 == 3 ) )
	 || ( pl_w->act_st == N_AIR_GUARD && ( pl_w->guard_timer || pl_w->routine_2 == 2 ) ) ) return 0 ;
	return 1 ;
}

static int active_tag_kind( const PLAYER_WORK *pl_w, const PLAYER_WORK *nw )
{
	Uint8 point = pl_w->work_no, partner = nw->work_no, side = pl_w->pl_no ;

	if( !nw->be_flag || !nw->disp_flag || nw->team_type != 8 || nw->vital_new <= 0 || nw->routine_1 != PL_NORM
	 || nw->act_st == N_DOWN || ( nw->act_st == N_CHANGE && nw->change_type == 2 )
	 || counter_tag_out_pending[partner] ) return ACTIVE_TAG_NONE ;
	if( active_tag_out_pending[partner] == ACTIVE_TAG_OUT
	 && active_tag_return[side].point == point + 1 && active_tag_return[side].partner == partner ) return ACTIVE_TAG_DELAYED_OUT ;
	if( active_tag_no_retag[partner] || active_tag_out_pending[partner] ) return ACTIVE_TAG_NONE ;
	return ACTIVE_TAG_OUT ;
}

int pl_active_tag_pending_ck( Uint8 pl_no )
{
	return pl_no < 2 && active_tag_req[pl_no].slot != 0 ;
}

int pl_assist_slot_ok_ck( PLAYER_WORK *nw, int is_assist )
{
	if( is_assist && was_actively_tagged_out[nw->work_no] && pl_in_combo_ck( nw->pl_no ) ){
		return !active_tag_combo_assist_used[nw->work_no] ;
	}
	return !nw->vital_red_wait ;
}

int pl_active_tag_req_set( const PLAYER_WORK *pl_w, const PLAYER_WORK *nw )
{
	if( !active_tag_point_ok( pl_w ) || !active_tag_kind( pl_w, nw )
	 || *pl_w->gauge_level * 144 + *pl_w->gauge < ACTIVE_TAG_COST ) return 0 ;
	active_tag_req[pl_w->pl_no].slot = nw->team_no ;
	active_tag_req[pl_w->pl_no].point = pl_w->work_no ;
	return 1 ;
}

/****************************************************************/
/*			pl_w starts the action act (pl_mod_move_start): a	*/
/*			hyper combo or a snapback has its flash to come, and	*/
/*			a tag kept for the move before it is dropped			*/
/****************************************************************/
void pl_hyper_flash_move_start( const PLAYER_WORK *pl_w, Uint8 act )
{
	Uint8 side = pl_w->pl_no ;

	hyper_flash_wait[pl_w->work_no] = act == N_SUPER ? HYPER_FLASH_WAIT : 0 ;
	gold_tag_left[pl_w->work_no] = 0 ;
	/* a delayed hyper combo's flash begins before its move does: a press in it counts */
	if( act != N_SUPER || pl_w->team_type != 6 ) gold_tag_lost[pl_w->work_no] = 0 ;
	if( act == N_SUPER && active_tag_req[side].flash && active_tag_req[side].point == pl_w->work_no ){
		active_tag_req[side].slot = 0 ;
		active_tag_req[side].flash = 0 ;
		active_tag_req[side].super = 0 ;
		active_tag_req[side].gold = 0 ;
	}
}

/****************************************************************/
/*			pl_w's move has come to its flash (or, for a			*/
/*			partner, to where the point's flash would be), or	*/
/*			is a hyper combo's second part, which has none		*/
/****************************************************************/
void pl_hyper_flash_came( const PLAYER_WORK *pl_w )
{
	hyper_flash_wait[pl_w->work_no] = 0 ;
}

/****************************************************************/
/*			pl_w's hyper combo flashes: an assist button pressed	*/
/*			in the first frames after it makes a Gold Tag			*/
/****************************************************************/
void pl_gold_tag_set( const PLAYER_WORK *pl_w )
{
	gold_tag_left[pl_w->work_no] = GOLD_TAG_FRAMES ;
}

/* Whether the side's own flash stops the game (the tag freeze sets both sides' bits, and is no flash). */
static int own_flash_ck( const PLAYER_WORK *pl_w )
{
	return ( vs_sys_work.game_stop & 1 << pl_w->pl_no ) && !pl_tag_freeze_ck() ;
}

/* The assist button just pressed that makes a Gold Tag, or 0. Only a press of this frame counts, not a button still down
   from the flash, or one made in the first frames that a tag freeze kept until now. Turbo's extra step reads no pad
   (speed_flag), so it is no frame of its own. The press is the pad's own (pad_sw.on): the fighter reads no buttons in
   the flash, so one that was down as it began and was let go in it would not count as pressed again in pl_now_lvbt. */
static Uint16 gold_tag_ck( const PLAYER_WORK *pl_w )
{
	Uint8 left = gold_tag_left[pl_w->work_no] ;

	if( !left || gold_tag_lost[pl_w->work_no] ) return 0 ;
	if( left == GOLD_TAG_KEPT ) return pl_w->pl_now_lvbt & KEY_ASSIST ;
	if( vs_sys_work.speed_flag || own_flash_ck( pl_w ) ) return 0 ;
	return pl_w->pad_sw.on & KEY_ASSIST ;
}

/* Counts the Gold Tag's frames, once in each displayed frame after the flash, also while the other side stops the game:
   a press made in them during a tag freeze reaches the fighter after the freeze (pl_counter_tag_keys_take) and is
   still a Gold Tag then. */
static void gold_tag_count( const PLAYER_WORK *pl_w )
{
	Uint8 *left = &gold_tag_left[pl_w->work_no] ;

	if( !*left || own_flash_ck( pl_w ) ) return ;
	if( *left == GOLD_TAG_KEPT ){
		if( !counter_tag_keys_kept[pl_w->pl_no] ) *left = 0 ;	/* the fighter has read it */
	} else if( !vs_sys_work.speed_flag ){
		if( pl_tag_freeze_ck() && !gold_tag_lost[pl_w->work_no]
		 && ( pl_w->pad_sw.on & KEY_ASSIST & counter_tag_keys_kept[pl_w->pl_no] ) ) *left = GOLD_TAG_KEPT ;
		else -- *left ;
	}
}

/* The moves that run as a hyper combo (act_st N_SUPER) and are none: they cost nothing and never flash. */
static int hyper_flash_none_ck( const PLAYER_WORK *pl_w )
{
	switch( pl_w->pl_type ){
	case PL_STRIDER :	return pl_w->pl_sp_type == pl05_sp_vajra || pl_w->pl_sp_type == pl05_sp_warp ;
	case PL_PSYLOCKE :	return pl_w->pl_sp_type == pl08_sp_ninjitsu ;
	case PL_SAKURA :	return pl_w->pl_sp_type == pl22_sp_ashura_f || pl_w->pl_sp_type == pl22_sp_ashura_b ;
	case PL_DHALSIM :	return pl_w->pl_sp_type == pl25_sp_teleport ;
	case PL_BISON :	return pl_w->pl_sp_type == pl26_sp_warp ;
	case PL_KEN :	return pl_w->pl_sp_type == pl27_sp_zenpou ;
	case PL_SPIRAL :	return pl_w->pl_sp_type == pl31_sp_tele ;
	}
	return 0 ;
}

/* Whether the point is in a hyper combo or a snapback whose flash is still to come. The move pays for itself there,
   and only as the point's (pl_hyper_start), so a tag has to wait for it. */
static int hyper_flash_coming_ck( const PLAYER_WORK *pl_w )
{
	return pl_w->act_st == N_SUPER && pl_w->routine_1 == PL_NORM && hyper_flash_wait[pl_w->work_no]
	 && !hyper_flash_none_ck( pl_w ) ;
}

/* Whether the point, in a hyper combo of its own, may hand the control to partner nw, who is off the screen: the
   super tag. The point is free as for an active tag, and not in a team hyper combo. The partner is alive, not
   waiting out an assist's or a tag's lockout, not called already, and not leaving or tagged out in the combo. A
   partner already on the screen as an assist is an active tag's (active_tag_kind), not this. cost: the gauge it
   takes, SUPER_TAG_COST or GOLD_TAG_COST. */
static int super_tag_ok( const PLAYER_WORK *pl_w, const PLAYER_WORK *nw, int cost )
{
	Uint8 side = pl_w->pl_no ;
	const PLAYER_WORK *other_w ;

	if( pl_w->team_no || pl_w->act_st != N_SUPER || vs_sys_work.vs_st != VS_FIGHT
	 || ( vs_sys_work.ctrl_flag & ( CTRL_NO_INPUT | CTRL_READY ) )
	 || ( vs_sys_work.team_hyper_flag & ( 1 << side ) ) || !active_tag_point_ok( pl_w ) ) return 0 ;
	if( !nw->team_no || nw->be_flag || nw->vital_new <= 0 || nw->vital_red_wait
	 || ( pl_w->delay_change_flag & ( 1 << nw->team_no ) )
	 || counter_tag_out_pending[nw->work_no] || active_tag_out_pending[nw->work_no] || active_tag_no_retag[nw->work_no] ) return 0 ;
	other_w = vs_sys_work.team_w[side][nw->team_no ^ 3] ;
	if( other_w->be_flag && other_w->team_type != 8 ) return 0 ;
	return *pl_w->gauge_level * 144 + *pl_w->gauge >= cost ;
}

/* The super tag asked for with the buttons just pressed (an assist button, not both: that is the team hyper combo's):
   the partner whose button it is, or the live one when the other partner is dead and off the screen. flash: the
   press came in the hyper combo's flash, so it waits for play to resume (pl_active_tag_apply, which keeps a press
   before the flash too). */
static int super_tag_press( const PLAYER_WORK *pl_w, Uint16 pressed, int flash )
{
	Uint8 side = pl_w->pl_no, idx ;
	int gold = !flash && gold_tag_ck( pl_w ) != 0 ;

	pressed &= KEY_ASSIST ;
	if( !pressed || pressed == KEY_ASSIST || active_tag_req[side].slot ) return 0 ;
	for( idx = 1 ; idx <= 2 ; idx ++ ){
		const PLAYER_WORK *nw = vs_sys_work.team_w[side][idx], *other_w = vs_sys_work.team_w[side][idx ^ 3] ;
		Uint16 buttons = idx == 1 ? KEY_A1 : KEY_A2 ;

		if( !other_w->vital_new && !other_w->be_flag ) buttons = KEY_ASSIST ;	/* a dead partner's button calls the other */
		if( !( pressed & buttons ) || !super_tag_ok( pl_w, nw, gold ? GOLD_TAG_COST : SUPER_TAG_COST ) ) continue ;
		active_tag_req[side].slot = idx ;
		active_tag_req[side].point = pl_w->work_no ;
		active_tag_req[side].super = 1 ;
		active_tag_req[side].gold = gold ;
		active_tag_req[side].flash = flash ;
		return 1 ;
	}
	return 0 ;
}

/* The point's command check (pl_wait_com_ck): an assist button pressed in the middle of its hyper combo, with the
   partner off the screen, is a super tag. The character's own command check does not take it. */
Uint8 pl_super_tag_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->team_no || pl_w->cpu_flag || pl_w->act_st != N_SUPER ) return 0 ;
	if( hyper_flash_wait[pl_w->work_no] && ( pl_w->pad_sw.on & KEY_ASSIST ) ) gold_tag_lost[pl_w->work_no] = 1 ;	/* before the flash */
	return super_tag_press( pl_w, pl_w->pl_now_lvbt | gold_tag_ck( pl_w ), 0 ) ;
}

void pl_active_tag_flash_input( const PLAYER_WORK *pl_w )
{
	Uint8 side = pl_w->pl_no ;
	const PLAYER_WORK *nw, *other_w ;
	Uint16 buttons ;

	if( pl_w->pad_sw.on & KEY_ASSIST ) gold_tag_lost[pl_w->work_no] = 1 ;
	if( pl_w->act_st != N_SUPER || vs_sys_work.vs_st != VS_FIGHT
	 || ( vs_sys_work.ctrl_flag & ( CTRL_NO_INPUT | CTRL_READY ) )
	 || ( vs_sys_work.team_hyper_flag & ( 1 << side ) ) || active_tag_req[side].slot
	 || !( pl_w->pad_sw.on & KEY_ASSIST ) ) return ;
	/* The super flash skips the fighter's command check, so a super tag's press is kept here too. */
	if( !pl_w->cpu_flag && super_tag_press( pl_w, pl_w->pad_sw.on, 1 ) ) return ;
	if( active_tag_return[side].point != pl_w->work_no + 1 ) return ;
	nw = &pl_work[active_tag_return[side].partner] ;
	if( !nw->team_no || active_tag_kind( pl_w, nw ) != ACTIVE_TAG_DELAYED_OUT ) return ;
	buttons = nw->team_no == 1 ? KEY_A1 : KEY_A2 ;
	other_w = vs_sys_work.team_w[side][nw->team_no ^ 3] ;
	if( !other_w->vital_new && !other_w->be_flag ) buttons = KEY_ASSIST ;
	/* The super flash can skip the fighter's command check. Keep this fresh button press until play resumes. */
	if( ( pl_w->pad_sw.on & buttons ) && pl_active_tag_req_set( pl_w, nw ) ) active_tag_req[side].flash = 1 ;
}

void pl_assist_out_lockout( PLAYER_WORK *pl_w )
{
	Uint8 mask ;
	Sint16 wait = 0 ;

	if( !pl_w->team_no ) return ;
	mask = (Uint8)( 1 << pl_w->team_no ) ;
	if( double_assist_pending[pl_w->pl_no] & mask ){
		double_assist_pending[pl_w->pl_no] &= (Uint8)~mask ;
		wait += 180 ;
	}
	if( active_tag_out_pending[pl_w->work_no] ){
		active_tag_out_pending[pl_w->work_no] = 0 ;
		wait += 120 ;
	}
	if( wait > 0 && pl_w->vital_new > 0 ){
		if( pl_w->vital_red_wait < wait ){
			pl_w->vital_red_wait = wait ;
		}
	}
}

/*==============================================================*/
/*			Active tag: cancels the on-screen assist into point	*/
/*			control, leaving the old point to finish to neutral	*/
/*==============================================================*/
static void change_active_tag( PLAYER_WORK *pl_w, Uint8 idx, int buffered )
{
	Uint8 pl_no = pl_w->pl_no ;
	Uint8 other_idx = idx ^ 3 ;
	PLAYER_WORK *nw = vs_sys_work.team_w[pl_no][idx] ;
	PLAYER_WORK *other_w = vs_sys_work.team_w[pl_no][other_idx] ;
	VEC3 pos ;
	Sint8 partner_cnt ;
	int tag_kind = active_tag_kind( pl_w, nw ) ;

	if( !tag_kind || pl_w->vital_new <= 0 || pl_w->routine_1 != PL_NORM ) return ;
	if( buffered && ( !active_tag_point_ok( pl_w )
	 || ( vs_sys_work.ctrl_flag & ( CTRL_NO_INPUT | CTRL_READY ) ) ) ) return ;
	if( !pl_gauge_pay( pl_w, ACTIVE_TAG_COST ) ) return ;

	/* A regular active tag opens one return. DAT spends it and leaves the original assist out longer. */
	active_tag_return[pl_no].point = tag_kind == ACTIVE_TAG_OUT ? nw->work_no + 1 : 0 ;
	active_tag_return[pl_no].partner = tag_kind == ACTIVE_TAG_OUT ? pl_w->work_no : 0 ;
	active_tag_out_pending[nw->work_no] = ACTIVE_TAG_NONE ;

	if( ( double_assist_pending[pl_no] & ( 1 << other_idx ) )
	 || ( other_w->be_flag && other_w->team_type == 8 && !active_tag_out_pending[other_w->work_no] ) ){
		active_tag_no_retag[other_w->work_no] = 1 ;
	}
	double_assist_pending[pl_no] &= (Uint8)~( 1 << idx ) ;

	if( assist_saved_personal[nw->work_no] >= 0 ){
		nw->pl_personal = assist_saved_personal[nw->work_no] ;
		assist_saved_personal[nw->work_no] = -1 ;
	}

	nw->team_no = 0 ;
	nw->team_type = 0 ;
	pl_w->team_no = idx ;
	pl_w->team_type = 8 ;
	vs_sys_work.team_w[pl_no][0] = nw ;
	vs_sys_work.team_w[pl_no][idx] = pl_w ;
	vs_sys_work.team_hyper_bit[pl_no] |= (Uint8)( 1 << idx ) ;
	partner_cnt = 0 ;
	if( vs_sys_work.team_w[pl_no][1]->be_flag && vs_sys_work.team_w[pl_no][1]->team_type == 8 ) partner_cnt ++ ;
	if( vs_sys_work.team_w[pl_no][2]->be_flag && vs_sys_work.team_w[pl_no][2]->team_type == 8 ) partner_cnt ++ ;
	nw->v_combi_cnt = partner_cnt ;

	nw->combo_cnt = vs_sys_work.combo_total[pl_no] ? vs_sys_work.combo_total[pl_no] : pl_w->combo_cnt ;
	nw->combo_kind = pl_w->combo_kind ;
	nw->combo_kind_old = pl_w->combo_kind_old ;
	nw->combo_hit_type = pl_w->combo_hit_type ;
	nw->combo_hit_type_old = pl_w->combo_hit_type_old ;
	nw->combo_hit_types = pl_w->combo_hit_types ;
	nw->air_combo_cnt = pl_w->air_combo_cnt ;
	pl_w->combo_cnt = 0 ;
	pl_w->combo_kind = 0 ;
	pl_w->air_combo_cnt = 0 ;
	pl_w->combo_hit_types = 0 ;
	pl_w->combo_hit_type = 0 ;

	active_tag_out_pending[pl_w->work_no] = tag_kind ;
	was_actively_tagged_out[pl_w->work_no] = 1 ;
	active_tag_no_retag[pl_w->work_no] = 1 ;
	active_tag_combo_assist_used[pl_w->work_no] = 0 ;
	pl_w->vital_red_cnt = 300 ;
	pl_w->fly_screen_flag = 0 ;
	pl_w->delay_flag = 0 ;
	pl_w->delay_timer = 0 ;
	pl_w->delay_change_flag = 0 ;
	memset( &pl_w->dash_w, 0, sizeof( COM_WORK ) * 17 ) ;
	pl_w->pl_sw_new = pl_w->pl_sw_now = pl_w->pl_sw_old = 0 ;
	pl_w->pl_new_lvbt = pl_w->pl_now_lvbt = pl_w->pl_last_lvbt = 0 ;
	pl_w->pl_old_lvbt = pl_w->pl_old2_lvbt = pl_w->pl_old3_lvbt = 0 ;
	pl_w->pl_stop_new = pl_w->pl_stop_now = 0 ;
	pl_w->assist_timer[0] = pl_w->assist_timer[1] = 0 ;
	pl_w->change_timer[0] = pl_w->change_timer[1] = 0 ;

	scr_excep_clr() ;
	pl_tlocal_init( nw ) ;
	memset( &nw->dash_w, 0, sizeof( COM_WORK ) * 17 ) ;
	nw->assist_timer[0] = nw->assist_timer[1] = 0 ;
	nw->change_timer[0] = nw->change_timer[1] = 0 ;
	nw->routine_0 = PL_FIGHT ;
	nw->routine_1 = PL_NORM ;
	nw->routine_2 = 0 ;
	nw->routine_3 = 0 ;
	nw->fly_flag = 0 ;
	nw->sp_ng_timer = 0 ;
	nw->atck_ng_timer = 0 ;
	nw->catch_ng_timer = 0 ;
	nw->wall_ng_timer = 0 ;
	nw->stop_move_flag = 0 ;
	nw->stop_move_timer = 0 ;
	nw->cg_atck_flag = 0 ;
	nw->hit_flag = -1 ;
	nw->dm_flag = -128 ;
	nw->vital_red = nw->vital_new ;
	nw->vital_red_wait = 0 ;
#ifdef TARGET_DC
	nw->drain_timer = 100 ;
#endif
	nw->rot[0] = nw->rot[1] = nw->rot[2] = 0 ;
	nw->scale = nw->pl_scale ;
	nw->alpha = 1.0f ;
	nw->disp_flag = 1 ;
	pl_color_set( nw, 1 ) ;
	if( nw->pos.x < scr_work.eye[0].x - 285.0f ) nw->pos.x = scr_work.eye[0].x - 285.0f ;
	if( nw->pos.x > scr_work.eye[0].x + 285.0f ) nw->pos.x = scr_work.eye[0].x + 285.0f ;
	pl_dir_set( nw ) ;
	pl_sw_set( nw ) ;
	nw->pl_now_lvbt &= ~( KEY_A1 | KEY_A2 ) ;
	nw->pl_sw_now &= ~( KEY_A1 | KEY_A2 ) ;
	if( nw->pos.y > nw->ground_y ){
		nw->spd.x = 0.0f ;
		nw->spd.y = 0.0f ;
		nw->acc.x = 0.0f ;
		nw->acc.y = -DOT_Y( 0.375f ) ;
		nw->pl_stance = STANCE_AIR ;
		nw->sjump_flag = 0 ;
		nw->hop_stop_cnt = 0 ;
		nw->hop_cool_cnt = 0 ;
		nw->hop_down_cnt = 0 ;
		nw->jump_atk_cnt = JATK_ONE ;
		nw->jump_com_cnt = 0 ;
		nw->jump_dash_cnt = 0 ;
		nw->air_jump_cnt = 0 ;
		nw->jump_dir = -1 ;
		pl_jump_ret( nw ) ;
	} else {
		nw->pos.y = nw->ground_y ;
		nw->pl_stance = STANCE_STAND ;
		pl_stop_stand_ret( nw ) ;
	}
	pos.x = nw->pos.x ;
	pos.y = nw->pos.y + DOT_Y( 50.0f ) ;
	pos.z = nw->pos.z ;
	clash_ef_set_col( &pos, nw->disp_dir, ACTIVE_TAG_SPARK_COL ) ;
	pl_se_req( nw, 63 ) ;
}

/*==============================================================*/
/*			The partner a counter tag or a super tag brings in:	*/
/*			an N_CHANGE of change_type 12 that	pl_counter_tag_	*/
/*			partner_frame and act_change_counter_tag run, from	*/
/*			counter_tag_left frames until the control			*/
/*==============================================================*/
static void tag_partner_enter( PLAYER_WORK *pl_w, PLAYER_WORK *nw, Uint8 pos_kind, int super )
{
	PLAYER_WORK *em = vs_sys_work.team_w[pl_w->pl_no ^ 1][0] ;
	Float ofs ;
	Uint8 from_left ;

	scr_excep_clr() ;
	pl_tlocal_init( nw ) ;
	memset( &nw->dash_w, 0, sizeof( COM_WORK ) * 17 ) ;
	nw->assist_timer[0] = nw->assist_timer[1] = 0 ;
	nw->change_timer[0] = nw->change_timer[1] = 0 ;
	nw->be_flag = 1 ;
	nw->disp_flag = 1 ;
	nw->routine_0 = PL_FIGHT ;
	nw->routine_1 = PL_NORM ;
	nw->routine_2 = 0 ;
	nw->routine_3 = 0 ;
	act_st_set( nw, N_CHANGE ) ;
	nw->change_type = 12 ;
	counter_tag_in_pos[nw->work_no] = pos_kind ;
	super_tag_old[nw->work_no] = super ? pl_w->work_no + 1 : 0 ;
	nw->fly_flag = 0 ;
	nw->sjump_flag = 0 ;
	nw->hop_stop_cnt = 0 ;
	nw->hop_cool_cnt = 0 ;
	nw->hop_down_cnt = 0 ;
	nw->sjump_cnt = 0 ;
	nw->sp_ng_timer = 0 ;
	nw->atck_ng_timer = 0 ;
	/* a counter tag's partner cannot be hit, thrown or pushed until COUNTER_TAG_INVULN; a super tag's can be, at once */
	nw->catch_ng_timer = super ? 0 : 2 ;
	nw->nml_catch_ng_timer = super ? 0 : 2 ;
	nw->wall_ng_timer = 2 ;
	nw->push_ng_timer = super ? 0 : 2 ;
	nw->stop_move_flag = 0 ;
	nw->stop_move_timer = 0 ;
	nw->cg_atck_flag = 0 ;
	nw->atck_flag = 0 ;
	nw->hit_flag = -1 ;
	nw->dm_flag = super ? -128 : 0 ;
	nw->stun_cnt = 80 ;
	nw->vital_red = nw->vital_new ;
	nw->vital_red_wait = 0 ;
#ifdef TARGET_DC
	nw->drain_timer = 100 ;
#endif
	nw->rot[0] = nw->rot[1] = nw->rot[2] = 0 ;
	nw->scale = nw->pl_scale ;
	nw->alpha = 1.0f ;
	nw->wall_flag = 0 ;

	ofs = pl_w->pl_dir ? DOT_X( 14.0f ) : -DOT_X( 14.0f ) ;
	from_left = ( pl_w->pos.x <= em->pos.x + ofs ) ? 1 : 0 ;
	counter_tag_from_left[nw->work_no] = from_left ;
	nw->pl_dir = nw->disp_dir = from_left ;
	nw->pos.z = pl_w->pos.z ;
	nw->pos.y = nw->ground_y ;
	nw->spd.x = nw->spd.y = 0.0f ;
	nw->acc.x = nw->acc.y = 0.0f ;
	nw->pl_stance = STANCE_STAND ;
	if( super ){
		/* at the screen's edge behind the point, in view, in the dash's pose, running from the first frame of play */
		nw->pos.x = pl_counter_tag_x_get( nw, 2 ) ;
		pl_char_set( nw, Char_Dash, 0 ) ;
		counter_tag_left[nw->work_no] = SUPER_TAG_RUN ;	/* counts down to the full control (pl_counter_tag_partner_frame) */
	} else {
		/* away: it waits off screen behind the point, out of play, standing; act_change_counter_tag walks it in */
		nw->disp_flag = 0 ;
		nw->pos.x = pl_counter_tag_x_get( nw, 0 ) ;
		pl_char_set( nw, Char_Stand, 0 ) ;
		counter_tag_left[nw->work_no] = COUNTER_TAG_RUN ;	/* counts down to the full control (pl_counter_tag_partner_frame) */
	}
	nw->timer0 = 0 ;
	pl_color_set( nw, 1 ) ;
	if( !super ) pl_voice_req( nw, 43 ) ;
	pl_sw_set( nw ) ;
	nw->pl_now_lvbt &= ~( super ? KEY_ASSIST : ( KEY_LIGHT | KEY_HEAVY ) ) ;
	nw->pl_sw_now &= ~( super ? KEY_ASSIST : ( KEY_LIGHT | KEY_HEAVY ) ) ;
}

/*==============================================================*/
/*			Super tag: the point, in a hyper combo, hands the	*/
/*			control to a partner who is off the screen, and		*/
/*			finishes the hyper combo as an active tag's old		*/
/*			point does. The partner runs in from the edge.		*/
/*			gold: a Gold Tag, for half the gauge				*/
/*==============================================================*/
static void change_super_tag( PLAYER_WORK *pl_w, Uint8 idx, int gold )
{
	Uint8 pl_no = pl_w->pl_no ;
	Uint8 other_idx = idx ^ 3 ;
	PLAYER_WORK *nw = vs_sys_work.team_w[pl_no][idx] ;
	PLAYER_WORK *other_w = vs_sys_work.team_w[pl_no][other_idx] ;
	VEC3 pos ;
	Sint8 partner_cnt ;
	int cost = gold ? GOLD_TAG_COST : SUPER_TAG_COST ;

	if( !super_tag_ok( pl_w, nw, cost ) || !pl_gauge_pay( pl_w, cost ) ) return ;
#ifdef HOST_PORT
	counter_tag_trace( gold ? "super gold=1 cost=72" : "super gold=0 cost=144", pl_w ) ;
#endif
	tag_freeze_set( SUPER_TAG_FREEZE, 0 ) ;

	/* as an active tag, it opens one return (DAT) to the old point while that one is still on the screen */
	active_tag_return[pl_no].point = nw->work_no + 1 ;
	active_tag_return[pl_no].partner = pl_w->work_no ;
	if( ( double_assist_pending[pl_no] & ( 1 << other_idx ) )
	 || ( other_w->be_flag && other_w->team_type == 8 && !active_tag_out_pending[other_w->work_no] ) ){
		active_tag_no_retag[other_w->work_no] = 1 ;
	}
	double_assist_pending[pl_no] &= (Uint8)~( 1 << idx ) ;
	if( assist_saved_personal[nw->work_no] >= 0 ){
		nw->pl_personal = assist_saved_personal[nw->work_no] ;
		assist_saved_personal[nw->work_no] = -1 ;
	}

	nw->team_no = 0 ;
	nw->team_type = 0 ;
	pl_w->team_no = idx ;
	pl_w->team_type = 8 ;
	vs_sys_work.team_w[pl_no][0] = nw ;
	vs_sys_work.team_w[pl_no][idx] = pl_w ;
	vs_sys_work.team_hyper_bit[pl_no] |= (Uint8)( 1 << idx ) ;
	partner_cnt = 0 ;
	if( vs_sys_work.team_w[pl_no][1]->be_flag && vs_sys_work.team_w[pl_no][1]->team_type == 8 ) partner_cnt ++ ;
	if( vs_sys_work.team_w[pl_no][2]->be_flag && vs_sys_work.team_w[pl_no][2]->team_type == 8 ) partner_cnt ++ ;
	nw->v_combi_cnt = partner_cnt ;

	/* the combo goes on with the new point, as in an active tag */
	nw->combo_cnt = vs_sys_work.combo_total[pl_no] ? vs_sys_work.combo_total[pl_no] : pl_w->combo_cnt ;
	nw->combo_kind = pl_w->combo_kind ;
	nw->combo_kind_old = pl_w->combo_kind_old ;
	nw->combo_hit_type = pl_w->combo_hit_type ;
	nw->combo_hit_type_old = pl_w->combo_hit_type_old ;
	nw->combo_hit_types = pl_w->combo_hit_types ;
	nw->air_combo_cnt = pl_w->air_combo_cnt ;
	pl_w->combo_cnt = 0 ;
	pl_w->combo_kind = 0 ;
	pl_w->air_combo_cnt = 0 ;
	pl_w->combo_hit_types = 0 ;
	pl_w->combo_hit_type = 0 ;

	/* the old point goes on with its hyper combo, then lingers and leaves as an actively tagged-out point does */
	active_tag_out_pending[pl_w->work_no] = ACTIVE_TAG_OUT ;
	was_actively_tagged_out[pl_w->work_no] = 1 ;
	active_tag_no_retag[pl_w->work_no] = 1 ;
	active_tag_combo_assist_used[pl_w->work_no] = 0 ;
	pl_w->vital_red_cnt = 300 ;
	pl_w->fly_screen_flag = 0 ;
	pl_w->delay_flag = 0 ;
	pl_w->delay_timer = 0 ;
	pl_w->delay_change_flag = 0 ;
	memset( &pl_w->dash_w, 0, sizeof( COM_WORK ) * 17 ) ;
	pl_w->pl_sw_new = pl_w->pl_sw_now = pl_w->pl_sw_old = 0 ;
	pl_w->pl_new_lvbt = pl_w->pl_now_lvbt = pl_w->pl_last_lvbt = 0 ;
	pl_w->pl_old_lvbt = pl_w->pl_old2_lvbt = pl_w->pl_old3_lvbt = 0 ;
	pl_w->pl_stop_new = pl_w->pl_stop_now = 0 ;
	pl_w->assist_timer[0] = pl_w->assist_timer[1] = 0 ;
	pl_w->change_timer[0] = pl_w->change_timer[1] = 0 ;

	tag_partner_enter( pl_w, nw, 0, 1 ) ;
	pl_tag_portrait_show( nw, SUPER_TAG_FREEZE ) ;

	pos.x = nw->pos.x ;
	pos.y = nw->pos.y + DOT_Y( 50.0f ) ;
	pos.z = nw->pos.z ;
	if( gold ) clash_ef_set_col( &pos, nw->disp_dir, GOLD_TAG_SPARK_COL ) ;
	else clash_ef_set_col( &pos, nw->disp_dir, ACTIVE_TAG_SPARK_COL ) ;
	pl_se_req( nw, 63 ) ;
}

void pl_active_tag_apply( PLAYER_WORK *pl_w )
{
	Uint8 side = pl_w->pl_no ;
	Uint8 slot = active_tag_req[side].slot ;
	int coming ;

	if( active_tag_return[side].point != pl_w->work_no + 1
	 || !active_tag_out_pending[active_tag_return[side].partner] ){
		active_tag_return[side].point = 0 ;
		active_tag_return[side].partner = 0 ;
	}
	coming = hyper_flash_coming_ck( pl_w ) ;
	if( hyper_flash_wait[pl_w->work_no] && !vs_sys_work.game_stop && !pl_w->hit_stop ) hyper_flash_wait[pl_w->work_no] -- ;
	gold_tag_count( pl_w ) ;
	if( slot && active_tag_req[side].point == pl_w->work_no ){
		/* A tag pressed before the flash of the point's move, on the frame it starts or during it is kept until the
		   flash is over: the move has then been paid for, and the flash has been the point's. */
		if( vs_sys_work.vs_st == VS_FIGHT
		 && ( coming || pl_w->hyper_stop_flag || ( active_tag_req[side].flash && vs_sys_work.game_stop ) ) ){
			active_tag_req[side].flash = coming ? 2 : 1 ;
			return ;
		}
		/* the move ended before its flash (a hit): the tag is not carried over to what follows */
		if( active_tag_req[side].flash == 2 && ( pl_w->act_st != N_SUPER || pl_w->routine_1 != PL_NORM ) ) ;
		else if( active_tag_req[side].super ) change_super_tag( pl_w, slot, active_tag_req[side].gold ) ;
		else change_active_tag( pl_w, slot, active_tag_req[side].flash ) ;
	}
	active_tag_req[side].slot = 0 ;
	active_tag_req[side].point = 0 ;
	active_tag_req[side].flash = 0 ;
	active_tag_req[side].super = 0 ;
	active_tag_req[side].gold = 0 ;
}

/*==============================================================*/
/*			Counter-tag: brings a partner in from the screen		*/
/*			edge, after the frames away, while leaving the		*/
/*			hit point vulnerable								*/
/*==============================================================*/
void change_counter_tag( PLAYER_WORK *pl_w, Uint8 idx, Uint8 pos_kind )
{
	Uint8 pl_no = pl_w->pl_no ;
	PLAYER_WORK *nw = vs_sys_work.team_w[pl_no][idx] ;
	VEC3 pos ;
	Sint8 partner_cnt ;

	/* a fighter held by Hyper Grav's magnets may leave: it stays held and dragged (the magnets keep it, catch_w) until
	   the release, then leaves as any outgoing point does (team_end_ck, once back to PL_NORM). Any other hold
	   (PL_CAUGHT) cannot: the request is dropped, unpaid */
	if( pl_w->team_no || pl_w->vital_new <= 0 || pl_w->ko_flag ) return ;
	if( pl_w->routine_1 != PL_DAMAGE && !shl2c_03_held_ck( pl_w ) ) return ;
	if( nw->be_flag || nw->vital_new <= 0 || !pl_counter_tag_ok_ck( nw ) || pl_counter_tag_wait_ck( pl_no ) ) return ;
	if( !pl_gauge_pay( pl_w, pl_counter_tag_cost() ) ) return ;
#ifdef HOST_PORT
	counter_tag_trace( "fire", pl_w ) ;
#endif

	counter_tag_used[nw->work_no] = 1 ;
	tag_freeze_set( COUNTER_TAG_FREEZE, 1 ) ;
	counter_tag_wait[pl_no] = COUNTER_TAG_RUN + COUNTER_TAG_WAIT ;
	double_assist_pending[pl_no] &= (Uint8)~( 1 << idx ) ;
	if( assist_saved_personal[nw->work_no] >= 0 ){
		nw->pl_personal = assist_saved_personal[nw->work_no] ;
		assist_saved_personal[nw->work_no] = -1 ;
	}

	nw->team_no = 0 ;
	nw->team_type = 0 ;
	pl_w->team_no = idx ;
	pl_w->team_type = 8 ;
	vs_sys_work.team_w[pl_no][0] = nw ;
	vs_sys_work.team_w[pl_no][idx] = pl_w ;
	vs_sys_work.team_hyper_bit[pl_no] |= (Uint8)( 1 << idx ) ;
	partner_cnt = 0 ;
	if( vs_sys_work.team_w[pl_no][1]->be_flag && vs_sys_work.team_w[pl_no][1]->team_type == 8 ) partner_cnt ++ ;
	if( vs_sys_work.team_w[pl_no][2]->be_flag && vs_sys_work.team_w[pl_no][2]->team_type == 8 ) partner_cnt ++ ;
	nw->v_combi_cnt = partner_cnt ;

	nw->combo_cnt = 0 ;
	nw->combo_kind = 0 ;
	nw->air_combo_cnt = 0 ;
	nw->combo_hit_types = 0 ;
	nw->combo_hit_type = 0 ;
	pl_w->combo_cnt = 0 ;
	pl_w->combo_kind = 0 ;
	pl_w->air_combo_cnt = 0 ;
	pl_w->combo_hit_types = 0 ;
	pl_w->combo_hit_type = 0 ;

	counter_tag_out_pending[pl_w->work_no] = 1 ;
	if( !pl_w->down_hit_flag ) pl_w->dm_flag = -128 ;
	pl_w->vital_red_cnt = 300 ;
	pl_w->delay_flag = 0 ;
	pl_w->delay_timer = 0 ;
	pl_w->delay_change_flag = 0 ;
	memset( &pl_w->dash_w, 0, sizeof( COM_WORK ) * 17 ) ;
	pl_w->pl_sw_new = pl_w->pl_sw_now = pl_w->pl_sw_old = 0 ;
	pl_w->pl_new_lvbt = pl_w->pl_now_lvbt = pl_w->pl_last_lvbt = 0 ;
	pl_w->pl_old_lvbt = pl_w->pl_old2_lvbt = pl_w->pl_old3_lvbt = 0 ;
	pl_w->pl_stop_new = pl_w->pl_stop_now = 0 ;
	pl_w->assist_timer[0] = pl_w->assist_timer[1] = 0 ;
	pl_w->change_timer[0] = pl_w->change_timer[1] = 0 ;

	tag_partner_enter( pl_w, nw, pos_kind, 0 ) ;
	pl_tag_portrait_show( nw, COUNTER_TAG_FREEZE ) ;

	pos.x = pl_w->pos.x ;
	pos.y = pl_w->pos.y + DOT_Y( 50.0f ) ;
	pos.z = pl_w->pos.z ;
	clash_ef_set_col( &pos, pl_w->disp_dir, COUNTER_TAG_SPARK_COL ) ;
	pl_se_req( nw, 63 ) ;
}

#ifdef HOST_PORT
int pl_team_active_tag_lockout_get( int work_no )
{
	if( work_no < 0 || work_no >= 6 ) return 0 ;
	return ( active_tag_no_retag[work_no] || active_tag_out_pending[work_no] || counter_tag_out_pending[work_no] ) ? 1 : 0 ;
}

int pl_team_counter_tag_used_get( int work_no )
{
	if( work_no < 0 || work_no >= 6 ) return 0 ;
	return counter_tag_used[work_no] ? 1 : 0 ;
}

int pl_team_active_tag_pending_get( int side )
{
	if( side < 0 || side > 1 ) return 0 ;
	return pl_active_tag_pending_ck( side ) ;
}
#endif

/*==============================================================*/
/*			A counter-tag partner before it has full control:	*/
/*			away off screen, then walking in from the screen	*/
/*			edge (its dash animation at its walking speed).		*/
/*			While walking in it may block, jump and super jump	*/
/*			(counter_tag_escape); until the control it may not	*/
/*			attack, use specials, throw or call partners (the	*/
/*			locks pl_counter_tag_partner_frame keeps), and		*/
/*			until COUNTER_TAG_INVULN it cannot be hit. The		*/
/*			control comes when pl_counter_tag_left_get is 0		*/
/*==============================================================*/
#define COUNTER_TAG_STOP_X	64.0f	/* dots from the opponent's point where the walk-in stops */
#define COUNTER_TAG_JUMP_END	140.0f	/* height (dots) at the control, from the incoming height 192 */
#define COUNTER_TAG_SJUMP_END	270.0f	/* the same from the super jump's 320 */

/* What the player may start during the walk-in, in the order the standing player's checks run: a super jump, a
   block (the game's own guard request: back held while the opponent has an attack out; in the air an air guard),
   a jump (on the ground only). The walk-in is over once one starts. */
static int counter_tag_escape( PLAYER_WORK *pl_w )
{
	int air = pl_w->pl_stance == STANCE_AIR ;

	if( !air && pl_sjump_set( pl_w ) ) return 1 ;
	if( pl_guard_req_ck( pl_w ) ) return 1 ;
	if( !air && pl_jump_ck( pl_w ) ) return 1 ;
	return 0 ;
}

void act_change_counter_tag( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = vs_sys_work.team_w[pl_w->pl_no ^ 1][0] ;
	Uint8 pos_kind = pl_counter_tag_in_pos_get( pl_w ) ;
	Sint16 left = pl_counter_tag_left_get( pl_w ) ;
	int super = super_tag_old[pl_w->work_no] != 0 ;
	Sint16 walk = super ? SUPER_TAG_RUN - 1 : COUNTER_TAG_WALK ;	/* the count at which it comes into view and starts moving */
	Float from, to, dx ;

	if( left > 0 ){
		/* the screen edge does not hold it while it is outside the screen; not hit or thrown until COUNTER_TAG_INVULN
		   (pl_main sets dm_flag from pl_counter_tag_invuln_ck; the throw timers say the same to the throw checks) */
		pl_w->wall_ng_timer = 2 ;
		pl_w->catch_ng_timer = pl_w->nml_catch_ng_timer = pl_counter_tag_invuln_ck( pl_w ) ? 2 : 0 ;
		pl_w->atck_flag = 0 ;
		if( left > walk ){
			/* away: off screen behind the point, hidden (the camera moves: stay off screen) */
			pl_w->dm_flag = 0 ;
			pl_w->disp_flag = 0 ;
			pl_w->pos.x = pl_counter_tag_x_get( pl_w, 0 ) ;
			pl_w->pos.y = pl_w->ground_y ;
			return ;
		}
		pl_w->disp_flag = 1 ;
		from = DOT_Y( pos_kind == 0 ? 0.0f : pos_kind == 1 ? 192.0f : 320.0f ) ;
		to = DOT_Y( pos_kind == 0 ? 0.0f : pos_kind == 1 ? COUNTER_TAG_JUMP_END : COUNTER_TAG_SJUMP_END ) ;
		if( left == walk ){
			/* it comes into view just beyond the screen edge (a super tag's starts there): a forward dash's animation, or the jump's pose */
			if( !super ) pl_w->pos.x = pl_counter_tag_x_get( pl_w, 1 ) ;
			pl_dir_set( pl_w ) ;
			pl_w->spd.x = pl_w->spd.y = 0.0f ;
			pl_w->acc.x = pl_w->acc.y = 0.0f ;
			if( pos_kind == 0 ){
				pl_w->pl_stance = STANCE_STAND ;
				pl_char_set( pl_w, Char_Dash, 0 ) ;
			} else {
				/* in the air, ready for an air guard: the jump's state as at the control */
				pl_w->pl_stance = STANCE_AIR ;
				pl_w->sjump_flag = pos_kind == 1 ? 0 : 2 ;
				pl_w->sjump_cnt = pos_kind == 1 ? 0 : 7 ;
				pl_w->jump_hit_flag = 0 ;
				pl_w->hop_stop_cnt = 0 ;
				pl_w->jump_atk_cnt = JATK_ONE ;
				pl_w->jump_com_cnt = 0 ;
				pl_w->jump_dash_cnt = 0 ;
				pl_w->air_jump_cnt = 0 ;
				pl_w->jump_dir = 0 ;
				pl_w->entry_land = 1 ;	/* its landing may give the auto guard (pl_entry_land_ck) */
				pl_char_set( pl_w, Char_Jump, 10 ) ;
			}
		} else {
			pl_dir_set( pl_w ) ;
			pl_char_move( pl_w ) ;
			/* forward at its walking speed (a super tag's partner runs), but not up to the opponent's point */
			dx = ( em->pos.x - pl_w->pos.x ) * ( pl_w->pl_dir ? 1.0f : -1.0f ) ;
			if( dx > DOT_X( COUNTER_TAG_STOP_X ) ){
				dx = pl_walk_spd_get( pl_w, 0 ) * ( super ? SUPER_TAG_RUN_SPEED : 1.0f ) ;
				pl_w->pos.x += pl_w->pl_dir ? dx : -dx ;
			}
		}
		/* a jump comes down gently and in a straight line to its height at the control */
		pl_w->pos.y = pl_w->ground_y + from + ( to - from ) * ( walk - left ) / walk ;
		if( counter_tag_escape( pl_w ) ){
			/* a block or a jump took over: it is an ordinary player now, still locked and unhittable by the counts in
			   pl_counter_tag_partner_frame and pl_counter_tag_invuln_ck */
			pl_w->change_type = 0 ;
			pl_w->timer0 = 0 ;
		}
		return ;
	}
	/* control: standing on the ground, or the jump's or super jump's fall under the player's hands */
	pl_w->catch_ng_timer = 0 ;
	pl_w->nml_catch_ng_timer = 0 ;
	pl_w->wall_ng_timer = 0 ;
	pl_w->push_ng_timer = 0 ;
	pl_w->disp_flag = 1 ;
	if( pl_w->pos.x < scr_work.stage_left + 35.0f ) pl_w->pos.x = scr_work.stage_left + 35.0f ;
	if( pl_w->pos.x > scr_work.stage_right - 35.0f ) pl_w->pos.x = scr_work.stage_right - 35.0f ;
	pl_dir_set( pl_w ) ;
	if( pos_kind == 0 ){
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->sjump_flag = 0 ;
		pl_w->hop_stop_cnt = 0 ;
		pl_stop_stand_ret( pl_w ) ;
	} else if( pos_kind == 1 ){
		pl_w->pos.y = pl_w->ground_y + DOT_Y( COUNTER_TAG_JUMP_END ) ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = -DOT_Y( 0.375f ) ;
		pl_w->pl_stance = STANCE_AIR ;
		pl_w->sjump_flag = 0 ;
		pl_w->hop_stop_cnt = 0 ;
		pl_w->jump_atk_cnt = JATK_ONE ;
		pl_w->jump_com_cnt = 0 ;
		pl_w->jump_dash_cnt = 0 ;
		pl_w->air_jump_cnt = 0 ;
		pl_w->jump_dir = 0 ;
		pl_jump_ret( pl_w ) ;
	} else {
		pl_w->pos.y = pl_w->ground_y + DOT_Y( COUNTER_TAG_SJUMP_END ) ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->pl_stance = STANCE_AIR ;
		pl_w->sjump_cnt = 7 ;
		pl_w->jump_hit_flag = 0 ;
		pl_w->jump_atk_cnt = JATK_ONE ;
		pl_w->jump_com_cnt = 0 ;
		pl_w->jump_dash_cnt = 0 ;
		pl_w->air_jump_cnt = 0 ;
		pl_w->jump_dir = 0 ;
		pl_sjump_ret( pl_w ) ;
		pl_w->sjump_flag = 1 ;
		pl_w->hop_stop_cnt = 0 ;
		pl_sjump_top_ck( pl_w ) ;
	}
}

/* Counter-tags retain their original timing. */
static Uint8 sw_pair_ck( PLAYER_WORK *pl_w, Uint16 sw, Uint16 *now )
{
	if( pl_w->cpu_flag ) return 0 ;
	if( ( pl_w->pl_new_lvbt & sw ) != sw ) return 0 ;
	if( ( pl_w->pl_last_lvbt & sw ) == sw ) return 0 ;
	if( pl_w->pl_old2_lvbt & sw ) return 0 ;
	if( now ) *now = pl_w->pl_sw_new ;
	return 1 ;
}

/****************************************************************/
static int pl_counter_tag_ready_ck( const PLAYER_WORK *pl_w )
{
	Sint16 total ;

	if( pl_w == NULL || pl_w->team_no || pl_w->pl_no >= 2 || pl_w->cpu_flag ) return 0 ;
	if( vs_sys_w->vs_st != VS_FIGHT ) return 0 ;
#ifdef TARGET_DC
	if( Sys->partner_ng || Sys->one_char ) return 0 ;
#endif
	if( pl_w->vital_new <= 0 || pl_w->ko_flag ) return 0 ;
	if( pl_w->routine_1 != PL_DAMAGE && !shl2c_03_held_ck( pl_w ) ) return 0 ;	/* hit, or held by Hyper Grav's magnets */
	if( pl_w->target_w == NULL || pl_w->target_w->fly_screen_flag || pl_w->target_w->hyper_stop_flag ) return 0 ;
	if( pl_counter_tag_pending_ck( pl_w->pl_no ) ) return 0 ;
	if( pl_counter_tag_wait_ck( pl_w->pl_no ) ) return 0 ;
	total = (Sint16)( *pl_w->gauge_level ) * 144 + *pl_w->gauge ;
	return total >= pl_counter_tag_cost() ;
}

static Uint16 pl_counter_tag_back_bit( const PLAYER_WORK *pl_w )
{
	Float ofs = pl_w->pl_dir ? DOT_X( 14.0f ) : -DOT_X( 14.0f ) ;
	return ( pl_w->pos.x > pl_w->target_w->pos.x + ofs ) ? KEY_RIGHT : KEY_LEFT ;
}

static int pl_counter_tag_partner_ck( const PLAYER_WORK *pl_w, Uint8 idx )
{
	PLAYER_WORK *nw = vs_sys_w->team_w[pl_w->pl_no][idx] ;
	return nw != NULL && !nw->be_flag && nw->vital_new > 0
		&& !( pl_w->delay_change_flag & ( 1 << idx ) ) && pl_counter_tag_ok_ck( nw ) ;
}

#if defined( HOST_PORT ) && defined( TARGET_DC )
Uint16 pl_counter_tag_input_options_host( const PLAYER_WORK *pl_w )
{
	Uint16 inputs ;

	if( !pl_counter_tag_ready_ck( pl_w ) ) return 0 ;
	inputs = pl_counter_tag_back_bit( pl_w ) ;
	if( pl_counter_tag_partner_ck( pl_w, 1 ) ) inputs |= KEY_LP ;
	if( pl_counter_tag_partner_ck( pl_w, 2 ) ) inputs |= KEY_HP ;
	return inputs ;
}
#endif

Uint8 pl_counter_tag_ck( PLAYER_WORK *pl_w )
{
	Uint16 sw, back_bit, fwd_bit ;
	Uint8 idx, pos_kind ;
	PLAYER_WORK *nw ;

	if( !pl_counter_tag_ready_ck( pl_w ) ) return 0 ;
	idx = 1 ;
	if( !( sw_pair_ck( pl_w, 0x0240, &sw ) || sw_now_ck( pl_w, 0x0240, &sw, 0 ) ) ){
		idx = 2 ;
		if( !( sw_pair_ck( pl_w, 0x0120, &sw ) || sw_now_ck( pl_w, 0x0120, &sw, 0 ) ) ) return 0 ;
	}

	back_bit = pl_counter_tag_back_bit( pl_w ) ;
	fwd_bit = back_bit ^ ( KEY_LEFT | KEY_RIGHT ) ;
	if( !( pl_w->pl_new_lvbt & back_bit ) || ( pl_w->pl_new_lvbt & fwd_bit ) ) return 0 ;

	if( pl_w->pl_new_lvbt & KEY_DOWN ) pos_kind = 0 ;
	else if( pl_w->pl_new_lvbt & KEY_UP ) pos_kind = 2 ;
	else pos_kind = 1 ;

	nw = vs_sys_w->team_w[pl_w->pl_no][idx] ;
	if( nw != NULL && !nw->vital_new && !nw->be_flag ) idx ^= 3 ;
	if( !pl_counter_tag_partner_ck( pl_w, idx ) ) return 0 ;

	pl_counter_tag_req_set( pl_w->pl_no, idx, pos_kind ) ;
#ifdef HOST_PORT
	{
		if( host_env_on( "MVC2_GRAV_TRACE" ) ) host_log( "CTAG f=%u req p%u wn=%u r1=%u ct=%u idx=%u", host_frame(), pl_w->pl_no, pl_w->work_no, pl_w->routine_1, pl_w->catch_type, idx ) ;
	}
#endif
	return 1 ;
}
