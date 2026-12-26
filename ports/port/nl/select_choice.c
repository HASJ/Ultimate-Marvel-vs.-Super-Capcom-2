/* Which select screen is drawn, how each side's cursor moves in it, and its theme. It is linked with the parts of the
   port that keep their memory when the game starts again (mvc2_sys in ports/CMakeLists.txt), and so outside the game's
   state: two peers may draw different screens. */
#include <stdio.h>
#include <string.h>
#include "../../../include/sel_look.h"
#include "../env/host_env.h"
#include "fight_hud.h"
#include "naomi_host.h"
#include "select_choice.h"

static int screen = -1;     /* the one drawn; -1 until a scene has opened */
static int agreed[2];       /* the session's layouts, while frozen */
static int frozen, steered;

_Static_assert((int)SELECT_SCREEN_MODES == (int)SELECT_SCREENS, "a word for each screen");

static int word(const char* value, const char* const* words, int n) {
    for (int i = 0; value && i < n; ++i) {
        if (!strcmp(value, words[i])) return i;
    }
    return -1;
}

static int screen_set(void) {
    return word(config_get("select_screen"), select_screen_modes, SELECT_SCREENS);
}

/* what MVC2_SELECT_LAYOUT says for a side, or -1 */
static int asked(int side) {
    const char* value = host_env_str("MVC2_SELECT_LAYOUT");
    int of[2], n = value ? sscanf(value, "%d,%d", &of[0], &of[1]) : 0;
    if (n < 1) return -1;
    if (n == 1) of[1] = of[0];
    return of[side] > SELECT_CLASSIC && of[side] < SELECT_SCREENS ? of[side] : SELECT_CLASSIC;
}

int select_choice_own(int side) {
    int layout = asked(side != 0);
    if (layout < 0) layout = steered || host_scripted_run() || host_is_headless() ? SELECT_CLASSIC : screen_set();
    return layout < 0 ? SELECT_CLASSIC : layout;
}

int select_choice_layout(int side) {
    return frozen ? agreed[side != 0] : select_choice_own(side);
}

int select_choice_sound(int layout) {
    return layout >= SELECT_CLASSIC && layout < SELECT_SCREENS;
}

void select_choice_freeze(int p1, int p2) {
    frozen = 0;
    select_choice_open();       /* the screen that goes with this side's cursor */
    agreed[0] = select_choice_sound(p1) ? p1 : SELECT_CLASSIC;
    agreed[1] = select_choice_sound(p2) ? p2 : SELECT_CLASSIC;
    frozen = 1;
    host_log("select: the session's layouts are %s and %s, the screen drawn here %s", select_screen_modes[agreed[0]],
             select_screen_modes[agreed[1]], select_screen_modes[screen]);
}

void select_choice_thaw(void) {
    frozen = 0;
}

void select_choice_steer(int on) {
    steered = on;
}

int select_choice_wanted(void) {
    int wanted = frozen ? screen : screen_set();
    for (int side = 0; side < 2 && wanted < 0; ++side) {
        if (asked(side) > SELECT_CLASSIC) wanted = asked(side);
    }
    return wanted < 0 ? SELECT_CLASSIC : wanted;
}

void select_choice_open(void) {
    screen = select_choice_wanted();
}

int select_choice_screen(void) {
    if (screen < 0) select_choice_open();
    return screen;
}

int select_choice_theme(void) {
    const char* value = host_env_str("MVC2_SELECT_THEME");
    int theme = word(value ? value : config_get("select_theme"), select_theme_modes, SELECT_THEME_MODES);
    if (theme <= 0) theme = word(config_get(fight_hud_keys[HUD_LIFE]), fight_hud_modes, HUD_STYLE_COUNT);
    return theme <= 0 ? HUD_CHROME : theme;     /* select_theme_modes and fight_hud_modes name the three alike, in one order */
}
