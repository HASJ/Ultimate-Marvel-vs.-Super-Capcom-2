/* Local display options. No style choice is stored in match state. */
#ifndef FIGHT_HUD_H
#define FIGHT_HUD_H

enum { HUD_LIFE, HUD_METER, HUD_CLOCK, HUD_PARTS };
enum { HUD_CLASSIC, HUD_CHROME, HUD_PANEL, HUD_JAZZ, HUD_STYLE_COUNT };
static const char* const fight_hud_keys[] = { "hud_life", "hud_meter", "hud_clock" };
static const char* const fight_hud_modes[] = { "classic", "chrome", "panel", "jazz" };
static const char* const fight_hud_labels[] = { "Classic", "Chrome Circuit", "Panel Break", "After Hours" };

typedef struct {
    int style[HUD_PARTS];
} FightHud;

typedef struct {
    int side, style, slot, old_slot, assist, portrait, fighter;
    int health, recoverable, max_health, waiting;
    float opacity, brightness, move;
    unsigned paint;
    int spread, strength;
    const unsigned char (*bloom)[65];
} HudLife;

/* The liquid and the fire of the meter drawn next, from the level's work (src/bg_hud.c). It holds nothing of the host's,
   so the same frame of a replay or a rewind draws the same.
   Patches are saved with this layout (from v0.6.86.29.0 on): a changed, moved or added field would have the host read
   an old patch's struct wrongly, or past its end. What a later game has to say more goes into a new call beside this. */
#define HUD_FALL 24     /* n updates after it began, a stream's head is n * n / HUD_FALL of a cell down */
typedef struct {
    int tick;           /* 60 a second while the fight moves */
    float shown;        /* what the liquid stands at: rises to points over some ticks after a gain, never above it */
    float level;        /* whose colour it has, 0 to 5; a spend takes it there over some ticks */
    float pour;         /* how strong the stream runs, 0 to 1 */
    float fall;         /* ticks since it began to fall into its cell */
    float spent;        /* 1 at a spend, 0 some ticks later */
    float caught;       /* how far along the bar the fire has run, 0 to 1, */
    float burn;         /* and how strong it is: 1 burning, falling to 0 once meter is spent */
    float rise;         /* 0 the calm fire's height, 1 the driven one's, */
    float psycho;       /* and its colour, which follows: 0 orange (Phoenix Force), 1 purple (Psycho Power) */
    float beat;         /* the fire's own clock, in ticks that pass faster the higher it burns */
} HudLiquid;

/* The smoke the fire goes out in, one for each of the last spends from the burning bar whose smoke may still be up. The
   level's work has it too. Patches are saved with this layout and these two numbers as well, from the first version that
   calls host_hud_smoke on, so neither they nor a field changes: what a later game has to say more goes into a new call. */
#define HUD_SMOKES 2
#define HUD_SMOKE_LIFE 104      /* updates; nothing of one is left by then */
typedef struct {
    struct {
        int age;                /* updates since its spend, or HUD_SMOKE_LIFE for none */
        int seed;               /* its own number, the same all its life: no two look alike */
        float caught;           /* how far along the bar the fire had run, as in HudLiquid, */
        float psycho;           /* and the colour it went out in */
    } of[HUD_SMOKES];
} HudSmoke;

int host_hud_styles(FightHud* hud);
void host_hud_life(const HudLife* life);
void host_hud_clock(int style, int seconds);
/* The meter keeps these arguments: a patch saved from an earlier build binds it by name. What a newer game knows of the
   liquid and the fire comes just before it, in host_hud_liquid; without that call the liquid stands at points.
   Every function here is bound that way, so none changes its arguments under its own name. */
void host_hud_meter(int style, int side, int points, float trail);
void host_hud_liquid(const HudLiquid* liquid);
void host_hud_smoke(const HudSmoke* smoke);     /* also just before it; without this call there is no smoke */
void fight_hud_start(void);     /* unpacks the art on a thread, when a look needs it */

#endif
