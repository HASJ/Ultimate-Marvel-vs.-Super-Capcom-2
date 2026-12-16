/*
 * training_pick.h  Picks the teams at training's character select with real inputs, and --training-char
 *
 * training_pick_teams is the pick the measurement (training_measure.c, tm_boot) and --training-char=XX share: it waits
 * for the select, moves each side's cursor on the Dreamcast home grid and picks two teams of three, then runs the game on
 * to the training fight. training_start_on_char boots training (training_boot_direct, the player's settings carried) and
 * picks with it, for --training-char.
 */

#ifndef MVC2_TRAINING_PICK_H
#define MVC2_TRAINING_PICK_H

/* 1 when char_id is on the select grid (*out_r, *out_c its row and column; either may be NULL), 0 when it is not (the
   three Abyss fighters, 18, 19 and 1a, and any id past 3a) */
int training_grid_find(int char_id, int* out_r, int* out_c);

/* With canonical training booted: waits for its character select, picks p1_team then p2_team (three ids each, the first
   the point character) with player 1's pad, and runs on to MVC2_TRAINING_FIGHT. Every frame is run here with the host
   input set by it and its sound thrown away; the caller decides whether frames are drawn (rd_discard). Returns NULL at the
   fight, otherwise why the pick stopped (the game is left where it stopped). */
const char* training_pick_teams(const int p1_team[3], const int p2_team[3]);

/* The same pick with each member's assist type: p1_type / p2_type are three of 0 alpha, 1 beta, 2 gamma (the plate the
   select's cursor stops on); NULL for all alpha, which is what training_pick_teams gives. */
const char* training_pick_teams_typed(const int p1_team[3], const int p2_team[3], const int p1_type[3], const int p2_type[3]);

/* --training-char=XX: a training_boot_direct boot, then P1 = XX with the measurement's default partners, P2 = 00, 05, 27,
   picked with nothing drawn and no sound, and the game left in the training fight. arg is the option's value (a hex id).
   Logs one line either way; on a failure the game is left at training's character select where it can be (as plain
   --training). Returns 1 in the fight, 0 otherwise. */
int training_start_on_char(const char* arg);

#endif
