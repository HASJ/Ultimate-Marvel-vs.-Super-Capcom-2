/*
 * menu_sdl.h  The F1 menu (menu_sdl.c)
 */

#ifndef MENU_SDL_H
#define MENU_SDL_H

#include <stddef.h>
#include <stdint.h>

#include "sdl_front.h"
#include "menu_font.h"

int menu_active(void);
void menu_open_join(const char* code);  /* netplay's page over the game, the code filled in, over F1's page 5 */
int menu_event(const SDL_Event* e);         /* 1 when it took the event */
enum { MENU_ASK_NONE, MENU_ASK_TEST, MENU_ASK_RESTART };
int menu_take_ask(void);                    /* what the menu asked for as it closed, once: MENU_ASK_* */
enum { RENDERER_SOFT, RENDERER_GL, RENDERER_GPU };
int renderer_gpu(void);                     /* main_sdl.c */
int renderer_kind(void);                    /* RENDERER_SOFT, _GL or _GPU */
int renderer_set(int want);                 /* RENDERER_GPU: SDL_GPU, else OpenGL, else soft; what started */
void view_settings(void);                   /* the GPU's picture, from mvc2.cfg */
/* UTF-8 text from x, y, scale times 6 pixels an ASCII character and 8 or 16 any other (GNU Unifont, reaching
   7 times scale above y); a-z and other cased letters drawn upper case */
void menu_text(uint32_t* buf, int w, int h, int x, int y, const char* s, uint32_t color, int scale);
int  menu_text_width(const char* s, int scale);             /* its pixels across */
size_t menu_text_fit(const char* s, int max_w, int scale);  /* the bytes of its longest start that fits max_w */
int  menu_text_run_check_cli(void);         /* --text-check */
void view_drawn(int* fw, int* fh);          /* the size the GPU draws it at, in this window */
enum { FULL_OFF, FULL_DESKTOP, FULL_EXCLUSIVE };
int fullscreen_kind(void);                  /* FULL_OFF, _DESKTOP or _EXCLUSIVE */
void fullscreen_set(int kind);              /* exclusive where it can be (not on Wayland), else the desktop's */
void menu_draw(uint32_t* frame, int w, int h);
void menu_test_render(int page, int pl, uint32_t* argb);  /* page 0 controls, 1 extras, 2 displays, 3 dummy, 4 fight, 5 system; RD_WIDTH x RD_HEIGHT */
void menu_dummy_test_render(int subpage, uint32_t* argb); /* page 3 subpages 0..2 */
int  menu_test_bottom(int page);                          /* bottom pixel row of the page's last text line */
int  menu_dummy_bottom(int subpage);                      /* bottom pixel row of page 3 subpages 0..2 */
int  menu_check_layout(void);                             /* 1 when pages 0..5 and all page 3 subpages fit <= 480 */
int  menu_headless_action(const char* name);              /* headless UI capture actions (MVC2_TRAINING_KEYS) */

/* the game's training menu's page (src/pl_sw.c training_menu_5, which TRAINING MENU opens directly, keeps the tab and
   row in training_work and reads the pad): tab 0 MENU (resume, restart, character change, dummy control, exit), 1 page
   2 (displays), 2 FIGHT (F1's page 4 and the game's own settings), 3..5 page 3's subpages, 6 KEYBINDS; row 0 is the
   tab row. Through the training API's menu_page (ABI 7) and menu_native (ABI 9). */
void menu_game_poll(void);                                /* each frame: its rows to the game, its keys acted on */
int  menu_game_shown(void);                               /* 1 while the game shows it */
int  menu_game_page_up(void);                             /* 1 while the game shows it */
void menu_game_draw(uint32_t* argb, int w, int h);        /* on the training HUD layer (training_displays.c) */
void page_show(const uint32_t* pixels);     /* main_sdl.c: a screen of the front end's own, RD_WIDTH by RD_HEIGHT */
int page_window_event(const SDL_Event* e);  /* the window's keys and changes on such a screen: 1 when it took one */
int sdl_audio_outputs(void);                /* sdl_audio.c: the outputs, listed again */
const char* sdl_audio_output(int i);        /* each one's name */
void sdl_audio_use(const char* name);       /* at once; NULL or "default", the system's default */
int sdl_audio_on_default(void);             /* 1 when audio_device's output isn't there */
enum { AUDIO_SHARED, AUDIO_EXCLUSIVE, AUDIO_REFUSED };
int sdl_audio_mode(void);                   /* AUDIO_*, as audio_exclusive asks and as it went; -1 not offered */
void sdl_audio_mode_changed(void);          /* audio_exclusive, at once */
void sdl_audio_turn(int paused);            /* main_sdl.c, each turn: the menu open over the game, or not */

#endif
