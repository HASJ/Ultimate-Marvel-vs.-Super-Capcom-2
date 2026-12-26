# How Marvel vs. Capcom 2 works

A tour of the Marvel vs. Capcom 2 arcade program, written from this source. It covers how the game fits together:
what happens each frame, how a button press turns into a fireball, how six fighters share one fight, and why the code
looks the way it does. You don't need to read C to follow it. The code samples are for those who do, and every name in
`code font` is a real name you can search for in the source.

Before you start:

- **Frame** means one video frame, about 1/60 of a second. Almost everything in the game is counted in frames.
- **The board draws polygons, but the fighters are still sprites.** The game runs on Sega's NAOMI board and never
  touches the video or sound hardware directly. It calls Sega's library, which draws textured polygons. The stages are
  3D models. The fighters are flat pictures, cut into small textures. Their data is still measured in the pixels of
  Capcom's older boards (384 across, 224 down), and the program scales every distance up to this board's screen.
- **Names.** Names like `pl_char_set`, `act_st_set`, `vs_sys_work`, `BLACK_COMBO` and `piyo` are Capcom's own. They
  were found in text left in the unused space of the retail ROMs, along with source file names like `flashing.c` and
  `em_play.c`. The rest are ours, in the same style. A field called `unk_` plus a number is one we don't understand
  yet.

---

## The big picture: one loop per frame

The whole game is one loop in `main` (`src/main.c`). It goes round once per frame:

```c
while( 1 ){
	nlWaitVSync() ;		/* Sega's library: the frame's drawing goes out */
	credit_str_set() ;	/* the "CREDIT(S)" text */
	book_coin_ck() ;	/* count new coins in the book-keeping */
	sound_vsync() ;		/* keep the streamed music going */
	System_Main() ;		/* the game: one frame of whatever scene is on */
	vms_main() ;		/* the memory cards */
	SysTrans() ;		/* run the drawing the game queued, print its text */
	vsync_wait() ;		/* wait for the vertical blank */
	load_main() ;		/* read a little more from the ROM board */
}
```

(A few lines are left out.) The game never draws a pixel itself. `System_Main` updates a few hundred small structs and
queues drawing routines. `SysTrans` then runs those routines, and they hand Sega's library a list of sprites and models
to draw. There's no timing code in the game: a walk is so many pixels a frame, a punch lasts so many frames, and the
loop runs at the screen's rate.

### The vertical blank

The vertical blank is the short gap after one picture is drawn and before the next one starts. The game hooks two
routines to its interrupts:

- `VBlankInIrq` (`src/system.c`) counts the frame (`Sys->system_timer`) and reads the controls (`jamma_read`). So the
  sticks and buttons are read once a frame, at the same moment every frame, whatever the game is doing.
- `vblank_func` (`src/vib.c`) sets `vsync_flag`, which ends `vsync_wait`, and sends what has to change between
  pictures: the palettes, the fog table, and any textures a scene asked for.

---

## Boot-up: two programs in one ROM

The program ROM starts with a header the board reads (`src/bootid.src`). It names the game for each region and says
where the two programs are: the game at 0x1000 (everything in `src/`), and the test program at
0x3C0000 (the operator menus, whose source was removed from the tree; covered at the end of this tour).

Both load into the same memory, so only one runs at a time. Between them, at 0x250000, is the fighting data of every
character (more on that below).

Before its loop, the game's `main` calls `system_init`, `warning_disp` and `System_Init`. `system_init` (`src/system.c`)
is shared with the test program. It:

1. Sets up the screen through Sega's library and prints "LOADING GAME NOW...".
2. Looks for the JAMMA I/O boards, which carry the sticks, buttons and coin switches. If none answers, or they don't
   have enough switches for two players, it sets `jamma_err`.
3. Reads the book-keeping and the operator settings from backup memory (`sys_set_load`), which keeps them with the power
   off. A bad block gets the defaults for the board's country (`sys_set_tbl`).
4. Loads the first files from the ROM board (the common sounds, the characters' fighting data, the fonts and the system
   textures) and hooks the two vertical blank routines.

`warning_disp` shows the title text and then the warning screen, 180 frames each. If `jamma_err` is set, it stops there
for good, on "JAMMA I/O BOARD NOT FOUND." or a similar message. `System_Init` (`src/sys_task.c`) then copies the
settings into the system work and marks which characters are unlocked from day one.

### Loading from the ROM board

The graphics, models, music and sound packs aren't in the program. They're in the cartridge's other ROMs as 834
numbered files, and `stream_tbl` (`src/am_load.c`) has each one's address and size. The game reads them two ways:

- `file_load` reads a whole file and waits for it. That's fine at boot and between scenes.
- A queue reads in the background. `fight_load_start` queues the six fighters' files, their sound packs and the
  stage's two files. Then `load_main`, the last call in the frame loop, reads as many 2K blocks as the frame has time
  left for. The scene on screen keeps running, and asks `load_ck` whether the queue is empty yet.

That second way is what the screen before a fight is for. `StartDemoMain` (`src/start_demo.c`) shows the two teams and
starts the queue, and `play_init` waits on `load_ck` before it sets up the fight.

A character's file holds its graphics: the cells its sprites are built from, the sprites, and the colours. Its
*fighting* data is in the block loaded at boot. That block is packed, and `pl_data_set` unpacks it with `Meltw` into
nine parts: the animations (`char_adrs`), the box sets and boxes (`frame_box_tbl`, `hit_box_tbl`), the attack rows
(`hit_data_tbl`) and five tables for the computer's play. In this source those nine parts are the files in `data/`.

---

## Tasks and scenes: how the game knows which screen it's on

The game is a stack of state machines, all built the same way: a small number says which step you're on, and a table
of function pointers says what to run there. Here's the top one, from `sys_task` in `src/sys_task.c`:

```c
static void ( *sys_task_jmp[] )( void ) = {
	task_init,
	task_attract,
	MainGame,
	test_mode_jump,
} ;
...
sys_task_jmp[Sys->r_no_0]() ;
```

To change screens, code writes a new number into `Sys->r_no_0` (or one of the numbers below it), and the table does the
rest next frame. The numbers nest:

| Number | Whose table | What it picks |
|---|---|---|
| `Sys->r_no_0` | `sys_task` | the task: set-up, attract mode, a game, or the jump to the test menu |
| `Sys->r_no_1` | the task's | attract: which screen of the loop. Game: `game_root_init`, then `game_root_main` |
| `Sys->r_no_2` | `game_root_main` (`src/game.c`) | the scene of a game: select, the fights, continue, the staff roll, game over |
| `Sys->r_no_3` | `GameMainMove` (`src/s_play.c`) | inside the fights: set-up, the computer's team, the start demo, the fight, the ranking |
| `Sys->r_no_4` | the fight's | `play_init`, `play_start`, `play_move`, `play_end` |

The same pattern goes all the way down. Every fighter and every fireball has its own `routine_0` to `routine_3`, and
each one indexes a table of routines the same way. Timers all work the same way too: set a counter, count it down once
a frame, and move on at zero. "Show this for three seconds" is `Sys->cnt_0 = 180`.

### Attract mode

`task_attract` (`src/sys_mode.c`) is what the cabinet plays when nobody is playing: the logo, the intro, the title, the
copyright screen, a demo fight and the rankings, then round again. Each is a step of `Sys->r_no_1`.

- Every frame of it stirs both random number generators (`nlRand` and the game's own `Rnd`), so the first fight of the
  day isn't the same every morning.
- The demo fight uses one of four fixed line-ups of six characters (`demo_pl_tbl`). It's a real fight, run by the same
  code as a paid one, with the computer on both sides. Every frame it fills all six fighters' vital back up, so nobody
  wins, and after 1080 frames it fades out.

`start_ck` watches the start buttons. When one is pressed and `credit_enough_ck` agrees, it clears the six fighters,
stores the side in `Sys->entry_side`, and sets `Sys->r_no_0 = 2`: a game.

### A game

`MainGame` (`src/game.c`) runs `entry_main` every frame, whatever the scene. `entry_main` (`src/entry.c`) handles each
side on its own: an empty side watches its start button, a side that has lost counts down its continue, and a side with
a score worth keeping enters its name. That's why a second player can join at almost any moment: the check isn't part
of any one scene.

The scenes, by `Sys->r_no_2`:

1. **Select** (`SelectMainMove_yu`, `src/select.c`). Each side picks three characters, and for each one of three assist
   types (`pl_personal`), then the speed, normal or turbo. A clock runs, and when it runs out the game picks for you.
   In this mod a side goes on to its next member the moment the assist is chosen (`sel_pl_pick_type` sets the side's
   `work_step` 3); the cursor's banners finish their flight on their own (`ef05_cur.c`), where the game waited for it.
2. **The fights** (`GameMainMove`): the start demo, the fight, and the ranking screen if the game ended there.
3. **Continue** (`cont_main`). It counts down from 9, two seconds a number, and an attack button speeds it up.
4. **The staff roll** (`staff_main`), when `Sys->ending_flag` is set.
5. **Game over** (`over_main`), then back to attract mode.

A one-player game is eight fights. Each player is given one of four routes through the stages (`stage_tbl` in
`src/sel_decide.c`), and all four end on stage 8, where `Sys->boss_flag` is set and the boss comes back twice in new
forms. A two-player fight picks its stage at random. On the Dreamcast build the home modes differ (`mode_stage_no_set`): training's
stage is 11, the training room, unless a pad holds LK at any moment between the select's end and the start demo's first
frame; then `stage_lk_decide` (`src/sel_decide.c`, called from `st_demo_init` before the stage's files are asked for)
draws one of the eight normal stages from `nlRand()` plus `Sys->system_timer`. The select consumes no random number, so the
timer keeps the draw from being the same every boot; a recording and its replay count the same frames.

---

## Shared state: the game's global variables

Most of the game's state lives in a few big structs. They're defined in the headers that `include/player.h` includes
(`pl_work.h`, `system.h`, `vs_sys.h`, `scr.h`) and listed in `include/work.h`:

- **`SystemWork`**, a `SYSTEM_WORK`, always used through the pointer `Sys`. It has the scene numbers above, the general
  timers `cnt_0` to `cnt_3`, who is playing (`play_side`, a bit per side), `vs_flag` (two humans), `stage_cnt` (which
  of the eight fights), and a copy of every operator setting.
- **`pl_work[6]`**, six `PLAYER_WORK`s, one per fighter. Even numbers are the first side's three, odd numbers the
  second side's. `pl_work[0]` and `pl_work[1]` also hold what belongs to a *side*: its score, its name for the
  rankings, its continue count.
- **`vs_sys_work`**, a `VS_SYS_WORK`, also used as `vs_sys_w`: the state of one fight. Who is in which position of each
  team (`team_w`), the clock (`round_time`), the fight's step (`vs_st`), both hyper combo gauges, the combo counts.
- **`sw_work`**: the controls, one `SW_WORK` per side (next section).
- **`col_work`**: the palettes, 128 lines of 16 colours.
- **`book`**: the book-keeping, saved in backup memory. Coins, games played, play time, and which characters have been
  unlocked.

`System_Init` copies the operator settings into `Sys`: `renda_level` (DIFFICULTY on the test program's GAME
CONFIGURATION screen), `damage_level`, `time_speed`, `speed_fix` and the rest. They come up below, where they're used.

Sega's library counts coins and turns them into credits, and the game only asks whether a side can pay
(`credit_enough_ck`). But the game also keeps a count of its own, **points**. `point_add` (`src/system.c`) adds them for
coins and for time played. Each time the total passes the next line of a table, a hidden character can be unlocked: one
is picked at random from a group and its bit is set in `Sys->char_open0` or `Sys->char_open1`. Twenty-eight characters
start with their bit set. The select screen only offers a character whose bit is set, or one that a player's memory
card brings.

### The select screen (the mod's five)

The select has one logic and five looks. `sel_main` and the steps round it (`src/select.c`) are the game's own: they
choose the characters, the colours, the assists and the speed, whatever is drawn. The player chooses the look in
F1 > SYSTEM: Classic, Ribbon, Globe, Spread or Reels, the last four in three themes.

- **How a cursor moves** is part of the game. `sel_look` holds each side's layout; 0 walks the game's grid, and
  `sel_look_step` (`src/sel_look.c`) walks the others by `sel_look_next` (`include/sel_look_tbl.h`), a table of the cell next
  to each character's. Both machines of a netplay match know both layouts, and a match's carry has them
  (`dc_match_get_carry`, `src/dc/system.c`), so a replay plays back. A scripted run stays on the grid unless it asks.
- **What is drawn** is not. `disp_all` (`src/disp.c`) asks `host_select_on`; if a new screen is up, `sel_look_disp` fills a
  `SELECT_VIEW` (`include/sel_look.h`) and the port draws it (`ports/port/nl/select_draw.c`). The classic screen is still gone
  through, undrawn, so that the state is the same on both machines whatever each one shows.
- **The live previews** are six, one for each member of each side (`sel_preview_update`, `src/select.c`). Classic shows only
  that of the member being chosen; the new screens show all.

---

## Inputs

`jamma_read` runs in the vertical blank. It asks Sega's library for the I/O boards' switches and builds one `SW_WORK`
per side. An `SW_WORK` keeps last frame's switches (`old`) next to this frame's (`now`), and works out the two edges:
`on` for switches that went down this frame, `off` for those that came up.

One word holds everything, with a bit per switch (`include/key.h`): `KEY_START`, the stick (`KEY_UP`, `KEY_DOWN`,
`KEY_LEFT`, `KEY_RIGHT`), light and heavy punch (`KEY_LP`, `KEY_HP`), light and heavy kick (`KEY_LK`, `KEY_HK`) and
the two assist buttons (`KEY_A1`, `KEY_A2`). So the game has four attack buttons, not six. A medium attack is a second
press of a light button, as the fighters section explains.

`pl_sw_copy` gives each fighter its side's switches every frame, in `pad_sw`. Then `pl_sw_set` (`src/pl_sub.c`) turns
them into what the fight code reads. It makes two sets of words, and the difference matters:

- `pl_new_lvbt` (held) and `pl_now_lvbt` (just pressed) keep left and right as the cabinet has them.
- `pl_sw_new`, `pl_sw_now` and `pl_sw_old` are **flipped when the fighter faces the other way**. In these, the stick
  bits mean forward and back, which is why `key.h` gives those two bits the second names `KEY_FORWARD` and `KEY_BACK`.
  Every special move is written once, facing one way, and works from either side of the screen.

Only the point fighter reads the controls. If the side isn't human (`cpu_flag`), `em_play` runs first and writes its own
switches into `pad_sw`, and they go through exactly the same code. The computer plays with a virtual stick.

---

## Drawing: the game queues, Sega's library draws

A scene doesn't draw as it goes. During its frame it works out what should be on screen, and at the end it queues a
routine with `SysTransSet`. The fight queues `game_disp` (`src/disp.c`). After the scene is done, `SysTrans` runs what
was queued, and that's where the calls into Sega's library happen. Text works the same way: `STrPrint` adds a line to a
list, and `SysTrans` prints the list.

### Sprites

A fighter's picture is built from three things in its file. A **sprite** is a list of **cells**, each with a position,
a palette line and flips. A cell is a small packed picture, a multiple of 8 pixels each way, with 16 colours. And the
animation frame names the sprite by number (`spr_no`).

The board has no sprite hardware. So each frame, for every work that will be drawn (works are explained below),
`sprite_tex_set` (`src/sprite.c`) unpacks the sprite's cells (`lz_unpack`), cuts them into square tiles of 8, 16 or 32
pixels, and loads each tile as a texture. `sprite_disp` later draws one textured square per tile. A frame can use 384
tiles. There are two banks of tile textures and they swap each frame, so the one being loaded is never the one on
screen.

New sprites can be made from a character's own and added to its file: [SPRITE_TOOLS.md](SPRITE_TOOLS.md) is the guide.

Every work has a draw priority (`prio`), and `disp_prio_set` files it under that priority. `game_disp` then walks the
priorities and gives each one its own depth, so the board draws them in the right order. The fighters' priorities are
worked out again each frame (`pl_prio_set`) from what each one is doing: attacking, getting hit, in the air.

### Colour

Sprites use 16-colour palettes, and `col_work` holds the lines in use. To change a fighter's look, the game rewrites its
lines and marks them with `trans_flag`, and `col_send` passes the marked lines to the library at the end of the frame.
`pl_color_set` (`src/pl_char.c`) is the usual way to do it. It can put the fighter's own colours back, halve their
brightness (for everyone but the fighter doing a hyper combo), or fill the lines with white for a flash.

### The stage and the camera

A stage is a 3D model with a list of moving objects, set up by `stage_set` (`src/stage.c`) with its own fog, background
colour and light. The fighters stand on a flat plane in that space. The camera (`scr_work`, `src/scr.c`) is an eye and
a point it looks at, and `scr_move` runs it each frame. In its usual modes, `scr_x_normal` keeps both point fighters on
screen and sits halfway between them once they're far apart, and `scr_y_normal` rises with whichever of the two is
higher. That's how a super jump takes the camera up with it. The eye goes up to `EYE_TOP` (`scr_y_limit`, `src/scr.c`),
past the stage's top (`stage_top`, the screen's top edge with the eye at `EYE_CEILING`, `include/scr.h`), so a move that
carries a fighter over the ceiling stays on the screen. The ceiling itself still holds flyers and the start of a move.
The training stage is a dome of grid that ends just over that height, so past `EYE_CEILING` `stage_disp` (`src/disp.c`)
lifts it with the camera and draws a copy whose rings of cells roll down the wall as the eye climbs
(`training_dome_get`, `src/dc/training_dome.c`): the grid goes by as it does below, without an end.

---

## Works: one struct for everything that moves

Everything on screen during a fight is a **work**: a `PLAYER_WORK` (`include/pl_work.h`). The six fighters are
`pl_work[6]`. Everything else (every fireball, spark, dust cloud, hit mark, stage object and gauge) comes from a pool of
256 works (`Global_work`, run by `src/hit_work.c`).

An effect only uses the first part of the struct, the part before `act_st`. That part is the same for all of them:

| Fields | What they hold |
|---|---|
| `be_flag`, `pl_no`, `chain_no` | in use, which side, and what kind of work |
| `routine_0` to `routine_3` | the work's own state machine |
| `jmp_addr` | the routine that runs it each frame |
| `master_w` | for an effect, the fighter that made it |
| `pos`, `spd`, `acc` | where it is, how fast it moves, how that changes |
| `cg_ctr`, `spr_no` and the other `cg_` fields | the animation frame it's showing |
| `atck_flag`, `dm_flag`, `hit_flag`, `atck_no` | whether it can hit or be hit, whether it has, and with what |

The pool is a linked list of free works. `work_get( m_work, chain_no, flag )` takes one off it, clears it, and links it into
one of 14 lists. The list's number is also the work's kind. The caller then fills in `jmp_addr`, and `Work_move`
calls that routine once a frame until the work frees itself with `Push_work`. The first call can come in the frame the
work was made. `Work_move` walks its list from `Work_chain_top` at the moment it runs (`Work_move`, `src/hit_work.c`), and
`all_work_move` moves the fighters before the effect and shot lists (`all_work_move`, `src/all_move.c`). So a fireball that a
fighter's routine makes runs its first step later in the same frame.

The lists keep kinds of thing apart, so the frame can run them in a fixed order. Their names are in
`include/hit_work.h`. Lists 1 to 4 are the fight's sprites: shots (`CHAIN_SHL`) and the fighters' effects
(`CHAIN_PLS`), each with a twin that keeps moving while a hyper combo stops the game. 5 is the stage's objects
(`CHAIN_SET`), 7 the dust and sparks (`CHAIN_EF`), and 11 what's drawn over the fight, like the gauges (`CHAIN_PIT`).
The last ten works in the pool are held back for callers that must not fail (`Pull_work`).

Since a fireball is the same struct as a fighter, the same routines animate it, draw it and check its hits. Very little
code in the game is about one kind of object.

---

## The fight: one frame, in order

`play_move` (`src/s_play.c`) is one frame of a fight. With a few lines left out:

```c
again:
	vs_sys_w->slow_step = ( vs_sys_w->slow_step + 1 ) & 15 ;
	all_work_move() ;		/* move everything */
	hit_ck0() ;			/* who hit whom */
	vs_sys_move() ;			/* the clock, KOs, the fight's own steps */
	if( vs_sys_w->speed_rate && !vs_sys_w->speed_cnt ){
		vs_sys_w->speed_cnt = vs_sys_w->speed_rate ;
		vs_sys_w->speed_flag = 0xff ;
		goto again ;
	}
```

After that it files every sprite for drawing (`pl_work_disp`, `work_list_disp`) and queues `game_disp`.

`all_work_move` (`src/all_move.c`) is the "move everything" step, and its order is fixed:

1. `pl_work_move`: the six fighters (next section), then the tags and other team changes they asked for.
2. The effect lists 3, 4, 1 and 2 (`CHAIN_PLS`, `CHAIN_PLS_ST`, `CHAIN_SHL`, `CHAIN_SHL_ST`).
3. `scr_move`: the camera.
4. The other lists: the stage's objects and the rest.
5. `pl_hit_work_set`: the fighters sign up for the hit check.
6. The stage's own frame, the things drawn in front, and the fog.

Hits found this frame are recorded right away, but the fighters only react during their own move next frame.

### Turbo

Look at the `goto again`. There's no faster animation data for turbo. Instead, every so many frames, the game runs the
whole fight a second time before drawing. `speed_rate` is that "so many": 6 at normal speed and 4 at turbo. So normal
speed is seven game frames for every six pictures, and turbo is five for every four.

### Slow motion and the hyper combo freeze

**Slow motion.** `slow_step` counts from 0 to 15 and wraps, and `slow_bit` is a 16-bit mask. On a frame whose bit is
set, the fighters don't move. A KO sets `slow_bit` to `SLOW_HALF` (every other bit), so the last hit plays at half
speed.

**The freeze.** A hyper combo sets its fighter's `hyper_stop_flag`, and `hyper_stop_set` copies it into
`vs_sys_work.game_stop` (`hyper_stop_set`, `src/pl_sub.c`). While it is set, `all_work_move` runs only a few of the lists, the
screen is at half brightness, `hit_ck0` checks no hits and `hit_work_set` enters nothing (`hit_ck0`, `src/hit.c`,
`hit_work_set`, `src/hit.c`), the clock stands still, and `player_move` returns at once for the other side.

The fighter who caused it does not run its move either. `player_move` gives every fighter of that side only
`pl_frame_jump`, the step of the frames that carry a jump code (see "Hit stop" below), unless the fighter has
`stop_move_flag` set (`player_move`, `src/pl_main.c`). Its effects keep moving, because they are in the lists `CHAIN_PLS_ST` and
`CHAIN_SHL_ST` that run during the freeze (`all_work_move`, `src/all_move.c`). `stop_move_flag` is set for 16 frames on two
partners that come in: the variable counter's (`change_vcounter`, `src/pl_team.c`) and the delayed hyper combo's, which gets
`team_type` 6 (`change_hyper`, `src/pl_team.c`). A character's own hyper combo can set it too, as Ryu's Shinkuu Hadouken does
when `team_type` is 6 (`shinkuu_init`, `src/s_pl00.c`).

The flash is a work in `CHAIN_PLS_ST` (`src/hyper_ef.c`). Its normal initialization sets `timer0` to 44; the move
routine returns while `--timer0 >= 0`, so an uninterrupted countdown takes 45 calls, not 44. This is separate from
the fighter's own routine time, and the fighter's jump-coded animation frames can advance during it. At the end it gives each
fighter of the other side 10 frames of hit stop, unless that fighter is being thrown, and ends the freeze with
`pl_hyper_stop_clr` (`hyper_ef_nml_move`, `src/hyper_ef.c`). The freeze also ends early when its fighter
leaves `N_SUPER` and `N_CHANGE` (`pl_hyper_stop_ck`, `src/pl_sub.c`). `game_stop_ck` (`src/all_move.c`) reads the flag of all
three fighters of a side, not of the point alone (the mod's): a fighter who handed over the control before a second flash of its
move still stops the fight for it, and its flag is cleared with it.

---

## Fighters

### The state machine

A fighter's frame is `player_move` (`src/pl_main.c`). Three numbers say what the fighter is doing, each one picking
inside the one before:

- `routine_0`: `PL_APPEAR` (0) during its entrance, `PL_FIGHT` (1) in the fight.
- `routine_1`: the broad state. `PL_NORM` (0), `PL_CATCH` (1, throwing), `PL_CAUGHT` (2, being thrown) or
  `PL_DAMAGE` (3, getting hit).
- `act_st`: in the normal state, the action. `act_st_set` writes it, and the values have names:

| `act_st` | Meaning |
|---|---|
| `N_STAND`, `N_WALK`, `N_CROUCH`, `N_TURN` | on the ground, free |
| `N_JUMP`, `N_SJUMP`, `N_AIR_DASH`, `N_FLY`, `N_WALL_JUMP` | in the air, one way or another |
| `N_DASH`, `N_BACK_DASH`, `N_GUARD`, `N_AIR_GUARD` | dashing, guarding |
| `N_NML_ATCK`, `N_CMD_ATCK` | a normal attack, or the one done with down-forward |
| `N_SPECIAL`, `N_SUPER` | a special move, a hyper combo |
| `N_CHANGE` | coming in or going out: tags, assists, team moves |
| `N_DOWN`, `N_GET_UP`, `N_DIZZY`, `N_WIN` | on the floor, getting up, dizzy, the win pose |

Each frame in the fight goes like this:

1. A fighter who is out of vital but still free on their feet is sent into the knock-out blow (`pl_stand_ko_ck`,
   `src/pl_main.c`). A held one gets it when the hold ends (`pl_caught`), and a body on the floor stays there.
2. If the computer plays this fighter, `em_play` presses its buttons. Then `pl_sw_set` reads the controls (point fighter
   only).
3. `pl_wait_com_ck` runs the character's command check. This is where a finished special-move motion gets noticed,
   whatever the fighter is doing.
4. Slot 0 of the character's table runs, then `pl_renda_ck`, the mash check (`pl_move_fight`, `src/pl_main.c`).
5. **Hit stop.** If `hit_stop` is above zero it counts down, and the timers and the move are skipped. Buttons pressed
   during the freeze are remembered (`pl_stop_now`), so they aren't lost. The fighter is not wholly frozen: the next
   section says what still runs (`pl_move_fight`, `src/pl_main.c`).
6. The timers count down (`cancel_timer` and the rest), the table for `routine_1` runs, and in the normal state the
   table for `act_st`. Then the walls: the fighter is kept on the screen and inside the stage (`pl_move_fight`, `src/pl_main.c`).

### Hit stop

A hit stops both fighters. `pl_damage` gives the struck fighter and the attacking work the attack row's `hit_stop`
(`pl_damage`, `src/pl_dmg.c`), on a hit and on a guard alike, since it does so before it asks about the guard. When the
attacking work is a shot, its player stops too only if the shot's `atck_flag` has `HIT_OWNER` (`src/pl_dmg.c`).
`HIT_OWNER` also hands the player the shot's `hit_flag` and `em_w` (`src/hit.c`) and the `HR_GUARD` of a guard
(`guard_set`, `src/pl_dmg.c`). Ryu's Hadouken does not set it (`shl00_00_shot_set`, `src/shl00_00.c`), so Ryu goes on recovering while his
fireball and its target stop. Marrow's shot `shl16_03` sets it (`shl16_03_init`, `src/shl16_03.c`).

During its hit stop a fighter still runs its input, its command check and slot 0. Three more things happen
(`pl_move_fight`, `src/pl_main.c`):

- **The jump code.** Unless the fighter is in `PL_DAMAGE`, `pl_frame_jump` runs (`pl_hyper_stop_ck`, `pl_frame_jump`, `src/pl_sub.c`). It does
  nothing unless the frame's `cg_prm` has its top bit (0x80). Then it steps the animation with `pl_char_move`, as a
  free frame would. If that moved the animation to a frame with another `cg_prm`, the low bits pick where it goes
  instead: with 0x40 clear, `cg_prm & 15` sends it back to the frame `( cg_prm & 15 ) - 1` frames before the one that
  carried the code (0x81 plays that frame again), and 0 lets it go on. With 0x40 set it skips forward
  `( cg_prm & 0x3f ) * 4` bytes. So an attack whose frames carry 0x80 keeps recovering through the hit stop, and the
  hit stop does not delay those frames. A routine that uses `cg_prm` as its own signal and clears it after `pl_char_move` takes
  the bit away. Captain Commando's standing heavy punch does this (`punch_move`, `src/s_pl38.c`).
- **The shake.** `dm_ko_shake` moves a fighter in `PL_DAMAGE` one dot to and fro, by the bits of 0xCCCCCCCC picked by
  `hit_stop` (`src/pl_dmg.c`). Its comment speaks of a KO, but it shakes every struck fighter.
- **The walls.** The hit stop jumps to the label `wall`, so `pl_wall_ck` and `pl_wall_wide_ck` still run.

The hyper combo freeze uses the same `pl_frame_jump` for the side that caused it (see "Slow motion and the hyper combo
freeze").

### Deciding what to do

When a fighter is standing free, its action asks a fixed list of questions, and the first one that says yes wins. For
standing, in order: a super jump, a dash, the down-forward attack, a normal attack, a guard, a turn, a jump, a crouch, a
walk. Two of the rules behind them:

- **Guard.** `pl_guard_req_ck` starts a guard only when the stick is held away from the opponent *and* the opponent has
  an attack out. Holding back with nothing coming is just walking back. An attack is out while the row that a fighter
  or shot of the other side is on carries `ATK` (`em_atck_out_ck`, `src/pl_act.c`), so an attack whose startup rows
  lack it gives no warning. Throws lack it on purpose: a fighter in guard cannot be caught (`catch_ck`, `src/hit.c`).
  In the air `pl_air_guard_req_ck` asks the same,
  plus `jump_guard_ck` (`src/pl_act.c`), which now always says yes: the original refused an air guard after the
  jump's air attack or air special, and once per jump (`air_guard_cnt`, gone since `cbfa5ad6`).
  "Away" is by position, not by facing. In the air the same x counts as the right side, for the start and for the hold
  (`pl_guard_dir_ck`).
- **Normal attacks.** `pl_nml_atck_ck` takes the button, then gives the throw the first chance: if the character's throw
  check finds someone in reach, the button becomes a throw.
- **Super Hop.** Holding down (`1`, `2` or `3`, checked via `KEY_DOWN` in `pl_sw_new`) for `HOP_HOLD_FRAMES` (5) frames
  in a row (`PLAYER_WORK.hop_down_cnt`, counted every frame in `pl_hop_cool_ck`, so a quarter circle or a tap never
  counts) while rising in a super jump
  (`sjump_flag != 0` and `spd.y > 0`) calls `pl_hop_ck` (`src/pl_sub.c`) to ease `spd.y` down to zero over
  `hop_stop_tbl[pl_type]` frames (5 for everyone today; each frame `spd.y` is multiplied by (n-1)/n with n counting down,
  and the table is held to 1..`HOP_STOP_MAX` (63), since `hop_stop_cnt` also holds `HOP_LOCK` and `HOP_PENDING`) after
  passing `hop_min_rise_tbl[pl_type]` (1/256 dot above the ground, 7168 = 28 dots = the 60.0 units it used to be
  everywhere), both in `src/chrmove.c`, tracked in `PLAYER_WORK.hop_stop_cnt`. A hop steers with its own tables:
  `hop_ctrl_tbl`, `hop_limit_tbl` and `hop_limit_up_tbl` (`src/chrmove.c`, laid out like `sjump_ctrl_tbl`,
  `sjump_limit_tbl` and `sjump_limit_up_tbl`, and each a copy of its twin today). They apply from the frame the stop
  starts (`pl_hop_ck` sets `PLAYER_WORK.hop_active` where it arms `hop_cool_cnt`) until the fighter lands, is hit or
  thrown, or starts a new rise. `pl_hop_steer_ck` (`src/pl_sub.c`) checks `sjump_flag && hop_cool_cnt == 0xFF && hop_active`.
  `pl_sjump_ctrl` (steering) and `pl_jump_move` (speed limits) pick the hop's tables when the check passes. Hits,
  throws, new jumps, and air or tag-out recovery clear `hop_active`. An air jump after a hop uses the super jump's
  tables. Landing and tag-in end the cooldown's airborne wait. Below `hop_min_rise_tbl`, the jump still uses the
  super jump tables. The take-off (`sjump_spd_tbl`), vertical fall (`sjump_fall_tbl`), and air jump take-off
  (`air_jump_spd_tbl`) use their existing tables. `pl_hop_ck` hooks
  at the top of `pl_sjump_ctrl` (so it runs before the early returns and during air attacks and air jumps) and in
  `act_jump_air` (`src/pl_main.c`) for wall jumps that kept `sjump_flag`. Normal jumps (`sjump_flag == 0`), the
  computer (`cpu_flag`), and Felicia's custom wall jump (`TBL_TJUMP`) are excluded, and `hop_stop_cnt` resets when a
  new jump, wall jump, air recovery, hit, landing or tag-in starts. A hop that begins its stop also starts a
  cooldown, `PLAYER_WORK.hop_cool_cnt`: `pl_hop_cool_ck` (called every frame from `pl_move_fight`) holds `0xFF` until
  the fighter's first frame on the ground, then counts `HOP_COOL_FRAMES` (120, 2 s) down whether or not the fighter
  stays grounded. `pl_hop_ck` ignores a new down press until it reaches 0 (a stop already under way finishes). A
  tag-in and a new round clear it. A hit the fighter lands in a super jump locks the hop out: `pl_damage`
  (`src/pl_dmg.c`), after the guard branch, so a guarded hit doesn't, calls `pl_hop_lock_set` on `dm_at_w` (the
  attacker, or the owner of its shot), which sets `hop_stop_cnt` to `HOP_LOCK` (0x40) unless a press has already
  been counted, and `pl_hop_ck` returns at once while it is set. The lock goes with `hop_stop_cnt`'s resets (an air
  jump or wall jump, a hit taken, a tag-in) and on the fighter's first frame on the ground. A launcher doesn't lock it:
  it hits from the ground, before `sjump_flag` is set. `MVC2_HOP_TRACE` also logs `down`, `hit` (the fighter's
  `hit_flag`), `dx` and `ey` (the opponent's distance and height) for these tests.
  Super Hop can be turned off per character: `hop_on_tbl[pl_type]` (`src/chrmove.c`, 1 for everyone today) is checked
  first in `pl_hop_ck`, and a 0 returns before any state changes, so that character's super jump with down held stays
  a plain super jump (no stop, no cooldown, no `hop_active`, so the super jump's steering). The move editor's
  Character tab sets it (the `hop_on` field of `tools/c/lib/char_props.c`, "Allowed (1) or off (0)").
- **Dash momentum (mod).** A forward dash (`N_DASH`) cancelled by pulling down (`pl_crouch_now_ck` in `act_dash`,
  `src/pl_main.c`) goes into the crouch as before, with the same frames and the same actions open. What changes is the
  speed. The crouch's set-up, `act_crouch` in `src/pl_act.c`, calls `pl_dash_slide_set`, which reads the stick on the
  frame of the cancel:
  - `2` or `3`: the dash's horizontal speed at that moment (`spd.x`) carries on and slows evenly to a stop in 20
    frames, whatever the character (`DASH_SLIDE_FRAMES` in `src/pl_act.c`; the user chose 20 frames on 2026-12-04). `PLAYER_WORK.dash_slide` marks the
    slide. It goes on through the crouch, the crouching pose and the stand-up (`pl_dash_slide_move`). A dash started
    out of it carries it on through that dash's start-up, in `dash_slide_spd` and `dash_slide_acc`, until the dash's
    own speed is set. So dash, `2`, dash, `2`, ... keeps moving forward every frame.
  - `1`: the fighter stops at once.
  - The slide ends when its speed reaches 0, or when the fighter goes into any act other than a crouch,
    a stand-up or a dash (`pl_act_set`).

  Each character has its own dash routine (`plXX_dash`, slot `TBL_DASH`). The carry reads only `spd.x`, so it works
  for every dash that moves by speed. Blackheart's dash moves in steps the animation gives (`step_move`,
  `src/s_pl35.c`) with `spd.x` at 0, so his `2` still stops him where he is. Back dashes (`N_BACK_DASH`) are unchanged:
  their crouch keeps the ordinary brake, `pl_brake_set`.

**Chains and the missing medium buttons.** A light button gives a light attack. Each normal attack sets a small table,
`chain_tbl`, that says what each button gives *next* if it's pressed once this attack has connected. These are Ryu's:

```c
static Sint8 lp_tbl[4] = {  1,  2,  1,  2 } ;	/* after a light punch: lights give the medium, heavies the heavy */
static Sint8 mp_tbl[4] = { -1,  2, -1,  2 } ;	/* after a medium: only the heavies */
static Sint8 hp_tbl[4] = { -1, -1, -1, -1 } ;	/* after a heavy: nothing */
```

So a medium attack is a second press of a light button during a light attack that connected. That one table is both the
chain combo system and the answer to having four attack buttons for six strengths.

The table's elements are signed eight-bit values (`Sint8`), so `0xff` represents -1, not attack 255. Several
characters select their chain table through an array of pointers to individual four-element tables. The pointer
identifies the current attack's legal continuations, and can change as the attack progresses. A target combo therefore
depends on the actual contact, frame's cancel flags, current attack number, table and next input at the time of the
cancel. The total duration of a target combo cannot be obtained by adding the complete durations of its component
normals: a successful cancel interrupts the preceding attack before its ordinary recovery ends.

Chains can be turned off per character (mod). `pl_chain_on` (`src/pl_com.c`) is 1 unless `chain_off_rules[]`
(rows in `src/rules/chain_off_rules.h`, between `CHAIN_RULES_BEGIN` and `CHAIN_RULES_END`: `{ pl_type }` rows) names the character. With chains off,
`pl_nml_atck_ck` and `rbeat_level` (`src/pl_act.c`) never read the character's `chain_tbl`: no chain in the air, no
chain on the ground when its reverse beat is off, and no chain-table strength (that string's own light-or-medium choice
still works) and no chain step (`chain_step`) in a reverse-beat string. Normal-cancel rules and reverse beat are not
affected; a target combo that only `chain_tbl` gave is lost. The table ships empty. The move editor's Gauge, Cancels &
Other tab has a **Chains** switch per character: off writes the row, on removes it, and a save rewrites only that region
of `src/pl_com.c`, keeping its line ends.

**Per-move normal cancel rules (mod).** `pl_nml_atck_ck` (`src/pl_act.c`) is the one place a normal cancels into
another normal; the attack routines call it each frame (`act_nml_atck` in `pl_main.c`). It runs only while the fighter
is in `N_NML_ATCK`, has hit or been blocked (`hit_flag`), and the current animation frame does not carry `CG_ATCK_NG`.
That frame flag lives in the move's `CG_FRAME` rows (`data/char_XX.c`), so a move whose every frame has it, like Ryu's
`6HP` (`0xb5`, `0xa5`, `0x60`), can never cancel, with a rule or a chain, until the flag is cleared in the move editor.

Below the gate the move can be listed in the rule table `nml_cancel_rules[]` of `src/pl_com.c`, whose rows are in
`src/rules/nml_cancel_rules.h` (included between the table's braces), between `NML_CANCEL_RULES_BEGIN` and
`NML_CANCEL_RULES_END` (tool-owned: the C move editor rewrites that file through `tools/c/lib/nml_cancels.c`). A row is
`{ pl_type, src, tgt, dirs }`:

- `src` is the `atck_no` the fighter is in *when the button is pressed*. A multi-hit move changes it at its later hits
  (`6HP` is `0x12`, then `0x13`), so the rule needs a row for each.
- `tgt` is `NML_TGT( stance, button kind, strength )`, which equals the shared `atck_no` of the plain normal
  (`0x00..0x11`: stand, crouch, jump; each LP, MP, HP, LK, MK, HK). A command normal is reached through its plain one:
  `6HP` is the stand `HP` target pressed with forward.
- `dirs` is a set of stick classes the press may carry: `NML_DIR_N`, `F`, `B`, and `U`, `D` in the air only.

A source with at least one row is a **whitelist**: its `chain_tbl` is ignored and only the listed targets cancel. A
source with no row keeps its vanilla chain. The table ships empty, so nothing changes until a rule is saved.
`pl_nml_rule_level` picks the strength the button gives: a heavy button gives `H` only, and a light button gives `M`
when a rule allows `M` and `L` otherwise (so a source that allows both `L` and `M` on one button never reaches `L`; the
editor warns). The chain table has the same shape: the medium comes from a second light press, never from a fresh one.

The other direction is a **from limit**: `nml_from_rules[]` (rows in `src/rules/nml_from_rules.h`, between `NML_FROM_RULES_BEGIN` and `NML_FROM_RULES_END`,
also tool-owned) has rows `{ pl_type, tgt, dirs, src }`. A target (`tgt` and a stick class in `dirs`, a command normal
being its plain `NML_TGT` with the classes that give it, as above) with at least one row can be cancelled into only from
a listed source (`src`, an `atck_no`). `pl_nml_atck_ck` asks `pl_nml_from_ck` once the cancel's strength is chosen, on
every cancel path (chain table, reverse beat and the rules above), and refuses the press otherwise (a chain step,
below, is no target and is never limited); a start from neutral is never limited. With `MVC2_RBEAT_TRACE=1` a refused
press logs `RBEAT ... refuse ... why=from`. The table ships empty. The move editor's Gauge, Cancels & Other tab lists
the from limits of the selected normal (the normal whose records hold the selected hit's `atck_no`); **Add From** writes
a row for each record of the source picked in the box beside it, **Remove From** drops them, and a save rewrites only
that region, keeping the file's line ends.

Jump, special and hyper cancel overrides in `cancel_rules[]` are shared across a special's versions by default, and
the C Move Editor's **Separate per strength** option lets the host port apply them to individual versions. The table is
declared in `src/pl_com.c`, but its rows are in a file of their own, `src/rules/cancel_rules.h`, which the declaration
includes between the braces (`#include "rules/cancel_rules.h"`): the compiler sees the same tokens as before. The editor's
save rewrites only the region between `CANCEL_RULES_BEGIN` and `CANCEL_RULES_END` of that file
(`c_data_save_cancel_rules`), with the line ends the file already has, so every byte outside that region stays as it was
and `src/pl_com.c` is not touched.

**The string guard.** Every normal that starts or continues a string (a plain start, a chain, a rule; not a chain step,
below) sets a bit in `PLAYER_WORK.nml_used[4]` (offset `0x560`). The bit is the id `((stance * 2 + pk) * 3 + lv) * 5 + dircls`, 0..89, where
`dircls` is 0 neutral, 1 forward, 2 back, 3 up, 4 down (up and down in the air only), so `6HP` and `5HP` are different
bits. A rule target that is already in the mask is refused, which stops `A -> B -> A` loops. `act_st_set` clears the
mask whenever the fighter is not staying in `N_NML_ATCK` (any other action, including a special or a jump), which is the
single reset point. Ordinary chains are not checked against the mask, except ground strings under reverse beat (below), which is every
character's unless a row turns it off. A chain step (below) is not checked either. Akuma's
`fwd_hk_cancel_used` is a related one-off that lasts a whole combo: `pl_nml_atck_ck` and `pl_cmd_atck_ck` set it only
inside a counted combo (`combo_cnt` is not 0, the same gate `pl_nml_atck_ck` refuses the cancel by), and `combo_reset`
clears it on the three fighters of the side that made the combo, while the mask lasts one string. A press refused by
a from limit (`nml_from_rules[]`, above) starts nothing, so it marks nothing; with a character's chains off (`chain_off_rules[]`), its air strings come only from the
normal-cancel rules.

**Reverse beat (mod, every character).** Every character may cancel any of its ground normals into any other not yet in
the string, heavier into lighter too, and any of its air normals into any other air normal not yet in the string, in
every kind of jump (normal jump, super jump, flight, air dash). `pl_rbeat_pct` (`src/pl_com.c`) gives the character's damage percent:
the percent its original chain gives (`RBEAT_DEFAULT_PCT`, 80, for a ground chain of all six normals in
`rbeat_chain_len[]` (its rows are in `src/rules/rbeat_chain_len.h`), less `RBEAT_CHAIN_STEP_PCT`, 5, for each normal short of six: 75 for five, 65 for light > medium
> heavy, 60 for light into medium or heavy only; an air string reads its own jump's chain, the normal jump's or the
super jump's as `sjump_flag` says, the second and third numbers of the character's row; Silver Samurai with the
lightning element on, `elem` 1, reads the super jump's chain everywhere, as his own code chains through those tables) unless `rbeat_rules[]` (rows in `src/rules/rbeat_rules.h`, between `REVERSE_BEAT_BEGIN` and `REVERSE_BEAT_END`:
`{ pl_type, pct }`) has a row for it, which overrides it: 1 to 100, or 0 to turn reverse beat off for that character
(its strings are then the game's chains, on the ground and in the air). The table is empty: per-character tuning
waits for the open beta. In `pl_nml_atck_ck`, a source with no normal-cancel rule takes this path instead of its
`chain_tbl`, a chain step apart (below). The gate before it, `hit_flag` and no `CG_ATCK_NG`, is the same, so it works on
hit or block at the usual chain timing; a character with no `chain_tbl` gets these strings too. The source is a ground normal on the ground or
a jump attack (`atck_type` 1 or 2) still in `STANCE_AIR` (`air_src`); an air normal that lands inside its own move
(Zangief's `j.8MP`) keeps its `chain_tbl`, so no ground normal follows it in a reverse-beat string. `rbeat_level` (`src/pl_act.c`)
picks the strength of a press that is no chain step:

- a heavy button gives the heavy;
- a light button gives what `chain_tbl` gives when it gives anything and the character's chains are on
  (`pl_chain_on`), so every chain of the game is kept; otherwise the
  medium if a light of that kind (punch or kick, any direction; on the ground in either stance, in the air an air one)
  is in `nml_used`, else the light; if that one is used, the other of the two;
- the press is refused when the normal it gives is already in `nml_used`.

Which button a press is: `pl_nml_atck_ck` reads the new presses (`pl_now_lvbt`) and, during a normal, the presses
held from its hit stop (`pl_stop_now`: `pl_main` adds every button newly pressed while `hit_stop` runs, and in a normal only
`nml_atck_set` clears it, when the next normal starts). Of the buttons down, a chain step comes first; else the
last in LP, LK, HP, HK order is tried. On trial (bead `ntd`): with `RBEAT_DROP_USED` (`src/pl_act.c`) at 1, a button
refused as `used` in a reverse-beat string, ground or air, is dropped from `pl_stop_now` and the next button down (HK, then HP, LK, LP)
is tried, so a held press of a used normal no longer refuses the cancel on every frame until the normal ends:
`j.HP`, then HP and LP pressed in its hit stop, gives `j.LP`. Setting `RBEAT_DROP_USED` to 0 turns it off: the
first used press refuses the cancel, as before. Chains and normal-cancel rules are not affected.

**Chain steps.** A chain table's level above 2 is a step of a chain of the character's own. Only Hayato has them: his
Plasma Combos, levels 3 to 12 (`ex_tbl_02` to `ex_tbl_0e`, `src/s_pl12.c`), which start at `4LP` and `4HP`. In a
reverse-beat string `chain_step` (`src/pl_act.c`) looks at them before `rbeat_level`: of the buttons down, the first in
HK, HP, LK, LP order that gives a step gives it. A step is no reverse beat, so it sets no `rb_pen`, even from a heavy to
a light; a cancel out of it compares with its button's strength. It sets no bit in `nml_used`, whose ids stop at level 2,
and cannot repeat in a string: its start is a command normal, used once a string, and the tables never lead back.

**Leaving a chain.** A step puts `RB_STEP` (0x80) into `rb_no`. When the next act is an attack other than the next step (a
normal of level 0 to 2, a special, a hyper, the down-forward attack), `pl_chain_leave_ck` (`src/pl_act.c`, called by
`pl_mod_move_start`) sets `full_hits` (`PLAYER_WORK` 0x581) on the fighter in the combo: who left, and three hits.
`dm_calc` then leaves the combo's scaling and `rb_pen` out of that fighter's next three hits (`pl_full_hit_ck`). It
happens once a combo; `combo_reset` clears it with `rb_pen`. PDS is not touched.

After the normal starts, `rbeat_mark` marks a plain normal used in every stick class (the three ground ones, or all
five in the air), so forward or back does not make `5LP` a new normal, nor up or down `j.LP`, except a class in which
the character has a command normal of its own: `rbeat_cmd_nmls[]` (`pl_rbeat_cmd_ck`, `src/pl_com.c`; its rows are in `src/rules/rbeat_cmd_nmls.h`) lists them, and
a command normal marks the bits of every input that gives the same move: `pl_rbeat_cmd_key` gives each listed input a
number, its row's or, when the row has a non-zero `grp`, its group's, and `rbeat_mark` marks every input, ground or
air, with the same number. On the ground a normal is plain when its `atck_no` equals its `NML_TGT`; in the air many
plain normals have numbers of their own (Ryu's `j.MP`), so there it is plain when it is not a command normal
(`rb_cmd` 0). So B.B. Hood's `6HP` and `4HP` (one row, `pl1f_at_fwd_hp`) are one use. Strider's `3HK` (`pl05_at_dfwd_hk`, his slide, the forward class of crouching HK) may follow
his `2HK` and `2HK` may follow `3HK`, while neither can be used twice. The table lists every character's command
normals, 97 rows, Abyss left out. 37 ground rows over 22 characters: a row is the input (stance, button, strength) and the stick classes
in which the character's `atck_set` (`stand_punch`, `crouch_kick`, `nml_atck`... in `src/s_plXX.c`) gives a move of its
own from `atck_lever`. Inputs that keep the plain normal's `atck_no` are not listed (Anakaris's `HK` forward or back
slides the same kick, Omega Red's `2HK` only aims its shot, Rogue's `6HP` with Juggernaut's power only changes the
animation, B.B. Hood's `1LK` and `1MK` are her `2LK` and `2MK`: only her `1HK` gives `0x14` and a shot), nor are B.B.
Hood's dash attacks. `3HK` in a string goes through the normal path (`crouch_kick` picks the
slide from `atck_lever`); the down-forward command attack of `cmd_atck_sw_tbl` (`N_CMD_ATCK`, Strider's `3HP` launcher)
starts only from neutral, so it is not one. 60 air rows over 26 characters (`NML_AIR` stance, read from
`jump_punch`, `jump_kick` or `jump_atck`) carry `atck`, the `atck_no` the command normal has, such as Ryu's `j.8HK`
(`ATCK_JUMP_HK`), Cyclops's `j.2MP` to `j.2HK`, War Machine's and Iron Man's up and down `HP` and `HK`, Anakaris's
`j.2K` and `j.6K` (one `grp` each, any kick). In the air `nml_dir_cls` reads up and down before forward and back,
since most air command normals test `KEY_UP` or `KEY_DOWN` alone, so `j.3HK` is the down class. A button that tests
forward first has `NML_DIR_UF` or `NML_DIR_DF` on its forward row, and `nml_dir_cls` (which takes the button) counts
that diagonal as forward (`pl_rbeat_fwd_first`): Zangief's and Colossus's `j.9HP` and `j.3HP` give their `j.6HP`,
Chun-Li's `j.9HK` her `j.6HK` (her `j.3HK` is her `j.2HK`, which she tests first). So each is one use with its
forward input, after its button's plain normal and the other way round. Not listed: air
inputs that change only the picture (Guile's and Storm's up or down normals), Rogue's `j.2HK` (it keeps the plain
number), Dhalsim's far air normals (they hang on the distance) and Captain America's shield moves (they hang on his
state).

A command normal ignores its own `CG_ATCK_NG` in a reverse-beat string: as each normal starts, `pl_nml_atck_ck` sets
`rb_cmd` (`PLAYER_WORK` 0x57d) when the input is a listed one and it gave a move of its own (`atck_no` is not the plain
normal's: Hayato's `4HP` after a light or medium is his plain `5HP`, and its `rb_cmd` is 0). In the air the
`atck_no` names it (`pl_rbeat_cmd_atck_key`): an air row whose `atck` equals the move's, so a dive pressed too low,
which gives the plain normal, is not one. While `rb_cmd` is set,
the gate before the reverse-beat path asks only for `hit_flag` (hit or block), so Strider's `2HK > 3HK > 5LP` works:
the slide carries `CG_ATCK_NG` for its whole length. Plain normals keep their `CG_ATCK_NG`. `act_st_set` clears
`rb_cmd` with `nml_used` when the string ends. `rb_no` (0x57e) keeps the strength the normal started with (a chain step's
is its button's, 0 or 2, with `RB_STEP`), which the reverse-beat path compares instead of `nml_no`, since Guile's `4LK` and `4HK`
rewrite `nml_no` (0x61, 0x60).

A ground command normal that has left the ground may be cancelled into an air normal. `rbeat_air_ck` is 1 while the
normal under way is not a jump attack (`atck_type` not 1 or 2), has `rb_cmd`, and the fighter is in `STANCE_AIR` or
above `ground_y`. Guile's `4HK` (`lever_hk`) puts
him in `STANCE_AIR` with no vertical speed: he stays at ground height and moves back, and the hop is only in the
pictures. His `4LK` (`lever_lk`) rises and falls with gravity but stays in `STANCE_STAND`, and it hits before it rises.
While `rbeat_air_ck` holds, the reverse-beat path runs in the air too: `nml_stance_pred` and `nml_dir_cls` read the
press as an air input, `rbeat_level` gives the light for a light button (the medium once that is used), and a used air
normal is refused. When the press is taken, `pl_air_set` makes the hop a jump (fresh jump attacks and counts), so
`atck_type_set` starts a jump attack, which carries on the hop's speed and lands through `pl_land_ck`. The cancel needs
the same `hit_flag`. It is a reverse beat when the air normal is lighter than the hop kick's `rb_no` on hit: `4HK > j.LK`
takes the 80%. The air normal is a jump attack, so its own cancels are air reverse beat (below), and no ground
normal can follow while he is in the air. Out of `4HK` the air normal plays at ground height, then lands.

Air strings: a jump attack's cancels take the same path, with every rule above read in the air (`STANCE_AIR` bits of
`nml_used`). The jump attack count is left as it is: in a normal jump `jump_atck_ck` needs a punch and a kick left
in `jump_atk_cnt` and each jump attack takes one, but every cancel refills it (`JATK_ONE`), so it limits only starting
a string in a normal jump, and `nml_used` limits repeats inside one; super jump and flight are not counted. Two
rules keep the count full: a flier's unfly (`pl_unfly_main`, `src/pl_unfly.c`) and Morrigan's Shell Pierce, from its
contact to her landing (`pierce_free`, `pl03_main`, `src/s_pl03.c`). An air recovery gives one of each
(`act_air_recover`, `src/pl_act.c`); the original gave 15.
Every character (Abyss left out) has air chains in both jump tables (`j_*_tbl`, `sj_*_tbl`), so no jump that had none
gets one. `act_st_set` clears the air marks with the ground ones when the string ends, landing included. A cancel
into a lower strength than the normal it cancels (`rb_no`) on hit (not guarded) is a reverse beat: it sets
`rb_pen` (`PLAYER_WORK` 0x57c) on `target_w`, the fighter taking the combo, to `pct`, if that fighter has taken a hit of
the combo (`dm_hit_cnt`). `dm_calc` multiplies the damage by `rb_pen / 100` after every other rate (at least 1) while
`dm_hit_cnt` is non-zero, so partners' and shots' hits in the same combo are scaled too. `combo_reset` clears `rb_pen`
with `dm_hit_cnt` when the fighter is free again. `MVC2_RBEAT_TRACE=1` logs every normal
started (`RBEAT ... start`, with the strength it cancelled from and the penalty) and every hit's damage before and
after the penalty (`RBEAT ... hit`), and every press a reverse-beat string refused, with why: `no_cancel`
(`CG_ATCK_NG`, never for a command normal with `rb_cmd`), `no_hit` (the normal has not hit or been blocked yet) or `used` (`RBEAT ... refuse ... why=`), and,
on any cancel path, `from` (a from limit of the target, `nml_from_rules[]`); `keys=` is the refused press's buttons
(`KEY_` bits; all of them for `no_cancel` and `no_hit`, the one tried for `used` and `from`) and `held=` the hit
stop's held buttons (`pl_stop_now`) before any drop. The move
editor's Gauge, Cancels & Other tab shows, per character, whether it uses the default or an override, and edits the
override row (Use Default, Reverse Beat, Damage after one): an edit writes the row, Use Default removes it, and a save
rewrites only the marked region of `src/pl_com.c`, keeping its line ends.

### One module per character

A character's code is one file, `src/s_plXX.c`, where XX is its number in hex (`s_pl00.c` is Ryu). Its fireballs and
other effects are in `shlXX_YY.c` and `plsXX_YY.c`, and its constants in `include/plXX_def.h`.

The shared code never calls a character's routine by name. Each module has a table of 28 routines in a fixed order, and
`plXX_tbl_set` copies it into the fighter's `pl_tbl` when the fighter is set up. From then on the shared code calls
*slots*:

| Slot | Ryu's routine | Called |
|---|---|---|
| 0 | `pl00_main` | every frame |
| 1 | `pl00_com_ck` | every frame: the command check |
| 2, 3 | `pl00_atck_set`, `pl00_atck` | when a normal attack starts, and each frame of it |
| 8 | `pl00_sp_atck` | each frame of a special move or hyper combo |
| 9 to 12 | `pl00_catch_ck` and three more | throws: the reach check, the start, the throw, the hold |
| 13 | `pl00_delay_ck` | during a partner's hyper combo, to see whether one of its own has been entered |
| 16, 17 | `pl00_sp_unison`, `pl00_sp_gattai` | the team hyper combo |
| 18, 19 | `pl00_sp_assist`, `pl00_sp_zero` | when called in as an assist, or as a variable counter |

The last few slots are spare, and a handful of characters use one for something only they have. Each fighter also has
`tlocal`, a small block of its own whose layout the module decides. Ryu's is `PL00_LOCAL_W`, and one of its fields,
`shot_flag`, comes up later. All 59 modules have the same skeleton, and most of their length is special moves.

### Teams

A side's three fighters all exist for the whole fight. `team_no` says where each one stands (0 on point, 1 and 2
behind), and `be_flag` says whether it's on screen. Vital (the game's word for health) is 200 for everyone (`VITAL_MAX`, `include/pl_work.h`; the original game's 144 until 2026-12-14), in
`vital_new`. Characters differ in how much damage they take from a hit, not in how much vital they have.

A fighter never switches itself out. It writes a request number into `change_req`, and after all six fighters have
moved, `team_change_ck` (`src/pl_team.c`) carries out the requests:

- **Tag.** Light punch and light kick together call the first partner, the two heavies the second (`pl_change_ck`). The
  point fighter plays its hand-over animation for 16 frames, then the partner jumps in from off the edge of the screen
  and takes `team_no = 0`.
- **Assist.** Tap an assist button: press it and let go within 16 frames (`pl_assist_ck`). The partner jumps in, lands
  and runs slot 18, the move its assist type picks. It can't be called while it is still recovering from its last visit
  (`vital_red_wait`). The point fighter can call an assist during a ground or air throw for a quarter of a gauge level
  (36 points). Up or Down + Assist adds another 36 points for the extra assist, and unfly
  another 36 while the caller has it on (`UNFLY_ASSIST_COST`, `include/pl_unfly.h`). A fighter being thrown cannot call.
  Once the thrower can active tag again, pressing the assist button while the partner is still on screen can tag it in
  for 72 points under the usual active-tag rules. The landing is in `act_change_assist_move` (`src/pl_main.c`):
  the partner falls by its own speeds, and when it reaches the ground it stands (`Char_Stand` 0). If the point fighter
  is being thrown or hit by then (`routine_1` at `PL_CAUGHT` or above), the partner only stands and never attacks.
  The entrance starts with `pl_assist_in_set`, `Char_Jump` 1 and `stun_cnt = 80` (`src/pl_main.c`,
  `act_change_assist_init`). `pl_assist_in_set` (`src/pl_act.c`) lands the partner a table distance from the point
  (`change_in_ofs_tbl`, `src/chrdef.c`, by `pl_personal`), except Shuma-Gorath's gamma assist, which lands on the
  wall behind the point. On landing the routine zeroes both speed and acceleration in X and Y before invoking
  the character's assist slot. The attack itself is only one part of the visit. In `act_change_assist_end`, the
  partner stands on the ground in `Char_Change` 4 with `timer0 = 40`, or 120 after an active tag and 240 after a Delayed Assist Tag (`pl_active_tag_out_frames`, `src/pl_tag.c`);
  the latter branch also clears `catch_ng_timer` and sets `dm_flag = -128`. Subsequent calls step the animation;
  when `--timer0 < 0`, the routine requests the next change stage (`change_type = 2`). Neither wait is part of
  the attack's own animation duration.
- **Snapback.** Down, down-forward, forward and an assist button, for one gauge level (`pl_snapback_ck`). If it hits,
  the fighter it struck is sent off the screen and the partner the button chose comes in instead.
  The button is kept in `snap_no` (1 or 2), which `dm_snap` (`src/pl_dmg.c`) reads when the hit lands; `atck_level` is
  1 with either button.
- **Counter tag** (the mod's). While the human point fighter is being hit (`routine_1` at `PL_DAMAGE`, alive): back
  with light punch and light kick brings the first partner, back with the two heavies the second (forward must not be
  held; down-back enters on the ground, up-back at super-jump height, back alone at the incoming height). The check is
  `pl_counter_tag_ck` (`src/pl_tag.c`) and `change_counter_tag` (`src/pl_tag.c`) carries it out after all fighters
  have moved, checking again before it takes the gauge: 144 points in the first 600 frames of the opening round, 360
  after. It is refused while the opponent's point flies off the screen or is in a hyper combo's stop, while a request
  is pending, for 180 frames after the last counter tag's partner has control, when that partner has used its counter
  tag this match (training: only with the limit option on), and on a computer player. A fighter that is thrown or held
  by a capture is in `PL_CAUGHT`, not `PL_DAMAGE`, through the hold and through the float or fall after the release
  until it recovers, and cannot leave, with one exception: Magneto's Hyper Grav. While its magnets hold the fighter
  (`shl2c_03_held_ck`, `src/shl2c_03.c`: from the catch until the release, the hold and the drag) its side may
  counter-tag, paying as usual. The partner comes in as from any counter tag and is the point from then on (Magneto's
  `target_w` turns to it); the magnets keep their own victim (`catch_w`), which stays caught and is dragged toward
  Magneto until the release, floats down, and once back in `PL_NORM` leaves as any tagged-out point does
  (`team_end_ck`). The frame between a magnet's hit and its catch counts too: the magnet runs after the team changes,
  so a counter tag can carry the fighter out before the magnet takes it. The magnet remembers which point it was after
  on the frame of the hit (`work3`) and still takes that fighter (`shl2c_03_catch_ck`), so the magnets never vanish.
  The float or fall after the release is still `PL_CAUGHT` and allows no counter tag. A hit on a fighter after it
  recovers is an ordinary hit, and a counter tag out of it is allowed. The counter tag's freeze (`pl_counter_tag_frame`,
  `src/pl_tag.c`) stops every fighter and the camera (`pl_tag_freeze_ck`, `src/pl_tag.c`, read by `all_work_move`,
  `src/all_move.c`), inverts the screen's colours (`pl_counter_tag_invert_ck`, read by `game_disp`, `src/disp.c`) and shows
  the incoming fighter's own portrait (`pl_tag_portrait_show`, `src/pl_tag.c`): the first picture of its picture file, the
  one `pl_pic_set` (`src/pl_pic_ef.c`) slides in beside a hyper combo's flash, sent into the same texture by `pl_pic_send`
  (`src/sel_sub.c`) and drawn by a work of list 11 that runs and is drawn during the freeze. On the desktop port what these
  models show is the fighter's shouting drawing in the colours he wears, not that texture: as the work is drawn,
  `painting_named` (`ports/port/game/disp_host.c`) finds the fighter from its `ef_w`, and `nl_painting_draw`
  (`ports/port/nl/nl_painting.c`) gives the model a texture of the port's own; while the colours are inverted
  `nl_painting_turned` gives it a negative, so that the picture alone comes out in its own colours. The team hyper's small
  pictures (`pl_pic_send2`, `src/sel_sub.c`) take the same way, and so do the versus screen's six (`painting_versus`, by
  the model: `st_demo_ef1_set`) and the life bars' faces (`painting_face`, by the bar's `master_w`), which show the
  fighter's calm painting. A variable counter has no picture in the game: the port alone draws the incoming fighter's
  while `game_stop` is set and he is in it (`counter_picture`, `ports/port/game/disp_host.c`), with no work and no write:
  `nl_painting_plain` leaves the model's light and fade colour out, so none is set, which the state would keep.
- **Super tag** (the mod's). An assist button pressed while the human point is in its hyper combo (`act_st` at `N_SUPER`)
  and that partner is off the screen: `pl_super_tag_ck` (`src/pl_tag.c`), called from `pl_wait_com_ck` (`src/pl_act.c`), or,
  for a press in the hyper combo's flash, where no fighter runs its command check, `pl_active_tag_flash_input`
  (`src/pl_tag.c`, called from `game_stop_ck`, `src/all_move.c`). The request waits for `pl_active_tag_apply`, which keeps it
  while the move's flash is still to come (`hyper_flash_coming_ck`: `hyper_flash_wait` counts from the move's start in
  `act_st_set` to `pl_hyper_start` or `hyper_stop_set`) and until it is over, because `pl_hyper_start` flashes and charges only
  for the point. An active tag pressed in a hyper combo or a snapback waits the same way. Then
  `change_super_tag` pays a bar, makes the partner the point as `change_active_tag` does and leaves the old point to finish
  its hyper combo and leave as a tagged-out point. Like an active tag, it opens the one Delayed Assist Tag return to the
  old point (`active_tag_return`, read by `active_tag_kind`, `src/pl_tag.c`). The partner enters through the counter tag's machinery
  (`tag_partner_enter`, `src/pl_tag.c`): `N_CHANGE` with `change_type` 12 and `counter_tag_left` frames to go, but in view at
  the edge, hittable and running, with a freeze of half the length and no colour inversion. A press in the first three displayed
  frames after a hyper combo's flash is a **Gold Tag**: `pl_gold_tag_set` opens the window (`gold_tag_left`) as `pl_hyper_flash` or a
  delayed hyper combo's `pl_hyper_start` runs, `gold_tag_count` counts it down from the first frame after it, and `gold_tag_ck` asks for
  a button that went down this frame, or in the three frames during a tag freeze, with no assist press since the move began (`gold_tag_lost`). It costs `GOLD_TAG_COST` and
  its spark is gold (`src/pl_tag.c`).
- **Variable counter.** While guarding: back, down-back, down and an assist button, for one gauge level
  (`pl_vcounter_ck`). The partner appears and runs slot 19.
  It is refused while that partner may not come in (`vital_red_wait`: after a snapback, a double assist call or an
  active tag); a dead partner's button asks for the other one.
- **Team hyper combo.** Both assist buttons together (`pl_v_combi_ck`). It takes as many partners as there are gauge
  levels, one level each, and each one runs slot 17.
- **Delayed hyper combo.** During a hyper combo, the next partner's slot 13 is asked whether the controls match one of
  its own hyper combos (`pl_delay_hyper_ck`). If so, the first fighter leaves and the partner comes in already doing
  it.

**Red vital.** Three quarters of every hit also comes off a second value, `vital_red`, so it stays above `vital_new`.
The gap is the red part of the bar. A fighter that's off screen gets a point of vital back about every 50 frames
(`vital_red_recover`), up to `vital_red`.

---

## Special moves, hyper combos and animation

### Commands

A special move's input is a short table. This is Ryu's Hadouken, from `src/s_pl00.c`:

```c
static Uint16 com_hadou[] = { 3, COM_GROUND, pl00_sp_hadou, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ;
```

Three stick steps; ground only; the move's number; then the three steps and the buttons that finish it. `com_nml_ck`
(`src/pl_com.c`) checks a table like this against the controls. It's a little state machine that keeps its place in a
`COM_WORK`. There's no input history anywhere:

- Step 0 waits for the stick to reach the first position.
- Each next position has to arrive before a timer runs out. The time allowed is picked at random for every step,
  between 12 and 17 frames (`com_time_tbl`). After the last position there are 15 frames for the button.
- The button test is `( pl_sw_new ^ pl_sw_old ) & buttons`: a button that *changed*. So letting go of a button
  finishes a move just like pressing it.

Each of a fighter's commands has its own `COM_WORK` (`com_w`, then `com_w0` to `com_w12`), so several motions can be
part-way done at once. Other readers handle other kinds of input: `com_tame_ck` for charge moves, `com_rot_ck` for full
turns of the stick, `com_renda_ck` for mashing.

**Charge moves.** In a charge command the first number is not a count of steps but the charge time. Guile's Sonic Boom
is `{ 40, COM_GROUND, pl02_sp_sonic, 0, KEY_BACK, KEY_FORWARD, KEY_PUNCH }` (`com_sonic`, `src/s_pl02.c`): hold back for 40
frames, then forward, then a punch. `com_tame_ck` (`src/pl_com.c`) works in steps:

- `com_tame_start` and `com_tame_hold` count `com[0]` frames with the direction `com[4]` held. Letting go starts the
  count again.
- `com_tame_release` waits for the direction to be let go. The fighter must still face the same way, unless the charge
  is up or down. Then `com_tame_lever` gives the direction `com[5]` 15 frames (plus the option's `COM_TIME_ADD` on the
  Dreamcast, `air_dash_y_tbl`, `src/pl_com.c`), and it is checked in the same frame as the release. Down-forward and
  up-forward count as forward. Forward and down-forward do not count while a button is held; up-forward does, because the
  jump it starts leaves little time for the button. An up or down charge reads only the
  up or down bit, so `[1]`, `[2]` or `[3]` then `7`, `8` or `9` are all the same command.
- `com_tame_sw` gives the button `com[6]` the same time again. When a diagonal was read and the stick rolls on to
  forward, the time starts over there.
- `[1]9` charges both ways at once. Where one button has a forward charge and an up charge, the up charge is read first
  and takes it once both charges are ready (`pl0d_com_ck`, `src/s_pl0d.c`; `pl1f_com_ck`, `src/s_pl1f.c`; `pl2d_com_ck`, `src/s_pl2d.c`;
  `pl37_com_ck`, `src/s_pl37.c`).

So the charge time is a number in the command, and it differs between moves: Cyclops's Running Neckbreaker needs 50
frames and his Rapid Punches 60 (`com_neckbreaker`, `src/s_pl06.c`).

**One command, two moves.** A move done on the ground and in the air is often one routine with two branches on
`routine_2`. The command check can set the branch: Morrigan's `soul_ck` sets `routine_2 = 0` and `jsoul_ck` sets
`routine_2 = 1`, and `sp_soul` calls `sp_soul_jmp[routine_2]` (`soul_ck`, `jsoul_ck`, `src/s_pl03.c`,
`sp_soul`, `src/s_pl03.c`). Or the routine sets it from the stance, as Doctor Doom's Plasma Beam does
(`sp_plasma`, `src/s_pl0f.c`).

When the motion and button are in, `com_ok` asks whether the move may start now. `COM_GROUND` and `COM_AIR` are checked
against the fighter's stance, and `sp_ok_ck` refuses during guard stun, during another special, and while being thrown
or hit. If all is well, `com_sw_set` notes which button it was: `atck_level` is 0 for a light button and 1 for a heavy
one.

A character's own tests (the gauge, a shot still out, the jump's one air special) come before anything is written, so a
refused command changes nothing in the move or the jump under way. Only the command itself is over: it has to be entered
again. The commands after it in the routine are still read on that tick, so Cable's Hyper Viper Beam without gauge gives
his Viper Beam (`hviper_ck`, `viper_ck`, `src/s_pl17.c`).

The order of the checks in a character's command routine is the priority of its moves. Ryu's `pl00_com_ck` checks the
team moves first, then his hyper combos, then the Shoryuken, the Hadouken and the rest, and the first one that says yes
ends the check.

### Hyper combos

A hyper combo is a special move with three differences:

- Its command has `COM_HYPER`, and usually `COM_ALL_SW`: both buttons of the pair, together.
- It needs gauge. The side's gauge fills from 0 to 144, then turns into a level, up to five levels. Most hyper combos
  take one level, and the test in the command routine is `*pl_w->gauge_level >= 1`.
- It can start *during* a special move (`sp_ok_hyper_ck`), while that move's attack is out or its `cancel_timer` is
  running. That's the cancel from a special into a hyper combo.

Some frames into the move, at a mark in its animation, its routine calls `pl_hyper_start` (`src/pl_sub.c`), which takes the gauge (`pl_gauge_sub`), starts the flash
and the sounds, darkens the other fighters' palettes and sets off the freeze described earlier.

`COM_ALL_SW` commands use the pair of buttons together, so a routine that does not distinguish the individual
strengths has no separate light and heavy hyper. This does not rule out distinct ground/air, form, command or
directional branches: the routine and its command table decide which paths exist.

### Animation: the script is the move

Every animation is a list of frames in the character's `data/char_XX.c`, grouped by kind.
`pl_char_set( pl_w, group, no )` starts one, and `pl_char_move` steps it once a frame. The groups have names:
`Char_Stand`, `Char_Jump`, `Char_Stand_P` (standing punches), `Char_Damage`, `Char_Special`, `Char_Super` and so on.

A frame is one `CG_FRAME` line, and `pl_char_set` copies it into the work's `cg_` fields. Ryu's standing light punch:

```c
/*        prm   type  ctr          end   spr  prio shadow             atck flag1         se zoom unk flag2  rival  box */
CG_FRAME(    0,    0,    3,           0,   200, 0x80,   0x00,              ATK,  0x00,          0,    0,   0,     0,      0,   8 ),
CG_FRAME( 0x80,    0,    3,           0,   201, 0x80,   0x00,              ATK,  0x00,          0,    0,   0,     0,      0,  15 ),
CG_FRAME(    0,    0,    5,           0,   201, 0x80,   0x00,              ATE,  0x00,          0,    0,   0,     0,      0, 136 ),
CG_FRAME(    0,    0,    3, END_OF_DATA,   200, 0x80,   0x00,              ATE,  0x00,          0,    0,   0,     0,      0,   8 ),
CG_NEXT( pl00_stand_p_00 ),
```

The columns that matter most:

- `ctr`: how many frames this line stays up, showing sprite `spr`. `se` is a voice or sound effect to play with it.
- `box`: the row of the character's box table for this frame (next section).
- `atck`: whether the move is still in its attacking part. Chains, cancels, the computer and the defender's
  guard all look at this.
- `type`: a signal to the move's code. It means whatever the move wants it to mean.

There's no table of start-up, active and recovery frames anywhere. Read the `ctr` and `box` columns together: 3 frames
with row 8 (no attack box), 3 frames with row 15 (which has one), 5 frames with row 136 (the same pose without it), 3
frames back to standing. Change a number and the frame data changes.

`pl_char_move` returns a negative number once the last line has run, and nearly every move ends the same way:
`if( pl_char_move( pl_w ) < 0 )`, go back to standing.

### How a frame line is stepped

`pl_char_move` (`src/pl_char.c`) counts `cg_ctr` down, and when it reaches zero it moves on 20 bytes, one
line. If the line that has ended had `END_OF_DATA` (the program's `CG_END`), it goes to the line that the `CG_NEXT`
after it names, and the value it returns is the end flag, 0x80, which is negative in its `Sint8`. Lines with `ctr` 0
are passed over in the same call. `pl_char_set` (`src/pl_char.c`) copies the first line and passes over lines
with `ctr` 0 the same way. So:

- **An animation does not stop at its end.** It goes on at its `CG_NEXT`, and only the routine that sees the negative
  value ends the move. A `CG_NEXT` can name its own animation. Captain America's `pl0b_super_03_loop` is one line of 16
  frames that names itself (`pl0b_super_03_loop`, `data/char_0b.c`), so it plays until his routine changes it.
- **An animation without `END_OF_DATA` runs on into the animation stored after it.** Felicia's `pl20_special_00` has
  two lines and no end, so it goes on into `pl20_special_28` (`data/char_20.c`).
- **The first line counts from the frame of `pl_char_set`.** A routine that sets an animation and then calls the next
  step in the same call steps it once more before the first full frame. Colossus's `swing_init` calls `swing_move`
  (`swing_init`, `src/s_pl32.c`).

A routine can also change a line's length while it plays. Some step the animation only while `cg_type` is clear, and
hold a line until their code clears it, as Marrow's `ride_rise` and Rogue's `leap_fly` do (`ride_rise`, `src/s_pl16.c`,
`leap_fly`, `src/s_pl0a.c`). Amingo cuts a line short with `cg_ctr = 1` and a `pl_char_move` (`src/s_pl15.c`).
Dan lengthens the first line of two hyper combos with `cg_ctr += 8` (`shinkuu_init`, `src/s_pl23.c`,
`buraiken_init`, `src/s_pl23.c`).

### What decides how long a move lasts

The script is the move's timing only when the routine ends the move at the script's end. Many routines end it on a
count of their own:

- **A timer.** Colossus's `swing_move` sets `timer0` to 10 or 20 by strength, and `swing_rush` ends the rush when it
  runs out, whatever the animation is doing (`swing_move`, `swing_rush`, `src/s_pl32.c`).
- **A count of marks.** Ryu's air Tatsumaki counts the lines whose `type` is negative in `timer0`
  (`jtatsu_spin`, `src/s_pl00.c`), and Ken's Tatsumaki counts the lines with a `cg_prm` (`src/s_pl27.c`). The
  number of turns is the count, not the length of the script.
- **Mashing.** `sw_renda_ck` (`src/pl_com.c`) says whether an attack button was pressed this frame. A partner
  (`team_no` not 0) never mashes, and the computer mashes by chance (`cpu_renda_ck`). SonSon's `fuusetsu_move` adds 2
  to `timer0` for each frame with a press during its first 30 frames, and ends when `timer0` runs out
  (`fuusetsu_init`, `fuusetsu_move`, `src/s_pl14.c`). A held fighter mashes out of a hold with `hold_renda_set`
  and `hold_renda_ck` (`src/pl_sub.c`), except from Hyper Grav (the mod's rule): its magnets hold for their full 64
  frames whatever the fighter presses (`shl2c_03_hold`, `src/shl2c_03.c`), letting go early only when the fighter is
  knocked out or hit, or when the round ends.
- **A shot.** Jill's grenade throw waits in `grenade_wait` until her shot sets `grenade_end_flag`
  (`grenade_wait`, `src/s_pl11.c`, `shl11_02_a_fly`, `src/shl11_02.c`). If no work was free for the shot, the flag is set at once
  (`grenade_init`, `src/s_pl11.c`).
- **A landing.** An air move usually ends when the fighter touches the ground (next section).

Two examples show why a single displayed pose may cover many more ticks than its `CG_FRAME.ctr`:

- **Strider's Legion.** `legion_wait` sets `timer0 = 111` when it encounters the animation's `cg_type` signal
  and starts the hyper flash. `legion_move` keeps stepping the animation, summons the animals at further
  `cg_type` signals, and on timer expiry switches to a separate 40-tick countdown in `legion_keep`. Only when
  that countdown expires does it select `Char_Super` 33 for the ending (`src/s_pl05.c`, `legion_wait`,
  `legion_move`, `legion_keep`, `legion_end`). These are successive phases of the same command. The repeated
  pose, summon window and post-summon hold are not separate moves.
- **Hulk's Gamma Crush.** `crush_jump` starts a 24-tick rise; `crush_rise` steps the animation and the physics,
  then stops the speeds and sets a 10-tick turn timer. `crush_turn` counts this timer without calling
  `pl_char_move`, so the existing pose remains on screen. At expiry it selects one of three descent animations
  according to a new directional press or the opponent's position, and creates the falling attack's shots
  (`src/s_pl0d.c`, `crush_jump`, `crush_rise`, `crush_turn`; `data/char_0d.c`, `pl0d_super_00_loop`). The loop
  and held pose belong to the same move; the shots have their own lifetime and attack boxes.

A runtime animation timeline must follow the actual routine, including a repeated visit to a row, a tick on which
the routine does not step the animation, and transitions to other animation groups. Equal sprites alone do not
mean equal animation rows: their boxes, flags and other fields may differ. The raw `ctr` remains an editable
script value, not a measurement of the whole time the pose is visible. The number of game ticks is also distinct
from the number of rendered pictures under the speed rule described above.

### Air moves and landing

A fighter in the air moves by `pos += spd`, then `spd += acc`, once in each call of its routine. Ryu's air Tatsumaki
shows the usual pattern (`jtatsu_init`, `jtatsu_spin`, `jtatsu_fall`, `jtatsu_land`, `src/s_pl00.c`). `jtatsu_init` adds to `spd.x` and leaves `spd.y` and `acc.y` as
the jump had them, so the spin keeps the jump's rise or fall. Each frame of the spin moves him and then tests
`pos.y <= ground_y`. At the ground it puts him on it and starts the landing, `Char_Jump` 3, which then runs to its end.

The jump's own landing is `pl_land_ck` and `pl_land_set` (`pl_land_ck`, `pl_land_set`, `pl_crouch_ck`, `pl_crouch_now_ck`, `src/pl_act.c`).
`pl_land_ck` puts the fighter on `ground_y` and clears `sjump_flag`, `hop_stop_cnt` and `air_guard_cnt`, except while
`fly_flag` is set. `pl_land_set` stops all speeds, sets `N_LAND` and plays `Char_Jump` 3, 4 or 5 for a jump straight up,
forward or back (`jump_dir` -1, 0 or 1, `pl_change_in_set`, `src/pl_act.c`). One exception makes a missed air attack cost more: in `N_NML_ATCK`, when `hit_flag` is clear
and the opponent has not guarded (`guard_cnt` 0), the landing line is 20 dots below the ground
(`jump_atck_ck`, `src/pl_act.c`). The fighter falls those 20 dots before it lands.

An air attack inherits the jump's position, velocity and acceleration at the instant of the command. Its duration
can therefore depend on jump direction, height, timing of the input, flight state and whether the attack connects.
Starting every air move at an arbitrary height with zero vertical speed does not reproduce a normal jump.

**Strider's wall follow-ups.** Kabe Hari Tsuki aims at the camera-relative wall: `kabe_init` calculates X speed
from the wall position and a divisor of 32, and chooses Y speed by punch strength. `kabe_jump` checks landing
first, then waits for the countdown to pass below zero and for the appropriate `wall_flag` bit. After the cling
animation, `kabe_stick` sets `timer0 = 300`, and `sp_stick` uses `timer1` to dispatch waiting, climbing, descending,
punch, kick, dash, sliding kick or release. The input in `stick_wait_move` chooses the branch; BACK followed by
FORWARD within the command timer selects dash (`pl05_kdash_ck_back`, `pl05_kdash_ck_forward`). The dash chooses
the other camera wall, sets `leap_timer = 32`, and needs both the decremented timer below zero and actual wall
contact before changing facing and playing the cling animation. Finishing that animation resets the cling timer
to 240 (`src/s_pl05.c`, `stick_dash_start`, `stick_dash_jump`, `stick_dash_stick`). Follow-up duration thus depends
on a valid prior wall state, input, and geometry, not merely the duration of the selected `Char_Extra` animation.

### Throws and the caught fighter

An ordinary throw starts with the character's reach/command check through `pl_tbl_catch_ck` and the shared
`pl_catch_set` (`src/pl_act.c`). The latter links both fighters through `catch_w` and `catch_pair.w`, calls the
character's catch-set slot, puts the thrower in `PL_CATCH` / `N_CATCH` and the victim in `PL_CAUGHT` / `N_CAUGHT`,
resets their routine steps, and initializes the victim's catch fields. A special grab uses `pl_sp_catch_set`, which
links and initializes the victim without replacing the attacker's special routine with the ordinary catch state.

Before a special grab, `pl_sp_catch_ck` (`src/pl_act.c`) asks whether the move's hit may become a hold: it hit, unguarded and
without armour, the opponent is the point, alive, in `PL_DAMAGE`, not on the floor (but see below), and the last hit he took is
the attacker's or a partner's of his (`pl_mate_hit_ck`). The partner counts because the test comes after the attacker's hit stop,
in which others can still hit. A row with `catch_ng_time` closes that gap: its victim can be neither thrown nor hit for those frames.

On the floor (`STANCE_DOWN`) only a hyper combo's hit (`A_HYPER` in its row) becomes a hold, and only when a partner of the
attacker put the opponent there: `floor_no` (`PLAYER_WORK` 0x59e) holds 1 + the `work_no` of the fighter whose hit or throw
last found him off the floor or lifted him from it (`dm_data_set`, `src/pl_dmg.c`). `pl_floor_catch_ck` asks this last and
puts him into the reaction the hit gives one who stands, facing his opponent (`pl_floor_react`), so the hold goes on as with a
standing opponent. A move's own conditions for the hold come before `pl_sp_catch_ck`: its 1 has already lifted him.
From then on the attacker is the one who lifted him. Cammy's Killer Bee Assault asks at each of her dives; beside a
partner's hyper combo a chase dive leaves the opponent lying and goes on (`killerbee_hit_ck`, `src/s_pl24.c`).

During an ordinary throw, `pl_catch` dispatches the thrower's `TBL_CATCH` routine. `pl_caught` handles escape,
release and victim-specific `catch_type` movement; while the pair is held, it can call the thrower's `TBL_HOLD`
slot on the victim (`src/pl_main.c`). A throw is consequently an interaction between two works, not just the
thrower's animation script. A faithful reconstruction needs a reachable catch, a defined opponent state and the
actual hold/release path, including any escape or hit-stop assumptions.

On release, `caught_blow_init`, `caught_slam_init` and `caught_slam_hard_init` read the attack row from
`catch_w->hit_data_tbl[atck_no & ATCK_NO_MASK]`, using the victim's attack number and the linked thrower's table,
not `dm_hit_w` (they are in `src/pl_main.c`). The slam initializers also assign the attack row's hit-stop
to both works (`caught_slam_init`, `caught_slam_hard_init`, `src/pl_main.c`). This matters even when the victim's previous damage-source pointer has not been
set to the thrower.

Two catches can run on one victim at once: a second one takes him over (`catch_w` changes) and the first is not told. A
hold that places its victim each frame must therefore ask whether he is still caught and still its own, as Omega Red's
coil does (`shl30_01_held_ck`, `src/shl30_01.c`).

---

## Hits, damage and gauges

### Boxes

Three tables in a character's data say where it can hit and be hit:

- `data/hit_XX.c`: the boxes. A `HIT_BOX` is an offset from the fighter's position, a half width and a half height.
- `data/frame_boxXX.c`: the box *sets*. A `FRAME_BOX` row names up to two attack boxes, four body boxes and one box
  for being thrown. The `box` column of an animation frame picks a row.
- `data/hit_dtXX.c`: the attack rows, one `HIT_DATA` per attack. A work's `atck_no` picks the row.

Ryu's rows 8 and 15, the two used by the punch above:

```c
/* atck        atck2 body0 body1 body2        body3 catch */
{    0,            0,     1,     2,     3,            0,   240,      0 },	/* 8: head, body and legs */
{   32,            0,     1,     2,     3,  0x2000 | 16,   240,      0 },	/* 15: attack box 32, and the arm */
```

The arm that punches is itself a body box. Sticking a limb out makes it a target.

### The hit check

Works don't check themselves. Anything that wants to hit or be hit this frame calls `hit_work_set`, which adds it to
its side's list. `hit_ck0` (`src/hit.c`) then checks each side's attackers against the other side's targets:

- An attacker needs `atck_flag` set and `hit_flag` clear. `hit_flag` is set when an attack lands, so one attack hits
  once. A move that hits several times clears it again (`HIT_RESET`).
- A target needs `dm_flag` set, and must not have been hit already this frame.
- A work may be entered in a frame in which it cannot hit: with `atck_flag` 0, or with the `hit_flag` of its last hit
  still set. It strikes nothing, but the other side still sees its attack and keeps guarding (`em_atck_out_ck`,
  `src/pl_act.c`): Jin's Blodia beam does this between its hits (`shl37_02_run`, `src/shl37_02.c`).
- The attack box is tested against each of the target's body boxes. Boxes are mirrored for facing and scaled to the
  screen: by 5/3 across and 15/7 down, times the work's `scale` (`src/hit.c`).
- The frame's second attack box, `atck_box2`, is tested only when it is positive and the first box has missed
  (`hit_ck_work`, `src/hit.c`).
- When the attack box overlaps several body boxes, the hit is on the one it overlaps most (`hit_set`, `src/hit.c`).

A work takes part only in a frame in which its routine called `hit_work_set` (`src/hit.c`), and `hit_work_next` empties the
lists after each check (`hit_work_next`, `src/hit.c`). A shot's first frame need not call it. Ryu's Hadouken does not in its first step
(`shl00_00_init`, `src/shl00_00.c`), so it can first hit in the frame after the one it was made in.

A hit is only *recorded* here: who hit whom, and on which box. Afterwards `pl_damage` (`src/pl_dmg.c`) is called for
each fighter that got hit, and that's where the game decides what the hit does.

A shot ends at its first contact with another shot unless its routine calls `shot_clash_absorb_n` (`src/hit.c`; `shot_clash_absorb` is the call for
one) before it reads `hit_flag` and `hit_box_no`. The call takes the collision with another work of the pool (a shot or an object, never a
fighter, a guard or armour) and clears both flags, so the shot flies on and can hit again, for each of up to `max` different works. It keeps
the count and the pool slot and `ef_no` of the last work it took in `unk_1c4`, and the ones before it in its own `clash_key`, and `hit_ck_side`
does not test those pairs again (`shot_clash_done`, `src/hit.c`), so a shot that overlaps one for many frames is one collision. A work beyond
`max` ends the shot as before. With `grow` the call also makes the shot's hit on a fighter 50% of its damage stronger for each work taken
(`shot_clash_dmg_mul`, `src/hit.c`, used by `dm_calc`, `src/pl_dmg.c`). Morrigan's Soul Fist (`shl03_00_clash`, `src/shl03_00.c`) and
Shuma-Gorath's eyes (`shl2d_00_fly`, `src/shl2d_00.c`) take one, Ken's Hadouken (`shl27_00_clash`, `src/shl27_00.c`) takes five and grows;
every other shot ends at the first contact.

Throws use the same boxes differently: a throw's reach is the second attack box of the thrower's frame, tested against
the target's `catch_box`. Fighters also push each other apart, in `pl_push_ck`.

### Hitting more than once

`hit_flag` holds the result of the attack. `hit_set` puts `HR_HIT` (0x80) in it on every contact, a guarded one too,
with the kind bits of what was hit (`hit_set`, `src/hit.c`), and `guard_set` adds `HR_GUARD` (`src/pl_dmg.c`). Since
`HR_HIT` is the top bit and `hit_flag` is an `Sint8`, a routine can test `hit_flag < 0` for "it touched". Moves branch
on it: Ken's Tatsumaki goes on to a last hit only if a spin has hit (`tatsumaki_spin`, `src/s_pl27.c`), and Captain America's
Final Justice dash goes on or misses by it (`justice_dash_move`, `src/s_pl0b.c`).

While `hit_flag` is set the attacker is passed over, so one attack hits once. A move hits again only when its routine
clears it with `HIT_RESET` (`include/pl_def.h`), which also clears `atck_attr` and counts a new attack in
`atck_cnt`. Routines do this on a signal from the script:

- On `type`: Tron Bonne's standing heavy punch sets `atck_no = ATCK_STAND_HP` and resets when `cg_type` is set
  (`stand_punch_move`, `src/s_pl10.c`).
- On `flag1`: SonSon's Fuusetsu Zan resets on each line with a `cg_flag1` (`src/s_pl14.c`).

Each reset is good for one more hit at most, at the first frame after it whose box touches. A routine often writes a
new `atck_no` with the reset, so each hit reads its own attack row, with its own damage, hit stop and reaction. The
routine runs in `all_work_move`, before `hit_ck0` in the same frame (`play_move`, `src/s_play.c`), so an attack re-armed in
a frame can hit in that frame.

### An attack row

Ryu's standing light punch and his ground fireball, from `data/hit_dt00.c`:

```c
{  4, ZU,                  A_NOM,     K_S, 4, 10, 10, 0, 0x18, 4, 0x70, MARK_N1, SC100, SD_NOR_S, ... },	/* 00: ATCK_STAND_LP */
{ 14, ZU | NO_VEC | NO_ZU, A_SPECIAL, K_L, 0,  6, 20, 0, 0x1a, 8, 0x60,       3, SC200,        8, ... },	/* 30 */
```

In order: the damage (4 and 14), the reaction (`ZU`: pushed back along the ground), how it must be guarded and what
class of attack it is, its strength, the stun it adds (`piyo`), the hit stop, times for the air and the floor
(`sandbag_time`, `sleep_time`), the direction and force of the knock-back, its reach, the hit mark, the score and the
sound. Further along the row, `shc` is the hyper combo gauge the hit gives.

A few flags do a lot of work:

- `A_HI` and `A_LO`: on the ground an overhead, guarded only standing, and a low, guarded only crouching. In the air
  back alone guards both.
- `A_SPECIAL` and `A_HYPER`: the attack's class. These do chip damage.
- `BLACK_COMBO`: a launcher. The attacker can super jump after it by holding up. `AERIAL_FINISH` ends an air combo,
  and `NO_SCALE`, `NO_CHIP` and `NO_KO` are exceptions to the rules below.

### What a hit does

`pl_damage` first asks whether the hit was guarded (`pl_damage`, `src/pl_dmg.c`), three ways:

- `guard_ck` (`src/pl_dmg.c`): the fighter is already in `N_GUARD` or `N_AIR_GUARD`, and on the ground the row's
  guard bits allow its stance. In the air the high/low test is skipped, so back alone guards every hit. A computer
  player's guard can also be a roll of the dice (`em_guard_ck`).
- `auto_guard_ck`: while `auto_guard_timer` runs, any hit that `guard_ng_ck` allows is guarded, whatever the stick.
  A fighter that jumped in gets 8 frames of it on its landing frame: `change_in` (`src/pl_team.c`, the incoming and
  the snapped-in fighter) and the counter tag's air entry (`act_change_assist_move`, `src/pl_main.c`) set `entry_land`, and
  `pl_entry_land_ck` (`src/pl_main.c`, called after the act each frame) gives the auto guard when the fighter
  lands in its own control on point (`routine_1` 0, `team_no` 0) holding left or right, or out of an air guard.
- `guard_prot_ck` (`src/pl_dmg.c`), the guard protection: while `guard_prot_timer` runs, every hit `guard_ng_ck`
  allows is guarded from any side and at any height. `guard_set` starts it through `guard_prot_set`
  (`guard_prot_set`, `src/pl_dmg.c`) when the guarded hit is the first of a guard string (no guard stun under way: `guard_cnt` or
  `guard_timer` 0) and is an overhead, a low, or a crossup (it came from the side the held direction doesn't guard).
  A hit taken while the auto guard runs (`auto_guard_timer`) never starts it (the user, 2026-12-04).
  It lasts that hit's hit stop: `hit_stop + 1` frames, counted down in `pl_move_fight` after the act on every frame,
  the hit stop's too, so it covers the next `hit_stop` frames. A hit guarded while it runs doesn't restart it.

With `MVC2_GUARD_TRACE=1` the port logs `GUARDTRACE` lines: each hit and guard (stance, act, stick, guard count and
timer, the protection and the auto guard left), the protection's start and use, each entry's landing, and the frame an
attack box is first switched on (`atkon`, with `game_timer0 & 1`).

**If it was guarded,** the fighter is held in guard stun for a time that depends on the attack's strength (18, 14 or
11 frames, unless the row gives its own). Specials and hyper combos do chip damage: the full damage after all the rates
below, divided by 8, at least 1.

The guard's posture is picked by the attack, not only by the stick (`guard_char_set`, `src/pl_dmg.c`). On the
ground the fighter guards crouching (`Char_Guard` 7) against an `A_LO` attack, standing (`Char_Guard` 3) against an
`A_HI` one, and against any other by whether down is held. Against an attacker with `fly_flag` set only the stick
counts. In the air the guard takes the air knock-back and `Char_Air_Guard` 2
(`guard_prot_set`, `guard_ng_ck`, `src/pl_dmg.c`).

**If it hit,** the damage is worked out in layers, each a table lookup and a multiply. Most rates are counted in 32nds:

1. The row's `damage`. If the computer threw it, a rate of 75% is applied, and the computer takes 75% too. The rate
   tables have a row for each level of play, up to 125%, but they are read by `vs_sys_w->cpu_level`, which nothing sets,
   so it is always their first row.
2. Combo scaling, from `dm_hit_rate_tbl`. The first three hits of a combo do full damage, then it steps down, to a half
   by the eighth hit and to almost nothing by the sixteenth. Hyper combos use kinder rows.
3. The defender's rate (`def_rate_tbl`). This is where characters differ: Ryu takes 32/32, Zangief 28/32, Morrigan
   38/32.
4. A rate for low vital: at a quarter of the bar or less (50 points, the original's 36) the fighter takes three quarters, at 26 or fewer (the original's 19) five eighths.
5. The operator's DAMAGE LEVEL setting (`damage_level`: 16, 32, 48 or 64 over 32), and any power-ups running on either
   side (`atck_pow`, `def_pow`).
6. The mod's reverse-beat penalty: `rb_pen` percent of the result while the victim's combo has had a reverse beat
   (see Reverse beat, under Deciding what to do). It and the scaling of item 2 are left out of the three hits after a chain
   is left (`full_hits`).
7. The mod's PDS: a repeat of a flagged move in the combo deals 80% of its last use (see PDS, below).

On the move after a wall splat (the mod; see the wall splat, under The reaction) layers 2, 6 and 7 are replaced by one
step: 110, 80, 50 or 30 percent, by what those layers leave the hit; a heavy hit of the move gets its first hit's step.

The result is never below 1. It comes off `vital_new`, and three quarters of it off `vital_red`. After the damage:

- **Combo.** `combo_hit2` (`src/combo.c`) adds the hit to the attacker's `combo_cnt` and to a count kept on the victim
  (`dm_hit_cnt`), the one that scales the damage.
- **Gauge.** Both sides gain. The attacker's gain shrinks as the combo grows (`gauge_combo_tbl`): full for the first
  two hits, half by the fifth, nearly nothing by the ninth.
- **Stun.** The row's `piyo`, plus a small random amount, comes off `stun_cnt`, which starts at 80. At zero the fighter
  is dizzy. After 60 frames without getting hit it goes back to 80, and (the mod's) when the combo on the fighter ends
  (`combo_reset`).
- **The reaction.** `dm_tbl` picks a routine from the victim's stance and the row's reaction: pushed back, knocked
  away, swept, slammed, frozen, and so on. The victim goes to `routine_1 = PL_DAMAGE`, and that routine runs until it
  recovers.
- **KO.** If `vital_new` hit zero, `ko_flag` is set and both sides get 10 frames of hit stop.
  The fighter falls, lies 60 frames (`act_down`, `src/pl_main.c`) and the first living partner comes in (`change_next`, `src/pl_team.c`).

**PDS, the property deterioration system (mod).** `src/pl_pds.c` counts how often a flagged move is used in one combo.
The flagged moves are the rows of `pds_rules` (in `src/rules/pds_rules.h`, between `PDS_RULES_BEGIN` and `PDS_RULES_END`): `{ pl_type, atck_no,
group, free_uses }`. Rows of one character with the same `group` are one move, so the versions of a move share a
count. The table ships empty, so nothing is counted yet. `pl_damage` calls `pl_pds_on_hit` for every hit that was not
guarded, before the damage and the reaction:

- The count is kept on the fighter taking the combo, like `dm_hit_cnt`, but not in `PLAYER_WORK`: the table
  `pds_victims` of `src/pl_pds.c` has 32 slots (`PDS_SLOTS`, `include/pl_pds.h`) for each of the six works, and
  `combo_reset` clears it (through `pl_pds_combo_reset`), except when a fighter cursed by Anakaris lands as a doll:
  that ends the combo and keeps the uses until the doll form ends (`pl_mod_combo_reset`, `src/pl_mod.c`). A use counts
  once per move, not once per hit: each slot keeps the action number (`pds_act_seq`
  of the attacking fighter, or of the fighter that threw the shot) that last counted it, and `act_st_set` (through
  `pl_pds_move_start`) steps that number when the fighter starts a new action. A hit row with `A_HYPER` is never
  counted.
- Each repeat deals `PDS_DMG_PCT` (80) percent of the use before: 100, 80, 64, 51... `pl_pds_on_hit` leaves the
  percent in `pds_pct`, and `dm_calc` applies it after every other rate (`pl_pds_dmg`), at least 1. A use whose
  percent would go under 1 (the 22nd) deals 1 percent and is put past every step at once (`PDS_STEP_ALL`), so the
  opponent is freed whatever the move's own free uses (`MVC2_PDS_TEST_FLOOR=1`, with `MVC2_PDS_TEST`, treats every
  flagged hit so).
- `pds_step` is how many uses past the free ones (`PDS_FREE_USES_NML`, 5, for a hit
  the attacker lands in a normal or command normal, `N_NML_ATCK` or `N_CMD_ATCK`; `PDS_FREE_USES`, 3, for anything
  else; or the row's `free_uses`) the hit is on. Each
  takes the strongest property the hit still has. `pds_strip_set` (`src/pl_bounce.c`, called by
  `pl_bounce_on_damage_pre`) works out what is lost and leaves it in `pds_strip`:
  1. `PDS_NO_BOUNCE`: the bounce of a `bounce_rules` row, forced or not. The victim flies and falls into the move's
     own knockdown, as a spent bounce does.
  2. `PDS_NO_HARD`: a hard knockdown (a `hard_down_rules` row, a hit row of reaction 21, a hard row of `air_hit_rules`
     or `ground_hit_rules`) is a soft one.
  3. `PDS_TECH`: the air recovery the hit refused (any of the above, a `soft_down_rules` row, a knockdown of
     `air_hit_rules` or `ground_hit_rules`, a hit row of reaction 2) is allowed: the hit's own launch, reaction 1.
  4. The hit stun is cut to 3/4, 1/2 and 1/4, for three uses (`PDS_STUN_MASK`). `pl_pds_react`, called by `pl_damage`
     once the reaction is set, cuts a launch's time before the air recovery (`recover_timer`, reaction 1) and a
     push-back's hold of its last frame (`timer1`, reaction 0). The rest of a push-back's hit stun is its animation,
     so `dm_zuri_move` steps it faster (`pl_pds_zuri_steps`: 4 steps in 3 frames, then 2 and 4 a frame). Ryu's `5HP`
     on a standing Ryu: 20 frames of hit stun after the hit stop, then 15, 10 and 5.
  5. The move stops comboing (`PDS_END`): `dm_zuri_move` frees a pushed-back victim on its first frame, and
     `dm_buttobi_fly` gives a launched one the air recovery at once. That stands in for the manual tech, which is
     not built: there the victim will press to escape.
  A hit starts at the first of them it has. Only the launches and the push-back are touched (reactions 0, 1, 2 and
  21, or a bounce): a freeze, a shock, a dizzy, a curse, a snapback, a hold and a knock-out keep what they do.
- A snapback juggle has one rule more. `pds_snap_hit` counts how often in a row the combo on a fighter left behind by a
  snapback uses the same move (`snap_fall_cnt`), and `dm_blow_move` (`src/pl_dmg.c`) adds `PDS_SNAP_FALL` (25) percent
  of the pull for each repeat while the fighter comes down. Another move sets it back to 0.
- The training's combat readouts show it. `pl_pds_on_hit` leaves the hit's slot in `pds_slot`, and
  `pl_pds_lost_note` (called by `pl_bounce_on_damage_pre`) keeps what the latest use of each move lost in the slot's
  `lost` field of `pds_victims` (`pds_strip`'s bits, or `PDS_LOST_EXEMPT`). `pl_pds_slot_get` gives a slot's group, uses, damage percent, free uses
  and loss; the training snapshot carries them (`pds` in `MVC2_TR_FIGHTER`), and `draw_pds`
  (`ports/port/training/training_displays.c`) draws a row for each under the attacker's readouts.
- An exempt install takes no step. `pl_pds_install` says which install a fighter is in (`PDS_INST_...`,
  `include/pl_pds.h`), reading each where its character keeps it:

  | Install | Character | Read from |
  |---|---|---|
  | Plasma Field | Hayato | `hyper_timer` of `PL12_LOCAL_W` |
  | Ouroboros | Strider | `option_flag` of `PL05_LOCAL_W` |
  | Berserker Charge | both Wolverines | `speed_up_timer` |
  | Cytorrak Power-up | Juggernaut | `pw_on` of `PL29_LOCAL_W` (until a hit uses it) |
  | Fire, ice or thunder | Silver Samurai | `elem_flag` and `elem_timer` of `PL2F_LOCAL_W` |
  | Mecha Zangief | Zangief | `ARMOR_HEAVY` in `armor_flag` (no time limit) |
  | Super Armor | Colossus | `armor_flag` and `armor_timer` of `PL32_LOCAL_W` |
  | Power, speed or Maximum Speed | Spiral | `glow` and `glow_timer`, or `maxspeed_flag`, of `PL31_LOCAL_W` |
  | Mirror Image | Morrigan | `on` of `PL03_MIRROR_W` |
  | The power-up after Chaos Dimension | Shuma-Gorath | `power_step` of `PL2D_LOCAL_W` |

  The exempt ones are listed in `pds_exempt_installs` (rows in `src/rules/pds_exempt_installs.h`, between `PDS_INSTALLS_BEGIN` and `PDS_INSTALLS_END`); it ships
  with Hayato's Plasma Field alone. While the fighter behind a hit (its own, or its shot's) is in one, `pl_pds_on_hit`
  sets `pds_step` to 0. The use is still counted and the repeat still deals less, so the steps come at once when the
  install ends, and the damage floor still frees the opponent.
- `MVC2_PDS_TRACE=1` logs a `PDS` line for every hit of a flagged move (`exempt=` is the exempt install, 0 for none),
  for its damage and for the reaction a step leaves. `MVC2_PDS_TEST=1` flags Ryu's six standing normals as one move,
  Ken's `5HK` as another and Morrigan's `5LP` as a third, and makes her Mirror Image an exempt install, for a test run;
  with it, `MVC2_PDS_TEST_STEP1`, `_STEP2` and `_STEP4` add 1, 2 and 4 to every flagged hit's step.

**The reaction isn't always the row's.** The row's reaction is just the starting point. `pl_damage` and `dm_data_set`
change `dm_no` before `dm_tbl` is called:

- `ATR_FREEZE` in the attacker's `atck_attr` makes it 9, frozen. A freeze on a fighter that's already frozen becomes 1,
  and so does reaction 20 on a fighter already in it (`dm_data_set`, `src/pl_dmg.c`). `ATR_KNOCK_AWAY` makes
  it 10 (`dm_data_set`, `src/pl_dmg.c`).
- A fighter whose `stun_cnt` has run out gets 3, dizzy, and one with a `snap_partner` gets 12, the snapback
  (`pl_damage`, `src/pl_dmg.c`).
- A KO makes it 2 (`pl_damage`, `src/pl_dmg.c`).

Then `dm_tbl[pl_stance][dm_no]` picks the routine (`dm_tbl`, `pl_damage`, `src/pl_dmg.c`), and the stance can
change it again. A fighter in the air that would be pushed along the ground (`dm_zuri`, 0) is knocked away instead
(`dm_buttobi`), and a sweep knocks it away too. A fighter lying down takes `dm_air` for nearly every reaction.

### Push-back

When a fighter is pushed back along the ground, on a guard (`guard_back_set`) or on a hit with reaction 0 (`dm_zuri`,
which calls the same routine), it slides by a table of steps (`guard_back_set`, `dm_back_set`, `src/pl_dmg.c`). The
table is one of the five in `back_step_tbl` (`src/chrdef.c`). A row with `K_BACK_MAX` takes the fifth, a row
with a level in `K_LV_MASK` takes that level's, and any other row takes one by its `power`: the first under 5, the
second from 5, the third from 12.

`dm_back_move` (`src/pl_dmg.c`) takes one step a frame, and a step is the table's number times 1.6666666. A
guarding fighter steps every frame of `act_guard` (`src/pl_main.c`), starting the first frame after the hit
stop. A fighter hit with reaction 0 spends its first frame of `dm_zuri_move` stopping its fall, and steps from the
second (`dm_zuri_move`, `src/pl_dm.c`). Since the fighters move apart, a later attack box of the same move can miss.

At the edge of the screen the attacker gets pushed instead. When the pushed fighter is against the wall behind it, the
row doesn't have `NO_ZU`, and the attacker isn't at a wall itself, the step moves the attacker back (`dm_back_move`,
`src/pl_dmg.c`). The wall is `wall_flag`, which `pl_wall_ck` sets when it holds the fighter 285 units either
side of the camera's eye (`pl_wall_ck`, `src/pl_sub.c`).

Three bits of `atck_attr` change the push-back (`ATR_BACK_POS`, `ATR_BACK_WORK`, `ATR_BACK_TURN`, `include/pl_work.h`). `ATR_BACK_POS` pushes the fighter away
from where the attacking player stands (`back_move_push`, `src/pl_dmg.c`). `ATR_BACK_WORK` pushes it away from
the work that hit it, on a guard too (`guard_back_set`, `src/pl_dmg.c`, and `dm_back_move`,
`src/pl_dmg.c`). `ATR_BACK_TURN` pushes it by its own facing (`dm_back_move`, `src/pl_dmg.c`).
`HIT_RESET` clears `atck_attr`, so a routine that sets these bits has to set them again after each reset.

**The reaction is not always the row's.** The row's reaction is only the first word. `pl_damage` and `dm_data_set`
change `dm_no` before `dm_tbl` is called:

- `ATR_FREEZE` in the attacker's `atck_attr` makes it 9, frozen. A freeze on a fighter already frozen becomes 1, and so
  does reaction 20 on a fighter already in it (`dm_data_set`, `src/pl_dmg.c`). `ATR_KNOCK_AWAY` makes it 10
  (`dm_data_set`, `src/pl_dmg.c`).
- A fighter whose `stun_cnt` has run out gets 3, dizzy, and one with a `snap_partner` gets 12, the snapback
  (`pl_damage`, `src/pl_dmg.c`).
- A KO makes it 2 (`pl_damage`, `src/pl_dmg.c`).
- Armour (`armor_flag`) takes the hit after `dm_no` is written and before `dm_tbl` is read. A fighter who is held, or in the
  reaction a throw left him in, is let go there (`pl_damage`, `src/pl_dmg.c`): the written `dm_no` is not that of the
  routine he was running.
- The mod's bounces (`src/pl_bounce.c`) make it 2 for a hit that a row of `bounce_rules` names
  (`pl_bounce_on_damage_pre`). `pl_bounce_on_damage_post` sets the motion after the reaction runs. A rule with
  `need_air` applies only to a fighter in `STANCE_AIR`. Each fighter normally gets one ground rebound per combo.
  Forced ground bounces can rebound again. A bounce ends in a soft knockdown (`ukemi_flag` 120, the ground recovery
  allowed), except for a hit a row of `hard_down_rules` names: that one ends hard (`ukemi_flag` 0), and the row can
  drive the fighter to the floor faster than the usual 5 dots a frame.
- `air_hit_rules` (declared in `src/pl_bounce.c`; its rows are in `src/rules/air_hit_rules.h`, between `AIR_HIT_RULES_BEGIN` and `AIR_HIT_RULES_END`) holds what a hit does
  to an opponent in the air where that differs from its hit row, and `ground_hit_rules` (the next table, rows in `src/rules/ground_hit_rules.h`, between
  `GROUND_HIT_RULES_BEGIN` and `GROUND_HIT_RULES_END`) the same for an opponent standing or crouching. An opponent
  lying down takes neither. A row names the character, the hit row and a `level`: the light version of the move, the
  heavy or both (the attacker's `atck_level`). The stance is the victim's at the hit (`hit_stance`, kept by
  `pl_bounce_on_damage_pre`: the reaction itself puts a launched victim in the air).
  - `down`: 1 is a soft knockdown and 2 a hard one. The hit keeps its row's reaction, and where that ends with the
    victim lying down (reactions 1, 2, 4, 7, 10 and 17) it cannot recover in the air (`recover_ng_flag`) nor, when
    hard, on the floor (`ukemi_flag` 0). `pl_bounce_on_damage_post` applies it on the hit itself, so a cancel in the
    hit stop keeps it. A push-back of a standing opponent (reaction 0) takes nothing from a ground row.
  - `vector` and `power`: the launch angle and knock-back power in place of the hit row's (`0xff` keeps the row's).
    `pl_bounce_hit_rule_set`, called by `dm_data_set` once it has taken the row's values, writes them to `dm_dir` and
    `dm_lv`; the angle also replaces the attacker's own direction on a hit that uses it (`ATCK_DIR`).
  - The move editor writes the rows of both tables: the "Against an Airborne Opponent" and "Against a Grounded
    Opponent" blocks of its Knockback & Bounce tab, each with a Version choice (light, heavy). Where a hit row has
    more than one row in a table, the first that names the version is the one that counts, in the game
    (`hit_rule_find`) and in the tools. Akuma's light dive (`j236LK`, a hard knockdown in
    the air), Hayato's chained knock away (hit row `0x4a`, a hard knockdown in both tables) and the last hit of Captain
    Commando's Captain Sword (hit row `0x3c`, a hard knockdown in both tables) are the rows. Hayato's
    came from his code (the user, 2026-12-14): the stock game took the ground recovery in the routine of the chain's
    next attack, each frame while that ran, so the knock away alone ended soft; now it is hard on the hit itself.
- Not everything that decides a hit is in its hit row or in these tables: a character's own code can write the
  opponent's reaction fields while its move runs (and such a write is lost when the move is cancelled in the hit
  stop), give the attack an attribute, and the engine names some hit rows in its own code. `tools/c/build/hit_audit`
  lists every such place from the source, and the move editor shows them for the hit row on show ("Also Decided
  Outside This Hit Row"); see `tools/c/docs/cmd/hit_audit.md`. A write of that kind also comes after PDS has taken a property
  from the hit and puts it back, so a move with one must not be flagged for PDS as it is: `hit_audit` names every
  such move, and its test suite fails on one.
- The generated move lists (`docs/movelists/`) show a hit as these tables leave it on a standing opponent: a bounce
  that needs no airborne opponent and a row of `soft_down_rules` read `KD` in the on-hit column, a bounce with a row
  of `hard_down_rules` reads `HKD`, a knockdown of `ground_hit_rules` reads `KD` or, hard, `HKD` where the hit's
  reaction ends lying down, and a knockdown of `air_hit_rules` is the property `Soft KD vs Air` or
  `Hard KD vs Air`. Both are the row's own version's: the row of a light version (`:LP`, `:LK`) reads the light
  rule and the row of a heavy one the heavy rule. A normal's row takes the version its button gives, as the game
  does (`atck_level`, `src/pl_act.c`): LP, LK and the chain's MP and MK are light, HP and HK heavy. A row whose
  input names no single button (`236+K`) reads the light rule in its on-hit column and names the two in its
  properties where they differ (`Hard KD (H)`, `Soft KD vs Air (L)`). A bounce
  that only an opponent in the air takes (`need_air`) is the property `Ground Bounce vs
  Air` or `Wall Bounce vs Air` (`GB vs Air`, `WB vs Air` in the game's own list); any other bounce is `Ground Bounce`
  or `Wall Bounce`. A measured value still takes the computed one's place where the measurement has one.
  The measurement also hits an opponent held in the air with each move (`ports/docs/measuring.md`), and the generator compares
  that outcome with what these tables and the air stance's row of `dm_tbl` give: a difference is in the character's
  mismatch report (`docs/movelists/mismatches/`, the `vs air` line). The same is done with an opponent lying down
  (the `vs downed` line): there the data gives `OTG` for nearly every hit (`dm_air`, `dm_tbl`'s fourth row), and the
  measurement says which moves reach a lying body at all.


- The first wall contact from a wall-bounce hit rebounds. The second stops the fighter at the wall and drops
  them straight into a soft knockdown. Later wall-bounce hits follow their launch into a soft knockdown, with normal
  wall limits and no wall-hit reaction. Forced wall bounces follow the same rule.
- While a bounce flies on the spin pose (`Char_Damage` 28: the flight to the wall, the fall to the floor, and the
  rise and fall after it), the body is turned so that its head leads the motion, and turned again each frame as the
  path bends (`pl_bounce_turn`, called by `player_move` after the fighter's move and by `pl_damage` on the hit's own
  frame, so the hit stop shows it too). The turn is `rot[2]`, taken from the speed with the game's own arctangent
  (`nlAtan256`), about the middle of the body (`rot_ofs_y`); its sign goes with `disp_dir`, as a flipped sprite is
  turned the other way round. The hit, push and catch boxes are not turned. A bounce does not use the head-down spin
  (`Char_Damage` 29, which has pose 28's boxes and timing in every character): the turn brings the head down on a
  fall. The rebound off the wall (pose 17), the drop from it and a later wall hit's fall (pose 22) are upright.
- In training, `WB` counts wall contacts up to two. A launch that lands before reaching the wall or gets interrupted
  before contact spends neither wall contact. `combo_reset` clears both the ground-bounce flag and the wall count,
  except at the landing of Anakaris's doll (`pl_mod_combo_reset`).
  Snapbacks, dizzies, holds and the sandbag reaction are excluded (`bounce_hijack_ng`).
- The wall splat (the mod, `src/pl_bounce.c`) takes the flying screen's place at a stage end. `pl_damage` calls
  `pl_wall_splat_on_damage` right after `dm_fly_screen_clr`, so it sees only a hit that is about to start the flying
  screen (`fly_screen_flag` still set: an air combo's finisher, a hit row with `FLY_SCREEN` such as Juggernaut
  Punch). It acts when the victim is its side's point (`team_no` 0), alive, in reaction 2, not snapped out, the
  combo has had no wall splat yet (`WALL_SPLAT_PER_COMBO`, 1: once a combo, the user's ruling of 2026-12-15), and
  the screen can scroll at most `WALL_SPLAT_ROOM`
  (96) units further toward the side the hit throws to (`scr_work.eye[0].x` against the stage end less 320). It then
  clears `fly_screen_flag`, so nothing the flag stands for applies: the attacker's specials, hypers and assist calls
  (`src/pl_com.c`), the victim's counter tag (`pl_counter_tag_ready_ck`, `src/pl_tag.c`), the camera and the attacker's wall check
  are as in any combo. A later such hit in the same combo starts the flying screen as before.
  - Flight (`BOUNCE_MODE_SPLAT_FLY`): the hit's own launch, by its own routine, until `pl_wall_ck` holds the victim
    at the screen's edge on that side (`wall_flag`). A victim that lands first is down as the hit left it.
  - Stuck (`BOUNCE_MODE_SPLAT_STICK`, `WALL_SPLAT_STICK` 16 frames): no air recovery; a victim that met the wall
    under `WALL_SPLAT_MIN_Y` (48 dots, one struck standing in the corner) is drawn up to that height meanwhile.
  - Slide (`BOUNCE_MODE_SPLAT_SLIDE`): down the wall from `WALL_SPLAT_SLIDE_SPD` (0.5 dots a frame), faster by
    `WALL_SPLAT_SLIDE_ACC` (0.03) a frame up to `WALL_SPLAT_SLIDE_MAX` (3). Any hit ends the splat and is an ordinary
    hit of the combo (`bounce_clear_motion`).
  - The floor (`splat_finish_to_down`): `dm_buttobi_down` with `ukemi_flag` 0 and `dm_down_time` `WALL_SPLAT_DOWN`:
    the fall's animation, then 20 frames lying down with no ground recovery (mashing shortens it, as any
    knockdown whose hit row lacks `EX_DOWN_LOCK`).
  - While stuck and sliding the victim is drawn in its lying pose (`Char_Damage` 31) stood up against the wall, head
    up and back to the wall (`splat_pose_set`: `rot[2]` a quarter turn, drawn facing the wall, the centre of the turn
    worked out from the sprite's cells so that the feet's end is at the position's height and the back at the stage's
    end). The frame keeps the boxes of the upright blown-back pose (`Char_Damage` 17), since boxes are not turned.
  - Nobody gets behind the victim while it is stuck or sliding (`pl_wall_splat_front_ck`, `src/pl_bounce.c`, run by
    `pl_push_ck`, `src/pl_sub.c`, after every fighter's move; `pl_push` leaves a victim on the wall alone). Each
    opponent, partners too, is held where its push box would touch the victim's, whatever their heights and with
    `push_ng_timer` set too, and gets the `wall_flag` of that side, so a move that waits for the screen's edge ends
    there. One already past that line when the victim sticks is moved out by at most 16 dots a frame, then held
    (`ws_front`). A fighter in a throw, in its hit stop or with `wall_ng_timer` set is left alone meanwhile.
  - `wall_grid_set` (`src/wall_grid.c`) puts a grid of light on the wall behind the victim: a model built in the
    program in the NAOMI library's form (vertex colours, additive, no texture), lying in the plane of the stage's end
    from the screen's edge into the depth. It is a kind 7 work, drawn 1.45 times as far from the eye and as many
    times as large, so that it is behind the fighters' sprites and in front of the stage. It follows the victim's
    middle while `pl_wall_splat_ck` says the splat lasts, then goes out in 10 frames.
  - A throw is a wall splat the same way. The releases that set the flying screen from the throw's hit row
    (`caught_blow_init`, `caught_slam_bound`, `caught_elem_init`, `caught_slam_hard_bound`, `caught_burn_init`,
    `caught_spin_init`, `caught_shock_wait`, `src/pl_main.c`) call `pl_wall_splat_on_catch_release` once the throw's
    hit is dealt and the knock-back set. Under the same conditions it hands the victim from `PL_CAUGHT` to
    `PL_DAMAGE` with reaction 2, as `pl_bounce_on_catch_release` does, and the splat goes on as after a hit. Hulk's
    Gamma Tornado and Spider-Man's Web Throw fling the victim behind the thrower, so they splat with the thrower's
    back to the wall.
  - The next move to hit deals more (`pl_wall_splat_dmg_pct`, called by `dm_calc`). From the stick on
    (`ws_bonus` 1), the first hit of another move than the one that caused the splat makes that move the one the
    rule is on (`ws_bonus` 2). Each of its hits takes the percent the combo leaves it (the combo scaling, the
    reverse beat's penalty and PDS's repeat percent together) and gets a step in its place: 110 when it is over
    80, else 80 from 50 up, 50 from 30 up, 30 under that (`WALL_SPLAT_PCT_TOP`, `_HI`, `_MID`, `_LOW`). A heavy
    hit gets the step the move's first hit got, when that is the higher one: a hit is heavy when its row damage is
    at least twice (`WALL_SPLAT_HEAVY`) the average row damage of the move's hits before it (`ws_use_sum` over
    `ws_use_hits`). Akuma's Messatsu Gou Rasen is eleven hits of 4 and a last of 16, Ken's Shouryuu Reppa 10, six
    of 3, 8, three of 3 and 16: the last hit comes when the combo has left it the least, and would get the lowest
    step of the move. The first
    hit of any other move ends the rule, and so does the combo's end (`pl_bounce_combo_reset`); the hits of the
    move are counted in the combo as always, so the scaling goes on from there. A move is a fighter and its count
    of actions (`splat_act_seq`, which `act_st_set` steps through `pl_wall_splat_move_start`); a shot's hit is its
    owner's move at the time it lands, and an assist's attack can be the move. The training's damage scaling
    readout shows the step while the rule waits or its move lasts (`pl_wall_splat_next_pct`).
  - `MVC2_SPLAT_TRACE=1` logs a `WALLSPLAT` line in `mvc2.log` at the hit or the throw's release (`start`, with
    `throw=1` for a throw), the wall (`stick`), the start of the slide (`slide`) and the floor (`down`), and a `dmg`
    line for each hit the damage rule is on (`pct=` what the combo left it, `row=` its row damage, `heavy=1` for a
    heavy hit, `to=` the step) and for the hit that ends it (`end`).

Then `dm_tbl[pl_stance][dm_no]` picks the routine (`dm_tbl`, `pl_damage`, `src/pl_dmg.c`), and the stance
changes it again. A fighter in the air pushed along the ground (`dm_zuri`, 0) is knocked away instead (`dm_buttobi`),
and a sweep knocks it away too. A fighter lying down takes `dm_air` for nearly every reaction.

### Push-back

Pushed back along the ground, on a guard (`guard_back_set`) or on a hit with reaction 0 (`dm_zuri`, which calls the
same routine), the fighter slides by a table of steps (`guard_back_set`, `dm_back_set`, `src/pl_dmg.c`). The table is
one of the five in `back_step_tbl` (`src/chrdef.c`). A row with `K_BACK_MAX` takes the longest, a row with a
level in `K_LV_MASK` takes that level's, and any other row takes one by its `power`: the first under 5, the second from
5, the third from 12.

`dm_back_move` (`src/pl_dmg.c`) takes one step a frame, and a step is the table's number times 1.6666666. A
guarding fighter steps every frame of `act_guard` (`src/pl_main.c`), from the first frame after the hit stop. A
fighter hit with reaction 0 spends its first frame of `dm_zuri_move` stopping its fall, and steps from the second
(`dm_zuri_move`, `src/pl_dm.c`). Since the fighters move apart, a later attack box of the same move can miss.

At the screen's edge the step goes to the attacker. When the pushed fighter is at the wall behind it, the row lacks
`NO_ZU`, and the attacker is not at a wall itself, the step moves the attacker back instead
(`back_set_fix`, `back_set_push`, `src/pl_dmg.c`). The wall is `wall_flag`, which `pl_wall_ck` sets when it holds the fighter 285 units either
side of the camera's eye (`pl_wall_ck`, `src/pl_sub.c`).

This fork's `EX_PULL` (bit 0x01 of the row's last byte, `ex_flag`, `include/pl_data.h`) turns `dm_back_move`'s slide
around for both a reaction-0 grounded hit (`dm_zuri_move`) and a grounded guard (`act_guard`): the steps go toward
the attacker (at half strength on a grounded guard), the wall's push on the attacker is skipped, and `pull_room` stops
each step where the two push boxes would meet (measured as `pl_push` does), so the pull never shoves the attacker.
Advancing guard (`act_guard_back`) still pushes the attacker away as before, and air guard (`act_air_guard`) does not
use `dm_back_move`. The Abyss's rows hold other bytes there, so an Abyss attacker's `ex_flag` is not read. The move
editor's check box is "Pull on Grounded Hit/Block (EX_PULL)".

`EX_DOWN_LOCK` (bit 0x02 of the same byte) makes the row's `sleep_time` a knockdown of that many frames: `dm_data_set`
(`src/pl_dmg.c`) puts `DOWN_TIME_LOCK` (`include/pl_work.h`) in the victim's `dm_down_time`, `act_down` (`src/pl_act.c`)
starts `down_timer` with the whole of it, and `pl_renda_ck` (`src/pl_sub.c`) takes no mash while he lies there. The next
hit, PDS (`pl_bounce_on_damage_pre`, `src/pl_bounce.c`) and any act but the hit reaction and lying (`act_st_set`,
`src/pl_act.c`) take the lock off.

`EX_DOWN_HEAVY` (bit 0x04), next to it, sets `DOWN_TIME_HEAVY` too: while he lies there `ATR_DOWN_LIFT` does not lift him,
only a hyper combo's row (`A_HYPER`) or one with `EX_LIFT_HEAVY` (bit 0x08) does (`down_lift_ck`, `src/pl_dmg.c`). Any other
hit gives the hop of a hit on the floor, in which nothing can hit him again (`dm_down_hit_move`, `src/pl_dm.c`).

The ordinary wall check is skipped while `wall_ng_timer` or `wall_wide_timer` is nonzero; the latter has its own
wider check. The ordinary check compares the X coordinates after truncating them to `Sint32`, then clamps the
actual floating-point position to the edge and sets `WALL_LEFT` or `WALL_RIGHT` (`src/pl_sub.c`). The
normal horizontal camera aims to keep both players within 200 units of its goal, or uses their midpoint if
their separation exceeds 400; the goal is limited to the stage bounds minus 320 units on each side
(`scr_x_normal`, `src/scr.c`, `1427-1436`). Consequently screen-wall-dependent rush endings are sensitive to the
camera and opponent positions, rather than to a fixed world X coordinate.

Three bits of `atck_attr` change the push-back (`ATR_BACK_POS`, `ATR_BACK_TURN`, `ATR_DOWN_LIFT`, `include/pl_work.h`). `ATR_BACK_POS` pushes the fighter away
from where the attacking player stands (`back_move_push`, `src/pl_dmg.c`). `ATR_BACK_WORK` pushes it away from
the striking work, on a guard too (`gauge_add`, `back_set_fix`, `src/pl_dmg.c`). `ATR_BACK_TURN` pushes it by its
own facing (`back_set_fix`, `src/pl_dmg.c`). `HIT_RESET` clears `atck_attr`, so a routine that sets these bits sets them again
after each reset.

### Pushblock

Read from the code at `58092560` (line numbers are of that commit); not yet checked in a match.

Pushblock, or advancing guard, is what Light Punch and Heavy Punch do after you block a hit. It works from standing, crouching and air guard. The defender stays in a guard state while the game moves the attacking fighter backward. The ground and air versions use different movement. (`KEY_LP`, `KEY_HP`, `include/key.h`, `action_pair_ck`, `pl_air_dash_sw_ck`, `src/pl_com.c`, `guard_char_set`, `guard_prot_set`, `guard_ng_ck`, `src/pl_dmg.c`, `act_guard_hold`, `act_guard_back_init`, `act_guard_back`, `act_air_guard_back`, `src/pl_main.c`, `guard_back_start`, `guard_back_tick`, `guard_back_push`, `src/pl_pbgc.c`.)

#### When the buttons count

Press both punches on the same input sample, or press them close enough together for the chord check. For the staggered press, both must be down now, they must not both have been down on the previous sample, and neither can have been down three samples ago. The PC port's dedicated Dash button works on its press edge too. Double-tapping a direction by itself does not request pushblock. The command has no lever-direction requirement once the guard is armed. (`action_pair_ck`, `pl_air_dash_sw_ck`, `com_tame_release`, `com_tame_lever`, `src/pl_com.c`, `pl_sw_set`, `src/pl_sub.c`.)

A guarded hit outside pushblock arms the command by setting `guard_back_flag` to 20. That value is a marker. The clock is `guard_timer`, set by the hit's `guard_time` field or by the default of 18 updates, with defaults of 14 and 11 for the two weaker ordinary hit strengths. Taking a guard pose before contact does not arm the command. The button check changes the marker to −1, and the ordinary guard-hold routine starts pushblock if the timer is still positive. The check comes before the timer counts down, so a timer of 1 still works. If the defender leaves guard hold first, that state can no longer start it. (`guard_back_flag`, `include/pl_work.h`, `guard_time`, `include/pl_data.h`, `dash_cancel_ck`, `src/pl_com.c`, `guard_char_set`, `src/pl_dmg.c`, `act_jump`, `act_crouching`, `act_crouch`, `src/pl_act.c`, `act_get_up`, `act_get_up_init`, `act_guard_end`, `src/pl_main.c`, `guard_back_start`, `src/pl_pbgc.c`.)

The game moves fighters and reads their commands before it checks the hits for that step. The first input sample that can use a new block is therefore after the step that registered it. The fighter still reads commands in hitstop, so a fresh press during that freeze can queue pushblock. The guard-hold routine runs after hitstop, including after the update that counts hitstop down to zero. Another ordinary blocked hit before entry can replace a pending request by setting the marker back to 20. (`play_move`, `src/s_play.c`, `pl_hit_ck`, `src/hit.c`, `pl_move_appear`, `appear_wait`, `appear_move`, `pl_move_fight`, `src/pl_main.c`, `pl00_com_ck`, `src/s_pl00.c`, `guard_char_set`, `src/pl_dmg.c`.)

#### What moves

Both versions make the guard wave at the saved contact point and play sound 68 on entry. There is no advancing-guard shove on that update. The following counts are updates of the blocking fighter with hitstop cleared. Other steps, such as skipping a fighter update, can change the time seen on screen. (`back_move_wall`, `src/pl_dmg.c`, `pl_move_fight`, `act_guard_hold`, `act_guard_back_init`, `act_guard_back`, `act_air_guard_back`, `src/pl_main.c`, `guard_back_start`, `guard_back_tick`, `guard_back_push`, `src/pl_pbgc.c`, `pl_work_move`, `src/pl_team.c`.)

- **On the ground**, the usual block recoil runs once before pushblock starts. Entry replaces the defender's recoil steps with an end marker. The ordinary recoil routine still runs, so an attack that uses the velocity-based `ATR_BACK_WORK` path can still move the defender or apply its ordinary wall recoil. The pushblock itself requests 26⅔ world X units per update for 6 updates, then 20 for 4, 13⅓ for 5, 6⅔ for 4, 3⅓ for 4 and 1⅔ for 4. That is 27 pushes totaling about 353⅓ units if every step applies in the same direction. The 28th update after entry ends the push, and the fighter runs its usual standing return checks, including guard, jump and crouch. (`act_air_recover`, `act_guard`, `act_guard_hold`, `act_guard_start`, `src/pl_main.c`, `dm_back_move`, `back_move_push`, `src/pl_dmg.c`, `pl_stand_ret`, `src/pl_act.c`.)
- **In the air**, entry skips the usual jump movement. The active routine keeps skipping jump movement, animation advance and landing checks while it requests 5 world X units per update for 27 updates, for 135 units with every push in the same direction. The 28th update after entry returns the blocker to normal jump, super jump or flight. The air routine holds the blocker up for the push, subject to any other game logic that moves the fighter. (`act_guard_end`, `src/pl_main.c`, `guard_back_tick`, `guard_back_start`, `src/pl_pbgc.c`, `pl_jump_ret`, `pl_sjump_ret`, `pl_jump_ret2`, `src/pl_act.c`.)

Each shove adds directly to the attacker's horizontal position. Its speed, action and hitstop are left to the usual game code. The shove goes behind the attacker's current facing, even if the fighters have switched sides since the block. If the attacker already has the wall flag for that direction, the shove is skipped and the step is used up. The attacker's wall is checked even when the blocker is cornered. A skipped shove does not move the blocker in its place. The usual wall checks can also clamp the resulting position, so the table gives requested movement, and actual separation depends on stage position and other movement. (`act_guard_back`, `act_air_guard_back`, `src/pl_main.c`, `guard_back_push`, `src/pl_pbgc.c`, `pl_wall_jump_ck`, `src/pl_act.c`, `WALL_RIGHT`, `WALL_LEFT`, `include/pl_work.h`, `pl_wall_wide_ck`, `pl_wall_ck`, `src/pl_sub.c`.)

#### Shots, assists and the next hit

The hit code keeps the work for the thing that hit and the fighter who owns it in separate fields. Pushblock reads the fighter field, `dm_at_w`, on every step, using the blocker’s current opponent if that field is empty. A shot such as Ryu's fireball has its owner's work number, so the owner is shoved from wherever they are and the fireball keeps its own movement. An assist's body hit selects the assist's own fighter work, so the assist is shoved. A later guarded hit from a different fighter can change who is shoved on the remaining steps. (`pl_hit_ck`, `src/hit.c`, `shl00_00_work_set`, `src/shl00_00.c`, `pl_work_clear_1p`, `pl_work_clear_2p`, `src/pl_sub.c`, `chain_off_rules`, `src/pl_com.c`, `pl_work_move`, `change_hyper`, `src/pl_team.c`, `act_guard_start`, `src/pl_main.c`, `guard_back_tick`, `src/pl_pbgc.c`.)

The defender can keep blocking during the push with the lever released. The usual rules for highs, lows and unguardable attacks still run. On the ground, the push routine keeps the fighter's stance while those rules also read the current Down input. The code therefore allows both ordinary highs and lows with Down held during a standing pushblock, or with Down released during a crouching pushblock. That follows from the two guard checks and the retained stance. It has not been checked in a match. A blow the defender fails to guard takes the ordinary hit path. (`pl_damage`, `dm_calc`, `guard_prot_set`, `src/pl_dmg.c`, `pl_char_set`, `src/pl_char.c`, `act_get_up`, `act_get_up_init`, `act_guard`, `act_guard_start`, `src/pl_main.c`, `guard_back_tick`, `src/pl_pbgc.c`.)

Chip is charged on contact, including the hit that made pushblock available and any later hit that still reaches and is blocked. The same chip rules and exceptions apply. What the shove can do is move a fighter far enough away that an attack box no longer reaches. Morrigan's Mirror Image body has its own guarded hit path. Its chip and guard mark can happen without granting guard stun or arming pushblock. (`play_move`, `src/s_play.c`, `box_ck`, `pl_hit_ck`, `src/hit.c`, `mirror_hit`, `pl_damage_mirror`, `guard_prot_ck`, `auto_guard_ck`, `dm_back_move`, `back_move_push`, `src/pl_dmg.c`.)

Pushblock uses its own steps instead of counting down normal block stun while it is active. A further normal guarded hit applies hitstop and writes its guard timer, leaving the push count alone. The ground exit can return straight to ordinary guard if the player still meets the guard conditions. That re-entry retains the stored timer, which can count down once ordinary guard hold resumes. The air exit returns to movement. A grounded Variable Counter can also end the push early if its own command and team and meter checks pass. Pushblock itself spends no meter and starts no cooldown timer. It clears the request on entry, and hits blocked during the push do not arm a second one. The next request needs a fresh block outside the push. (`act_get_up`, `act_get_up_init`, `act_guard_hold`, `act_guard_back_init`, `act_guard_back`, `act_air_guard_back`, `src/pl_main.c`, `guard_back_start`, `guard_back_tick`, `guard_back_push`, `src/pl_pbgc.c`, `dm_tbl`, `guard_prot_set`, `src/pl_dmg.c`, `pl_stand_ret`, `pl_catch_set`, `pl_dash_slide_set`, `pl_land_ck`, `pl_land_y_ck`, `act_jump`, `src/pl_act.c`, `pl_rbeat_cmd_ck`, `pl_nml_rule_src_ck`, `pl_nml_rule_level`, `src/pl_com.c`.)

#### Pushblock guard cancel (PBGC)

Read from the code at `6e1cd192` (line numbers are of that commit); not yet checked in a match. Players found this and named it. The game has no feature by that name: it comes from how the push ends, and it stays as it is (the user, 2026-12-15). This fork adds the PBGC frames, at the end of this section, so that more characters can use it.

A blow blocked during the push writes its guard time to `guard_timer` and gives its hitstop, but it leaves the push count alone. The push ends on its own clock. On the 28th update after entry the ground routine hands the fighter to `pl_stand_ret` and the air routine to `pl_jump_ret`. Neither clears `guard_timer`, and the push never counted it down. Special moves and hyper combos are refused for guard stun only while the fighter's action is a guard, `N_GUARD` or `N_AIR_GUARD`. Once the push has handed the fighter to standing, crouching, walking or jumping, the guard stun left by the later blow holds nothing back. (`guard_char_set`, `src/pl_dmg.c`, `act_guard_hold`, `src/pl_main.c`, `red_push_one`, `src/pl_pbgc.c`, `pl_stand_ret`, `pl_jump_ret`, `pl_jump_ret2`, `src/pl_act.c`, `com_ok`, `sp_ok_ck`, `assist_ok_ck`, `src/pl_com.c`.)

In updates of the blocking fighter, with hitstop pausing the push:

- **E**, the entry, and **E+1 to E+27**, the 27 pushes, as above.
- **E+28**, the exit. Each update reads commands before the action runs, so special moves and hyper combos are still refused on this update. What `pl_stand_ret` starts by itself can begin now: a jump with Up held, a crouch, a walk, a command normal or a normal from a fresh press, or a return to guard. (`pl_move_fight`, `src/pl_main.c`, `pl_stand_ret`, `src/pl_act.c`.)
- **E+29**, special moves, hyper combos and the dash can start.

In ordinary guard hold, a blow with guard time G leaves the fighter able to act G+1 updates after its hitstop ends: the hold routine counts G down after the hitstop, and the next update's command check sees zero. A blow blocked during the push after s pushes, counting the push of that update, leaves the fighter able to act 29 − s updates after its hitstop ends. The push therefore saves G + s − 28 updates. (`act_get_up_rise`, `act_get_up_roll`, `act_guard_hold`, `src/pl_main.c`.)

| Guard time of the later blow | Saves updates from push s | Most saved (s = 27) |
|---|---|---|
| 18 (the default; every special-move and hyper hit) | 11 | 17 |
| 14 | 15 | 13 |
| 11 | 18 | 10 |

On the blow that armed it, the push costs recovery instead: the fighter acts at E+29, against E+G after an ordinary block, 11 updates later for G = 18. Only two rows of the hit tables give a guard time of their own (1 and 16); the rest take the defaults of 18, 14 and 11, so the push outlasts any single blow's guard stun. The cancel pays only when a second blow lands late in the push. (`guard_char_set`, `src/pl_dmg.c`, `guard_time`, `include/pl_data.h`.)

Doing it:

- The command reader runs every update before the hitstop check, so a motion can be entered during the push and its hitstops. Each lever step must follow the one before within 12 to 17 updates, picked at random per step; offline, the home game's command-time option adds 10 updates per setting, never over the network. A command with `COM_FIX_TIME` (unfly's) waits 15 updates for each step and draws no random number. After the last direction the button has a 15-update timer, counted down before each check: a light button counts while at least 2 are left, 13 updates counting the one with the last direction, and a heavy button while at least 4 are left, 11 updates. (`pl_move_fight`, `src/pl_main.c`, `air_dash_y_tbl`, `pl_chouhatsu_ck`, `com_nml_start`, `com_nml_ck`, `com_hold_wait`, `com_hold_release`, `com_sw_ok`, `src/pl_com.c`.)
- The button step reads a change of the button, a press or a release (`pl_sw_new ^ pl_sw_old`). A press refused during the push leaves the command waiting at its button step, so releasing the button on E+29 or later, inside the button window, starts the move. (`com_nml_ck`, `com_nml_start`, `src/pl_com.c`, `pl_sw_set`, `src/pl_sub.c`.)
- Holding back or down-back on the exit update, while any of the opponent's hit works has an attack out (shots included), returns the fighter to guard through `pl_guard_req_ck`. `act_guard` keeps `guard_timer` when the action before was a guard, so the old guard stun resumes and the cancel is lost. A motion that never touches back, such as →↓↘, avoids this. (`pl_guard_req_ck`, `em_atck_out_ck`, `act_guard`, `src/pl_act.c`.)
- The air exit goes to the jump, where air special moves and hyper combos can start from E+29 under their own air rules. (`red_push_one`, `src/pl_pbgc.c`, `pl_jump_ret`, `pl_jump_ret2`, `src/pl_act.c`.)

The example players know is Cable's PBGC into Psimitar against Sentinel's Hyper Sentinel Force, cancelled into the air Hyper Viper Beam. These numbers are estimated from the code, not measured:

- Hyper Sentinel Force fires three drone waves, one every 30 of Sentinel's updates. Each blocked hit gives hitstop 10 and guard time 18. The push shoves Sentinel, who owns the drones, and the drones keep flying. (`hforce_fire`, `src/s_pl34.c`, `hit_dt_34`, `data/hit_dt34.c`.)
- If wave 2 is blocked 30 updates after wave 1, with wave 1 at t = 0: hitstop runs t = 1 to 10, with LP+HP pressed in it; entry at 11; wave 2 at 30, after 19 pushes; hitstop 31 to 40; the last 8 pushes 41 to 48; exit at 49. Cable can start a special move at 50. An ordinary block of wave 2 would have held him until 59, 9 updates later (18 + 19 − 28), with wave 3 due near 60.
- Psimitar (→↓↘+P, ground only): its first two poses, 2 and 2 frames, use frame-box row 0, which has no body box, so nothing can hit or throw Cable for 4 frames. The third pose (row 83) brings the attack box and body boxes. Started 1 to 4 frames before wave 3 connects, it passes through. (`com_psimitar`, `psimitar_ck`, `src/s_pl17.c`, `pl17_special_09`, `data/char_17.c`, `frame_box_17`, `data/frame_box17.c`.)
- Starting a special move sets `cancel_timer` to −1, so a hyper combo can cancel it only on frames whose attack flag is `ATK`. Psimitar leaves the ground after its first 8 frames. In the air its `ATK` frames are the first 6 of the rise and the 14 of the pose set at the top of the rise: that is the window for Hyper Viper Beam (↓↘→ + LP+HP), which also needs a gauge level and the jump's one air command. Sentinel is still in his hyper's recovery. (`act_st_set`, `src/pl_act.c`, `sp_ok_ck`, `sp_ok_cut_ck`, `assist_ok_ck`, `src/pl_com.c`, `hviper_ck`, `jump_com_ck`, `psimitar_move`, `psimitar_rise`, `psimitar_top`, `src/s_pl17.c`, `pl17_special_10`, `data/char_17.c`, `hforce_end`, `src/s_pl34.c`.)
- Measured in the port (below, with Ryu as the defender): wave 2 is guarded 18 updates into the push and leaves 8 updates of guard stun at the exit. A defender who lets go of back and does nothing is hit by wave 3 on the 7th update after the exit.

**The PBGC frames.** This fork's (bead 58d, from the user's design of 2026-12-15), so that a PBGC pays for characters without an invincible move: the first move started after a PBGC is invincible for its first 6 frames. The code cited is this fork's. Measured in the port on 2026-12-15 with `--measure-movelist` probes (the setup token `p2pbgc`), `MVC2_PB_TRACE` and `MVC2_GUARD_TRACE` (`ports/docs/measuring.md`, `ports/docs/environment.md`).

- **When it is a PBGC.** A blow guarded during the push also writes its guard time to `pbgc_stun`. Each push update counts it down, as the guard's hold would count `guard_timer`, and hitstop stops it as it stops the push. If any is left on the exit update, the push cut that guard stun short: that is a PBGC. A push in which no blow was guarded, or whose last guard stun ran out before the exit, gives nothing. (`guard_char_set`, `src/pl_dmg.c`, `guard_back_start`, `guard_back_tick`, `src/pl_pbgc.c`.)
- **The window.** 10 updates, the exit update and the 9 after it. The first action the fighter starts in them takes the frames: a normal, a command normal, a special move, a hyper combo, a throw, a jump, a super jump, or a dash on the ground, backward or in the air. Guarding, walking and crouching are not actions and leave the window open. Being hit or thrown closes it, and so does the first action. (`pbgc_action_ck`, `src/pl_pbgc.c`, `PBGC_WINDOW`, `PBGC_INV`, `include/pl_pbgc.h`, `pl_move_fight`, `src/pl_main.c`.)
- **The frames.** 6 updates from the action's own first update: nothing hits the fighter (`dm_flag` 0, shots included) and nothing throws it (the throw timers are held at 1 or more). The 6 are counted as the other timers are, so hitstop pauses them. (`pl_move_fight`, `src/pl_main.c`.)
- **Holding back at the exit** still returns the fighter to guard with the old guard stun, as above. The guard's start update (`act_guard_start`) still takes a normal or a command normal, which then takes the frames; special moves wait for the stun to run out. (`act_guard`, `act_guard_start`, `src/pl_main.c`.)
- **The bar.** The bar that shows a fighter's hit stun, by the opponent's combo count (`ef12_bar_draw`, `src/ef12_bar.c`), shows the PBGC too, in violet, whenever it has no hit stun to show. During a push that will end in a PBGC, from the update the later blow is guarded, it fills with the push's progress; in the window it is full, pulses and reads PBGC OK, until the first action, a hit or a throw ends it. (`pl_pbgc_bar_get`, `src/pl_pbgc.c`; `ef12_disp`, `src/ef12.c`.)

Measured, Sentinel's Hyper Sentinel Force against Ryu, who pushblocks wave 1 at once and lets go of back during the push: wave 2 leaves 8 updates of guard stun at the exit. Doing nothing, Ryu is hit by wave 3 on the 7th and 9th updates after the exit, 19 damage. A 5LP pressed on the 1st, 3rd or 5th update after the exit is invincible for 6 frames and is hit on the next one, 11 damage. A 5LP pressed on the 7th update after the exit is invincible through the 12th, and both of wave 3's hits miss. A jump on the 3rd update after the exit is not hit either. With Ryu's 5HP followed by Guile's assist shot, which Ryu guards late in the push (7 updates of stun left), a 5LP on the 9th update after the exit takes the frames and one on the 10th does not. Ryu's Shinkuu Hadouken guarded in the push leaves no stun at the exit, so there is no window.

#### Red Pushblock

This fork's (bead 8qx, from the user's design of 2026-12-15): a pushblock paid for with a gauge level that pushes every opposing fighter twice as far, against situations that are hard or impossible to escape. Measured in the port on 2026-12-15 with `--measure-movelist` probes and `MVC2_PB_TRACE` (`ports/docs/measuring.md`, `ports/docs/environment.md`).

- **Asking for it.** LP+HP and a kick (LK or HK) together, where an ordinary pushblock could be asked for. The punches go through the ordinary chord check; the kick must be down on that sample and not down three samples before. A kick pressed while an ordinary request waits to start (during hitstop), with both punches still held, turns the request red. The request is `guard_back_flag` −2 (`GUARD_BACK_RED`) in place of −1; when the push can start is the ordinary pushblock's rule. The computer never asks for it. (`pl_air_dash_sw_ck`, `dash_cancel_ck`, `red_push_kick_ck`, `src/pl_com.c`, `GUARD_BACK_RED`, `include/pl_work.h`.)
- **Paying.** The level (144 points) is taken when the push starts, not on the press. A side with less starts an ordinary pushblock and pays nothing, and a request that another guarded hit replaces before it starts costs nothing. With the training's infinite gauge nothing is taken (`pl_gauge_pay`). (`act_guard_hold`, `act_guard_end`, `src/pl_main.c`, `pl_gauge_pay`, `src/pl_dmg.c`.)
- **What moves.** Each step moves every fighter of the opposing side that is in the fight (`be_flag`: the point and any partner on screen, as an assist or coming in), and the fighter whose blow was guarded if it is not one of them. Each is moved away from the defender, by where it stands (behind its own facing when exactly level with him), and skipped while it is held at the wall on that side, as the ordinary push is. The step is twice the ordinary one: on the ground 53⅓ world X units for 6 updates, then 40, 26⅔, 13⅓, 6⅔ and 3⅓, about 706⅔ in all; in the air 10 a step, 270 in all. The number of steps (27, ending on the 28th update), the guard during the push, chip and PBGC are the ordinary pushblock's. (`act_guard_end`, `src/pl_main.c`, `guard_back_start`, `guard_back_tick`, `pl_pbgc_bar_get`, `src/pl_pbgc.c`, `act_guard_back_init`, `src/pl_main.c`.)
- **The screen edge.** The usual wall checks stop a fighter at the edge of the screen, which follows the fighters. Against a cornered defender the point stops there: in the probe (Ryu's 5HP against a cornered Ryu) the red push moved the point 480 units, to 570.6 from the defender, where the ordinary push moves him 353. Against the point, twice as far mostly means to the far edge of the screen. A partner on screen as an assist took all 27 of its shoves (706⅔ units) in the probe of Guile's assist shot, while the point beside it stopped at the edge.
- **The look.** The guard wave is red (each piece's fade times 1.0, 0.1 and 0.1, `guard_wave_set_col`); the sound is the ordinary one (68). (`act_guard_hold`, `src/pl_main.c`, `guard_wave_set_col`, `src/guard_back_ef.c`.)

#### The PC training dummy

The dummy reads the active fighter's `can_pushblock` bit and guard timer before supplying input for the next game frame. The bit means the marker and guard timer are both positive, so it can be set during hitstop. The dummy sends one sample of LP+HP through the regular game input. A new attempt is chosen when the dummy sees eligibility go from false to true. Hits that keep eligibility true share the same attempt. (`dc_training_get_dummy_info`, `src/dc/training_api.c`, `main`, `ports/port/sdl/main_sdl.c`, `run_pushblock`, `training_dummy_apply_p2_input`, `ports/port/training/training_dummy.c`, `id_format_buttons`, `ports/port/training/input_display.c`.)

- **INSTANT** sends the chord on the first eligible call. (`run_pushblock`, `ports/port/training/training_dummy.c`.)
- **LATE** waits six eligible calls and sends on the seventh, or sends as soon as it sees at most three ticks left on the guard timer, whichever happens first. These are dummy input calls, so the six-call wait can run during hitstop. (`TD_LATE_PB_FRAMES`, `TD_LATE_PB_MIN_GUARD`, `run_pushblock`, `ports/port/training/training_dummy.c`.)
- **RANDOM** uses one random bit to choose either a delay of zero to five eligible calls or a delay of 255. The long delay effectively skips a normal block window. (`run_pushblock`, `td_next_rand`, `ports/port/training/training_dummy.c`, `guard_char_set`, `src/pl_dmg.c`, `act_guard_hold`, `src/pl_main.c`.)
- **RED** sends LP+HP+LK, the Red Pushblock, on the first eligible call, as INSTANT does; with less than a gauge level the game starts an ordinary pushblock. As with every setting, a second guarded hit on the next frame (an assist's shot and the point's blow together) replaces the request before the push starts, and the dummy does not press again while eligibility stays true. (`run_pushblock`, `ports/port/training/training_dummy.c`, `TDUMMY_PB_RED`, `ports/port/training/training_dummy.h`.)

The guard setting supplies directions separately. A Variable Counter that takes over the directions suppresses the pushblock attempt on that call. An active Counter Tag returns its input early, and a selected tech input can take priority over the punch bits. Timing the chord still leaves the normal engine command and guard-state checks in charge. (`training_dummy_apply_p2_input`, `ports/port/training/training_dummy.c`, `pl_air_dash_sw_ck`, `src/pl_com.c`, `act_guard_hold`, `act_guard_end`, `src/pl_main.c`.)

These timings are read from the source. In particular, the total movement comes from adding the per-update values. Exact on-screen separation at the wall, the high/low cases above, which hit wins when an assist and point attack connect on the same step, and dummy timing during hitstop remain unchecked in a running match.

### The clock, the win and the score

`vs_sys_move` (`src/vs_sys.c`) is the fight's own state machine, on `vs_st`: a wait, the entrances, the start message,
the fight, the wait for everyone to finish, the win pose, and the way out.

When `VS_READY` issues the READY cue, each human-controlled point fighter can move as soon as their entrance ends.
They can walk, crouch, jump, hold a guard direction, and use their usual ground and air dash inputs. During READY,
only the dash checks read the dash shortcut. Combat commands and combat hit detection stay locked, including attacks,
specials, hypers, throws, assists, tags and taunts; the fighters still push each other (`hit_ck0` runs `push_ck_all`). Super jumps and flight also wait for `VS_FIGHT`. Combat controls
resume at that transition, including the existing opening throw lock. `fight_frame` increments after the first full
`VS_FIGHT` frame, so the announcement uses none of the counter-tag opening window.

- **The clock** starts at 99 (`round_time`). How many frames one count lasts comes from the TIMER SPEED setting
  (`time_speed`): 180, 120, 90 or 70.
- **A KO.** `ko_ck` adds up each team's three vitals every frame. A team with none left has lost.
- **Time over.** The team with more total vital wins, and equal totals are a draw. There are no rounds: a fight is one
  long round between two teams of three.

Score only counts against the computer (`score_add`). Points come from the first attack of the fight, from every hit
(by its damage), from combos (hits times hits, in thousands), and from the end bonuses for vital and time left.

### Counter hits and punishes

The game has no counter hit: a hit does the same to a fighter who is attacking as to one who is standing, and the one
"COUNTER" it shows is the Variable Counter's. The mod derives both from the animation data (`src/pl_punish.c`,
`include/pl_punish.h`). The data has no startup, active and recovery columns, but the `atck` byte of a frame line says
which is which (`include/char_tbl.h`): `ATK` (0x80) while the attack is on its way or can hit, `ATE` (0x40) in the
frames after the last that can hit. `pl_punish_phase` reads the line a fighter is on: `ATE` is the recovery; `ATK` is
the startup until a frame of the animation has an attack box (or a throw's box), and the active frames from then on.
The gaps between the hits of a multi-hit move keep `ATK`, so they stay active. Only the point fighter (`team_no` 0) in
`PL_FIGHT` and `PL_NORM`, with `act_st` a normal, a command normal, a special, a hyper combo or an assist call, has a
phase. A fighter who throws a shot reads startup and then recovery, since the shot is the attacker.

Once a move has shown `ATK` or `ATE`, its unmarked tail counts as recovery too. Strider's Excalibur keeps its special
through the fall and landing (`jexcalibur_fall` and `jexcalibur_land`, `src/s_pl05.c`). An ordinary landing after the
attack has ended and a whiffed throw read none. Each `act_st_set` (`src/pl_act.c`) clears the previous move through
`pl_mod_move_start` (`src/pl_mod.c`), even on a chain or cancel into the same act. Three places within an act also
clear it. Morrigan rises for the next catch between the ground and air hits of Darkness Illusion (`illusion_hits`,
`src/s_pl03.c`), her air version clears it on every frame of its hits (`jillusion_hits`, `src/s_pl03.c`: the data leaves
the last three frames of that animation unflagged, and the turn and the dive follow), and Strider can act again
when he returns to the wall cling (`stick_wait_init`, `src/s_pl05.c`).
An explicit flag always wins, even when the data goes back to `ATK` after `ATE` as in Strider's Gram.

`pl_punish_hit` runs from `pl_damage` before `combo_hit2`, and at the top of the three throw setters
(`pl_catch_set`, `pl_sp_catch_set`, `pl_ef_catch_set`, `src/pl_act.c`). It classifies only a hit that starts a combo:
the fight is live (`VS_FIGHT`), the defender is on the other side, is a point fighter in `PL_NORM`, has no hit counted
(`dm_hit_cnt` 0) and the hitter's side has no combo (`combo_total` 0). Then a defender in the recovery makes it a
**punish**, one in the startup or active frames a **counter hit**, anything else neither. A punish raises the side's
`punish_cnt` and asks the front words for PUNISH (`ef12_ck_punish`, `src/ef12.c`: word 15, the combo count's place and
style; the word is taken once, it never shows over a round-over word, and since a hit is one kind it never shares the
screen with a counter hit, which has no word). Later hits of the combo find `dm_hit_cnt` or `combo_total` set and count
nothing. Per work, `pl_punish_tick` (from `pl_move_fight`, after the routine, skipped in hit stop) counts the frames of
the recovery so far. The statics are bss, so the rollback keeps them and nothing reads them in the fight: they are not
in the checksum. `pl_punish_reset_all` clears them from `pl_mod_round_reset`.

Whiffed or guarded makes no difference to the recovery. The frames left count consecutive `ATE` frames in this
animation (`pun_left`, `src/pl_punish.c`). Code can hold or cut short an animation. On an unmarked tail only the
current frame is certain, so the count is 1 even if the animation loops until landing. The elapsed count runs across
animation changes. Both counts include this frame, so their sum less one estimates the recovery. A long tail or a
later animation (Ken's Tatsumaki) can reveal the risk only as the move runs. A move is **risky** when that estimate
or the animation's own `ATE` count is `PUNISH_RISKY_MIN` (20) frames or more: Ken's LP is 8, his standing HP 16, his
Shoryuken 21 to 27 (the medians of the cast's data are 14 for normals, 18 for specials, 21 for hyper combos).
`MVC2_PUNISH_TRACE=1` logs a `PUNISH` line for each combo's first hit with the verdict and the defender's state.
It also logs the side when the front words show PUNISH.

The host reads the counts, and each fighter's phase, recovery, invincibility and risk, through the training API's
`get_punish_info` (ABI 15, `dc_training_get_punish_info`, `src/dc/training_api.c`; the structs
`MVC2_TR_PUNISH_INFO` and its parts are in `ports/port/include/mvc2_training_api.h`). Its invincibility has two bits:
nothing can strike the fighter (`dm_flag` 0 or a frame with no body box) and nothing can throw him; `invuln_left` is the
free run that remains, from the script, the PBGC's frames or the catch timer.

The same call gives the PBGC for each fighter: `pbgc_left`, the updates left in which a first action still takes the
frames, and `pbgc_wait`, the updates until a push opens the window (`pl_pbgc_frames_get`, `src/pl_pbgc.c`). For each
side's point it gives the frames of flight left and its power-ups (`tr_fly_left`, `tr_buffs`, `src/dc/training_api.c`), and the
snapshot gives what the point has used of its jump (`tr_air_used`, `src/dc/training_api.c`). `MVC2_CS_READY_SNAPSHOT` set to 1 also
lets `get_dummy_info` and `get_char_state` answer in a versus fight; without it they answer in the training only.

### What the mod resets, and where

The mod's state is cleared through `src/pl_mod.c`, not by statements written into Capcom's lifecycle functions.
`include/pl_mod.h` opens with the list of every mod static and every field of `PLAYER_WORK`'s tail with the function
that resets it; a new system is added to that list. The rule: **state stays in its system's file, and its reset is
called from `pl_mod.c`.** The file defines functions only: the game's data lies in the order of the objects, so a
table or a static in `pl_mod.c` would move all the data after it. Capcom's functions call the seam at these places:

- `vs_round_init` (round start, and a training restart) calls `pl_mod_round_reset`: the bounce state, the PDS state,
  the punish's counts (`pl_punish_reset_all`), the counter tag's statics and the tag statics of the teams (`pl_tag_pre_fight_clear`, which `team_change_ck` also
  runs every frame before `VS_FIGHT`).
- `pl_work_clear` (game start) calls `pl_mod_match_reset`: the counter tag's statics.
- `pl_work_set` (each of the six works, at a round start and a training restart) calls `pl_mod_fighter_init`.
- `combo_reset` calls `pl_mod_combo_reset` on the fighter whose combo ends, before its early returns: the reverse
  beat's penalty, the spent bounces and the PDS counts (the last two stay while the fighter is still a doll of
  Anakaris's curse). What `combo_reset` does to the attacking side stays in it.
- `act_st_set` calls `pl_mod_move_start` once `act_st` and `old_act_st` are set: PDS's use counter, the wall
  splat's move counter and, when a string of normals ends, `nml_used` and `rb_cmd`. A work whose `work_no` is no fighter's
  is left out: the select screen's labels ask a character's code on such a work (`sel_assist_move`, `src/sel_label.c`). The `dash_slide` clear of
  `pl_act_set` stays where it is: it has to run before `act_jmp[act]`.

---

## Worked example: Ryu throws a fireball

You press down, down-forward, forward and light punch. Here's everything that happens, in order.

**1. The motion.** Every frame, `pl_wait_com_ck` calls slot 1 of Ryu's table, `pl00_com_ck`. One of its checks is the
Hadouken's, which runs `com_nml_ck( pl_w, com_hadou, &pl_w->com_w )`. Over a few frames the `COM_WORK` steps through
down, down-forward and forward. Then the light punch changes state, and the command is done.

**2. Can the move start?** `com_ok` checks that Ryu is on the ground (`COM_GROUND`) and that `sp_ok_ck` has no
objection. Then Ryu's own check adds one more rule:

```c
if( !pl_w->sjump_flag && lw->shot_flag ) return 0 ;
com_sw_set( pl_w, &pl_w->com_w ) ;
pl_w->routine_1 = PL_NORM ;
pl_w->routine_2 = pl_w->routine_3 = 0 ;
pl_w->pl_sp_type = pl00_sp_hadou ;
act_st_set( pl_w, N_SPECIAL ) ;
```

`shot_flag` is set while one of his ground fireballs is out, so it's one at a time. Otherwise the button's strength is
noted (`atck_level = 0`, light), the move's number goes in `pl_sp_type`, and the action becomes `N_SPECIAL`.

**3. The routine.** Still in the same frame, `player_move` gets to the `act_st` table. For `N_SPECIAL` that's slot 8,
`pl00_sp_atck`, which picks a routine by `pl_sp_type`. The Hadouken's has two steps, on `routine_2`. The first adds a
little gauge and starts the animation with `pl_char_set( pl_w, Char_Special, pl_w->atck_level )`: group
`Char_Special`, animation 0 for light. Heavy punch would give animation 1.

**4. The animation.** In `data/char_00.c` that's `pl00_special_00`. Its first three lines are six frames of wind-up (1,
4 and 1). The fourth has 0x80 in its `type` column and a voice in its `se` column. No box row in the whole animation
has an attack box: Ryu's own body never hits anything here.

**5. The signal.** The routine's second step calls `pl_char_move` once a frame and watches for the signal:

```c
if( pl_w->cg_type ){
	pl_w->cg_type = 0 ;
	shl00_00_set( pl_w, 0 ) ;
}
```

On the seventh frame the script's `type` shows up in `cg_type`, and the fireball is born on exactly that frame. The
rest of the script is recovery, and when it runs out Ryu stands again.

**6. The fireball.** `shl00_00_set` (`src/shl00_00.c`) takes a work from the pool, into the shots' list, and sets its `jmp_addr`
to `shl00_00_main` and its `master_w` to Ryu. The shots' list runs after the fighters, so its first step comes later in
the same frame. In that step the new work copies Ryu's picture and animation tables,
so it draws from his sprites and hits with his attack rows. It gives up at once if Ryu's animation has changed since it
was asked for (he was hit first). Then it sets Ryu's `shot_flag` and reads its row of `shl00_00_tbl`, picked by
strength:

```c
{ -6, 0, -96, 113, 11, 48 },		/* light */
{ -9, 0, -96, 113, 12, 48 },		/* heavy */
```

A speed across and up, a place to appear in front of Ryu, an animation and an attack row. The light one moves 6 a
frame, the heavy one 9, and that's the whole difference between them. It then starts its own animation with the same
`pl_char_set` a fighter uses.

**7. Flight.** Each frame the fireball asks three questions, then moves:

```c
if( !scr_in_x_ck( ew ) )	/* off the screen: free the work */
if( ew->hit_flag )		/* it hit something */
if( ew->hit_box_no )		/* something hit it */
ew->pos.x += ew->spd.x ;
pl_char_move( ew ) ;
hit_work_set( ew ) ;
```

Its animation frames use box row 66 of Ryu's table: one attack box and one body box. The body box is why two fireballs
cancel each other out.

**8. The hit.** `hit_ck0` finds the fireball's attack box over one of the opponent's body boxes and records it.
`pl_damage` reads attack row 48 (0x30, the second row shown earlier): 14 damage, class `A_SPECIAL`, so it chips when
guarded. The opponent reacts or guards, and the opponent and the fireball take the row's hit stop. Ryu does not: the
fireball's `atck_flag` lacks `HIT_OWNER`. On its side, the fireball sees its `hit_flag`, switches to its fading animation,
clears Ryu's `shot_flag`, and frees its work when that animation ends. Ryu can throw another.

The whole chain in one block:

```
pl_sw_set -> pl00_com_ck -> com_nml_ck( com_hadou ) -> pl_sp_type -> pl_tbl[TBL_SP_ATCK] -> pl00_sp_atck
-> pl_char_set( Char_Special, 0 ) -> cg_type -> shl00_00_set -> work_get -> shl00_00_tbl
-> hit_work_set -> hit_ck0 -> pl_damage -> hit_data_tbl[48]
```

Every arrow is an index, a pointer or a table slot. Every other fireball in the game goes the same way, with its own
module and data.

---

## The computer player

The computer doesn't have its own way of moving a fighter. `em_play` (`src/em_play.c`) runs at the top of a computer
fighter's frame and fills in `pad_sw`, the same switches a human's stick would. What it presses comes from data: five
of the nine parts of each character's data are for the computer.

**Scripts.** The computer plays from command lists written in a small language (`include/cpu_cmd.h`). This one is
from `data/taiki00.c`, Ryu's lists for when not much is happening:

```c
const Uint8 taiki00_cmd_02[] = {
	STAND,
	IF_DIST( 64, 240, 32, 128 ),
		WALK_B( 64 ),
	CMD_ELSE,
		IF_DIST( 64, 240, 160, 128 ),
			WALK_F( 64 ),
		CMD_ELSE,
			WAIT( 20 ),
		CMD_ENDIF,
	CMD_ENDIF,
	...
```

If the opponent is close, walk back. At middle distance, walk forward. Otherwise wait. Each command is a routine in
`src/em_script.c`: walks, dashes, jumps, attacks, guards, throws, calling a partner, and tests of distance, vital,
gauge, the clock and chance.

**Modes.** Each frame, a row of event checks looks at what both fighters are doing, and an event can switch the
computer to another mode with its own lists (`data/wariXX.c`): a throw is in reach, it has just guarded or been hit,
it's getting up, the opponent is dashing, jumping or flying. When an attack is coming, the list is picked by the
*attack*: every attack row has a number (`cpu_answer_no`) that picks the computer's answers to it from
`data/yokXX.c`. Whether a mode is taken, and which of its lists runs, is a draw of `Rnd` against tables of 32 entries.
The tables are indexed by the level of play, so a stronger computer runs the same lists with better odds.

**The level of play** is `cpu_level_work.level`, 0 to 31 (`src/cpu_level.c`). It rises with the time a fight
lasts: outside versus mode both sides earn points every five seconds, and the level is the human side's points in steps
of 80. The routines that would add points for the share of attacks that land (`cpu_level_hit`) and take points away
(`cpu_level_down`) are never called, so the level doesn't follow how well the human is doing. A table caps it, by the
DIFFICULTY setting and by which of the eight fights this is, so the first opponents can't play at full strength however
long a fight lasts.

**One shortcut.** The computer doesn't waggle its stick through special-move motions. The script command `SP_CMD`
names the move by number, and `com_nml_ck` starts with this:

```c
if( pl_w->cpu_flag ){
	if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) return com_ok( pl_w, com, cw, 0 ) ;
	return 0 ;
}
```

The motion counts as done. Nothing after it is skipped: `com_ok` still asks whether the move can start, so the
computer can't do anything a player couldn't do from the same position.

---

## Sound

The game makes no sound itself. It sends requests to Sega's sound driver, and they all go through `src/sound.c`.

- **Music** is streamed from the ROM board. `stream_req` picks one of 14 streams, and each stage has its own. A fight
  asks for its stage's song through `stage_stream_req`, and the pause holds the music (`adx_pause`). On the PC port the
  training differs: its pause leaves the music playing, and a jukebox (`training_jukebox_host`, `src/sound.c`) can
  make `stage_stream_req` ask for another stage's song, and start one at once.
- **Sound effects and voices** are in packs loaded into the sound memory: common ones, and one for each character in the
  fight. `pl_se_req` plays a common effect and `voice_req` a character's voice, and both pan the sound to the side of
  the screen the fighter is on.
- An animation frame can ask for a sound itself, through its `se` column (`cg_se_req`). Most swings, steps and shouts
  start that way, from the script.
- `sound_req` drops every request during attract mode unless the operator has demo sound on.

---

## The test program

The second program in the ROM is small. Its `main` (`v0.6.84.5.2:src/test/main.c`, removed from the tree after that tag, the last version tag that holds `src/test/`) calls the same `system_init` and then runs
`test_main` once a frame. From the game, `test_mode_jump` hands over to the board's own test menu through Sega's
library, and the game test is started from there.

Its menus (`v0.6.84.5.2:src/test/test_mode.c`, in the same tag) are:

- INPUT TEST: shows every switch as the I/O boards report it.
- GAME DATA: the book-keeping counters.
- GAME CONFIGURATION: edits the operator settings, and saves them to backup memory on the way out.
- ROM BOARD TEST: adds up every ROM on the ROM board and compares the sums with a table (`rom_sum_tbl`), printing GOOD
  or BAD next to each.

---

## The Dreamcast version

The home version is the same game, built from the same files with `TARGET_DC` set. Most of this tour holds for it
unchanged: the frame loop, the works, the fight, the characters. The differences are in where things come from and in
what's wrapped around the fight.

### Loading from the disc

The cartridge has all its ROMs on the bus at once, so the arcade game reads its data in place. The Dreamcast has 16 MB
of memory and a disc, so `src/dc/am_load.c` reads files instead: `file_name_tbl` names all 712 of them, and the files
for the scenes and the fight are read in the background, through queues, while the game keeps drawing.

The biggest change is the character code. On the arcade, all 59 character modules are linked into the program, and
`pl_work_init` calls the right `plXX_tbl_set` from a table. On the Dreamcast they aren't in the program at all. Each
module is linked on its own, six times over, at six fixed addresses (0CE30000, 0CE38000, and so on, 32 KB apart): one
for each of the six fighters in a match, two teams of three. Those are the files `S_PL00A.BIN` to `S_PL3AF.BIN`. When a
fighter is set up, `tex_load.c` loads its character's file for that place, and `pl_work_init` calls the address of that
place instead of a name:

```c
#ifdef TARGET_DC	/* the characters' modules load at six places, one for each player */
	static void ( *tbl_set_jmp[6] )( PLAYER_WORK *pl_w ) = {
		( void ( * )( PLAYER_WORK *pl_w ) )0x0ce30000, ( void ( * )( PLAYER_WORK *pl_w ) )0x0ce38000,
		...
```

A loaded module calls back into the main program by name, so each file is linked against the main program's symbols.
That's why there are six of each: the same code at six addresses.

### The home menus

There's no coin to wait for. The game starts at a ring of modes (`src/dc/home_menu.c`, drawn by the `dm0c_` files),
numbered `HOME_ARCADE` to `HOME_RECORDS` in `include/system.h`: arcade, versus, training, options, memory card,
network, SECRET FACTOR, score attack and records. Arcade, versus, training and score attack go into the arcade game with
their rules set, and come back to the ring when it ends.

- **Training** runs an ordinary fight with a pause menu over it (`pause_*.c`) and the settings in
  `training_work`: how the dummy guards, whether it recovers in the air or changes partner, the speed, and gauges
  that fill by themselves. They reach the fight through `Sys`, as `Sys->dummy_guard` and the rest. The menu's
  pages are `training_menu_0..4` in `src/pl_sw.c`. On the PC port a sixth, `training_menu_5` (under `HOST_PORT`,
  `menu_disp` 6), is what `TRAINING MENU` opens at once, in place of the native first page (the native pages stay
  for a build that gives no tabs): seven tabs, `MENU` (resume, restart, character change, who plays the dummy, exit
  training), the controls screen's training options (its pages 2, 4 and 3: `DISPLAYS`, `FIGHT` with the game's own
  rules and the dummy's behaviour added, and the dummy's three sub-pages) and a read-only `KEYBINDS`. The game keeps
  the tab and row in `training_work.cursor2`/`cursor3` and reads the pad. The host reads them each frame through the
  training API's `menu_page` (`dc_training_menu_page`, `src/dc/training_api.c`), acts through the same row code as F1 (`menu_game_poll` in
  `ports/port/sdl/menu_sdl.c`), draws the page on the training HUD layer, and hands back the row counts through
  `menu_page_set`. What only the game can do goes through `menu_native` (ABI 9, `training_menu_native_host` in
  `src/pl_sw.c`): the native settings (`training_work`'s fields, which the page reads and steps), the commands the
  menu does on its next frame (resume, restart in place with `training_restart_host`, back to the select with
  `training_restart`, the native QUIT TRAINING? window, who plays the dummy) and whether a character is on either
  team, which is how the `CHARACTERS` tab lists only the states of the fighters in the fight. So both menus read
  and set the same values.
  The menu's own pictures (the backdrop, the native pages and the QUIT TRAINING? window) are models of the stage's
  file, taken from `obj_stg` by number, and only the training's own stage (`STAGE_TRAINING`, `include/work.h`) has them
  (`training_menu_obj_ck`, `src/pl_sw.c`). On the light kick's random stage (`stage_lk_decide`, `src/sel_decide.c`) the held
  fight stays on the screen behind the port's page (`play_move`, `src/s_play.c`), QUIT TRAINING? is written in the pause's own
  window (`training_quit_mes`, `src/pl_sw.c`), and a build that gives no tabs does not open the menu there.
  The PC port keeps these settings between sessions: the host writes each change of the pause pages to `mvc2.cfg`
  (`tr_*`, read through the training API's `get_settings`) and hands them to the game through `set_saved` (ABI 11);
  `training_init` starts a training session from them, never a versus or network game, and a canonical boot clears
  them so a replay runs on the carried settings of its file only. The dummy mode is not saved,
  as it sets who plays the other side. `ports/port/training/training_persist.c` has the rest. The settings blob's tail
  positions and flag bits are named in `ports/port/include/mvc2_training_api.h` (`MVC2_TR_BT_*`, `MVC2_TR_BLOB_*`), which
  also pins the sizes of the structs the bridge fills and holds the layout rule of the patch ABI (`MVC2_PATCH_ABI`;
  from ABI 13 a patch reports those sizes through `sizes`, and `patch_program_for_abi` in `ports/port/sys/patch_dll.c`
  hides the snapshot and the dummy of a patch whose layout is not the host's).
  The settings are one table, `training_setting_tbl` at the end of `src/pl_sw.c` (declared in `include/system.h`
  with `TRAINING_SETTING`): a row per field of `training_work` with how many values it takes, its default, and its
  place in the host's three orders (`MVC2_TR_NF_*`, `MVC2_TR_SAVED_*`, the tail of the blob). `training_saved_keep`,
  `training_init`, `training_field` (`menu_native`'s settings), the native pages 2 and 4 and the blob's tail
  (`dc_training_get_settings` and `dc_training_set_settings` in `src/dc/training_api.c`) loop over it, and from
  ABI 14 the training API's `settings_table` hands it to the host, which keeps its own copy of the numbers only for a
  patch without that entry. ABI 15's `get_punish_info` hands it the punish counts and each fighter's move phase (`MVC2_TR_PUNISH_INFO`). A new setting is a field of `TRAINING_WORK`, a row, the count in `system.h` and the
  label of its row in the port's page (`menu_sdl.c`).
- **The SECRET FACTOR** (`secret.c` to `secret_3.c`, drawn by `dm0f_`) is a shop. Playing earns points, and the
  shop offers three goods at a time: a hidden character, a second colour for one already opened, or the next of
  seven extras (the first costs 1,000 points, and each after it 500 more). What has been bought is kept in the
  memory card's save (`vms_work`).
- **The memory card** menus (`secret_vm.c`, `vms.c`, drawn by `dm10_`) save and load that file, and the SECRET
  FACTOR can also save a small game for the card's own screen.
- **The options** (`dm0c_option.c` and the pages beside it) are the arcade's operator settings made into a menu, with
  the screen's position and the pad's buttons added.

### The network

The disc has a modem lobby: an entry screen, rooms, player records, a chat log and a keyboard (a real one, or one drawn
on screen, with the kana input and kana-kanji conversion of the Japanese release). It's drawn by the `dm0d_` files and
talks to the server through Sega's modem libraries. The USA disc still has all of it, but its network menu is switched
off, and the PC port never runs it. Its source (`src/dc/dm0d_*.c`, `dm0c_net.c`, `net_menu.c`, `net_scene.c`,
`net_vms.c`, the text entry of `kbd.c`, the header `dm0d.h` and the text font it drew with, `font.c` and `font_str.c`)
was removed from the tree after `v0.6.84.5.2`, the last version
tag that holds it. `src/dc/kbd.c` keeps `kbd_read`, which `src/dc/system.c` calls when port D reports a
keyboard (the port never does): it reads the arrows, Enter and Esc as a pad's keys. The mod's netplay is
`ports/port/net`, opened from the SCORE ATTACK line (`src/dc/dm0c_menu.c`, `src/dc/home_menu.c`).

---

## Where to look in the source

| You want | Start at |
|---|---|
| what a file holds | `docs/source_map/README.md` (a line per file, from its opening comment) and a page per character in `docs/source_map/characters/` |
| boot | `src/bootid.src`; `system_init`, `src/system.c`; `System_Init`, `src/sys_task.c` |
| the frame loop | `src/main.c`; `System_Main`, `src/sys_task.c` |
| loading | `src/am_load.c` |
| scenes | `src/sys_mode.c` (attract), `src/game.c`, `src/s_play.c` |
| joining in, select | `src/entry.c`, `src/select.c`, `src/sel_decide.c` |
| the controls | `jamma_read`, `src/system.c`; `pl_sw_set`, `src/pl_sub.c`; `include/key.h` |
| the structs | `include/pl_work.h`, `system.h`, `vs_sys.h`, `scr.h`, `work.h` |
| works and lists | `src/hit_work.c`, `src/all_move.c` |
| sprites and colour | `src/sprite.c`, `src/pl_char.c`, `src/disp.c` |
| the stage and camera | `src/stage.c`, `src/scr.c` |
| fighter states | `src/pl_main.c`, `src/pl_act.c` |
| commands, assists, the team changes | `src/pl_com.c`, `src/pl_team.c` |
| the counter tag, the active tag and the super tag (the mod) | `src/pl_tag.c`, `include/pl_tag.h` |
| the pushblock, the Red Pushblock and the PBGC (the mod) | `src/pl_pbgc.c`, `include/pl_pbgc.h`; the guard acts that call them are in `src/pl_main.c` |
| unfly, the fliers' 22+KK (the mod) | `src/pl_unfly.c`, `include/pl_unfly.h`; its take-off runs two steps of the character's flight a frame: `pl_unfly_rise`, called by `act_special`, `src/pl_main.c`; the badge: `ef12_badge_draw`, `src/ef12_bar.c` |
| the hit stun, TECH and PBGC bars and the badge (the mod) | `src/ef12_bar.c`, `include/ef12_bar.h`; `ef12_disp`, `src/ef12.c` calls them |
| the punish, the counter hit and each fighter's move phase (the mod) | `src/pl_punish.c`, `include/pl_punish.h`; `ef12_ck_punish`, `src/ef12.c`; `dc_training_get_punish_info`, `src/dc/training_api.c` |
| a character | `src/s_plXX.c`, `include/plXX_def.h`, `src/shlXX_YY.c`, `src/plsXX_YY.c` |
| animation scripts | `src/pl_char.c`, `include/char_tbl.h`, `data/char_XX.c` |
| boxes and hits | `src/hit.c`, `data/hit_XX.c`, `data/frame_boxXX.c`, `data/hit_dtXX.c`, `include/hit_equ.h` |
| damage, gauges, combos | `src/pl_dmg.c`, `src/pl_dm.c`, `src/chrdef.c`, `src/combo.c`, `include/pl_def.h` (`HIT_RESET`) |
| hit stop, the hyper combo freeze | `pl_move_fight`, `src/pl_main.c`; `pl_frame_jump`, `src/pl_sub.c`; `src/hyper_ef.c` |
| bounces and the wall splat (the mod) | `src/pl_bounce.c`, `src/wall_grid.c` |
| the rows of the mod's rule tables (cancels, reverse beat, bounces, PDS) | `src/rules/*.h`, one file for each table, included inside the table in `src/pl_com.c`, `src/pl_bounce.c` or `src/pl_pds.c`; the move editor writes them |
| what the mod resets, and the call that resets it | `include/pl_mod.h` (the list), `src/pl_mod.c` |
| the clock and the win | `src/vs_sys.c` |
| the computer | `src/em_play.c`, `src/em_script.c`, `src/cpu_level.c`, `include/cpu_cmd.h`, `data/taikiXX.c` |
| sound | `src/sound.c` |
| the test program | removed from the tree (`v0.6.84.5.2:src/test/main.c`, `v0.6.84.5.2:src/test/test_mode.c`) |
| the Dreamcast's loading | `src/dc/am_load.c`, `src/tex_load.c`; `pl_work_init`, `src/pl_sub.c` |
| the home menus | `src/dc/home_menu.c`, `src/dc/secret.c`, `src/vms.c`, the `src/dc/dm*` files |
| the select screen | `src/select.c`, `src/sel_name.c`, `src/sel_label.c`; the mod's new ones: `src/sel_look.c`, `include/sel_look.h`, `ports/port/nl/select_*.c`, their art `tools/select_bake/` |
| training | `src/pl_sw.c`, `src/dc/pause_*.c`, `include/system.h` `TRAINING_WORK`; the port's tabbed training page: `src/dc/training_api.c` (`menu_page`, `menu_native`), `ports/port/sdl/menu_sdl.c` (`menu_game_*`), the keys it lists: `ports/port/training/training_keys.h` |
| the network | the lobby's source is removed (last in `v0.6.84.5.2`); what is left of its keyboard: `src/dc/kbd.c` (`kbd_read`); the mod's netplay: `ports/port/net`, `src/dc/home_menu.c` |
