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

int host_hud_styles(FightHud* hud);
void host_hud_life(const HudLife* life);
void host_hud_clock(int style, int seconds);
void host_hud_meter(int style, int side, int points, float trail);

#endif
