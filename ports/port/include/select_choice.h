/* The select screen and theme the player chose: mvc2.cfg's select_screen and select_theme, MVC2_SELECT_LAYOUT and
   MVC2_SELECT_THEME (select_choice.c). The screens and layouts are sel_look.h's SELECT_CLASSIC to SELECT_REELS */
#ifndef SELECT_CHOICE_H
#define SELECT_CHOICE_H

static const char* const select_screen_modes[] = { "classic", "ribbon", "globe", "spread", "reels" };
static const char* const select_theme_modes[] = { "auto", "chrome", "panel", "jazz" };

/* the scene opens: takes the choice up, so that a screen changed while it is open shows from the next time */
void select_choice_open(void);
/* the screen drawn, as of the last select_choice_open */
int select_choice_screen(void);
/* how a side's cursor moves, as of now */
int select_choice_layout(int side);
/* fight_hud.h's HUD_CHROME, HUD_PANEL or HUD_JAZZ, as of now */
int select_choice_theme(void);

#endif
