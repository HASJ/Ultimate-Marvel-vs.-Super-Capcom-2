/* The mod's rule queries: the normal-attack cancel and chain rules, RBEAT and the jump cancel. */
#ifndef PL_RULE_H
#define PL_RULE_H

extern Uint8 pl_cancel_jump_ck( PLAYER_WORK *pl_w );
extern Uint8 pl_nml_rule_src_ck( const PLAYER_WORK *pl_w );
extern Sint8 pl_nml_rule_level( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 heavy, Uint8 dircls );
extern Uint8 pl_rbeat_pct( const PLAYER_WORK *pl_w );
extern Uint8 pl_chain_on( const PLAYER_WORK *pl_w );
extern Uint8 pl_nml_from_ck( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 lv, Uint8 dircls );
extern Uint8 pl_rbeat_cmd_ck( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 lv, Uint8 dircls );
extern Uint8 pl_rbeat_cmd_key( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 lv, Uint8 dircls );
extern Uint8 pl_rbeat_cmd_atck_key( const PLAYER_WORK *pl_w, Uint8 pk, Uint8 lv, Uint8 atck );
extern Uint8 pl_rbeat_fwd_first( const PLAYER_WORK *pl_w, Uint8 pk, Uint8 heavy, Uint8 up );
extern int pl_nml_atck_kara_ok( const PLAYER_WORK *pl_w );

#endif
