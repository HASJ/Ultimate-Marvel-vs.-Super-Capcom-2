/* The fight HUD's art, unpacked once a run. This file, fight_hud_fire.c, fight_hud_smoke.c and
   fight_hud_aura.c are linked with the parts of the port that keep their memory when the game starts again (mvc2_sys in
   ports/CMakeLists.txt): a game is started over on the way to training or a network match, and the art would have to be
   unpacked again, in a frame of the fight. */
#include "fight_hud_draw.h"
#include "naomi_host.h"
#include "rd_sys.h"
#include "../ext/libchdr/deps/miniz-3.1.2/miniz.h"

static const unsigned char packed[] = {
#include "fight_hud_bytes.inc"
};
static const unsigned char packed_fire[] = {
#include "fight_fire_bytes.inc"
};
static const unsigned char packed_smoke[] = {
#include "fight_smoke_bytes.inc"
};
/* two texels a game pixel, for windows larger than 640 by 480, and one, for a frame of that size. Tiles are named in
   game pixels: the atlas is 1024 by 512 of them. */
static struct {
    uint16_t fine[1024][2048], coarse[512][1024];
} pixels;
RD_TEXTURE hud_art = { .width = 2048, .height = 1024, .format = RD_ARGB4444, .texels = pixels.fine,
                       .levels = 1, .mip = { [1] = pixels.coarse } };

/* Unpacking takes several frames' time, so hud_art_start has a thread do it while the game starts. With a look switched
   on later the first frame that wants it does it, and waits. */
enum { UNLOADED, LOADING, LOADED, BROKEN };
static int loading;

int hud_art_load(void) {
    int state = UNLOADED;
    if (__atomic_compare_exchange_n(&loading, &state, LOADING, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        static uint8_t sheet[512 * 1024], smoke[HUD_SMOKE_W * HUD_SMOKE_H];
        uint64_t from = SDL_GetPerformanceCounter();
        state = BROKEN;
        if (tinfl_decompress_mem_to_mem(&pixels, sizeof pixels, packed, sizeof packed, 0) == sizeof pixels &&
            tinfl_decompress_mem_to_mem(sheet, sizeof sheet, packed_fire, sizeof packed_fire, 0) == sizeof sheet &&
            tinfl_decompress_mem_to_mem(smoke, sizeof smoke, packed_smoke, sizeof packed_smoke, 0) == sizeof smoke) {
            hud_fire_load(sheet);
            hud_smoke_load(smoke);
            hud_aura_load();
            hud_art.serial = 1, state = LOADED;
        }
        host_log("fight HUD: art %s in %.1f ms", state == LOADED ? "unpacked" : "broken",
                 (SDL_GetPerformanceCounter() - from) * 1000. / SDL_GetPerformanceFrequency());
        __atomic_store_n(&loading, state, __ATOMIC_RELEASE);
    }
    while ((state = __atomic_load_n(&loading, __ATOMIC_ACQUIRE)) == LOADING) SDL_Delay(1);
    return state == LOADED;
}

static int load_thread(void* unused) {
    (void)unused;
    return hud_art_load();
}

void hud_art_start(void) {
    SDL_Thread* thread = hud_art.serial ? NULL : SDL_CreateThread(load_thread, "fight HUD", NULL);
    if (thread) SDL_DetachThread(thread);
}
