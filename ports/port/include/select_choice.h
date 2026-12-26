/* The select screen and theme the player chose: mvc2.cfg's select_screen and select_theme, MVC2_SELECT_LAYOUT and
   MVC2_SELECT_THEME (select_choice.c). The screens and layouts are sel_look.h's SELECT_CLASSIC to SELECT_REELS */
#ifndef SELECT_CHOICE_H
#define SELECT_CHOICE_H

static const char* const select_screen_modes[] = { "classic", "ribbon", "globe", "spread", "reels" };
static const char* const select_theme_modes[] = { "auto", "chrome", "panel", "jazz" };
/* the same in the words of F1 > SYSTEM */
static const char* const select_screen_labels[] = { "Classic", "Ribbon", "Globe", "Spread", "Reels" };
static const char* const select_theme_labels[] = { "As life bars", "Chrome Circuit", "Panel Break", "After Hours" };
enum { SELECT_SCREEN_MODES = 5, SELECT_THEME_MODES = 4 };

/* the scene opens: takes the choice up, so that a screen changed while it is open shows from the next time */
void select_choice_open(void);
/* the screen drawn, as of the last select_choice_open */
int select_choice_screen(void);
/* the screen that a select opened now would have */
int select_choice_wanted(void);
/* how a side's cursor moves in the select that opens now: the session's where it holds one, else this machine's own */
int select_choice_layout(int side);
/* this machine's own layout for a side, to tell the other machine: MVC2_SELECT_LAYOUT's, else the grid in a scripted,
   headless or steered run, else the F1 choice */
int select_choice_own(int side);
/* a session between two machines has agreed on both sides' layouts: they, and the screen drawn here, stay until
   select_choice_thaw, whatever F1 says */
void select_choice_freeze(int p1, int p2);
void select_choice_thaw(void);
/* 1: a script steers the cursors over the game's own grid (--training-char, the match bots) until 0 */
void select_choice_steer(int on);
/* a number another machine sent is one of the layouts */
int select_choice_sound(int layout);
/* fight_hud.h's HUD_CHROME, HUD_PANEL or HUD_JAZZ, as of now */
int select_choice_theme(void);

#endif
